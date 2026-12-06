// Pilot tablicy. Strona nie liczy niczego sama: wysyła polecenia i pokazuje stan oraz klatkę z tablicy.
'use strict';
const $ = (id) => document.getElementById(id);
const EKRANY = ['Notowania', 'Mapa świata', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik diod', 'Świąteczny', 'Mandelbrot', 'Warszawa z samolotami', 'Heat mapy'];
const STANY_POBRANIA = ['błąd pobierania', 'nowe dane', 'bez zmian (dane aktualne)', 'token odrzucony: dane mogą być stare'];
const godzina = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', hour: '2-digit', minute: '2-digit' });
const dzien = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', day: '2-digit', month: '2-digit' });
let stan = null;
let sparowany = false;
let czasKlatki = 0;
let ostatniEkran = null;
let ostatniaPaleta = null;
let ostatniaHeat = null;
let suwakAktywny = false;
const TEMPA = ['minuta/s', 'godzina/s', 'dzień/s', 'tydzień/s', 'miesiąc/s', 'rok/s'];
const MAX_WIDOKOW = 10;
// Kraje rotacji w kolejności rdzenia (core/screens/day_screen.cpp, kRotation); test_pilot2 sprawdza zgodność.
const KRAJE = ['DE', 'GB', 'JP', 'FR', 'IT', 'ES', 'NL', 'CH', 'SE', 'NO', 'DK', 'FI', 'AT', 'BE', 'IE', 'PT', 'GR', 'CZ', 'HU', 'SK', 'SI', 'EE', 'LV', 'LT', 'LU', 'CA', 'MX', 'CL', 'CO', 'CR', 'AU', 'NZ', 'KR', 'IL', 'TR', 'IS'];
const TEMPA_PASKA = ['0,5x', '1x', '2x'];

// Wybór ekranów: grupy i widoki. Wiersze (identyfikator, numer grupy, napis) są w tej samej kolejności co tabela
// w rdzeniu (core/screen_choice.cpp); tests/test_wybor.cpp sprawdza zgodność. Dostępność każdego przycisku
// przychodzi z tablicy (stan.wyborDost, kody ChoiceStatus), strona niczego sama nie ocenia.
const GRUPY_WYBORU = ['NOTOWANIA', 'HEAT MAPY', 'OMOWIENIA', 'KALENDARZ'];
const WYBOR = [
  ['notowania', 0, 'NOTOWANIA'],
  ['heat.sp500', 1, 'S&P 500'],
  ['heat.wig', 1, 'WIG'],
  ['heat.stoxx600', 1, 'STOXX 600'],
  ['heat.krypto', 1, 'KRYPTO'],
  ['omowienia.wig20', 2, 'WIG20'],
  ['omowienia.mag7', 2, 'MAG 7'],
  ['kalendarz.dzien', 3, 'DZIEŃ'],
  ['kalendarz.tydzien', 3, 'TYDZIEŃ'],
  ['kalendarz.miesiac', 3, 'MIESIĄC'],
];
const POWODY_WYBORU = ['', 'w budowie', 'wyłączone w ustawieniach', 'brak danych', 'czekam na dane z sieci'];
let otwartaGrupa = null;  // grupa, której widoki widać (null: grupa wybranego ekranu)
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

// Co pokazać w sekcji Ekrany (czysta funkcja, testowana w tests/pilot_js/wybor.test.js).
function kodWyboru(s, indeks) {
  return indeks === 0 ? 0 : (s && s.wyborDost && s.wyborDost[indeks] !== undefined ? s.wyborDost[indeks] : 4);
}

function opisUtratyWyboru(s) {
  if (!s || !(s.wyborBrak > 0) || !WYBOR[s.wyborBrakWiersz]) return '';
  const w = WYBOR[s.wyborBrakWiersz];
  return `Ekran ${GRUPY_WYBORU[w[1]]}: ${w[2]} przestał być dostępny (${POWODY_WYBORU[s.wyborBrak] ?? 'niedostępny'}). Tablica wróciła do NOTOWAŃ.`;
}

function opisWyboru(s, otwarta) {
  const aktywny = s && s.wybor > 0 && WYBOR[s.wybor] ? s.wybor : 0;
  const grupaAktywna = WYBOR[aktywny][1];
  const grupaOtwarta = otwarta === null || otwarta === undefined ? grupaAktywna : otwarta;
  return {
    grupy: GRUPY_WYBORU.map((nazwa, nr) => ({ nr, nazwa, aktywna: nr === grupaAktywna, otwarta: nr === grupaOtwarta })),
    widoki: WYBOR.map((w, indeks) => ({ indeks, grupa: w[1], napis: w[2], aktywny: indeks === aktywny, powod: POWODY_WYBORU[kodWyboru(s, indeks)] ?? 'niedostępny' }))
      .filter((w) => w.grupa === grupaOtwarta),
    utrata: opisUtratyWyboru(s),
    opis: aktywny === 0
      ? 'Na tablicy: NOTOWANIA (plan doby).'
      : `Na tablicy: ${GRUPY_WYBORU[grupaAktywna]} / ${WYBOR[aktywny][2]}. Zostaje do zmiany.` +
        (s.reczny || s.pokazDo > s.teraz ? ' Teraz czasowo pokazywany jest inny ekran, wybrany wróci po jego końcu.' : ''),
  };
}

// Nieaktywny przycisk niczego nie wysyła (tablica też by odrzuciła, ale telefon nawet nie pyta).
function wybierz(indeks) {
  if (kodWyboru(stan, indeks) !== 0) return Promise.resolve(false);
  return polecenie('wybor', indeks).then(() => true);
}

function przyciskWyboru(napis, aktywny, powod) {
  const b = document.createElement('button');
  b.type = 'button';
  const tekst = document.createElement('span');
  tekst.textContent = napis;
  b.append(tekst);
  if (aktywny) {
    const znacznik = document.createElement('span');
    znacznik.className = 'znacznik';
    znacznik.textContent = 'AKTYWNY';
    b.append(znacznik);
  }
  if (powod) {
    const opis = document.createElement('span');
    opis.className = 'powod';
    opis.textContent = powod;
    b.append(opis);
  }
  b.disabled = Boolean(powod);
  b.setAttribute('aria-pressed', String(aktywny));
  b.setAttribute('aria-disabled', String(Boolean(powod)));
  b.className = (aktywny ? 'aktywny ' : '') + (powod ? 'nieaktywny' : '');
  return b;
}

function pokazWybor() {
  const o = opisWyboru(stan, otwartaGrupa);
  const slad = JSON.stringify(o);
  if (slad !== ostatniOpisWyboru) {  // bez przebudowy przycisków, gdy nic się nie zmieniło (klik w trakcie odświeżenia)
    ostatniOpisWyboru = slad;
    $('wybor-grupy').replaceChildren(...o.grupy.map((g) => {
      const b = przyciskWyboru(g.nazwa, g.aktywna, '');
      if (g.otwarta && g.nr !== 0) b.className += ' otwarta';
      b.addEventListener('click', () => {
        if (g.nr === 0) { otwartaGrupa = null; wybierz(0).catch(() => {}); return; }
        otwartaGrupa = g.nr;
        pokazWybor();
      });
      return b;
    }));
    $('wybor-widoki').replaceChildren(...o.widoki.map((w) => {
      const b = przyciskWyboru(w.napis, w.aktywny, w.powod);
      b.addEventListener('click', () => { wybierz(w.indeks).catch(() => {}); });
      return b;
    }));
  }
  $('wybor-opis').textContent = o.opis;
  $('wybor-utrata').textContent = o.utrata;
  $('wybor-utrata').hidden = !o.utrata;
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
  $('s-ekran').textContent = EKRANY[stan.ekran] ?? '?';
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
  if (stan.reczny) czesci.push(`Ręcznie: ${EKRANY[stan.ekran]}, ${stan.recznyDo < 0 ? 'do odwołania' : 'do ' + godzina.format(stan.recznyDo)}.`);
  else czesci.push('Tablica pokazuje plan doby.');
  if (stan.jasnoscReczna) czesci.push(`Jasność ręcznie ${stan.jasnoscReczna > 0 ? '+' : ''}${stan.jasnoscReczna} punktów.`);
  $('reczny').textContent = czesci.join(' ');
  // Listy pokazują faktyczny stan tablicy po każdej zmianie, także gdy zostały zaznaczone w telefonie.
  if (stan.ekran !== ostatniEkran) {
    ostatniEkran = stan.ekran;
    if ($('ekran').querySelector(`option[value="${stan.ekran}"]`)) $('ekran').value = String(stan.ekran);
  }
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
  if (stan.wybor > 0) nadpisania.push('wybrany ekran (zostaje do zmiany)');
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
  $('baner-tekst').textContent = `Ręczne sterowanie: ${nadpisania.join(', ')}.` +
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

// Dwie znane sieci WiFi: która działa teraz i kiedy ostatnio tablica przełączyła się na inną. Tylko nazwy sieci, bez haseł.
function opisSieciWifi() {
  const ile = stan.wifiSieci || 0;
  if (ile === 0) return 'WiFi: brak zapisanej sieci.';
  const zapisane = ile > 1 ? ` Zapisane sieci: 1 (${stan.wifiSiec1}), 2 (${stan.wifiSiec2}).` : ` Zapisana sieć: ${stan.wifiSiec1}.`;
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
    `Kalendarz: ${opisKalendarza()}`,
    `Decyzje banków bez WYN po terminie: ${(stan.kalendarzBezWyn || []).length === 0 ? 'brak.' : 'UWAGA, ' + stan.kalendarzBezWyn.join('; ') + '.'}`,
    opisPobraniaPliku('Pobieranie spolki.json', stan.spolkiPobranie),
    opisPobraniaPliku('Pobieranie kalendarz.json', stan.kalendarzPobranie),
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
    `Zmiana sieci WiFi: ${stan.siecPowrot ? 'ostatnia zmiana sieci nie połączyła się w ciągu 2 minut, tablica wróciła do poprzedniej sieci' : 'bez cofania'}.`,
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
  $('wybor-notowania').addEventListener('click', () => { otwartaGrupa = null; polecenie('wybor', 0).catch(() => {}); });
  $('pokaz').addEventListener('click', () => polecenie('ekran', Number($('ekran').value), Number($('czas').value)).catch(() => {}));
  $('heat').addEventListener('change', () => polecenie('heat', Number($('heat').value), Number($('czas').value)).catch(() => {}));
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
