// Przejściówka między stroną pilota z firmware/pilot (ta sama, którą serwuje tablica) a symulatorem.
// Strona pilota pyta tablicę adresami /api/...; tutaj te zapytania dostaje rdzeń C++ w przeglądarce:
//   /api/stan      stan jako JSON, składany tym samym kodem co w firmware (firmware/logika/pilot.cpp),
//   /api/klatka    klatka 128x64 RGB z rdzenia,
//   /api/polecenie to samo polecenie, rozbierane przez fw::commandFromArgs i wykonywane przez core/remote.
// Niczego nie liczymy w JS: ekrany, plan i dostępność kafli (tabela wyboru) pochodzą z rdzenia.
// Ładowany jako zwykły skrypt przed pilot.js (musi podmienić fetch, zanim pilot zada pierwsze pytanie).
(() => {
  'use strict';
  const oryginal = window.fetch.bind(window);
  const katalog = new URL('.', document.currentScript.src).href;  // katalog strony symulatora (rdzen.js, symulator.wasm)
  const PROBY = location.pathname.includes('/proby/');
  // Publikowany dane.json leży obok strony głównej; w podglądzie prób o poziom wyżej.
  const podstawa = new URL(PROBY ? '../' : '', katalog).href;
  const paczka = katalog + 'dane/';
  let opisDanych = 'ładuję dane...';
  let znacznik = null;

  const ustawienia = () => {
    const u = { poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0,
      ogranicznik: true, watyCzarny: 0, watySzary: 0, paleta: 0, heatPlansza: -1, kalendarzWidok: 0,
      jasnoscSlonce: true, slonceDzien: 6, slonceNoc: -6 };
    try {  // te same ustawienia widoku co na stronie symulatora
      const zapisane = JSON.parse(localStorage.getItem('tablica-led-symulator') ?? '{}');
      for (const k of Object.keys(u)) if (typeof zapisane[k] === typeof u[k]) u[k] = zapisane[k];
    } catch { /* brak pamięci przeglądarki */ }
    return u;
  };

  let rdzen = null, zrodla = null;
  async function wczytajWszystko() {
    const glowne = await zrodla.wczytajDaneGlowne(rdzen, { podstawa, paczka, pobierz: oryginal });
    const dodatkowe = await zrodla.wczytajDodatkowe(rdzen, { podstawa, paczka, pobierz: oryginal });
    opisDanych = `Dane główne: ${glowne.mock ? 'MOCK (przykładowe)' : 'prawdziwe'}, ${glowne.opis}. ${zrodla.opisDodatkowych(dodatkowe)}`;
    const prawdziwe = !glowne.mock && glowne.skad === 'prywatne';
    if (znacznik) {
      znacznik.firstChild.textContent = `SYMULATOR, nie tablica. ${opisDanych}`;
      znacznik.classList.toggle('prawdziwe', prawdziwe);
    }
  }

  const gotowy = (async () => {
    zrodla = await import(katalog + 'zrodla.js');
    const { wczytajRdzen } = await import(katalog + 'rdzen.js');
    const odpowiedz = await oryginal(katalog + 'symulator.wasm', { cache: 'no-cache' });
    if (!odpowiedz.ok) throw new Error('symulator.wasm: błąd ' + odpowiedz.status);
    rdzen = await wczytajRdzen(await odpowiedz.arrayBuffer());
    const u = ustawienia();
    rdzen.ustawienia(u);
    rdzen.slonce(u.jasnoscSlonce, u.slonceDzien, u.slonceNoc);
    await wczytajWszystko();
    rdzen.ustawienia(u);
    zrodla.przywrocWybor(rdzen);  // jak start tablicy: wybór na stałe wraca, tryby czasowe nie
    return rdzen;
  })();

  // Zegar animacji ekranu liczy się od chwili, gdy zmienił się pokazywany ekran (jak na tablicy i w symulatorze).
  let kluczEkranu = '', startEkranu = performance.now();
  function rysuj(teraz) {
    const opcje = { teraz, naEkranie: performance.now() - startEkranu, ekran: -1, trybJasnosci: 0, wygladPanelu: true };
    let s = rdzen.rysuj(opcje);
    zrodla.zapamietajWybor(rdzen);
    const klucz = [s.pokazany, s.reczny ? s.recznyOd : s.poczatek, s.wybor, s.wyborCzas, s.wyborCzasDo].join(' ');
    if (klucz !== kluczEkranu) {
      kluczEkranu = klucz;
      startEkranu = performance.now();
      s = rdzen.rysuj({ ...opcje, naEkranie: 0 });
    }
    return s;
  }

  const json = (obiekt, status = 200) => new Response(JSON.stringify(obiekt), { status, headers: { 'Content-Type': 'application/json' } });

  window.fetch = async (wejscie, opcje) => {
    const adres = typeof wejscie === 'string' ? wejscie : (wejscie.url ?? String(wejscie));
    if (!adres.startsWith('/api/')) return oryginal(wejscie, opcje);
    const url = new URL(adres, location.origin);
    try {
      await gotowy;
    } catch (e) {
      return json({ blad: 'symulator nie wystartował: ' + e.message }, 503);
    }
    const teraz = Date.now();
    switch (url.pathname) {
      case '/api/stan':
        rysuj(teraz);
        return new Response(rdzen.stanPilota(teraz), { headers: { 'Content-Type': 'application/json' } });
      case '/api/klatka':
        rysuj(teraz);
        return new Response(new Uint8Array(rdzen.klatka()), { headers: { 'Content-Type': 'application/octet-stream' } });
      case '/api/polecenie': {
        const p = url.searchParams;
        if (!rdzen.poleceniePilota(p.get('c') ?? '', p.get('v') ?? '0', p.get('min') ?? '0', teraz)) return json({ blad: 'zle polecenie' }, 400);
        rysuj(teraz);
        return json({ ok: true });
      }
      case '/api/odswiez':
        await wczytajWszystko();
        return json({ ok: true });
      // W symulatorze nie ma parowania: każdy telefon jest od razu "sparowany".
      case '/api/pin': case '/api/paruj': case '/api/wyloguj':
        return json({ ok: true });
      default:
        return json({ blad: 'nie ma takiego adresu' }, 404);
    }
  };

  document.addEventListener('DOMContentLoaded', () => {
    znacznik = document.createElement('p');
    znacznik.className = 'baner-symulatora';
    znacznik.setAttribute('role', 'status');
    znacznik.append(Object.assign(document.createElement('span'), { textContent: `SYMULATOR, nie tablica. ${opisDanych}` }));
    const wstecz = document.createElement('a');
    wstecz.href = '../';
    wstecz.textContent = ' Wróć do symulatora.';
    znacznik.append(wstecz);
    document.body.prepend(znacznik);
    gotowy.catch((e) => {
      znacznik.firstChild.textContent = 'SYMULATOR nie wystartował: ' + e.message;
    });
  });
})();
