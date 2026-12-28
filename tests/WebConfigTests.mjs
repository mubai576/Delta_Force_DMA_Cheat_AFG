import assert from 'node:assert/strict';

// Only the DOM surface used by these settings, clock and request checks is needed.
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
const { DEFAULTS } = await import('../web/js/constants.js');
const { loadCfg, poll, updateBeijingTime } = await import('../web/js/ui.js');
for (const [id, value] of Object.entries(DEFAULTS)) {
  if (typeof value === 'boolean') controls.get(id).type = 'checkbox';
}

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

saved = JSON.stringify({
  osdShowStatus: 'false', osdShowLegend: '1', osdShowTelemetry: 0,
  osdShowDiag: [], osdShowHighLoot: null,
  zoom: { toString: true }, markerSize: 'Infinity', osdOpacity: ' ', positionLimit: 0,
  camera: { u: [], v: '0.75' }
});
loadCfg();
assert.equal(controls.get('osdShowStatus').checked, false);
assert.equal(controls.get('osdShowLegend').checked, true);
assert.equal(controls.get('osdShowTelemetry').checked, false);
assert.equal(controls.get('osdShowDiag').checked, DEFAULTS.osdShowDiag);
assert.equal(controls.get('osdShowHighLoot').checked, DEFAULTS.osdShowHighLoot);
for (const id of ['zoom', 'markerSize', 'osdOpacity']) {
  assert.equal(controls.get(id).value, DEFAULTS[id]);
}
assert.equal(controls.get('positionLimit').value, '0');
assert.deepEqual(app.camera, { u: 0, v: 0.75 });

const RealDate = Date;
try {
  globalThis.Date = class extends RealDate {
    constructor() { super('2026-12-31T16:02:03Z'); }
  };
  updateBeijingTime();
  assert.equal(controls.get('beijingTime').textContent, '2027-01-01 00:02:03');
} finally {
  globalThis.Date = RealDate;
}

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

globalThis.history = {
  state: { tab: 'settings' },
  replaceState(state, title, url) {
    assert.equal(state, this.state);
    globalThis.location = new URL(url, location.href);
  }
};
globalThis.location = new URL('http://localhost/?room=gamma&token=legacy&token=other#tab=1');
const legacy = await import('../web/js/ui.js?legacy');
await legacy.poll();
assert.equal(request.url, '/api/state?room=gamma');
assert.equal(request.options.headers.Authorization, 'Bearer legacy');
assert.equal(location.search, '?room=gamma');
assert.equal(location.hash, '#tab=1&token=legacy');
globalThis.location = new URL('http://localhost/?token=legacy#token=preferred');
const mixed = await import('../web/js/ui.js?mixed');
assert.equal(mixed.ACCESS_TOKEN, 'preferred');
assert.equal(location.search, '');
assert.equal(location.hash, '#token=preferred');
console.log('PASS: web config validation, Beijing clock, token migration and anonymous requests');
