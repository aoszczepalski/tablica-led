// Zmiany względem zatwierdzonych makiet. Jedno miejsce dla generatora czcionek i dla wzorców golden,
// dzięki czemu pliki w design/ zostają nietknięte. Usunięcie wpisu i ponowne generowanie cofa zmianę.
//
// 1. Nawiasy w F5 (docs/07_rozpoznanie.md, M2 i D7): bez nich "10Y PL (STOOQ)" gubi nawiasy.
// 2. Mapa bez animacji startowej (decyzja właściciela, 29.11.2026, docs/01_ekrany.md). Nic do zmiany
//    w tym pliku: wzorce golden mapy powstają z przełącznikiem "animacja: nie".
// 3. Ekran dzienny: rentowności opóźnione i miesięczne oraz ważona rotacja krajów (decyzja właściciela,
//    29.11.2026, docs/01_ekrany.md). Makieta nie zna dat wartości, więc dostaje je z tools/mock/swiezosc.js;
//    awaria 10Y PL to w testach dane z 27.11. Przełącznik "swieze_z" zmienia datę wartości bieżących.
// 3a. Stan "token" (brak dostępu do prywatnego repo): wszystko jak przy awarii źródła, na żółto z datą.
const SW = require('../mock/swiezosc');

// Fragment makiety F1 -> to, co ma być zamiast niego. Każdy musi wystąpić dokładnie raz.
const DZIEN = [
  ["const npairs = OECD.length / 2;", `const miesieczne = new Set(${JSON.stringify(SW.BEZ_BENCHMARKU)});
    const dataSwieza = this.props.swieze_z ?? '${SW.DATA_SWIEZA}';
    const dataWartosci = (c) => (c === 'PL' && stan === 'awaria' ? '2026-11-27'
      : miesieczne.has(c) || ${JSON.stringify(SW.OPOZNIONE)}.includes(c) ? '${SW.DATA_STARA}' : dataSwieza);
    // Dni robocze (pon-pt) po dacie wartości aż do dzisiaj włącznie.
    const dniRobocze = (data) => {
      const dzis = new Date(); dzis.setHours(12, 0, 0, 0);
      const d = new Date(data + 'T12:00:00');
      let n = 0;
      for (d.setDate(d.getDate() + 1); d <= dzis; d.setDate(d.getDate() + 1)) if (d.getDay() % 6 !== 0) n++;
      return n;
    };
    const stare = new Set(['PL', 'US', ...OECD].filter((c) => dniRobocze(dataWartosci(c)) > ${SW.PROG_DNI_ROBOCZYCH}));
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
        L.text(fb, 90, y + 2, dataWartosci(c).slice(8) + '.' + dataWartosci(c).slice(5, 7), L.F3, YEL);
        if (miesieczne.has(c)) L.textR(fb, 127, y + 2, 'MIES.', L.F3, YEL);
        else L.textR(fb, 127, y + 2, L.sgn(d[3]), L.F3, d[3] > 0.004 ? GREEN : d[3] < -0.004 ? RED : GRAY);
        return;
      }
      L.textR(fb, 87, y, L.fmt2(d[2]), L.F5, broken ? YEL : WHITE);`],
  ["const broken = stan === 'awaria' && c === 'PL';",
    "const broken = (stan === 'awaria' && c === 'PL') || stan === 'token';"],
  ["L.textR(fb, 127, y + 2, 'Z 27.11', L.F3, YEL);",
    "L.textR(fb, 127, y + 2, 'Z ' + dataWartosci(c).slice(8) + '.' + dataWartosci(c).slice(5, 7), L.F3, YEL);"],
  ["L.textR(fb, 53, y, L.fmt2(d[0]), L.F5, AMBER);",
    "L.textR(fb, 53, y, L.fmt2(d[0]), L.F5, stan === 'token' ? YEL : AMBER);"],
  ["if (stan !== 'ok') L.rect(fb, 126, 0, 2, 2, stan === 'awaria' ? RED : YEL);",
    "if (stan !== 'ok') L.rect(fb, 126, 0, 2, 2, stan === 'stare' ? YEL : RED);"],
  ["L.textR(fb, 123, 0, temp, L.F5, WHITE);", "L.textR(fb, 123, 0, temp, L.F5, stan === 'token' ? YEL : WHITE);"],
  ["x += L.text(strip, x, 0, t[1], L.F5, WHITE) + 4;",
    "x += L.text(strip, x, 0, t[1], L.F5, stan === 'token' ? YEL : WHITE) + 4;"],
  ["T.forEach((t) => {", `if (stan === 'token') {
      const dzis = new Date(), dw = (n) => String(n).padStart(2, '0');
      x += L.text(strip, x, 0, '! BRAK DOSTEPU (TOKEN), DANE Z ' + dw(dzis.getDate()) + '.' + dw(dzis.getMonth() + 1) +
        ' ' + L.hm(wm), L.F5, RED) + 10;
    }
    T.forEach((t) => {`],
];

