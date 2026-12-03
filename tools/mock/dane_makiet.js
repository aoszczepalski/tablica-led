// Dane przykładowe wyjęte z kodu makiet (design/finalna/zrodla_js/), w formacie dane.json.
// Korzystają z nich mock/dane.json i testy zgodności ekranów. Liczby z makiet; wyjątek: nowe pozycje paska i zmiany M/W (patrz pasekPrzykladowy).
const fs = require('fs');
const path = require('path');

const SW = require('./swiezosc');

const KORZEN = path.resolve(__dirname, '..', '..');
const zrodlo = (n) => fs.readFileSync(path.join(KORZEN, 'design', 'finalna', 'zrodla_js', n), 'utf8');

// Wycina z kodu makiety literał stojący po "const NAZWA = " i go oblicza.
function literal(kod, nazwa) {
  const start = kod.indexOf('const ' + nazwa + ' = ');
  if (start < 0) throw new Error('Brak stalej ' + nazwa);
  let i = start + ('const ' + nazwa + ' = ').length;
  const poczatek = i;
  let glebokosc = 0, cudzyslow = null;
  for (; i < kod.length; i++) {
    const c = kod[i];
    if (cudzyslow) { if (c === cudzyslow) cudzyslow = null; continue; }
    if (c === "'" || c === '"') cudzyslow = c;
    else if (c === '{' || c === '[') glebokosc++;
    else if (c === '}' || c === ']') { glebokosc--; if (glebokosc === 0) break; }
  }
  return new Function('return (' + kod.slice(poczatek, i + 1) + ');')();
}

// Sprawdza, że makieta nadal zawiera liczbę albo napis, który tu powtarzamy.
function wymagaj(kod, fragment) {
  if (!kod.includes(fragment)) throw new Error('Makieta sie zmienila, brak fragmentu: ' + fragment);
  return fragment;
}

const dzien = zrodlo('dzien.js');
const mapa = zrodlo('mapa.js');
const D = literal(dzien, 'D');
const T = literal(dzien, 'T');
const EX = literal(dzien, 'EX');
const OECD = literal(dzien, 'OECD');
const SCENARIUSZE = literal(zrodlo('niebo.js'), 'S');
const KODY = ['PL', 'US', ...OECD];

const brakujace = KODY.filter((k) => !D[k] || !EX[k]);
if (brakujace.length) throw new Error('Brak danych w makiecie dla: ' + brakujace.join(' '));

const iso = (ms) => new Date(ms).toISOString().replace('.000Z', 'Z');
// Przykładowe dni to zima, czas warszawski = UTC+1.
const WARSZAWA = 60;

// Godziny faz GPW z makiety, w minutach czasu warszawskiego.
const FAZY = [['PRZED OTW.', 510, 540], ['NOTOWANIA', 540, 1010], ['PRZED ZAMK.', 1010, 1020], ['DOGRYWKA', 1020, 1025]];
for (const [, a, b] of FAZY) wymagaj(dzien, 'inR(wm, ' + a + ', ' + b + ')');

// Sesje giełdy w dniu podanym jako północ UTC.
const sesje = (kod, polnoc) => {
  const [strefa, godziny] = EX[kod];
  return godziny.map(([a, b]) => [iso(polnoc + (a - strefa) * 60000), iso(polnoc + (b - strefa) * 60000)]);
};
const fazyGpw = (polnoc) => FAZY.map(([faza, a, b]) => (
  { od: iso(polnoc + (a - WARSZAWA) * 60000), do: iso(polnoc + (b - WARSZAWA) * 60000), faza }));

// Godzinowa prognoza 18:00-07:00 (krótsze tablice scenariusza trzymają ostatnią wartość).
function prognozaNocy(scenariusz, polnoc) {
  const sc = SCENARIUSZE[scenariusz];
  if (!sc) throw new Error('Brak scenariusza ' + scenariusz);
  const godz = (tab, i) => tab[Math.min(i, tab.length - 1)];
  return Array.from({ length: 14 }, (_, i) => ({
    czas_utc: iso(polnoc + (18 * 60 + i * 60 - WARSZAWA) * 60000),
    T: godz(sc.T, i), Td: godz(sc.Td, i), chm_n: godz(sc.low, i), chm_s: godz(sc.mid, i), chm_w: godz(sc.high, i),
    wiatr: godz(sc.w, i), porywy: godz(sc.g, i), wiatr_250: godz(sc.jet, i), aod: godz(sc.aod, i),
    opad: godz(sc.pr ?? [0], i),
  }));
}

// Orbita przykładowa zgodna z uproszczonym modelem ISS z makiety mapy: nachylenie, okres i długość
// węzła w chwili 29.11.2026 00:00 UTC. To NIE są prawdziwe elementy stacji.
function tlePrzykladowe() {
  const nachylenie = 51.64, okres = 92.9, dlugoscWezla = 40;
  wymagaj(mapa, 'inc = 51.64 * rad');
  wymagaj(mapa, 'tm / 92.9');
  wymagaj(mapa, '+ 40;');
  wymagaj(mapa, 'Date.UTC(2026, 10, 29, 0, 0)');
  const d = (Date.UTC(2026, 10, 29) - Date.UTC(2000, 0, 1, 12)) / 86400000;
  const gwiazdowy = ((280.46061837 + 360.98564736629 * d) % 360 + 360) % 360;
  const wezel = (gwiazdowy + dlugoscWezla) % 360;
  const suma = (l) => l + String([...l].reduce((s, c) => s + (c >= '0' && c <= '9' ? Number(c) : c === '-' ? 1 : 0), 0) % 10);
  const pole = (x, miejsca, szerokosc) => x.toFixed(miejsca).padStart(szerokosc, ' ');
  return [
    suma('1 25544U 98067A   26333.00000000  .00000000  00000-0  00000-0 0  999'),
    suma('2 25544 ' + pole(nachylenie, 4, 8) + ' ' + pole(wezel, 4, 8) + ' 0000000 ' + pole(0, 4, 8) + ' ' +
      pole(0, 4, 8) + ' ' + pole(1440 / okres, 8, 11) + '00000'),
  ];
}

