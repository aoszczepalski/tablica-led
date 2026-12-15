// Ładuje rdzeń C++ (WebAssembly) i daje stronie wygodne funkcje. Używa go też test w Node.
// Układ tablicy wyników musi zgadzać się z sim/api.cpp.

export const EKRANY = ['Notowania', 'Mapa świata', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik diod', 'Świąteczny', 'Mandelbrot', 'Warszawa z samolotami', 'Heat mapy', 'WIG20', 'MAG 7', 'Kalendarz', 'Rysowanie', 'Napis i odliczanie'];
// Napisy do identyfikatorów z tabeli wyboru rdzenia (core/screen_choice.cpp). Które wiersze są i czy działają, mówi rdzeń;
// test (tests/sim/dymny.mjs) pilnuje, że każdy wiersz ma tu napis.
export const ETYKIETY_WYBORU = {
  'notowania': 'NOTOWANIA (plan doby)', 'heat.sp500': 'HEAT S&P 500', 'heat.wig': 'HEAT WIG', 'heat.stoxx600': 'HEAT STOXX 600',
  'heat.krypto': 'HEAT KRYPTO', 'omowienia.wig20': 'WIG20', 'omowienia.mag7': 'MAG 7', 'kalendarz.dzien': 'KALENDARZ DZIEŃ',
  'kalendarz.tydzien': 'KALENDARZ TYDZIEŃ', 'kalendarz.miesiac': 'KALENDARZ MIESIĄC', 'swiat.mapa': 'MAPA ŚWIATA',
  'swiat.niebo': 'KSIĘŻYC I NIEBO', 'swiat.uklad': 'UKŁAD SŁONECZNY', 'swiat.swieta': 'ŚWIĄTECZNY F5',
  'inne.f8': 'WARSZAWA, SAMOLOTY (F8, tylko na czas)', 'inne.mandelbrot': 'MANDELBROT (F7)', 'inne.rysowanie': 'RYSOWANIE',
  'inne.napis': 'NAPIS I ODLICZANIE',
};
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

    // Wybór ekranu z pilota (wiersz tabeli core/screen_choice, 0 = NOTOWANIA czyści wybór). minuty: 0 na stałe,
    // więcej: na tyle minut, potem wraca poprzedni wybór albo plan. true: przyjęty (rdzeń odrzuca wiersze bez danych).
    wybierzEkranNaCzas(wiersz, minuty, teraz = Date.now()) {
      return x.tl_choice_timed(wiersz, minuty, teraz) === 1;
    },

    // To samo na stałe (minuty 0).
    wybierzEkran(wiersz, teraz = Date.now()) {
      return x.tl_choice_timed(wiersz, 0, teraz) === 1;
    },

    // Tabela wyboru z rdzenia (identyfikatory i "tylko na czas"): strona nie ma własnej listy ekranów.
    tabelaWyboru() {
      const tekst = (wsk) => {
        const b = new Uint8Array(x.memory.buffer, wsk);
        let k = 0;
        while (b[k] !== 0) k++;
        return new TextDecoder().decode(b.subarray(0, k));
      };
      return Array.from({ length: x.tl_choice_count() }, (_, i) => ({ id: tekst(x.tl_choice_id(i)), tylkoNaCzas: x.tl_choice_timed_only(i) === 1 }));
    },

    // Wybór na stałe do zapisu w przeglądarce ("1:identyfikator" albo ""), jak zapis w NVS tablicy.
    tekstWyboru() {
      const n = x.tl_choice_text();
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_choice_text_ptr(), n));
    },

    // Jak start tablicy: odtwarza zapisany wybór na stałe. true: odtworzony.
    przywrocWybor(tekst) {
      wpisz(tekst);
      return x.tl_choice_restore(dlugosc(tekst)) === 1;
    },

    // Polecenie pilota z adresu /api/polecenie (nazwa, v, min jako teksty), rozbiór jak w firmware. true: przyjęte.
    poleceniePilota(nazwa, wartosc, minuty, teraz = Date.now()) {
      const bajty = new TextEncoder().encode(`${nazwa}\0${wartosc}\0${minuty}\0`);
      if (bajty.length > 400) return false;
      new Uint8Array(x.memory.buffer, x.tl_data_ptr(), bajty.length).set(bajty);
      const n = (t) => new TextEncoder().encode(t).length;
      return x.tl_pilot_command(n(nazwa), n(wartosc), n(minuty), teraz) === 1;
    },

    // Polecenia z treścią (napis, odliczanie): cały napis zapytania, rozbierany tym samym kodem co w tablicy.
    // 0: to nie takie polecenie, 1: wykonane, -1: odrzucone.
    polecenieTresci(zapytanie, teraz = Date.now()) {
      const bajty = new TextEncoder().encode(zapytanie);
      if (bajty.length > 400) return -1;
      new Uint8Array(x.memory.buffer, x.tl_data_ptr(), bajty.length).set(bajty);
      return x.tl_content_command(bajty.length, teraz);
    },

    // Edytor planu doby: odpowiedzi jak /api/plan tablicy. op: 0 odczyt, 1 zapis, 2 podgląd, 3 plan domyślny.
    planPilota(op, tresc = '', teraz = Date.now()) {
      const b = new TextEncoder().encode(tresc);
      if (b.length && b.length <= x.tl_data_capacity()) new Uint8Array(x.memory.buffer, x.tl_data_ptr(), b.length).set(b);
      const status = x.tl_plan(op, b.length, teraz);
      return { status, tekst: new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_plan_json_ptr(), x.tl_plan_json_length())) };
    },

    // Udawana aktualizacja programu (nic nie jest pobierane): polecenie z adresu i odpowiedź GET /api/akt.
    // polecenie: status 0 znaczy "to nie polecenie aktualizacji". los: liczba na kod pokazywany na tablicy.
    polecenieAktualizacji(zapytanie, teraz, los) {
      const b = new TextEncoder().encode(zapytanie);
      if (b.length > 400) return { status: 0, tekst: '' };
      new Uint8Array(x.memory.buffer, x.tl_data_ptr(), b.length).set(b);
      const status = x.tl_akt_command(b.length, teraz, los);
      const dl = status ? x.tl_akt_length() : 0;
      return { status, tekst: new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_akt_ptr(), dl)) };
    },
    // "Test po wgraniu": GET /api/samotest z udawanymi liczbami (sym=1).
    samotest(teraz = Date.now()) {
      const dl = x.tl_selftest_json(teraz);
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_selftest_ptr(), dl));
    },
    aktualizacja(teraz = Date.now()) {
      const dl = x.tl_akt_json(teraz);
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_akt_ptr(), dl));
    },

    // Alarmy cen: odpowiedź GET /api/alarmy tym samym kodem co w tablicy.
    alarmy() {
      const dl = x.tl_alarms_json();
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_alarms_json_ptr(), dl));
    },

    // Rysowanie z telefonu (usługa z firmware/logika/rysunki.cpp). op jak w tl_draw (sim/api.cpp): 0 start, 1 koniec, 2 paczka,
    // 3 zapis (bajty to nazwa), 4 otwarcie, 5 usunięcie, 6 rysunek na stałe, 7 zwolnienie, 8 dotknięcie. status: DrawStatus.
    rysunekOp(op, wlasciciel, slot = 0, bajty = new Uint8Array(0), teraz = Date.now()) {
      if (bajty.length > x.tl_data_capacity()) throw new Error('za duża treść');
      if (bajty.length) new Uint8Array(x.memory.buffer, x.tl_data_ptr(), bajty.length).set(bajty);
      const status = x.tl_draw(op, wlasciciel, slot, bajty.length, teraz);
      return { status, seq: x.tl_draw_seq(), slot: x.tl_draw_slot() };
    },
    // Bieżące płótno rysowania (128x64 RGB) albo null.
    plotnoRysowania() {
      const wsk = x.tl_draw_canvas_ptr();
      return wsk ? new Uint8Array(x.memory.buffer, wsk, PIKSELE * 3).slice() : null;
    },
    listaRysunkow() {
      const dl = x.tl_draw_list();
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_draw_json_ptr(), dl));
    },

    // Stan jak odpowiedź /api/stan tablicy (JSON). Wołać po rysuj() z tym samym czasem.
    stanPilota(teraz) {
      const dl = x.tl_pilot_status(teraz);
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_pilot_json_ptr(), dl));
    },

    // Jak /api/diagnostyka tablicy; wołać po stanPilota().
    diagnostykaPilota() {
      const dl = x.tl_pilot_diag();
      return new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.tl_pilot_diag_ptr(), dl));
    },

    // Status wiersza tabeli wyboru: 0 dostępny, 1 niezaprogramowany, 2 wyłączony w ustawieniach, 3 brak danych.
    dostepnoscWyboru(wiersz) {
      return x.tl_choice_status(wiersz);
    },

    rysuj({ teraz, naEkranie = 0, ekran = -1, trybJasnosci = 0, wygladPanelu = true }) {
      x.tl_render(teraz, naEkranie, ekran, trybJasnosci, wygladPanelu ? 1 : 0);
      const [pokazany, wedlugPlanu, noc, poczatek, koniec, jasnosc, ampery, rok, miesiac, dzien, godzina, minuta,
        sekunda, przesuniecie, dzienTygodnia, jasnoscUstawiona, amperyBezLimitu,
        reczny, recznyOd, recznyDo, wygaszona, jasnoscReczna, autoWazna, autoProcent, luksy,
        wybor, wyborCzas, wyborCzasDo] = liczby(28);
      return {
        pokazany, wedlugPlanu, noc: noc === 1, poczatek, koniec, jasnosc, ampery,
        rok, miesiac, dzien, godzina, minuta, sekunda, przesuniecie, dzienTygodnia,
        jasnoscUstawiona, amperyBezLimitu,
        reczny: reczny === 1, recznyOd, recznyDo, wygaszona: wygaszona === 1, jasnoscReczna,
        autoWazna: autoWazna === 1, autoProcent, luksy,
        wybor, wyborCzas, wyborCzasDo,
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
