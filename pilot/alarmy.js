'use strict';
// Alarmy cen (sekcja "Alarmy cen" strony pilota, C6). Układ: docs/makiety/pilot_alarmy_cen.html, opis:
// docs/21_c6_alarmy_cen.md. Alarmy liczy tablica; strona tylko ustawia progi i pokazuje stany.
// Wymaga pilot.js (globalne: $, wyslij, stan, zaplanujStan, sparowany).
const ALARMY_MODEL = (() => {
  // Ta sama kolejność co kAlarmNames w core/alarms.cpp (numer pozycji idzie do tablicy).
  const NAZWY = ['SPX', 'NASDAQ', 'STOXX600', 'NIKKEI', 'KOSPI', 'WIG', 'WIG20', 'MWIG40', 'SWIG80', 'DAX', 'MDAX', 'BTC', 'ETH',
    'EURUSD', 'EURPLN', 'USDPLN', 'GBPPLN', 'ZLOTO', 'SREBRO', 'ROPA'];
  const HISTEREZA = 0.005;
  const FAZY = { nowy: 0, gotowy: 1, poPrzekroczeniu: 2, wywolany: 3, wyciszony: 4 };

  // Pole progu: przecinek jak kropka, spacje pomijane. '' brak progu, null zły zapis.
  function tekstProgu(wejscie) {
    const t = String(wejscie ?? '').replace(/\s/g, '').replace(',', '.');
    if (t === '') return '';
    if (t.length > 15 || !/^(\d+(\.\d*)?|\.\d+)$/.test(t)) return null;
    const x = Number(t);
    return x > 0 && x <= 1e9 ? t : null;
  }

  // Błąd pary progów ('' gdy dobrze).
  function blad(gorny, dolny) {
    const g = tekstProgu(gorny), d = tekstProgu(dolny);
    if (g === null || d === null) return 'Próg to liczba większa od zera (np. 4,25).';
    if (g === '' && d === '') return 'Podaj próg górny albo dolny.';
    if (g !== '' && d !== '' && Number(d) >= Number(g)) return 'Próg dolny musi być niższy od górnego.';
    return '';
  }

  const liczba = (x, miejsca) => (x === null || x === undefined ? 'brak' : Number(x).toFixed(miejsca));

  // Ostrzeżenie przed zapisem: cena już za progiem, więc alarm nie zapali się od razu.
  function ostrzezenie(nazwa, gorny, dolny, cena, miejsca) {
    if (cena === null || cena === undefined) return '';
    const g = tekstProgu(gorny), d = tekstProgu(dolny);
    const czesci = [];
    if (g && Math.fround(cena) >= Math.fround(Number(g))) {
      czesci.push(`${nazwa} jest już powyżej progu: alarm zadziała po spadku poniżej ${liczba(Number(g) * (1 - HISTEREZA), miejsca)} i ponownym przekroczeniu.`);
    }
    if (d && Math.fround(cena) <= Math.fround(Number(d))) {
      czesci.push(`${nazwa} jest już poniżej progu: alarm zadziała po wzroście powyżej ${liczba(Number(d) * (1 + HISTEREZA), miejsca)} i ponownym przekroczeniu.`);
    }
    return czesci.join(' ');
  }

  function stanStrony(faza, od, stara) {
    if (faza === FAZY.wywolany) return `WYWOŁANY od ${od}`;
    if (stara) return 'DANE STARE: wstrzymany';
    if (faza === FAZY.gotowy) return 'GOTOWY';
    if (faza === FAZY.poPrzekroczeniu) return 'PO PRZEKROCZENIU';
    if (faza === FAZY.wyciszony) return 'WYCISZONY do cofnięcia ceny';
    return 'CZEKA NA CENĘ';
  }

  const adres = (n, gorny, dolny, zapisz) => `/api/polecenie?c=alarm&n=${n}&g=${tekstProgu(gorny)}&d=${tekstProgu(dolny)}&zap=${zapisz ? 1 : 0}`;

  // Pozycje, których pola różnią się od zapisu na tablicy (po wartości, nie po zapisie liczby).
  function zmiany(szkic, tablica) {
    const rowne = (a, b) => {
      const t = tekstProgu(a);
      return t === '' ? b === null || b === undefined : b !== null && b !== undefined && Math.fround(Number(t)) === Math.fround(b);
    };
    return [...szkic.keys()].sort((a, b) => a - b).filter((n) => {
      const s = szkic.get(n), p = tablica.find((x) => x.n === n);
      return !p || !rowne(s.g, p.g) || !rowne(s.d, p.d);
    });
  }

  return { NAZWY, FAZY, tekstProgu, blad, ostrzezenie, stanStrony, liczba, adres, zmiany };
})();

