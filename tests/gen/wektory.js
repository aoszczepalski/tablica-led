// Wektory testowe liczone oryginalnym kodem makiet (core.js). Rdzeń C++ musi dać to samo.
//   node tests/gen/wektory.js <katalog wyjściowy>
// format.tsv  formatowanie liczb i godzin
// sceny.tsv   operacje rysowania, sceny.rgb  klatki 128x64 RGB po każdej scenie
const fs = require('fs');
const path = require('path');
const { wczytajRdzen } = require('../../tools/podglad/rdzen_makiety');

const L = wczytajRdzen();
const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });

// Deterministyczny generator losowy (mulberry32).
let ziarno = 20261129;
const los = () => {
  ziarno = (ziarno + 0x6d2b79f5) | 0;
  let t = Math.imul(ziarno ^ (ziarno >>> 15), 1 | ziarno);
  t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
  return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
};
const calk = (a, b) => a + Math.floor(los() * (b - a + 1));
const wybierz = (tab) => tab[calk(0, tab.length - 1)];

// ---------- formatowanie ----------
const format = [];
const liczby = [0, -0.001, 0.001, 1.005, -1.005, 2.675, 0.125, -0.125, 0.375, 0.005, -0.005, 0.004, 99999.995, 4, -0.18, 38, 11.2];
for (let i = -3000; i <= 3000; i++) liczby.push(i / 1000, i / 800, i / 80, i / 8, i / 20);
for (let i = 0; i < 4000; i++) liczby.push((los() - 0.5) * Math.pow(10, calk(-3, 6)));
for (const v of liczby) {
  format.push(['fmt2', String(v), L.fmt2(v)]);
  for (const d of [0, 1, 2]) format.push(['sgn', String(v), d, L.sgn(v, d)]);
}
const minuty = [0, 1, 59, 60, 1439, 1440, 1441, -1, -0.5, -1.5, 0.5, 719.5, 1439.5, -1440, -1441, 100000.25];
for (let i = -600; i <= 600; i++) minuty.push(i * 4.5);
for (let i = 0; i < 1000; i++) minuty.push((los() - 0.5) * 20000);
for (const x of minuty) format.push(['hm', String(x), L.hm(x)]);
fs.writeFileSync(path.join(wyjscie, 'format.tsv'), format.map((w) => w.join('\t')).join('\n') + '\n');

// ---------- sceny ----------
const sceny = [];
const klatki = [];
let fb = null;
const kolor = (c) => c.slice(1);
const losKolor = () => '#' + calk(1, 0xffffff).toString(16).padStart(6, '0');
const czcionki = { 5: L.F5, 3: L.F3 };

function koniec() {
  if (!fb) return;
  const buf = Buffer.alloc(128 * 64 * 3);
  fb.px.forEach((c, i) => { if (c) buf.write(c.slice(1), i * 3, 'hex'); });
  klatki.push(buf);
  fb = null;
}
function scena(nazwa) { koniec(); fb = L.make(128, 64); sceny.push(['scena', nazwa]); }

// Napis zawsze na końcu linii (może być pusty).
function napis(f, x, y, s, c, sc = 1, wyrownanie = 'L') {
  const fn = { L: L.text, R: L.textR, C: L.textC }[wyrownanie];
  const wynik = fn(fb, x, y, s, czcionki[f], c, sc);
  sceny.push(['text', wyrownanie, f, x, y, kolor(c), sc, wynik, L.textW(s, czcionki[f], sc), s]);
}
const prostokat = (x, y, w, h, c) => { L.rect(fb, x, y, w, h, c); sceny.push(['rect', x, y, w, h, kolor(c)]); };
const punkt = (x, y, c) => { L.set(fb, x, y, c); sceny.push(['set', x, y, kolor(c)]); };
const strzalka = (x, y, d, a, b, c) => { L.arrow(fb, x, y, d, a, b, c); sceny.push(['arrow', x, y, String(d), kolor(a), kolor(b), kolor(c)]); };
const flaga = (x, y, kod) => { L.flag(fb, x, y, kod); sceny.push(['flag', x, y, kod]); };
const ikona = (x, y, n) => { L.icon(fb, x, y, n); sceny.push(['icon', x, y, n]); };

// Sceny wzorcowe (nazwy zaczynają się od "wzor_", test zapisuje je jako obrazki).
function wszystkieZnaki(nazwa, f, wiersz, c) {
  scena(nazwa);
  let x = 0, y = 0;
  for (const ch of [...Object.keys(czcionki[f]).sort(), '°']) {
    if (ch === ' ') continue;
    const w = L.textW(ch, czcionki[f]);
    if (x + w > 128) { x = 0; y += wiersz; }
    napis(f, x, y, ch, c);
    x += w + 2;
  }
  return y + wiersz;
}
let y = wszystkieZnaki('wzor_f5', 5, 9, '#e6e6e6');
napis(5, 0, y, '! BRAK: 10Y PL (STOOQ)', '#ff3b2f');
y = wszystkieZnaki('wzor_f3', 3, 7, '#5ab4ff');
napis(3, 0, y + 2, 'NOC ASTR. 17:32-05:18 -6° (50%)', '#7a7a7a');

