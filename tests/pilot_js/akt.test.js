// Sekcja "Aktualizacja programu" (C2): co widać na każdym etapie, blokada przy niepotwierdzonej wersji, kod tylko
// z cyfr, polecenia i to, że strona nie ma jak wysłać pliku ani adresu.
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const korzen = path.join(__dirname, '..', '..');
const czytaj = (p) => fs.readFileSync(path.join(korzen, p), 'utf8');
const kod = czytaj('firmware/pilot/akt.js');
const html = czytaj('firmware/pilot/index.html');

function element(id) {
  return {
    id, value: '', textContent: '', className: '', hidden: false, disabled: false, open: false, children: [], handlers: {},
    addEventListener(nazwa, f) { this.handlers[nazwa] = f; },
    replaceChildren(...c) { this.children = c; },
  };
}

function strona(odpowiedzi) {
  const elementy = {};
  const $ = (id) => (elementy[id] ||= element(id));
  const wyslane = [];
  let tik = null;
  const context = {
    $, console,
    stan: { wersja: 'abc1234', aktualizacjaCzeka: false },
    sparowany: true,
    zaplanujStan: () => {},
    wyslij: async (adres, metoda = 'GET') => {
      wyslane.push([metoda, adres]);
      if (adres === '/api/akt') return { ok: true, json: async () => odpowiedzi.akt };
      return odpowiedzi.polecenie || { ok: true, json: async () => ({ ok: true }) };
    },
    setInterval: (f) => { tik = f; },
    document: { hidden: false, getElementById: (id) => $(id), createElement: (z) => element(z) },
  };
  vm.createContext(context);
  vm.runInContext(kod, context);
  return { context, $, wyslane, tik: () => tik(), model: vm.runInContext('AKT_MODEL', context) };
}

const czekaj = () => new Promise((r) => setTimeout(r, 10));
const M = strona({ akt: { s: 0 } }).model;
const s = { wersja: 'abc1234', aktualizacjaCzeka: false, doPotwierdzeniaS: 0, powrot: false, odStartuS: 4000 };
const dost = { s: 2, e: '', pct: 0, kodS: 0, za: 0, blok: 0, sym: 0, w: 'def5678', num: 11, roz: 1900000, sha: '9f2c41...e07a', nowsza: 1, data: '2026-12-07T10:00:00Z', opis: 'Test' };

// Etapy: bez sprawdzenia nie ma karty, po sprawdzeniu jest i można instalować.
let w = M.widok({ s: 0 }, s, '');
assert.equal(w.karta, null);
assert.equal(w.mozeInstalowac, false);
assert.equal(w.mozeSprawdzic, true);
w = M.widok(dost, s, '');
assert.equal(w.karta.wersja, 'def5678');
assert.equal(w.karta.data, '7.12.2026');
assert.equal(w.karta.rozmiar, '1,81 MB');
assert.equal(w.mozeInstalowac, true);
assert.equal(w.sym, false);
assert.equal(M.widok({ ...dost, sym: 1 }, s, '').sym, true);
assert.match(M.widok({ ...dost, s: 3, nowsza: 0, w: 'abc1234' }, s, '').komunikat, /najnowszą/);
w = M.widok({ ...dost, s: 4, nowsza: 0 }, s, '');
assert.match(w.komunikat, /starsze/);
assert.equal(w.karta, null);

// Blokada, gdy bieżąca wersja czeka na potwierdzenie: nie da się zainstalować, nie pokazuje kodu.
w = M.widok({ ...dost, kodS: 40 }, { ...s, aktualizacjaCzeka: true, doPotwierdzeniaS: 192 }, '');
assert.equal(w.mozeInstalowac, false);
assert.equal(w.kod, 0);
assert.match(w.ostrz, /3:12/);
assert.equal(M.widok({ ...dost, za: 90 }, s, '').mozeInstalowac, false);
assert.equal(M.widok({ ...dost, kodS: 54 }, s, '').kod, 54);

// Postęp: kolejność kroków i to, do kiedy można przerwać.
const kroki = [5, 6, 7, 8, 9].map((etap) => M.widok({ ...dost, s: etap, pct: 43 }, s, '').postep);
assert.deepEqual(kroki.map((p) => p.krok), [0, 0, 1, 2, 3]);
assert.deepEqual(kroki.map((p) => p.przerwij), [true, true, true, false, false]);
assert.equal(kroki[2].pct, 43);
assert.equal(kroki[3].pct, 100);
assert.match(kroki[2].opis, /zgaszone/);

