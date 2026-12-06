// Ładuje rdzeń C++ (WebAssembly) i daje stronie wygodne funkcje. Używa go też test w Node.
// Układ tablicy wyników musi zgadzać się z sim/api.cpp.

export const EKRANY = ['Notowania', 'Mapa świata', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik diod', 'Świąteczny', 'Mandelbrot', 'Warszawa z samolotami', 'Heat mapy', 'WIG20', 'MAG 7', 'Kalendarz'];
const PIKSELE = 128 * 64;
// Kolejność jak CommandKind w core/remote.h.
const POLECENIA = ['ekran', 'plan', 'nastepny', 'poprzedni', 'jasniej', 'ciemniej', 'wygas', 'wlacz', 'paleta', 'f8'];

export async function wczytajRdzen(bajty) {
  const modul = await WebAssembly.compile(bajty);
  // Rdzeń nie korzysta z systemu; funkcje WASI wymagane przez kompilator dostają zaślepki.
  const importy = {};
  for (const i of WebAssembly.Module.imports(modul)) {
    importy[i.module] ??= {};
    importy[i.module][i.name] = () => 52;  // ENOSYS
  }
  const x = (await WebAssembly.instantiate(modul, importy)).exports;
  x._initialize?.();

  // Widoki tworzone przy każdym odczycie: pamięć modułu może zmienić położenie, gdy urośnie.
  const bajtyOd = (wsk, ile) => new Uint8ClampedArray(x.memory.buffer, wsk, ile);
  const liczby = (ile) => new Float64Array(x.memory.buffer, x.tl_result_ptr(), ile);
  const dlugosc = (tekst) => new TextEncoder().encode(tekst).length;
  const wpisz = (tekst) => {
    const bajty = new TextEncoder().encode(tekst);
    if (bajty.length > x.tl_data_capacity()) throw new Error('plik większy niż 1 MB');
    new Uint8Array(x.memory.buffer, x.tl_data_ptr(), bajty.length).set(bajty);
  };

  return {
    progOstrzezenia: x.tl_warn_amps(),
    bezpiecznik: x.tl_fuse_amps(),

    // Przekazuje treść dane.json do rdzenia. Przy błędzie rdzeń trzyma poprzednie dane.
    wczytajDane(tekst) {
      const bajty = new TextEncoder().encode(tekst);
      if (bajty.length > x.tl_data_capacity()) throw new Error('plik większy niż 1 MB');
      new Uint8Array(x.memory.buffer, x.tl_data_ptr(), bajty.length).set(bajty);
      const status = x.tl_data_load(bajty.length);
      if (status === 1) throw new Error('to nie jest poprawny plik JSON');
      if (status !== 0) throw new Error('to nie wygląda na dane.json w wersji 2 (brak listy "stopy"?)');
      const [mock, krajow, notowan, wygenerowano] = liczby(4);
      return { mock: mock === 1, krajow, notowan, wygenerowano };
    },

    // Ekran F8: nagranie samolotów i trasy testowe. Czyta je rdzeń.
    wczytajNagranie(tekst) {
      wpisz(tekst);
      if (x.tl_f8_recording(dlugosc(tekst)) !== 1) throw new Error('to nie jest nagranie samolotów');
      const [sekundy, poczatek] = liczby(2);
      return { sekundy, poczatek };
    },

    wczytajTrasy(tekst) {
      wpisz(tekst);
      if (x.tl_f8_routes(dlugosc(tekst)) !== 1) throw new Error('to nie jest plik z trasami');
    },

    // Heat mapy: treść heatmapy.json. Zwraca liczbę plansz.
    wczytajHeat(tekst) {
      wpisz(tekst);
      if (x.tl_heat_data(dlugosc(tekst)) !== 1) throw new Error('to nie jest poprawny heatmapy.json');
      return liczby(1)[0];
    },

    // WIG20 i MAG 7: treść spolki.json. Zwraca liczby pozycji [WIG20, MAG 7].
    wczytajSpolki(tekst) {
      wpisz(tekst);
      if (x.tl_spolki_data(dlugosc(tekst)) !== 1) throw new Error('to nie jest poprawny spolki.json');
      return liczby(2);
    },

    // Kalendarz: treść kalendarz.json. Zwraca liczbę wpisów.
    wczytajKalendarz(tekst) {
      wpisz(tekst);
      if (x.tl_calendar_data(dlugosc(tekst)) !== 1) throw new Error('to nie jest poprawny kalendarz.json');
      return liczby(1)[0];
    },

    bezDanych() {
      x.tl_data_clear();
    },

    // Jak tablica po odrzuconym pobraniu: zostają ostatnie dane, na żółto z datami.
    brakDostepu(tak = true) {
      x.tl_access_denied(tak ? 1 : 0);
    },

    ustawienia(u) {
      x.tl_settings(u.poczatekDnia, u.poczatekNocy, u.jasnoscDzien, u.jasnoscNoc, u.bity, u.wygaszenieMs,
        u.ogranicznik === false ? 0 : 1, u.watyCzarny ?? 0, u.watySzary ?? 0, u.paleta ?? 0);
      x.tl_heat_board(u.heatPlansza ?? -1);
      x.tl_calendar_view(u.kalendarzWidok ?? 0);
    },

    // Automatyczna jasność: włącznik i odczyt czujnika w luksach (suwak "światło w pokoju").
    // Jasność według Słońca (domyślnie włączona): progi to wysokość Słońca w stopniach.
    slonce(wlaczone, progDzien, progNoc) {
      x.tl_sun(wlaczone ? 1 : 0, progDzien, progNoc);
    },

    swiatlo(auto, luksy) {
      x.tl_light(auto ? 1 : 0, luksy);
    },

    czasWarszawski(rok, miesiac, dzien, godzina, minuta) {
      return x.tl_local_to_utc(rok, miesiac, dzien, godzina, minuta);
    },

    // Polecenia pilota z core/remote (te same co na telefonie). Zwraca true, gdy rdzeń je przyjął.
    polecenie(nazwa, wartosc = 0, minuty = 0, teraz = Date.now()) {
      const rodzaj = POLECENIA.indexOf(nazwa);
      if (rodzaj < 0) throw new Error('nieznane polecenie ' + nazwa);
      return x.tl_remote(rodzaj, wartosc, minuty, teraz) === 1;
    },

    // Wybór ekranu z pilota (wiersz tabeli core/screen_choice, 0 = NOTOWANIA czyści wybór). true: przyjęty.
    wybierzEkran(wiersz, teraz = Date.now()) {
      return x.tl_choice(wiersz, teraz) === 1;
    },

    // Status wiersza tabeli wyboru: 0 dostępny, 1 niezaprogramowany, 2 wyłączony w ustawieniach, 3 brak danych.
    dostepnoscWyboru(wiersz) {
      return x.tl_choice_status(wiersz);
    },

    rysuj({ teraz, naEkranie = 0, ekran = -1, trybJasnosci = 0, wygladPanelu = true }) {
      x.tl_render(teraz, naEkranie, ekran, trybJasnosci, wygladPanelu ? 1 : 0);
      const [pokazany, wedlugPlanu, noc, poczatek, koniec, jasnosc, ampery, rok, miesiac, dzien, godzina, minuta,
        sekunda, przesuniecie, dzienTygodnia, jasnoscUstawiona, amperyBezLimitu,
        reczny, recznyOd, recznyDo, wygaszona, jasnoscReczna, autoWazna, autoProcent, luksy] = liczby(25);
      return {
        pokazany, wedlugPlanu, noc: noc === 1, poczatek, koniec, jasnosc, ampery,
        rok, miesiac, dzien, godzina, minuta, sekunda, przesuniecie, dzienTygodnia,
        jasnoscUstawiona, amperyBezLimitu,
        reczny: reczny === 1, recznyOd, recznyDo, wygaszona: wygaszona === 1, jasnoscReczna,
        autoWazna: autoWazna === 1, autoProcent, luksy,
      };
    },

    // Kopie: bufor modułu zmienia się przy następnym rysowaniu.
    klatka: () => bajtyOd(x.tl_frame_ptr(), PIKSELE * 3).slice(),
    podglad: () => bajtyOd(x.tl_preview_ptr(), PIKSELE * 4).slice(),

    planDoby(rok, miesiac, dzien) {
      const n = x.tl_day(rok, miesiac, dzien);
      const t = liczby(n * 3);
      return Array.from({ length: n }, (_, i) => ({ poczatek: t[i * 3], koniec: t[i * 3 + 1], ekran: t[i * 3 + 2] }));
    },
  };
}
