'use strict';

const assert = require('node:assert/strict');
const { EventEmitter } = require('node:events');
const { once } = require('node:events');
const { spawn } = require('node:child_process');
const { test } = require('node:test');
const { stopChild } = require('./process-lifecycle');

function child() {
  return Object.assign(new EventEmitter(), { exitCode: null, signalCode: null, killed: false });
}

test('joins a real owned child before completing shutdown', async () => {
  const proc = spawn(process.execPath, ['-e', "setInterval(() => {}, 1000); process.stdout.write('ready');"], {
    stdio: ['ignore', 'pipe', 'pipe'], windowsHide: true,
  });
  try {
    await once(proc.stdout, 'data');
    await stopChild(proc, 100);
    assert.ok(proc.exitCode !== null || proc.signalCode !== null);
  } finally {
    if (proc.exitCode === null && proc.signalCode === null) proc.kill('SIGKILL');
  }
});

test('waits for exit and cancels escalation after graceful shutdown', async () => {
  const proc = child();
  const signals = [];
  proc.kill = (signal) => {
    signals.push(signal);
    proc.killed = true;
    return true;
  };
  let completed = false;
  const stopped = stopChild(proc, 30).then(() => { completed = true; });
  await new Promise((resolve) => setImmediate(resolve));
  assert.equal(completed, false);
  proc.emit('exit', 0, null);
  await stopped;
  await new Promise((resolve) => setTimeout(resolve, 40));
  assert.deepEqual(signals, ['SIGTERM']);
  assert.equal(proc.listenerCount('error'), 0);
});

test('escalates even when killed is true but the child has not exited', async () => {
  const proc = child();
  const signals = [];
  proc.kill = (signal) => {
    signals.push(signal);
    proc.killed = true;
    if (signal === 'SIGKILL') queueMicrotask(() => proc.emit('exit', null, signal));
    return true;
  };
  await stopChild(proc, 10);
  assert.deepEqual(signals, ['SIGTERM', 'SIGKILL']);
});

test('reports failed signals and does not signal an already exited child', async () => {
  const proc = child();
  proc.kill = () => false;
  await assert.rejects(stopChild(proc, 10), /Cannot send SIGTERM/);
  assert.equal(proc.listenerCount('exit'), 0);
  proc.exitCode = 0;
  proc.kill = () => { throw new Error('must not signal'); };
  await stopChild(proc);
  await stopChild(null);
});
