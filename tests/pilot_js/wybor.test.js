// Sekcja "Ekrany" strony pilota: przełącznik trybu (Na stałe, 15 min, 1 h, 3 h), jedna lista kafli w trzech sekcjach,
// aktywny kafel raz, "WRÓCI TU", niedostępne zwinięte z powodem, F8 tylko na czas, brak starych przycisków,
// sekcje domyślnie zwinięte, brak poleceń z nieaktywnego kafla, komunikat po utracie danych.
// Uruchomienie: node tests/pilot_js/wybor.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert');

const source = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.js'), 'utf8');
const html = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/index.html'), 'utf8');
const css = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.css'), 'utf8');

// Najmniejszy udawany DOM: element z dziećmi, atrybutami i kliknięciem (przycisk disabled nie reaguje, jak w przeglądarce).
function fakeElement(tag) {
  const e = {
    tag, children: [], attrs: {}, handlers: {}, hidden: false, textContent: '', className: '', value: '', style: {}, dataset: {}, disabled: false,
    append(...kids) { e.children.push(...kids); },
    replaceChildren(...kids) { e.children = kids; },
    setAttribute(k, v) { e.attrs[k] = v; },
    addEventListener(ev, fn) { e.handlers[ev] = fn; },
    click() { if (!e.disabled && e.handlers.click) e.handlers.click(); },
    querySelector() { return null; },
    getContext() { return new Proxy({}, { get: () => () => {} }); },
  };
  return e;
}

function page() {
  const elements = {};
  const posts = [];
  const trybButtons = [0, 15, 60, 180].map((t) => { const b = fakeElement('button'); b.dataset.t = String(t); return b; });
  const context = {
    console, setTimeout, clearTimeout, setInterval: () => 0, Intl, Uint8Array,
    ImageData: function () { this.data = new Uint8Array(128 * 64 * 4); },
    localStorage: { getItem: () => null, setItem: () => {} },
    confirm: () => true,
    document: {
      hidden: false,
      getElementById: (id) => (elements[id] = elements[id] || fakeElement('#' + id)),
      createElement: (tag) => fakeElement(tag),
      querySelectorAll: (selektor) => (selektor === '[data-t]' ? trybButtons : []),
    },
    fetch: async (adres, opcje = {}) => {
      if (opcje.method === 'POST') posts.push(adres);
      else return new Promise(() => {});  // odczyty stanu i klatki nie wracają: stan ustawia test
      return { ok: true, status: 200, json: async () => ({}), arrayBuffer: async () => new ArrayBuffer(0) };
    },
  };
  context.window = context;
  vm.createContext(context);
  vm.runInContext(source.replace("'use strict';", ''), context);
  context.zaplanujStan = () => {};
  return { context, elements, posts, trybButtons, run: (code) => vm.runInContext(code, context) };
}

const nazwa = (k) => k.children[0].textContent;
const znacznik = (k) => (k.children.find((c) => c.className === 'z') || {}).textContent;
const sekcje = (p) => p.elements['wybor-sekcje'].children.map((blok) => ({ nazwa: blok.children[0].textContent, kafle: blok.children[1].children }));
const wszystkieKafle = (p) => sekcje(p).flatMap((s) => s.kafle);
const kafelNazwany = (p, n) => wszystkieKafle(p).find((k) => nazwa(k) === n);
const czekaj = () => new Promise((r) => setTimeout(r, 30));

// Stan tablicy: wszystko dostępne poza podanymi kodami (numer wiersza -> ChoiceStatus). 18 wierszy jak w rdzeniu.
function stanZ(kody = {}, reszta = {}) {
  const dost = Array(18).fill(0);
  for (const [i, k] of Object.entries(kody)) dost[Number(i)] = k;
  return { wybor: -1, wyborBrak: 0, wyborBrakWiersz: -1, wyborCzas: -1, wyborCzasDo: 0, wyborDost: dost, reczny: false, pokazDo: 0, teraz: 1000000, ...reszta };
}
function ustaw(p, stan) {
  p.context.stan = stan;
  p.run('stan = this.stan; pokazWybor()');
}
// Stan jak dziś: heat i F8 wyłączone (2), Rysowanie w budowie (1), WIG20, MAG 7 i kalendarz czekają na dane (4).
const JAK_DZIS = { 1: 2, 2: 2, 3: 2, 4: 2, 5: 4, 6: 4, 7: 4, 8: 4, 9: 4, 14: 2, 16: 1, 17: 3 };