// 4. Sekundy na mapie, niebie i Układzie (polecenie właściciela, 29.11.2026, docs/01_ekrany.md).
//    Zapisane tutaj z opisu słownego; gdy przyjdą nowe makiety, zastąpią ten fragment.
const SEKUNDY = "':' + String(new Date().getSeconds()).padStart(2, '0')";

// Mapa: sekundy obok daty, szersza górna część ramki; linia nocy liczona co do sekundy jak w rdzeniu.
const MAPA = [
  ["const sunLon = ((-(utcMin / 60 - 12) * 15) + 540) % 360 - 180;",
    "const sunLon = ((-((utcMin + new Date().getSeconds() / 60) / 60 - 12) * 15) + 540) % 360 - 180;"],
  ["L.rect(fb, 0, 29, 28, 14, BLACK);",
    `const napisDaty = String(day).padStart(2, '0') + '.' + String(mon + 1).padStart(2, '0');
    const sekX = 1 + L.textW(napisDaty, L.F3) + 3;
    L.rect(fb, 0, 29, Math.max(28, sekX + L.textW(':00', L.F3) + 2), 14, BLACK);`],
  ["L.F3, '#6a6a6a');", `L.F3, '#6a6a6a');
    L.text(fb, sekX, 38, ${SEKUNDY}, L.F3, '#3a7fc0');`],
];

// Niebo: sekundy 2 diody za zegarem.
const NIEBO = [
  ["L.text(fb, X0, 0, L.hm((hh * 60 + mm)), L.F5, BLUE);",
    `const zegarW = L.text(fb, X0, 0, L.hm((hh * 60 + mm)), L.F5, BLUE);
    L.text(fb, X0 + zegarW + 2, 2, ${SEKUNDY}, L.F3, '#3a7fc0');`],
];

// Układ: krótszy napis i zegar w prawym dolnym rogu (chwila ta sama, dla której liczony jest Voyager).
const UKLAD = [
  ["'DZIS WIDAC:'", "'WIDAC:'"],
  ["return { px: L.runs(fb) };", `const koniecListy = vis.length ? lx - 4 - 1 : lx + L.textW('BRAK PLANET', L.F3) - 1;
    const chwila = new Date(tNow);
    const dwie = (n) => String(n).padStart(2, '0');
    const godz = dwie(chwila.getHours()) + ':' + dwie(chwila.getMinutes());
    const sek = ':' + dwie(chwila.getSeconds());
    const godzW = L.textW(godz, L.F3);
    const poczatek = 128 - (godzW + 1 + L.textW(sek, L.F3));
    if (poczatek - koniecListy - 1 >= 2) {
      L.text(fb, poczatek, 59, godz, L.F3, '#5ab4ff');
      L.text(fb, poczatek + godzW + 1, 59, sek, L.F3, '#3a7fc0');
    } else L.textR(fb, 127, 59, godz, L.F3, '#5ab4ff');
    return { px: L.runs(fb) };`],
];

// Napis, po którym poznajemy ekran w kodzie makiety (core.js nie ma żadnego z nich) -> zamiany.
const EKRANY = [
  ["'ZM. 1M'", DZIEN],
  ["L.rect(fb, 0, 29, 28, 14, BLACK);", MAPA],
  ["L.text(fb, X0, 0, L.hm(", NIEBO],
  ["'DZIS WIDAC:'", UKLAD],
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
  for (const [znak, zamiany] of EKRANY) {
    if (!kod.includes(znak)) continue;
    for (const [stare, nowe] of zamiany) {
      if (wynik.split(stare).length !== 2) throw new Error('Makieta sie zmienila, brak: ' + stare);
      wynik = wynik.replace(stare, () => nowe);
    }
  }
  return wynik;
}

module.exports = { F5_DODATKI, ZNACZNIK, zastosuj };
