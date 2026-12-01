// Przypadki testu ekranu F7 (tests/test_mandelbrot.cpp):  node tests/gen/mandelbrot.js <katalog wyjściowy>
const fs = require('fs');
const path = require('path');

const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });
const PALETY = ['zloto i blekit', 'lod', 'szarosci'];
const lista = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'golden', 'przypadki.json'), 'utf8'))
  .filter((p) => p.makieta === 'F7_Mandelbrot');
const linie = lista.map((p) => [p.nazwa, Date.parse(p.czas_ekranu_utc), Math.round(p.przelaczniki.t * 1000),
  p.przelaczniki.miejsce, PALETY.indexOf(p.przelaczniki.paleta)].join('\t'));
fs.writeFileSync(path.join(wyjscie, 'mandelbrot.tsv'), linie.join('\n') + '\n');
console.log('przypadki Mandelbrota: ' + lista.length);
