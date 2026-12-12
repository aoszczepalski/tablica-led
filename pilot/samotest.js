'use strict';
// "Test po wgraniu" (sekcja Diagnostyka). Przebieg: cisza, pomiar, 500 zapytań o stan w tempie normalnego
// odświeżania, cisza, pomiar. Pomiar to GET /api/samotest (firmware/logika/samotest). Na czas testu pilot.js nie
// wysyła nic innego (pilotWstrzymany). Przerwany test, restart tablicy albo brak pomiaru nigdy nie dają ZALICZONY.
// SAMOTEST_MODEL: przebieg, ocena i tekst wyniku bez przeglądarki (tests/pilot_js/samotest.test.js).
// Wymaga pilot.js (globalne: $, zPonowieniami, pilotWstrzymany, ODSTEP_STANU_MS, zaplanujStan, czasTrwania).
const SAMOTEST_MODEL = (() => {
  // Cisza 130 s: połączenie zamknięte przez tablicę zostaje w TIME_WAIT lwIP 120 s (jak kSettleMs w pilot_serwer.cpp).
  // Cisza jest też przed pierwszym pomiarem, żeby oba pomiary były w takich samych warunkach.
  const parametry = (odstepMs) => ({
    zapytan: 500, odstepMs, ciszaMs: 130000, pomiarow: 3, progB: 1024,
    lukaMs: 10000,           // o tyle spóźniony zegar strony znaczy, że telefon ją uśpił
    najdluzejMs: 60000,      // jedno zapytanie trwające dłużej: jak wyżej
    bezLacznosciMs: 90000,   // tyle samych nieudanych zapytań kończy test
  });
  // W symulatorze nie ma czego mierzyć: te same kroki, tylko szybko.
  const skrocone = (p) => ({ ...p, odstepMs: 20, ciszaMs: 5000 });
  const przewidywanyMs = (p) => 2 * p.ciszaMs + p.zapytan * p.odstepMs + 2 * (p.pomiarow - 1) * p.odstepMs;

  class Stop extends Error {
    constructor(powod, restart = false) {
      super(powod);
      this.restart = restart;
    }
  }

  // io: teraz() w ms, spij(ms), probka() i stan() (obiekty z tablicy, błąd: wyjątek), postep(opis).
  // sygnal.powod: niepusty, gdy użytkownik anulował albo strona zniknęła z ekranu.
  async function przebieg(parametryTablicy, io, sygnal) {
    let p = parametryTablicy;
    const w = { p, przed: null, po: null, start: null, udane: 0, nieudane: 0, obce: 0, czasMs: 0, przerwany: '', restart: false, sym: false, odStartuS: 0 };
    const poczatek = io.teraz();
    let koniecSerii = 0;
    const pilnuj = () => { if (sygnal.powod) throw new Stop(sygnal.powod); };

    async function czekaj(ms, faza) {
      const koniec = io.teraz() + ms;
      for (;;) {
        pilnuj();
        const zostalo = koniec - io.teraz();
        if (zostalo <= 0) return;
        if (faza) io.postep({ faza, zostaloMs: zostalo, udane: w.udane, p });
        const kawalek = Math.min(zostalo, 1000);
        const przed = io.teraz();
        await io.spij(kawalek);
        pilnuj();
        if (io.teraz() - przed > kawalek + p.lukaMs) throw new Stop('telefon uśpił stronę (zgaszony ekran albo inna aplikacja)');
      }
    }

    // Zapytanie z powtarzaniem; restart tablicy rozpoznajemy po numerze uruchomienia i czasie od startu.
    async function zapytaj(co) {
      let pierwszyBlad = 0;
      for (;;) {
        pilnuj();
        const przed = io.teraz();
        let o = null;
        try {
          o = await co();
        } catch (blad) {
          if (blad && blad.message === 'brak parowania') throw new Stop('telefon nie jest już sparowany z tablicą');
        }
        pilnuj();
        if (io.teraz() - przed > p.najdluzejMs) throw new Stop('telefon uśpił stronę albo tablica nie odpowiadała ponad minutę');
        if (o) {
          if (o.odStartuS < w.odStartuS || (w.start !== null && o.start !== undefined && o.start !== w.start)) {
            w.odStartuS = o.odStartuS;
            throw new Stop('tablica uruchomiła się ponownie w trakcie testu', true);
          }
          w.odStartuS = o.odStartuS;
          return o;
        }
        w.nieudane++;
        if (!pierwszyBlad) pierwszyBlad = przed;
        if (io.teraz() - pierwszyBlad >= p.bezLacznosciMs) throw new Stop('brak łączności z tablicą (tak wygląda też jej restart albo zawieszenie)');
        await czekaj(p.odstepMs);
      }
    }

    // Kilka próbek: bierzemy największą wolną pamięć i blok, żeby chwilowe pobieranie danych nie udawało ubytku.
    async function pomiar() {
      const probki = [];
      for (let i = 0; i < p.pomiarow; i++) {
        if (i) await czekaj(p.odstepMs);
        io.postep({ faza: 'pomiar', udane: w.udane, p });
        probki.push(await zapytaj(io.probka));
      }
      const ostatnia = probki[probki.length - 1];
      return {
        ...ostatnia,
        wolna: Math.max(...probki.map((s) => s.wolna)),
        blok: Math.max(...probki.map((s) => s.blok)),
        zapytaniaPierwsze: probki[0].zapytania,
      };
    }

    try {
      // Rozpoznanie przed ciszą: wersja, numer uruchomienia i czy to symulator.
      const pierwsza = await zapytaj(io.probka);
      w.start = pierwsza.start;
      w.sym = !!pierwsza.sym;
      w.wersja = pierwsza.wersja;
      w.restartPowod = pierwsza.restart;
      if (w.sym) p = w.p = skrocone(p);
      await czekaj(p.ciszaMs, 'cisza-przed');
      w.przed = await pomiar();
      let nastepne = io.teraz() + p.odstepMs;
      const nieudanePrzed = w.nieudane;
      while (w.udane < p.zapytan) {
        await czekaj(nastepne - io.teraz());
        nastepne = io.teraz() + p.odstepMs;
        await zapytaj(io.stan);
        w.udane++;
        io.postep({ faza: 'zapytania', udane: w.udane, p });
      }
      koniecSerii = w.udane + w.nieudane - nieudanePrzed;
      await czekaj(p.ciszaMs, 'cisza-po');
      w.po = await pomiar();
      // Zapytania obsłużone przez tablicę między pomiarami, których nie wysłał ten test (zapas na ciche ponowienia).
      w.obce = Math.max(0, w.po.zapytaniaPierwsze - w.przed.zapytania - koniecSerii - 1);
    } catch (blad) {
      if (!(blad instanceof Stop)) throw blad;
      w.przerwany = blad.message;
      w.restart = blad.restart;
    }
    w.czasMs = io.teraz() - poczatek;
    return w;
  }

  const znak = (n) => (n > 0 ? '+' : '') + n;

  function ocen(w) {
    const powody = [];
    const uwagi = [];
    let netto = null;
    let blok = null;
    if (w.restart) powody.push('Tablica uruchomiła się ponownie w trakcie testu.');
    else if (w.przerwany) powody.push(`Test przerwany: ${w.przerwany}.`);
    if (w.przed && w.po) {
      netto = w.po.wolna - w.przed.wolna;
      blok = w.po.blok - w.przed.blok;
      if (netto < -w.p.progB) powody.push(`Ubyło ${-netto} B pamięci wewnętrznej (próg ${w.p.progB} B).`);
      if (netto > w.p.progB) powody.push(`Przybyło ${netto} B, więcej niż próg ${w.p.progB} B: pierwszy pomiar był zaniżony (np. trwało pobieranie danych). Powtórz test.`);
      if (blok < 0) powody.push(`Największy wolny blok zmalał o ${-blok} B.`);
      if (w.po.buforZmian > w.przed.buforZmian) uwagi.push('Bufor odpowiedzi stanu zmienił pojemność w trakcie testu.');
      if (w.obce > 5) uwagi.push(`Tablica obsłużyła ${w.obce} zapytań spoza testu (inny telefon albo karta): wynik może być zakłócony.`);
    } else if (!powody.length) {
      powody.push('Brak obu pomiarów.');
    }
    if (w.udane < w.p.zapytan && !powody.length) powody.push(`Przeszło tylko ${w.udane} z ${w.p.zapytan} zapytań.`);
    if (w.nieudane > 0) uwagi.push(`Nieudane zapytania po drodze: ${w.nieudane}.`);
    return { zaliczony: powody.length === 0, powody, uwagi, netto, blok };
  }

  const trwanie = (ms) => {
    const s = Math.round(ms / 1000);
    return s < 60 ? `${s} s` : `${Math.floor(s / 60)} min ${s % 60} s`;
  };

  // Samowystarczalny wynik do skopiowania. Tylko pola z /api/samotest: bez PIN-u, tokenów, nazw sieci i adresów.
  function tekst(w, o, data) {
    const p = w.p;
    const linie = [`TEST PO WGRANIU: ${o.zaliczony ? 'ZALICZONY' : 'NIEZALICZONY'}`];
    if (w.sym) linie.push('SYMULACJA: to nie jest pomiar tablicy, liczby są udawane, a czasy skrócone.');
    for (const x of o.powody) linie.push('Powód: ' + x);
    for (const x of o.uwagi) linie.push('Uwaga: ' + x);
    linie.push(`Data (zegar telefonu): ${data}`);
    linie.push(`Wersja programu: ${w.wersja || 'nieznana'}`);
    linie.push(`Od startu tablicy: ${w.start === null ? 'nieznane' : trwanie(w.odStartuS * 1000)}; powód ostatniego restartu: ${w.restartPowod || 'nieznany'}`);
    linie.push(`Zapytania o stan: ${w.udane} z ${p.zapytan}, co ${p.odstepMs / 1000} s; cisza przed i po: ${p.ciszaMs / 1000} s; czas testu: ${trwanie(w.czasMs)}`);
    const para = (nazwa, klucz, jedn = ' B') => {
      const a = w.przed ? w.przed[klucz] + jedn : 'brak';
      const b = w.po ? w.po[klucz] + jedn : 'brak';
      linie.push(`${nazwa}: przed ${a}, po ${b}`);
    };
    para('Wolna pamięć wewnętrzna', 'wolna');
    linie.push(`Netto po ciszy: ${o.netto === null ? 'brak' : znak(o.netto) + ' B'} (próg +-${p.progB} B)`);
    para('Największy wolny blok', 'blok');
    linie.push(`Zmiana bloku: ${o.blok === null ? 'brak' : znak(o.blok) + ' B'} (nie może zmaleć)`);
    para('Najmniej wolnej od startu', 'minimum');
    para('Bufor stanu, pojemność', 'buforPoj');
    para('Bufor stanu, zmiany pojemności od startu', 'buforZmian', '');
    para('Bufor stanu, największa odpowiedź', 'buforSzczyt');
    para('Bufor stanu, zbudowane odpowiedzi', 'buforZbudowano', '');
    para('Gniazda otwarte', 'gniazda', '');
    para('Gniazda, najwięcej od startu', 'gniazdaMax', '');
    para('Zamknięcia przez telefon (od startu)', 'zamkKlient', '');
    para('Zamknięcia przez tablicę, z TIME_WAIT (od startu)', 'zamkSerwer', '');
    para('Zamknięcia: reset albo błąd (od startu)', 'zamkInne', '');
    return linie.join('\n');
  }

  return { parametry, skrocone, przewidywanyMs, przebieg, ocen, tekst, trwanie };
})();

