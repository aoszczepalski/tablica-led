// Strona symulatora. Cały obraz, plan doby i pobór prądu liczy rdzeń C++ (rdzen.js),
// tutaj są tylko kontrolki, zegar symulacji i rysowanie diod na canvasie.
import { pamiec, pobierzPrywatne } from './prywatne.js';
import { ETYKIETY_WYBORU, EKRANY, wczytajRdzen } from './rdzen.js';
import { opisDodatkowych, przywrocWybor, wczytajDodatkowe, zapamietajWybor } from './zrodla.js';

const $ = (id) => document.getElementById(id);
const KLUCZ = 'tablica-led-symulator';

const DOMYSLNE = {
  poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0,
  wybor: '-1', trybJasnosci: 0, ogranicznik: true, wygladPanelu: true, kropki: true, poswiata: true, panele: false,
  watyCzarny: 0, watySzary: 0, paleta: 0, heatPlansza: -1, kalendarzWidok: 0, czasReczny: 0, autoJasnosc: false, jasnoscSlonce: true, slonceDzien: 6, slonceNoc: -6, swiatloPokoju: 20,
};

// Ustawienia widoku pamiętane w przeglądarce; brak pamięci niczego nie psuje.
function wczytajUstawienia() {
  try {
    const zapisane = JSON.parse(localStorage.getItem(KLUCZ) ?? '{}');
    const wynik = { ...DOMYSLNE };
    for (const k of Object.keys(DOMYSLNE)) if (typeof zapisane[k] === typeof DOMYSLNE[k]) wynik[k] = zapisane[k];
    return wynik;
  } catch {
    return { ...DOMYSLNE };
  }
}
const u = wczytajUstawienia();
// Strona prób (/proby/) leży pod stroną główną i bierze dane stamtąd.
const PROBY = location.pathname.includes('/proby/');
const DANE_JSON = PROBY ? '../dane.json' : 'dane.json';
const PODSTAWA = PROBY ? '../' : '';  // gdzie leży publikowany dane.json i pliki dodatkowe
function zapiszUstawienia() {
  try { localStorage.setItem(KLUCZ, JSON.stringify(u)); } catch { /* tryb prywatny */ }
}

// ---------- zegar symulacji ----------
const zegar = { baza: Date.now(), od: performance.now(), predkosc: 1, pauza: false };
const czasSymulacji = () => zegar.baza + (zegar.pauza ? 0 : (performance.now() - zegar.od) * zegar.predkosc);
function ustawCzas(ms) {
  zegar.baza = ms;
  zegar.od = performance.now();
  kluczEkranu = '';
  odswiez();
}
function przestawZegar(zmiana) {
  zegar.baza = czasSymulacji();
  zegar.od = performance.now();
  Object.assign(zegar, zmiana);
  pokazPrzyciskiCzasu();
  odswiez();
}

const warszawa = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', hour: '2-digit', minute: '2-digit' });
const dwie = (n) => String(n).padStart(2, '0');
const hm = (minuty) => dwie(Math.floor(minuty / 60)) + ':' + dwie(minuty % 60);
const naMinuty = (tekst) => {
  const [g, m] = tekst.split(':').map(Number);
  return Number.isFinite(g) && Number.isFinite(m) ? g * 60 + m : null;
};
const liczba = (x, miejsca) => x.toLocaleString('pl-PL', { minimumFractionDigits: miejsca, maximumFractionDigits: miejsca });

// ---------- rysowanie diod ----------
const plotno = $('diody');
const ctx = plotno.getContext('2d');
const utworz = (w, h) => Object.assign(document.createElement('canvas'), { width: w, height: h });
const male = utworz(128, 64);
const maleCtx = male.getContext('2d');
let skala = 0, warstwa, maska, zgaszone, brudne = true, ostatniPodglad = null;

function maskaKropek(kolor) {
  const c = utworz(128 * skala, 64 * skala);
  const g = c.getContext('2d');
  const kafel = utworz(skala, skala);
  const k = kafel.getContext('2d');
  k.fillStyle = kolor;
  k.beginPath();
  k.arc(skala / 2, skala / 2, skala * 0.41, 0, 2 * Math.PI);
  k.fill();
  g.fillStyle = g.createPattern(kafel, 'repeat');
  g.fillRect(0, 0, c.width, c.height);
  return c;
}

function dopasujSkale() {
  const szerokosc = plotno.clientWidth * (window.devicePixelRatio || 1);
  const nowa = Math.max(3, Math.min(16, Math.round(szerokosc / 128)));
  if (nowa === skala) return;
  skala = nowa;
  plotno.width = 128 * skala;
  plotno.height = 64 * skala;
  warstwa = utworz(plotno.width, plotno.height);
  maska = maskaKropek('#fff');
  zgaszone = maskaKropek('#0e0e0e');
  brudne = true;
}

