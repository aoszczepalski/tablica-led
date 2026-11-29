// Tworzy mock/dane.json z przykładowych wartości wpisanych w makiety (design/finalna/zrodla_js/).
// Żadnych liczb spoza makiet; plik ma "mock": true.
//   node tools/mock/generuj.js            zapisuje
//   node tools/mock/generuj.js --sprawdz  kończy błędem, gdy plik w repo jest nieaktualny
const fs = require('fs');
const path = require('path');
const { KORZEN, KODY, daneMakiet, prognozaNocy } = require('./dane_makiet');

// Przykładowa doba: wtorek 1.12.2026 i środa 2.12.2026.
const dni = [Date.UTC(2026, 11, 1), Date.UTC(2026, 11, 2)];
const dane = daneMakiet({
  dni,
  wygenerowano: Date.UTC(2026, 11, 1, 14, 42),
  noc: prognozaNocy('pogodnie', dni[0]),
});

// Jedna pozycja listy na linię: plik jest mały i nadal czytelny.
const czesci = Object.entries(dane).map(([klucz, v]) => {
  if (Array.isArray(v) && v.length) return JSON.stringify(klucz) + ':[\n' + v.map((e) => JSON.stringify(e)).join(',\n') + '\n]';
  return JSON.stringify(klucz) + ':' + JSON.stringify(v);
});
const tresc = '{\n' + czesci.join(',\n') + '\n}\n';
JSON.parse(tresc);

const cel = path.join(KORZEN, 'mock', 'dane.json');
if (process.argv.includes('--sprawdz')) {
  const jest = fs.existsSync(cel) ? fs.readFileSync(cel, 'utf8').replace(/\r\n/g, '\n') : null;
  if (jest !== tresc) { console.error('NIEAKTUALNY: mock/dane.json. Uruchom: node tools/mock/generuj.js'); process.exit(1); }
  console.log('mock/dane.json aktualny');
} else {
  fs.mkdirSync(path.dirname(cel), { recursive: true });
  fs.writeFileSync(cel, tresc);
  console.log('zapisany mock/dane.json');
}
console.log('  ' + Buffer.byteLength(tresc) + ' bajtow, krajow ' + KODY.length + ', notowan ' + dane.pasek.length);
