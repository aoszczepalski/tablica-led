// Ładuje rdzeń C++ (WebAssembly) i daje stronie wygodne funkcje. Używa go też test w Node.
// Układ tablicy wyników musi zgadzać się z sim/api.cpp.

export const EKRANY = ['Dzień', 'Mapa świata', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik diod'];
const PIKSELE = 128 * 64;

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

  return {
    progOstrzezenia: x.tl_warn_amps(),
    bezpiecznik: x.tl_fuse_amps(),

    ustawienia(u) {
      x.tl_settings(u.poczatekDnia, u.poczatekNocy, u.jasnoscDzien, u.jasnoscNoc, u.bity, u.wygaszenieMs);
    },

    czasWarszawski(rok, miesiac, dzien, godzina, minuta) {
      return x.tl_local_to_utc(rok, miesiac, dzien, godzina, minuta);
    },

    rysuj({ teraz, naEkranie = 0, ekran = -1, trybJasnosci = 0, wygladPanelu = true }) {
      x.tl_render(teraz, naEkranie, ekran, trybJasnosci, wygladPanelu ? 1 : 0);
      const [pokazany, wedlugPlanu, noc, poczatek, koniec, jasnosc, ampery, rok, miesiac, dzien, godzina, minuta,
        sekunda, przesuniecie, dzienTygodnia] = liczby(15);
      return {
        pokazany, wedlugPlanu, noc: noc === 1, poczatek, koniec, jasnosc, ampery,
        rok, miesiac, dzien, godzina, minuta, sekunda, przesuniecie, dzienTygodnia,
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
