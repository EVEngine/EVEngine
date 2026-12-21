#!/usr/bin/env node
/**
 * stdio MCP ↔ TCP bridge for EVEngine, with optional lifecycle spawn.
 *
 * Cursor / Claude Desktop speak MCP over stdio (newline-delimited JSON-RPC).
 * The engine embeds the same JSON-RPC on TCP when launched with:
 *   eve run --debug --mcp-port=7529 .
 *
 * Config example (Cursor mcp.json):
 * {
 *   "mcpServers": {
 *     "evengine": {
 *       "command": "node",
 *       "args": ["tools/eve-mcp/server.js"],
 *       "env": {
 *         "EVE_MCP_HOST": "127.0.0.1",
 *         "EVE_MCP_PORT": "7529",
 *         "EVE_MCP_AUTO_START": "1",
 *         "EVE_MCP_EVE_BIN": "build/linux-debug/src/engine/eve",
 *         "EVE_MCP_GAME": "examples/basic"
 *       }
 *     }
 *   }
 * }
 *
 * Env filters forwarded to the engine process when auto-starting:
 *   EVE_MCP_TOOLSET, EVE_MCP_READONLY, EVE_MCP_EXCLUDE, EVE_MCP_PROFILE
 *
 * Optional stdio sidecar (EVE_MCP_SIDECAR, EVE_MCP_SIDECAR_ARGS) merges its
 * tools into tools/list. Any engine tool filter disables the sidecar.
 *
 * CLI: --profile=verify.play (or --profile verify.play) sets EVE_MCP_PROFILE
 * and, when EVE_MCP_TOOLSET is unset, the matching tag list.
 */

'use strict';

const net = require('net');
const path = require('path');
const readline = require('readline');
const { spawn } = require('child_process');

/** @type {Record<string, string>} */
const PROFILE_TOOLSETS = {
  'content.scene': 'agent,core,scene',
  'content.map': 'agent,core,editor',
  'script.bind': 'agent,core,debug',
  'verify.play': 'agent,core,play,input',
  'fix.compile': 'agent,core,debug',
  'workshop.rpg': 'agent,core,play,input,editor,scene',
};

function parseCliProfile(argv) {
  for (let i = 0; i < argv.length; ++i) {
    const arg = argv[i];
    if (arg.startsWith('--profile=')) return arg.slice('--profile='.length);
    if (arg === '--profile' && i + 1 < argv.length) return argv[i + 1];
  }
  return '';
}

const CLI_PROFILE = parseCliProfile(process.argv.slice(2));
if (CLI_PROFILE) {
  if (!PROFILE_TOOLSETS[CLI_PROFILE]) {
    process.stderr.write(
      `eve-mcp: unknown --profile=${CLI_PROFILE}\n` +
        `known: ${Object.keys(PROFILE_TOOLSETS).join(', ')}\n`
    );
    process.exit(2);
  }
  process.env.EVE_MCP_PROFILE = CLI_PROFILE;
  if (!process.env.EVE_MCP_TOOLSET) {
    process.env.EVE_MCP_TOOLSET = PROFILE_TOOLSETS[CLI_PROFILE];
  }
}

const HOST = process.env.EVE_MCP_HOST || '127.0.0.1';
const PORT = Number(process.env.EVE_MCP_PORT || '7529');
const CONNECT_TIMEOUT_MS = Number(process.env.EVE_MCP_CONNECT_TIMEOUT_MS || '5000');
const AUTO_START = /^(1|true|yes|on)$/i.test(String(process.env.EVE_MCP_AUTO_START || ''));
const EVE_BIN = process.env.EVE_MCP_EVE_BIN || process.env.EVE_BIN || 'eve';
const GAME = process.env.EVE_MCP_GAME || '.';
const SPAWN_WAIT_MS = Number(process.env.EVE_MCP_SPAWN_WAIT_MS || '60000');
const EXTRA_ARGS = (process.env.EVE_MCP_EVE_ARGS || '')
  .split(/\s+/)
  .map((s) => s.trim())
  .filter(Boolean);

let child = null;
let shuttingDown = false;

function log(...args) {
  process.stderr.write(args.map(String).join(' ') + '\n');
}

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function connectOnce() {
  return new Promise((resolve, reject) => {
    const sock = net.createConnection({ host: HOST, port: PORT });
    const timer = setTimeout(() => {
      sock.destroy();
      reject(new Error(`timeout connecting to ${HOST}:${PORT}`));
    }, CONNECT_TIMEOUT_MS);
    sock.once('connect', () => {
      clearTimeout(timer);
      sock.setEncoding('utf8');
      resolve(sock);
    });
    sock.once('error', (err) => {
      clearTimeout(timer);
      reject(err);
    });
  });
}

async function connectWithRetry(deadlineMs) {
  const deadline = Date.now() + deadlineMs;
  let lastErr = null;
  while (Date.now() < deadline) {
    try {
      return await connectOnce();
    } catch (err) {
      lastErr = err;
      await sleep(200);
    }
  }
  throw lastErr || new Error(`cannot connect to ${HOST}:${PORT}`);
}

