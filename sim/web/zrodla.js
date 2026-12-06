// Skąd symulator bierze pliki dodatkowe (WIG20 i MAG 7, kalendarz, heat mapy) i dane.json dla pilota.
// Czyta je rdzeń C++ (rdzen.js), tu tylko wybór źródła i opis, skąd plik pochodzi.
//
// Kolejność, taka sama jak dla dane.json na stronie symulatora:
//   1. z zapisanym tokenem: prywatne repo (tak samo jak firmware, ten sam adres i ten sam token),
//   2. plik publikowany obok strony (automat dopisuje go tylko tam, gdzie dane są publiczne, np. kalendarz),
//   3. przykładowy z paczki (mock, liczby zmyślone, oznaczone w pliku).
// Token idzie wyłącznie w nagłówku Authorization (prywatne.js). Bez tokenu nic prywatnego nie jest pobierane.
import { ADRES_KALENDARZ, ADRES_SPOLKI, pamiec, pobierzPlikPrywatny, pobierzPrywatne } from './prywatne.js';

async function tekstZ(pobierz, adres) {
  const odpowiedz = await pobierz(adres, { cache: 'no-cache' });
  if (!odpowiedz.ok) throw new Error(`brak pliku ${adres}`);
  return odpowiedz.text();
}

// Opis pochodzenia z samego pliku: mock to "mock": true, podgląd heat map to "podglad": true.
function rodzajPliku(tekst) {
  try {
    const o = JSON.parse(tekst);
    if (o.mock === true) return 'mock';
    if (o.podglad === true) return 'podglad';
  } catch { /* rdzeń i tak odrzuci zły plik */ }
  return 'prawdziwe';
}

// podstawa: adres katalogu, w którym leży publikowany dane.json (z ukośnikiem na końcu).
// paczka: adres katalogu z przykładowymi plikami (dane/).
// Zwraca listę { plik, skad: 'prywatne' | 'publikowane' | 'paczka' | 'brak', rodzaj: 'prawdziwe' | 'mock' | 'podglad' }.
export async function wczytajDodatkowe(rdzen, { podstawa, paczka, pobierz = fetch, magazyn, tylkoPaczka = false } = {}) {
  const token = tylkoPaczka ? '' : pamiec(magazyn).token();
  const pliki = [
    { plik: 'spolki.json', prywatny: ADRES_SPOLKI, wczytaj: (t) => rdzen.wczytajSpolki(t) },
    { plik: 'kalendarz.json', prywatny: ADRES_KALENDARZ, wczytaj: (t) => rdzen.wczytajKalendarz(t) },
    { plik: 'heatmapy.json', prywatny: null, wczytaj: (t) => rdzen.wczytajHeat(t) },
  ];
  const wynik = [];
  for (const p of pliki) {
    let opis = { plik: p.plik, skad: 'brak', rodzaj: 'prawdziwe' };
    const zrodla = [];
    if (token && p.prywatny) {
      zrodla.push(['prywatne', async () => {
        const w = await pobierzPlikPrywatny(token, p.prywatny, pobierz);
        if (w.stan !== 'ok') throw new Error(w.opis);
        return w.tekst;
      }]);
    }
    if (!tylkoPaczka) zrodla.push(['publikowane', () => tekstZ(pobierz, podstawa + p.plik)]);
    zrodla.push(['paczka', () => tekstZ(pobierz, paczka + p.plik)]);
    for (const [skad, daj] of zrodla) {
      try {
        const tekst = await daj();
        p.wczytaj(tekst);
        opis = { plik: p.plik, skad, rodzaj: rodzajPliku(tekst) };
        break;
      } catch { /* następne źródło */ }
    }
    wynik.push(opis);
  }
  return wynik;
}

