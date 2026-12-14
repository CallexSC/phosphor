// Optional Node host check. No real network, browser storage or record data.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const header = fs.readFileSync('firmware/src/boards/touch349/gadget/AgendaPage.h', 'utf8');
const script = header.split('<script>')[1].split('</script>')[0];

class Element {
  children = [];
  value = '';
  reset() {}
  focus() {}
  append(...items) { this.children.push(...items); }
  replaceChildren() { this.children = []; }
}
const elements = {};
for (const [, id] of header.matchAll(/ id=([a-z]+)/g)) elements[id] = new Element();
const document = {
  getElementById: id => elements[id],
  createElement: () => new Element()
};
let seq = 0;
const code = () => String(seq).padStart(16, '0');
const ops = [];
let resumeDelete;
let confirmClose = true;
async function fetch(url, opts) {
  assert.equal(url, '/agenda');
  assert.equal(opts.method, 'POST');
  assert.equal(opts.credentials, 'omit');
  assert.equal(opts.cache, 'no-store');
  assert.equal(opts.body.slice(0, 16), code());
  ops.push(opts.body.slice(17));
  ++seq;
  if (ops.at(-1) === 'D0') await new Promise(resolve => { resumeDelete = resolve; });
  if (ops.at(-1) === 'X') return {status: confirmClose ? 204 : 500};
  return {ok: true, text: async () => code() + '\nSaved' +
    (seq === 2 || seq === 3 ? '\n2027-01-03T08:30 <X>' : '')};
}

vm.runInNewContext(script, {
  fetch, document, AbortController, confirm: () => true, addEventListener() {}, setTimeout() {}, clearTimeout() {}
});
const event = { preventDefault() {} };
const flush = () => new Promise(resolve => setImmediate(resolve));
(async () => {
  elements.pin.value = code();
  elements.login.onsubmit(event);
  await flush();
  assert.equal(elements.editor.hidden, false);
  assert.equal(elements.pin.value, '');
  elements.title.value = '<X>';
  elements.time.value = '08:30';
  elements.date.value = '2027-01-03';
  elements.entry.onsubmit(event);
  await flush();
  assert.equal(elements.list.children[0].textContent, '2027-01-03 08:30   <X> ');
  elements.list.children[0].children[0].onclick();
  elements.title.value = 'Y';
  elements.entry.onsubmit(event);
  await flush();
  elements.list.children[0].children[2].onclick();
  elements.lock.onclick();
  assert.ok(elements.editor.hidden);
  assert.equal(elements.list.children.length, 0);
  assert.equal(ops.at(-1), 'D0');
  resumeDelete();
  await flush();
  assert.deepEqual(ops, ['L', 'A\n2027-01-03T08:30\n<X>', 'E0\n2027-01-03T08:30\nY', 'D0', 'X']);
  assert.ok(elements.editor.hidden);
  assert.equal(elements.list.children.length, 0);
  assert.equal(elements.status.textContent, 'Session closed.');
  confirmClose = false;
  elements.pin.value = code();
  elements.login.onsubmit(event);
  await flush();
  elements.lock.onclick();
  await flush();
  assert.match(elements.status.textContent, /unconfirmed/);
  console.log('Editor request sequencing, token rotation, text display and clearing passed.');
})().catch(err => { console.error(err); process.exitCode = 1; });