function stopChild() {
  if (!child || child.killed) return;
  try {
    child.kill('SIGTERM');
  } catch (_) {
    /* ignore */
  }
  const proc = child;
  setTimeout(() => {
    try {
      if (!proc.killed) proc.kill('SIGKILL');
    } catch (_) {
      /* ignore */
    }
  }, 2000).unref?.();
}

function startEngine() {
  const args = ['run', '--debug', `--mcp-port=${PORT}`, ...EXTRA_ARGS, GAME];
  log('eve-mcp: auto-starting', EVE_BIN, args.join(' '));
  const env = { ...process.env };
  // Keep tool filters consistent between bridge docs and the engine process.
  child = spawn(EVE_BIN, args, {
    env,
    stdio: ['ignore', 'pipe', 'pipe'],
    windowsHide: true,
  });
  child.stdout.on('data', (chunk) => {
    String(chunk)
      .split(/\r?\n/)
      .filter(Boolean)
      .forEach((line) => log('eve:', line));
  });
  child.stderr.on('data', (chunk) => {
    String(chunk)
      .split(/\r?\n/)
      .filter(Boolean)
      .forEach((line) => log('eve:', line));
  });
  child.on('exit', (code, signal) => {
    log('eve-mcp: engine exited', code != null ? `code=${code}` : `signal=${signal}`);
    child = null;
    if (!shuttingDown) process.exit(code || 1);
  });
  child.on('error', (err) => {
    log('eve-mcp: failed to spawn engine:', err.message);
    if (!shuttingDown) process.exit(1);
  });
}

function parseSidecarArgs(raw) {
  const text = String(raw || '').trim();
  if (!text) return [];
  if (text.startsWith('[')) {
    const parsed = JSON.parse(text);
    if (!Array.isArray(parsed) || parsed.some((item) => typeof item !== 'string')) {
      throw new Error('EVE_MCP_SIDECAR_ARGS must be a JSON array of strings');
    }
    return parsed;
  }
  return text.split(/\s+/).filter(Boolean);
}

function toolFiltersActive() {
  return ['READONLY', 'EXCLUDE', 'PROFILE', 'TOOLSET'].some((key) => process.env['EVE_MCP_' + key]);
}

// Optional local MCP server. The TCP path stays a transparent bridge.
// Sidecar tools are outside the engine filters, so any filter skips the sidecar
// instead of publishing an unfiltered helper next to a filtered session.
let sidecar = null;
async function startSidecar() {
  const bin = process.env.EVE_MCP_SIDECAR;
  if (!bin) return null;
  if (toolFiltersActive()) {
    log('eve-mcp: sidecar disabled by tool filters');
    return null;
  }
  let args;
  try {
    args = parseSidecarArgs(process.env.EVE_MCP_SIDECAR_ARGS);
  } catch (err) {
    log('eve-mcp: sidecar unavailable:', err.message);
    return null;
  }
  const proc = spawn(bin, args, { windowsHide: true, stdio: ['pipe', 'pipe', 'inherit'] });
  const pending = new Map();
  let next = 0;
  let stopped = false;
  function fail(err) {
    stopped = true;
    for (const waiter of pending.values()) waiter.reject(err);
    pending.clear();
  }
  proc.on('error', fail);
  proc.stdin.on('error', fail);
  proc.on('exit', () => fail(new Error('sidecar process exited')));
  readline.createInterface({ input: proc.stdout }).on('line', (line) => {
    try {
      const response = JSON.parse(line);
      const waiter = pending.get(response.id);
      if (!waiter) return;
      pending.delete(response.id);
      if (response.error) waiter.reject(new Error(response.error.message || 'sidecar error'));
      else waiter.resolve(response.result);
    } catch (err) {
      fail(err);
    }
  });
  function request(method, params) {
    if (stopped) return Promise.reject(new Error('sidecar unavailable'));
    return new Promise((resolve, reject) => {
      const id = ++next;
      pending.set(id, { resolve, reject });
      proc.stdin.write(JSON.stringify({ jsonrpc: '2.0', id, method, params }) + '\n');
    });
  }
  const startupTimer = setTimeout(() => fail(new Error('sidecar handshake timed out')), 10000);
  try {
    await request('initialize', {
      protocolVersion: '2025-06-18',
      capabilities: {},
      clientInfo: { name: 'eve-mcp', version: '1' },
    });
    proc.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n');
    const tools = [];
    const seen = new Set();
    let cursor;
    for (let page = 0; page < 8; ++page) {
      const result = await request('tools/list', cursor ? { cursor } : {});
      for (const tool of result?.tools || []) {
        if (!tool || !tool.name || seen.has(tool.name)) continue;
        seen.add(tool.name);
        tools.push(tool);
      }
      if (!result?.nextCursor) break;
      cursor = result.nextCursor;
      if (page === 7) throw new Error('sidecar tools/list did not finish');
    }
    if (!tools.length) throw new Error('sidecar exposes no tools');
    return { tools, exposed: new Set(), proc, request };
  } catch (err) {
    proc.kill();
    log('eve-mcp: sidecar unavailable:', err.message);
    return null;
  } finally {
    clearTimeout(startupTimer);
  }
}

