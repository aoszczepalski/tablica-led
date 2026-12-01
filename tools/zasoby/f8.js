// Generuje dane ekranu F8 dla rdzenia: mapę, ulice, tory, miejsca, pasy i palety z makiety
// F8_Warszawa.dc.html oraz słownik miast z tools/f8/lotniska_pl.csv.
//   node tools/zasoby/f8.js            zapisuje core/assets/f8_gen.*
//   node tools/zasoby/f8.js --sprawdz  kończy błędem, gdy pliki w repo są nieaktualne
const fs = require('fs');
const path = require('path');
const { zaladuj, DOMYSLNA } = require('../podglad/makieta_f8');

const KORZEN = path.join(__dirname, '..', '..');
const sprawdz = process.argv.includes('--sprawdz');
const L = zaladuj(DOMYSLNA, Date.parse('2026-12-01T12:00:00Z'), {}).core();

const NAGLOWEK = '// WYGENEROWANE przez tools/zasoby/f8.js z design/finalna/F8_Warszawa.dc.html\n' +
  '// i tools/f8/lotniska_pl.csv. Nie edytować ręcznie. Mapa: (c) OpenStreetMap (ODbL), Natural Earth.\n';

const W = 128, H = 64;
if (L.MAPA.length !== W * H) throw new Error('Zly rozmiar mapy');
const komorki = [...L.MAPA].map((z) => z.charCodeAt(0) - 35);
if (komorki.some((v) => v < 0 || v > 127)) throw new Error('Wartosc mapy poza zakresem');

const wiersze = (lista, ile, f = String) => {
  const out = [];
  for (let i = 0; i < lista.length; i += ile) out.push('    ' + lista.slice(i, i + ile).map(f).join(', ') + ',');
  return out.join('\n');
};

function linie(nazwa, dane) {
  const punkty = [], odcinki = [];
  for (const d of dane) {
    odcinki.push([punkty.length, d.length]);
    for (const [x, y] of d) {
      if (!Number.isInteger(x) || !Number.isInteger(y) || x < -128 || x > 255 || y < -128 || y > 127) throw new Error(nazwa + ': punkt poza zakresem');
      punkty.push([x, y]);
    }
  }
  return `const F8Point k${nazwa}Points[] = {\n${wiersze(punkty, 10, ([x, y]) => `{${x}, ${y}}`)}\n};\n` +
    `const F8Line k${nazwa}Lines[] = {\n${wiersze(odcinki, 6, ([a, n]) => `{${a}, ${n}}`)}\n};\n` +
    `const int k${nazwa}Count = ${odcinki.length};\n`;
}

