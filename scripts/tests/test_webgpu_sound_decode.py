"""Run the browser sound request bridge with controlled Web Audio behavior."""

from pathlib import Path
import shutil
import subprocess
import unittest


SOURCE = Path(__file__).resolve().parents[2] / "src/modules/sound/Sound.cpp"
NODE = shutil.which("node")
FIXTURE = r"""
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync(process.argv[1], 'utf8');
const env = vm.createContext({HEAPU8: new Uint8Array([1]), console: {error() {}}});
function bridge(name, parameters) {
    const marker = ', ' + name + ',';
    const start = source.indexOf(marker);
    const body = source.indexOf('{', start);
    const end = source.indexOf('\n});', body);
    assert(start >= 0 && body > start && end > body);
    return vm.runInContext('(function(' + parameters + ') {' + source.slice(body + 1, end) + '})', env);
}
const start = bridge('startBrowserDecode', 'bytes, size');
const status = bridge('browserDecodeStatus', 'id');
const release = bridge('browserDecodeRelease', 'id');
function requests() { return env.eveSoundDecode.requests.size; }

(async () => {
    assert.equal(start(0, 1), -1);
    assert.equal(requests(), 0);
    env.AudioContext = class {
        constructor() { throw new Error('unavailable'); }
    };
    assert.equal(start(0, 1), -1);
    assert.equal(requests(), 0);
    let decode = () => { throw new Error('could not start decode'); };
    env.AudioContext = class {
        decodeAudioData() { return decode(); }
    };
    assert.equal(start(0, 1), -1);
    assert.equal(requests(), 0);

    decode = () => Promise.reject(new Error('malformed audio'));
    const rejected = start(0, 1);
    assert(rejected > 0);
    assert.equal(status(rejected), 0);
    await new Promise(setImmediate);
    assert.equal(status(rejected), -1);
    release(rejected);
    assert.equal(requests(), 0);

    decode = () => Promise.resolve({
        length: 1, sampleRate: 44100, numberOfChannels: 1,
        getChannelData: () => new Float32Array([0.5]),
    });
    const accepted = start(0, 1);
    assert(accepted > rejected);
    assert.equal(status(accepted), 0);
    await new Promise(setImmediate);
    assert.equal(status(accepted), 1);
    assert.equal(bridge('browserDecodeSize', 'id')(accepted), 2);
    release(accepted);
    assert.equal(requests(), 0);
})().catch(error => { console.error(error); process.exitCode = 1; });
"""


class BrowserSoundDecodeTests(unittest.TestCase):
    @unittest.skipUnless(NODE, "Node.js is required for the Web Audio bridge fixture")
    def test_request_is_published_only_after_decode_starts(self):
        result = subprocess.run(
            [NODE, "-e", FIXTURE, str(SOURCE)],
            capture_output=True,
            encoding="utf-8",
            check=False,
            timeout=15,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