function bridge(sock) {
  const pendingLists = new Set();
  let engineBuf = '';
  sock.on('data', (chunk) => {
    engineBuf += chunk;
    let nl;
    while ((nl = engineBuf.indexOf('\n')) >= 0) {
      const line = engineBuf.slice(0, nl);
      engineBuf = engineBuf.slice(nl + 1);
      if (!line.trim()) continue;
      if (sidecar && pendingLists.size) {
        try {
          const msg = JSON.parse(line);
          if (pendingLists.has(msg.id)) {
            pendingLists.delete(msg.id);
            if (Array.isArray(msg.result?.tools) && !msg.result.nextCursor) {
              const present = new Set(msg.result.tools.map((tool) => tool && tool.name));
              const extra = sidecar.tools.filter((tool) => !present.has(tool.name));
              sidecar.exposed = new Set(extra.map((tool) => tool.name));
              if (extra.length) {
                msg.result.tools.push(...extra);
                process.stdout.write(JSON.stringify(msg) + '\n');
                continue;
              }
            }
          }
        } catch {
          /* Pass through engine diagnostics unchanged. */
        }
      }
      process.stdout.write(line + '\n');
    }
  });
  sock.on('error', (err) => log('eve-mcp: socket error', err.message));
  sock.on('close', () => {
    log('eve-mcp: engine disconnected');
    shutdown(0);
  });

  const rl = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
  rl.on('line', (line) => {
    if (!line.trim()) return;
    if (sidecar) {
      let msg;
      try {
        msg = JSON.parse(line);
      } catch {
        /* Engine handles invalid requests. */
      }
      if (msg?.jsonrpc === '2.0' && msg.id !== undefined) {
        if (msg.method === 'tools/list') pendingLists.add(msg.id);
        if (msg.method === 'tools/call' && sidecar.exposed.has(msg.params?.name)) {
          const respond = (result) =>
            process.stdout.write(JSON.stringify({ jsonrpc: '2.0', id: msg.id, result }) + '\n');
          sidecar
            .request(msg.method, msg.params)
            .then(respond, (err) => respond({ isError: true, content: [{ type: 'text', text: err.message }] }));
          return;
        }
      }
    }
    sock.write(line + '\n');
  });
  rl.on('close', () => {
    if (sidecar) {
      sock.end(() => shutdown(0));
      setTimeout(() => shutdown(0), 1000).unref();
    } else {
      sock.end();
      shutdown(0);
    }
  });

  const profileNote = process.env.EVE_MCP_PROFILE ? ` profile=${process.env.EVE_MCP_PROFILE}` : '';
  const sidecarNote = sidecar ? ` sidecar=${sidecar.tools.map((tool) => tool.name).join(',')}` : '';
  log(`eve-mcp: bridged stdio ↔ ${HOST}:${PORT}` + (child ? ' (auto-started)' : '') + profileNote + sidecarNote);
}

function shutdown(code) {
  if (shuttingDown) return;
  shuttingDown = true;
  stopChild();
  if (sidecar && sidecar.proc.exitCode === null && sidecar.proc.signalCode === null) {
    sidecar.proc.once('exit', () => process.exit(code));
    sidecar.proc.stdin.end();
    setTimeout(() => sidecar.proc.kill(), 5000).unref();
    return;
  }
  process.exit(code);
}

process.on('SIGINT', () => shutdown(0));
process.on('SIGTERM', () => shutdown(0));

async function main() {
  let sock;
  try {
    sock = await connectOnce();
  } catch (err) {
    if (!AUTO_START) {
      log(
        'eve-mcp: cannot reach EVEngine MCP at',
        `${HOST}:${PORT}:`,
        err.message,
        '\nStart the game with: eve run --debug --mcp-port=' + PORT,
        GAME,
        '\nor set EVE_MCP_AUTO_START=1 with EVE_MCP_EVE_BIN / EVE_MCP_GAME'
      );
      process.exit(1);
    }
    startEngine();
    try {
      sock = await connectWithRetry(SPAWN_WAIT_MS);
    } catch (spawnErr) {
      log(
        'eve-mcp: engine did not open MCP on',
        `${HOST}:${PORT}:`,
        spawnErr.message,
        '\nbinary:',
        path.resolve(EVE_BIN),
        'game:',
        GAME
      );
      shutdown(1);
      return;
    }
  }

  sidecar = await startSidecar();
  bridge(sock);
}

main().catch((err) => {
  log('eve-mcp: fatal', err);
  shutdown(1);
});
