// WYGENEROWANE przez tools/zasoby/pilot.py z firmware/pilot/. Nie edytować ręcznie.
#include "pilot_strona.h"

const char kPilotIndex[] = R"PILOT(<!doctype html>
<html lang="pl">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#0b0f14">
  <meta name="apple-mobile-web-app-capable" content="yes">
  <meta name="apple-mobile-web-app-title" content="Tablica">
  <link rel="manifest" href="/manifest.webmanifest">
  <link rel="icon" href="/ikona.png">
  <link rel="apple-touch-icon" href="/ikona.png">
  <link rel="stylesheet" href="/pilot.css">
  <title>Tablica LED: pilot</title>
</head>
<body>
  <h1>Tablica LED <span>pilot</span></h1>

  <section id="parowanie" hidden>
    <p>Ten telefon nie jest jeszcze sparowany z tablicą. Naciśnij przycisk: na tablicy pojawi się sześciocyfrowy kod PIN (ważny 2 minuty). Wpisz go tutaj.</p>
    <button type="button" id="pokaz-pin">Pokaż PIN na tablicy</button>
    <label>PIN z tablicy
      <input id="pin" inputmode="numeric" autocomplete="off" maxlength="6" pattern="[0-9]*" placeholder="000000">
    </label>
    <button type="button" id="polacz">Połącz</button>
    <p id="parowanie-opis" class="opis" role="status"></p>
  </section>

  <section id="pilot" hidden>
    <canvas id="podglad" width="128" height="64" role="img" aria-label="Podgląd tablicy"></canvas>
    <p id="laczenie" class="opis" role="status" hidden>Łączenie z tablicą...</p>
    <p id="alarm" class="komunikat" role="alert" hidden></p>
    <dl class="stan">
      <div><dt>Ekran</dt><dd id="s-ekran">-</dd></div>
      <div><dt>Jasność</dt><dd id="s-jasnosc">-</dd></div>
      <div><dt>Prąd (szacunek)</dt><dd id="s-prad">-</dd></div>
      <div><dt>Dane z godziny</dt><dd id="s-dane">-</dd></div>
    </dl>
    <div id="baner" class="baner" role="status" hidden></div>
    <div id="wybor-baner" class="baner" role="status" hidden></div>

    <h2>Ekrany</h2>
    <div class="tryb" role="group" aria-label="Jak długo pokazywać">
      <button type="button" data-t="0" aria-pressed="true">Na stałe</button>
      <button type="button" data-t="15" aria-pressed="false">15 min</button>
      <button type="button" data-t="60" aria-pressed="false">1 h</button>
      <button type="button" data-t="180" aria-pressed="false">3 h</button>
    </div>
    <p id="tryb-opis" class="opis" role="status"></p>
    <p id="wybor-podpowiedz" class="opis" role="status" hidden></p>
    <div id="wybor-sekcje"></div>
    <button type="button" id="plan" class="plan" data-pilot="plan">Wróć do planu doby</button>
    <p id="reczny-stan" class="opis"></p>
    <p id="reczny" class="opis"></p>
    <p id="wybor-utrata" class="komunikat" role="status" hidden></p>
    <details id="nied" class="nied" hidden>
      <summary id="nied-sum">Niedostępne (0)</summary>
      <ul id="nied-lista" class="nied"></ul>
    </details>
    <button type="button" id="pokaz-wszystkie" aria-pressed="false">Pokaz wszystkich ekranów (po 20 s)</button>

    <h2>Jasność</h2>
    <div class="wiersz">
      <button type="button" data-pilot="ciemniej">Ciemniej</button>
      <button type="button" data-pilot="jasniej">Jaśniej</button>
      <button type="button" id="wygas" data-pilot="wygas" aria-pressed="false">Wygaś</button>
    </div>
    <label>Jasność z suwaka: <output id="suwak-wartosc">-</output>
      <input type="range" id="suwak" min="0" max="70" step="1" value="50" aria-describedby="suwak-opis">
    </label>
    <p id="suwak-opis" class="opis" role="status"></p>
    <button type="button" id="odblokuj" aria-pressed="false">Odblokuj wyższą jasność</button>
    <button type="button" id="slonce" aria-pressed="false">Jasność według Słońca</button>
    <p id="slonce-opis" class="opis"></p>
    <div class="wiersz">
      <button type="button" data-wygas="15">Wyłącz na 15 min</button>
      <button type="button" data-wygas="30">30 min</button>
      <button type="button" data-wygas="60">60 min</button>
    </div>
    <button type="button" id="kino" aria-pressed="false">Tryb kino</button>
    <p id="kino-opis" class="opis"></p>

    <details class="sekcja">
      <summary>Maszyna czasu</summary>
      <div>
        <p class="opis">Działa na ekranach: Mapa, Księżyc i niebo, Układ Słoneczny i świąteczny. Ekran Notowania pokazuje zawsze to, co jest teraz.</p>
        <div class="wiersz">
          <label>Data <input type="date" id="czas-data" min="2000-01-01" max="2101-12-31"></label>
          <label>Godzina <input type="time" id="czas-godz" value="12:00"></label>
        </div>
        <div class="wiersz">
          <button type="button" id="czas-ustaw">Ustaw</button>
          <button type="button" id="czas-teraz">Teraz</button>
        </div>
        <div class="wiersz">
          <button type="button" data-skok="-12">-1 rok</button>
          <button type="button" data-skok="-1">-1 mies.</button>
          <button type="button" data-skok="1">+1 mies.</button>
          <button type="button" data-skok="12">+1 rok</button>
          <button type="button" data-skok="60">+5 lat</button>
        </div>
        <div class="wiersz">
          <button type="button" data-bieg="-1">&laquo; wstecz</button>
          <button type="button" data-bieg="0">pauza</button>
          <button type="button" data-bieg="1">naprzód &raquo;</button>
        </div>
        <label>Tempo
          <select id="czas-tempo">
            <option value="0">minuta na sekundę</option>
            <option value="1">godzina na sekundę</option>
            <option value="2" selected>dzień na sekundę</option>
            <option value="3">tydzień na sekundę</option>
            <option value="4">miesiąc na sekundę</option>
            <option value="5">rok na sekundę</option>
          </select>
        </label>
        <p id="czas-opis" class="opis" role="status"></p>
        <h3>Widoki zapisane (do 10, w tym telefonie)</h3>
        <div class="wiersz">
          <input id="widok-nazwa" maxlength="24" placeholder="nazwa widoku">
          <button type="button" id="widok-zapisz">Zapisz bieżący widok</button>
        </div>
        <ul id="widoki" class="opis"></ul>
      </div>
    </details>

    <details class="sekcja">
      <summary>Notowania: kraj i pasek</summary>
      <div>
        <label>Kraj w pierwszym wierszu rotacji
          <select id="kraj"></select>
        </label>
        <button type="button" id="tasma-pauza" aria-pressed="false">Zatrzymaj pasek</button>
        <div class="wiersz">
          <button type="button" data-tasma="0">Pasek 0,5x</button>
          <button type="button" data-tasma="1">1x</button>
          <button type="button" data-tasma="2">2x</button>
        </div>
        <p id="tasma-opis" class="opis"></p>
        <h3>Kolory zmian</h3>
        <div class="wiersz">
          <button type="button" id="kolory0" data-kolory="0" aria-pressed="false">zielony i czerwony</button>
          <button type="button" id="kolory1" data-kolory="1" aria-pressed="false">cyjan i pomarańcz</button>
        </div>
      </div>
    </details>

    <details class="sekcja">
      <summary>Pobór prądu i koszt</summary>
      <div>
        <label>Cena prądu (zł za kWh)
          <input type="text" inputmode="decimal" id="cena-kwh" placeholder="np. 1,10" aria-describedby="prad-opis">
        </label>
        <p id="prad-opis" class="opis" role="status"></p>
      </div>
    </details>

    <details class="sekcja">
      <summary>Ustawienia ekranów</summary>
      <div>
        <label>Heat mapy: plansza w pokazie ekranów
          <select id="heat">
            <option value="-1">rotacja co 15 s</option>
            <option value="0">S&amp;P500</option>
            <option value="1">WIG</option>
            <option value="2">STOXX600</option>
            <option value="3">KRYPTO</option>
          </select>
        </label>
        <label>Mandelbrot: paleta
          <select id="paleta">
            <option value="0">złoto i błękit</option>
            <option value="1">lód</option>
            <option value="2">szarości</option>
          </select>
        </label>
      </div>
    </details>

    <details class="sekcja">
      <summary>Dane</summary>
      <div>
        <button type="button" id="odswiez">Odśwież dane teraz</button>
        <p id="dane-opis" class="opis" role="status"></p>
      </div>
    </details>

    <details class="sekcja">
      <summary>Diagnostyka</summary>
      <div>
        <p id="s-tablica" class="opis"></p>
        <button type="button" id="test-paneli">Test paneli 1 min</button>
        <p class="opis">Wzornik diod na minutę, potem tablica wraca do poprzedniego ekranu.</p>
        <ul id="diagnostyka" class="opis" role="status"></ul>
        <button type="button" id="wyloguj" class="ostrozny">Wyloguj wszystkie telefony</button>
      </div>
    </details>
  </section>

  <script src="/pilot.js"></script>
</body>
</html>
)PILOT";

