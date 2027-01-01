"""Exercise the actual playground action handlers with a controlled bridge."""

from pathlib import Path
import shutil
import subprocess
import unittest


SHELL = Path(__file__).resolve().parents[2] / "platform/webgpu/shell.html"
NODE = shutil.which("node")
FIXTURE = r"""
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const html = fs.readFileSync(process.argv[1], 'utf8');
for (const script of html.matchAll(/<script>([\s\S]*?)<\/script>/g)) new vm.Script(script[1]);
const start = html.indexOf('// ---- JS <-> engine bridge wrappers');
const end = html.indexOf('window.eveEngineReady = engineUp');
assert(start >= 0 && end > start);

const nodes = new Map();
function element(id) {
  if (!nodes.has(id)) nodes.set(id, {style: {}, disabled: false, options: [],
    addEventListener(name, fn) { this[name] = fn; }});
  return nodes.get(id);
}
let finishReset;
let firstReset = true;
let readbackStatus = 2;
let captureAccepted = false;
let rejectCapture = false;
let captures = 0;
const calls = [], messages = [], storage = new Map();
const module = {
  _eve_playground_apply() {}, _eve_playground_eval() {}, _eve_playground_reset() {},
  _eve_playground_read() {}, _eve_playground_capture() { captures++; captureAccepted = !rejectCapture; },
  _eve_playground_readback_status() {
    if (captureAccepted) { captureAccepted = false; return 1; }
    return readbackStatus;
  },
  _eve_playground_read_bytes() { return 3; },
  lengthBytesUTF8(text) { return Buffer.byteLength(text); }, _malloc() { return 0; }, stringToUTF8() {}, _free() {},
  HEAPU8: new Uint8Array([1, 2, 3]), UTF8ToString() { return 'loaded draft'; },
  ccall(name, result, types, values) {
    const action = name.replace('eve_playground_', '');
    calls.push(action === 'apply' ? ['apply', values[0]] : [action]);
    if (action === 'reset' && firstReset) {
      firstReset = false;
      return new Promise(resolve => { finishReset = resolve; });
    }
    if (action === 'apply' && values[0] === 'reject me') return Promise.reject(new Error('mock apply failure'));
    return Promise.resolve(action === 'eval' ? 'initialized' : null);
  }
};
const context = vm.createContext({
  Module: module, engineReady: false, ta: {value: ''}, $: element, PG_KEY: 'draft', EXAMPLES: [],
  pgLog: (level, message) => messages.push([level, message]), timeStr: () => 'now',
  syncEditor() {}, localStorage: {setItem: (k, v) => storage.set(k, v), getItem: k => storage.get(k)},
  document: {querySelector: () => null},
  setTimeout: callback => setImmediate(callback), Blob,
  URL: {createObjectURL: () => 'blob:fixture', revokeObjectURL() {}}
});
vm.runInContext(html.slice(start, end), context);
const turn = () => new Promise(resolve => setImmediate(resolve));

(async () => {
  assert.equal(context.applyNow(), undefined);
  context.engineUp();
  assert.equal(context.engineReady, true);
  assert.equal(element('stEngine').className, 'ok');
  context.submittedDemoPath = 'initial';
  context.pendingDemoPath = 'first';
  context.ta.value = 'first click';
  const first = context.applyNow();
  await turn();
  context.pendingDemoPath = 'second';
  context.ta.value = 'second click';
  const second = context.restartNow();
  context.ta.value = 'subsequent unsaved edit';
  assert.deepEqual(calls, [['reset']]);
  finishReset();
  await Promise.all([first, second]);
  assert.deepEqual(calls, [
    ['reset'], ['apply', 'first click'], ['eval'], ['reset'], ['apply', 'second click'], ['eval']
  ]);
  assert.equal(context.submittedDemoPath, 'second');
  assert.equal(storage.get('draft'), 'second click');

  context.ta.value = 'reject me';
  const rejected = context.applyNow();
  context.ta.value = 'recovery';
  await Promise.all([rejected, context.applyNow()]);
  assert(messages.some(([level, message]) => level === 'err' && message.includes('mock apply failure')));
  assert.deepEqual(calls.slice(-2), [['apply', 'reject me'], ['apply', 'recovery']]);

  const select = element('exampleSel');
  select.value = 'new-demo';
  select.change();
  assert.equal(element('btnApply').disabled, true);
  assert.equal(context.ta.readOnly, true);
  await turn();
  assert.equal(context.ta.value, 'loaded draft');
  assert.equal(element('btnApply').disabled, false);

  await Promise.all([context.screenshotNow(), context.screenshotNow()]);
  assert.equal(captures, 1);
  assert.equal(element('shotImg').src, 'blob:fixture');
  assert.equal(element('btnShot').disabled, false);
  readbackStatus = 3;
  await context.screenshotNow();
  assert.equal(element('btnShot').disabled, false);
  readbackStatus = 2;
  await context.screenshotNow();
  assert.equal(captures, 3);
  rejectCapture = true;
  await context.screenshotNow();
  assert(messages.some(([level, message]) => level === 'err' && message.includes('帧读回未启动')));
  assert.equal(element('btnShot').disabled, false);
  console.log('PLAYGROUND_SHELL_FIXTURE_PASS');
})().catch(error => { console.error(error); process.exitCode = 1; });
"""


@unittest.skipUnless(NODE, "requires Node.js for the JavaScript DOM fixture")
class WebGpuPlaygroundShellTests(unittest.TestCase):
    def test_async_intents_keep_click_time_state_and_single_capture(self):
        result = subprocess.run(
            [NODE, "-e", FIXTURE, str(SHELL)], capture_output=True,
            encoding="utf-8", check=False, timeout=15,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("PLAYGROUND_SHELL_FIXTURE_PASS", result.stdout)
