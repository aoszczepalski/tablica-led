// Odczyt dane.json z prywatnego repo przez API GitHuba (docs/10_prywatne_repo.md). Firmware tablicy
// robi to samo. Token idzie wyłącznie w nagłówku Authorization: nigdy w adresie, komunikacie ani dzienniku.

const REPO = 'https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/';
export const ADRES = REPO + 'dane.json';
// Pliki dodatkowe ekranów WIG20, MAG 7 i Kalendarz: te same adresy i ten sam token co w firmware
// (firmware/logika/pliki_dodatkowe.h, kSpolkiUrl i kCalendarUrl).
export const ADRES_SPOLKI = REPO + 'spolki.json?ref=spolki';
export const ADRES_KALENDARZ = REPO + 'kalendarz.json';

// Wynik: { stan: 'ok', tekst }, { stan: 'brak-dostepu', opis } (trzeba zająć się tokenem)
// albo { stan: 'blad', opis } (chwilowy kłopot: sieć, limit zapytań, awaria GitHuba).
export const pobierzPrywatne = (token, pobierz = fetch) => pobierzPlikPrywatny(token, ADRES, pobierz);

export async function pobierzPlikPrywatny(token, adres, pobierz = fetch) {
  if (!token) return { stan: 'brak-dostepu', opis: 'brak tokenu' };
  let odpowiedz;
  try {
    odpowiedz = await pobierz(adres, {
      cache: 'no-cache',  // przeglądarka pyta z ETag; niezmieniony plik nie liczy się do limitu zapytań
      headers: {
        Authorization: `Bearer ${token}`,
        Accept: 'application/vnd.github.raw+json',
        'X-GitHub-Api-Version': '2026-03-10',
      },
    });
  } catch {
    // Treść błędu przeglądarki pomijamy: mogłaby cytować nagłówki.
    return { stan: 'blad', opis: 'brak połączenia z GitHubem' };
  }
  if (odpowiedz.ok) {
    try {
      return { stan: 'ok', tekst: await odpowiedz.text() };
    } catch {
      return { stan: 'blad', opis: 'przerwane pobieranie' };
    }
  }
  const kod = odpowiedz.status;
  if (kod === 401) return { stan: 'brak-dostepu', opis: 'token odrzucony (401): wygasł albo wpisany z błędem' };
  if (kod === 429 || (kod === 403 && odpowiedz.headers.get('x-ratelimit-remaining') === '0')) {
    return { stan: 'blad', opis: 'limit zapytań GitHuba, spróbuj później' };
  }
  if (kod === 403) return { stan: 'brak-dostepu', opis: 'token bez uprawnienia do odczytu (403)' };
  if (kod === 404) {
    return { stan: 'brak-dostepu', opis: 'token nie widzi pliku (404): zły zakres tokenu albo automat nic jeszcze nie zapisał' };
  }
  return { stan: 'blad', opis: `błąd GitHuba ${kod}` };
}

// Token i ostatni dobry plik w pamięci przeglądarki. Brak pamięci (tryb prywatny) niczego nie psuje.
const KLUCZ_TOKENU = 'tablica-led-token';
const KLUCZ_PLIKU = 'tablica-led-dane-prywatne';

function czytaj(klucz, magazyn) {
  try { return magazyn.getItem(klucz) ?? ''; } catch { return ''; }
}
function zapisz(klucz, wartosc, magazyn) {
  try {
    if (wartosc) magazyn.setItem(klucz, wartosc);
    else magazyn.removeItem(klucz);
    return true;
  } catch { return false; }
}

export const pamiec = (magazyn = globalThis.localStorage) => ({
  token: () => czytaj(KLUCZ_TOKENU, magazyn),
  zapiszToken: (t) => zapisz(KLUCZ_TOKENU, t.trim(), magazyn),
  plik: () => czytaj(KLUCZ_PLIKU, magazyn),
  zapiszPlik: (t) => zapisz(KLUCZ_PLIKU, t, magazyn),
});