const DATA = SW.DATA_SWIEZA;
const data10y = (k) => (SW.OPOZNIONE.includes(k) || SW.BEZ_BENCHMARKU.includes(k) ? SW.DATA_STARA : DATA);

// Pasek notowań od 3.12.2026 (20 pozycji, decyzja właściciela). Trzynaście pierwszych liczb to liczby z makiety
// (T w dzien.js), siedem nowych pozycji i wszystkie zmiany M (miesiąc) oraz W (tydzień) to PRZYKŁADOWE liczby
// wyłącznie dla mocka i wzorców (w makiecie ich nie ma); prawdziwe liczy automat. ATH: "od szczytu" 0 to rekord.
const NOWE_POZYCJE = [
  // nazwa, wartość, zmiana D, od szczytu
  ['KOSPI', '4150', 0.48, -2.6], ['WIG20', '4202', 0.35, -1.1], ['MWIG40', '10878', 0.21, 0], ['SWIG80', '28923', 0.09, -0.4],
  ['MDAX', '31250', -0.31, -3.8], ['ETH', '3180', -1.65, -35.2], ['GBPPLN', '4.8300', 0.06, null],
];
const MW = { // nazwa: [zmiana M, zmiana W]
  SPX: [2.84, 0.91], NASDAQ: [3.51, 1.22], BTC: [-6.80, -2.35], WIG: [4.12, 1.05], DAX: [1.43, -0.60],
  STOXX600: [0.92, 0.38], NIKKEI: [-1.74, 0.55], EURUSD: [0.62, -0.18], EURPLN: [-0.41, 0.07], USDPLN: [-1.02, 0.25],
  ZLOTO: [3.30, 1.45], SREBRO: [8.90, 3.10], ROPA: [-4.60, 2.20], KOSPI: [5.20, 1.60], WIG20: [3.05, 0.88],
  MWIG40: [4.75, 1.31], SWIG80: [2.10, 0.42], MDAX: [0.55, -0.90], ETH: [-9.40, -3.70], GBPPLN: [-0.77, 0.12],
};
const KOLEJNOSC_PASKA = ['SPX', 'NASDAQ', 'STOXX600', 'NIKKEI', 'KOSPI', 'WIG', 'WIG20', 'MWIG40', 'SWIG80', 'DAX', 'MDAX',
  'BTC', 'ETH', 'EURUSD', 'EURPLN', 'USDPLN', 'GBPPLN', 'ZLOTO', 'SREBRO', 'ROPA'];
function pasekPrzykladowy(wygenerowano) {
  const wszystkie = [...T, ...NOWE_POZYCJE];
  return KOLEJNOSC_PASKA.map((nazwa) => {
    const [, wartosc, zmiana, odSzczytu] = wszystkie.find((t) => t[0] === nazwa);
    return {
      nazwa, wartosc: Number(wartosc), zmiana_proc_1d: zmiana, zmiana_proc_1m: MW[nazwa][0], zmiana_proc_1w: MW[nazwa][1],
      ...(odSzczytu === null ? {} : { od_szczytu_proc: odSzczytu }),
      czas_utc: iso(wygenerowano),
    };
  });
}

// Dane z makiet jako obiekt dane.json. Sesje i fazy na dni podane jako północe UTC.
function daneMakiet({ dni, wygenerowano, noc, mock = true }) {
  wymagaj(dzien, "const temp = '-3°'");
  wymagaj(dzien, "'part'");
  return {
    wersja: 2,
    mock,
    wygenerowano_utc: iso(wygenerowano),
    stopy: KODY.map((k) => ({ kod: k, wartosc: D[k][0], zmiana_1m: D[k][1], data: DATA, zrodlo: 'mock' })),
    rentownosci_10y: KODY.map((k) => ({
      kod: k,
      ...(D[k][2] === null ? { wartosc: null } : { wartosc: D[k][2], zmiana_1m: D[k][3], data: data10y(k), zrodlo: 'mock' }),
      ...(SW.BEZ_BENCHMARKU.includes(k) ? { bez_benchmarku: true } : {}),
    })),
    pasek: pasekPrzykladowy(wygenerowano),
    gieldy: KODY.map((k) => ({ kod: k, sesje_utc: dni.flatMap((d) => sesje(k, d)) })),
    gpw_fazy_utc: dni.flatMap(fazyGpw),
    // Temperatura i ikona z ekranu dziennego.
    pogoda: { teraz: { temp: -3, ikona: 'part' }, noc },
    iss_tle: tlePrzykladowe(),
    ostrzezenia: [],
  };
}

// Komunikat awarii albo starych danych z makiety, bez początkowego "! ".
function komunikat(tekst) {
  wymagaj(dzien, "'! " + tekst + "'");
  return tekst;
}

module.exports = { KORZEN, KODY, daneMakiet, prognozaNocy, komunikat, iso };