(() => {
  if (!document.getElementById('alarmy-sek')) return;
  const M = ALARMY_MODEL;
  let tablica = { p: [], ceny: [] };  // ostatnia odpowiedź GET /api/alarmy
  let wczytane = false;
  const szkic = new Map();            // numer pozycji -> { g, d } (teksty z pól)
  const zmienione = new Set();        // pozycje edytowane na telefonie i niezapisane
  let slad = '';
  let pobieranie = false;

  const element = (znacznik, klasa, tekst) => {
    const e = document.createElement(znacznik);
    if (klasa) e.className = klasa;
    if (tekst !== undefined) e.textContent = tekst;
    return e;
  };
  const przycisk = (klasa, tekst, akcja) => {
    const b = element('button', klasa, tekst);
    b.type = 'button';
    b.addEventListener('click', akcja);
    return b;
  };
  const cenaPozycji = (n) => {
    const c = tablica.ceny[n] || [null, 0, 1, ''];
    return { wartosc: c[0], miejsca: c[1], stara: c[2] === 1, data: c[3] };
  };
  const opisCeny = (c) => (c.wartosc === null ? 'brak ceny' : `${M.liczba(c.wartosc, c.miejsca)}${c.stara && c.data ? ' z ' + c.data : ''}`);

  function wynik(tekst, blad) {
    const e = $('alarmy-wynik');
    e.textContent = tekst;
    e.className = blad ? 'komunikat' : 'dobry';
    e.hidden = !tekst;
  }

  async function polecenie(adres) {
    try {
      const odpowiedz = await wyslij(adres, 'POST');
      if (odpowiedz.ok) return true;
      let powod = '';
      try { powod = (await odpowiedz.json()).powod || ''; } catch { /* odpowiedź bez treści */ }
      wynik('Tablica odrzuciła polecenie' + (powod ? ': ' + powod : '') + '.', true);
    } catch {
      wynik('Brak połączenia z tablicą.', true);
    }
    return false;
  }

  async function pobierz() {
    if (pobieranie || !sparowany) return;
    pobieranie = true;
    try {
      const r = await wyslij('/api/alarmy');
      if (r.ok) {
        tablica = await r.json();
        wczytane = true;
        for (const p of tablica.p) {
          if (!zmienione.has(p.n)) szkic.set(p.n, { g: p.g === null ? '' : String(p.g), d: p.d === null ? '' : String(p.d) });
        }
        for (const n of [...szkic.keys()]) if (!zmienione.has(n) && !tablica.p.some((p) => p.n === n)) szkic.delete(n);
        rysuj();
      }
    } catch {
      wynik('Brak połączenia z tablicą.', true);
    } finally {
      pobieranie = false;
    }
  }

  function kartaProgu(n) {
    const s = szkic.get(n), p = tablica.p.find((x) => x.n === n), c = cenaPozycji(n);
    const li = element('li', 'karta');
    li.append(element('b', '', M.NAZWY[n]), element('span', c.stara ? 'cena stara' : 'cena', ' ' + opisCeny(c)));
    const uwaga = element('p', 'opis');
    const odswiezUwage = () => {
      uwaga.textContent = zmienione.has(n) ? M.ostrzezenie(M.NAZWY[n], s.g, s.d, c.wartosc, c.miejsca) : '';
    };
    for (const [klucz, nazwa, faza, od] of [['g', 'Powyżej ▲', 'sg', 'og'], ['d', 'Poniżej ▼', 'sd', 'od']]) {
      const etykieta = element('label', '', nazwa);
      const pole = element('input');
      pole.inputMode = 'decimal';
      pole.autocomplete = 'off';
      pole.value = s[klucz];
      pole.addEventListener('input', () => { s[klucz] = pole.value; zmienione.add(n); odswiezUwage(); });
      etykieta.append(pole);
      li.append(etykieta);
      if (p && p[klucz] !== null) li.append(element('div', 'znacznik-alarmu', M.stanStrony(p[faza], p[od], c.stara)));
    }
    odswiezUwage();
    li.append(uwaga, przycisk('ostrozny', 'Usuń pozycję', async () => {
      if (p && !(await polecenie(`/api/polecenie?c=alarmusun&n=${n}`))) return;
      szkic.delete(n);
      zmienione.delete(n);
      wynik(p ? `Usunięto progi ${M.NAZWY[n]}.` : '', false);
      if (p) await pobierz(); else rysuj();
    }));
    return li;
  }

  function rysujWywolane() {
    const lista = (stan && stan.alarmy) || [];
    $('alarmy-wywolane').replaceChildren(...lista.map((a) => {
      const p = tablica.p.find((x) => x.n === a.n), c = cenaPozycji(a.n);
      const li = element('li', 'karta alarm');
      const prog = p ? (a.k ? p.g : p.d) : null;
      li.append(element('b', '', `${a.k ? '▲' : '▼'} ${M.NAZWY[a.n] || '?'} ${a.k ? 'powyżej' : 'poniżej'} ${prog === null ? 'progu' : M.liczba(prog, c.miejsca)}`),
        element('div', 'opis', `Cena ${opisCeny(c)}. Wywołany o ${a.od}.${a.st ? ' Dane stare.' : ''}`),
        przycisk('', 'Skasuj alarm', async () => {
          if (await polecenie(`/api/polecenie?c=alarmkasuj&n=${a.n}`)) { wynik('Skasowano alarm.', false); zaplanujStan(); }
        }));
      return li;
    }));
  }

  function rysuj() {
    $('alarmy-progi').replaceChildren(...[...szkic.keys()].sort((a, b) => a - b).map(kartaProgu));
    const wolne = M.NAZWY.map((nazwa, n) => [n, nazwa]).filter(([n]) => !szkic.has(n));
    $('alarmy-nowa').replaceChildren(...wolne.map(([n, nazwa]) => {
      const o = element('option', '', `${nazwa} (${opisCeny(cenaPozycji(n))})`);
      o.value = String(n);
      return o;
    }));
    $('alarmy-dodaj').disabled = !wolne.length;
    $('alarmy-miejsce').textContent = wczytane ? `Progi ma ${tablica.p.length} z ${M.NAZWY.length} pozycji.` : '';
    rysujWywolane();
  }

  async function zapisz() {
    if (!wczytane) { wynik('Najpierw musi odpowiedzieć tablica.', true); return; }
    const lista = M.zmiany(szkic, tablica.p);
    for (const n of lista) {
      const blad = M.blad(szkic.get(n).g, szkic.get(n).d);
      if (blad) { wynik(`${M.NAZWY[n]}: ${blad}`, true); return; }
    }
    if (!lista.length) { wynik('Nic się nie zmieniło.', false); return; }
    for (let i = 0; i < lista.length; i++) {
      const n = lista[i];
      // Zapis do pamięci tablicy raz, przy ostatniej pozycji.
      if (!(await polecenie(M.adres(n, szkic.get(n).g, szkic.get(n).d, i === lista.length - 1)))) return;
    }
    zmienione.clear();
    wynik('Zapisano progi na tablicy.', false);
    await pobierz();
    zaplanujStan();
    setTimeout(pobierz, 1500);  // tablica ocenia nowy próg w najbliższym obiegu: drugi odczyt pokaże stan
  }

  function pokazStan() {
    if (!stan || stan.alarmy === undefined) return;
    $('alarmy-diag').textContent = stan.alarmN
      ? `Alarmy cen: pozycje z progami ${stan.alarmN}, wstrzymane przez stare dane ${stan.alarmW}, wywołane ${stan.alarmy.length}.`
      : 'Alarmy cen: brak progów.';
    const nowy = JSON.stringify([stan.alarmy, stan.alarmN, stan.alarmW]);
    if (nowy === slad) return;
    slad = nowy;
    rysujWywolane();
    if (stan.alarmy.length || $('alarmy-sek').open) pobierz();
  }

  $('alarmy-sek').addEventListener('toggle', () => { if ($('alarmy-sek').open) pobierz(); });
  $('alarmy-dodaj').addEventListener('click', () => {
    if ($('alarmy-nowa').value === '') return;
    const n = Number($('alarmy-nowa').value);
    szkic.set(n, { g: '', d: '' });
    zmienione.add(n);
    rysuj();
  });
  $('alarmy-zapisz').addEventListener('click', zapisz);
  setInterval(() => { if (typeof sparowany !== 'undefined' && sparowany) pokazStan(); }, 1000);
})();