function namaluj(piksele) {
  maleCtx.putImageData(new ImageData(piksele, 128, 64), 0, 0);
  const { width: w, height: h } = plotno;
  ctx.globalCompositeOperation = 'source-over';
  ctx.globalAlpha = 1;
  ctx.fillStyle = '#000';
  ctx.fillRect(0, 0, w, h);
  if (u.kropki) {
    const g = warstwa.getContext('2d');
    g.globalCompositeOperation = 'source-over';
    g.imageSmoothingEnabled = false;
    g.clearRect(0, 0, w, h);
    g.drawImage(male, 0, 0, w, h);
    g.globalCompositeOperation = 'destination-in';
    g.drawImage(maska, 0, 0);
    ctx.drawImage(zgaszone, 0, 0);
    ctx.globalCompositeOperation = 'lighter';
    ctx.drawImage(warstwa, 0, 0);
  } else {
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(male, 0, 0, w, h);
  }
  if (u.poswiata) {
    // Rozmyte powiększenie klatki dodane do obrazu.
    ctx.globalCompositeOperation = 'lighter';
    ctx.globalAlpha = 0.18;
    ctx.imageSmoothingEnabled = true;
    ctx.drawImage(male, 0, 0, w, h);
  }
  ctx.globalCompositeOperation = 'source-over';
  ctx.globalAlpha = 1;
  if (u.panele) {
    ctx.fillStyle = 'rgba(0, 220, 255, 0.85)';
    const gr = Math.max(1, Math.round(skala / 6));
    ctx.fillRect(w / 2 - gr / 2, 0, gr, h);
    ctx.fillRect(0, h / 2 - gr / 2, w, gr);
  }
}

// ---------- pętla ----------
let rdzen = null, stan = null, ostatniPokazany = -1, ostatniWybrany = '', ostatniaDostepnosc = '', kluczEkranu = '', startEkranu = 0, ostatniOpis = 0, dzienOsi = '';

// Rysuje od razu po zmianie ustawień, bez czekania na następną klatkę animacji
// (w tle przeglądarka daje ich tylko kilka na sekundę).
function odswiez() {
  ostatniOpis = 0;
  brudne = true;
  klatka();
}

// ---------- ekran F8: nagrania samolotów ----------
const EKRAN_F8 = 7;
let nagraniaWczytane = false;

function bladNagran(tekst) {
  const e = $('f8-blad');
  e.textContent = tekst;
  e.hidden = !tekst;
}

async function pobierzTekst(adres) {
  const odpowiedz = await fetch(adres, { cache: 'no-cache' });
  if (!odpowiedz.ok) throw new Error(`brak pliku ${adres}`);
  return odpowiedz.text();
}

async function wybierzNagranie(plik) {
  try {
    rdzen.wczytajNagranie(await pobierzTekst('nagrania/' + plik));
    bladNagran('');
    kluczEkranu = '';  // odtwarzanie od początku
    odswiez();
  } catch (e) {
    bladNagran('Nie udało się wczytać nagrania: ' + e.message);
  }
}

// Pokazuje wybór nagrania i podpisy źródeł tylko dla F8; pliki pobiera przy pierwszym wejściu.
async function pokazF8() {
  const widac = stan?.pokazany === EKRAN_F8;
  $('f8-wybor').hidden = !widac;
  $('f8-zrodla').hidden = !widac;
  if (!widac || nagraniaWczytane || !rdzen) return;
  nagraniaWczytane = true;
  try {
    rdzen.wczytajTrasy(await pobierzTekst('nagrania/trasy_mock.json'));
    const lista = JSON.parse(await pobierzTekst('nagrania/lista.json'));
    $('nagranie').replaceChildren(...lista.map((n) => Object.assign(document.createElement('option'),
      { value: n.plik, textContent: n.opis })));
    $('nagranie').addEventListener('change', () => wybierzNagranie($('nagranie').value));
    if (lista.length) await wybierzNagranie(lista[0].plik);
  } catch (e) {
    nagraniaWczytane = false;
    bladNagran('Nie udało się wczytać nagrań: ' + e.message);
  }
}

// Suwak jest logarytmiczny: 0 = 1 lx, 20 = 100 lx, 50 = 100000 lx.
function luksyZSuwaka() {
  return Math.round(10 ** (u.swiatloPokoju / 10));
}

// ---------- lista ekranów z tabeli wyboru rdzenia (core/screen_choice) ----------
// Które ekrany są na liście i czy są dostępne, mówi rdzeń. Tu są tylko napisy do identyfikatorów z tabeli.
const POWODY = ['', 'w budowie', 'wyłączone w ustawieniach', 'brak danych', 'czekam na dane'];
let tabelaWyboru = [];
const nazwaWyboru = (wiersz) => ETYKIETY_WYBORU[tabelaWyboru[wiersz]?.id] ?? tabelaWyboru[wiersz]?.id ?? '?';

