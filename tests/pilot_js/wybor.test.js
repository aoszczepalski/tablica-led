// Sekcja "Ekrany" strony pilota: grupy i widoki, aktywny przycisk, nieaktywne przyciski z powodem,
// brak poleceń z nieaktywnego przycisku, "Wróć do NOTOWAŃ", komunikat po utracie danych.
// Uruchomienie: node tests/pilot_js/wybor.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert');

const source = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.js'), 'utf8');

// Najmniejszy udawany DOM: przycisk z dziećmi, atrybutami i kliknięciem (nieaktywny przycisk nie reaguje, jak w przeglądarce).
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
  const context = {
    console, setTimeout, clearTimeout, setInterval: () => 0, Intl, Uint8Array,
    ImageData: function () { this.data = new Uint8Array(128 * 64 * 4); },
    localStorage: { getItem: () => null, setItem: () => {} },
    confirm: () => true,
    document: {
      hidden: false,
      getElementById: (id) => (elements[id] = elements[id] || fakeElement('#' + id)),
      createElement: (tag) => fakeElement(tag),
      querySelectorAll: () => [],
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
  return { context, elements, posts, run: (code) => vm.runInContext(code, context) };
}

const nazwy = (e) => e.children[0].textContent;
const znacznik = (e) => e.children.some((k) => k.className === 'znacznik' && k.textContent === 'AKTYWNY');
const powod = (e) => (e.children.find((k) => k.className === 'powod') || {}).textContent;

(async () => {
  // Heat włączony, dane są dla S&P 500 i WIG, wybrany WIG; STOXX i KRYPTO bez danych; reszta niezaprogramowana.
  const p = page();
  const stan = { wybor: 2, wyborBrak: 0, wyborBrakWiersz: -1, wyborDost: [0, 0, 0, 3, 3, 1, 1, 1, 1, 1], reczny: false, pokazDo: 0, teraz: 1 };
  p.context.stan = stan;
  p.run('stan = this.stan; pokazWybor()');

  const grupy = p.elements['wybor-grupy'].children;
  assert.deepStrictEqual(grupy.map(nazwy), ['NOTOWANIA', 'HEAT MAPY', 'OMOWIENIA', 'KALENDARZ']);
  assert.ok(znacznik(grupy[1]) && !znacznik(grupy[0]), 'aktywna grupa ma znacznik tekstowy AKTYWNY');
  assert.ok(grupy[1].className.includes('aktywny') && grupy[1].attrs['aria-pressed'] === 'true', 'aktywna grupa ma klasę z grubą ramką');
  assert.ok(grupy.every((g) => !g.disabled), 'przyciski grup są zawsze aktywne');

  let widoki = p.elements['wybor-widoki'].children;
  assert.deepStrictEqual(widoki.map(nazwy), ['S&P 500', 'WIG', 'STOXX 600', 'KRYPTO']);
  assert.deepStrictEqual(widoki.map((w) => w.disabled), [false, false, true, true]);
  assert.deepStrictEqual(widoki.map(znacznik), [false, true, false, false]);
  assert.ok(widoki[1].className.includes('aktywny'));
  assert.strictEqual(powod(widoki[2]), 'brak danych');
  assert.ok(widoki[2].className.includes('nieaktywny') && widoki[2].attrs['aria-disabled'] === 'true');
  assert.strictEqual(p.elements['wybor-opis'].textContent, 'Na tablicy: HEAT MAPY / WIG. Zostaje do zmiany.');

  // Nieaktywny przycisk niczego nie wysyła, aktywny wysyła numer wiersza.
  widoki[2].click();
  widoki[3].click();
  await new Promise((r) => setTimeout(r, 30));
  assert.deepStrictEqual(p.posts, [], 'nieaktywne przyciski nie wysyłają poleceń');
  assert.strictEqual(await p.run('wybierz(3)'), false, 'wywołanie wprost też nic nie wysyła');
  assert.strictEqual(await p.run('wybierz(8)'), false);
  widoki[0].click();
  await new Promise((r) => setTimeout(r, 30));
  assert.deepStrictEqual(p.posts, ['/api/polecenie?c=wybor&v=1&min=0']);

  // Otwarcie grupy bez wyboru: widoki OMOWIENIA, oba nieaktywne z powodem; nic nie jest wysyłane.
  grupy[2].click();
  widoki = p.elements['wybor-widoki'].children;
  assert.deepStrictEqual(widoki.map(nazwy), ['WIG20', 'MAG 7']);
  assert.ok(widoki.every((w) => w.disabled && powod(w) === 'ekran jeszcze nie zaprogramowany'));
  p.run(`otwartaGrupa = 3; pokazWybor()`);
  widoki = p.elements['wybor-widoki'].children;
  assert.deepStrictEqual(widoki.map(nazwy), ['DZIEŃ', 'TYDZIEŃ', 'MIESIĄC']);
  assert.ok(widoki.every((w) => w.disabled && powod(w) === 'ekran jeszcze nie zaprogramowany'));
  widoki.forEach((w) => w.click());
  await new Promise((r) => setTimeout(r, 30));
  assert.strictEqual(p.posts.length, 1, 'niezaprogramowane widoki nie wysłały nic');
  assert.strictEqual(p.elements['wybor-opis'].textContent.includes('HEAT MAPY / WIG'), true, 'wybór na tablicy się nie zmienił');

  // Powody dla wyłączonego heat i oczekiwania na dane.
  p.run(`stan = { wybor: 0, wyborBrak: 0, wyborBrakWiersz: -1, wyborDost: [0, 2, 2, 2, 2, 1, 1, 1, 1, 1] }; otwartaGrupa = 1; pokazWybor()`);
  widoki = p.elements['wybor-widoki'].children;
  assert.ok(widoki.every((w) => w.disabled && powod(w) === 'wyłączone w ustawieniach'));
  p.run(`stan = { wybor: 0, wyborBrak: 0, wyborBrakWiersz: -1, wyborDost: [0, 4, 4, 4, 4, 1, 1, 1, 1, 1] }; pokazWybor()`);
  assert.ok(p.elements['wybor-widoki'].children.every((w) => w.disabled && powod(w) === 'czekam na dane z sieci'));
  const grupyBez = p.elements['wybor-grupy'].children;
  assert.ok(znacznik(grupyBez[0]), 'bez wyboru aktywne jest NOTOWANIA');
  assert.strictEqual(p.elements['wybor-opis'].textContent, 'Na tablicy: NOTOWANIA (plan doby).');

  // "Wróć do NOTOWAŃ" zawsze działa, także bez stanu z tablicy i gdy wszystkie dane zniknęły.
  const p2 = page();
  p2.elements['wybor-notowania'].click();
  await new Promise((r) => setTimeout(r, 30));
  assert.deepStrictEqual(p2.posts, ['/api/polecenie?c=wybor&v=0&min=0']);

  // Utrata danych po wyborze: komunikat z powodem i widokiem.
  const p3 = page();
  p3.run(`stan = { wybor: -1, wyborBrak: 3, wyborBrakWiersz: 4, wyborDost: [0, 3, 3, 3, 3, 1, 1, 1, 1, 1] }; pokazWybor()`);
  assert.strictEqual(p3.elements['wybor-utrata'].hidden, false);
  assert.strictEqual(p3.elements['wybor-utrata'].textContent, 'Ekran HEAT MAPY: KRYPTO przestał być dostępny (brak danych). Tablica wróciła do NOTOWAŃ.');
  p3.run(`stan = { wybor: -1, wyborBrak: 2, wyborBrakWiersz: 1, wyborDost: [0, 2, 2, 2, 2, 1, 1, 1, 1, 1] }; pokazWybor()`);
  assert.ok(p3.elements['wybor-utrata'].textContent.includes('S&P 500 przestał być dostępny (wyłączone w ustawieniach)'));
  p3.run(`stan = { wybor: -1, wyborBrak: 0, wyborBrakWiersz: -1, wyborDost: [0, 0, 0, 0, 0, 1, 1, 1, 1, 1] }; pokazWybor()`);
  assert.strictEqual(p3.elements['wybor-utrata'].hidden, true);

  console.log('pilot, sekcja Ekrany: grupy, widoki, aktywny przycisk, nieaktywne z powodem, powrót do NOTOWAŃ, utrata danych');
})().catch((e) => { console.error(e); process.exit(1); });
