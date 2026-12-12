// Przejściówka między stroną pilota z firmware/pilot (ta sama, którą serwuje tablica) a symulatorem.
// Strona pilota pyta tablicę adresami /api/...; tutaj te zapytania dostaje rdzeń C++ w przeglądarce:
//   /api/stan      stan jako JSON, składany tym samym kodem co w firmware (firmware/logika/pilot.cpp),
//   /api/klatka    klatka 128x64 RGB z rdzenia,
//   /api/polecenie to samo polecenie, rozbierane przez fw::commandFromArgs i wykonywane przez core/remote,
//   /api/plan, /api/rysuj, /api/rysunki, /api/alarmy: te same usługi co w firmware/logika,
//   /api/akt       UDAWANA aktualizacja programu (przebieg z firmware/logika/aktualizacja, nic nie jest pobierane),
//   /api/samotest  "Test po wgraniu" z UDAWANYMI liczbami o pamięci (to nie pomiar).
// Test tests/sim/pilot_strona.mjs pilnuje, że każdy adres, o który pyta strona, ma tu odpowiedź.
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

  // Rysowanie: te same adresy i odpowiedzi co w tablicy (firmware/src/tablica/pilot_serwer.cpp), usługa z rdzenia. Kody DrawStatus
  // (firmware/logika/rysunki.h) tłumaczymy na pole "kod" jak w tablicy.
  const KODY_RYSOWANIA = [[200, 'ok'], [200, 'powtorka'], [409, 'zajete'], [409, 'brak_sesji'], [400, 'paczka'], [409, 'seq'], [429, 'za_czesto'],
    [503, 'pamiec'], [400, 'nazwa'], [400, 'numer'], [409, 'pelne'], [503, 'miejsce'], [500, 'zapis'], [404, 'brak'], [500, 'uszkodzony']];
  const odpowiedzRysowania = (wynik) => {
    const [http, kod] = KODY_RYSOWANIA[wynik.status] ?? [500, 'blad'];
    return json({ ok: http === 200, kod, seq: wynik.seq, n: wynik.slot }, http);
  };
  async function bajtyTresci(opcje) {
    const t = opcje?.body;
    if (t === undefined || t === null) return new Uint8Array(0);
    return typeof t === 'string' ? new TextEncoder().encode(t) : new Uint8Array(await new Response(t).arrayBuffer());
  }
  async function rysowanie(sciezka, url, opcje, teraz) {
    const wlasciciel = Number(url.searchParams.get('o')) || 0;
    const slot = Number(url.searchParams.get('n')) || 0;
    switch (sciezka) {
      case '/api/rysuj': {
        const b = await bajtyTresci(opcje);
        if (b.length > 256) return json({ ok: false, kod: 'za_duze' }, 413);
        return odpowiedzRysowania(rdzen.rysunekOp(2, wlasciciel, 0, b, teraz));
      }
      case '/api/rysuj/sesja': {
        const k = url.searchParams.get('k');
        if (k !== 'start' && k !== 'stop') return json({ ok: false, kod: 'paczka' }, 400);
        return odpowiedzRysowania(rdzen.rysunekOp(k === 'start' ? 0 : 1, wlasciciel, 0, undefined, teraz));
      }
      case '/api/plotno': {
        const wynik = rdzen.rysunekOp(8, wlasciciel, 0, undefined, teraz);
        const plotno = wynik.status === 0 ? rdzen.plotnoRysowania() : null;
        if (!plotno) return odpowiedzRysowania(wynik.status === 0 ? { ...wynik, status: 3 } : wynik);
        return new Response(plotno, { headers: { 'Content-Type': 'application/octet-stream', 'X-Seq': String(wynik.seq) } });
      }
      case '/api/rysunki':
        return new Response(rdzen.listaRysunkow(), { headers: { 'Content-Type': 'application/json' } });
      case '/api/rysunki/zapisz':
        return odpowiedzRysowania(rdzen.rysunekOp(3, wlasciciel, slot, await bajtyTresci(opcje), teraz));
      case '/api/rysunki/otworz':
        return odpowiedzRysowania(rdzen.rysunekOp(4, wlasciciel, slot, undefined, teraz));
      case '/api/rysunki/usun':
        return odpowiedzRysowania(rdzen.rysunekOp(5, wlasciciel, slot, undefined, teraz));
      case '/api/rysunki/stale':
        return odpowiedzRysowania(rdzen.rysunekOp(slot === 0 ? 7 : 6, wlasciciel, slot, undefined, teraz));
      default:
        return null;
    }
  }

  const json = (obiekt, status = 200) => new Response(JSON.stringify(obiekt), { status, headers: { 'Content-Type': 'application/json' } });

  const surowyJson = (tekst, status = 200) => new Response(tekst, { status, headers: { 'Content-Type': 'application/json' } });
  async function planDoby(op, opcje, teraz) {
    const wynik = rdzen.planPilota(op, new TextDecoder().decode(await bajtyTresci(opcje)), teraz);
    return surowyJson(wynik.tekst, wynik.status);
  }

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
      case '/api/diagnostyka':
        rysuj(teraz);
        rdzen.stanPilota(teraz);
        return new Response(rdzen.diagnostykaPilota(), { headers: { 'Content-Type': 'application/json' } });
      case '/api/alarmy':
        rysuj(teraz);
        return new Response(rdzen.alarmy(), { headers: { 'Content-Type': 'application/json' } });
      case '/api/klatka':
        rysuj(teraz);
        return new Response(new Uint8Array(rdzen.klatka()), { headers: { 'Content-Type': 'application/octet-stream' } });
      case '/api/polecenie': {
        const p = url.searchParams;
        const akt = rdzen.polecenieAktualizacji(url.search.slice(1), teraz, Math.floor(Math.random() * 0x100000000));
        if (akt.status) return surowyJson(akt.tekst, akt.status);
        const tresc = rdzen.polecenieTresci(url.search.slice(1), teraz);
        if (tresc === -1) return json({ blad: 'zle polecenie' }, 400);
        if (tresc === 0 && !rdzen.poleceniePilota(p.get('c') ?? '', p.get('v') ?? '0', p.get('min') ?? '0', teraz)) return json({ blad: 'zle polecenie' }, 400);
        rysuj(teraz);
        return json({ ok: true });
      }
      case '/api/plan':
        return planDoby(opcje?.method === 'POST' ? 1 : 0, opcje, teraz);
      case '/api/plan/podglad':
        return planDoby(2, opcje, teraz);
      case '/api/plan/domyslny':
        return planDoby(3, undefined, teraz);
      case '/api/samotest':
        return surowyJson(rdzen.samotest(teraz));
      case '/api/akt':
        return surowyJson(rdzen.aktualizacja(teraz));
      case '/api/rysuj': case '/api/rysuj/sesja': case '/api/plotno': case '/api/rysunki': case '/api/rysunki/zapisz':
      case '/api/rysunki/otworz': case '/api/rysunki/usun': case '/api/rysunki/stale':
        return rysowanie(url.pathname, url, opcje, teraz);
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
