// Rysowanie na stronie pilota (firmware/pilot/rysuj.js): format paczek zgodny z core/drawing.h, kolejka paczek (podział
// długich pociągnięć, ciągłość linii, numery, ponowienie), model prądu, współrzędne z obrotem, teksty błędów i to, że
// sekcja nie łamie polityki treści strony (bez stylów w atrybutach, skrypt z własnej trasy).
// Uruchomienie: node tests/pilot_js/rysuj.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert');

const kod = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/rysuj.js'), 'utf8');
const html = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/index.html'), 'utf8');
const ctx = vm.createContext({ document: { getElementById: () => null }, console, Uint8Array, Uint32Array, Math });
vm.runInContext(kod, ctx);
const M = vm.runInContext('RYS_MODEL', ctx);
const lista = (b) => Array.from(b);

// 1. Format paczki: [op][seq lo][seq hi][flagi][r][g][b][n] i n par x, y.
{
  const b = M.paczkaLinii(0x0102, M.flagi(false, 3, true), [10, 20, 30], [[1, 2], [3, 4]]);
  assert.deepStrictEqual(lista(b), [1, 0x02, 0x01, 1 | (2 << 2), 10, 20, 30, 2, 1, 2, 3, 4]);
  assert.strictEqual(M.flagi(true, 1, false), 2);
  assert.deepStrictEqual(lista(M.paczkaProsta(M.OP_WYCZYSC, 258)), [4, 2, 1]);
  assert.strictEqual(M.paczkaLinii(1, 0, [0, 0, 0], new Array(120).fill([0, 0])).length, 248);
  assert.ok(248 <= M.MAX_PACZKA);
}

// 2. Kolejka: krótkie pociągnięcie to jedna paczka z flagą końca; numery rosną o 1 po potwierdzeniu.
{
  const k = new M.Kolejka();
  assert.ok(!k.gotowa() && k.wez() === null);
  k.poczatek(false, 2, [255, 0, 0]);
  k.punkt(5, 5); k.punkt(5, 5); k.punkt(6, 5);
  assert.ok(k.gotowa());
  k.zakoncz();
  const p = k.wez();
  assert.strictEqual(p.seq, 1);
  assert.deepStrictEqual(lista(p.bajty), [1, 1, 0, 1 | (1 << 2), 255, 0, 0, 2, 5, 5, 6, 5]);
  assert.strictEqual(k.wez(), p, 'do potwierdzenia ta sama paczka (ponowienie)');
  k.potwierdz();
  assert.ok(k.pusta() && !k.gotowa());
  k.operacja(M.OP_COFNIJ);
  const o = k.wez();
  assert.deepStrictEqual(lista(o.bajty), [2, 2, 0]);
  k.potwierdz();
  assert.strictEqual(k.seq, 2);
}

// 3. Długie pociągnięcie: paczki po 120 punktów, każda następna zaczyna od ostatniego punktu poprzedniej, flaga końca tylko w ostatniej.
{
  const k = new M.Kolejka();
  k.poczatek(true, 1, [0, 0, 0]);
  for (let i = 0; i < 300; i++) k.punkt(i % 128, Math.floor(i / 128));
  const wszystkie = [];
  while (k.gotowa()) { const p = k.wez(); wszystkie.push(p.bajty); k.potwierdz(); }
  assert.strictEqual(wszystkie.length, 3, 'paczki 120, 120 i 62 punkty; potem czeka na nowe punkty albo koniec');
  assert.ok(wszystkie.every((b) => (b[3] & 1) === 0 && (b[3] & 2) === 2), 'gumka, bez końca');
  k.punkt(100, 100);
  k.zakoncz();
  const ost = k.wez();
  assert.strictEqual(ost.bajty[3] & 1, 1);
  k.potwierdz();
  assert.ok(k.pusta());
  const punkty = (b) => Array.from({ length: b[7] }, (_, i) => [b[8 + 2 * i], b[9 + 2 * i]]);
  assert.deepStrictEqual(punkty(wszystkie[1])[0], punkty(wszystkie[0])[119], 'ciągłość linii między paczkami');
  assert.deepStrictEqual(punkty(wszystkie[2])[0], punkty(wszystkie[1])[119]);
  assert.deepStrictEqual(punkty(ost.bajty)[0], punkty(wszystkie[2])[61]);
  assert.deepStrictEqual(punkty(ost.bajty)[1], [100, 100]);
  assert.deepStrictEqual(wszystkie.map((b) => b[7]), [120, 120, 62]);
}

// 4. Samo uniesienie palca po wysłaniu wszystkich punktów: paczka z jednym punktem i flagą końca (zamyka krok cofania).
{
  const k = new M.Kolejka();
  k.poczatek(false, 3, [1, 2, 3]);
  k.punkt(7, 8);
  k.wez(); k.potwierdz();
  assert.ok(!k.gotowa(), 'otwarte pociągnięcie bez nowych punktów nie wysyła nic');
  k.zakoncz();
  assert.ok(k.gotowa());
  const p = k.wez();
  assert.strictEqual(p.bajty[3] & 1, 1);
  assert.deepStrictEqual(lista(p.bajty.slice(7)), [1, 7, 8]);
  k.potwierdz();
  assert.ok(k.pusta());
}

