// Które kraje w danych przykładowych mają rentowność opóźnioną albo miesięczną. Z tego korzystają
// mock/dane.json, testy ekranów i wzorce golden. To przykład wyglądu, nie opis prawdziwych źródeł.
const fs = require('fs');
const path = require('path');

// Proporcja rotacji ma jedno źródło prawdy: stała w rdzeniu.
const naglowek = fs.readFileSync(path.resolve(__dirname, '..', '..', 'core', 'screens', 'day_screen.h'), 'utf8');
const stala = naglowek.match(/constexpr int kFreshRotationWeight = (\d+);/);
if (!stala) throw new Error('Brak stalej kFreshRotationWeight w core/screens/day_screen.h');

module.exports = {
  PROPORCJA: Number(stala[1]),
  OPOZNIONE: ['IT', 'CH', 'AT', 'IE', 'PT', 'GR', 'CZ', 'SK', 'SI', 'MX', 'CO', 'NZ', 'IL', 'TR'],
  BEZ_BENCHMARKU: ['EE', 'LV', 'LT', 'LU', 'CR'],
  DATA_SWIEZA: '2026-11-30',
  DATA_STARA: '2026-10-31',
};
