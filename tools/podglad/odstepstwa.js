// Zmiany względem zatwierdzonych makiet. Jedno miejsce dla generatora czcionek i dla wzorców golden,
// dzięki czemu pliki w design/ zostają nietknięte. Usunięcie wpisu i ponowne generowanie cofa zmianę.
//
// 1. Nawiasy w F5 (docs/07_rozpoznanie.md, M2 i D7): bez nich "10Y PL (STOOQ)" gubi nawiasy.
const F5_DODATKI = {
  '(': ['..#', '.#.', '#..', '#..', '#..', '.#.', '..#'],
  ')': ['#..', '.#.', '..#', '..#', '..#', '.#.', '#..'],
};

const ZNACZNIK = 'this._core = {';

// Dopisuje odstępstwa do kodu JavaScript zawierającego funkcję core().
function zastosuj(kod) {
  if (kod.split(ZNACZNIK).length !== 2) throw new Error('Oczekiwano dokladnie jednego "' + ZNACZNIK + '" w kodzie makiety');
  return kod.replace(ZNACZNIK, () => 'Object.assign(F5, ' + JSON.stringify(F5_DODATKI) + ');\n    ' + ZNACZNIK);
}

module.exports = { F5_DODATKI, ZNACZNIK, zastosuj };
