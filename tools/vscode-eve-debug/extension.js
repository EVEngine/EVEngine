// @ts-check
'use strict';

/**
 * VS Code extension for EVEngine: EveScript language server + debugger.
 *
 *  - package.json contributes language `nut`, TextMate grammar, and type `eve`
 *  - Language service spawns `eve language-server --root` over stdio
 *  - DebugAdapterDescriptorFactory launches `eve run --debug --dap-port`
 */

const vscode = require('vscode');
const { spawn } = require('child_process');
const fs = require('fs');
const net = require('net');
const { waitForPort } = require('./lib/debugTransport');
const path = require('path');
const { resolveEvePath, findProjectRoot } = require('./lib/evePath');
const { activateLanguageService } = require('./lib/language');

/** @type {Map<string, import('child_process').ChildProcess>} */
const launched = new Map();
const inspectors = new Map();

/** @type {vscode.OutputChannel | null} */
let output = null;

/** @type {vscode.DiagnosticCollection | null} */
let sliceDiagnostics = null;

function getOutput() {
  if (!output) {
    output = vscode.window.createOutputChannel('EVEngine Debug');
  }
  return output;
}

function getSliceDiagnostics() {
  if (!sliceDiagnostics) {
    sliceDiagnostics = vscode.languages.createDiagnosticCollection('eve-error-slice');
  }
  return sliceDiagnostics;
}

/**
 * Show DevTool's last dynamic backward slice (DAP custom request `errorSlice`).
 * @param {any} body
 */
async function presentErrorSlice(body) {
  const report = String(body?.report || '');
  const error = String(body?.error || '');
  const locations = Array.isArray(body?.locations) ? body.locations : [];
  const ch = getOutput();
  ch.appendLine(report || error || '(empty error slice)');
  ch.show(true);

  const diags = getSliceDiagnostics();
  diags.clear();
  /** @type {Map<string, vscode.Diagnostic[]>} */
  const byUri = new Map();
  /** @type {vscode.Location[]} */
  const peekLocs = [];

  for (const loc of locations) {
    const filePath = String(loc.path || loc.name || '');
    const line = Math.max(1, Number(loc.line) || 1);
    if (!filePath) continue;
    const uri = vscode.Uri.file(filePath);
    const range = new vscode.Range(line - 1, 0, line - 1, 120);
    peekLocs.push(new vscode.Location(uri, range));
    const key = uri.toString();
    const list = byUri.get(key) || [];
    const d = new vscode.Diagnostic(range, error || 'Error slice', vscode.DiagnosticSeverity.Error);
    d.source = 'eve-error-slice';
    list.push(d);
    byUri.set(key, list);
  }
  for (const [key, list] of byUri) {
    diags.set(vscode.Uri.parse(key), list);
  }

  if (peekLocs.length === 0) {
    if (!report && !error) {
      void vscode.window.showInformationMessage(
        'No error slice yet. Trigger a script error while debugging with --debug.'
      );
    }
    return;
  }

  const first = peekLocs[0];
  await vscode.window.showTextDocument(first.uri, {
    selection: first.range,
    preview: true,
  });
  if (peekLocs.length > 1) {
    await vscode.commands.executeCommand(
      'editor.action.peekLocations',
      first.uri,
      first.range.start,
      peekLocs,
      'peek'
    );
  }
}

async function showErrorSlice() {
  const session = vscode.debug.activeDebugSession;
  if (!session || session.type !== 'eve') {
    void vscode.window.showInformationMessage(
      'Start an EVEngine debug session first (eve run --debug).'
    );
    return;
  }
  try {
    const body = await session.customRequest('errorSlice', {});
    await presentErrorSlice(body);
  } catch (err) {
    const message = err && err.message ? err.message : String(err);
    void vscode.window.showErrorMessage(`Error slice failed: ${message}`);
  }
}

/**
 * Pick a free local TCP port.
 * @returns {Promise<number>}
 */
