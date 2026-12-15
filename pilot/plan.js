'use strict';
// Edytor planu doby (sekcja "Plan doby" strony pilota). Układ i zachowanie: docs/makiety/pilot_plan_doby.html i
// docs/19_plan_doby_edytor.md. Strona NIE liczy planu: to, co plan pokazuje teraz, za godzinę i po zapisie, przychodzi
// z tablicy (GET /api/plan i podgląd POST /api/plan/podglad, liczy rdzeń). Tu jest tylko model do edycji: doba w 96
// kwadransach (ekran i flaga okienek mapy na kwadrans), z którego powstają przedziały, i zapis ładunku szesnastkowego
// (te same bajty co blob w pamięci tablicy bez sumy kontrolnej, firmware/logika/plan_zapis.h).
// Wymaga pilot.js (globalne: $, wyslij, stan, WYBOR, KOLEJNOSC, SEKCJE, powodWyboru, tylkoNaCzas, NAZWY_EKRANOW,
// naTablicy, godzina, dzien, sparowany).
const PLAN = (() => {
  const N = 96;       // doba w kwadransach
  const MAX = 12;     // najwyżej przedziałów na rodzaj dnia
  const NOC = 200;    // kod wzoru CYKL NOCNY
  const OKNO = 1;     // flaga okienek mapy (tylko przy NOTOWANIACH)
  const WERSJA = 1;   // wersja formatu ładunku
  const dwie = (n) => String(n).padStart(2, '0');
  const hm = (min) => dwie(Math.floor(min / 60) % 24) + ':' + dwie(min % 60);
  const slotHm = (s) => hm((s % N) * 15);
  const czasTr = (min) => { const g = Math.floor(min / 60), m = min % 60; return (g ? g + ' h' : '') + (g && m ? ' ' : '') + (m ? m + ' min' : '') || '0 min'; };

  // Wiersze tabeli wyboru (numery jak w core/screen_choice.cpp) i ich wygląd na osi doby.
  const KROTKO = ['NOTOWANIA', 'HEAT', 'HEAT', 'HEAT', 'HEAT', 'WIG20', 'MAG7', 'KAL', 'KAL', 'KAL', 'MAPA', 'NIEBO', 'UKŁAD', 'F5', 'F8', 'MAND', 'RYS', 'NAPIS'];
  const KOLORY = ['#5ab4ff', '#d98e4a', '#d98e4a', '#d98e4a', '#d98e4a', '#8fa0b3', '#8fa0b3', '#6cc6c6', '#6cc6c6', '#6cc6c6', '#3fb97a', '#9b7bff', '#ffb000', '#ff6b6b', '#c7d46a', '#e05cc0', '#aaaaaa', '#ffd27a'];
  const KOLOR_NOCY = '#5563d6';
  const WIERSZ_F8 = 14;
  const nazwa = (kod) => (kod === NOC ? 'CYKL NOCNY' : (WYBOR[kod] ? WYBOR[kod][2] : 'NIEZNANY EKRAN'));
  const krotko = (kod) => (kod === NOC ? 'CYKL NOCNY' : (KROTKO[kod] || '?'));
  const kolor = (kod) => (kod === NOC ? KOLOR_NOCY : (KOLORY[kod] || '#aaaaaa'));
  // Dlaczego ekranu nie ma na liście do wyboru ("" gdy jest). F8 tylko na czas z pilota, reszta z tablicy (stan).
  function powod(kod, s) {
    if (kod === NOC || kod === 0) return '';
    if (kod === WIERSZ_F8) return 'tylko na czas z pilota (stałe odpytywanie adsb.fi)';
    return powodWyboru(s, kod);
  }

  // ---- model: 96 komórek {s: kod ekranu, m: flaga okienek} ----
  const komorka = (s, m) => ({ s, m: m ? 1 : 0 });
  const rowne = (a, b) => a.s === b.s && a.m === b.m;
  const wszystkie = (s, m) => Array.from({ length: N }, () => komorka(s, m));
  // Maluje od kwadransa a do b (b = 0: północ; przedział może przejść przez północ). a === b nie wolno.
  function maluj(cells, a, b, c) {
    const out = cells.map((x) => ({ ...x }));
    const bb = b === 0 ? N : b;
    const dl = bb > a ? bb - a : N - a + bb;
    for (let i = 0; i < dl; i++) out[(a + i) % N] = { ...c };
    return out;
  }
  // Przebiegi cykliczne tych samych komórek, posortowane po początku. To są przedziały planu na tablicy.
  function przedzialy(cells) {
    const gr = [];
    for (let i = 0; i < N; i++) if (!rowne(cells[i], cells[(i + N - 1) % N])) gr.push(i);
    if (!gr.length) return [{ a: 0, dl: N, s: cells[0].s, m: cells[0].m }];
    return gr.map((a, k) => { const nx = gr[(k + 1) % gr.length]; return { a, dl: (nx - a + N) % N, s: cells[a].s, m: cells[a].m }; });
  }
  const koniec = (r) => (r.a + r.dl) % N;
  const zakres = (r) => slotHm(r.a) + ' - ' + slotHm(koniec(r));
  const przezPolnoc = (r) => r.a + r.dl > N;

  // Wpisy planu z tablicy ([początek, kod, flagi] po kolei) -> komórki. Przedział trwa do początku następnego, ostatni
  // przechodzi przez północ do początku pierwszego.
  function komorkiZWpisow(wpisy) {
    const out = wszystkie(0, 0);
    const n = wpisy.length;
    for (let i = 0; i < n; i++) {
      const [a, kod, flagi] = wpisy[i];
      const nastepny = wpisy[(i + 1) % n][0];
      const dl = n === 1 ? N : ((nastepny - a + N) % N || N);
      for (let k = 0; k < dl; k++) out[(a + k) % N] = komorka(kod, flagi & OKNO);
    }
    return out;
  }
  const wpisyZKomorek = (cells) => przedzialy(cells).map((r) => [r.a, r.s, r.m ? OKNO : 0]);

  const kopia = (p) => ({ rob: p.rob.map((x) => ({ ...x })), wek: p.wek.map((x) => ({ ...x })), f5: p.f5 });
  const klucz = (p) => JSON.stringify([p.rob, p.wek, p.f5]);
  const planDomyslny = () => ({ rob: wszystkie(0, 0), wek: wszystkie(0, 0), f5: true });

  // Ładunek szesnastkowy: [wersja, flagi (bit 0: F5), liczba rob, liczba wek] i 3 bajty na przedział.
  function ladunek(p) {
    const rob = wpisyZKomorek(p.rob), wek = wpisyZKomorek(p.wek);
    const bajty = [WERSJA, p.f5 ? 1 : 0, rob.length, wek.length];
    for (const w of [...rob, ...wek]) bajty.push(w[0], w[1], w[2]);
    return bajty.map((b) => dwie(b.toString(16))).join('');
  }
  const rozmiarBloba = (p) => 6 + 3 * (przedzialy(p.rob).length + przedzialy(p.wek).length);

  // Plan z odpowiedzi tablicy (pola rob, wek, swieta); null, gdy odpowiedź jest zepsuta.
  function planZOdpowiedzi(o) {
    const wpisy = (l) => Array.isArray(l) && l.length >= 1 && l.length <= MAX && l.every((w) => Array.isArray(w) && w.length === 3);
    if (!o || !wpisy(o.rob) || !wpisy(o.wek)) return null;
    return { rob: komorkiZWpisow(o.rob), wek: komorkiZWpisow(o.wek), f5: o.swieta !== false };
  }

  // Gotowe wzory (kody: 0 NOTOWANIA, 10 mapa, 11 niebo).
  function wzor(id) {
    if (id === 'przyklad') {
      let r = wszystkie(11, 0);
      r = maluj(r, 28, 68, komorka(0, 0));
      r = maluj(r, 68, 88, komorka(10, 0));
      let w = wszystkie(NOC, 0);
      w = maluj(w, 32, 92, komorka(0, 1));
      return { rob: r, wek: w, f5: true };
    }
    if (id === 'pelny') {
      let r = wszystkie(NOC, 0);
      r = maluj(r, 28, 88, komorka(0, 1));
      return { rob: r, wek: r.map((x) => ({ ...x })), f5: true };
    }
    return planDomyslny();
  }

  // Czysta część formularza: co powstanie po wstawieniu przedziału i czy wolno.
  function wstaw(cells, f) {
    const blad = [];
    if (!f.cala && f.a === f.b) blad.push('Początek i koniec są takie same (' + slotHm(f.a) + '). Podaj inny koniec albo zaznacz "Cała doba".');
    if (blad.length) return { blad, nowe: cells };
    const c = komorka(f.s, f.okno && f.s === 0);
    const nowe = f.cala ? wszystkie(c.s, c.m) : maluj(cells, f.a, f.b, c);
    const ile = przedzialy(nowe).length;
    if (ile > MAX) blad.push('Wyszłoby ' + ile + ' przedziałów, a najwyżej ' + MAX + '. Usuń któryś przedział albo połącz sąsiednie o tym samym ekranie.');
    return { blad, nowe };
  }
  // Usunięcie przedziału: poprzedni sięga do końca usuniętego.
  function usunPrzedzial(cells, i) {
    const rs = przedzialy(cells);
    if (rs.length === 1) return cells;
    const r = rs[i], poprz = rs[(i + rs.length - 1) % rs.length];
    return maluj(cells, r.a, koniec(r), komorka(poprz.s, poprz.m));
  }

  return { N, MAX, NOC, OKNO, dwie, hm, slotHm, czasTr, nazwa, krotko, kolor, powod, komorka, rowne, wszystkie, maluj, przedzialy, koniec, zakres, przezPolnoc,
    komorkiZWpisow, wpisyZKomorek, kopia, klucz, planDomyslny, ladunek, rozmiarBloba, planZOdpowiedzi, wzor, wstaw, usunPrzedzial };
})();