function zbudujListeEkranow() {
  tabelaWyboru = rdzen.tabelaWyboru();
  const lista = $('ekran');
  lista.replaceChildren(new Option('Według planu', '-1'),
    ...tabelaWyboru.map((w, i) => new Option(nazwaWyboru(i), 't:' + i)),
    new Option('Wzornik diod (serwisowy)', 'e:4'));
}

// Wiersz bez ekranu, danych albo ustawienia jest wyszarzony z powodem (kod ChoiceStatus z rdzenia).
function odswiezDostepnosc() {
  const kody = tabelaWyboru.map((_, i) => rdzen.dostepnoscWyboru(i)).join();
  if (kody === ostatniaDostepnosc) return;
  ostatniaDostepnosc = kody;
  tabelaWyboru.forEach((_, i) => {
    const o = [...$('ekran').options].find((x) => x.value === 't:' + i);
    const kod = rdzen.dostepnoscWyboru(i);
    o.disabled = kod !== 0;
    o.textContent = nazwaWyboru(i) + (kod === 0 ? '' : ` (${POWODY[kod] ?? 'niedostępny'})`);
  });
}

function klatka() {
  if (!rdzen || !skala) return;
  const teraz = czasSymulacji();
  const opcje = () => ({
    teraz, naEkranie: performance.now() - startEkranu, ekran: -1,
    trybJasnosci: u.trybJasnosci, wygladPanelu: u.wygladPanelu,
  });
  rdzen.slonce(u.jasnoscSlonce, u.slonceDzien, u.slonceNoc);
  rdzen.swiatlo(u.autoJasnosc, luksyZSuwaka());
  stan = rdzen.rysuj(opcje());
  zapamietajWybor(rdzen);
  const klucz = stan.reczny ? 'reczny ' + stan.pokazany + ' ' + stan.recznyOd : stan.pokazany + ' ' + stan.poczatek;
  if (klucz !== kluczEkranu) {
    // Nowy ekran: zegar animacji rusza od zera.
    kluczEkranu = klucz;
    startEkranu = performance.now();
    stan = rdzen.rysuj(opcje());
  }
  const podglad = rdzen.podglad();
  if (brudne || !ostatniPodglad || podglad.some((v, i) => v !== ostatniPodglad[i])) {
    namaluj(podglad);
    ostatniPodglad = podglad;
    brudne = false;
  }
  if (performance.now() - ostatniOpis > 100) {
    ostatniOpis = performance.now();
    opisz(teraz);
  }
}

function petla() {
  klatka();
  requestAnimationFrame(petla);
}