// Jedno zdanie o plikach dodatkowych do pokazania na stronie.
export function opisDodatkowych(lista) {
  const nazwy = { 'spolki.json': 'WIG20 i MAG 7', 'kalendarz.json': 'Kalendarz', 'heatmapy.json': 'Heat mapy' };
  const rodzaje = {
    prawdziwe: 'prawdziwe', mock: 'MOCK (zmyślone liczby)', podglad: 'podgląd (nie na żywo)',
  };
  const skady = { prywatne: 'z prywatnego repo', publikowane: 'publikowane', paczka: 'z paczki strony' };
  return lista.map((p) => (p.skad === 'brak'
    ? `${nazwy[p.plik]}: brak pliku`
    : `${nazwy[p.plik]}: ${rodzaje[p.rodzaj]}, ${skady[p.skad]}`)).join('; ') + '.';
}

// dane.json dla pilota (strona symulatora ma własną, bogatszą obsługę błędów): token, potem publikowany, potem mock.
// Zwraca { skad, mock, opis }. Rdzeń trzyma ostatnie dobre dane, gdy nic nie przyjdzie.
export async function wczytajDaneGlowne(rdzen, { podstawa, paczka, pobierz = fetch, magazyn } = {}) {
  const prywatna = pamiec(magazyn);
  const token = prywatna.token();
  if (token) {
    const w = await pobierzPrywatne(token, pobierz);
    if (w.stan === 'ok') {
      try {
        const d = rdzen.wczytajDane(w.tekst);
        prywatna.zapiszPlik(w.tekst);
        return { skad: 'prywatne', mock: d.mock, opis: 'prywatne repo (token)' };
      } catch { /* uszkodzony plik: jak brak dostępu */ }
    }
    // Jak tablica po odrzuconym pobraniu: ostatni dobry plik na żółto, z komunikatem.
    rdzen.bezDanych();
    let ostatnie = null;
    try { if (prywatna.plik()) ostatnie = rdzen.wczytajDane(prywatna.plik()); } catch { /* uszkodzona kopia */ }
    rdzen.brakDostepu(w.stan === 'brak-dostepu');
    return { skad: 'prywatne-blad', mock: ostatnie ? ostatnie.mock : true, opis: `token: ${w.opis ?? 'błąd'}` };
  }
  for (const [skad, adres] of [['publikowane', podstawa + 'dane.json'], ['paczka', paczka + 'mock.json']]) {
    try {
      const d = rdzen.wczytajDane(await tekstZ(pobierz, adres));
      return { skad, mock: d.mock, opis: skad === 'paczka' ? 'przykładowe z paczki' : 'publikowane' };
    } catch { /* następne źródło */ }
  }
  return { skad: 'brak', mock: true, opis: 'brak danych' };
}

// Wybór ekranu "na stałe" przeżywa odświeżenie strony tak jak restart tablicy (NVS): zapisujemy tylko wybór na stałe,
// bez trybów czasowych i bez F8 (rdzeń: tl_choice_text). Wołać przywroc po wczytaniu plików, zapamietaj po każdym rysowaniu.
const KLUCZ_WYBORU = 'tablica-led-wybor';
const magazynDomyslny = () => { try { return globalThis.localStorage; } catch { return null; } };

export function przywrocWybor(rdzen, magazyn = magazynDomyslny()) {
  let tekst = '';
  try { tekst = magazyn?.getItem(KLUCZ_WYBORU) ?? ''; } catch { /* brak pamięci przeglądarki */ }
  if (tekst) rdzen.przywrocWybor(tekst);
}

let ostatnioZapisany = null;
export function zapamietajWybor(rdzen, magazyn = magazynDomyslny()) {
  const tekst = rdzen.tekstWyboru();
  if (tekst === ostatnioZapisany) return;
  ostatnioZapisany = tekst;
  try { if (tekst) magazyn?.setItem(KLUCZ_WYBORU, tekst); else magazyn?.removeItem(KLUCZ_WYBORU); } catch { /* tryb prywatny */ }
}