scena('wzor_flagi');
Object.keys(L.FLAGS).forEach((kod, i) => {
  const x = (i % 8) * 16, yy = Math.floor(i / 8) * 12;
  flaga(x, yy, kod);
  napis(3, x + 8, yy, kod, '#7a7a7a');
});
flaga(112, 48, 'ZZ');  // nieznany kod: strefa euro

scena('wzor_ikony');
Object.keys(L.ICONS).forEach((n, i) => { ikona((i % 5) * 25, Math.floor(i / 5) * 12, n); napis(3, (i % 5) * 25, Math.floor(i / 5) * 12 + 8, n.toUpperCase(), '#7a7a7a'); });
[0.2, -0.2, 0, 0.004, -0.004, 0.0041, -0.0041].forEach((d, i) => strzalka(i * 8, 28, d, '#39ff6a', '#ff3b2f', '#4a4a4a'));
punkt(127, 63, '#ffffff'); punkt(128, 63, '#ff0000'); punkt(-1, 0, '#ff0000');

scena('nieznane_znaki');
napis(5, 0, 0, 'abc ABC', '#ffb000');
napis(5, 0, 9, 'ŻÓŁĆ ZAŻÓŁĆ', '#ffb000');
napis(3, 0, 18, 'X~{|}^_`@#&*=<>?;"Y', '#39ff6a');
napis(3, 0, 25, 'A😀B€C', '#39ff6a');
napis(5, 0, 32, '', '#ffffff');
napis(5, 60, 32, '', '#ffffff', 1, 'R');
napis(5, 60, 32, '', '#ffffff', 2, 'C');
napis(5, 0, 41, "-3° 25 925 046 617 KM $'!/", '#e6e6e6');

scena('przyciecie');
napis(5, -9, -3, 'PRZYCIETE 123', '#5ab4ff');
napis(5, 100, 60, 'DOLNY ROG', '#ffd23f');
napis(3, -40, 30, 'DALEKO W LEWO NAPIS', '#e6e6e6');
napis(5, 500, 500, 'POZA', '#ffffff');
flaga(-3, 20, 'PL'); flaga(125, 20, 'US'); flaga(60, -2, 'GB'); flaga(60, 62, 'JP');
ikona(-4, 40, 'sun'); ikona(124, 40, 'moon');
prostokat(-10, 50, 14, 3, '#ff3b2f'); prostokat(120, 52, 40, 40, '#39ff6a');
prostokat(40, 40, 0, 5, '#ffffff'); prostokat(40, 40, -3, 5, '#ffffff'); prostokat(40, 40, 5, -3, '#ffffff');
strzalka(-2, 10, 1, '#39ff6a', '#ff3b2f', '#4a4a4a'); strzalka(126, 62, -1, '#39ff6a', '#ff3b2f', '#4a4a4a');

scena('skala');
napis(5, 0, 0, '15:42', '#5ab4ff', 2);
napis(3, 0, 18, 'GPW -3°', '#e6e6e6', 3);
napis(5, 127, 40, '4.00', '#ffb000', 3, 'R');

scena('wyrownanie');
['I', 'AB', 'ABC', 'M.', '12:34', '-3°'].forEach((s, i) => {
  napis(5, 127, i * 9, s, '#e6e6e6', 1, 'R');
  napis(5, 40, i * 9, s, '#39ff6a', 1, 'C');
  napis(3, 70.5, i * 9, s, '#ffc400', 1, 'C');
  napis(3, 90, i * 9, s, '#ff9f43', 1, 'C');
});

// Sceny losowe.
const alfabet = [...new Set([...Object.keys(L.F5), ...Object.keys(L.F3), '°', 'a', 'Ł', '@'])];
for (let n = 0; n < 150; n++) {
  scena('losowa_' + n);
  for (let k = 0; k < 40; k++) {
    const x = calk(-20, 140), yy = calk(-10, 70);
    switch (calk(0, 6)) {
      case 0: case 1: {
        let s = '';
        for (let i = calk(0, 14); i > 0; i--) s += wybierz(alfabet);
        const w = wybierz(['L', 'R', 'C']);
        napis(wybierz([3, 5]), w === 'C' && los() < 0.5 ? x + 0.5 : x, yy, s, losKolor(), wybierz([1, 1, 1, 2]), w);
        break;
      }
      case 2: prostokat(x, yy, calk(-2, 30), calk(-2, 15), losKolor()); break;
      case 3: punkt(x, yy, losKolor()); break;
      case 4: strzalka(x, yy, wybierz([0, 0.003, 0.004, 0.005, -0.003, -0.004, -0.005, 3, -3]), losKolor(), losKolor(), losKolor()); break;
      case 5: flaga(x, yy, wybierz([...Object.keys(L.FLAGS), 'XX'])); break;
      default: ikona(x, yy, wybierz(Object.keys(L.ICONS)));
    }
  }
}
koniec();

fs.writeFileSync(path.join(wyjscie, 'sceny.tsv'), sceny.map((w) => w.join('\t')).join('\n') + '\n');
fs.writeFileSync(path.join(wyjscie, 'sceny.rgb'), Buffer.concat(klatki));
console.log('wektory: ' + format.length + ' formatowan, ' + klatki.length + ' scen, ' + sceny.length + ' operacji');
