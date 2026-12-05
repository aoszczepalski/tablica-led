// Transport strony pilota: kolejka poleceń, ciche ponawianie, brak błędu po 20 kliknięciach w 5 s.
// Uruchomienie: node tests/pilot_js/transport.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert');

const source = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.js'), 'utf8');

function element() {
  const target = { hidden: false, textContent: '', value: '', style: {}, dataset: {} };
  return new Proxy(target, {
    get(t, k) {
      if (k in t) return t[k];
      if (k === 'querySelector') return () => null;
      if (k === 'getContext') return () => new Proxy({}, { get: () => () => {} });
      return () => {};
    },
    set(t, k, v) { t[k] = v; return true; },
  });
}

async function scenario(failEvery) {
  let inFlight = 0, maxInFlight = 0, calls = 0, ok = 0;
  const log = [];
  const elements = {};
  const context = {
    console, setTimeout, clearTimeout, setInterval: () => 0, performance: { now: () => Date.now() },
    Intl, Uint8Array, ImageData: function () { this.data = new Uint8Array(128 * 64 * 4); },
    localStorage: { getItem: () => null, setItem: () => {} },
    confirm: () => true,
    document: {
      hidden: false,
      getElementById: (id) => (elements[id] = elements[id] || element()),
      querySelectorAll: () => [],
    },
    fetch: async (adres) => {
      calls++;
      const post = adres.startsWith('/api/polecenie');
      if (post) { inFlight++; maxInFlight = Math.max(maxInFlight, inFlight); }
      await new Promise((r) => setTimeout(r, 20));
      if (post) inFlight--;
      if (adres.startsWith('/api/stan') && !context.__stanOk) throw new TypeError('sieć');
      if (failEvery && calls % failEvery === 0) throw new TypeError('sieć');
      ok++;
      return { ok: true, status: 200, json: async () => ({}), arrayBuffer: async () => new ArrayBuffer(0) };
    },
  };
  context.window = context;
  vm.createContext(context);
  vm.runInContext(source.replace("'use strict';", ''), context);
  context.__stanOk = true;
  context.zaplanujStan = () => {};  // odczyt stanu ma osobny test; tu sprawdzamy tylko polecenia
  const start = Date.now();
  const results = [];
  for (let i = 0; i < 20; i++) {
    results.push(vm.runInContext(`polecenie('jasniej')`, context).then(() => 'ok', (e) => 'blad:' + e.message));
    await new Promise((r) => setTimeout(r, 250));
  }
  const all = await Promise.all(results);
  return { all, maxInFlight, elapsed: Date.now() - start, errorShown: elements.alarm && elements.alarm.textContent };
}

(async () => {
  const clean = await scenario(0);
  assert.ok(clean.all.every((r) => r === 'ok'), 'wszystkie polecenia przechodzą: ' + clean.all.join());
  assert.strictEqual(clean.maxInFlight, 1, 'polecenia idą jedno po drugim');
  // Co 7. zapytanie ginie w sieci: ponowienia ukrywają to przed użytkownikiem.
  const flaky = await scenario(7);
  assert.ok(flaky.all.every((r) => r === 'ok'), 'ciche ponowienia: ' + flaky.all.join());
  assert.ok(!flaky.errorShown, 'żadnego komunikatu o błędzie: ' + flaky.errorShown);
  console.log('transport pilota: 20 kliknięć w 5 s bez błędu (czysto i z gubieniem co 7. zapytania)');
})().catch((e) => { console.error(e); process.exit(1); });