(async () => {
  const q = page();
  ustaw(q, stanZ(JAK_DZIS));

  // 1. Jedna lista w trzech sekcjach, tylko dostępne kafle, kolejność jak w makiecie.
  const s = sekcje(q);
  assert.deepStrictEqual(s.map((x) => x.nazwa), ['Rynki', 'Świat i niebo', 'Inne']);
  assert.deepStrictEqual(s[0].kafle.map(nazwa), ['NOTOWANIA']);
  assert.deepStrictEqual(s[1].kafle.map(nazwa), ['MAPA ŚWIATA', 'KSIĘŻYC I NIEBO', 'UKŁAD SŁONECZNY', 'ŚWIĄTECZNY F5']);
  assert.deepStrictEqual(s[2].kafle.map(nazwa), ['MANDELBROT']);
  assert.ok(wszystkieKafle(q).every((k) => k.tag === 'button' && !k.disabled && k.className.startsWith('kafel')));
  const pelny = page();
  ustaw(pelny, stanZ({}));
  assert.deepStrictEqual(sekcje(pelny)[0].kafle.map(nazwa), ['NOTOWANIA', 'WIG20', 'MAG 7', 'HEAT S&P 500', 'HEAT WIG', 'HEAT STOXX 600', 'HEAT KRYPTO',
    'KALENDARZ DZIEŃ', 'KALENDARZ TYDZIEŃ', 'KALENDARZ MIESIĄC']);
  assert.deepStrictEqual(sekcje(pelny)[2].kafle.map(nazwa), ['WARSZAWA, SAMOLOTY', 'MANDELBROT', 'RYSOWANIE', 'NAPIS I ODLICZANIE']);
  assert.strictEqual(wszystkieKafle(pelny).length, 18, 'każdy wiersz tabeli ma kafel dokładnie raz, bez zdublowanego NOTOWANIA');
  assert.ok(!wszystkieKafle(pelny).some((k) => nazwa(k) === 'WZORNIK DIOD'), 'wzornika nie ma na liście ekranów');

  // 2. Aktywny kafel raz: bez wyboru aktywne jest NOTOWANIA (plan doby), napis AKTYWNY.
  assert.deepStrictEqual(wszystkieKafle(q).filter((k) => znacznik(k) === 'AKTYWNY').map(nazwa), ['NOTOWANIA']);
  assert.strictEqual(wszystkieKafle(q).filter((k) => k.attrs['aria-pressed'] === 'true').length, 1);
  assert.ok(kafelNazwany(q, 'NOTOWANIA').className.includes('aktywny'));
  assert.strictEqual(q.elements.plan.className, 'plan', 'bez wyboru "Wróć do planu doby" nie jest wyróżniony');
  // Wybrana Mapa na stałe: aktywna tylko Mapa, plan wyróżniony.
  ustaw(q, stanZ(JAK_DZIS, { wybor: 10 }));
  assert.deepStrictEqual(wszystkieKafle(q).filter((k) => znacznik(k) === 'AKTYWNY').map(nazwa), ['MAPA ŚWIATA']);
  assert.ok(!znacznik(kafelNazwany(q, 'NOTOWANIA')));
  assert.strictEqual(q.elements.plan.className, 'plan wazny');
  assert.strictEqual(q.elements['wybor-baner'].hidden, true);


  // 2a. Jedno źródło: kafel "Ekran", aktywny kafel, baner i napis pod "Wróć do planu doby" zawsze mówią to samo.
  const zgodne = (pp, oczekiwany) => {
    assert.strictEqual(pp.elements['s-ekran'].textContent, oczekiwany, 'kafel Ekran');
    const akt = wszystkieKafle(pp).filter((k) => znacznik(k) === 'AKTYWNY').map(nazwa);
    assert.deepStrictEqual(akt, [oczekiwany], 'aktywny kafel');
    assert.ok(pp.elements['reczny-stan'].textContent.includes(oczekiwany), 'napis pod przyciskiem: ' + pp.elements['reczny-stan'].textContent);
    if (!pp.elements['wybor-baner'].hidden) assert.ok(pp.elements['wybor-baner'].textContent.startsWith('Na tablicy: ' + oczekiwany), 'baner');
  };
  const z = page();
  ustaw(z, stanZ({}, { ekran: 0 })); zgodne(z, 'NOTOWANIA');
  ustaw(z, stanZ({}, { ekran: 2 })); zgodne(z, 'KSIĘŻYC I NIEBO');                       // plan doby pokazuje Księżyc
  ustaw(z, stanZ({}, { wybor: 11, ekran: 0 })); zgodne(z, 'KSIĘŻYC I NIEBO');            // na stałe, nawet gdy ekran jeszcze stary
  ustaw(z, stanZ({}, { wybor: 11, ekran: 2 })); zgodne(z, 'KSIĘŻYC I NIEBO');
  ustaw(z, stanZ({}, { wyborCzas: 15, wyborCzasDo: 1000000 + 3600000, ekran: 0 })); zgodne(z, 'MANDELBROT');  // 1 h
  assert.ok(z.elements['wybor-baner'].textContent.includes('MANDELBROT do '));
  ustaw(z, stanZ({}, { wybor: 10, wyborCzas: 15, wyborCzasDo: 1000000 + 3600000, ekran: 6 })); zgodne(z, 'MANDELBROT');
  assert.ok(z.elements['wybor-baner'].textContent.includes('potem wraca: MAPA ŚWIATA'));
  assert.ok(!z.elements['reczny-stan'].textContent.includes('plan doby'), 'przy wyborze nie ma napisu o planie doby');

  // 3. Niedostępne zwinięte, z powodem w wierszu (F8 ma własny powód), nie są przyciskami.
  assert.strictEqual(q.elements.nied.hidden, false);
  assert.strictEqual(q.elements['nied-sum'].textContent, 'Niedostępne (12)');
  const wiersz = (li) => [li.children[0].textContent, li.children[1].textContent];
  assert.deepStrictEqual(q.elements['nied-lista'].children.map(wiersz), [
    ['HEAT S&P 500', 'wyłączone w ustawieniach'], ['HEAT WIG', 'wyłączone w ustawieniach'],
    ['HEAT STOXX 600', 'wyłączone w ustawieniach'], ['HEAT KRYPTO', 'wyłączone w ustawieniach'],
    ['WIG20', 'czekam na dane z sieci'], ['MAG 7', 'czekam na dane z sieci'],
    ['KALENDARZ DZIEŃ', 'czekam na dane z sieci'], ['KALENDARZ TYDZIEŃ', 'czekam na dane z sieci'], ['KALENDARZ MIESIĄC', 'czekam na dane z sieci'],
    ['WARSZAWA, SAMOLOTY', 'próby F8 wyłączone w ustawieniach'], ['RYSOWANIE', 'w budowie'], ['NAPIS I ODLICZANIE', 'brak napisu i odliczania'],
  ]);
  assert.ok(q.elements['nied-lista'].children.every((li) => li.tag === 'li' && !li.handlers.click), 'wiersze niedostępnych nie są przyciskami');
  assert.ok(/<details id="nied" class="nied" hidden>/.test(html) && !/<details id="nied"[^>]*open/.test(html), 'blok Niedostępne jest domyślnie zwinięty');
  // Powody "brak danych" i "czekam" dla pozostałych kodów.
  ustaw(q, stanZ({ 5: 3, 6: 3 }));
  assert.deepStrictEqual(q.elements['nied-lista'].children.map(wiersz), [['WIG20', 'brak danych'], ['MAG 7', 'brak danych']]);
  // Gdy nic nie jest niedostępne, bloku nie ma.
  ustaw(q, stanZ({}));
  assert.strictEqual(q.elements.nied.hidden, true);
  assert.strictEqual(q.elements['nied-sum'].textContent, 'Niedostępne (0)');

  // 4. Przełącznik trybu: Na stałe domyślnie, polecenie niesie minuty, dotknięcie kafla od razu wysyła.
  assert.ok(/data-t="0" aria-pressed="true">Na stałe/.test(html) && /data-t="15"[^>]*>15 min/.test(html) && /data-t="60"[^>]*>1 h/.test(html) && /data-t="180"[^>]*>3 h/.test(html));
  assert.strictEqual((html.match(/data-t="/g) || []).length, 4, 'cztery przyciski trybu');
  ustaw(q, stanZ(JAK_DZIS));
  kafelNazwany(q, 'MAPA ŚWIATA').click();
  await czekaj();
  assert.deepStrictEqual(q.posts, ['/api/polecenie?c=wybor&v=10&min=0'], 'na stałe: minuty 0');
  q.trybButtons[1].click();  // 15 min
  assert.strictEqual(q.trybButtons[1].attrs['aria-pressed'], 'true');
  assert.strictEqual(q.trybButtons[0].attrs['aria-pressed'], 'false');
  assert.ok(q.elements['tryb-opis'].textContent.includes('15 minut'));
  kafelNazwany(q, 'MANDELBROT').click();
  q.trybButtons[2].click();  // 1 h
  kafelNazwany(q, 'KSIĘŻYC I NIEBO').click();
  q.trybButtons[3].click();  // 3 h
  kafelNazwany(q, 'UKŁAD SŁONECZNY').click();
  await czekaj();
  assert.deepStrictEqual(q.posts.slice(1), ['/api/polecenie?c=wybor&v=15&min=15', '/api/polecenie?c=wybor&v=11&min=60', '/api/polecenie?c=wybor&v=12&min=180']);
  // NOTOWANIA w trybie na czas też niesie minuty (plan na ten czas), a na stałe czyści wybór.
  q.trybButtons[0].click();
  kafelNazwany(q, 'NOTOWANIA').click();
  await czekaj();
  assert.strictEqual(q.posts[q.posts.length - 1], '/api/polecenie?c=wybor&v=0&min=0');

  // 5. Wybór na czas: kafel docelowy AKTYWNY raz, kafel powrotu "WRÓCI TU", baner z godziną i celem powrotu.
  const t = page();
  const doTeraz = Date.UTC(2026, 11, 5, 11, 20);  // 12:20 w Warszawie
  ustaw(t, stanZ(JAK_DZIS, { wybor: 10, wyborCzas: 15, wyborCzasDo: doTeraz + 3600000, teraz: doTeraz }));
  assert.deepStrictEqual(wszystkieKafle(t).filter((k) => znacznik(k) === 'AKTYWNY').map(nazwa), ['MANDELBROT']);
  assert.deepStrictEqual(wszystkieKafle(t).filter((k) => znacznik(k) === 'WRÓCI TU').map(nazwa), ['MAPA ŚWIATA']);
  assert.strictEqual(wszystkieKafle(t).filter((k) => k.attrs['aria-pressed'] === 'true').length, 1);
  assert.strictEqual(t.elements['wybor-baner'].hidden, false);
  assert.strictEqual(t.elements['wybor-baner'].textContent, 'Na tablicy: MANDELBROT do 13:20, potem wraca: MAPA ŚWIATA.');
  assert.strictEqual(t.elements.plan.className, 'plan wazny');
  // Bez wyboru na stałe wraca plan doby, a kafel NOTOWANIA ma "WRÓCI TU".
  ustaw(t, stanZ(JAK_DZIS, { wyborCzas: 11, wyborCzasDo: doTeraz + 900000, teraz: doTeraz }));
  assert.strictEqual(t.elements['wybor-baner'].textContent, 'Na tablicy: KSIĘŻYC I NIEBO do 12:35, potem wraca: plan doby (NOTOWANIA).');
  assert.strictEqual(znacznik(kafelNazwany(t, 'NOTOWANIA')), 'WRÓCI TU');
  assert.strictEqual(znacznik(kafelNazwany(t, 'KSIĘŻYC I NIEBO')), 'AKTYWNY');
  // Czas minął (zegar tablicy za końcem): wraca zwykły widok, bez banera.
  ustaw(t, stanZ(JAK_DZIS, { wyborCzas: 11, wyborCzasDo: doTeraz - 1, teraz: doTeraz }));
  assert.strictEqual(t.elements['wybor-baner'].hidden, true);
  assert.strictEqual(znacznik(kafelNazwany(t, 'NOTOWANIA')), 'AKTYWNY');

  // 6. F8: w trybie Na stałe kafel jest nieaktywny z dopiskiem "tylko na czas" i nic nie wysyła; na czas działa.
  const f = page();
  ustaw(f, stanZ({}));
  const f8 = kafelNazwany(f, 'WARSZAWA, SAMOLOTY');
  assert.strictEqual(znacznik(f8), 'tylko na czas');
  assert.ok(f8.className.includes('tylko-czas') && f8.attrs['aria-disabled'] === 'true');
  f8.click();
  await czekaj();
  assert.deepStrictEqual(f.posts, [], 'F8 na stałe niczego nie wysyła');
  assert.strictEqual(await f.run('wybierz(14)'), false);
  assert.ok(f.elements['wybor-podpowiedz'].textContent.includes('tylko na czas') && f.elements['wybor-podpowiedz'].hidden === false);
  f.trybButtons[2].click();  // 1 h
  assert.strictEqual(f.elements['wybor-podpowiedz'].hidden, true, 'zmiana trybu czyści podpowiedź');
  const f8czas = kafelNazwany(f, 'WARSZAWA, SAMOLOTY');
  assert.ok(!f8czas.className.includes('tylko-czas') && !znacznik(f8czas));
  f8czas.click();
  await czekaj();
  assert.deepStrictEqual(f.posts, ['/api/polecenie?c=wybor&v=14&min=60']);

  // 7. Nieaktywne kafle (dane, ustawienia) nie wysyłają poleceń także przy wywołaniu wprost.
  const n = page();
  ustaw(n, stanZ(JAK_DZIS));
  for (const i of [1, 5, 8, 14, 16]) assert.strictEqual(await n.run(`wybierz(${i})`), false);
  assert.deepStrictEqual(n.posts, []);

  // 8. Brak starych przycisków i sekcji w stronie, zwijane sekcje domyślnie zwinięte, kolejność sekcji jak w makiecie.
  for (const stare of ['Poprzedni', 'Następny', 'Próba F8', 'data-pilot="poprzedni"', 'data-pilot="nastepny"', 'data-pilot="f8"', 'Ekran na czas',
    'id="ekran"', 'id="czas"', 'wybor-grupy', 'wybor-widoki', 'wybor-notowania', 'Wróć do teraz i planu', 'Wróć do NOTOWAŃ']) {
    assert.ok(!html.includes(stare), `strona nie zawiera już: ${stare}`);
  }
  assert.strictEqual((html.match(/Wróć do planu/g) || []).length, 1, 'jedno miejsce "Wróć do planu doby"');
  assert.strictEqual((html.match(/data-pilot="plan"/g) || []).length, 1);
  const zwijane = html.match(/<details class="sekcja"[^>]*>\s*<summary>[^<]*/g).map((x) => x.replace(/<[^>]*>/g, '').trim());
  assert.deepStrictEqual(zwijane, ['Rysowanie', 'Alarmy cen', 'Napis i odliczanie', 'Plan doby', 'Maszyna czasu', 'Notowania: kraj i pasek', 'Pobór prądu i koszt', 'Ustawienia ekranów', 'Dane', 'Aktualizacja programu', 'Diagnostyka']);
  assert.ok(!/<details[^>]*\sopen/.test(html), 'żadna sekcja nie jest domyślnie rozwinięta');
  const kolejnosc = ['id="podglad"', '<h2>Ekrany</h2>', '<summary>Rysowanie', '<summary>Plan doby', '<h2>Jasność</h2>', '<summary>Maszyna czasu', '<summary>Notowania: kraj i pasek', '<summary>Pobór prądu i koszt',
    '<summary>Ustawienia ekranów', '<summary>Dane', '<summary>Aktualizacja programu', '<summary>Diagnostyka'];
  const pozycje = kolejnosc.map((k) => html.indexOf(k));
  assert.ok(pozycje.every((x) => x >= 0) && pozycje.every((x, i) => i === 0 || x > pozycje[i - 1]), 'kolejność sekcji jak w makiecie');
  assert.ok(html.lastIndexOf('Wyloguj wszystkie telefony') > html.indexOf('<summary>Diagnostyka'), 'wylogowanie w Diagnostyce');
  // Test paneli 1 min: istniejące polecenie ekranu z wzornikiem (ekran 4) na minutę, w Diagnostyce.
  const d = page();
  d.elements['test-paneli'].click();
  await czekaj();
  assert.deepStrictEqual(d.posts, ['/api/polecenie?c=ekran&v=4&min=1']);
  assert.ok(html.indexOf('id="test-paneli"') > html.indexOf('<summary>Diagnostyka') && html.includes('Test paneli 1 min'));
  // Ustawienie planszy heat nie pokazuje ekranu (czas ujemny).
  d.elements.heat.value = '2';
  d.elements.heat.handlers.change();
  await czekaj();
  assert.strictEqual(d.posts[1], '/api/polecenie?c=heat&v=2&min=-1');

  // 9. Wygląd: fokus tylko z klawiatury, bez kropkowanej ramki grupy, kafle min. 56 px, inne przyciski min. 44 px.
  assert.ok(css.includes(':focus-visible') && css.includes('button:focus { outline: none; }'));
  assert.ok(!css.includes('.otwarta') && !css.includes('dotted'), 'brak klasy .otwarta i kropkowanej ramki');
  assert.ok(/\.kafel \{[^}]*min-height: 56px/.test(css));
  assert.ok(/input, select, button \{[^}]*min-height: 44px/.test(css));
  assert.ok(/\.tryb button \{[^}]*min-height: 48px/.test(css));
  assert.ok(css.includes('overflow-x: hidden') && css.includes('min-width: 0'), 'nic nie wymaga przewijania w bok');
  assert.ok(html.includes('width=device-width, initial-scale=1'));

  // 10. Utrata danych po wyborze: komunikat z powodem i ekranem; Wróć do planu zawsze jest w stronie.
  const u = page();
  ustaw(u, stanZ(JAK_DZIS, { wyborBrak: 3, wyborBrakWiersz: 4 }));
  assert.strictEqual(u.elements['wybor-utrata'].hidden, false);
  assert.strictEqual(u.elements['wybor-utrata'].textContent, 'Ekran HEAT KRYPTO przestał być dostępny (brak danych). Tablica wróciła do NOTOWAŃ.');
  ustaw(u, stanZ(JAK_DZIS, { wyborBrak: 2, wyborBrakWiersz: 1 }));
  assert.ok(u.elements['wybor-utrata'].textContent.includes('HEAT S&P 500 przestał być dostępny (wyłączone w ustawieniach)'));
  ustaw(u, stanZ(JAK_DZIS));
  assert.strictEqual(u.elements['wybor-utrata'].hidden, true);
  assert.ok(/id="plan" class="plan" data-pilot="plan"/.test(html));

  // 11. Tablica pozycji: KOLEJNOSC obejmuje każdy wiersz raz, a sekcje grup zgadzają się z grupami rdzenia.
  const pokrycie = q.run('KOLEJNOSC.flat().slice().sort((a, b) => a - b).join(",")');
  assert.strictEqual(pokrycie, Array.from({ length: 18 }, (_, i) => i).join(','));
  assert.strictEqual(q.run('WYBOR.length'), 18);
  assert.strictEqual(q.run('KOLEJNOSC.every((lista, nr) => lista.every((i) => SEKCJA_GRUPY[WYBOR[i][1]] === nr))'), true);

  console.log('pilot, sekcja Ekrany: tryb, kafle w sekcjach, aktywny raz, WRÓCI TU, niedostępne z powodem, F8 tylko na czas, sekcje zwinięte, brak starych przycisków');
})().catch((e) => { console.error(e); process.exit(1); });
