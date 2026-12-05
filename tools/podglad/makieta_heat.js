// Makieta heat map (4 plansze): rysuje 128x64 czcionkami z design/finalna/zrodla_js/core.js.
//   node tools/podglad/makieta_heat.js uklad.json   ->  na stdout: [{nazwa, px:[128*64 kolorow #rrggbb albo null]}, ...]
// Wejście przygotowuje tools/podglad/heat_makieta.py (układ z pipeline/heat.py). Reguły etykiet (decyzja właściciela, 5.12.2026):
// dwie linie (nazwa F5 i zmiana F3), gdy kafelek mieści tekst z 1 diodą marginesu i ma co najmniej 13 wierszy; jedna linia
// (nazwa F5) od 7 wierszy; gdy się nie mieści, krótszy alias; mniejsze bez napisu. Etykieta czarna na pastelach, biała na ciemnych.
const fs = require('fs');
const { wczytajRdzen } = require('./rdzen_makiety');
const c = wczytajRdzen();

// Znak & (do dodania w czcionkach rdzenia, decyzja właściciela 5.12.2026): w makiecie dopisany tutaj.
c.F5['&'] = ['.##..', '#..#.', '#..#.', '.##..', '#.#.#', '#..#.', '.##.#'];
c.F3['&'] = ['.#.', '#.#', '.#.', '#.#', '.##'];

const BEZ = '#b09a7a', NIEBIESKI = '#5ab4ff', BURSZTYN = '#ffb000', SEKUNDY = '#3a7fc0';

function fmtZmiana(z) {
  const a = Math.abs(z);
  return (z < 0 ? '-' : '+') + (a >= 100 ? a.toFixed(0) : a.toFixed(1));
}

function etykieta(fb, k) {
  const kolor = k.ciemny ? '#000000' : '#ffffff';
  const vw = k.w - 1, vh = k.h - 1;  // widoczny obszar: bez czarnej linii po prawej i na dole
  const zmiana = fmtZmiana(k.zmiana);
  for (const nazwa of k.aliasy) {
    const wN = c.textW(nazwa, c.F5), wZ = c.textW(zmiana, c.F3);
    if (vh >= 13 && vw >= Math.max(wN, wZ) + 2) {
      const y0 = k.y + Math.floor((vh - 13) / 2);
      c.textC(fb, k.x + vw / 2, y0, nazwa, c.F5, kolor);
      c.textC(fb, k.x + vw / 2, y0 + 8, zmiana, c.F3, kolor);
      return 2;
    }
    if (vh >= 7 && vw >= wN + 2) {
      c.textC(fb, k.x + vw / 2, k.y + Math.floor((vh - 7) / 2), nazwa, c.F5, kolor);
      return 1;
    }
  }
  // Mały kafelek: nazwa małą czcionką (F3, 5 wierszy z 1 diodą marginesu), od pełnego aliasu do krótszych.
  for (const nazwa of k.aliasy) {
    if (vh >= 7 && vw >= c.textW(nazwa, c.F3) + 2) {
      c.textC(fb, k.x + vw / 2, k.y + Math.floor((vh - 5) / 2), nazwa, c.F3, kolor);
      return 3;
    }
  }
  return 0;
}

function plansza(p) {
  const fb = c.make(128, 64);
  c.text(fb, 0, 0, p.nazwa, c.F5, NIEBIESKI);
  c.text(fb, c.textW(p.nazwa, c.F5) + 4, 2, p.dominacja, c.F3, BURSZTYN);
  const xZegar = 127 - c.textW(p.zegar, c.F5) - c.textW(p.sekundy, c.F3) - 2;
  c.text(fb, xZegar, 0, p.zegar, c.F5, NIEBIESKI);
  c.text(fb, xZegar + c.textW(p.zegar, c.F5) + 2, 2, p.sekundy, c.F3, SEKUNDY);
  c.text(fb, 0, 8, p.kursy, c.F3, BEZ);
  c.textR(fb, 127, 8, p.data, c.F3, BEZ);
  for (const k of p.kafelki) c.rect(fb, k.x, k.y, k.w - 1, k.h - 1, k.kolor);
  const oznaczone = { 0: 0, 1: 0, 2: 0, 3: 0 };
  const wielkie = [];
  for (const k of p.kafelki) {
    const e = etykieta(fb, k);
    oznaczone[e]++;
    if (e === 0 && k.w * k.h >= 0.02 * 111 * 50) wielkie.push(k.alias);  // kafelek powyżej 2% pola bez napisu
  }
  oznaczone.bez_napisu_powyzej_2proc = wielkie;
  p.skala.forEach((kol, i) => c.rect(fb, 124, 14 + i, 4, 1, kol));
  c.textR(fb, 122, 14, '+10', c.F3, BEZ);
  c.textR(fb, 122, 36, '0', c.F3, BEZ);
  c.textR(fb, 122, 58, '-10', c.F3, BEZ);
  return { nazwa: p.nazwa, px: fb.px, etykiety: oznaczone, kafelkow: p.kafelki.length };
}

const wejscie = JSON.parse(fs.readFileSync(process.argv[2], 'utf8'));
process.stdout.write(JSON.stringify(wejscie.map(plansza)));