(() => {
  if (!document.getElementById('st-start')) return;
  const M = SAMOTEST_MODEL;
  let sygnal = null;  // niepusty obiekt: test trwa

  $('st-czas').textContent = `Przewidywany czas: ${M.trwanie(M.przewidywanyMs(M.parametry(ODSTEP_STANU_MS)))} ` +
    `(zapytanie o stan co ${ODSTEP_STANU_MS / 1000} s, jak przy zwykłym odświeżaniu).`;

  async function pobierz(adres) {
    const odpowiedz = await zPonowieniami(adres, 'GET');
    if (!odpowiedz.ok) throw new Error('błąd ' + odpowiedz.status);
    return odpowiedz.json();
  }

  function postep(x) {
    const e = $('st-postep');
    $('st-sym').hidden = x.p.odstepMs >= ODSTEP_STANU_MS;
    if (x.faza === 'cisza-przed') e.textContent = `Cisza przed pomiarem: jeszcze ${M.trwanie(x.zostaloMs)}. Strona nic nie wysyła.`;
    else if (x.faza === 'cisza-po') e.textContent = `Cisza po zapytaniach: jeszcze ${M.trwanie(x.zostaloMs)}. Strona nic nie wysyła.`;
    else if (x.faza === 'zapytania') e.textContent = `Zapytania: ${x.udane} z ${x.p.zapytan}, zostało ok. ${M.trwanie((x.p.zapytan - x.udane) * x.p.odstepMs + x.p.ciszaMs)}.`;
    else e.textContent = 'Pomiar...';
  }

  function przyciski(trwa) {
    $('st-start').hidden = trwa;
    $('st-anuluj').hidden = !trwa;
    $('st-postep').hidden = !trwa;
  }

  async function uruchom() {
    if (sygnal) return;
    sygnal = { powod: '' };
    pilotWstrzymany = true;
    przyciski(true);
    $('st-wynik').hidden = true;
    $('st-sym').hidden = true;
    $('st-kopia').textContent = '';
    $('st-postep').textContent = 'Zaczynam...';
    let w = null;
    try {
      w = await M.przebieg(M.parametry(ODSTEP_STANU_MS), {
        teraz: () => Date.now(),
        spij: (ms) => new Promise((r) => setTimeout(r, ms)),
        probka: () => pobierz('/api/samotest'),
        stan: () => pobierz('/api/stan'),
        postep,
      }, sygnal);
    } catch (blad) {
      $('st-postep').textContent = 'Test się nie udał: ' + blad.message;
    }
    sygnal = null;
    pilotWstrzymany = false;
    przyciski(false);
    zaplanujStan();
    if (!w) { $('st-postep').hidden = false; return; }
    const o = M.ocen(w);
    $('st-sym').hidden = !w.sym;
    $('st-ocena').textContent = (o.zaliczony ? 'ZALICZONY' : 'NIEZALICZONY') + (w.sym ? ' (symulacja)' : '') +
      (o.powody.length ? '. ' + o.powody.join(' ') : '.');
    $('st-ocena').className = o.zaliczony ? 'dobry' : 'komunikat';
    $('st-tekst').value = M.tekst(w, o, new Date().toLocaleString('pl-PL'));
    $('st-wynik').hidden = false;
  }

  // iPhone po http nie ma navigator.clipboard (tylko https), więc zaznaczamy tekst i kopiujemy starym sposobem.
  // Musi to nastąpić od razu w obsłudze dotknięcia. Gdy i to się nie uda, tekst zostaje zaznaczony do ręcznej kopii.
  function kopiujZaznaczone() {
    const pole = $('st-tekst');
    pole.focus();
    pole.select();
    pole.setSelectionRange(0, pole.value.length);
    let ok = false;
    try { ok = document.execCommand('copy'); } catch { ok = false; }
    $('st-kopia').textContent = ok ? 'Skopiowano.' : 'Nie udało się skopiować samo. Tekst jest zaznaczony: przytrzymaj go i wybierz Kopiuj.';
  }

  function kopiuj() {
    if (typeof navigator !== 'undefined' && navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText($('st-tekst').value).then(() => { $('st-kopia').textContent = 'Skopiowano.'; }, kopiujZaznaczone);
    } else {
      kopiujZaznaczone();
    }
  }

  $('st-start').addEventListener('click', () => { uruchom(); });
  $('st-anuluj').addEventListener('click', () => { if (sygnal) sygnal.powod = 'anulowany przyciskiem'; });
  $('st-kopiuj').addEventListener('click', kopiuj);
  const zniknela = () => { if (sygnal && !sygnal.powod) sygnal.powod = 'strona zniknęła z ekranu (zgaszony ekran albo inna aplikacja)'; };
  document.addEventListener('visibilitychange', () => { if (document.hidden) zniknela(); });
  if (typeof window !== 'undefined' && window.addEventListener) window.addEventListener('pagehide', zniknela);
})();
