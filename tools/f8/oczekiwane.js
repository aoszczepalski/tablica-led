// Liczy tests/f8/oczekiwane.json z makiety w trybie nagrania: co sekundę (od 0,5 s) patrzy, jakim
// rodzajem jest rysowany każdy samolot i które napisy widać.
//   node tools/f8/oczekiwane.js [makieta.html] [wynik.json]
process.env.TZ = 'Europe/Warsaw';
const fs = require('fs');
const path = require('path');
const { zaladuj, DOMYSLNA } = require('../podglad/makieta_f8');

const plik = process.argv[2] ?? DOMYSLNA;
const wynik = process.argv[3] ?? path.join(__dirname, '..', '..', 'tests', 'f8', 'oczekiwane.json');
const CHWILA = Date.parse('2026-12-01T13:00:00Z');

const zrodlo = fs.readFileSync(plik, 'utf8').replace(/\r\n/g, '\n');
const HAK = 'const NG = nagr ? zNagrania() : null;';
if (zrodlo.split(HAK).length !== 2) throw new Error('Makieta F8 sie zmienila (brak miejsca na odczyt wynikow)');
const kopia = path.join(require('os').tmpdir(), 'f8_oczekiwane.dc.html');
fs.writeFileSync(kopia, zrodlo.replace(HAK, () => HAK + ' this.__NG = NG;'));

const typy = {}, napisy = {};
const dopisz = (mapa, klucz, t) => { if (!mapa[klucz]) mapa[klucz] = [t, t]; else mapa[klucz][1] = t; };
for (let k = 0; k < 800; k++) {
  const t = k + 0.5;
  const c = zaladuj(kopia, CHWILA, { samoloty: 'nagranie 01.12', pora: 'dzien', t });
  c.renderVals();
  const NG = c.__NG;
  for (const p of NG.lista) dopisz(typy, `${p.znak}|${p.typ}`, t);
  for (const z of NG.zd.slice(0, 2)) {
    // Ten sam warunek widoczności co przy rysowaniu napisu.
    const jas = z.wiek < 1.2 ? (Math.floor(z.wiek * 6) % 2 ? 1 : 0.25) : z.wiek > 10 ? Math.max(0, (12 - z.wiek) / 2) : 1;
    if (jas >= 0.08) dopisz(napisy, `${z.lot[0]}|${z.lot[1]}|${z.typ}`, t);
  }
}
fs.unlinkSync(kopia);
const stare = fs.existsSync(wynik) ? JSON.parse(fs.readFileSync(wynik, 'utf8')) : {};
const posortowane = (m) => Object.fromEntries(Object.entries(m).sort((a, b) => a[1][0] - b[1][0] || a[1][1] - b[1][1]));
fs.writeFileSync(wynik, JSON.stringify({ ...stare, typy: posortowane(typy), napisy: posortowane(napisy) }, null, 1) + '\n');
console.log(`oczekiwane: ${Object.keys(typy).length} rodzajow, ${Object.keys(napisy).length} napisow -> ${wynik}`);