function opisz(teraz) {
  const data = `${stan.rok}-${dwie(stan.miesiac)}-${dwie(stan.dzien)}`;
  const minuta = stan.godzina * 60 + stan.minuta;
  const dni = ['pon.', 'wt.', 'śr.', 'czw.', 'pt.', 'sob.', 'niedz.'];
  if (stan.pokazany !== ostatniPokazany) {
    ostatniPokazany = stan.pokazany;
    pokazF8();
  }
  $('s-ekran').textContent = EKRANY[stan.pokazany] + (stan.reczny ? ' (ręcznie)' : '');
  // Lista ekranów pokazuje to, co jest na tablicy: wybór na czas, wybór na stałe, ręczny ekran albo "według planu".
  // Bez sprawdzania fokusu: lista zostaje zaznaczona po wyborze, a ma zawsze pokazywać faktyczny stan rdzenia.
  const wiersz = stan.wyborCzas >= 0 && stan.wyborCzasDo > teraz ? stan.wyborCzas : stan.wybor > 0 ? stan.wybor : -1;
  let wybrany = wiersz >= 0 ? 't:' + wiersz : stan.reczny ? 'e:' + stan.pokazany : '-1';
  if (![...$('ekran').options].some((o) => o.value === wybrany)) wybrany = '-1';
  if (wybrany !== ostatniWybrany) {
    ostatniWybrany = wybrany;
    $('ekran').value = wybrany;
  }
  odswiezDostepnosc();
  $('pilot-wygas').textContent = stan.wygaszona ? 'Włącz' : 'Wygaś';
  $('pilot-wygas').setAttribute('aria-pressed', String(stan.wygaszona));
  const pilot = [];
  if (stan.wyborCzas >= 0 && stan.wyborCzasDo > teraz) pilot.push(`Wybór na czas: ${nazwaWyboru(stan.wyborCzas)} do ${warszawa.format(stan.wyborCzasDo)}`);
  if (stan.wybor > 0) pilot.push(`Na stałe: ${nazwaWyboru(stan.wybor)}`);
  if (stan.reczny) pilot.push(`Ręcznie: ${EKRANY[stan.pokazany]}, ${stan.recznyDo < 0 ? 'do odwołania' : 'do ' + warszawa.format(stan.recznyDo)}`);
  if (stan.jasnoscReczna) pilot.push(`jasność ${stan.jasnoscReczna > 0 ? '+' : ''}${stan.jasnoscReczna} punktów`);
  if (stan.wygaszona) pilot.push('wygaszona');
  const opisPilota = pilot.length ? pilot.join('; ') + '.' : 'Tablica pokazuje plan doby.';
  if ($('pilot-stan').textContent !== opisPilota) $('pilot-stan').textContent = opisPilota;
  $('s-czas').textContent = `${dni[stan.dzienTygodnia]} ${dwie(stan.dzien)}.${dwie(stan.miesiac)}.${stan.rok} ` +
    `${hm(minuta)}:${dwie(stan.sekunda)}`;
  const pora = u.trybJasnosci === 1 ? 'dzienna' : u.trybJasnosci === 2 ? 'nocna' : stan.noc ? 'nocna' : 'dzienna';
  const przyciemnione = stan.jasnosc < stan.jasnoscUstawiona;
  $('s-jasnosc').textContent = `${Math.round(stan.jasnosc)}% (${pora})` +
    (przyciemnione ? `, przyciemnione z ${Math.round(stan.jasnoscUstawiona)}%: bez tego ` +
      `${liczba(stan.amperyBezLimitu, 2)} A` : '');
  if (stan.autoWazna) {
    $('s-jasnosc').textContent += `, automatyczna: ${Math.round(stan.autoProcent)}% przy ${Math.round(stan.luksy)} lx`;
  }
  $('s-prad').textContent = `${liczba(stan.ampery, 2)} A (${liczba(stan.ampery * 5, 1)} W)`;
  const zaDuzo = stan.ampery > rdzen.progOstrzezenia;
  $('s-prad-pole').classList.toggle('za-duzo', zaDuzo);
  const ostrzezenie = $('ostrzezenie-pradu');
  ostrzezenie.hidden = !zaDuzo;
  const tekst = `Ta klatka bierze ponad ${liczba(rdzen.progOstrzezenia, 1)} A. Bezpiecznik ma ${rdzen.bezpiecznik} A: ` +
    'zmniejsz jasność albo liczbę świecących diod.';
  if (zaDuzo && ostrzezenie.textContent !== tekst) ostrzezenie.textContent = tekst;

  if (document.activeElement !== $('data')) $('data').value = data;
  if (document.activeElement !== $('godzina')) $('godzina').value = hm(minuta);
  if (document.activeElement !== $('suwak')) $('suwak').value = minuta;
  odswiezOs(data, teraz);
  const dalej = `Według planu teraz: ${EKRANY[stan.wedlugPlanu]}, do ${warszawa.format(stan.koniec)}.`;
  if ($('co-dalej').textContent !== dalej) $('co-dalej').textContent = dalej;
}

// ---------- oś planu doby ----------
let granice = null;
function odswiezOs(data, teraz) {
  const klucz = `${data} ${u.poczatekDnia} ${u.poczatekNocy}`;
  const os = $('os');
  if (klucz !== dzienOsi) {
    dzienOsi = klucz;
    const [r, m, d] = data.split('-').map(Number);
    granice = { od: rdzen.czasWarszawski(r, m, d, 0, 0), do: rdzen.czasWarszawski(r, m, d + 1, 0, 0) };
    const procent = (t) => ((t - granice.od) / (granice.do - granice.od)) * 100;
    os.replaceChildren(...rdzen.planDoby(r, m, d).map((o) => {
      const i = document.createElement('i');
      i.className = 'e' + o.ekran;
      i.style.left = procent(o.poczatek) + '%';
      i.style.width = procent(o.koniec) - procent(o.poczatek) + '%';
      i.title = `${warszawa.format(o.poczatek)} ${EKRANY[o.ekran]}`;
      return i;
    }), document.createElement('b'));
    $('os-godziny').replaceChildren(...[0, 3, 6, 9, 12, 15, 18, 21].map((g) => {
      const s = document.createElement('span');
      s.textContent = g + ':00';
      s.style.left = procent(rdzen.czasWarszawski(r, m, d, g, 0)) + '%';
      return s;
    }));
  }
  os.lastElementChild.style.left = ((teraz - granice.od) / (granice.do - granice.od)) * 100 + '%';
}

// ---------- kontrolki ----------
function pokazPrzyciskiCzasu() {
  $('pauza').setAttribute('aria-pressed', String(zegar.pauza));
  $('pauza').textContent = zegar.pauza ? 'Wznów' : 'Pauza';
  for (const p of document.querySelectorAll('[data-predkosc]')) {
    p.setAttribute('aria-pressed', String(Number(p.dataset.predkosc) === zegar.predkosc));
  }
}

function zastosujUstawienia() {
  rdzen?.ustawienia(u);
  pokazF8();
  $('o-dzien').textContent = u.jasnoscDzien + '%';
  $('o-noc').textContent = u.jasnoscNoc + '%';
  $('o-swiatlo').textContent = luksyZSuwaka() + ' lx';
  $('blad-planu').hidden = u.poczatekDnia < u.poczatekNocy;
  dzienOsi = '';
  zapiszUstawienia();
  odswiez();
}

