// Dane dla testu ekranów WIG20 i MAG 7 (tests/test_spolki.cpp):
//   node tests/gen/spolki.js <katalog wyjściowy>
// Wzorce liczy makieta (tools/podglad/makieta_spolki.js) na danych przykładowych, rdzeń dostaje te same liczby w formacie
// spolki.json (tools/mock/spolki.js). Zapisuje spolki.tsv (nazwa, numer ekranu, now_utc w ms, czas ekranu w ms, plik danych),
// spolki.json, spolki_dyw.json oraz spolki_<nazwa>.rgb (128x64x3 bajtów).
const fs = require('fs');
const path = require('path');
const { spawnSync } = require('child_process');
const { zbuduj, tekst, warszawaNaUtc, KORZEN } = require('../../tools/mock/spolki');

const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });

const podglad = path.join(KORZEN, 'tools', 'podglad');
const zwykle = path.join(podglad, 'dane_spolki_przyklad.json');
const dyw = path.join(podglad, 'dane_spolki_przyklad_dyw.json');
const EKRAN = { wig20: 9, m7: 10 };  // Screen::kWig20, Screen::kMag7 (core/scheduler.h)
const TICKER = 22;                   // kSpolkiTickerSpeed (core/screens/spolki_screen.h)

// Te same klatki co tools/podglad/spolki_makieta.py: [nazwa, ekran, czas warszawski, przesunięcie paska, plik danych].
const KLATKI = [
  ['wig20', 'wig20', '2026-12-04T17:07:27.4', 0, zwykle],
  ['wig20_2', 'wig20', '2026-12-04T17:07:52.0', 330, zwykle],
  ['wig20_szary', 'wig20', '2026-12-07T17:07:14.0', 0, zwykle],
  ['wig20_zolty', 'wig20', '2026-12-08T17:07:41.0', 0, zwykle],
  ['m7', 'm7', '2026-12-04T22:03:27.4', 0, zwykle],
  ['m7_2', 'm7', '2026-12-04T22:03:52.0', 330, zwykle],
  ['m7_szary', 'm7', '2026-12-07T22:03:14.0', 0, zwykle],
  ['m7_zolty', 'm7', '2026-12-08T22:03:41.0', 0, zwykle],
  // migawka z dnia odcięcia dywidendy (pasek zaczyna się 95 diod za początkiem NVDA, który stoi na x=2)
  ['m7_dyw', 'm7', '2026-12-02T22:03:27.4', 95, dyw],
  // dodatkowe klatki ze zmianą przesunięcia paska przez koniec obiegu
  ['wig20_koniec', 'wig20', '2026-12-04T17:07:27.4', 3900, zwykle],
];

const klatki = KLATKI.map(([plik, ekran, teraz, pasek, dane]) => ({ plik, ekran, teraz, pasek, dane }));
const wej = path.join(wyjscie, 'spolki_klatki.json');
fs.writeFileSync(wej, JSON.stringify(klatki));
const wynik = spawnSync(process.execPath, [path.join(podglad, 'makieta_spolki.js'), zwykle, wej], { encoding: 'utf8', maxBuffer: 1 << 28 });
if (wynik.status !== 0) { console.error(wynik.stderr); process.exit(1); }
const obrazy = Object.fromEntries(JSON.parse(wynik.stdout).map((k) => [k.plik, k]));

const dane = JSON.parse(fs.readFileSync(zwykle, 'utf8'));
fs.writeFileSync(path.join(wyjscie, 'spolki.json'), tekst(zbuduj(dane, { mock: false })));
fs.writeFileSync(path.join(wyjscie, 'spolki_dyw.json'), tekst(zbuduj(JSON.parse(fs.readFileSync(dyw, 'utf8')), { mock: false })));

const linie = KLATKI.map(([plik, ekran, teraz, pasek, zrodlo]) => {
  const m = teraz.match(/(\d+)-(\d+)-(\d+)T(\d+):(\d+):(\d+)(?:\.(\d+))?/);
  const [y, mo, d, h, mi, s] = m.slice(1, 7).map(Number);
  const ms = m[7] ? Math.round(parseFloat('0.' + m[7]) * 1000) : 0;
  const now = warszawaNaUtc(y, mo, d, h, mi) + s * 1000 + ms;
  // Czas ekranu, dla którego rdzeń przesuwa pasek dokładnie o `pasek` diod (najmniejszy taki).
  const ekranMs = Math.ceil(pasek * 1000 / TICKER);
  if (Math.floor(ekranMs * TICKER / 1000) !== pasek) throw new Error('przesuniecie paska');
  const px = obrazy[plik].px;
  const bajty = Buffer.alloc(128 * 64 * 3);
  px.forEach((kol, i) => {
    if (!kol) return;
    for (let k = 0; k < 3; k++) bajty[i * 3 + k] = parseInt(kol.substr(1 + 2 * k, 2), 16);
  });
  fs.writeFileSync(path.join(wyjscie, 'spolki_' + plik + '.rgb'), bajty);
  return [plik, EKRAN[ekran], now, ekranMs, zrodlo === dyw ? 'spolki_dyw.json' : 'spolki.json'].join('\t');
});
fs.writeFileSync(path.join(wyjscie, 'spolki.tsv'), linie.join('\n') + '\n');
console.log(`spolki: ${linie.length} wzorcow z makiety`);