// ---- widok (tylko w przeglądarce, gdy strona ma sekcję planu) ----
(() => {
  const P = PLAN;
  if (typeof document === 'undefined' || !document.getElementById('plan-sek')) return;
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

  let zapisany = null;         // plan zapisany na tablicy (model) albo null: domyślny
  let wersja = -1;             // numer zapisu planu z tablicy
  let szkic = P.planDomyslny();
  let odpowiedz = null;        // ostatnia odpowiedź tablicy dla zapisanego planu (teraz, za godzinę, następna)
  let podglad = null;          // odpowiedź tablicy dla szkicu (po zapisie)
  let zakl = 'rob';
  let forma = null;
  let numerPodgladu = 0;
  let czekaPodglad = null;
  let czekaDomyslny = false;
  let pobieranie = false;

  const brudny = () => P.klucz(szkic) !== P.klucz(zapisany || P.planDomyslny());
  const jestDomyslny = (p) => P.klucz(p) === P.klucz(P.planDomyslny());

  function komunikatPlanu(t, zly) {
    const w = $('plan-wynik');
    w.textContent = t || '';
    w.className = zly ? 'komunikat' : 'dobry';
    w.hidden = !t;
  }

  // Napis o ekranie z odpowiedzi tablicy: wiersz tabeli wyboru, a bez niego nazwa ekranu rdzenia.
  function nazwaChwili(m) {
    if (!m) return 'brak danych';
    if (m.wiersz >= 0 && WYBOR[m.wiersz]) return WYBOR[m.wiersz][2];
    return NAZWY_EKRANOW[m.ekran] || 'ekran ' + m.ekran;
  }
  const godz = (ms) => godzina.format(ms);

  function rysujOs() {
    const cells = szkic[zakl];
    const pas = $('plan-os-pas'), okna = $('plan-os-okna');
    pas.replaceChildren();
    okna.replaceChildren();
    for (const r of P.przedzialy(cells)) {
      const kawalki = P.przezPolnoc(r) ? [[r.a, P.N - r.a], [0, r.dl - (P.N - r.a)]] : [[r.a, r.dl]];
      for (const [a, dl] of kawalki) {
        const s = el('div', 'os-seg');
        s.style.left = (a / P.N * 100) + '%';
        s.style.width = (dl / P.N * 100) + '%';
        s.style.background = P.kolor(r.s);
        if (dl >= 14) s.textContent = P.krotko(r.s);
        else if (dl >= 10) s.textContent = P.krotko(r.s).length > 5 ? P.krotko(r.s).slice(0, 4) : P.krotko(r.s);
        pas.append(s);
      }
    }
    for (let i = 0; i < P.N; i += 2) {
      if (cells[i].s === 0 && cells[i].m) {
        const o = el('div', 'os-okno');
        o.style.left = (i / P.N * 100) + '%';
        o.style.background = szkic.f5 ? '#ff6b6b' : '#3fb97a';
        okna.append(o);
      }
    }
  }

  function rysujTeraz() {
    const dl = $('plan-teraz');
    dl.replaceChildren();
    const wiersz = (et, tekst, klasa) => { const dt = el('dt', null, et), dd = el('dd', klasa || null); dd.append(...(Array.isArray(tekst) ? tekst : [tekst])); dl.append(dt, dd); };
    if (stan && stan.ekran !== undefined) wiersz('Na tablicy', naTablicy(stan).nazwa);
    if (odpowiedz) {
      wiersz('Plan: teraz', nazwaChwili(odpowiedz.teraz));
      wiersz('Plan: za godzinę', nazwaChwili(odpowiedz.zaGodzine));
      if (odpowiedz.nastepna) {
        const kiedy = dzien.format(odpowiedz.nastepna.od) === dzien.format(stan && stan.teraz ? stan.teraz : Date.now()) ? '' : ' (' + dzien.format(odpowiedz.nastepna.od) + ')';
        wiersz('Następna zmiana', [nazwaChwili(odpowiedz.nastepna), el('small', null, ' o ' + godz(odpowiedz.nastepna.od) + kiedy)]);
      }
    }
    if (brudny() && podglad) {
      wiersz('Po zapisie: teraz', nazwaChwili(podglad.teraz), 'po');
      wiersz('Po zapisie: za godz.', nazwaChwili(podglad.zaGodzine), 'po');
    }
  }

  function rysujLista() {
    const rs = P.przedzialy(szkic[zakl]);
    const ul = $('plan-lista');
    ul.replaceChildren();
    rs.forEach((r, i) => {
      const li = el('li', 'przedzial');
      const chip = el('div', 'chip');
      chip.style.background = P.kolor(r.s);
      const tx = el('div', 'tx');
      const g = el('div', 'godz', P.zakres(r));
      g.append(el('small', null, P.czasTr(r.dl * 15) + (P.przezPolnoc(r) ? ', przez północ' : '')));
      tx.append(g, el('div', 'ekr', P.nazwa(r.s) + (r.m ? ', mapa :00 i :30 (2 min)' : '')));
      const uw = [];
      if (P.powod(r.s, stan)) uw.push('Dziś niedostępne (' + P.powod(r.s, stan) + '): tablica pokaże NOTOWANIA.');
      if (r.s === 13) uw.push('Poza 1.12-6.01 ten przedział pokaże NOTOWANIA.');
      if (r.s === P.NOC && P.przezPolnoc(r)) uw.push('Cykl liczy się od początku przedziału (' + P.slotHm(r.a) + ').');
      if (r.m && r.s === 0 && szkic.f5) uw.push('Od 1.12 do 6.01 w okienkach jest F5 zamiast mapy.');
      for (const u of uw) tx.append(el('div', 'uw', u));
      const pr = el('div', 'pr');
      const z = el('button', null, 'Zmień');
      z.type = 'button';
      z.addEventListener('click', () => otworzForme(i));
      const u = el('button', 'ostrozny', 'Usuń');
      u.type = 'button';
      u.disabled = rs.length === 1;
      u.addEventListener('click', () => usun(i));
      pr.append(z, u);
      li.append(chip, tx, pr);
      ul.append(li);
    });
    $('plan-lista-uw').textContent = rs.length === 1
      ? 'Jeden przedział obejmuje całą dobę. Usunąć go nie można, bo doba musi być pokryta: zmień jego ekran albo dodaj drugi przedział.'
      : rs.length + ' z ' + P.MAX + ' przedziałów. Doba jest zawsze pokryta bez luk i nakładek: każdy przedział kończy się tam, gdzie zaczyna następny.';
  }

  const DZIEN_TYGODNIA = new Intl.DateTimeFormat('en-US', { timeZone: 'Europe/Warsaw', weekday: 'short' });
  function rysujStatus() {
    const b = brudny();
    $('plan-pig-nowy').hidden = !b;
    const pig = $('plan-pig-rodzaj');
    pig.textContent = zapisany ? 'Plan własny' : 'Plan domyślny';
    pig.className = 'pig' + (zapisany ? ' wlasny' : '');
    $('plan-rodzaj-opis').textContent = zapisany
      ? 'Zapisany na tablicy. Tablica trzyma go w pamięci nieulotnej i po restarcie dalej go stosuje.'
      : 'Jak dziś: tablica pokazuje same NOTOWANIA przez całą dobę (w nocy przyciemnione). Mapa, niebo i Układ są tylko na żądanie z pilota.';
    $('plan-zapisz').disabled = !b;
    $('plan-cofnij').disabled = !b;
    $('plan-domyslny').disabled = !zapisany && jestDomyslny(szkic);
    const nr = P.przedzialy(szkic.rob).length, nw = P.przedzialy(szkic.wek).length;
    $('plan-rozmiar').textContent = jestDomyslny(szkic) && !zapisany
      ? 'Plan domyślny nie zajmuje pamięci tablicy (0 B).'
      : 'Zapis w pamięci tablicy: ' + P.rozmiarBloba(szkic) + ' B (' + nr + ' + ' + nw + ' przedziałów, najwyżej 78 B).';
    const dzis = stan && stan.teraz ? DZIEN_TYGODNIA.format(stan.teraz) : '';
    const weekend = dzis === 'Sat' || dzis === 'Sun';
    $('plan-dzis').textContent = dzis
      ? 'Dziś obowiązuje zakładka: ' + (weekend ? 'weekend' : 'dni robocze') + '. O północy tablica przechodzi na plan następnego dnia. Święta liczą się jak dni robocze.'
      : 'O północy tablica przechodzi na plan następnego dnia. Święta liczą się jak dni robocze.';
    const maOkna = [...P.przedzialy(szkic.rob), ...P.przedzialy(szkic.wek)].some((r) => r.m && r.s === 0);
    $('plan-swieta-opis').textContent = maOkna ? '' : 'Bez okienek mapy w planie to ustawienie niczego nie zmienia.';
    $('plan-swieta').checked = szkic.f5;
    $('plan-kopiuj').textContent = zakl === 'rob' ? 'Skopiuj do weekendu' : 'Skopiuj z dni roboczych';
    for (const t of ['rob', 'wek']) $('plan-z-' + t).setAttribute('aria-selected', String(t === zakl));
  }

  function rysujWszystko() {
    rysujStatus();
    rysujOs();
    rysujLista();
    rysujTeraz();
  }

  // ---- formularz przedziału ----
  function wypelnijSelecty() {
    for (const id of ['plan-od-g', 'plan-do-g']) {
      $(id).replaceChildren(...Array.from({ length: 24 }, (_, i) => { const o = el('option', null, P.dwie(i)); o.value = String(i); return o; }));
    }
    for (const id of ['plan-od-m', 'plan-do-m']) {
      $(id).replaceChildren(...[0, 15, 30, 45].map((m) => { const o = el('option', null, P.dwie(m)); o.value = String(m); return o; }));
    }
  }
  function otworzForme(idx) {
    const rs = P.przedzialy(szkic[zakl]);
    if (idx != null) {
      const r = rs[idx];
      forma = { edit: idx, a: r.a, b: P.koniec(r), cala: rs.length === 1, s: r.s, okno: !!r.m };
    } else {
      forma = { edit: null, a: 68, b: 88, cala: false, s: 10, okno: false };
    }
    $('plan-forma').hidden = false;
    komunikatPlanu('');
    rysujForme();
  }
  function zamknijForme() { forma = null; $('plan-forma').hidden = true; }
  function rysujForme() {
    const f = forma;
    const rs = P.przedzialy(szkic[zakl]);
    $('plan-f-tyt').textContent = f.edit == null ? 'Nowy przedział (' + (zakl === 'rob' ? 'dni robocze' : 'weekend') + ')' : 'Zmieniasz przedział: ' + P.zakres(rs[f.edit]);
    $('plan-f-cala').checked = f.cala;
    $('plan-f-czas').className = 'czas' + (f.cala ? ' wyl' : '');
    for (const id of ['plan-od-g', 'plan-od-m', 'plan-do-g', 'plan-do-m']) $(id).disabled = f.cala;
    $('plan-od-g').value = String(Math.floor(f.a / 4));
    $('plan-od-m').value = String((f.a % 4) * 15);
    $('plan-do-g').value = String(Math.floor(f.b / 4) % 24);
    $('plan-do-m').value = String((f.b % 4) * 15);
    // kafle: tylko ekrany dostępne dziś; reszta w "Niedostępne" z powodem
    const kafle = $('plan-f-kafle');
    kafle.replaceChildren();
    const wiersze = [];
    for (let s = 0; s < SEKCJE.length; s++) wiersze.push([SEKCJE[s], KOLEJNOSC[s].filter((k) => !P.powod(k, stan)).concat([])]);
    wiersze.push(['Wzory planu', [P.NOC]]);
    for (const [grupa, lista] of wiersze) {
      if (!lista.length) continue;
      const h = el('h3', null, grupa);
      h.style.gridColumn = '1 / -1';
      kafle.append(h);
      for (const kod of lista) {
        const b = el('button', 'kafel' + (kod === f.s ? ' aktywny' : ''));
        b.type = 'button';
        b.setAttribute('aria-pressed', String(kod === f.s));
        const podpis = kod === P.NOC ? 'niebo 30 min, potem Układ 5, mapa 15, niebo 5, mapa 15' : kod === 13 ? '1.12-6.01, poza sezonem NOTOWANIA' : WYBOR[kod][3];
        b.append(el('span', 'n', P.nazwa(kod)), el('span', 'p', podpis));
        if (kod === f.s) b.append(el('span', 'z', 'WYBRANY'));
        b.addEventListener('click', () => { f.s = kod; if (kod !== 0) f.okno = false; rysujForme(); });
        kafle.append(b);
      }
    }
    const nied = [];
    for (let s = 0; s < SEKCJE.length; s++) for (const k of KOLEJNOSC[s]) if (P.powod(k, stan)) nied.push(k);
    $('plan-f-nied-sum').textContent = 'Niedostępne (' + nied.length + ')';
    $('plan-f-nied').hidden = nied.length === 0;
    $('plan-f-nied-lista').replaceChildren(...nied.map((k) => { const li = el('li'); li.append(el('span', null, P.nazwa(k)), el('span', 'pow', P.powod(k, stan))); return li; }));
    $('plan-f-okno-w').hidden = f.s !== 0;
    $('plan-f-okno').checked = f.okno && f.s === 0;
    // skutek i błędy
    const wynik = P.wstaw(szkic[zakl], f);
    $('plan-f-przez').textContent = !f.cala && f.a !== f.b && f.b !== 0 && f.b < f.a
      ? 'Przedział przez północ: od ' + P.slotHm(f.a) + ' do ' + P.slotHm(f.b) + ' następnego dnia. Część po północy należy do planu tamtego dnia.'
      : (f.cala ? 'Ekran na całą dobę, od 00:00 do 24:00.' : '');
    const sk = $('plan-f-skutek');
    sk.replaceChildren();
    if (!wynik.blad.length) {
      const t = el('div');
      t.append(el('b', null, 'Po wstawieniu: '));
      t.append(P.przedzialy(wynik.nowe).map((r) => P.zakres(r) + ' ' + P.krotko(r.s)).join(', '));
      sk.append(t);
    } else {
      sk.textContent = 'Nie wstawię przedziału, dopóki są błędy.';
    }
    $('plan-f-blad').hidden = !wynik.blad.length;
    $('plan-f-blad').textContent = wynik.blad.join(' ');
    $('plan-f-ok').disabled = wynik.blad.length > 0;
    $('plan-f-ok').textContent = f.edit == null ? 'Wstaw przedział' : 'Zastosuj zmianę';
    f.nowe = wynik.nowe;
  }
  function usun(i) {
    const rs = P.przedzialy(szkic[zakl]);
    if (rs.length === 1) return;
    const r = rs[i];
    szkic[zakl] = P.usunPrzedzial(szkic[zakl], i);
    zamknijForme();
    komunikatPlanu('Usunięto ' + P.zakres(r) + ' ' + P.nazwa(r.s) + '. Niezapisane na tablicy.');
    zmiana();
  }

  // ---- rozmowa z tablicą ----
  function przyjmij(o) {
    odpowiedz = o;
    wersja = o.wersja;
    const plan = P.planZOdpowiedzi(o);
    if (plan) {
      const bylBrudny = brudny();
      zapisany = o.wlasny ? plan : null;
      if (!bylBrudny) szkic = P.kopia(zapisany || P.planDomyslny());
    }
  }
  async function pobierz() {
    if (pobieranie || !sparowany) return;
    pobieranie = true;
    try {
      const r = await wyslij('/api/plan');
      if (r.ok) przyjmij(await r.json());
    } catch { /* brak połączenia pokazuje transport pilota */ }
    pobieranie = false;
    rysujWszystko();
  }
  function zmiana() {
    rysujWszystko();
    podglad = null;
    clearTimeout(czekaPodglad);
    if (!brudny()) return;
    czekaPodglad = setTimeout(pobierzPodglad, 400);
  }
  async function pobierzPodglad() {
    const numer = ++numerPodgladu;
    try {
      const r = await wyslij('/api/plan/podglad', 'POST', P.ladunek(szkic));
      if (!r.ok) return;
      const o = await r.json();
      if (numer === numerPodgladu && brudny()) { podglad = o; rysujTeraz(); }
    } catch { /* jw. */ }
  }
  async function zapisz() {
    if (!brudny()) return;
    const domyslny = jestDomyslny(szkic);
    try {
      const r = domyslny ? await wyslij('/api/plan/domyslny', 'POST') : await wyslij('/api/plan', 'POST', P.ladunek(szkic));
      if (r.ok) {
        const o = await r.json();
        zapisany = null;
        przyjmij(o);
        szkic = P.kopia(zapisany || P.planDomyslny());
        zamknijForme();
        komunikatPlanu(domyslny ? 'Przywrócono plan domyślny: same NOTOWANIA całą dobę.' : 'Zapisano na tablicy. Plan działa od następnej minuty.');
      } else if (r.status === 429) {
        komunikatPlanu('Plan zapisano przed chwilą. Spróbuj za 2 sekundy.', true);
      } else {
        let powodu = '';
        try { powodu = (await r.json()).powod || ''; } catch { /* brak treści */ }
        komunikatPlanu('Tablica nie przyjęła planu' + (powodu ? ': ' + powodu : '') + '.', true);
      }
    } catch { komunikatPlanu('Nie udało się połączyć z tablicą. Plan nie jest zapisany.', true); }
    zmiana();
  }
  async function domyslny() {
    if (!czekaDomyslny) {
      czekaDomyslny = true;
      $('plan-domyslny').textContent = 'Na pewno? Skasuje plan własny. Dotknij jeszcze raz';
      setTimeout(() => { czekaDomyslny = false; $('plan-domyslny').textContent = 'Przywróć domyślny'; }, 4000);
      return;
    }
    czekaDomyslny = false;
    $('plan-domyslny').textContent = 'Przywróć domyślny';
    try {
      const r = await wyslij('/api/plan/domyslny', 'POST');
      if (r.ok) {
        zapisany = null;
        przyjmij(await r.json());
        szkic = P.planDomyslny();
        zamknijForme();
        komunikatPlanu('Przywrócono domyślny: same NOTOWANIA całą dobę. Plan własny usunięty z pamięci tablicy.');
      } else {
        komunikatPlanu('Tablica odrzuciła polecenie.', true);
      }
    } catch { komunikatPlanu('Nie udało się połączyć z tablicą.', true); }
    zmiana();
  }

  function start() {
    wypelnijSelecty();
    for (const b of document.querySelectorAll('.zakladki button')) {
      b.addEventListener('click', () => { zakl = b.dataset.tab; zamknijForme(); komunikatPlanu(''); rysujWszystko(); });
    }
    $('plan-dodaj').addEventListener('click', () => otworzForme(null));
    $('plan-f-anuluj').addEventListener('click', zamknijForme);
    $('plan-f-ok').addEventListener('click', () => {
      if (!forma || $('plan-f-ok').disabled) return;
      szkic[zakl] = forma.nowe;
      const n = P.przedzialy(szkic[zakl]).length;
      zamknijForme();
      komunikatPlanu('Plan ma teraz ' + n + ' z ' + P.MAX + ' przedziałów w tej zakładce. Niezapisane na tablicy.');
      zmiana();
    });
    const odczyt = () => {
      forma.a = Number($('plan-od-g').value) * 4 + Number($('plan-od-m').value) / 15;
      forma.b = Number($('plan-do-g').value) * 4 + Number($('plan-do-m').value) / 15;
    };
    for (const id of ['plan-od-g', 'plan-od-m', 'plan-do-g', 'plan-do-m']) $(id).addEventListener('change', () => { odczyt(); rysujForme(); });
    $('plan-f-cala').addEventListener('change', () => { forma.cala = $('plan-f-cala').checked; rysujForme(); });
    $('plan-f-okno').addEventListener('change', () => { forma.okno = $('plan-f-okno').checked; rysujForme(); });
    $('plan-swieta').addEventListener('change', () => { szkic.f5 = $('plan-swieta').checked; zmiana(); });
    $('plan-zapisz').addEventListener('click', zapisz);
    $('plan-cofnij').addEventListener('click', () => { szkic = P.kopia(zapisany || P.planDomyslny()); zamknijForme(); komunikatPlanu('Cofnięto niezapisane zmiany.'); zmiana(); });
    $('plan-domyslny').addEventListener('click', domyslny);
    $('plan-kopiuj').addEventListener('click', () => {
      const z = zakl, do_ = zakl === 'rob' ? 'wek' : 'rob';
      szkic[do_] = szkic[z].map((x) => ({ ...x }));
      komunikatPlanu('Skopiowano plan ' + (z === 'rob' ? 'dni roboczych do weekendu' : 'weekendu do dni roboczych') + '. Niezapisane na tablicy.');
      zmiana();
    });
    for (const b of document.querySelectorAll('[data-wzor]')) {
      b.addEventListener('click', () => { szkic = P.kopia(P.wzor(b.dataset.wzor)); zamknijForme(); komunikatPlanu('Wstawiono wzór do obu zakładek. Niezapisane na tablicy.'); zmiana(); });
    }
    $('plan-sek').addEventListener('toggle', () => { if ($('plan-sek').open) pobierz(); });
    // Co kilka sekund odświeżamy "teraz" i zmiany zrobione z innego telefonu, ale tylko przy otwartej sekcji.
    setInterval(() => {
      if (!$('plan-sek').open || document.hidden || forma) return;
      if (stan && stan.planZmiana !== undefined && stan.planZmiana !== wersja) pobierz();
      else if (!brudny()) pobierz();
    }, 5000);
    rysujWszystko();
  }
  start();
})();