function ustawZPol(minuta) {
  const [r, m, d] = $('data').value.split('-').map(Number);
  if (!r || r < 2024 || r > 2040 || minuta === null) return;
  ustawCzas(rdzen.czasWarszawski(r, m, d, Math.floor(minuta / 60), minuta % 60));
}

function podlaczKontrolki() {
  $('data').addEventListener('change', () => ustawZPol(naMinuty($('godzina').value)));
  $('godzina').addEventListener('change', () => ustawZPol(naMinuty($('godzina').value)));
  $('suwak').addEventListener('input', () => ustawZPol(Number($('suwak').value)));
  $('pauza').addEventListener('click', () => przestawZegar({ pauza: !zegar.pauza }));
  for (const p of document.querySelectorAll('[data-predkosc]')) {
    p.addEventListener('click', () => przestawZegar({ predkosc: Number(p.dataset.predkosc), pauza: false }));
  }
  $('teraz').addEventListener('click', () => {
    przestawZegar({ predkosc: 1, pauza: false });
    ustawCzas(Date.now());
  });
  $('nastepna').addEventListener('click', () => {
    // Trzy sekundy przed końcem odcinka, w prawdziwym tempie, żeby zobaczyć przejście.
    przestawZegar({ predkosc: 1, pauza: false });
    const koniec = stan.koniec - czasSymulacji() > 3500 ? stan.koniec : rdzen.rysuj({ teraz: stan.koniec + 1 }).koniec;
    ustawCzas(koniec - 3000);
  });

  const os = $('os');
  os.addEventListener('click', (e) => {
    const r = os.getBoundingClientRect();
    const udzial = Math.min(0.9999, Math.max(0, (e.clientX - r.left) / r.width));
    ustawCzas(Math.floor((granice.od + udzial * (granice.do - granice.od)) / 60000) * 60000);
  });
  os.addEventListener('keydown', (e) => {
    const krok = { ArrowLeft: -15, ArrowRight: 15 }[e.key];
    if (!krok) return;
    e.preventDefault();
    ustawCzas(czasSymulacji() + krok * 60000);
  });

  // [identyfikator, klucz ustawienia, jak czytać, jak wpisać]
  const pola = [
    ['ekran', 'wybor', (e) => e.value],
    ['czas-reczny', 'czasReczny', (e) => Number(e.value)],
    ['tryb-jasnosci', 'trybJasnosci', (e) => Number(e.value)],
    ['jasnosc-dzien', 'jasnoscDzien', (e) => Number(e.value)],
    ['jasnosc-noc', 'jasnoscNoc', (e) => Number(e.value)],
    ['bity', 'bity', (e) => Number(e.value)],
    ['paleta', 'paleta', (e) => Number(e.value)],
    ['heat-plansza', 'heatPlansza', (e) => Number(e.value)],
    ['kalendarz-widok', 'kalendarzWidok', (e) => Number(e.value)],
    ['waty-czarny', 'watyCzarny', (e) => Number(e.value) || 0],
    ['waty-szary', 'watySzary', (e) => Number(e.value) || 0],
    ['wygaszenie', 'wygaszenieMs', (e) => Number(e.value)],
    ['poczatek-dnia', 'poczatekDnia', (e) => naMinuty(e.value), hm],
    ['poczatek-nocy', 'poczatekNocy', (e) => naMinuty(e.value), hm],
    ['ogranicznik', 'ogranicznik', (e) => e.checked],
    ['jasnosc-slonce', 'jasnoscSlonce', (e) => e.checked],
    ['slonce-dzien', 'slonceDzien', (e) => Number(e.value)],
    ['slonce-noc', 'slonceNoc', (e) => Number(e.value)],
    ['auto-jasnosc', 'autoJasnosc', (e) => e.checked],
    ['swiatlo-pokoju', 'swiatloPokoju', (e) => Number(e.value)],
    ['wyglad-panelu', 'wygladPanelu', (e) => e.checked],
    ['kropki', 'kropki', (e) => e.checked],
    ['poswiata', 'poswiata', (e) => e.checked],
    ['panele', 'panele', (e) => e.checked],
  ];
  for (const [id, klucz, czytaj, pisz] of pola) {
    const e = $(id);
    if (e.type === 'checkbox') e.checked = u[klucz];
    else e.value = pisz ? pisz(u[klucz]) : u[klucz];
    e.addEventListener(e.type === 'range' ? 'input' : 'change', () => {
      const v = czytaj(e);
      if (v === null) return;
      u[klucz] = v;
      zastosujUstawienia();
    });
  }

  // Pilot: te same polecenia, które rdzeń przyjmie z telefonu (core/remote).
  const wyslij = (nazwa, wartosc = 0, minuty = 0) => {
    rdzen.polecenie(nazwa, wartosc, minuty, Math.floor(czasSymulacji()));
    kluczEkranu = '';
    odswiez();
  };
  const ekranZListy = () => {
    const wartosc = u.wybor;
    kluczEkranu = '';
    if (wartosc === '-1') return wyslij('plan');
    if (wartosc.startsWith('e:')) return wyslij('ekran', Number(wartosc.slice(2)), u.czasReczny);
    // Wiersz tabeli wyboru: rdzeń sam odmawia ekranu bez danych albo (F8) wyboru na stałe.
    const przyjety = rdzen.wybierzEkranNaCzas(Number(wartosc.slice(2)), u.czasReczny, Math.floor(czasSymulacji()));
    $('wybor-info').textContent = przyjety ? '' : 'Rdzeń odmówił: ten ekran jest teraz niedostępny albo działa tylko na czas.';
    odswiez();
  };
  $('ekran').addEventListener('change', ekranZListy);
  $('czas-reczny').addEventListener('change', () => { if (u.wybor !== '-1') ekranZListy(); });
  for (const b of document.querySelectorAll('[data-pilot]')) {
    b.addEventListener('click', () => {
      let nazwa = b.dataset.pilot;
      if (nazwa === 'wygas' && stan?.wygaszona) nazwa = 'wlacz';
      wyslij(nazwa);
    });
  }

  $('png-klatka').addEventListener('click', () => {
    const rgb = rdzen.klatka();
    const rgba = new Uint8ClampedArray(128 * 64 * 4);
    for (let i = 0; i < 128 * 64; i++) rgba.set([rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], 255], i * 4);
    const c = utworz(128, 64);
    c.getContext('2d').putImageData(new ImageData(rgba, 128, 64), 0, 0);
    zapiszPng(c, '128x64');
  });
  $('png-widok').addEventListener('click', () => zapiszPng(plotno, 'diody'));

  for (const r of document.querySelectorAll('input[name="zrodlo"]')) {
    r.addEventListener('change', () => wybierzDane(r.value));
  }
  $('plik').addEventListener('change', () => wczytajPlik($('plik').files[0]));
  $('zapisz-token').addEventListener('click', () => {
    if (!$('token').value.trim()) return opiszToken('Pole jest puste.');
    const zapisany = prywatna.zapiszToken($('token').value);
    $('token').value = '';
    if (!zapisany) return opiszToken('Przeglądarka nie pozwala zapisać tokenu (tryb prywatny?).');
    wybierzDane('prywatne');
  });
  $('usun-token').addEventListener('click', () => {
    prywatna.zapiszToken('');
    $('token').value = '';
    wybierzDane('prywatne');
  });
  $('pobierz-teraz').addEventListener('click', () => wybierzDane('prywatne'));
}

