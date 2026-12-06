// Odczyt z prywatnego repo (sim/web/prywatne.js) na udawanych odpowiedziach: bez sieci i bez prawdziwych tokenów.
//   node tests/sim/prywatne.mjs
import assert from 'node:assert/strict';
import { ADRES, ADRES_KALENDARZ, ADRES_SPOLKI, pamiec, pobierzPrywatne } from '../../sim/web/prywatne.js';
import { wczytajDodatkowe } from '../../sim/web/zrodla.js';

const TOKEN = 'udawany-token-do-testu';
const odpowiedz = (status, tekst = '', naglowki = {}) => ({
  ok: status >= 200 && status < 300,
  status,
  text: async () => tekst,
  headers: { get: (n) => naglowki[n] ?? null },
});

let zapytanie;
const dobre = await pobierzPrywatne(TOKEN, async (adres, opcje) => {
  zapytanie = { adres, opcje };
  return odpowiedz(200, '{"wersja":2}');
});
assert.deepEqual(dobre, { stan: 'ok', tekst: '{"wersja":2}' });
assert.equal(zapytanie.adres, ADRES);
assert.ok(ADRES.startsWith('https://api.github.com/') && !zapytanie.adres.includes(TOKEN), 'token nie może być w adresie');
assert.equal(zapytanie.opcje.headers.Authorization, 'Bearer ' + TOKEN);
assert.equal(zapytanie.opcje.headers.Accept, 'application/vnd.github.raw+json');

const przypadki = [
  [odpowiedz(401), 'brak-dostepu'],
  [odpowiedz(403, '', { 'x-ratelimit-remaining': '4999' }), 'brak-dostepu'],
  [odpowiedz(403, '', { 'x-ratelimit-remaining': '0' }), 'blad'],
  [odpowiedz(429), 'blad'],
  [odpowiedz(404), 'brak-dostepu'],
  [odpowiedz(502), 'blad'],
];
for (const [o, stan] of przypadki) {
  const w = await pobierzPrywatne(TOKEN, async () => o);
  assert.equal(w.stan, stan, 'HTTP ' + o.status);
  assert.ok(!w.opis.includes(TOKEN));
}
const bezSieci = await pobierzPrywatne(TOKEN, async () => { throw new TypeError('nagłówek ' + TOKEN); });
assert.equal(bezSieci.stan, 'blad');
assert.ok(!bezSieci.opis.includes(TOKEN), 'treść błędu nie może trafić do komunikatu');

// Bez tokenu w ogóle nie pytamy.
const bezTokenu = await pobierzPrywatne('', async () => assert.fail('zapytanie bez tokenu'));
assert.equal(bezTokenu.stan, 'brak-dostepu');

// Pamięć przeglądarki, także taka, która rzuca wyjątkami.
const dane = new Map();
const p = pamiec({ getItem: (k) => dane.get(k) ?? null, setItem: (k, v) => dane.set(k, v), removeItem: (k) => dane.delete(k) });
assert.ok(p.zapiszToken('  ' + TOKEN + '\n'));
assert.equal(p.token(), TOKEN);
p.zapiszPlik('plik');
p.zapiszToken('');
assert.deepEqual([p.token(), p.plik()], ['', 'plik'], 'usunięcie tokenu zostawia ostatni plik');
const zepsuta = pamiec({ getItem: () => { throw new Error('x'); }, setItem: () => { throw new Error('x'); } });
assert.deepEqual([zepsuta.token(), zepsuta.zapiszToken('a')], ['', false]);

// Pliki dodatkowe (WIG20 i MAG 7, kalendarz, heat): z tokenem idą z prywatnego repo, token tylko w nagłówku; bez tokenu
// nic prywatnego nie jest pobierane, a źródłem jest plik publikowany albo przykładowy z paczki.
{
  const wczytane = [];
  const rdzen = { wczytajSpolki: (t) => wczytane.push(['spolki', t]), wczytajKalendarz: (t) => wczytane.push(['kalendarz', t]),
    wczytajHeat: (t) => wczytane.push(['heat', t]) };
  const zapytania = [];
  const pobierz = async (adres, opcje) => {
    zapytania.push({ adres, naglowki: opcje?.headers ?? {} });
    if (adres === ADRES_SPOLKI) return odpowiedz(200, '{"mock":false,"wig20":{}}');
    if (adres === ADRES_KALENDARZ) return odpowiedz(404);
    if (adres.endsWith('paczka/kalendarz.json')) return odpowiedz(200, '{"mock":true}');
    if (adres.endsWith('paczka/heatmapy.json')) return odpowiedz(200, '{"podglad":true}');
    return odpowiedz(404);
  };
  const magazyn = (token) => ({ getItem: (k) => (k === 'tablica-led-token' ? token : null), setItem() {}, removeItem() {} });
  const opcje = { podstawa: 'https://x/', paczka: 'https://x/paczka/', pobierz };

  let wynik = await wczytajDodatkowe(rdzen, { ...opcje, magazyn: magazyn(TOKEN) });
  assert.deepEqual(wynik.map((w) => [w.plik, w.skad, w.rodzaj]), [
    ['spolki.json', 'prywatne', 'prawdziwe'], ['kalendarz.json', 'paczka', 'mock'], ['heatmapy.json', 'paczka', 'podglad']]);
  for (const z of zapytania) assert.ok(!z.adres.includes(TOKEN), 'token w adresie');
  assert.equal(zapytania.find((z) => z.adres === ADRES_SPOLKI).naglowki.Authorization, 'Bearer ' + TOKEN);
  assert.ok(zapytania.filter((z) => !z.adres.startsWith('https://api.github.com/')).every((z) => !z.naglowki.Authorization),
    'token poszedł poza api.github.com');

  zapytania.length = 0;
  wynik = await wczytajDodatkowe(rdzen, { ...opcje, magazyn: magazyn('') });
  assert.ok(zapytania.every((z) => !z.adres.startsWith('https://api.github.com/')), 'bez tokenu nic prywatnego');
  assert.equal(wynik[0].skad, 'brak', 'spolki bez tokenu i bez przykładu w tym teście');
}

console.log('odczyt z prywatnego repo: wszystko zgodne');
