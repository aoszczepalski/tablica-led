// Które kraje w danych przykładowych mają rentowność opóźnioną albo miesięczną. Z tego korzystają
// mock/dane.json, testy ekranów i wzorce golden. To przykład wyglądu, nie opis prawdziwych źródeł.
const fs = require('fs');
const path = require('path');

// Próg świeżości i proporcja rotacji mają jedno źródło prawdy: stałe w rdzeniu.
const naglowek = fs.readFileSync(path.resolve(__dirname, '..', '..', 'core', 'screens', 'day_screen.h'), 'utf8');
const stala = (nazwa) => {
  const m = naglowek.match(new RegExp('constexpr int ' + nazwa + ' = (\\d+);'));
  if (!m) throw new Error('Brak stalej ' + nazwa + ' w core/screens/day_screen.h');
  return Number(m[1]);
};

module.exports = {
  PROPORCJA: stala('kFreshRotationWeight'),
  PROG_DNI_ROBOCZYCH: stala('kFreshYieldMaxBusinessDays'),
  OPOZNIONE: ['IT', 'CH', 'AT', 'IE', 'PT', 'GR', 'CZ', 'SK', 'SI', 'MX', 'CO', 'NZ', 'IL', 'TR'],
  BEZ_BENCHMARKU: ['EE', 'LV', 'LT', 'LU', 'CR'],
  DATA_SWIEZA: '2026-11-30',
  DATA_STARA: '2026-10-31',
};