// 5. Kolejność: operacje i pociągnięcia idą w kolejności dodania. Zerowanie bierze numer z tablicy, numery zawijają się po 65535.
{
  const k = new M.Kolejka();
  k.poczatek(false, 1, [9, 9, 9]); k.punkt(1, 1); k.zakoncz();
  k.operacja(M.OP_WYCZYSC);
  assert.strictEqual(k.wez().bajty[0], 1);
  k.potwierdz();
  assert.strictEqual(k.wez().bajty[0], 4);
  k.zeruj(65535);
  assert.ok(k.pusta());
  k.operacja(M.OP_PONOW);
  assert.strictEqual(k.wez().seq, 0);
}

// 6. Model prądu: pusty obraz = prąd spoczynkowy, biel przy 100% przekracza limit i jest przyciemniana jak w rdzeniu.
{
  const pusty = new Uint8Array(128 * 64 * 3);
  const biel = new Uint8Array(128 * 64 * 3).fill(255);
  assert.strictEqual(M.sredniaMoc(pusty), 0);
  assert.ok(Math.abs(M.sredniaMoc(biel) - 1) < 1e-9);
  assert.ok(Math.abs(M.prad(0, 60) - 0.8) < 1e-9);
  assert.strictEqual(M.jasnoscPoLimicie(0, 60, 3.5), 60);
  const j = M.jasnoscPoLimicie(1, 100, 3.5);
  assert.ok(j > 15 && j < 20, `biel przy limicie 3,5 A: ${j}`);
  assert.ok(M.prad(1, j) <= 3.5 + 1e-9);
  const poł = new Uint8Array(128 * 64 * 3);
  poł.fill(255, 0, poł.length / 2);
  assert.ok(M.jasnoscPoLimicie(M.sredniaMoc(poł), 100, 3.5) > j, 'mniej bieli: jaśniej');
}

// 7. Współrzędne: bez obrotu i z obrotem o 90 stopni (płótno stoi bokiem w pionowym telefonie), przycięcie do płótna.
{
  assert.deepStrictEqual(Array.from(M.punktNaPlotnie(30, 12, 3, false)), [10, 4]);
  assert.deepStrictEqual(Array.from(M.punktNaPlotnie(-5, 9999, 3, false)), [0, 63]);
  // Obrót: lewa krawędź ekranu (x = 0) to dół płótna (y = 63), górna krawędź (y = 0) to lewa strona płótna (x = 0).
  assert.deepStrictEqual(Array.from(M.punktNaPlotnie(0, 0, 3, true)), [0, 63]);
  assert.deepStrictEqual(Array.from(M.punktNaPlotnie(191, 127 * 3, 3, true)), [127, 0]);
}

// 8. Kreska jak w rdzeniu: pędzel 3 wokół punktu, gumka czarna, granice płótna bez wyjścia poza bufor.
{
  const p = new Uint8Array(128 * 64 * 3);
  M.kreska(p, 10, 10, 10, 10, 3, [1, 2, 3]);
  let zapalone = 0;
  for (let i = 0; i < p.length; i += 3) if (p[i] === 1) zapalone++;
  assert.strictEqual(zapalone, 9);
  M.kreska(p, 0, 0, 3, 0, 1, [7, 7, 7]);
  assert.strictEqual(p[0], 7);
  M.kreska(p, 126, 62, 140, 70, 3, [5, 5, 5]);  // poza płótnem: nie rzuca i nie pisze poza bufor
  assert.strictEqual(p.length, 128 * 64 * 3);
}

// 9. Teksty błędów po polsku, bez pustych.
{
  for (const kodu of ['zajete', 'brak_sesji', 'seq', 'za_czesto', 'pamiec', 'nazwa', 'numer', 'pelne', 'miejsce', 'zapis', 'brak', 'uszkodzony', 'paczka', 'za_duze']) {
    assert.ok(M.tekstBledu(kodu).length > 8, kodu);
  }
  assert.strictEqual(M.tekstBledu('zajete'), 'Rysuje inny telefon.');
  assert.ok(M.tekstBledu('nieznany').length > 0);
}

// 10. Strona: polityka treści (CSP bez 'unsafe-inline': żadnych stylów w atrybutach), własna trasa skryptu i brak eval.
{
  const poczatek = html.indexOf('id="rys-sek"');
  const koniec = html.indexOf('id="plan-sek"');
  assert.ok(poczatek > 0 && koniec > poczatek);
  const sekcja = html.slice(poczatek, koniec);
  assert.ok(!/\sstyle=/.test(sekcja), 'sekcja rysowania bez style="..."');
  assert.ok(!/\son[a-z]+=/.test(sekcja), 'bez obsługi zdarzeń w atrybutach');
  assert.ok(html.includes('<script src="/rysuj.js"></script>'));
  assert.ok(!/\beval\(|new Function\(|innerHTML/.test(kod), 'bez eval i innerHTML');
  assert.ok(/touch-action:\s*none/.test(fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.css'), 'utf8')), 'płótno ma touch-action: none');
  assert.ok(/100dvh/.test(fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.css'), 'utf8')), 'pełny ekran na 100dvh');
}

console.log('rysuj.test.js: OK');
