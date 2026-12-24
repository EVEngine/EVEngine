'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const fs = require('node:fs');
const vm = require('node:vm');
const { EventEmitter } = require('node:events');

function harness() {
  const calls = [], registrations = {}, commands = {}, panels = [];
  const disposable = { dispose() {} };
  const vscode = {
    window: {
      createOutputChannel: () => ({ ...disposable, append() {}, appendLine() {} }), showErrorMessage() {},
      createWebviewPanel() {
        const panel = { messages: [],
          webview: { onDidReceiveMessage(fn) { panel.receive = fn; }, postMessage(msg) { panel.messages.push(msg); } },
          onDidDispose(fn) { this.onDispose = fn; }, dispose() { this.disposed = true; this.onDispose(); },
        }; panels.push(panel); return panel;
      },
    },
    languages: { createDiagnosticCollection: () => ({ ...disposable, clear() {} }) },
    debug: {
      registerDebugConfigurationProvider: () => disposable,
      registerDebugAdapterDescriptorFactory: (_, factory) => { registrations.factory = factory; return disposable; },
      registerDebugAdapterTrackerFactory: (_, tracker) => { registrations.tracker = tracker; return disposable; },
      onDidTerminateDebugSession: (fn) => { registrations.terminate = fn; return disposable; },
    },
    commands: { registerCommand: (name, fn) => { commands[name] = fn; return disposable; } },
    ViewColumn: { Two: 2 },
    DebugConfigurationProviderTriggerKind: { Dynamic: 2 },
    DebugAdapterServer: class { constructor(port, host) { this.port = port; this.host = host; } },
  };
  function spawn(command, args, options) {
    const child = new EventEmitter();
    Object.assign(child, { pid: calls.length + 1, exitCode: null, signalCode: null,
      stdout: new EventEmitter(), stderr: new EventEmitter(), kill: () => true });
    calls.push({ command, args, options, child }); return child;
  }
  const module = { exports: {} };
  vm.runInNewContext(fs.readFileSync(require.resolve('../extension'), 'utf8'), {
    module, process: { platform: 'win32', env: {} }, setTimeout, clearTimeout,
    require: (name) => name === 'vscode' ? vscode
      : name === 'child_process' ? { spawn }
        : name === './lib/language' ? { activateLanguageService() {} }
          : name === './lib/debugTransport' ? { waitForPort: async () => {} }
            : name.startsWith('./') ? require('../' + name.slice(2)) : require(name),
  });
  module.exports.activate({ subscriptions: [] });
  const session = (id, request = 'launch') => ({ id, type: 'eve', configuration: {
    request, program: '/game', cwd: '/working', port: 4711, evePath: 'eve',
  } });
  return { calls, ...registrations, session, vscode, commands, panels, deactivate: module.exports.deactivate };
}

test('ending an attach session leaves launched sessions alive; each launch owns its process', async () => {
  const h = harness();
  await h.factory.createDebugAdapterDescriptor(h.session('a'));
  await h.factory.createDebugAdapterDescriptor(h.session('b'));
  h.terminate(h.session('attach', 'attach'));
  assert.equal(h.calls.filter((c) => c.command === 'taskkill').length, 0);
  h.terminate(h.session('a'));
  assert.deepEqual(Array.from(h.calls.at(-1).args), ['/pid', '1', '/T', '/F']);
  h.deactivate();
  assert.deepEqual(Array.from(h.calls.at(-1).args), ['/pid', '2', '/T', '/F']);
});

test('late exit from replaced process cannot erase replacement ownership', async () => {
  const h = harness();
  await h.factory.createDebugAdapterDescriptor(h.session('a'));
  const old = h.calls[0].child;
  await h.factory.createDebugAdapterDescriptor(h.session('a'));
  const current = h.calls.at(-1).child;
  old.emit('exit', 0, null);
  h.terminate(h.session('a'));
  assert.equal(h.calls.at(-1).args[1], String(current.pid));
});

