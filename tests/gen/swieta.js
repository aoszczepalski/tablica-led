// Dane dla testów ekranu F5 (tests/test_swieta.cpp):
//   node tests/gen/swieta.js <katalog wyjściowy>
// swieta.tsv: dla każdego wzorca niebo policzone kodem makiety (żeby porównać samo rysowanie
// dioda po diodzie). swieta_niebo.tsv: niebo makiety w pokazach z całego sezonu, do sprawdzenia
// astronomii rdzenia.
const fs = require('fs');
const path = require('path');
process.env.TZ = 'Europe/Warsaw';
const { KORZEN } = require('../../tools/mock/dane_makiet');
const { zaladuj } = require('../../tools/podglad/makieta_f5');

const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });
const { scena, astro } = zaladuj();
const LAT = 52.2297, LON = 21.0122;
const RODZAJ = { pogodnie: 0, przejasnienia: 1, zachmurzenie: 2, snieg: 3, deszcz: 4, mgla: 5 };
const SANIE = { brak: 0, 'co jakis czas': 1, 'bez przerwy': 2 };

const niebo = (utc) => {
  const s = astro.sky(utc, LAT, LON);
  const obiekty = s.planets.concat(s.stars);
  return [s.sun.az, s.sun.alt, s.moon.az, s.moon.alt, s.moon.k, s.moon.el, LAT, obiekty.length,
    ...obiekty.flatMap((o) => [o.az, o.alt, o.mag, parseInt(o.col.slice(1), 16), o.planet ? 1 : 0, o.name === 'Plejady' ? 1 : 0])];
};

const przypadki = JSON.parse(fs.readFileSync(path.join(KORZEN, 'tests', 'golden', 'przypadki.json'), 'utf8'))
  .filter((p) => p.makieta === 'F5_niebo_geochron');
const linie = przypadki.map((p) => {
  const utc = Date.parse(p.czas_ekranu_utc), d = new Date(utc);
  const pogoda = p.przelaczniki.pogoda ?? 'pogodnie', t = p.przelaczniki.t ?? 21000;
  const stan = scena.stateFor(d.getFullYear(), d.getMonth(), d.getDate(), d.getHours(), d.getMinutes(), d.getSeconds(),
    t, pogoda, 'zamieniony', 'brak');
  return [p.nazwa, utc, t, RODZAJ[pogoda], SANIE[p.przelaczniki.sanie ?? 'brak'], stan.wx.T, ...niebo(utc)].join('\t');
});
fs.writeFileSync(path.join(wyjscie, 'swieta.tsv'), linie.join('\n') + '\n');

// Pokazy F5: co 30 minut od 7:00 do 21:30, od 1.12 do 6.01.
const pokazy = [];
for (let dzien = 0; dzien < 37; dzien++) {
  for (let m = 7 * 60; m <= 21 * 60 + 30; m += 30) {
    const utc = Date.UTC(2026, 11, 1 + dzien, 0, m - 60);
    pokazy.push([utc, ...niebo(utc)].join('\t'));
  }
}
fs.writeFileSync(path.join(wyjscie, 'swieta_niebo.tsv'), pokazy.join('\n') + '\n');
console.log(`ekran swiateczny: ${linie.length} wzorcow, ${pokazy.length} pokazow do sprawdzenia nieba`);
