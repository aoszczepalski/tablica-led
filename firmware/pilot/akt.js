'use strict';
// Aktualizacja programu (sekcja "Aktualizacja programu" strony pilota, C2). Układ: docs/makiety/pilot_aktualizacja.html,
// opis: docs/22_c2_aktualizacja_z_pilota.md. Strona niczego nie pobiera ani nie wysyła na tablicę: mówi tylko "sprawdź",
// "pokaż kod", "instaluj" (numer wydania i kod z tablicy) i "przerwij", a potem pokazuje GET /api/akt.
// Wymaga pilot.js (globalne: $, wyslij, stan, zaplanujStan, sparowany).
const AKT_MODEL = (() => {
  // Etapy jak UpdateStage w firmware/logika/aktualizacja.h.
  const E = { bezczynny: 0, sprawdzam: 1, dostepna: 2, aktualna: 3, starsza: 4, przygotowanie: 5, pobieranie: 6, zapis: 7, sprawdzanie: 8, restart: 9, blad: 10 };
  const KROKI = ['Pobieranie', 'Zapis', 'Sprawdzanie', 'Restart'];
  const KROK_ETAPU = { 5: 0, 6: 0, 7: 1, 8: 2, 9: 3 };
  const BEZ_ZMIAN = ' Nic nie zostało zmienione, tablica działa dalej na tej samej wersji.';
  const BLEDY = {
    siec: () => 'tablica nie ma połączenia z internetem albo nie zna godziny.',
    brak_wydania: () => 'nie udało się pobrać opisu wydania z naszej strony.',
    zly_opis: () => 'opis wydania jest niepełny (brak sumy, rozmiaru albo numeru), więc nie instaluję.',
    pamiec: (a) => `za mało wolnej pamięci na bezpieczne pobieranie (potrzeba bloku 21 KB, jest ${a.blok} KB). Spróbuj po restarcie tablicy albo użyj ustawień (BOOT 3 s).`,
    niepotwierdzona: () => 'obecna wersja jest jeszcze sprawdzana, a poprzednia jest jej kopią zapasową.',
    nie_nowsza: () => 'wydanie w internecie nie jest nowsze od tego na tablicy.',
    zmienione: () => 'w międzyczasie pojawiło się inne wydanie. Sprawdź aktualizacje jeszcze raz.',
    za_duzy: () => 'program z wydania nie mieści się w pamięci tablicy.',
    serwer: () => 'serwer nie oddał pliku programu.',
    rozmiar: () => 'plik ma inny rozmiar niż w opisie wydania. Odrzucony.',
    zerwane: (a) => `połączenie z siecią zniknęło w trakcie pobierania (przy ${a.pct}%).`,
    czas: () => 'pobieranie trwało za długo.',
    zapis: () => 'zapis do pamięci tablicy się nie udał.',
    suma: () => 'pobrany plik nie zgadza się z sumą kontrolną z opisu wydania. Odrzucony.',
    obraz: () => 'tablica odrzuciła obraz programu.',
    przelaczenie: () => 'nie udało się przełączyć na nową wersję.',
  };
  const ODMOWY = {
    zajete: 'Aktualizacja już trwa.',
    za_czesto: 'Za często. Sprawdzać można co 30 s, a po nieudanej instalacji odczekaj 2 minuty (po trzech złych kodach minutę).',
    niepotwierdzona: 'Obecna wersja jest jeszcze sprawdzana. Spróbuj po potwierdzeniu.',
    brak_wydania: 'Najpierw sprawdź aktualizacje.',
    brak_kodu: 'Kod już nie działa. Naciśnij "Zainstaluj" jeszcze raz.',
    zly_kod: 'Kod się nie zgadza. Przepisz kod z tablicy.',
  };

  const mmss = (s) => `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
  const dataPl = (iso) => {
    const m = /^(\d{4})-(\d{2})-(\d{2})/.exec(iso || '');
    return m ? `${Number(m[3])}.${m[2]}.${m[1]}` : 'brak';
  };
  const rozmiar = (b) => `${(b / 1048576).toFixed(2).replace('.', ',')} MB`;
  const tylkoCyfry = (t) => String(t || '').replace(/\D/g, '').slice(0, 4);
  const odmowa = (kod) => ODMOWY[kod] || 'Tablica odrzuciła polecenie.';
  const zajety = (s) => s === E.sprawdzam || (s >= E.przygotowanie && s <= E.restart);

  // Co pokazać. a: GET /api/akt, s: GET /api/stan, cel: wersja, na którą trwała instalacja ('' gdy żadna).
  function widok(a, s, cel) {
    const etap = a && a.s !== undefined ? a.s : 0;
    const czeka = !!(s && s.aktualizacjaCzeka);
    const w = {
      sym: !!(a && a.sym),
      obecna: s && s.wersja ? s.wersja : '-',
      dostepna: '(nie sprawdzono)',
      stanWersji: czeka ? `czeka na potwierdzenie (jeszcze ${mmss(s.doPotwierdzeniaS)})` : s ? 'potwierdzona' : '-',
      opisObecnej: '', komunikat: '', blad: '', ostrz: '', karta: null, kod: 0, postep: null,
      mozeSprawdzic: !zajety(etap), mozeInstalowac: false,
    };
    if (a && a.w) {
      w.dostepna = etap === E.starsza ? `${a.w} (starsza)` : a.w;
      if (a.nowsza) w.karta = { wersja: a.w, numer: a.num, data: dataPl(a.data), rozmiar: rozmiar(a.roz), suma: a.sha, opis: a.opis ? `Zmiany: ${a.opis}` : '' };
    }
    if (etap === E.sprawdzam) w.komunikat = 'Sprawdzam...';
    if (etap === E.aktualna) {
      w.komunikat = 'Masz najnowszą wersję.';
      if (a.opis) w.opisObecnej = `Zmiany w tej wersji: ${a.opis}`;
    }
    if (etap === E.starsza) w.komunikat = `Wydanie w internecie (${a.w}) jest starsze niż Twoja wersja. Nie instaluję.`;
    if (etap === E.blad) {
      if (a.e === 'przerwane') w.komunikat = 'Przerwano. Nic nie zostało zmienione.';
      else w.blad = `Błąd: ${(BLEDY[a.e] || (() => 'operacja się nie udała.'))(a)}${BEZ_ZMIAN}`;
    }
    if (KROK_ETAPU[etap] !== undefined) {
      const pct = etap >= E.sprawdzanie ? 100 : a.pct || 0;
      const opisy = {
        5: 'Przygotowanie i łączenie z serwerem wydań.',
        6: 'Łączenie z serwerem wydań.',
        7: 'Pobieranie i zapis. Panele są zgaszone, to normalne. Nie wyłączaj zasilania i nie naciskaj BOOT.',
        8: 'Sprawdzanie sumy kontrolnej i obrazu. Teraz nie da się już przerwać.',
        9: 'Tablica uruchamia się ponownie z nową wersją. Strona połączy się sama.',
      };
      w.postep = { pct, krok: KROK_ETAPU[etap], opis: opisy[etap], przerwij: etap < E.sprawdzanie };
    }
    if (czeka && w.karta) {
      w.ostrz = `Nie można teraz instalować: obecna wersja jest dopiero sprawdzana (jeszcze ${mmss(s.doPotwierdzeniaS)}). Poprzednia wersja jest jej kopią zapasową i nie wolno jej nadpisać.`;
    }
    w.mozeInstalowac = !!w.karta && !czeka && !zajety(etap) && !(a.za > 0);
    if (w.karta && a.za > 0 && !czeka) w.ostrz = `Następna próba za ${mmss(a.za)}.`;
    w.kod = w.mozeInstalowac && a.kodS > 0 ? a.kodS : 0;
    // Po restarcie tablica zapomina o operacji (etap 0): wynik poznajemy po numerze wersji w stanie.
    if (cel && etap === E.bezczynny && s) {
      if (s.wersja === cel) {
        if (czeka) w.ostrz = `Nowa wersja ${cel} działa i czeka na potwierdzenie (jeszcze ${mmss(s.doPotwierdzeniaS)}). Restart przed tym przywróci poprzednią.`;
        else w.komunikat = `OK: nowa wersja ${cel} działa i jest potwierdzona.`;
      } else if (s.powrot && s.odStartuS < 600) {
        w.blad = `Błąd: wersja ${cel} nie przeszła sprawdzenia i tablica wróciła do wersji ${s.wersja}.`;
      } else {
        w.komunikat = 'Czekam na tablicę po restarcie...';
      }
    }
    return w;
  }

  return { E, KROKI, widok, tylkoCyfry, odmowa, zajety, mmss, dataPl };
})();

(() => {
  if (!document.getElementById('akt-sek')) return;
  const M = AKT_MODEL;
  let akt = null;
  let cel = '';       // wersja, na którą trwa instalacja (do potwierdzenia po restarcie)
  let odmowa = '';
  let pytam = false;

  const ustaw = (id, tekst) => { const e = $(id); e.textContent = tekst; e.hidden = !tekst; };

  function pokaz() {
    const w = M.widok(akt, stan, cel);
    $('akt-sym').hidden = !w.sym;
    $('akt-obecna').textContent = w.obecna;
    $('akt-dost').textContent = w.dostepna;
    $('akt-stan').textContent = w.stanWersji;
    ustaw('akt-opis-obecna', w.opisObecnej);
    ustaw('akt-komunikat', w.komunikat);
    ustaw('akt-blad', odmowa || w.blad);
    ustaw('akt-ostrz', w.ostrz);
    $('akt-sprawdz').disabled = !w.mozeSprawdzic;
    $('akt-nowa').hidden = !w.karta || !!w.postep;
    if (w.karta) {
      $('akt-d-wersja').textContent = w.karta.wersja;
      $('akt-d-data').textContent = w.karta.data;
      $('akt-d-rozmiar').textContent = w.karta.rozmiar;
      $('akt-d-suma').textContent = w.karta.suma;
      $('akt-d-opis').textContent = w.karta.opis;
    }
    $('akt-instaluj').disabled = !w.mozeInstalowac || w.kod > 0;
    $('akt-kod-blok').hidden = !w.kod;
    $('akt-kod-czas').textContent = w.kod ? `Pozostało ${w.kod} s.` : '';
    $('akt-postep').hidden = !w.postep;
    if (w.postep) {
      $('akt-pasek').value = w.postep.pct;
      $('akt-procent').textContent = `${w.postep.pct}%`;
      $('akt-kroki').replaceChildren(...M.KROKI.map((nazwa, i) => {
        const li = document.createElement('li');
        const stanKroku = i < w.postep.krok ? 'GOTOWE' : i === w.postep.krok ? 'TERAZ' : 'CZEKA';
        li.className = stanKroku === 'TERAZ' ? 'teraz' : '';
        li.textContent = `${stanKroku}: ${nazwa}`;
        return li;
      }));
      $('akt-postep-opis').textContent = w.postep.opis;
      $('akt-przerwij').hidden = !w.postep.przerwij;
    }
  }

  async function pobierz() {
    if (pytam || !sparowany) return;
    pytam = true;
    try {
      const r = await wyslij('/api/akt');
      if (r.ok) {
        akt = await r.json();
        if (akt.s >= M.E.przygotowanie && akt.s <= M.E.restart && akt.w) cel = akt.w;
        if (akt.s === M.E.blad) cel = '';
        pokaz();
      }
    } catch { /* tablica restartuje albo nie ma sieci: następna próba za chwilę */ }
    pytam = false;
  }

  async function polecenie(adres) {
    odmowa = '';
    try {
      const r = await wyslij(adres, 'POST');
      if (!r.ok) {
        let kod = '';
        try { kod = (await r.json()).kod || ''; } catch { /* bez treści */ }
        odmowa = M.odmowa(kod);
      }
    } catch { odmowa = 'Brak połączenia z tablicą.'; }
    zaplanujStan();
    await pobierz();
    pokaz();
    return !odmowa;
  }

  $('akt-sprawdz').addEventListener('click', () => { cel = ''; polecenie('/api/polecenie?c=aktsprawdz'); });
  $('akt-instaluj').addEventListener('click', () => {
    if (!akt || !akt.num) return;
    $('akt-kod').value = '';
    polecenie(`/api/polecenie?c=aktkod&v=${akt.num}`);
  });
  $('akt-kod').addEventListener('input', () => { $('akt-kod').value = M.tylkoCyfry($('akt-kod').value); });
  $('akt-kod-ok').addEventListener('click', () => {
    const kod = M.tylkoCyfry($('akt-kod').value);
    if (kod.length !== 4) { odmowa = 'Wpisz cztery cyfry z tablicy.'; pokaz(); return; }
    polecenie(`/api/polecenie?c=aktinstaluj&v=${akt.num}&kod=${kod}`);
  });
  $('akt-kod-anuluj').addEventListener('click', () => { polecenie('/api/polecenie?c=aktprzerwij'); });
  $('akt-przerwij').addEventListener('click', () => { polecenie('/api/polecenie?c=aktprzerwij'); });
  $('akt-sek').addEventListener('toggle', () => { if ($('akt-sek').open) pobierz(); });
  // Pytamy tylko przy otwartej sekcji i w trakcie operacji (także po jej zwinięciu).
  setInterval(() => {
    if (document.hidden) return;
    if ($('akt-sek').open || (akt && (M.zajety(akt.s) || akt.kodS > 0)) || cel) pobierz();
  }, 1500);
})();
