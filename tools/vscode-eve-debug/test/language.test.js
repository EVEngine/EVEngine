'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const fs = require('node:fs');
const vm = require('node:vm');
const { EventEmitter } = require('node:events');

function harness() {
  const clients = [], events = {}, providers = {}, documents = [];
  class Client {
    constructor() {
      this.child = new EventEmitter();
      this.messages = [];
      this.ready = new Promise((resolve) => { this.initialize = resolve; });
      clients.push(this);
    }
    on() {}
    request(method) { return method === 'initialize' ? this.ready : Promise.resolve([]); }
    notify(method, params) { this.messages.push({ method, params }); }
    async shutdown() { this.stopped = true; this.initialize({}); }
  }
  const disposable = { dispose() {} };
  const vscode = {
    window: { createOutputChannel: () => ({ ...disposable, append() {}, appendLine() {} }) },
    workspace: {
      textDocuments: documents,
      getConfiguration: () => ({ get: () => undefined }),
      onDidOpenTextDocument: (fn) => { events.open = fn; return disposable; },
      onDidChangeTextDocument: (fn) => { events.change = fn; return disposable; },
      onDidCloseTextDocument: (fn) => { events.close = fn; return disposable; },
    },
    languages: new Proxy({
      createDiagnosticCollection: () => ({ ...disposable, clear() {}, set() {}, delete() {} }),
    }, { get: (target, key) => target[key] || ((selector, provider) => {
      providers[key] = provider; return disposable;
    }) }),
    Uri: { file: (path) => ({ toString: () => path }) },
    SemanticTokensLegend: class {},
    Position: class { constructor(line, character) { this.line = line; this.character = character; } },
    Range: class { constructor(start, end) { this.start = start; this.end = end; } },
    CompletionItem: class { constructor(label, kind) { this.label = label; this.kind = kind; } },
    DocumentSymbol: class { constructor(name, detail, kind) { this.name = name; this.kind = kind; } },
    CompletionItemKind: { Text: 0 }, SymbolKind: { Variable: 12 },
  };
  const module = { exports: {} };
  vm.runInNewContext(fs.readFileSync(require.resolve('../lib/language'), 'utf8'), {
    module, process, require: (name) => name === 'vscode' ? vscode
      : name === './lspClient' ? { LspClient: Client }
        : name === './evePath' ? { findProjectRoot: () => '/project', resolveEvePath: () => 'eve' }
          : require(name),
  });
  const context = { subscriptions: [] };
  module.exports.activateLanguageService(context);
  function document(name = 'main.nut') {
    const doc = { languageId: 'nut', isClosed: false, version: 1, text: 'a',
      uri: { scheme: 'file', fsPath: name, toString: () => name }, getText() { return this.text; } };
    documents.push(doc);
    return doc;
  }
  return { clients, events, providers, documents, document, dispose: () => context.subscriptions[2].dispose() };
}
const flush = () => new Promise((resolve) => setImmediate(resolve));

test('concurrent document opens share initialization and each opens once', async () => {
  const h = harness();
  h.events.open(h.document()); h.events.open(h.document('other.nut'));
  assert.equal(h.clients.length, 1);
  h.clients[0].initialize({}); await flush();
  assert.equal(h.clients[0].messages.filter((m) => m.method.endsWith('/didOpen')).length, 2);
  await h.dispose();
});

test('changes during initialization are represented by latest full open, not replayed deltas', async () => {
  const h = harness(), doc = h.document(); h.events.open(doc);
  doc.version = 2; doc.text = 'ab';
  h.events.change({ document: doc, contentChanges: [{ text: 'b', range: { start: { line: 0, character: 1 }, end: { line: 0, character: 1 } } }] });
  h.clients[0].initialize({}); await flush();
  const messages = h.clients[0].messages;
  assert.equal(messages.find((m) => m.method.endsWith('/didOpen')).params.textDocument.text, 'ab');
  assert.equal(messages.filter((m) => m.method.endsWith('/didChange')).length, 0);
  await h.dispose();
});

test('queued changes retain event versions instead of reading the latest document version', async () => {
  const h = harness(), doc = h.document(); h.events.open(doc);
  h.clients[0].initialize({}); await flush();
  for (const version of [2, 3]) {
    doc.version = version;
    h.events.change({ document: doc, contentChanges: [{ text: String(version), range: { start: { line: 0, character: 1 }, end: { line: 0, character: 1 } } }] });
  }
  await flush();
  const changes = h.clients[0].messages.filter((m) => m.method.endsWith('/didChange'));
  assert.deepEqual(changes.map((m) => m.params.textDocument.version), [2, 3]);
  await h.dispose();
});

test('closed documents are not reopened after slow initialization', async () => {
  const h = harness(), doc = h.document(); h.events.open(doc);
  doc.isClosed = true; h.events.close(doc);
  h.clients[0].initialize({}); await flush();
  assert.equal(h.clients[0].messages.filter((m) => m.method.endsWith('/didOpen')).length, 0);
  await h.dispose();
});

test('disposal shuts down an initializing child and prevents late publication', async () => {
  const h = harness(); h.events.open(h.document());
  await h.dispose(); await flush();
  assert.equal(h.clients[0].stopped, true);
  assert.equal(h.clients[0].messages.length, 0);
  h.events.open(h.document('late.nut')); await flush();
  assert.equal(h.clients.length, 1);
});

test('completion and document symbols convert LSP one-based kind values', async () => {
  const h = harness(), doc = h.document(); h.events.open(doc);
  h.clients[0].initialize({}); await flush();
  h.clients[0].request = async () => [{ label: 'method', name: 'method', kind: 2 }];
  const completions = await h.providers.registerCompletionItemProvider.provideCompletionItems(doc, { line: 0, character: 0 });
  assert.equal(completions[0].kind, 1);
  const symbols = await h.providers.registerDocumentSymbolProvider.provideDocumentSymbols(doc);
  assert.equal(symbols[0].kind, 1);
  await h.dispose();
});
