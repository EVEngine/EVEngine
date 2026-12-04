'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const { LspClient } = require('../lib/lspClient');

test('process exit immediately rejects outstanding and later requests', async () => {
  const client = new LspClient(process.execPath, ['-e', 'process.exit(7)']);
  await assert.rejects(client.request('initialize', {}, 10000), /closed/);
  assert.equal(client.pending.size, 0);
  await assert.rejects(client.request('later'), /closed/);
  await client.shutdown();
});

test('failed spawn settles exit and outstanding requests', async () => {
  const client = new LspClient('missing-eve-lsp-test-executable', []);
  await assert.rejects(client.request('initialize'), /ENOENT/);
  await client.shutdown();
  assert.equal(client.pending.size, 0);
});

test('malformed server frame rejects without an uncaught event exception', async () => {
  const client = new LspClient(process.execPath, ['-e',
    "process.stdin.once('data',()=>process.stdout.write('Content-Length: 1\\r\\n\\r\\n{')); setInterval(()=>{},1000)"]);
  await assert.rejects(client.request('initialize'), /JSON|property|position/);
  await client.shutdown();
});

test('byte framing preserves fragmented non-ASCII responses', async () => {
  const script = `process.stdin.once('data',()=>{
    const body=Buffer.from(JSON.stringify({jsonrpc:'2.0',id:1,result:'场景'}));
    const header=Buffer.from('Content-Length: '+body.length+'\\r\\n\\r\\n');
    const message=Buffer.concat([header,body]);
    for(let i=0;i<message.length;i++) process.stdout.write(message.subarray(i,i+1));
    process.stdin.resume();
  });`;
  const client = new LspClient(process.execPath, ['-e', script]);
  try {
    assert.equal(await client.request('initialize'), '场景');
  } finally {
    client.child.kill();
    await client.exit;
  }
});

test('request serialization failure does not retain pending timer', async () => {
  const client = new LspClient(process.execPath, ['-e', 'process.stdin.resume()']);
  const value = {}; value.self = value;
  try {
    await assert.rejects(client.request('invalid', value), /circular/i);
    assert.equal(client.pending.size, 0);
  } finally {
    client.child.kill();
    await client.exit;
  }
});
