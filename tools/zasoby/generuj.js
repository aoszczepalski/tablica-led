// Generuje czcionki, flagi i ikony C++ z core.js, żeby nikt nie przepisywał ich ręcznie.
//   node tools/zasoby/generuj.js            zapisuje pliki
//   node tools/zasoby/generuj.js --sprawdz  kończy błędem, gdy pliki w repo są nieaktualne
const fs = require('fs');
const path = require('path');
const { KORZEN, CORE_JS, wczytajRdzen } = require('../podglad/rdzen_makiety');

const sprawdz = process.argv.includes('--sprawdz');
const L = wczytajRdzen();

const NAGLOWEK = '// WYGENEROWANE przez tools/zasoby/generuj.js z design/finalna/zrodla_js/core.js.\n' +
  '// Nie edytować ręcznie.\n';
const PIERWSZY = 0x20, OSTATNI = 0x5a;

const cstr = (s) => '"' + s.replace(/\\/g, '\\\\').replace(/"/g, '\\"') + '"';
const znak = (ch) => (ch === '\\' || ch === "'" ? "'\\" + ch + "'" : "'" + ch + "'");

function glif(wiersze, wysokosc, opis) {
  if (wiersze.length !== wysokosc) throw new Error(opis + ': ' + wiersze.length + ' wierszy zamiast ' + wysokosc);
  const w = wiersze[0].length;
  if (w < 1 || w > 8 || wiersze.some((r) => r.length !== w || /[^.#]/.test(r))) throw new Error(opis + ': zly ksztalt glifu');
  const bity = wiersze.map((r) => '0x' + parseInt(r.replace(/\./g, '0').replace(/#/g, '1'), 2).toString(16).padStart(2, '0'));
  while (bity.length < 7) bity.push('0x00');
  return '{' + w + ', {' + bity.join(', ') + '}}';
}

function czcionka(nazwa, tabela, stopien, wysokosc) {
  for (const ch of Object.keys(tabela)) {
    const kod = ch.codePointAt(0);
    if (ch.length !== 1 || kod < PIERWSZY || kod > OSTATNI) throw new Error(nazwa + ': znak poza zakresem: ' + ch);
  }
  if (!tabela[' ']) throw new Error(nazwa + ': brak spacji');
  const linie = [];
  for (let kod = PIERWSZY; kod <= OSTATNI; kod++) {
    const ch = String.fromCharCode(kod);
    const opis = nazwa + ' ' + ch;
    linie.push('        ' + (tabela[ch] ? glif(tabela[ch], wysokosc, opis) : '{0, {}}') + ',  // ' + (ch === ' ' ? 'spacja' : ch === '\\' ? 'ukosnik wsteczny' : ch));
  }
  return 'const Font ' + nazwa + ' = {\n    ' + wysokosc + ',\n    ' + glif(stopien, wysokosc, nazwa + ' stopien') + ',\n    {\n' + linie.join('\n') + '\n    }};\n';
}

function obrazki(przedrostek, tabela, paleta) {
  const nazwy = Object.keys(tabela);
  const wpisy = nazwy.map((n) => {
    const wiersze = tabela[n], w = wiersze[0].length;
    if (wiersze.some((r) => r.length !== w)) throw new Error(przedrostek + ' ' + n + ': rozna szerokosc wierszy');
    for (const ch of wiersze.join('')) if (ch !== '.' && !paleta[ch]) throw new Error(przedrostek + ' ' + n + ': brak koloru ' + ch);
    return '    {' + cstr(n) + ', ' + w + ', ' + wiersze.length + ',\n     ' + wiersze.map(cstr).join('\n     ') + '},';
  });
  const kolory = Object.entries(paleta).map(([k, v]) => '    {' + znak(k) + ', rgb(0x' + v.slice(1) + ')},');
  return 'const Sprite k' + przedrostek + 's[] = {\n' + wpisy.join('\n') + '\n};\n' +
    'const int k' + przedrostek + 'Count = ' + nazwy.length + ';\n' +
    'const PaletteEntry k' + przedrostek + 'Palette[] = {\n' + kolory.join('\n') + '\n};\n' +
    'const int k' + przedrostek + 'PaletteSize = ' + kolory.length + ';\n';
}

const deklaracje = (p) => 'extern const Sprite k' + p + 's[];\nextern const int k' + p + 'Count;\n' +
  'extern const PaletteEntry k' + p + 'Palette[];\nextern const int k' + p + 'PaletteSize;\n';

const pliki = {
  'core/fonts/fonts_gen.h': NAGLOWEK + '#pragma once\n#include "../text.h"\n\nnamespace tablica {\n\n' +
    '// 5x7, zmienna szerokość.\nextern const Font kF5;\n// 3x5.\nextern const Font kF3;\n\n}  // namespace tablica\n',
  'core/fonts/fonts_gen.cpp': NAGLOWEK + '#include "fonts_gen.h"\n\nnamespace tablica {\n\n' +
    czcionka('kF5', L.F5, L.DEG5, 7) + '\n' + czcionka('kF3', L.F3, L.DEG3, 5) + '\n}  // namespace tablica\n',
  'core/assets/symbols_gen.h': NAGLOWEK + '#pragma once\n#include "../symbols.h"\n\nnamespace tablica {\nnamespace gen {\n\n' +
    deklaracje('Flag') + '\n' + deklaracje('Icon') + '\n}  // namespace gen\n}  // namespace tablica\n',
  'core/assets/symbols_gen.cpp': NAGLOWEK + '#include "symbols_gen.h"\n\nnamespace tablica {\nnamespace gen {\n\n' +
    obrazki('Flag', L.FLAGS, L.FC) + '\n' + obrazki('Icon', L.ICONS, L.IC) + '\n}  // namespace gen\n}  // namespace tablica\n',
};

// Wzorce golden powstają z kodu wklejonego w makiety .dc.html: musi być ten sam co core.js.
const linie = (s) => s.split('\n').map((l) => l.trim()).filter(Boolean).join('\n');
const wzor = linie(fs.readFileSync(CORE_JS, 'utf8'));
for (const m of ['F1_Dzien', 'F2_Mapa', 'F3_Niebo', 'F4_Uklad']) {
  const html = linie(fs.readFileSync(path.join(KORZEN, 'design', 'finalna', m + '.dc.html'), 'utf8'));
  // W F3 między funkcjami siedzi jeszcze getter ALB, dlatego porównujemy sam blok core().
  if (!html.includes(wzor)) throw new Error(m + '.dc.html ma inna funkcje core() niz zrodla_js/core.js');
}

let nieaktualne = 0;
for (const [wzgledna, tresc] of Object.entries(pliki)) {
  const cel = path.join(KORZEN, wzgledna);
  if (sprawdz) {
    const jest = fs.existsSync(cel) ? fs.readFileSync(cel, 'utf8').replace(/\r\n/g, '\n') : null;
    if (jest !== tresc) { console.error('NIEAKTUALNY: ' + wzgledna); nieaktualne++; }
  } else {
    fs.mkdirSync(path.dirname(cel), { recursive: true });
    fs.writeFileSync(cel, tresc);
    console.log('zapisany ' + wzgledna);
  }
}
if (nieaktualne) { console.error('Uruchom: node tools/zasoby/generuj.js'); process.exit(1); }
console.log('czcionki: F5 ' + Object.keys(L.F5).length + ' znakow, F3 ' + Object.keys(L.F3).length +
  '; flagi ' + Object.keys(L.FLAGS).length + ', ikony ' + Object.keys(L.ICONS).length + (sprawdz ? ' (aktualne)' : ''));
