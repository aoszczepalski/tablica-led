// Wzorcowe przeliczenia UTC na czas warszawski z bazy stref w Node (ICU).
//   node tests/gen/czas.js <katalog wyjściowy>   tworzy czas.tsv
process.env.TZ = 'Europe/Warsaw';
const fs = require('fs');
const path = require('path');

const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });
if (new Date(Date.UTC(2026, 0, 1)).getTimezoneOffset() !== -60 || new Date(Date.UTC(2026, 6, 1)).getTimezoneOffset() !== -120) {
  throw new Error('Nie udalo sie ustawic strefy Europe/Warsaw');
}

const chwile = new Set();
const od = Date.UTC(2024, 0, 1), doKonca = Date.UTC(2041, 0, 1);
// Co 7 h 13 min przez 17 lat, żeby trafiać w różne pory doby.
for (let t = od; t < doKonca; t += (7 * 60 + 13) * 60000 + 17000) chwile.add(t);
// Gęsto wokół zmian czasu i przełomów roku.
for (let rok = 2024; rok <= 2040; rok++) {
  for (const miesiac of [2, 9]) {
    const ostatni = new Date(Date.UTC(rok, miesiac, 31, 1));
    const niedziela = ostatni.getTime() - ostatni.getUTCDay() * 86400000;
    for (let m = -180; m <= 180; m++) chwile.add(niedziela + m * 60000);
    chwile.add(niedziela - 1000);
    chwile.add(niedziela + 1000);
  }
  for (let m = -180; m <= 180; m += 5) chwile.add(Date.UTC(rok, 0, 1) + m * 60000);
  chwile.add(Date.UTC(rok, 1, 28, 23, 30));
}

const linie = [];
for (const t of [...chwile].sort((a, b) => a - b)) {
  const d = new Date(t);
  const rok = d.getFullYear(), miesiac = d.getMonth() + 1, dzien = d.getDate();
  const dzienRoku = Math.round((Date.UTC(rok, miesiac - 1, dzien) - Date.UTC(rok, 0, 1)) / 86400000) + 1;
  linie.push([t, rok, miesiac, dzien, d.getHours(), d.getMinutes(), d.getSeconds(), (d.getDay() + 6) % 7,
    dzienRoku, -d.getTimezoneOffset()].join('\t'));
}
fs.writeFileSync(path.join(wyjscie, 'czas.tsv'), linie.join('\n') + '\n');
console.log('wektory czasu: ' + linie.length + ' chwil');
