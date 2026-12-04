// Dane wejściowe do porównania ekranów rdzenia z wzorcami golden (tests/golden/przypadki.json).
//   node tests/gen/ekrany.js <katalog wyjściowy>
// Dla każdego przypadku plik dane_*.json z liczbami makiet i linia w przypadki.tsv:
//   nazwa, numer ekranu, now_utc w ms, czas ekranu w ms, plik danych
const kCityPairMs = 10000;  // core/screens/map_screen.h
const fs = require('fs');
const path = require('path');
const { KORZEN, daneMakiet, prognozaNocy, komunikat } = require('../../tools/mock/dane_makiet');
const SW = require('../../tools/mock/swiezosc');

const wyjscie = process.argv[2];
if (!wyjscie) throw new Error('Podaj katalog wyjsciowy');
fs.mkdirSync(wyjscie, { recursive: true });

const DOBA = 86400000;
const EKRAN = { F1_Dzien: 0, F2_Mapa: 1, F3_Niebo: 2, F4_Uklad: 3 };
// Ekran świąteczny F5 i Mandelbrota sprawdzają osobne testy (test_swieta.cpp, test_mandelbrot.cpp).
const przypadki = JSON.parse(fs.readFileSync(path.join(KORZEN, 'tests', 'golden', 'przypadki.json'), 'utf8'))
  .filter((p) => !['F5_niebo_geochron', 'F7_Mandelbrot', 'F8_Warszawa'].includes(p.makieta));

const linie = przypadki.map((p) => {
  const ekran = EKRAN[p.makieta];
  if (ekran === undefined) throw new Error('Nieznana makieta ' + p.makieta);
  const chwila = Date.parse(p.czas_ekranu_utc);
  let teraz = chwila, naEkranie = 0;
  // Północ UTC wieczoru, do którego należy chwila (zimą 18:00 w Warszawie to 17:00 UTC).
  const wieczor = Math.floor((chwila + (60 - 12 * 60) * 60000) / DOBA) * DOBA;
  const dzien = Math.floor(chwila / DOBA) * DOBA;
  const dane = daneMakiet({
    dni: [dzien],
    wygenerowano: chwila,
    noc: prognozaNocy(p.przelaczniki.pogoda ?? 'pogodnie', wieczor),
    mock: false,
  });
  // Inna data wartości bieżących (próg świeżości liczony w dniach roboczych).
  if (p.przelaczniki.swieze_z) {
    for (const r of dane.rentownosci_10y) if (r.data === SW.DATA_SWIEZA) r.data = p.przelaczniki.swieze_z;
  }
  const bezDostepu = p.przelaczniki.stan_danych === 'token';
  if (p.przelaczniki.stan_danych === 'stare') {
    dane.ostrzezenia = [{ poziom: 'stare', tekst: komunikat('DANE Z 27.11 18:30, BRAK POLACZENIA') }];
  } else if (p.przelaczniki.stan_danych === 'awaria') {
    dane.ostrzezenia = [{ poziom: 'awaria', tekst: komunikat('BRAK: 10Y PL (STOOQ), POKAZUJE 27.11'), kod: '10Y_PL' }];
    dane.rentownosci_10y.find((r) => r.kod === 'PL').data = '2026-11-27';
  }
  if (ekran === 1) {
    // Makieta liczy mapę dla pełnej godziny, a sekundy zamrożonego zegara wybierają parę miast i fazę
    // migania. W rdzeniu to dwa osobne czasy; w makiecie 36 s to pełny obieg dziewięciu par i migania.
    // Mapa nie ma animacji startowej, więc porównywane są też klatki z pierwszych sekund (np. 0 ms).
    // Sekundy idą też do rdzenia (zegar z sekundami i linia nocy); ułamek sekundy steruje tylko miganiem.
    teraz = Math.floor(chwila / 1000) * 1000;
    // Makieta zmienia parę co 4 s, rdzeń co 10 s (decyzja właściciela, 4.12.2026): ten sam numer pary i ta sama faza migania.
    const wMakiecie = chwila % 36000;
    naEkranie = Math.floor(wMakiecie / 4000) * kCityPairMs + (wMakiecie % 4000);
  }
  if (p.przelaczniki.na_ekranie_ms !== undefined) naEkranie = p.przelaczniki.na_ekranie_ms;
  const plik = 'dane_' + p.nazwa + '.json';
  fs.writeFileSync(path.join(wyjscie, plik), JSON.stringify(dane));
  return [p.nazwa, ekran, teraz, naEkranie, plik, bezDostepu ? 1 : 0].join('\t');
});
fs.writeFileSync(path.join(wyjscie, 'przypadki.tsv'), linie.join('\n') + '\n');
console.log('przypadki ekranow: ' + linie.length);