// Błędy: każdy kod błędu z firmware ma swój polski tekst z prefiksem i mówi, że nic się nie zmieniło.
const zrodlo = czytaj('firmware/logika/aktualizacja.cpp');
const kodyBledow = [...zrodlo.slice(zrodlo.indexOf('updateErrorCode('), zrodlo.indexOf('updateReplyHttp(')).matchAll(/return "(\w+)";/g)].map((m) => m[1]);
assert.ok(kodyBledow.length >= 17, 'lista kodów błędów');
for (const e of kodyBledow) {
  const v = M.widok({ ...dost, s: 10, e, pct: 43, blok: 14 }, s, '');
  if (e === 'przerwane') { assert.match(v.komunikat, /Przerwano/); continue; }
  assert.match(v.blad, /^Błąd: .*Nic nie zostało zmienione/, e);
  assert.ok(!v.blad.includes('operacja się nie udała'), 'brak tekstu dla błędu ' + e);
}
assert.match(M.widok({ ...dost, s: 10, e: 'zerwane', pct: 43 }, s, '').blad, /przy 43%/);
const kodyOdmow = [...zrodlo.slice(zrodlo.indexOf('updateReplyCode('), zrodlo.indexOf('UpdateController::busy')).matchAll(/return "(\w+)";/g)].map((m) => m[1]);
for (const k of kodyOdmow) if (k !== 'ok' && k !== 'zle_polecenie') assert.notEqual(M.odmowa(k), 'Tablica odrzuciła polecenie.', k);

// Po restarcie: nowa wersja czeka, potem potwierdzona; powrót do starej to błąd.
assert.match(M.widok({ s: 0 }, { ...s, wersja: 'def5678', aktualizacjaCzeka: true, doPotwierdzeniaS: 300 }, 'def5678').ostrz, /czeka na potwierdzenie/);
assert.match(M.widok({ s: 0 }, { ...s, wersja: 'def5678' }, 'def5678').komunikat, /^OK:/);
assert.match(M.widok({ s: 0 }, { ...s, powrot: true, odStartuS: 60 }, 'def5678').blad, /wróciła/);
assert.match(M.widok({ s: 0 }, s, 'def5678').komunikat, /Czekam/);

// Kod: same cyfry, najwyżej cztery.
assert.equal(M.tylkoCyfry('12a3 45'), '1234');

// Strona nie ma jak wysłać pliku ani adresu.
const sekcja = html.slice(html.indexOf('id="akt-sek"'), html.indexOf('<summary>Diagnostyka'));
assert.ok(sekcja.includes('akt-kod'));
assert.ok(!/type="file"|type="url"|<form/.test(sekcja));
assert.ok(!/https?:/.test(kod));

(async () => {
  const odpowiedzi = { akt: dost };
  const p = strona(odpowiedzi);
  p.$('akt-sprawdz').handlers.click();
  await czekaj();
  assert.deepEqual(p.wyslane[0], ['POST', '/api/polecenie?c=aktsprawdz']);
  assert.deepEqual(p.wyslane[1], ['GET', '/api/akt']);
  assert.equal(p.$('akt-nowa').hidden, false);
  assert.equal(p.$('akt-kod-blok').hidden, true);
  odpowiedzi.akt = { ...dost, kodS: 60 };
  p.$('akt-instaluj').handlers.click();
  await czekaj();
  assert.ok(p.wyslane.some(([m, a]) => m === 'POST' && a === '/api/polecenie?c=aktkod&v=11'));
  assert.equal(p.$('akt-kod-blok').hidden, false);
  p.$('akt-kod').value = '48';
  const ile = p.wyslane.length;
  p.$('akt-kod-ok').handlers.click();
  await czekaj();
  assert.equal(p.wyslane.length, ile, 'dwóch cyfr nie wysyłamy');
  assert.match(p.$('akt-blad').textContent, /cztery cyfry/);
  p.$('akt-kod').value = '4821';
  odpowiedzi.akt = { ...dost, s: 7, pct: 43 };
  p.$('akt-kod-ok').handlers.click();
  await czekaj();
  assert.ok(p.wyslane.some(([, a]) => a === '/api/polecenie?c=aktinstaluj&v=11&kod=4821'));
  assert.equal(p.$('akt-postep').hidden, false);
  assert.equal(p.$('akt-nowa').hidden, true);
  assert.equal(p.$('akt-pasek').value, 43);
  p.$('akt-przerwij').handlers.click();
  await czekaj();
  assert.ok(p.wyslane.some(([, a]) => a === '/api/polecenie?c=aktprzerwij'));
  // Zła odpowiedź tablicy pokazuje powód po polsku.
  odpowiedzi.akt = dost;
  odpowiedzi.polecenie = { ok: false, json: async () => ({ kod: 'za_czesto' }) };
  p.$('akt-sprawdz').handlers.click();
  await czekaj();
  assert.match(p.$('akt-blad').textContent, /Za często/);
  // Zwinięta sekcja i nic w toku: strona nie pyta tablicy.
  const q = strona({ akt: { s: 0 } });
  q.tik();
  await czekaj();
  assert.equal(q.wyslane.length, 0);
  q.$('akt-sek').open = true;
  q.tik();
  await czekaj();
  assert.deepEqual(q.wyslane, [['GET', '/api/akt']]);
  console.log('aktualizacja w pilocie: OK');
})().catch((e) => { console.error(e); process.exit(1); });