function zapiszPng(c, rodzaj) {
  const nazwa = `tablica_${stan.rok}-${dwie(stan.miesiac)}-${dwie(stan.dzien)}_` +
    `${dwie(stan.godzina)}${dwie(stan.minuta)}_ekran${stan.pokazany}_${rodzaj}.png`;
  c.toBlob((blob) => {
    const a = Object.assign(document.createElement('a'), { href: URL.createObjectURL(blob), download: nazwa });
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  });
}

// ---------- dane ----------
let wyborDanych = 0;

function pokazDane(skad, dane) {
  const znacznik = $('znacznik-danych');
  znacznik.classList.toggle('prawdziwe', Boolean(dane && !dane.mock));
  const rodzaj = dane?.mock ? 'MOCK (przykładowe)' : 'prawdziwe';
  znacznik.textContent = dane ? `DANE: ${rodzaj}, ${skad}` : `DANE: brak (${skad})`;
}

// Plik czyta rdzeń C++, ten sam parser co na tablicy.
function przyjmij(skad, tekst) {
  const dane = rdzen.wczytajDane(tekst);
  pokazDane(skad, dane);
  const kiedy = dane.wygenerowano ? new Date(dane.wygenerowano).toISOString().slice(0, 16).replace('T', ' ') : '?';
  $('opis-danych').textContent = `Wygenerowane: ${kiedy} (UTC). Krajów: ${dane.krajow}, ` +
    `notowań: ${dane.notowan}, rozmiar: ${liczba(new Blob([tekst]).size / 1024, 1)} KB.`;
  odswiez();
}

// Nieudane wczytanie: tablica pokazuje "BRAK DANYCH" zamiast liczb z poprzedniego źródła.
function brakDanych(skad, opis) {
  rdzen.bezDanych();
  pokazDane(skad, null);
  $('opis-danych').textContent = opis;
  odswiez();
}