const kolor = (s) => {
  if (!/^#[0-9a-f]{6}$/.test(s)) throw new Error('Zly kolor ' + s);
  return `rgb(0x${s.slice(1)})`;
};
const PORY = ['swit', 'dzien', 'zmierzch', 'noc'];
const palety = PORY.map((n) => {
  const p = L.PORY[n];
  const para = (lista) => `{${lista.map(kolor).join(', ')}}`;
  const pola = [kolor(p.las), kolor(p.las2), para(p.pole), para(p.dom), kolor(p.dach), para(p.blok), para(p.centrum),
    ...[p.szklo, p.stare, p.rzeka, p.fala, p.ulica, p.most, p.lot, p.pas, p.tory, p.piasek].map(kolor)];
  return `    {${pola.join(', ')},\n     ${p.swiatla}, ${p.noc}},  // ${n}`;
});

const MIEJSCA = ['PKIN', 'VARSO', 'ZLOTA44', 'SPIRE', 'STADION', 'ZAMEK', 'WILANOW'];
const miejsca = MIEJSCA.map((n) => `    {${L.LM[n][0]}, ${L.LM[n][1]}},  // ${n}`);
const pasy = ['11', '29', '15', '33'].map((n) => `    {"${n}", ${L.RWY[n][0]}, ${L.RWY[n][1]}},`);

const slownik = fs.readFileSync(path.join(KORZEN, 'tools', 'f8', 'lotniska_pl.csv'), 'utf8').replace(/\r\n/g, '\n').trim().split('\n');
if (slownik.shift() !== 'icao;miasto') throw new Error('Zly naglowek slownika');
const miasta = slownik.map((l) => {
  const [kod, miasto] = l.split(';');
  if (!/^[A-Z0-9]{4}$/.test(kod) || !/^[A-Z0-9 .'-]{1,14}$/.test(miasto)) throw new Error('Zly wiersz slownika: ' + l);
  return [kod, miasto];
}).sort((a, b) => (a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0));
for (let i = 1; i < miasta.length; i++) if (miasta[i][0] === miasta[i - 1][0]) throw new Error('Powtorzony kod ' + miasta[i][0]);

const pliki = {
  'core/assets/f8_gen.h': NAGLOWEK + `#pragma once
#include <cstdint>

#include "../colors.h"

namespace tablica {
namespace gen {

// Dioda mapy: 3 młodsze bity gęstość, reszta rodzaj terenu.
extern const uint8_t kF8Map[${W * H}];

struct F8Point {
  int16_t x, y;
};
struct F8Line {
  uint16_t first, count;
};
extern const F8Point kF8RoadPoints[];
extern const F8Line kF8RoadLines[];
extern const int kF8RoadCount;
extern const F8Point kF8RailPoints[];
extern const F8Line kF8RailLines[];
extern const int kF8RailCount;

struct F8Palette {
  Rgb forest, forest2, field[2], house[2], roof, block[2], centre[2], glass, oldTown, river, wave, street, bridge,
      airfield, runway, rail, sand;
  double lights, night;
};
// świt, dzień, zmierzch, noc
extern const F8Palette kF8Palettes[4];

enum F8Landmark { kF8Palace, kF8Varso, kF8Zlota, kF8Spire, kF8Stadium, kF8Castle, kF8Wilanow, kF8LandmarkCount };
struct F8Place {
  double x, y;
};
extern const F8Place kF8Landmarks[kF8LandmarkCount];

struct F8Runway {
  const char* name;
  double x, y;  // próg, w diodach
};
extern const F8Runway kF8Runways[4];  // 11, 29, 15, 33

struct F8City {
  const char* icao;
  const char* name;
};
extern const F8City kF8Cities[];  // rosnąco według kodu
extern const int kF8CityCount;

}  // namespace gen
}  // namespace tablica
`,
  'core/assets/f8_gen.cpp': NAGLOWEK + `#include "f8_gen.h"

namespace tablica {
namespace gen {

const uint8_t kF8Map[${W * H}] = {
${wiersze(komorki, 24)}
};

${linie('F8Road', L.DROGI)}
${linie('F8Rail', L.TORY)}
const F8Palette kF8Palettes[4] = {
${palety.join('\n')}
};

const F8Place kF8Landmarks[kF8LandmarkCount] = {
${miejsca.join('\n')}
};

const F8Runway kF8Runways[4] = {
${pasy.join('\n')}
};

const F8City kF8Cities[] = {
${wiersze(miasta, 3, ([k, m]) => `{"${k}", "${m.replace(/"/g, '\\"')}"}`)}
};
const int kF8CityCount = ${miasta.length};

}  // namespace gen
}  // namespace tablica
`,
};

let nieaktualne = 0;
for (const [plik, tresc] of Object.entries(pliki)) {
  const cel = path.join(KORZEN, plik);
  if (sprawdz) {
    if (!fs.existsSync(cel) || fs.readFileSync(cel, 'utf8').replace(/\r\n/g, '\n') !== tresc) {
      console.error('nieaktualny: ' + plik);
      nieaktualne++;
    }
  } else {
    fs.writeFileSync(cel, tresc);
    console.log('zapisany: ' + plik);
  }
}
if (nieaktualne) process.exit(1);
if (sprawdz) console.log(`dane F8 zgodne z makieta (miast: ${miasta.length})`);
