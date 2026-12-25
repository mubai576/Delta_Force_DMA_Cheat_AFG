import assert from 'node:assert/strict';

// Only the DOM surface used by loadCfg and poll is needed for these checks.
const controls = new Map();
globalThis.addEventListener = () => {};
globalThis.document = {
  body: { classList: { toggle() {} } },
  documentElement: { style: { setProperty() {} } },
  querySelectorAll: () => [],
  getElementById(id) {
    if (!controls.has(id)) {
      controls.set(id, { getContext() {}, setAttribute() {}, classList: { toggle() {} } });
    }
    return controls.get(id);
  }
};
globalThis.location = new URL('http://localhost/?room=alpha#token=sample_token');
const { app } = await import('../web/js/state.js');
const { loadCfg, poll } = await import('../web/js/ui.js');

let saved;
Object.defineProperty(globalThis, 'localStorage', { value: { getItem: () => saved } });
for (saved of [null, 'invalid', 'false', '42', '"text"', '[]']) {
  loadCfg();
  assert.deepEqual(app.camera, { u: 0.5, v: 0.5 });
}
saved = JSON.stringify({ camera: { u: 0, v: '0.25' } });
loadCfg();
assert.deepEqual(app.camera, { u: 0, v: 0.25 });
saved = JSON.stringify({ camera: { u: null, v: 'Infinity' } });
loadCfg();
assert.deepEqual(app.camera, { u: 0, v: 0.25 });

app.isPaused = true;
globalThis.setTimeout = () => 0;
let request;
globalThis.fetch = async (url, options) => {
  request = { url, options };
  return { ok: true, json: async () => ({}) };
};
await poll();
assert.equal(request.url, '/api/state?room=alpha');
assert.equal(request.options.headers.Authorization, 'Bearer sample_token');
globalThis.location = new URL('http://localhost/?room=beta');
const anonymous = await import('../web/js/ui.js?anonymous');
await anonymous.poll();
assert.equal(request.url, '/api/state?room=beta');
assert.equal(request.options.headers.Authorization, undefined);
console.log('PASS: web config fallback, zero values, token and anonymous requests');