async function pobierz(nr, skad, adres, brak) {
  try {
    const odpowiedz = await fetch(adres, { cache: 'no-cache' });
    if (!odpowiedz.ok) throw new Error(odpowiedz.status === 404 ? brak : 'błąd ' + odpowiedz.status);
    const tekst = await odpowiedz.text();
    if (nr === wyborDanych) przyjmij(skad, tekst);
  } catch (e) {
    if (nr === wyborDanych) brakDanych(skad, 'Nie wczytano: ' + e.message);
  }
}

// ---------- prywatne repo ----------
const prywatna = pamiec();

function opiszToken(tekst) {
  $('stan-tokenu').textContent = tekst ?? (prywatna.token() ? 'Token zapisany w tej przeglądarce.' : 'Brak tokenu.');
}

// Zachowanie jak na tablicy: nieudane pobranie zostawia ostatni dobry plik. Odrzucony albo brakujący
// token pokazuje go na żółto z datami i komunikatem, chwilowy kłopot z siecią niczego nie oznacza.
async function pobierzZRepo(nr) {
  const wynik = await pobierzPrywatne(prywatna.token());
  if (nr !== wyborDanych) return;
  if (wynik.stan === 'ok') {
    try {
      przyjmij('prywatne', wynik.tekst);
      prywatna.zapiszPlik(wynik.tekst);
      opiszToken('Token działa. Dane pobrane z prywatnego repo.');
      return;
    } catch (e) {
      wynik.opis = 'plik z repo jest uszkodzony: ' + e.message;
    }
  }
  let ostatnie = null;
  rdzen.bezDanych();
  try {
    if (prywatna.plik()) ostatnie = rdzen.wczytajDane(prywatna.plik());
  } catch { /* uszkodzona kopia: jak brak danych */ }
  const odrzucone = wynik.stan === 'brak-dostepu';
  rdzen.brakDostepu(odrzucone);
  pokazDane(odrzucone ? 'prywatne, BRAK DOSTĘPU' : 'prywatne, ostatnie pobranie nieudane', ostatnie);
  // Stare dane nie dostają zielonego znacznika.
  $('znacznik-danych').classList.remove('prawdziwe');
  $('opis-danych').textContent = `Nie pobrano: ${wynik.opis}. ` +
    (ostatnie ? 'Tablica pokazuje ostatnie pobrane dane.' : 'Nie ma jeszcze żadnych pobranych danych.');
  opiszToken();
  odswiez();
}

function wybierzDane(rodzaj) {
  const nr = ++wyborDanych;
  if (rdzen) wczytajPlikiDodatkowe(rodzaj === 'mock').catch(() => {});
  $('plik').hidden = rodzaj !== 'plik';
  $('pole-tokenu').hidden = rodzaj !== 'prywatne';
  if (rodzaj === 'prywatne') {
    opiszToken();
    pobierzZRepo(nr);
    return;
  }
  if (rodzaj === 'mock') pobierz(nr, 'z paczki', 'dane/mock.json', 'brak pliku mock.json');
  else if (rodzaj === 'siec') {
    pobierz(nr, 'publikowane', DANE_JSON, 'na tej stronie nie ma pliku dane.json');
  } else if ($('plik').files[0]) wczytajPlik($('plik').files[0]);
  else brakDanych('z pliku', 'Wybierz plik.');
}

// Na start: z zapisanym tokenem dane prywatne; inaczej publikowane, a gdy ich nie ma (np. podgląd
// lokalny), przykładowe.
async function wybierzDomyslne() {
  if (prywatna.token()) {
    document.querySelector('input[name="zrodlo"][value="prywatne"]').checked = true;
    wybierzDane('prywatne');
    return;
  }
  const nr = ++wyborDanych;
  try {
    const odpowiedz = await fetch(DANE_JSON, { cache: 'no-cache' });
    if (!odpowiedz.ok) throw new Error('błąd ' + odpowiedz.status);
    const tekst = await odpowiedz.text();
    if (nr !== wyborDanych) return;
    przyjmij('publikowane', tekst);
    document.querySelector('input[name="zrodlo"][value="siec"]').checked = true;
  } catch {
    if (nr === wyborDanych) wybierzDane('mock');
  }
}

async function wczytajPlik(plik) {
  if (!plik) return;
  const nr = ++wyborDanych;
  try {
    if (plik.size > 1_000_000) throw new Error('plik większy niż 1 MB');
    const tekst = await plik.text();
    if (nr === wyborDanych) przyjmij('z pliku', tekst);
  } catch (e) {
    if (nr === wyborDanych) brakDanych('z pliku', 'Nie wczytano: ' + e.message);
  }
}

// WIG20 i MAG 7, kalendarz i heat mapy: tokenem z prywatnego repo, inaczej publikowane albo przykładowe z paczki.
async function wczytajPlikiDodatkowe(tylkoPaczka = false) {
  const lista = await wczytajDodatkowe(rdzen, { podstawa: PODSTAWA, paczka: 'dane/', tylkoPaczka });
  $('opis-plikow').textContent = opisDodatkowych(lista);
  odswiez();
}

