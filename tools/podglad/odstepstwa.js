// Zmiany względem zatwierdzonych makiet. Jedno miejsce dla generatora czcionek i dla wzorców golden,
// dzięki czemu pliki w design/ zostają nietknięte. Usunięcie wpisu i ponowne generowanie cofa zmianę.
//
// 1. Nawiasy w F5 (docs/07_rozpoznanie.md, M2 i D7): bez nich "10Y PL (STOOQ)" gubi nawiasy.
// 2. Mapa bez animacji startowej (decyzja właściciela, 29.11.2026, docs/01_ekrany.md). Nic do zmiany
//    w tym pliku: wzorce golden mapy powstają z przełącznikiem "animacja: nie".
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