test('custom working directory does not replace the game mount path', async () => {
  const h = harness();
  await h.factory.createDebugAdapterDescriptor(h.session('a'));
  assert.equal(h.calls[0].options.cwd, '/working');
  assert.equal(h.calls[0].args[3], require('node:path').resolve('/game'));
  assert.equal(h.calls[0].options.windowsHide, true);
  h.deactivate();
});

test('DAP timeout includes connections that emit neither error nor connect', async () => {
  const socket = new EventEmitter(); socket.destroy = () => { socket.destroyed = true; };
  const module = { exports: {} };
  vm.runInNewContext(fs.readFileSync(require.resolve('../lib/debugTransport'), 'utf8'), {
    module, setTimeout, clearTimeout, require: () => ({ connect: () => socket }),
  });
  await assert.rejects(module.exports.waitForPort('silent', 4711, 20), /Timed out/);
  assert.equal(socket.destroyed, true);
});

test('resume invalidates inspector references and drops late variable replies', async () => {
  const h = harness(), session = h.session('a');
  let reply;
  session.customRequest = () => new Promise((resolve) => { reply = resolve; });
  h.vscode.debug.activeDebugSession = session;
  h.commands['eve-debug.inspectVariable']({ name: 'object', variablesReference: 1 });
  const panel = h.panels[0];
  panel.receive({ type: 'expand', ref: 1 });
  h.tracker.createDebugAdapterTracker(session).onDidSendMessage({ type: 'event', event: 'continued' });
  assert.equal(panel.disposed, true);
  reply({ variables: [] });
  await new Promise((resolve) => setImmediate(resolve));
  assert.equal(panel.messages.length, 0);
});

test('inspector renders aliased references independently and retries failed expansion', () => {
  const h = harness(), session = h.session('a'); h.vscode.debug.activeDebugSession = session;
  h.commands['eve-debug.inspectVariable']({ name: 'object', variablesReference: 1 });
  const html = h.panels[0].webview.html;
  class Element {
    constructor() { this.children = []; this.style = {}; this.events = {}; this.isConnected = true; }
    set textContent(text) { this.text = text; this.children = []; }
    get textContent() { return this.text; }
    append(...items) { for (const item of items) this.appendChild(item); }
    appendChild(item) { item.parent = this; this.children.push(item); }
    after(item) { item.parent = this.parent; this.parent.children.splice(this.parent.children.indexOf(this) + 1, 0, item); }
    querySelector() { return this.children[0]; }
    addEventListener(name, fn) { this.events[name] = fn; }
  }
  const root = new Element(), requests = []; let receive;
  vm.runInNewContext(html.match(/<script>([\s\S]*?)<\/script>/)[1], {
    acquireVsCodeApi: () => ({ postMessage: (msg) => requests.push(msg) }),
    document: { getElementById: () => root, createElement: () => new Element() },
    window: { addEventListener: (_, fn) => { receive = fn; } },
  });
  const send = (data) => receive({ data });
  send({ type: 'root', node: { name: 'root', ref: 1, expandable: true } });
  root.children[0].events.click();
  send({ type: 'children', ref: 1, children: [
    { name: 'first', ref: 2, expandable: true }, { name: 'alias', ref: 2, expandable: true },
  ] });
  const parent = root.children[1], first = parent.children[0], alias = parent.children[1];
  first.events.click(); alias.events.click();
  send({ type: 'error', ref: 2, message: 'temporary' });
  first.events.click(); first.events.click();
  assert.equal(requests.filter((m) => m.type === 'expand' && m.ref === 2).length, 2);
  send({ type: 'children', ref: 2, children: [{ name: 'value', ref: 0, expandable: false }] });
  assert.equal(parent.children[1].children[0].children[1].textContent, 'value');
  assert.equal(parent.children[3].children[0].children[1].textContent, 'value');
  h.deactivate();
});
