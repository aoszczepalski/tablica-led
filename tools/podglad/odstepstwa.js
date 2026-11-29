// Zmiany względem zatwierdzonych makiet. Jedno miejsce dla generatora czcionek i dla wzorców golden,
// dzięki czemu pliki w design/ zostają nietknięte. Usunięcie wpisu i ponowne generowanie cofa zmianę.
//
// 1. Nawiasy w F5 (docs/07_rozpoznanie.md, M2 i D7): bez nich "10Y PL (STOOQ)" gubi nawiasy.
// 2. Mapa bez animacji startowej (decyzja właściciela, 29.11.2026, docs/01_ekrany.md). Nic do zmiany
//    w tym pliku: wzorce golden mapy powstają z przełącznikiem "animacja: nie".
// 3. Ekran dzienny: rentowności opóźnione i miesięczne oraz ważona rotacja krajów (decyzja właściciela,
//    29.11.2026, docs/01_ekrany.md). Makieta nie zna dat wartości, więc dostaje je z tools/mock/swiezosc.js;
//    awaria 10Y PL to w testach dane z 27.11.
const SW = require('../mock/swiezosc');

// Fragment makiety F1 -> to, co ma być zamiast niego. Każdy musi wystąpić dokładnie raz.
const DZIEN = [
  ["const npairs = OECD.length / 2;", `const miesieczne = new Set(${JSON.stringify(SW.BEZ_BENCHMARKU)});
    const stare = new Set(${JSON.stringify(SW.OPOZNIONE)});
    if (stan === 'awaria') stare.add('PL');
    const waga = OECD.map((c) => (D[c][2] !== null && !stare.has(c) && !miesieczne.has(c) ? ${SW.PROPORCJA} : 1));
    const swieze = OECD.filter((c) => D[c][2] !== null && !stare.has(c) && !miesieczne.has(c)).length;
    if (swieze === 0 || swieze === OECD.length) waga.fill(1);
    const suma = waga.reduce((a, b) => a + b, 0);
    const dlug = OECD.map(() => 0);
    const kolej = [];
    for (let n = 0; n < suma; n++) {
      let k = 0;
      for (let i = 0; i < OECD.length; i++) { dlug[i] += waga[i]; if (dlug[i] > dlug[k]) k = i; }
      dlug[k] -= suma;
      kolej.push(OECD[k]);
    }
    const npairs = Math.ceil(suma / 2);`],
  ["const pair = [OECD[2 * pi], OECD[2 * pi + 1]];", `const pierwszy = kolej[2 * pi];
    let drugi = kolej[(2 * pi + 1) % suma];
    if (drugi === pierwszy) drugi = kolej[(2 * pi + 2) % suma];
    const pair = [pierwszy, drugi];`],
  ["L.textR(fb, 87, y, L.fmt2(d[2]), L.F5, broken ? YEL : WHITE);", `if (miesieczne.has(c) || stare.has(c)) {
        L.textR(fb, 87, y, L.fmt2(d[2]), L.F5, YEL);
        L.text(fb, 90, y + 2, c === 'PL' ? '27.11' : '31.10', L.F3, YEL);
        if (miesieczne.has(c)) L.textR(fb, 127, y + 2, 'MIES.', L.F3, YEL);
        else L.textR(fb, 127, y + 2, L.sgn(d[3]), L.F3, d[3] > 0.004 ? GREEN : d[3] < -0.004 ? RED : GRAY);
        return;
      }
      L.textR(fb, 87, y, L.fmt2(d[2]), L.F5, broken ? YEL : WHITE);`],
];

const F5_DODATKI = {
  '(': ['..#', '.#.', '#..', '#..', '#..', '.#.', '..#'],
  ')': ['#..', '.#.', '..#', '..#', '..#', '.#.', '#..'],
};

const ZNACZNIK = 'this._core = {';

// Dopisuje odstępstwa do kodu JavaScript zawierającego funkcję core().
function zastosuj(kod) {
  if (kod.split(ZNACZNIK).length !== 2) throw new Error('Oczekiwano dokladnie jednego "' + ZNACZNIK + '" w kodzie makiety');
  let wynik = kod.replace(ZNACZNIK, () => 'Object.assign(F5, ' + JSON.stringify(F5_DODATKI) + ');\n    ' + ZNACZNIK);
  // Ekran dzienny poznajemy po nagłówku kolumny; core.js i pozostałe ekrany go nie mają.
  if (wynik.includes("'ZM. 1M'")) {
    for (const [stare, nowe] of DZIEN) {
      if (wynik.split(stare).length !== 2) throw new Error('Makieta dnia sie zmienila, brak: ' + stare);
      wynik = wynik.replace(stare, () => nowe);
    }
  }
  return wynik;
}

module.exports = { F5_DODATKI, ZNACZNIK, zastosuj };