// ---------- tryb "tylko tablica" ----------
let ukryjNakladke = 0;
function pokazNakladke() {
  $('nakladka').classList.add('widoczna');
  $('n-znacznik').textContent = $('znacznik-danych').textContent;
  clearTimeout(ukryjNakladke);
  ukryjNakladke = setTimeout(() => $('nakladka').classList.remove('widoczna'), 5000);
}
function ustawTylkoTablica(wlacz) {
  document.body.classList.toggle('tylko-tablica', wlacz);
  $('nakladka').hidden = !wlacz;
  if (wlacz) {
    $('n-ekran').value = $('ekran').value;
    pokazNakladke();
  } else {
    clearTimeout(ukryjNakladke);
    $('nakladka').classList.remove('widoczna');
  }
  dopasujSkale();
  odswiez();
}
function podlaczTylkoTablica() {
  const lista = $('n-ekran');
  for (const o of $('ekran').options) lista.add(new Option(o.textContent, o.value));
  $('tylko-tablica').addEventListener('click', () => {
    ustawTylkoTablica(true);
    // Pełny ekran tam, gdzie przeglądarka pozwala (iPhone nie pozwala: zostaje sam widok strony).
    document.documentElement.requestFullscreen?.().catch(() => {});
  });
  $('n-wyjdz').addEventListener('click', () => {
    ustawTylkoTablica(false);
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
  });
  document.addEventListener('fullscreenchange', () => {
    if (!document.fullscreenElement && document.body.classList.contains('tylko-tablica')) ustawTylkoTablica(false);
  });
  lista.addEventListener('change', () => {
    $('ekran').value = lista.value;
    $('ekran').dispatchEvent(new Event('change'));
    pokazNakladke();
  });
  $('n-dane').addEventListener('click', () => {
    wybierzDane(document.querySelector('input[name="zrodlo"]:checked')?.value ?? 'siec');
    pokazNakladke();
  });
  // Dotknięcie albo ruch myszy pokazuje pasek na 5 s; w trybie na TV nic nie zasłania obrazu na stałe.
  document.addEventListener('pointerdown', (e) => {
    if (document.body.classList.contains('tylko-tablica') && !e.target.closest('.nakladka')) pokazNakladke();
  });
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && document.body.classList.contains('tylko-tablica')) ustawTylkoTablica(false);
  });
  window.addEventListener('resize', () => { dopasujSkale(); odswiez(); });
}

// ---------- start ----------
async function start() {
  try {
    const odpowiedz = await fetch('symulator.wasm', { cache: 'no-cache' });
    if (!odpowiedz.ok) throw new Error('błąd ' + odpowiedz.status);
    rdzen = await wczytajRdzen(await odpowiedz.arrayBuffer());
  } catch (e) {
    $('blad').hidden = false;
    $('blad').textContent = 'Nie udało się uruchomić symulatora: ' + e.message;
    return;
  }
  zbudujListeEkranow();
  await wczytajPlikiDodatkowe();
  przywrocWybor(rdzen);  // jak start tablicy: wybór na stałe wraca, tryby czasowe nie
  dopasujSkale();
  podlaczKontrolki();
  zastosujUstawienia();
  pokazPrzyciskiCzasu();
  new ResizeObserver(() => { dopasujSkale(); odswiez(); }).observe(plotno);
  wybierzDomyslne();
  // Automat publikuje nowy plik co pół godziny; otwarta strona sprawdza co 10 minut.
  setInterval(() => {
    const wybrane = document.querySelector('input[name="zrodlo"]:checked')?.value;
    if (wybrane === 'siec' || wybrane === 'prywatne') wybierzDane(wybrane);
  }, 10 * 60 * 1000);
  petla();
  // Przeglądarka wstrzymuje animacje w ukrytej karcie; po powrocie rysujemy od razu.
  document.addEventListener('visibilitychange', () => { if (!document.hidden) odswiez(); });
  fetch('wersja.json', { cache: 'no-cache' }).then((o) => o.json()).then((w) => {
    const galaz = w.galaz || 'nieznana';
    $('wersja').textContent = `Wersja ${w.commit}, gałąź ${galaz}, zbudowana ${w.zbudowano_utc} (UTC), kompilator ${w.kompilator}.`;
    $('rog-wersji').textContent = `rdzeń ${w.commit} (${galaz})`;
    if (PROBY || w.podglad) {
      const baner = $('baner-proby');
      baner.hidden = false;
      baner.textContent = `PRÓBA, nie wydanie. Gałąź ${galaz}, commit ${w.commit}, zbudowana ${w.zbudowano_utc} (UTC). ` +
        'Wersja z main jest pod adresem nadrzędnym.';
      document.title = `PRÓBA ${galaz} ${w.commit}: ${document.title}`;
    }
  }).catch(() => {});
  podlaczTylkoTablica();
}

start();
