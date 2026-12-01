// Przypadki testów ekranu F8 (tests/test_f8.cpp):  node tests/gen/f8.js <katalog wyjściowy>
const fs = require('fs');
const path = require('path');

const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });
const PORY = { swit: 0, dzien: 1, zmierzch: 2, noc: 3, auto: -1 };
const IKONY = { slonce: 'sun', przejasnienia: 'part', pochmurno: 'cloud', deszcz: 'rain', snieg: 'snow', mgla: 'fog', burza: 'storm' };
const lista = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'golden', 'przypadki.json'), 'utf8'))
  .filter((p) => p.makieta === 'F8_Warszawa');
const linie = lista.map((p) => {
  const s = p.przelaczniki;
  const dom = s.dom ? s.dom.split(',').map(Number) : [-1, -1];
  return [p.nazwa, s.samoloty === 'brak' ? 0 : 1, Date.parse(p.czas_ekranu_utc), Math.round(s.t * 1000), PORY[s.pora],
    IKONY[s.pogoda], s.temp, dom[0], dom[1], s.kropka ? 1 : 0].join('\t');
});
fs.writeFileSync(path.join(wyjscie, 'f8.tsv'), linie.join('\n') + '\n');
console.log('przypadki F8: ' + lista.length);