const char kPilotCss[] = R"PILOT(:root { color-scheme: dark; --tlo: #0b0f14; --panel: #151b23; --tekst: #e8edf2; --przygaszony: #93a1b1; --akcent: #5ab4ff; --zly: #ff8a7a; --linia: #2b3744; }
* { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }
html { -webkit-text-size-adjust: 100%; }
body { margin: 0 auto; max-width: 30rem; padding: 16px; background: var(--tlo); color: var(--tekst); font: 16px/1.4 system-ui, sans-serif; overflow-x: hidden; }
h1 { font-size: 1.3rem; margin: 0 0 12px; }
h1 span { color: var(--akcent); font-weight: 400; }
h2 { font-size: 1rem; margin: 24px 0 8px; color: var(--akcent); }
h3 { font-size: .8rem; margin: 16px 0 6px; color: #9fb3c8; letter-spacing: .06em; text-transform: uppercase; }
canvas { width: 100%; image-rendering: pixelated; background: #000; border: 1px solid var(--linia); border-radius: 6px; display: block; aspect-ratio: 2 / 1; }
label { display: block; margin: 10px 0; color: var(--przygaszony); font-size: .9rem; }
input, select, button { font: inherit; color: var(--tekst); background: var(--panel); border: 1px solid var(--linia); border-radius: 8px; padding: 10px 12px; min-height: 44px; width: 100%; max-width: 100%; margin-top: 4px; }
#pin { letter-spacing: .3em; text-align: center; font-size: 1.4rem; }
input[type=range] { padding: 0; }
button { cursor: pointer; margin-top: 8px; touch-action: manipulation; }
button:active { background: #223041; }
button:focus { outline: none; }
:focus-visible { outline: 2px solid #fff; outline-offset: 2px; }
button[aria-pressed="true"]:not(.kafel) { background: var(--akcent); color: #06121f; border-color: var(--akcent); }
button.ostrozny { color: var(--zly); }
.wiersz { display: flex; gap: 8px; }
.wiersz > * { flex: 1; min-width: 0; }
.stan { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin: 12px 0; }
.stan div { background: var(--panel); border-radius: 8px; padding: 8px 10px; min-width: 0; }
.stan dt { font-size: .75rem; color: var(--przygaszony); }
.stan dd { margin: 2px 0 0; font-weight: 600; }
.opis { color: var(--przygaszony); font-size: .85rem; margin: 6px 0; }
ul.opis { padding-left: 1.1rem; margin: .3rem 0 1rem; overflow-wrap: anywhere; }
.komunikat { background: #3a1f1a; color: var(--zly); padding: 10px; border-radius: 8px; margin-top: 8px; }
.baner { background: #10243a; border: 1px solid var(--akcent); border-radius: 8px; padding: 8px 10px; margin: 10px 0; font-size: .9rem; }
[hidden] { display: none !important; }
/* przełącznik trybu: Na stałe, 15 min, 1 h, 3 h */
.tryb { display: grid; grid-template-columns: 1.2fr 1fr 1fr 1fr; border: 1px solid var(--linia); border-radius: 10px; overflow: hidden; margin-top: 6px; }
.tryb button { border: 0; border-left: 1px solid var(--linia); border-radius: 0; min-height: 48px; margin: 0; padding: 8px 4px; font-size: .95rem; }
.tryb button:first-child { border-left: 0; }
.tryb button[aria-pressed="true"] { background: var(--akcent); color: #06121f; font-weight: 700; }
/* kafle ekranów */
.kafle { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
.kafel { display: flex; flex-direction: column; justify-content: center; align-items: flex-start; gap: 2px; min-height: 56px; margin: 0; text-align: left; padding: 8px 10px; min-width: 0; }
.kafel .n { font-weight: 600; font-size: .95rem; line-height: 1.2; overflow-wrap: anywhere; }
.kafel .p { font-size: .72rem; color: var(--przygaszony); line-height: 1.2; overflow-wrap: anywhere; }
.kafel .z { font-size: .68rem; letter-spacing: .08em; font-weight: 700; }
.kafel.aktywny { background: var(--akcent); border-color: var(--akcent); color: #06121f; }
.kafel.aktywny .p { color: #0b2a44; }
.kafel.wroci { border-color: #7a8ea3; }
.kafel.wroci .z { color: #b9c7d6; }
.kafel.tylko-czas { border-style: dashed; color: var(--przygaszony); }
.plan { margin-top: 12px; border-color: #7a8ea3; }
.plan.wazny { background: #3a2a0a; border-color: #ff8a1a; color: #ffd9a8; font-weight: 700; }
/* zwijane sekcje */
details { margin-top: 12px; }
details.sekcja { border: 1px solid var(--linia); border-radius: 10px; margin-top: 8px; background: #10161d; padding: 0 12px; }
summary { min-height: 48px; display: flex; align-items: center; justify-content: space-between; cursor: pointer; list-style: none; font-weight: 600; }
summary::-webkit-details-marker { display: none; }
summary::after { content: "+"; color: var(--akcent); font-size: 1.3rem; }
details[open] > summary::after { content: "\2212"; }
details.sekcja > summary { color: var(--akcent); }
details.sekcja > div { padding-bottom: 12px; }
details.nied { border: 1px dashed #3a4654; border-radius: 10px; padding: 0 12px; }
details.nied > summary { color: var(--przygaszony); }
ul.nied { list-style: none; margin: 0; padding: 0 0 4px; }
ul.nied li { display: flex; justify-content: space-between; gap: 10px; padding: 10px 0; border-top: 1px solid #1e2833; font-size: .9rem; }
ul.nied .pow { color: var(--przygaszony); text-align: right; font-size: .8rem; }
)PILOT";

const char kPilotJs[] = R"PILOT(// Pilot tablicy. Strona nie liczy niczego sama: wysyła polecenia i pokazuje stan oraz klatkę z tablicy.
'use strict';
const $ = (id) => document.getElementById(id);
const EKRANY = ['Notowania', 'Mapa świata', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik diod', 'Świąteczny', 'Mandelbrot', 'Warszawa z samolotami', 'Heat mapy'];
const STANY_POBRANIA = ['błąd pobierania', 'nowe dane', 'bez zmian (dane aktualne)', 'token odrzucony: dane mogą być stare'];
const godzina = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', hour: '2-digit', minute: '2-digit' });
const dzien = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', day: '2-digit', month: '2-digit' });
let stan = null;
let sparowany = false;
let czasKlatki = 0;
let ostatniaPaleta = null;
let ostatniaHeat = null;
let suwakAktywny = false;
const TEMPA = ['minuta/s', 'godzina/s', 'dzień/s', 'tydzień/s', 'miesiąc/s', 'rok/s'];
const MAX_WIDOKOW = 10;
// Kraje rotacji w kolejności rdzenia (core/screens/day_screen.cpp, kRotation); test_pilot2 sprawdza zgodność.
const KRAJE = ['DE', 'GB', 'JP', 'FR', 'IT', 'ES', 'NL', 'CH', 'SE', 'NO', 'DK', 'FI', 'AT', 'BE', 'IE', 'PT', 'GR', 'CZ', 'HU', 'SK', 'SI', 'EE', 'LV', 'LT', 'LU', 'CA', 'MX', 'CL', 'CO', 'CR', 'AU', 'NZ', 'KR', 'IL', 'TR', 'IS'];
const TEMPA_PASKA = ['0,5x', '1x', '2x'];

// Wybór ekranów: jedna lista kafli w trzech sekcjach (Rynki, Świat i niebo, Inne). Wiersze (identyfikator, numer grupy
// rdzenia, napis, podpis) są w tej samej kolejności co tabela w rdzeniu (core/screen_choice.cpp); tests/test_wybor.cpp
// sprawdza zgodność. Dostępność każdego kafla przychodzi z tablicy (stan.wyborDost, kody ChoiceStatus), strona niczego
// sama nie ocenia. Tryb "Na stałe | 15 min | 1 h | 3 h" to minuty w poleceniu wybor (0: na stałe).
const WYBOR = [
  ['notowania', 0, 'NOTOWANIA', 'plan doby'],
  ['heat.sp500', 1, 'HEAT S&P 500', 'mapa cieplna'],
  ['heat.wig', 1, 'HEAT WIG', 'mapa cieplna'],
  ['heat.stoxx600', 1, 'HEAT STOXX 600', 'mapa cieplna'],
  ['heat.krypto', 1, 'HEAT KRYPTO', 'mapa cieplna'],
  ['omowienia.wig20', 2, 'WIG20', '20 spółek'],
  ['omowienia.mag7', 2, 'MAG 7', '7 spółek USA'],
  ['kalendarz.dzien', 3, 'KALENDARZ DZIEŃ', 'dziś'],
  ['kalendarz.tydzien', 3, 'KALENDARZ TYDZIEŃ', '7 dni'],
  ['kalendarz.miesiac', 3, 'KALENDARZ MIESIĄC', 'miesiąc'],
  ['swiat.mapa', 4, 'MAPA ŚWIATA', 'dzień i noc, zegary, ISS'],
  ['swiat.niebo', 4, 'KSIĘŻYC I NIEBO', 'faza, planety'],
  ['swiat.uklad', 4, 'UKŁAD SŁONECZNY', 'z Voyagerem 1'],
  ['swiat.swieta', 4, 'ŚWIĄTECZNY F5', 'Mikołaj, w planie 1.12-6.01'],
  ['inne.f8', 5, 'WARSZAWA, SAMOLOTY', 'F8, na żywo'],
  ['inne.mandelbrot', 5, 'MANDELBROT', 'F7, wzory'],
  ['inne.rysowanie', 5, 'RYSOWANIE', 'z telefonu'],
];
const SEKCJE = ['Rynki', 'Świat i niebo', 'Inne'];
const SEKCJA_GRUPY = [0, 0, 0, 0, 1, 2];  // grupa rdzenia (ChoiceGroup) -> sekcja strony
const KOLEJNOSC = [[0, 5, 6, 1, 2, 3, 4, 7, 8, 9], [10, 11, 12, 13], [14, 15, 16]];  // numery wierszy w kolejności kafli
const TYLKO_NA_CZAS = ['inne.f8'];  // rdzeń odrzuca je "na stałe" (F8: stałe odpytywanie adsb.fi)
const POWODY_WYBORU = ['', 'w budowie', 'wyłączone w ustawieniach', 'brak danych', 'czekam na dane z sieci'];
const NAZWY_TRYBU = { 15: '15 minut', 60: '1 godzinę', 180: '3 godziny' };
let tryb = 0;  // minuty wyboru z przełącznika, 0: na stałe
let podpowiedz = '';
let ostatniOpisWyboru = '';

// Zapytania do tablicy. Nagłówek X-Pilot zabezpiecza polecenia przed wysłaniem z cudzej strony.
// Transport: polecenia (POST) idą jedno po drugim w kolejce (tablica obsługuje kilka połączeń, ale nie ma po co ich
// mnożyć), błąd sieci ponawiamy po cichu (do 4 prób), a zapytania stanu i klatki pomijamy, gdy kolejka jest zajęta.
let wKolejce = 0;
let lancuch = Promise.resolve();
let bledyZRzedu = 0;
const CZEKANIA_PONOWIEN = [250, 600, 1200];

async function wyslijRaz(adres, metoda) {
  const odpowiedz = await fetch(adres, {
    method: metoda,
    credentials: 'same-origin',
    cache: 'no-store',
    headers: metoda === 'POST' ? { 'X-Pilot': '1' } : {},
  });
  if (odpowiedz.status === 401) {
    pokazParowanie();
    throw new Error('brak parowania');
  }
  return odpowiedz;
}

function polaczono(ok) {
  if (ok) {
    bledyZRzedu = 0;
    if ($('laczenie')) $('laczenie').hidden = true;
  } else {
    bledyZRzedu++;
    if ($('laczenie')) $('laczenie').hidden = false;  // stan "łączenie..." zamiast błędu
  }
}

async function zPonowieniami(adres, metoda) {
  for (let proba = 0; ; proba++) {
    try {
      const odpowiedz = await wyslijRaz(adres, metoda);
      if (odpowiedz.status >= 500 && proba < CZEKANIA_PONOWIEN.length) throw new TypeError('tablica zajęta');
      polaczono(true);
      return odpowiedz;
    } catch (blad) {
      if (blad.message === 'brak parowania') throw blad;
      polaczono(false);
      if (proba >= CZEKANIA_PONOWIEN.length) throw blad;
      await new Promise((r) => setTimeout(r, CZEKANIA_PONOWIEN[proba]));
    }
  }
}

function wyslij(adres, metoda = 'GET') {
  if (metoda !== 'POST') return zPonowieniami(adres, metoda);
  wKolejce++;
  const wynik = lancuch.then(() => zPonowieniami(adres, metoda));
  lancuch = wynik.then(() => {}, () => {}).then(() => { wKolejce--; });
  return wynik;
}

// Co pokazać w sekcji Ekrany (czyste funkcje, testowane w tests/pilot_js/wybor.test.js).
function kodWyboru(s, indeks) {
  return indeks === 0 ? 0 : (s && s.wyborDost && s.wyborDost[indeks] !== undefined ? s.wyborDost[indeks] : 4);
}

function tylkoNaCzas(indeks) {
  return TYLKO_NA_CZAS.includes(WYBOR[indeks][0]);
}

function powodWyboru(s, indeks) {
  const kod = kodWyboru(s, indeks);
  if (kod === 2 && tylkoNaCzas(indeks)) return 'próby F8 wyłączone w ustawieniach';
  return POWODY_WYBORU[kod] ?? 'niedostępny';
}

function wyborStaly(s) {
  return s && s.wybor > 0 && WYBOR[s.wybor] ? s.wybor : 0;
}

// Wiersz wyboru na czas, który jeszcze trwa (wg zegara tablicy), albo -1.
function wyborCzasowy(s) {
  return s && s.wyborCzas >= 0 && WYBOR[s.wyborCzas] && s.wyborCzasDo > s.teraz ? s.wyborCzas : -1;
}

// Jedno źródło prawdy o tym, co jest na tablicy: kafel "Ekran", aktywny kafel, baner i napis pod "Wróć do planu doby"
// biorą wszystko stąd (wyborCzas, wybor, ekran ze stanu tablicy). Numer wiersza kafla dla ekranu pokazywanego z planu doby.
const WIERSZ_EKRANU = { 0: 0, 1: 10, 2: 11, 3: 12, 5: 13, 6: 15, 7: 14 };  // EKRANY -> wiersz WYBOR (wzornik i heat bez kafla)
function naTablicy(s) {
  const czasowy = wyborCzasowy(s);
  const staly = wyborStaly(s);
  if (czasowy >= 0) return { wiersz: czasowy, nazwa: WYBOR[czasowy][2], rodzaj: 'czas', opis: `${WYBOR[czasowy][2]} do ${godzina.format(s.wyborCzasDo)}` };
  if (staly > 0) return { wiersz: staly, nazwa: WYBOR[staly][2], rodzaj: 'stale', opis: `${WYBOR[staly][2]} na stałe` };
  const wiersz = s && s.ekran !== undefined ? (WIERSZ_EKRANU[s.ekran] ?? -1) : 0;
  const nazwa = wiersz >= 0 ? WYBOR[wiersz][2] : String(EKRANY[s && s.ekran] ?? '?').toLocaleUpperCase('pl');
  return { wiersz, nazwa, rodzaj: s && s.reczny ? 'reczny' : 'plan', opis: s && s.reczny ? `${nazwa} ręcznie${s.recznyDo > 0 ? ' do ' + godzina.format(s.recznyDo) : ''}` : `plan doby (${nazwa})` };
}

function opisUtratyWyboru(s) {
  if (!s || !(s.wyborBrak > 0) || !WYBOR[s.wyborBrakWiersz]) return '';
  return `Ekran ${WYBOR[s.wyborBrakWiersz][2]} przestał być dostępny (${POWODY_WYBORU[s.wyborBrak] ?? 'niedostępny'}). Tablica wróciła do NOTOWAŃ.`;
}

function opisWyboru(s, minuty) {
  const staly = wyborStaly(s);
  const czasowy = wyborCzasowy(s);
  const aktywny = naTablicy(s).wiersz;
  const dostepny = (i) => kodWyboru(s, i) === 0;
  return {
    sekcje: KOLEJNOSC.map((lista, nr) => ({
      nazwa: SEKCJE[nr],
      kafle: lista.filter(dostepny).map((i) => ({
        indeks: i, napis: WYBOR[i][2], podpis: WYBOR[i][3],
        aktywny: i === aktywny,
        wroci: czasowy >= 0 && i === staly && i !== aktywny,
        tylkoNaCzas: tylkoNaCzas(i) && minuty === 0,
      })),
    })),
    niedostepne: WYBOR.map((w, i) => ({ indeks: i, napis: w[2], powod: powodWyboru(s, i) })).filter((w) => !dostepny(w.indeks)),
    baner: czasowy >= 0
      ? `Na tablicy: ${naTablicy(s).opis}, potem wraca: ${staly > 0 ? WYBOR[staly][2] : 'plan doby (NOTOWANIA)'}.`
      : '',
    planWazny: czasowy >= 0 || staly > 0,
    utrata: opisUtratyWyboru(s),
    opis: minuty === 0
      ? 'Dotknięty ekran zostaje na tablicy do zmiany, także po restarcie.'
      : `Dotknięty ekran pokaże się na ${NAZWY_TRYBU[minuty] ?? minuty + ' min'}, potem tablica wróci do poprzedniego.`,
  };
}

// Nieaktywny kafel niczego nie wysyła (tablica też by odrzuciła, ale telefon nawet nie pyta). Kafel "tylko na czas"
// (F8) bez wybranego czasu podpowiada, jak go użyć.
function wybierz(indeks) {
  if (kodWyboru(stan, indeks) !== 0) return Promise.resolve(false);
  if (tylkoNaCzas(indeks) && tryb === 0) {
    podpowiedz = `${WYBOR[indeks][2]} działa tylko na czas: wybierz 15 min, 1 h albo 3 h nad listą.`;
    pokazWybor();
    return Promise.resolve(false);
  }
  podpowiedz = '';
  return polecenie('wybor', indeks, tryb).then(() => true);
}

function znak(klasa, tekst) {
  const e = document.createElement('span');
  e.className = klasa;
  e.textContent = tekst;
  return e;
}

function kafel(k) {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = 'kafel' + (k.aktywny ? ' aktywny' : k.wroci ? ' wroci' : '') + (k.tylkoNaCzas ? ' tylko-czas' : '');
  b.setAttribute('aria-pressed', String(k.aktywny));
  b.append(znak('n', k.napis), znak('p', k.podpis));
  if (k.aktywny) b.append(znak('z', 'AKTYWNY'));
  else if (k.wroci) b.append(znak('z', 'WRÓCI TU'));
  else if (k.tylkoNaCzas) b.append(znak('z', 'tylko na czas'));
  if (k.tylkoNaCzas) b.setAttribute('aria-disabled', 'true');
  b.addEventListener('click', () => { wybierz(k.indeks).catch(() => {}); });
  return b;
}

function pokazWybor() {
  const o = opisWyboru(stan, tryb);
  const slad = JSON.stringify(o);
  if (slad !== ostatniOpisWyboru) {  // bez przebudowy kafli, gdy nic się nie zmieniło (klik w trakcie odświeżenia)
    ostatniOpisWyboru = slad;
    $('wybor-sekcje').replaceChildren(...o.sekcje.map((sekcja) => {
      const blok = document.createElement('div');
      const naglowek = document.createElement('h3');
      naglowek.textContent = sekcja.nazwa;
      const siatka = document.createElement('div');
      siatka.className = 'kafle';
      siatka.append(...sekcja.kafle.map(kafel));
      blok.append(naglowek, siatka);
      return blok;
    }));
    $('nied-sum').textContent = `Niedostępne (${o.niedostepne.length})`;
    $('nied-lista').replaceChildren(...o.niedostepne.map((w) => {
      const li = document.createElement('li');
      li.append(znak('', w.napis), znak('pow', w.powod));
      return li;
    }));
  }
  $('nied').hidden = o.niedostepne.length === 0;
  $('tryb-opis').textContent = o.opis;
  $('wybor-podpowiedz').textContent = podpowiedz;
  $('wybor-podpowiedz').hidden = !podpowiedz;
  $('wybor-baner').textContent = o.baner;
  $('wybor-baner').hidden = !o.baner;
  $('plan').className = 'plan' + (o.planWazny ? ' wazny' : '');
  $('s-ekran').textContent = naTablicy(stan).nazwa;
  $('reczny-stan').textContent = 'Na tablicy: ' + naTablicy(stan).opis + '.';
  $('wybor-utrata').textContent = o.utrata;
  $('wybor-utrata').hidden = !o.utrata;
}

function ustawTryb(minuty) {
  tryb = minuty;
  podpowiedz = '';
  for (const b of document.querySelectorAll('[data-t]')) b.setAttribute('aria-pressed', String(Number(b.dataset.t) === minuty));
  pokazWybor();
}

function pokazParowanie() {
  sparowany = false;
  $('parowanie').hidden = false;
  $('pilot').hidden = true;
}

function pokazPilota() {
  sparowany = true;
  $('parowanie').hidden = true;
  $('pilot').hidden = false;
}

async function polecenie(nazwa, wartosc = 0, minuty = 0) {
  const odpowiedz = await wyslij(`/api/polecenie?c=${nazwa}&v=${wartosc}&min=${minuty}`, 'POST');
  if (!odpowiedz.ok) komunikat('Tablica odrzuciła polecenie.');
  zaplanujStan();
}

// Po serii kliknięć jeden odczyt stanu, nie po jednym na każde.
let stanZaplanowany = null;
function zaplanujStan() {
  clearTimeout(stanZaplanowany);
  stanZaplanowany = setTimeout(odswiezStan, 300);
}

function komunikat(tekst) {
  const e = $('alarm');
  e.textContent = tekst;
  e.hidden = !tekst;
}

function opisGodziny(ms) {
  return ms > 0 ? `${godzina.format(ms)} (${dzien.format(ms)})` : 'brak';
}

async function odswiezStan() {
  if (!sparowany || document.hidden || wKolejce > 0) return;  // ukryta karta i kolejka poleceń nie męczą tablicy
  try {
    const odpowiedz = await wyslij('/api/stan');
    stan = await odpowiedz.json();
  } catch {
    if (sparowany && bledyZRzedu >= 6) komunikat('Brak połączenia z tablicą. Czy telefon jest w sieci domowej?');
    return;
  }
  if (bledyZRzedu === 0 && $('alarm').textContent.startsWith('Brak połączenia')) komunikat('');
  komunikat(stan.brakDostepu ? 'Tablica nie ma dostępu do danych (token). Pokazuje ostatnie dane.' : '');
  $('s-jasnosc').textContent = stan.wygaszona ? 'wygaszona' : `${Math.round(stan.jasnosc)}%`;
  $('s-prad').textContent = `${stan.prad.toLocaleString('pl-PL')} A`;
  $('s-dane').textContent = opisGodziny(stan.daneZ);
  $('wygas').textContent = stan.wygaszona ? 'Włącz' : 'Wygaś';
  $('wygas').setAttribute('aria-pressed', String(stan.wygaszona));
  $('slonce').setAttribute('aria-pressed', String(stan.slonce));
  $('slonce').textContent = `Jasność według Słońca: ${stan.slonce ? 'włączona' : 'wyłączona'}`;
  $('slonce-opis').textContent = stan.slonce
    ? 'Płynnie w zmierzchu cywilnym, według wysokości Słońca dla lokalizacji z ustawień.' + (stan.slonceTryb >= 0 ? ' Przełączone w pilocie do polecenia "Wróć do planu".' : '')
    : 'Obowiązuje plan godzinowy.' + (stan.slonceTryb >= 0 ? ' Przełączone w pilocie do polecenia "Wróć do planu".' : '');
  pokazWybor();
  pokazJasnosc();
  pokazPrad();
  pokazKrajIPasek();
  pokazWygaszanieIKolory();
  pokazCzas();
  pokazBaner();
  const czesci = [];
  if (stan.jasnoscReczna) czesci.push(`Jasność ręcznie ${stan.jasnoscReczna > 0 ? '+' : ''}${stan.jasnoscReczna} punktów.`);
  $('reczny').textContent = czesci.join(' ');
  // Listy pokazują faktyczny stan tablicy po każdej zmianie, także gdy zostały zaznaczone w telefonie.
  if (stan.paleta !== ostatniaPaleta) {
    ostatniaPaleta = stan.paleta;
    $('paleta').value = String(stan.paleta);
  }
  if (stan.heat !== undefined && stan.heat !== ostatniaHeat) {
    ostatniaHeat = stan.heat;
    $('heat').value = String(stan.heat);
  }
  $('dane-opis').textContent = `Dane z godziny ${opisGodziny(stan.daneZ)}. Ostatnie sprawdzenie ${opisGodziny(stan.pobranie)}` +
    (stan.pobranieStan >= 0 ? `: ${STANY_POBRANIA[stan.pobranieStan]}` : '') + '.';
  pokazDiagnostyke();
  $('s-tablica').textContent = `Wersja ${stan.wersja}. Wolna pamięć ${Math.round(stan.pamiec / 1024)} KB ` +
    `(wewnętrzna najmniej ${Math.round(stan.pamiecWewMin / 1024)} KB). WiFi ${stan.rssi} dBm.`;
}

// Prąd dla jasności p (model tablicy jest liniowy w jasności: spoczynek plus część zależna od klatki).
function pradDla(p) {
  return stan.pradSpoczynek + (stan.pradPrzy100 - stan.pradSpoczynek) * p / 100;
}

// Jasność, przy której prąd dochodzi do limitu (twardy sufit 4,0 A i limit z ustawień), dla bieżącej klatki.
function limitJasnosci() {
  const zakres = stan.pradPrzy100 - stan.pradSpoczynek;
  if (!(zakres > 0)) return 100;
  return Math.max(0, Math.min(100, (stan.limitPradu - stan.pradSpoczynek) / zakres * 100));
}

// Pobór prądu: dane z modelu tablicy (nie pomiar z watomierza). Cenę kWh wpisuje właściciel, zapis tylko w telefonie.
function pokazPrad() {
  const el = $('prad-opis');
  if (!(stan.pradSekund > 0)) { el.textContent = 'Brak danych o poborze.'; return; }
  const fmt = (x, d) => x.toLocaleString('pl-PL', { maximumFractionDigits: d });
  const wat = stan.pradTeraz * 5 / 0.9;
  const sred = stan.pradSredni * 5 / 0.9;
  const kwhDoba = sred * 24 / 1000;
  const tekst = [`Teraz ok. ${fmt(stan.pradTeraz, 2)} A (${fmt(wat, 1)} W z gniazdka).`,
    `Średnio od uruchomienia (${fmt(stan.pradSekund / 3600, 1)} h): ${fmt(stan.pradSredni, 2)} A, ${fmt(kwhDoba, 2)} kWh na dobę.`];
  const cena = parseFloat(String($('cena-kwh').value).replace(',', '.'));
  if (cena > 0) tekst.push(`Przy ${fmt(cena, 2)} zł/kWh: ${fmt(kwhDoba * cena * 365, 0)} zł rocznie.`);
  else tekst.push('Wpisz cenę kWh, żeby zobaczyć koszt roczny.');
  tekst.push('Szacunek z modelu (sprawność zasilacza 90%), do potwierdzenia watomierzem.');
  el.textContent = tekst.join(' ');
}

function pokazJasnosc() {
  const odblokowane = stan.odblokowaneDo > stan.teraz;
  const suwak = $('suwak');
  suwak.max = odblokowane ? '100' : '70';
  if (!suwakAktywny) suwak.value = String(stan.suwak >= 0 ? stan.suwak : Math.min(Math.round(stan.jasnoscZadana), Number(suwak.max)));
  const p = Number(suwak.value);
  $('suwak-wartosc').textContent = `${p}%`;
  const prad = pradDla(Math.min(p, limitJasnosci()));
  const limit = limitJasnosci();
  const opis = [`Szacunek dla bieżącego ekranu: ${prad.toLocaleString('pl-PL', { maximumFractionDigits: 2 })} A, ${(prad * 5).toLocaleString('pl-PL', { maximumFractionDigits: 1 })} W (model, nie pomiar).`];
  if (p > limit + 0.05) opis.push(`Ograniczone do ${Math.floor(limit)}% (limit prądu ${stan.limitPradu.toLocaleString('pl-PL')} A).`);
  else if (stan.jasnoscZadana - stan.jasnosc > 0.5) opis.push(`Ograniczone do ${Math.round(stan.jasnosc)}% (limit prądu).`);
  opis.push(stan.suwak >= 0 ? 'Suwak zastępuje plan do "Wróć do planu" albo przez godzinę.' : 'Teraz jasność wg planu albo Słońca.');
  $('suwak-opis').textContent = opis.join(' ');
  $('odblokuj').setAttribute('aria-pressed', String(odblokowane));
  $('odblokuj').textContent = odblokowane ? `Wyższa jasność odblokowana do ${godzina.format(stan.odblokowaneDo)}: zablokuj` : 'Odblokuj wyższą jasność (powyżej 70%)';
}

// Dni od 1.01.1970 z daty RRRR-MM-DD (polecenie "czas" dostaje dzień cywilny i minutę doby, czas warszawski).
function dniOdEpoki(tekst) {
  const [r, m, d] = tekst.split('-').map(Number);
  return Math.round(Date.UTC(r, m - 1, d) / 86400000);
}

function pokazCzas() {
  const opis = $('czas-opis');
  if (!stan.czasPrzesuniety) {
    opis.textContent = 'Czas rzeczywisty. Ustaw datę albo przesuń o miesiąc lub rok.';
    return;
  }
  const dataPelna = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit' });
  const bieg = stan.czasBieg === 0 ? 'stoi' : (stan.czasBieg > 0 ? 'naprzód' : 'wstecz') + ', ' + TEMPA[stan.czasTempo];
  opis.textContent = `Czas widoczny na tablicy: ${dataPelna.format(stan.czasWidok)} (${bieg}). Wraca sam do "teraz" ${godzina.format(stan.czasDo)} albo po "Wróć do planu".`;
  if (document.activeElement !== $('czas-tempo')) $('czas-tempo').value = String(stan.czasTempo);
}

// Widoki zapisane w tym telefonie (nie na tablicy): ekran, data i godzina, tempo i bieg.
function widoki() {
  try { return JSON.parse(localStorage.getItem('widoki') || '[]'); } catch { return []; }
}

function zapiszWidoki(lista) {
  try { localStorage.setItem('widoki', JSON.stringify(lista)); } catch { /* pamięć przeglądarki niedostępna */ }
  pokazWidoki();
}

function pokazWidoki() {
  const ul = $('widoki');
  ul.replaceChildren(...widoki().map((w, i) => {
    const li = document.createElement('li');
    const otworz = Object.assign(document.createElement('button'), { type: 'button', textContent: `${w.nazwa} (${EKRANY[w.ekran] ?? '?'}, ${w.data} ${w.godz})` });
    otworz.addEventListener('click', () => zastosujWidok(w).catch(() => {}));
    const usun = Object.assign(document.createElement('button'), { type: 'button', textContent: 'Usuń' });
    usun.addEventListener('click', () => zapiszWidoki(widoki().filter((_, j) => j !== i)));
    li.append(otworz, usun);
    return li;
  }));
}

async function zastosujWidok(w) {
  await polecenie('ekran', w.ekran, 60);
  await polecenie('czas', dniOdEpoki(w.data), Number(w.godz.slice(0, 2)) * 60 + Number(w.godz.slice(3, 5)));
  await polecenie('tempo', w.tempo);
  await polecenie('bieg', w.bieg);
}

// Baner: co jest teraz nadpisane w stosunku do planu i kiedy wróci samo (najbliższy koniec).
function pokazBaner() {
  const teraz = stan.teraz;
  const nadpisania = [];
  const konce = [];
  if (stan.reczny) { nadpisania.push('ekran'); if (stan.recznyDo > 0) konce.push(stan.recznyDo); }
  if (stan.suwak >= 0) { nadpisania.push('jasność z suwaka'); konce.push(stan.suwakDo); }
  if (stan.czasPrzesuniety) { nadpisania.push('maszyna czasu'); konce.push(stan.czasDo); }
  if (stan.pokazDo > teraz) { nadpisania.push('pokaz ekranów'); konce.push(stan.pokazDo); }
  if (stan.krajDo > teraz) { nadpisania.push('kraj przypięty'); konce.push(stan.krajDo); }
  if (stan.tasmaDo > teraz) { nadpisania.push('pasek notowań'); konce.push(stan.tasmaDo); }
  if (stan.kinoDo > teraz) { nadpisania.push('tryb kino'); konce.push(stan.kinoDo); }
  if (stan.wygaszona) { nadpisania.push('wygaszona'); if (stan.wygaszoneDo > 0) konce.push(stan.wygaszoneDo); }
  $('baner').hidden = nadpisania.length === 0;
  if (nadpisania.length === 0) return;
  const najblizszy = konce.length ? Math.min(...konce) : 0;
  $('baner').textContent = `Ręczne sterowanie: ${nadpisania.join(', ')}.` +
    (najblizszy > teraz ? ` Najbliższy powrót samoczynny za ${Math.max(1, Math.round((najblizszy - teraz) / 60000))} min.` : ' Bez samoczynnego powrotu.');
}

function pokazKrajIPasek() {
  const lista = $('kraj');
  if (lista.options.length === 0) {
    const brak = document.createElement('option');
    brak.value = '-1';
    brak.textContent = 'rotacja (bez przypinania)';
    lista.appendChild(brak);
    KRAJE.forEach((kod, i) => {
      const o = document.createElement('option');
      o.value = String(i);
      o.textContent = kod;
      lista.appendChild(o);
    });
  }
  const przypiety = stan.krajDo > stan.teraz ? stan.krajPrzypiety : -1;
  if (document.activeElement !== lista) lista.value = String(przypiety);
  const pauza = stan.tasmaDo > stan.teraz && stan.tasmaPauza;
  $('tasma-pauza').setAttribute('aria-pressed', String(pauza));
  $('tasma-pauza').textContent = pauza ? 'Pasek stoi: ruszaj' : 'Zatrzymaj pasek';
  const tempo = stan.tasmaDo > stan.teraz ? stan.tasmaTempo : 1;
  for (const b of document.querySelectorAll('[data-tasma]')) b.setAttribute('aria-pressed', String(Number(b.dataset.tasma) === tempo));
  const opis = [];
  if (przypiety >= 0) opis.push(`Kraj ${KRAJE[przypiety]} przypięty do ${godzina.format(stan.krajDo)}.`);
  if (pauza) opis.push(`Pasek zatrzymany do ${godzina.format(stan.tasmaDo)}.`);
  else if (tempo !== 1) opis.push(`Pasek ${TEMPA_PASKA[tempo]} do ${godzina.format(stan.tasmaDo)}.`);
  $('tasma-opis').textContent = opis.join(' ');
}

function pokazWygaszanieIKolory() {
  const pokaz = stan.pokazDo > stan.teraz;
  $('pokaz-wszystkie').setAttribute('aria-pressed', String(pokaz));
  $('pokaz-wszystkie').textContent = pokaz ? `Pokaz trwa do ${godzina.format(stan.pokazDo)}: zakończ` : 'Pokaz wszystkich ekranów (po 20 s)';
  const kino = stan.kinoDo > stan.teraz;
  $('kino').setAttribute('aria-pressed', String(kino));
  $('kino').textContent = kino ? 'Tryb kino włączony: wyłącz' : 'Tryb kino (5% przez 2 godziny)';
  $('kino-opis').textContent = kino ? `Kino do ${godzina.format(stan.kinoDo)}.` : '';
  if (stan.wygaszona && stan.wygaszoneDo > 0) $('wygas').textContent = `Włącz (samo za ${Math.max(1, Math.round((stan.wygaszoneDo - stan.teraz) / 60000))} min)`;
  for (const k of [0, 1]) $('kolory' + k).setAttribute('aria-pressed', String(stan.kolory === k));
}

// Sekcja Diagnostyka: same liczby z tablicy, bez wyliczania niczego po stronie telefonu.
function czasTrwania(sekundy) {
  const d = Math.floor(sekundy / 86400), g = Math.floor((sekundy % 86400) / 3600), m = Math.floor((sekundy % 3600) / 60);
  return d > 0 ? `${d} d ${g} h ${m} min` : g > 0 ? `${g} h ${m} min` : `${m} min ${sekundy % 60} s`;
}

function opisKodu(kod) {
  return kod === -1 ? 'brak połączenia' : `HTTP ${kod}`;
}

const NAZWY_EKRANOW = ['Notowania', 'Mapa', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik', 'F5 święta', 'F7 Mandelbrot', 'F8 Warszawa', 'Heat mapy', 'WIG20', 'MAG 7', 'Kalendarz'];

function czasyEkranow() {
  const lista = stan.klatkiEkranow || [];
  if (lista.length === 0) return 'jeszcze brak.';
  const ms = (us) => (us / 1000).toFixed(1);
  return lista.map(([e, n, sr, max, pokaz]) => `${NAZWY_EKRANOW[e] || e}: ${ms(sr)} / ${ms(max)} ms (panele ${ms(pokaz)} ms, ${n} klatek)`).join('; ') + '.';
}

// Kwarantanna automatu: pozycje, których nowa wartość wyglądała na błąd źródła i nie trafiła na tablicę.
function opisKwarantanny() {
  const lista = stan.kwarantanna || [];
  if (lista.length === 0) return 'brak (żadna wartość nie jest wstrzymana).';
  return lista.map((q) => `${q.poz}: odrzucona wartość ${q.wartosc === null ? 'nieznana' : q.wartosc.toLocaleString('pl-PL')}, od ${opisGodziny(q.od)}`).join('; ') + '.';
}

// Kontrola serii automatu: wartość zamrożona (ta sama przez kilka sesji) albo źródło z datą starszą niż pokazywana.
function opisKontroliSerii() {
  const lista = stan.kontrolaSerii || [];
  if (lista.length === 0) return 'brak (żadna seria nie jest zamrożona, żadne źródło nie cofnęło daty).';
  return lista.map((k) => k.powod === 'ZAMROZONA'
    ? `${k.poz}: seria zamrożona, ostatnia prawdziwa zmiana ${k.data} (na tablicy wartość stara)`
    : `${k.poz}: źródło oddało datę ${k.data}, starszą niż pokazywana (zostaje nowsza wartość)`).join('; ') + '.';
}

// Przypomnienie z kalendarza: pozycje listy YAML bez daty, do uzupełnienia na najbliższe 30 dni.
function opisKalendarza() {
  if (!stan.kalendarzWczytany) return 'tablica nie ma pliku kalendarz.json (jeszcze nie pobrany albo go nie ma w repo, powód w wierszu pobierania), więc nie wiadomo, których dat brakuje.';
  const lista = stan.kalendarzBezDaty || [];
  if (lista.length === 0) return 'wszystkie pozycje mają datę.';
  return `${lista.length} pozycji bez daty, do uzupełnienia na najbliższe 30 dni: ${lista.join(', ')}.`;
}

// Pobieranie plików dodatkowych (spolki.json, kalendarz.json): osobne połączenie, zgoda wg pamięci wewnętrznej.
const WYNIKI_PLIKU = ['jeszcze nie było próby', 'nowy plik (200)', 'bez zmian (304)', 'błąd pobierania', 'odłożone: za mało pamięci wewnętrznej, bez połączenia',
  'pliku nie ma w repo (404)', 'brak dostępu (token)', 'plik uszkodzony, zostaje poprzedni', 'plik starszy od posiadanego, zostaje obecny'];

function opisPobraniaPliku(nazwa, p) {
  if (!p) return `${nazwa}: brak danych z tablicy.`;
  const kb = (b) => (b / 1024).toFixed(1);
  let tekst = `${nazwa}: ostatnia próba ${opisGodziny(p.czas)}, wynik: ${WYNIKI_PLIKU[p.wynik] || p.wynik}`;
  if (p.wynik === 3 || p.wynik === 5 || p.wynik === 6) tekst += ` (${opisKodu(p.kod)})`;
  if (p.wynik === 4) tekst += ` (wolne ${Math.round(p.odlozWolne / 1024)} KB, największy blok ${Math.round(p.odlozBlok / 1024)} KB; wymagane 36 KB i 20 KB)`;
  tekst += `. Rozmiar ostatniego pliku: ${p.rozmiar > 0 ? kb(p.rozmiar) + ' KB' : 'brak'}. Plik na tablicy: ${p.wczytany ? 'wygenerowany ' + opisGodziny(p.wygenerowano) : 'brak'}.`;
  tekst += ` Od startu: 200 ${(p.licz || [])[0] || 0}, 304 ${(p.licz || [])[1] || 0}, błąd ${(p.licz || [])[2] || 0}, odłożone ${p.odlozenia}. Następna próba: ${opisGodziny(p.nastepne)}.`;
  return tekst;
}

function opisSpolek() {
  if (!stan.spolkiWczytane) return 'tablica nie ma pliku spolki.json (jeszcze nie pobrany albo go nie ma w repo).';
  const lista = stan.spolkiDiag || [];
  return lista.length === 0 ? 'wszystkie pozycje mają dane.' : `${lista.length} pozycji z kłopotem: ${lista.join('; ')}.`;
}

// Wynik ostatniej próby połączenia z siecią (od startu tablicy, bez haseł); numery jak WifiResult w firmware/logika/wifi_wynik.h.
function opisWynikuWifi(wynik, kod) {
  switch (wynik) {
    case 0: return 'jeszcze nie próbowano';
    case 1: return 'połączono';
    case 2: return 'złe hasło';
    case 3: return 'złe hasło albo słaby sygnał';
    case 4: return 'sieci nie widać';
    default: return kod > 0 ? `inny błąd (kod ${kod})` : 'inny błąd (brak kodu, upłynął czas)';
  }
}

// Dwie znane sieci WiFi: która działa teraz i kiedy ostatnio tablica przełączyła się na inną. Tylko nazwy sieci, bez haseł.
function opisSieciWifi() {
  const ile = stan.wifiSieci || 0;
  if (ile === 0) return 'WiFi: brak zapisanej sieci.';
  const wyniki = ` Ostatnia próba od startu: sieć 1: ${opisWynikuWifi(stan.wifiSiec1Wynik, stan.wifiSiec1Kod)}` +
    (ile > 1 ? `, sieć 2: ${opisWynikuWifi(stan.wifiSiec2Wynik, stan.wifiSiec2Kod)}` : '') + '.';
  const zapisane = (ile > 1 ? ` Zapisane sieci: 1 (${stan.wifiSiec1}), 2 (${stan.wifiSiec2}).` : ` Zapisana sieć: ${stan.wifiSiec1}.`) + wyniki;
  if (!stan.wifiSiecNr) return `WiFi: brak połączenia.${zapisane}`;
  const przelaczenie = stan.wifiPrzelaczenieMs > 0 ? `ostatnie przełączenie ${godzina.format(stan.wifiPrzelaczenieMs)}` :
    'bez przełączeń od startu';
  return `WiFi: sieć ${stan.wifiSiecNr} z ${ile} (${stan.wifiSiecNazwa}), ${przelaczenie}.${zapisane}`;
}

function pokazDiagnostyke() {
  const wiersze = [
    `Czas klatki (najdłuższa z ostatnich sekund): ${stan.klatkaMs} ms.`,
    `Czas klatki per ekran od startu (średnia, najdłuższa, w tym wysłanie na panele): ${czasyEkranow()}`,
    `Najmniejsza wolna pamięć wewnętrzna od startu: ${Math.round(stan.pamiecWewMin / 1024)} KB.`,
    `Największy wolny blok pamięci wewnętrznej: ${Math.round(stan.pamiecWewBlok / 1024)} KB. Bufory TLS w PSRAM: ${stan.tlsPsram ? 'tak' : 'nie'}. Wolny stos zadania pobierania: ${stan.stosPobierania > 0 ? Math.round(stan.stosPobierania / 1024) + ' KB' : 'jeszcze nie znany'}.`,
    `Pobrania danych od północy (czas Warszawy): ${(stan.pobraniaDzis || [0, 0, 0]).reduce((a, b) => a + b, 0)} (200 nowy plik: ${(stan.pobraniaDzis || [])[0] || 0}, 304 bez zmian: ${(stan.pobraniaDzis || [])[1] || 0}, błąd: ${(stan.pobraniaDzis || [])[2] || 0}). Wczoraj: ${(stan.pobraniaWczoraj || [0, 0, 0]).reduce((a, b) => a + b, 0)} (200: ${(stan.pobraniaWczoraj || [])[0] || 0}, 304: ${(stan.pobraniaWczoraj || [])[1] || 0}, błąd: ${(stan.pobraniaWczoraj || [])[2] || 0}). Liczone od uruchomienia tablicy, bez zapisu do pamięci.`,
    `Pamięć wewnętrzna przy ostatnim pobraniu: ${stan.pobranieSlad || 'brak'}. Alokacje bufory mbedTLS: ${stan.tlsAlokacje || 'brak danych'}.`,
    `Kwarantanna automatu danych (wartość odrzucona jako podejrzany skok, tablica pokazuje ostatnią dobrą): ${opisKwarantanny()}`,
    `Kontrola serii automatu danych: ${opisKontroliSerii()}`,
    `Kalendarz: ${opisKalendarza()}`,
    `Decyzje banków bez WYN po terminie: ${(stan.kalendarzBezWyn || []).length === 0 ? 'brak.' : 'UWAGA, ' + stan.kalendarzBezWyn.join('; ') + '.'}`,
    opisPobraniaPliku('Pobieranie spolki.json', stan.spolkiPobranie),
    opisPobraniaPliku('Pobieranie kalendarz.json', stan.kalendarzPobranie),
    stan.heatWlaczone ? opisPobraniaPliku('Pobieranie heatmapy.json', stan.heatPobranie) : 'Heat mapy: wyłączone w ustawieniach, heatmapy.json nie jest pobierany (włączenie: portal albo ustawienia).',
    `Spółki WIG20 i MAG 7 (serie zamrożone, brak danych): ${opisSpolek()}`,
    `Przyczyna ostatniego nieudanego pobrania danych: ${stan.pobranieBladOpis || 'brak (ostatnie się udało albo jeszcze nie było)'}.`,
    `Adres tablicy: ${stan.ip ? 'http://' + stan.ip : 'brak (WiFi nie działa)'}. Siła WiFi: ${stan.rssi} dBm. WiFi nie działa od: ${stan.wifiBrakS > 0 ? czasTrwania(stan.wifiBrakS) : 'działa'}.`,
    opisSieciWifi(),
    `Rozłączenia WiFi od startu: ${stan.wifiRozlaczenia}` +
      (stan.wifiRozlaczenia > 0 ? ` (ostatnie ${czasTrwania(stan.wifiRozlaczenieTemuS)} temu, kod ${stan.wifiRozlaczenieKod}; najdłuższa przerwa ${czasTrwania(stan.wifiNajdluzszaPrzerwaS)})` : '') +
      `. Próby przywrócenia WiFi przez nadzór: ${stan.wifiProby}.`,
    `Serwer pilota: ponowne uruchomienia przez nadzór ${stan.serwerRestarty}, nieudane sprawdzenia (zadanie serwera stoi) ${stan.serwerBledySprawdzenia}, obsłużone zapytania ${stan.serwerZapytania}. mDNS (tablica.local): ${stan.mdnsDziala ? 'działa' : 'NIE DZIAŁA'}, ponowne uruchomienia ${stan.mdnsRestarty}.`,
    `Wersja ${stan.wersja}, partycja ${stan.slot}: ${stan.aktualizacjaCzeka ?
      `nowa po aktualizacji, czeka na potwierdzenie (najwcześniej za ${Math.ceil(stan.doPotwierdzeniaS / 60)} min stabilnej pracy z WiFi; restart przed tym przywróci poprzednią wersję)` :
      'potwierdzona'}.`,
    `Powrót do poprzedniej wersji po nieudanej aktualizacji: ${stan.powrot ? 'był (ostatnia aktualizacja została odrzucona)' : 'nie było'}.`,
    `Światło w pokoju: ${stan.lux >= 0 ? `${Math.round(stan.lux)} lx` : 'brak odczytu (czujnik wyłączony albo niepodłączony)'}; jasność automatyczna: ${stan.autoProcent >= 0 ? `${Math.round(stan.autoProcent)}%` : 'nieaktywna (plan doby)'}.`,
    `Od uruchomienia: ${czasTrwania(stan.odStartuS)}.`,
    `Powód ostatniego restartu: ${stan.restart}.`,
    `Ostatni błąd pobierania danych: ${stan.pobranieBlad > 0 ? opisGodziny(stan.pobranieBlad) : 'brak od startu'}.`,
    `Samoloty, ostatnie zapytanie: ${stan.samolotyCzas > 0 ? `${opisGodziny(stan.samolotyCzas)}, ${opisKodu(stan.samolotyKod)}` : 'jeszcze nie było'}.`,
    `Samoloty, ostatni błąd: ${stan.samolotyBladCzas > 0 ? `${opisGodziny(stan.samolotyBladCzas)}, ${opisKodu(stan.samolotyBladKod)}` : 'brak od startu'}.`,
    `Tryb pamięci paneli: ${stan.panelTryb}.`,
    `Pamięć wewnętrzna w punktach startu (wolne / największy blok / bloki zajęte / bloki wolne):`,
    ...(stan.pamiecStart || []),
    `Pamięć wewnętrzna co 10 minut (najnowsza pierwsza; rosnące "bloki zajęte" to narastanie, rosnące "bloki wolne" to fragmentacja):`,
    ...(stan.pamiecCo10min || []).slice().reverse(),
    `Zadania (rozmiar stosu, najmniejszy wolny zapas od startu; httpd to serwer pilota):`,
    ...(stan.stosy || []),
    `Pilot: pamięć wewnętrzna przy starcie i przy obsłudze zapytań (suma zmian powinna zostać bliska zera):`,
    ...(stan.pilotPamiec || []),
    `Panele: ostatnie rysowanie ${stan.panelRysUs} µs (zmienione diody: ${stan.panelZmienione}), zamiana buforów ${stan.panelZamianaUs} µs.`,
    `Zacięcia klatki powyżej 1 s od startu: ${stan.zaciecLacznie || 0}${(stan.zaciecia || []).length ? ' (5 ostatnich, najnowsze pierwsze):' : ''}`,
    ...(stan.zaciecia || []).slice().reverse(),
    `Pamięć po ostatnich pobraniach (5, najnowsze pierwsze; przy wycieku "wolne" maleje z każdym):`,
    ...(stan.pobraniaPamiec || []).slice().reverse(),
    `Dziennik awarii (10 ostatnich, najnowszy pierwszy)${(stan.dziennik || []).length ? ':' : ': pusty'}`,
    ...(stan.dziennik || []).slice().reverse(),
  ];
  const lista = $('diagnostyka');
  lista.replaceChildren(...wiersze.map((tekst) => Object.assign(document.createElement('li'), { textContent: tekst })));
}

async function odswiezKlatke() {
  if (!sparowany || document.hidden || wKolejce > 0 || performance.now() - czasKlatki < 900) return;
  czasKlatki = performance.now();
  try {
    const bajty = new Uint8Array(await (await wyslij('/api/klatka')).arrayBuffer());
    if (bajty.length !== 128 * 64 * 3) return;
    const obraz = new ImageData(128, 64);
    for (let i = 0; i < 128 * 64; i++) {
      obraz.data[i * 4] = bajty[i * 3];
      obraz.data[i * 4 + 1] = bajty[i * 3 + 1];
      obraz.data[i * 4 + 2] = bajty[i * 3 + 2];
      obraz.data[i * 4 + 3] = 255;
    }
    const ctx = $('podglad').getContext('2d');
    ctx.putImageData(obraz, 0, 0);
    // Klatka jest przed jasnością panelu: przyciemniamy podgląd tak, jak świeci tablica.
    const jasnosc = stan ? (stan.wygaszona ? 0 : stan.jasnosc) : 100;
    ctx.fillStyle = `rgba(0,0,0,${Math.max(0, 1 - Math.max(jasnosc, 15) / 100)})`;
    ctx.fillRect(0, 0, 128, 64);
  } catch { /* następna próba za sekundę */ }
}

async function parowanie(akcja) {
  const opis = $('parowanie-opis');
  try {
    if (akcja === 'pin') {
      const odpowiedz = await fetch('/api/pin', { method: 'POST', headers: { 'X-Pilot': '1' } });
      opis.textContent = odpowiedz.ok ? 'PIN jest na tablicy. Wpisz go poniżej.' :
        'Za dużo błędnych prób. Poczekaj minutę i spróbuj jeszcze raz.';
    } else {
      const pin = $('pin').value.trim();
      const odpowiedz = await fetch('/api/paruj?pin=' + encodeURIComponent(pin), {
        method: 'POST', credentials: 'same-origin', headers: { 'X-Pilot': '1' },
      });
      if (odpowiedz.ok) {
        $('pin').value = '';
        pokazPilota();
        await odswiezStan();
      } else {
        opis.textContent = odpowiedz.status === 429 ? 'Za dużo błędnych prób. Poczekaj minutę.' :
          odpowiedz.status === 410 ? 'Najpierw naciśnij "Pokaż PIN na tablicy" (PIN ważny 2 minuty).' : 'Zły PIN.';
      }
    }
  } catch {
    opis.textContent = 'Brak połączenia z tablicą.';
  }
}

function start() {
  $('pokaz-pin').addEventListener('click', () => parowanie('pin'));
  $('polacz').addEventListener('click', () => parowanie('paruj'));
  for (const b of document.querySelectorAll('[data-pilot]')) {
    b.addEventListener('click', () => {
      let nazwa = b.dataset.pilot;
      if (nazwa === 'wygas' && stan?.wygaszona) nazwa = 'wlacz';
      polecenie(nazwa).catch(() => {});
    });
  }
  $('czas-ustaw').addEventListener('click', () => {
    const data = $('czas-data').value, godz = $('czas-godz').value;
    if (!data || !godz) { komunikat('Wpisz datę i godzinę.'); return; }
    polecenie('czas', dniOdEpoki(data), Number(godz.slice(0, 2)) * 60 + Number(godz.slice(3, 5))).catch(() => {});
  });
  $('czas-teraz').addEventListener('click', () => polecenie('teraz').catch(() => {}));
  for (const b of document.querySelectorAll('[data-skok]')) b.addEventListener('click', () => polecenie('skok', Number(b.dataset.skok)).catch(() => {}));
  for (const b of document.querySelectorAll('[data-bieg]')) b.addEventListener('click', () => polecenie('bieg', Number(b.dataset.bieg)).catch(() => {}));
  $('czas-tempo').addEventListener('change', () => polecenie('tempo', Number($('czas-tempo').value)).catch(() => {}));
  $('widok-zapisz').addEventListener('click', () => {
    const lista = widoki();
    if (lista.length >= MAX_WIDOKOW) { komunikat('Zapisanych widoków może być najwyżej 10. Usuń któryś.'); return; }
    const widok = stan?.czasPrzesuniety ? new Date(stan.czasWidok) : new Date(stan?.teraz ?? Date.now());
    const czesci = Object.fromEntries(new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Warsaw', year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit', hourCycle: 'h23' }).formatToParts(widok).map((p) => [p.type, p.value]));
    lista.push({ nazwa: $('widok-nazwa').value.trim() || 'widok', ekran: stan?.ekran ?? 1, data: `${czesci.year}-${czesci.month}-${czesci.day}`, godz: `${czesci.hour}:${czesci.minute}`, tempo: stan?.czasTempo ?? 2, bieg: stan?.czasBieg ?? 0 });
    zapiszWidoki(lista);
    $('widok-nazwa').value = '';
  });
  pokazWidoki();
  try { $('cena-kwh').value = localStorage.getItem('cenaKwh') || ''; } catch { /* brak pamięci przeglądarki */ }
  $('cena-kwh').addEventListener('input', () => {
    try { localStorage.setItem('cenaKwh', $('cena-kwh').value); } catch { /* jw. */ }
    if (stan) pokazPrad();
  });
  $('suwak').addEventListener('input', () => { suwakAktywny = true; if (stan) pokazJasnosc(); });
  $('suwak').addEventListener('change', () => {
    suwakAktywny = false;
    polecenie('jasnosc', Number($('suwak').value)).catch(() => {});
  });
  $('odblokuj').addEventListener('click', () => {
    const odblokowane = stan && stan.odblokowaneDo > stan.teraz;
    if (!odblokowane && !confirm('Odblokować jasność powyżej 70%? Tablica i tak nie przekroczy limitu prądu. Blokada wraca po godzinie albo po restarcie.')) return;
    polecenie('odblokuj', odblokowane ? 0 : 1).catch(() => {});
  });
  for (const b of document.querySelectorAll('[data-wygas]')) b.addEventListener('click', () => polecenie('wygas', 0, Number(b.dataset.wygas)).catch(() => {}));
  $('kraj').addEventListener('change', () => polecenie('kraj', Number($('kraj').value)).catch(() => {}));
  $('tasma-pauza').addEventListener('click', () => polecenie('tasma', stan && stan.tasmaDo > stan.teraz && stan.tasmaPauza ? 0 : 1).catch(() => {}));
  for (const b of document.querySelectorAll('[data-tasma]')) b.addEventListener('click', () => polecenie('tasmatempo', Number(b.dataset.tasma)).catch(() => {}));
  $('pokaz-wszystkie').addEventListener('click', () => polecenie('pokaz', stan && stan.pokazDo > stan.teraz ? 0 : 1).catch(() => {}));
  $('kino').addEventListener('click', () => polecenie('kino', stan && stan.kinoDo > stan.teraz ? 0 : 1).catch(() => {}));
  for (const b of document.querySelectorAll('[data-kolory]')) b.addEventListener('click', () => polecenie('kolory', Number(b.dataset.kolory)).catch(() => {}));
  $('slonce').addEventListener('click', () => polecenie('slonce', stan?.slonce ? 0 : 1).catch(() => {}));
  for (const b of document.querySelectorAll('[data-t]')) b.addEventListener('click', () => ustawTryb(Number(b.dataset.t)));
  // Test paneli: istniejące polecenie "ekran" z wzornikiem diod (ekran 4) na 1 minutę, potem tablica wraca do poprzedniego.
  $('test-paneli').addEventListener('click', () => polecenie('ekran', 4, 1).catch(() => {}));
  // Ujemny czas: tylko ustawia planszę dla pokazu ekranów, bez pokazywania heat map teraz.
  $('heat').addEventListener('change', () => polecenie('heat', Number($('heat').value), -1).catch(() => {}));
  $('paleta').addEventListener('change', () => polecenie('paleta', Number($('paleta').value)).catch(() => {}));
  $('odswiez').addEventListener('click', async () => {
    $('dane-opis').textContent = 'Pobieram dane...';
    try {
      const odpowiedz = await wyslij('/api/odswiez', 'POST');
      if (odpowiedz.status === 429) $('dane-opis').textContent = 'Dane odświeżano przed chwilą. Spróbuj za pół minuty.';
      else setTimeout(odswiezStan, 6000);
    } catch { /* komunikat pokazuje wyslij() */ }
  });
  $('wyloguj').addEventListener('click', async () => {
    if (!confirm('Wylogować wszystkie telefony? Każdy będzie musiał się sparować ponownie.')) return;
    try { await wyslij('/api/wyloguj', 'POST'); } catch { /* i tak wracamy do parowania */ }
    pokazParowanie();
  });
  // Pierwsze zapytanie rozstrzyga, czy ten telefon jest już sparowany.
  fetch('/api/stan', { credentials: 'same-origin', cache: 'no-store' }).then((o) => {
    if (o.ok) { pokazPilota(); return odswiezStan(); }
    pokazParowanie();
  }).catch(() => { $('parowanie').hidden = false; $('parowanie-opis').textContent = 'Brak połączenia z tablicą.'; });
  setInterval(odswiezStan, 3000);
  setInterval(odswiezKlatke, 1000);
}

start();
)PILOT";

const char kPilotManifest[] = R"PILOT({
  "name": "Tablica LED: pilot",
  "short_name": "Tablica",
  "description": "Pilot do domowej tablicy LED (tylko w sieci domowej).",
  "lang": "pl",
  "start_url": "/",
  "scope": "/",
  "display": "standalone",
  "background_color": "#0b0f14",
  "theme_color": "#0b0f14",
  "icons": [
    { "src": "/ikona.png", "sizes": "192x192", "type": "image/png", "purpose": "any" }
  ]
}
)PILOT";

const unsigned char kPilotIcon[] = {
    137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 192, 0, 0, 0, 192,
    8, 2, 0, 0, 0, 221, 190, 251, 80, 0, 0, 3, 152, 73, 68, 65, 84, 120, 218, 237, 219, 177, 77, 4,
    65, 12, 5, 208, 203, 9, 72, 40, 135, 152, 34, 174, 8, 98, 10, 35, 166, 18, 122, 57, 42, 96, 110, 214,
    227, 213, 106, 236, 39, 253, 248, 36, 190, 30, 210, 200, 246, 222, 94, 94, 223, 68, 194, 185, 169, 64, 0, 18,
    128, 4, 32, 1, 72, 4, 32, 1, 72, 182, 7, 244, 184, 127, 60, 205, 224, 119, 31, 63, 239, 243, 25, 252,
    206, 231, 239, 215, 124, 6, 191, 115, 255, 126, 204, 103, 244, 119, 77, 212, 82, 178, 31, 128, 0, 2, 8, 160,
    98, 128, 254, 235, 232, 80, 59, 131, 142, 14, 181, 51, 232, 232, 144, 158, 65, 95, 135, 244, 20, 235, 7, 32,
    128, 0, 2, 168, 24, 32, 111, 32, 111, 32, 128, 0, 2, 8, 160, 29, 1, 61, 157, 81, 174, 183, 115, 168,
    163, 167, 191, 179, 174, 103, 253, 117, 184, 111, 63, 201, 128, 38, 231, 220, 235, 237, 76, 118, 52, 249, 59, 235,
    122, 178, 254, 187, 182, 235, 39, 19, 208, 161, 93, 201, 122, 59, 79, 59, 58, 244, 59, 235, 122, 122, 246, 19,
    95, 166, 198, 122, 25, 52, 181, 248, 59, 177, 94, 6, 77, 173, 254, 93, 189, 251, 177, 141, 23, 231, 28, 2,
    144, 0, 36, 0, 137, 0, 36, 0, 73, 33, 64, 230, 55, 250, 9, 29, 213, 155, 32, 155, 176, 79, 148, 19,
    1, 100, 135, 213, 112, 199, 151, 12, 200, 22, 189, 91, 63, 249, 128, 220, 241, 180, 234, 7, 32, 128, 0, 2,
    168, 24, 32, 95, 83, 244, 233, 7, 32, 128, 0, 2, 168, 24, 32, 111, 32, 111, 32, 128, 0, 2, 8, 160,
    29, 1, 153, 68, 155, 68, 219, 133, 217, 133, 93, 177, 11, 179, 141, 183, 141, 119, 15, 228, 30, 232, 228, 123,
    32, 17, 39, 173, 2, 144, 0, 36, 0, 137, 0, 36, 0, 201, 126, 128, 204, 111, 244, 19, 1, 100, 130, 108,
    194, 62, 83, 78, 4, 144, 29, 86, 195, 29, 95, 50, 32, 91, 244, 110, 253, 228, 3, 114, 199, 211, 170, 31,
    128, 0, 2, 8, 160, 98, 128, 124, 77, 209, 167, 31, 128, 0, 2, 8, 160, 98, 128, 188, 129, 188, 129, 0,
    2, 8, 32, 128, 118, 4, 100, 18, 109, 18, 109, 23, 102, 23, 118, 197, 46, 204, 54, 222, 54, 222, 61, 144,
    123, 160, 147, 239, 129, 68, 156, 180, 10, 64, 2, 144, 0, 36, 2, 144, 0, 36, 251, 1, 50, 191, 209, 79,
    4, 144, 9, 178, 9, 251, 76, 57, 17, 64, 118, 88, 13, 119, 124, 201, 128, 108, 209, 187, 245, 147, 15, 200,
    29, 79, 171, 126, 0, 2, 8, 32, 128, 138, 1, 242, 53, 69, 159, 126, 0, 2, 8, 32, 128, 138, 1, 242,
    6, 242, 6, 2, 8, 32, 128, 0, 218, 17, 144, 73, 180, 73, 180, 93, 152, 93, 216, 21, 187, 48, 219, 120,
    219, 120, 247, 64, 238, 129, 78, 190, 7, 18, 113, 210, 42, 0, 9, 64, 2, 144, 8, 64, 2, 144, 236, 7,
    200, 252, 70, 63, 17, 64, 38, 200, 38, 236, 51, 229, 68, 0, 217, 97, 53, 220, 241, 37, 3, 178, 69, 239,
    214, 79, 62, 32, 119, 60, 173, 250, 1, 8, 32, 128, 0, 42, 6, 200, 215, 20, 125, 250, 1, 8, 32, 128,
    0, 42, 6, 200, 27, 200, 27, 8, 32, 128, 0, 2, 104, 71, 64, 38, 209, 38, 209, 118, 97, 118, 97, 87,
    236, 194, 108, 227, 109, 227, 221, 3, 185, 7, 58, 249, 30, 72, 196, 73, 171, 0, 36, 0, 9, 64, 34, 0,
    9, 64, 178, 225, 119, 97, 230, 55, 250, 137, 124, 23, 102, 130, 108, 194, 62, 81, 78, 4, 144, 29, 86, 195,
    29, 95, 50, 32, 91, 244, 110, 253, 228, 3, 114, 199, 211, 170, 31, 128, 0, 2, 8, 160, 98, 128, 124, 77,
    209, 167, 31, 128, 0, 2, 8, 160, 98, 128, 188, 129, 188, 129, 0, 2, 8, 32, 128, 118, 4, 100, 18, 109,
    18, 109, 23, 102, 23, 118, 197, 46, 204, 54, 222, 54, 222, 61, 144, 123, 160, 147, 239, 129, 68, 156, 180, 10,
    64, 2, 144, 0, 36, 2, 144, 0, 36, 251, 1, 50, 191, 209, 79, 4, 144, 9, 178, 9, 251, 76, 57, 17,
    64, 118, 88, 13, 119, 124, 201, 128, 108, 209, 187, 245, 147, 15, 200, 29, 79, 171, 126, 0, 2, 8, 32, 128,
    138, 1, 242, 53, 69, 159, 126, 0, 2, 8, 32, 128, 138, 1, 242, 6, 242, 6, 2, 8, 32, 128, 0, 218,
    17, 144, 73, 180, 73, 180, 93, 152, 93, 216, 21, 187, 48, 219, 120, 219, 120, 247, 64, 238, 129, 78, 190, 7,
    18, 113, 210, 42, 0, 9, 64, 2, 144, 8, 64, 2, 144, 236, 7, 200, 252, 70, 63, 17, 64, 38, 200, 38,
    236, 51, 229, 68, 0, 217, 97, 53, 220, 241, 37, 3, 178, 69, 239, 214, 79, 62, 32, 119, 60, 173, 250, 1,
    8, 32, 128, 0, 42, 6, 200, 215, 20, 125, 250, 1, 8, 32, 128, 0, 42, 6, 200, 27, 200, 27, 8, 32,
    128, 206, 1, 36, 98, 27, 47, 0, 9, 64, 2, 144, 8, 64, 2, 144, 0, 36, 165, 242, 7, 176, 3, 244,
    131, 3, 122, 33, 92, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130,
};
const unsigned kPilotIconSize = 977;
