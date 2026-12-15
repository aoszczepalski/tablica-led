// Lista wierszy Diagnostyki w docs/INSTRUKCJA.md, generowana z funkcji pokazDiagnostyke() w firmware/pilot/pilot.js.
// node tools/zasoby/diagnostyka_doc.js            przepisuje listę między znacznikami
// node tools/zasoby/diagnostyka_doc.js --sprawdz  kończy się błędem, gdy lista w instrukcji jest nieaktualna
'use strict';
const fs = require('node:fs');
const path = require('node:path');

const korzen = path.join(__dirname, '..', '..');
const plikStrony = path.join(korzen, 'firmware', 'pilot', 'pilot.js');
const plikDoc = path.join(korzen, 'docs', 'INSTRUKCJA.md');
const START = '<!-- DIAGNOSTYKA:START (generuje tools/zasoby/diagnostyka_doc.js, nie edytować ręcznie) -->';
const KONIEC = '<!-- DIAGNOSTYKA:KONIEC -->';

// Wiersze budowane w funkcji, a nie z tekstu w samej tablicy. Nowa funkcja bez wpisu tutaj zatrzymuje generator.
const NAZWY_FUNKCJI = { opisSieciWifi: 'WiFi (znane sieci, wynik ostatniej próby)' };

function nazwyWierszy(kod) {
  const poczatek = kod.indexOf('const wiersze = [', kod.indexOf('function pokazDiagnostyke()'));
  const koniec = kod.indexOf('\n  ];', poczatek);
  if (poczatek < 0 || koniec < 0) throw new Error('nie znalazłem tablicy wierszy w pokazDiagnostyke()');
  const nazwy = [];
  for (const wiersz of kod.slice(poczatek, koniec).split('\n').slice(1)) {
    if (!/^ {4}\S/.test(wiersz)) continue; // dalszy ciąg poprzedniego wiersza
    const t = wiersz.trim();
    if (t.startsWith('...') || t.startsWith('//')) continue; // pozycje listy pod nagłówkiem
    let m = /opisPobraniaPliku\('([^']+)'/.exec(t);
    if (m) { nazwy.push(m[1]); continue; }
    m = /^(\w+)\(\)/.exec(t);
    if (m) {
      if (!NAZWY_FUNKCJI[m[1]]) throw new Error('wiersz z funkcji bez nazwy w NAZWY_FUNKCJI: ' + m[1]);
      nazwy.push(NAZWY_FUNKCJI[m[1]]);
      continue;
    }
    if (t[0] !== '`') throw new Error('nieznany rodzaj wiersza: ' + t.slice(0, 60));
    const tekst = t.slice(1);
    const granice = [tekst.indexOf(':'), tekst.indexOf('${'), tekst.indexOf('`')].filter((i) => i >= 0);
    let nazwa = tekst.slice(0, granice.length ? Math.min(...granice) : tekst.length);
    nazwa = nazwa.replace(/[\s,.]+$/, '');
    if (nazwa.split('(').length > nazwa.split(')').length) nazwa = nazwa.slice(0, nazwa.lastIndexOf('(')).trim();
    if (!nazwa) throw new Error('pusta nazwa wiersza: ' + t.slice(0, 60));
    nazwy.push(nazwa);
  }
  return nazwy;
}

function blok(nazwy) {
  return [START, '', '   Wiersze Diagnostyki w kolejności na stronie:', '', ...nazwy.map((n) => '   - ' + n), '', KONIEC].join('\n');
}

const nazwy = nazwyWierszy(fs.readFileSync(plikStrony, 'utf8').replace(/\r\n/g, '\n'));
const surowy = fs.readFileSync(plikDoc, 'utf8');
const crlf = surowy.includes('\r\n');
const doc = surowy.replace(/\r\n/g, '\n');
const a = doc.indexOf(START);
const b = doc.indexOf(KONIEC);
if (a < 0 || b < a) throw new Error('brak znaczników DIAGNOSTYKA w docs/INSTRUKCJA.md');
const nowy = doc.slice(0, a) + blok(nazwy) + doc.slice(b + KONIEC.length);
if (process.argv.includes('--sprawdz')) {
  if (nowy !== doc) {
    console.error('Lista wierszy Diagnostyki w docs/INSTRUKCJA.md jest nieaktualna: node tools/zasoby/diagnostyka_doc.js');
    process.exit(1);
  }
  console.log(`lista Diagnostyki aktualna (${nazwy.length} wierszy)`);
} else {
  fs.writeFileSync(plikDoc, crlf ? nowy.replace(/\n/g, '\r\n') : nowy, 'utf8');
  console.log(`zapisano ${nazwy.length} wierszy`);
}
