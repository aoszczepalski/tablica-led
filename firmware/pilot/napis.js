'use strict';
// Własny napis i odliczania (sekcja "Napis i odliczanie" strony pilota, C5). Układ: docs/makiety/pilot_napis_odliczanie.html,
// opis: docs/20_c5_napis_odliczanie.md. Strona nie rysuje ekranów: podgląd na górze strony idzie z tablicy. Tu jest ta
// sama normalizacja co w rdzeniu (core/text_input.cpp, wspólne wektory tests/vectors/napis_translit.tsv), tylko po to,
// żeby pokazać "Na tablicy: ..." przed zapisem. Tablica i tak sprawdza tekst jeszcze raz.
// Wymaga pilot.js (globalne: $, wyslij, stan, zaplanujStan, godzina, sparowany).
const NAPIS_MODEL = (() => {
  const MAX_NAPIS = 40, MAX_NAZWA = 16, MAX_DNI = 9999, ILE_ODLICZAN = 3;
  const WIERSZ_NAPIS = 17;  // wiersz tabeli wyboru (core/screen_choice.cpp): inne.napis
  const GRUPY = [
    ['A', 'ĄąÀÁÂÃÄÅàáâãäå'],
    ['C', 'ĆćÇçČč'],
    ['D', 'ĐđÐð'],
    ['E', 'ĘęÈÉÊËèéêëĚě'],
    ['L', 'Łł'],
    ['N', 'ŃńÑñŇň'],
    ['O', 'ÒÓÔÕÖØòóôõöø'],
    ['R', 'Řř'],
    ['S', 'ŚśŠš'],
    ['Z', 'ŹźŻżŽž'],
    ['I', 'ÌÍÎÏìíîï'],
    ['U', 'ÙÚÛÜùúûüŮů'],
    ['Y', 'Ýýÿ'],
    ['SS', 'ß'],
    ['AE', 'Ææ'],
    ["'", '‘’“”„'],
    ['-', '–—−'],
    ['...', '…'],
    [' ', ' \t\n\r'],
  ];
  const MAPA = new Map();
  for (const [na, z] of GRUPY) for (const znak of z) MAPA.set(znak, na);
  const DOZWOLONE = /^[A-Z0-9 !$%&'()+,\-./:]$/;

  function normalizuj(wejscie, limit) {
    let wynik = '';
    const pominiete = [];
    let uciety = false;
    const dopisz = (c) => {
      if (uciety) return;
      if (c === ' ') {
        if (wynik === '' || wynik.endsWith(' ') || wynik.length >= limit) return;
      } else if (wynik.length >= limit) {
        uciety = true;
        return;
      }
      wynik += c;
    };
    for (const znak of wejscie) {
      if (uciety) break;
      const na = MAPA.get(znak);
      if (na !== undefined) {
        for (const c of na) dopisz(c);
        continue;
      }
      const duzy = znak >= 'a' && znak <= 'z' ? znak.toUpperCase() : znak;
      if (DOZWOLONE.test(duzy)) dopisz(duzy);
      else if (!pominiete.includes(znak)) pominiete.push(znak);
    }
    return { tekst: wynik.replace(/ +$/, ''), pominiete, uciety };
  }

  // Data dzisiejsza w Warszawie jako liczba dni (do porównania z polem daty "RRRR-MM-DD").
  const formatDaty = new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Warsaw', year: 'numeric', month: '2-digit', day: '2-digit' });
  const dniZTekstu = (t) => {
    const m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(t || '');
    if (!m) return null;
    const ms = Date.UTC(Number(m[1]), Number(m[2]) - 1, Number(m[3]));
    const d = new Date(ms);
    return d.getUTCDate() === Number(m[3]) && d.getUTCMonth() === Number(m[2]) - 1 ? ms / 86400000 : null;
  };
  const dzisDni = (ms) => dniZTekstu(formatDaty.format(ms));

  // Błąd formularza odliczania ('' gdy dobrze).
  function bladOdliczania(nazwa, data, teraz) {
    if (!normalizuj(nazwa, MAX_NAZWA).tekst) return 'Podaj nazwę (litery i cyfry).';
    const cel = dniZTekstu(data);
    if (cel === null) return 'Wybierz datę.';
    const zostalo = cel - dzisDni(teraz);
    if (zostalo < 0) return 'Ta data już minęła.';
    if (zostalo > MAX_DNI) return 'Data jest dalej niż 9999 dni.';
    return '';
  }

  const adresNapisu = (tekst, kolor) => `/api/polecenie?c=napis&kol=${kolor}&t=${encodeURIComponent(tekst)}`;
  const adresOdliczania = (n, nazwa, data, kolor, pasek) =>
    `/api/polecenie?c=odlicz&n=${n}&d=${data.replaceAll('-', '')}&kol=${kolor}&pasek=${pasek ? 1 : 0}&t=${encodeURIComponent(nazwa)}`;
  // Pierwsze wolne miejsce na odliczanie (-1: wszystkie zajęte).
  const wolneMiejsce = (odl) => [0, 1, 2].find((n) => !(odl || []).some((o) => o.n === n)) ?? -1;

  return { MAX_NAPIS, MAX_NAZWA, ILE_ODLICZAN, WIERSZ_NAPIS, normalizuj, bladOdliczania, adresNapisu, adresOdliczania, wolneMiejsce };
})();

(() => {
  if (!document.getElementById('napis-sek')) return;
  const M = NAPIS_MODEL;
  let kolor = 0;
  let polaWypelnione = false;
  let slad = '';

  const kolorNazwy = ['bursztyn', 'biały', 'błękit', 'żółty'];
  const element = (znacznik, klasa, tekst) => {
    const e = document.createElement(znacznik);
    if (klasa) e.className = klasa;
    if (tekst !== undefined) e.textContent = tekst;
    return e;
  };

  function wynik(tekst, blad) {
    const e = $('napis-wynik');
    e.textContent = tekst;
    e.className = blad ? 'komunikat' : 'dobry';
    e.hidden = !tekst;
  }

  async function wyslijPolecenie(adres, udalo) {
    try {
      const odpowiedz = await wyslij(adres, 'POST');
      if (!odpowiedz.ok) {
        let powod = '';
        try { powod = (await odpowiedz.json()).powod || ''; } catch { /* odpowiedź bez treści */ }
        wynik('Tablica odrzuciła polecenie' + (powod ? ': ' + powod : '') + '.', true);
        return false;
      }
      wynik(udalo, false);
      zaplanujStan();
      return true;
    } catch {
      wynik('Brak połączenia z tablicą.', true);
      return false;
    }
  }

  function podgladNapisu() {
    const r = M.normalizuj($('napis-tekst').value, M.MAX_NAPIS);
    const czesci = [r.tekst ? 'Na tablicy: ' + r.tekst : 'Na tablicy: (pusto)', `${r.tekst.length} z ${M.MAX_NAPIS} znaków.`];
    if (r.pominiete.length) czesci.push('Tych znaków tablica nie ma i je pomijam: ' + r.pominiete.join(' '));
    if (r.uciety) czesci.push('Za długo: tablica pokaże pierwsze 40 znaków.');
    $('napis-podglad').textContent = czesci.join(' ');
    return r.tekst;
  }

  function ustawKolor(n) {
    kolor = n;
    for (const b of document.querySelectorAll('[data-nk]')) b.setAttribute('aria-pressed', String(Number(b.dataset.nk) === n));
  }

  function pokazStan() {
    if (!stan || stan.napis === undefined) return;
    if (!polaWypelnione) {  // pierwszy stan: pole pokazuje to, co jest zapisane na tablicy
      polaWypelnione = true;
      if (!$('napis-tekst').value) $('napis-tekst').value = stan.napis;
      ustawKolor(stan.napisKol || 0);
      podgladNapisu();
    }
    const nowy = JSON.stringify([stan.napis, stan.napisKol, stan.napisPasek, stan.odl]);
    if (nowy === slad) return;
    slad = nowy;
    $('napis-stan').textContent = !stan.napis ? 'Na tablicy nie ma zapisanego napisu.'
      : `Zapisany napis: ${stan.napis} (${kolorNazwy[stan.napisKol] || kolorNazwy[0]}).`
        + (stan.napisPasek > 0 ? ` Jest na pasku do ${godzina.format(stan.napisPasek)}.` : '');
    for (const b of document.querySelectorAll('[data-npas]')) b.disabled = !stan.napis;
    $('napis-zdejmij').hidden = !(stan.napisPasek > 0);
    const odl = stan.odl || [];
    $('odl-lista').replaceChildren(...odl.map((o) => {
      const li = element('li', 'karta');
      const d = String(o.d);
      const kiedy = o.dni === 0 ? 'DZIŚ' : o.dni === 1 ? '1 dzień' : `${o.dni} dni`;
      li.append(element('b', '', o.t), element('div', 'opis',
        `${kiedy}, ${d.slice(6)}.${d.slice(4, 6)}.${d.slice(0, 4)}, ${kolorNazwy[o.k] || ''}${o.p ? ', także w pasku' : ''}`));
      const usun = element('button', 'ostrozny', 'Usuń');
      usun.type = 'button';
      usun.addEventListener('click', () => { wyslijPolecenie(`/api/polecenie?c=odliczkasuj&n=${o.n}`, 'Usunięto odliczanie.'); });
      li.append(usun);
      return li;
    }));
    $('odl-dodaj').disabled = M.wolneMiejsce(odl) < 0;
    $('odl-opis').textContent = M.wolneMiejsce(odl) < 0 ? 'Wszystkie trzy miejsca zajęte: usuń jedno.' : `Zajęte: ${odl.length} z ${M.ILE_ODLICZAN}.`;
  }

  $('napis-tekst').addEventListener('input', podgladNapisu);
  for (const b of document.querySelectorAll('[data-nk]')) b.addEventListener('click', () => ustawKolor(Number(b.dataset.nk)));
  $('napis-zapisz').addEventListener('click', () => {
    const tekst = podgladNapisu();
    if (!tekst) { wynik('Wpisz napis (litery i cyfry).', true); return; }
    wyslijPolecenie(M.adresNapisu(tekst, kolor), 'Zapisano napis na tablicy.');
  });
  $('napis-usun').addEventListener('click', () => {
    wyslijPolecenie('/api/polecenie?c=napiskasuj', 'Usunięto napis.').then((ok) => {
      if (ok) { $('napis-tekst').value = ''; podgladNapisu(); }
    });
  });
  for (const b of document.querySelectorAll('[data-npas]')) {
    b.addEventListener('click', () => { wyslijPolecenie(`/api/polecenie?c=napispasek&min=${b.dataset.npas}`, 'Napis jest na pasku Notowań.'); });
  }
  $('napis-zdejmij').addEventListener('click', () => { wyslijPolecenie('/api/polecenie?c=napispasek&min=0', 'Pasek Notowań wrócił.'); });
  for (const b of document.querySelectorAll('[data-nekran]')) {
    b.addEventListener('click', () => {
      wyslijPolecenie(`/api/polecenie?c=wybor&v=${M.WIERSZ_NAPIS}&min=${b.dataset.nekran}`, 'Pełny ekran napisu i odliczań jest na tablicy.');
    });
  }
  $('odl-dodaj').addEventListener('click', () => {
    const nazwa = $('odl-nazwa').value, data = $('odl-data').value;
    const blad = M.bladOdliczania(nazwa, data, stan && stan.teraz > 0 ? stan.teraz : Date.now());
    if (blad) { wynik(blad, true); return; }
    const miejsce = M.wolneMiejsce(stan && stan.odl);
    if (miejsce < 0) { wynik('Wszystkie trzy miejsca zajęte.', true); return; }
    const adres = M.adresOdliczania(miejsce, M.normalizuj(nazwa, M.MAX_NAZWA).tekst, data, Number($('odl-kolor').value), $('odl-pasek').checked);
    wyslijPolecenie(adres, 'Zapisano odliczanie na tablicy.').then((ok) => { if (ok) $('odl-nazwa').value = ''; });
  });
  $('odl-nazwa').addEventListener('input', () => {
    const r = M.normalizuj($('odl-nazwa').value, M.MAX_NAZWA);
    $('odl-podglad').textContent = r.tekst ? 'Na tablicy: ' + r.tekst : '';
  });
  ustawKolor(0);
  setInterval(() => { if (typeof sparowany !== 'undefined' && sparowany) pokazStan(); }, 1000);
})();
