// Diagnostyka na stronie pilota: po rozwinięciu sekcji listy pobierają się od razu i jednym zapytaniem.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const kod = fs.readFileSync(path.join(__dirname, '..', '..', 'firmware', 'pilot', 'pilot.js'), 'utf8').replace(/\r\n/g, '\n');
const od = kod.indexOf('let ostatniaDiagnostyka');
const do_ = kod.indexOf('async function odswiezStan');
assert.ok(od > 0 && do_ > od, 'funkcje Diagnostyki przed odswiezStan');
assert.match(kod, /\$\('sekcja-diagnostyki'\)\.addEventListener\('toggle', poRozwinieciuDiagnostyki\)/);

const sekcja = { open: false };
const zapytania = [];
let rysowania = 0;
const swiat = {
  $: (id) => (assert.equal(id, 'sekcja-diagnostyki'), sekcja),
  wyslij: (adres) => new Promise((ok, blad) => zapytania.push({ adres, ok: (dane) => ok({ json: async () => dane }), blad })),
  pokazDiagnostyke: () => { rysowania += 1; },
  sparowany: true,
  pilotWstrzymany: false,
  stan: { jasnosc: 50, dziennik: ['stary'] },
};
vm.createContext(swiat);
vm.runInContext(kod.slice(od, do_), swiat);

(async () => {
  await swiat.poRozwinieciuDiagnostyki();  // zwinięta: nic
  assert.equal(zapytania.length, 0);

  sekcja.open = true;
  const pierwsze = swiat.poRozwinieciuDiagnostyki();
  const drugie = swiat.poRozwinieciuDiagnostyki();  // szybkie zwiń i rozwiń w trakcie pobierania
  assert.equal(zapytania.length, 1, 'jedno zapytanie naraz');
  assert.equal(zapytania[0].adres, '/api/diagnostyka');
  zapytania[0].ok({ dziennik: ['nowy'] });
  await Promise.all([pierwsze, drugie]);
  assert.deepEqual([...swiat.stan.dziennik], ['nowy'], 'świeże listy zastępują stare');
  assert.equal(swiat.stan.jasnosc, 50);
  assert.ok(rysowania >= 1);

  const poBledzie = swiat.poRozwinieciuDiagnostyki();  // blokada zwolniona po sukcesie
  assert.equal(zapytania.length, 2);
  zapytania[1].blad(new Error('brak sieci'));
  await poBledzie;
  swiat.poRozwinieciuDiagnostyki();  // i po błędzie
  assert.equal(zapytania.length, 3);

  console.log('Diagnostyka: pobranie od razu po rozwinięciu, bez podwójnych zapytań');
})().catch((e) => { console.error(e); process.exit(1); });