function findFreePort() {
  return new Promise((resolve, reject) => {
    const srv = net.createServer();
    srv.listen(0, '127.0.0.1', () => {
      const addr = srv.address();
      if (!addr || typeof addr === 'string') {
        srv.close();
        reject(new Error('Failed to allocate DAP port'));
        return;
      }
      const port = addr.port;
      srv.close(() => resolve(port));
    });
    srv.on('error', reject);
  });
}

/**
 * Copy the DAP variable fields the inspector needs into a plain object.
 * @param {*} v
 * @returns {{name: string, value: string, type: string, ref: number, expandable: boolean}}
 */
function sanitizeVariable(v) {
  const ref =
    v && typeof v.variablesReference === 'number' && v.variablesReference > 0
      ? v.variablesReference
      : 0;
  return {
    name: v && v.name != null ? String(v.name) : '',
    value: v && v.value != null ? String(v.value) : '',
    type: v && v.type != null ? String(v.type) : '',
    ref,
    expandable: ref > 0,
  };
}

function escapeHtml(s) {
  return String(s)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

/**
 * HTML for the object-inspector webview. The page asks the extension for
 * children on demand (`expand` messages); the extension answers with `children`
 * fetched from the DAP `variables` request so the data matches the VARIABLES
 * view exactly.
 * @param {string} rootName
 * @returns {string}
 */
function buildInspectHtml(rootName) {
  return `<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline';">
<style>
  :root { color-scheme: light dark; }
  body { font-family: var(--vscode-font-family, sans-serif); font-size: var(--vscode-font-size, 13px); margin: 0; padding: 8px; }
  .meta { color: var(--vscode-descriptionForeground, #888); padding: 2px 0 8px 0; }
  .row { display: flex; align-items: baseline; gap: 6px; padding: 2px 0; white-space: nowrap; }
  .row.expandable { cursor: pointer; }
  .row.expandable:hover { background: var(--vscode-list-hoverBackground, rgba(128,128,128,.15)); }
  .twist { width: 14px; display: inline-block; color: var(--vscode-descriptionForeground, #888); text-align: center; flex: none; }
  .name { color: var(--vscode-charts-blue, #569cd6); font-weight: 600; }
  .value { color: var(--vscode-editor-foreground, #d4d4d4); }
  .type { color: var(--vscode-descriptionForeground, #888); }
  .children { margin-left: 18px; padding-left: 4px; border-left: 1px solid var(--vscode-tree-indentGuidesStroke, rgba(128,128,128,.2)); }
</style>
</head>
<body>
  <div class="meta">对象检查: <b>${escapeHtml(rootName)}</b> — 点击可展开节点实时向调试器请求子项。</div>
  <div id="root"></div>
  <script>
    (function () {
      const vscode = acquireVsCodeApi();
      const cache = new Map();      // ref -> { loading, loaded, children }
      const containers = new Map(); // ref -> all visible aliases
      const rowChildren = new WeakMap();
      const rootEl = document.getElementById('root');

      function makeRow(node) {
        const row = document.createElement('div');
        row.className = 'row' + (node.expandable ? ' expandable' : '');
        const twist = document.createElement('span');
        twist.className = 'twist';
        twist.textContent = node.expandable ? '\\u25B8' : '';
        const name = document.createElement('span');
        name.className = 'name';
        name.textContent = node.name;
        const value = document.createElement('span');
        value.className = 'value';
        value.textContent = node.value;
        const type = document.createElement('span');
        type.className = 'type';
        type.textContent = node.type || '';
        row.append(twist, name, value, type);
        if (node.expandable) {
          row.addEventListener('click', () => toggle(node.ref, row));
        }
        return row;
      }

      function toggle(ref, row) {
        const twist = row.querySelector('.twist');
        const kids = rowChildren.get(row);
        if (kids) {
          const expanded = twist.textContent === '\\u25BE';
          twist.textContent = expanded ? '\\u25B8' : '\\u25BE';
          kids.style.display = expanded ? 'none' : 'block';
          if (!expanded) requestChildren(ref);
          return;
        }
        twist.textContent = '\\u25BE';
        const childrenEl = document.createElement('div');
        childrenEl.className = 'children';
        childrenEl.textContent = '加载中…';
        row.after(childrenEl);
        rowChildren.set(row, childrenEl);
        if (!containers.has(ref)) containers.set(ref, new Set());
        containers.get(ref).add(childrenEl);
        requestChildren(ref, childrenEl);
      }

      function requestChildren(ref, target) {
        const entry = cache.get(ref) || { loading: false, loaded: false, children: [] };
        if (!entry.loaded && !entry.loading) {
          entry.loading = true;
          cache.set(ref, entry);
          vscode.postMessage({ type: 'expand', ref });
        } else if (entry.loaded && target) {
          renderChildren(ref, target);
        }
      }

      function renderChildren(ref, target) {
        const entry = cache.get(ref);
        const elements = target ? new Set([target]) : containers.get(ref);
        if (!entry || !elements) return;
        for (const el of elements) {
          if (!el.isConnected) { elements.delete(el); continue; }
          el.textContent = '';
          for (const child of entry.children) el.appendChild(makeRow(child));
          if (!entry.children.length) el.textContent = '(空)';
        }
      }

      window.addEventListener('message', (event) => {
        const msg = event.data;
        if (!msg) return;
        if (msg.type === 'root') {
          cache.clear();
          containers.clear();
          rootEl.textContent = '';
          rootEl.appendChild(makeRow(msg.node));
          cache.set(msg.node.ref, { loading: false, loaded: false, children: [] });
        } else if (msg.type === 'children') {
          const entry = cache.get(msg.ref) || { loading: false, loaded: false, children: [] };
          entry.children = Array.isArray(msg.children) ? msg.children : [];
          entry.loading = false;
          entry.loaded = true;
          cache.set(msg.ref, entry);
          renderChildren(msg.ref);
        } else if (msg.type === 'error') {
          cache.delete(msg.ref);
          for (const el of containers.get(msg.ref) || []) {
            el.textContent = '读取失败: ' + (msg.message || 'unknown error') + '（重新展开可重试）';
          }
        }
      });

      vscode.postMessage({ type: 'ready' });
    })();
  </script>
</body>
</html>`;
}

/**
 * "查看实例": open a webview that walks a stack-frame object's children via
 * DAP `variables` requests. VS Code passes the focused variable from the
 * `debug/variables/context` menu as the first argument.
 * @param {*} variable
 * @returns {vscode.WebviewPanel | undefined}
 */
function inspectVariable(variable) {
  const session = vscode.debug.activeDebugSession;
  if (!session || session.type !== 'eve') {
    void vscode.window.showWarningMessage('需要先启动 EVEngine 调试会话。');
    return undefined;
  }
  const root = sanitizeVariable(variable);
  if (!root.expandable) {
    void vscode.window.showInformationMessage('该变量不是可展开对象，无法查看实例。');
    return undefined;
  }

  const panel = vscode.window.createWebviewPanel(
    'eve-debug.inspect',
    'EVEngine 对象检查: ' + root.name,
    vscode.ViewColumn.Two,
    { enableScripts: true, retainContextWhenHidden: true }
  );
  if (!inspectors.has(session.id)) inspectors.set(session.id, new Set());
  const panels = inspectors.get(session.id);
  panels.add(panel);
  let disposed = false;
  panel.onDidDispose(() => {
    disposed = true;
    panels.delete(panel);
    if (panels.size === 0) inspectors.delete(session.id);
  });
  panel.webview.html = buildInspectHtml(root.name);
  panel.webview.onDidReceiveMessage((msg) => {
    if (!msg) return;
    if (msg.type === 'ready') {
      panel.webview.postMessage({ type: 'root', node: root });
      return;
    }
    if (msg.type === 'expand') {
      session.customRequest('variables', { variablesReference: msg.ref }).then(
        (resp) => {
          if (disposed) return;
          const children = (
            resp && Array.isArray(resp.variables) ? resp.variables : []
          ).map(sanitizeVariable);
          panel.webview.postMessage({ type: 'children', ref: msg.ref, children });
        },
        (err) => {
          if (disposed) return;
          panel.webview.postMessage({
            type: 'error',
            ref: msg.ref,
            message: String((err && err.message) || err),
          });
        }
      );
    }
  });
  return panel;
}

function closeInspectors(sessionId) {
  for (const panel of inspectors.get(sessionId) || []) panel.dispose();
}

/**
 * Kill a previously launched eve process if still alive.
 */
function killLaunched(sessionId) {
  const entries = sessionId === undefined ? [...launched] : [[sessionId, launched.get(sessionId)]];
  for (const [id, child] of entries) {
    launched.delete(id);
    if (!child?.pid || child.exitCode !== null || child.signalCode !== null) continue;
    if (process.platform === 'win32') {
      const killer = spawn('taskkill', ['/pid', String(child.pid), '/T', '/F'], {
        windowsHide: true, stdio: 'ignore',
      });
      killer.on('error', (err) => {
        getOutput().appendLine(`[eve-debug] taskkill failed: ${err.message}`);
        child.kill('SIGKILL');
      });
    } else {
      child.kill('SIGTERM');
      const timer = setTimeout(() => {
        if (child.exitCode === null && child.signalCode === null) child.kill('SIGKILL');
      }, 1500);
      child.once('exit', () => clearTimeout(timer));
    }
  }
}

/**
 * @param {vscode.ExtensionContext} context
 */
function activate(context) {
  context.subscriptions.push(getOutput());
  context.subscriptions.push(getSliceDiagnostics());
  activateLanguageService(context);

  const provider = new EveConfigurationProvider();
  context.subscriptions.push(
    vscode.debug.registerDebugConfigurationProvider('eve', provider)
  );
  context.subscriptions.push(
    vscode.debug.registerDebugConfigurationProvider(
      'eve',
      {
        provideDebugConfigurations() {
          return [
            {
              type: 'eve',
              request: 'launch',
              name: 'EVEngine: Debug game',
              program: '${workspaceFolder}',
              port: 0,
            },
            {
              type: 'eve',
              request: 'attach',
              name: 'EVEngine: Attach',
              host: '127.0.0.1',
              port: 4711,
            },
          ];
        },
      },
      vscode.DebugConfigurationProviderTriggerKind.Dynamic
    )
  );

  const factory = new EveDebugAdapterDescriptorFactory();
  context.subscriptions.push(
    vscode.debug.registerDebugAdapterDescriptorFactory('eve', factory)
  );
  context.subscriptions.push(factory);

  // DAP wire log (`"trace": true`) plus auto-open of the last error slice.
  context.subscriptions.push(
    vscode.debug.registerDebugAdapterTrackerFactory('eve', {
      createDebugAdapterTracker(session) {
        const ch = getOutput();
        const trace = !!session.configuration.trace;
        return {
          onWillReceiveMessage: (m) => {
            if (trace) ch.appendLine(`→ ${JSON.stringify(m)}`);
          },
          onDidSendMessage: (m) => {
            if (trace) ch.appendLine(`← ${JSON.stringify(m)}`);
            if (m?.type === 'event' && (m.event === 'continued' || m.event === 'terminated')) {
              closeInspectors(session.id);
            }
            if (m && m.type === 'event' && m.event === 'stopped' && m.body?.reason === 'exception') {
              void session
                .customRequest('errorSlice', {})
                .then((body) => presentErrorSlice(body))
                .catch(() => {});
            }
          },
        };
      },
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('eve-debug.start', () => {
      const folder = vscode.workspace.workspaceFolders?.[0];
      return vscode.debug.startDebugging(folder, {
        type: 'eve',
        request: 'launch',
        name: 'EVEngine: Debug game',
        program: folder ? folder.uri.fsPath : '${workspaceFolder}',
        port: 0,
      });
    })
  );

  // Editor title / command palette: debug the folder containing the active .nut
  context.subscriptions.push(
    vscode.commands.registerCommand('eve-debug.debugEditorContents', (resource) => {
      let target = resource;
      if (!target && vscode.window.activeTextEditor) {
        target = vscode.window.activeTextEditor.document.uri;
      }
      if (!target) {
        return vscode.window.showInformationMessage('Open a .nut file or game folder first.');
      }
      const ws = vscode.workspace.getWorkspaceFolder(target);
      const folder = findProjectRoot(target.fsPath, ws?.uri.fsPath);
      return vscode.debug.startDebugging(ws, {
        type: 'eve',
        request: 'launch',
        name: 'EVEngine: Debug game',
        program: folder,
        port: 0,
      });
    })
  );

  // Continue / step helpers for the command palette; F10/F11 use VS Code defaults.
  context.subscriptions.push(
    vscode.commands.registerCommand('eve-debug.continue', () =>
      vscode.commands.executeCommand('workbench.action.debug.continue')
    ),
    vscode.commands.registerCommand('eve-debug.stepOver', () =>
      vscode.commands.executeCommand('workbench.action.debug.stepOver')
    ),
    vscode.commands.registerCommand('eve-debug.stepInto', () =>
      vscode.commands.executeCommand('workbench.action.debug.stepInto')
    ),
    vscode.commands.registerCommand('eve-debug.stepOut', () =>
      vscode.commands.executeCommand('workbench.action.debug.stepOut')
    ),
    vscode.commands.registerCommand('eve-debug.stepFrame', () => {
      const session = vscode.debug.activeDebugSession;
      if (session && session.type === 'eve') {
        return session.customRequest('stepFrame', { threadId: 1 });
      }
      return undefined;
    }),
    vscode.commands.registerCommand('eve-debug.pause', () =>
      vscode.commands.executeCommand('workbench.action.debug.pause')
    )
  );

  context.subscriptions.push(
    vscode.debug.onDidTerminateDebugSession((session) => {
      if (session.type === 'eve') {
        killLaunched(session.id);
        closeInspectors(session.id);
        getSliceDiagnostics().clear();
      }
    })
  );

  // VARIABLES view context menu: "查看实例" opens the object inspector.
  context.subscriptions.push(
    vscode.commands.registerCommand('eve-debug.inspectVariable', inspectVariable)
  );
  context.subscriptions.push(
    vscode.commands.registerCommand('eve-debug.showErrorSlice', showErrorSlice)
  );
}

function deactivate() {
  killLaunched();
  for (const sessionId of inspectors.keys()) closeInspectors(sessionId);
}

class EveConfigurationProvider {
  /**
   * @param {vscode.WorkspaceFolder | undefined} folder
   * @param {vscode.DebugConfiguration} config
   * @returns {vscode.ProviderResult<vscode.DebugConfiguration>}
   */
  resolveDebugConfiguration(folder, config) {
    // Empty launch.json → synthesize a default from the open editor / workspace.
    if (!config.type && !config.request && !config.name) {
      const editor = vscode.window.activeTextEditor;
      const isNut =
        editor &&
        (editor.document.languageId === 'nut' ||
          editor.document.fileName.endsWith('.nut'));
      config.type = 'eve';
      config.name = 'EVEngine: Debug game';
      config.request = 'launch';
      if (isNut) {
        config.program = findProjectRoot(editor.document.uri.fsPath, folder?.uri.fsPath);
      } else if (folder) {
        config.program = folder.uri.fsPath;
      } else {
        return vscode.window
          .showInformationMessage('Cannot find a game folder to debug')
          .then(() => undefined);
      }
      config.port = 0;
    }

    if (config.request === 'launch' && !config.program) {
      return vscode.window
        .showInformationMessage('launch.json: missing "program" (game directory)')
        .then(() => undefined);
    }

    return config;
  }

  /**
   * @param {vscode.WorkspaceFolder | undefined} folder
   * @param {vscode.DebugConfiguration} config
   * @returns {Promise<vscode.DebugConfiguration>}
   */
  async resolveDebugConfigurationWithSubstitutedVariables(folder, config) {
    const workspaceRoot = folder?.uri.fsPath || vscode.workspace.workspaceFolders?.[0]?.uri.fsPath;

    if (config.request === 'launch') {
      config.evePath = resolveEvePath(
        config.evePath || vscode.workspace.getConfiguration('eve').get('executable'),
        workspaceRoot
      );
      if (!config.evePath || (config.evePath !== 'eve' && !fs.existsSync(config.evePath))) {
        // Still allow bare `eve` on PATH.
        if (config.evePath !== 'eve') {
          void vscode.window.showErrorMessage(
            `eve executable not found: ${config.evePath}. Set "evePath" in launch.json.`
          );
          throw new Error(`eve executable not found: ${config.evePath}`);
        }
      }
      if (config.port === undefined || config.port === null || Number(config.port) === 0) {
        config.port = await findFreePort();
      }
      if (!config.host) config.host = '127.0.0.1';
      if (config.cwd === undefined) config.cwd = config.program;
    } else if (config.request === 'attach') {
      if (!config.host) config.host = '127.0.0.1';
      if (!config.port) config.port = 4711;
    }

    return config;
  }
}

class EveDebugAdapterDescriptorFactory {
  /**
   * @param {vscode.DebugSession} session
   * @returns {Promise<vscode.DebugAdapterDescriptor>}
   */
  async createDebugAdapterDescriptor(session) {
    const cfg = session.configuration;
    const port = Number(cfg.port || 4711);
    const host = String(cfg.host || '127.0.0.1');
    const ch = getOutput();

    if (session.configuration.request === 'launch') {
      killLaunched(session.id);

      const evePath = String(cfg.evePath || 'eve');
      const program = String(cfg.program || '.');
      const cwd = String(cfg.cwd || program);
      const extra = Array.isArray(cfg.args) ? cfg.args.map(String) : [];

      const args = ['run', '--debug', `--dap-port=${port}`, path.resolve(program), ...extra];
      ch.appendLine(`[eve-debug] ${evePath} ${args.join(' ')}`);
      ch.appendLine(`[eve-debug] cwd=${cwd}  dap=${host}:${port}`);

      const child = spawn(evePath, args, {
        cwd,
        env: process.env,
        stdio: ['ignore', 'pipe', 'pipe'],
        windowsHide: true,
      });
      launched.set(session.id, child);

      const sessionId = session.id;
      const mirror = (buf) => {
        const text = buf.toString();
        ch.append(text);
        try {
          vscode.debug.activeDebugConsole?.append?.(text);
        } catch (_) {
          /* Debug Console may not be ready yet */
        }
      };
      child.stdout?.on('data', mirror);
      child.stderr?.on('data', mirror);
      child.on('error', (err) => {
        ch.appendLine(`[eve-debug] failed to spawn: ${err.message}`);
        void vscode.window.showErrorMessage(`Failed to launch eve: ${err.message}`);
      });
      child.on('exit', (code, signal) => {
        ch.appendLine(`[eve-debug] eve exited code=${code} signal=${signal}`);
        if (launched.get(sessionId) !== child) return;
        launched.delete(sessionId);
        // End the VS Code session if the game process dies first.
        const active = vscode.debug.activeDebugSession;
        if (active && active.id === sessionId) {
          void vscode.commands.executeCommand('workbench.action.debug.stop');
        }
      });

      try {
        await waitForPort(host, port, 20000);
        if (launched.get(sessionId) !== child || child.exitCode !== null || child.signalCode !== null) {
          throw new Error('eve process ended before debugger connection');
        }
      } catch (e) {
        if (launched.get(sessionId) === child) killLaunched(sessionId);
        throw e;
      }
    } else {
      ch.appendLine(`[eve-debug] attach ${host}:${port}`);
      await waitForPort(host, port, 5000);
    }

    return new vscode.DebugAdapterServer(port, host);
  }

  dispose() {
    killLaunched();
  }
}

module.exports = {
  activate,
  deactivate,
};
