// Edytor planu doby na stronie pilota (firmware/pilot/plan.js): model doby w kwadransach, przedziały, ładunek
// szesnastkowy (te same bajty co w firmware/logika/plan_zapis.h, sprawdzane też w tests/test_plan_uzytkownika.cpp),
// ograniczenia (12 przedziałów, brak pustego przedziału), przepływ dodaj, zapisz, przywróć domyślny.
// Uruchomienie: node tests/pilot_js/plan.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert');

const pilot = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.js'), 'utf8');
const plan = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/plan.js'), 'utf8');
const html = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/index.html'), 'utf8');
const css = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/pilot.css'), 'utf8');

function fakeElement(tag) {
  const e = {
    tag, children: [], attrs: {}, handlers: {}, hidden: false, textContent: '', className: '', value: '', style: {}, dataset: {}, disabled: false, checked: false,
    append(...kids) { e.children.push(...kids); },
    replaceChildren(...kids) { e.children = kids; },
    setAttribute(k, v) { e.attrs[k] = v; },
    addEventListener(ev, fn) { e.handlers[ev] = fn; },
    click() { if (!e.disabled && e.handlers.click) e.handlers.click(); },
    change() { if (e.handlers.change) e.handlers.change(); },
    querySelector() { return null; },
    getContext() { return new Proxy({}, { get: () => () => {} }); },
  };
  return e;
}

function page(odpowiedzi) {
  const elements = {};
  const wywolania = [];
  const zakladki = ['rob', 'wek'].map((t) => { const b = fakeElement('button'); b.dataset.tab = t; return b; });
  const wzory = ['dom', 'przyklad', 'pelny'].map((t) => { const b = fakeElement('button'); b.dataset.wzor = t; return b; });
  const context = {
    console, setTimeout, clearTimeout, setInterval: () => 0, Intl, Uint8Array,
    ImageData: function () { this.data = new Uint8Array(128 * 64 * 4); },
    localStorage: { getItem: () => null, setItem: () => {} },
    confirm: () => true,
    document: {
      hidden: false,
      getElementById: (id) => (elements[id] = elements[id] || fakeElement('#' + id)),
      createElement: (tag) => fakeElement(tag),
      querySelectorAll: (s) => (s === '.zakladki button' ? zakladki : s === '[data-wzor]' ? wzory : []),
    },
    fetch: async (adres, opcje = {}) => {
      wywolania.push({ adres, metoda: opcje.method || 'GET', body: opcje.body, naglowki: opcje.headers || {} });
      const o = odpowiedzi(adres, opcje);
      if (o === null) return new Promise(() => {});
      return { ok: o.status === undefined || o.status < 300, status: o.status || 200, json: async () => o.json || {}, arrayBuffer: async () => new ArrayBuffer(0) };
    },
  };
  context.window = context;
  vm.createContext(context);
  vm.runInContext(pilot.replace("'use strict';", ''), context);
  vm.runInContext(plan.replace("'use strict';", ''), context);
  return { context, elements, wywolania, zakladki, wzory, run: (kod) => vm.runInContext(kod, context) };
}
const czekaj = () => new Promise((r) => setTimeout(r, 40));
const odpowiedzPlanu = (rob, wek, wlasny = true, wersja = 1) => ({
  wlasny, podglad: false, wersja, swieta: true, rob, wek,
  teraz: { ekran: 0, wiersz: 0, od: 1000, do: 2000 }, zaGodzine: { ekran: 1, wiersz: 10, od: 2000, do: 3000 }, nastepna: null,
});
const DOMYSLNY = [[0, 0, 0]];

(async () => {
  // 1. Model w kwadransach: przedziały, północ, zbijanie sąsiednich o tym samym ekranie.
  const p = page(() => null);
  const P = (kod) => p.run(kod);
  p.context.stan = { wyborDost: Array(18).fill(0), teraz: 1000000 };
  p.run('stan = this.stan');
  assert.strictEqual(P('PLAN.przedzialy(PLAN.wszystkie(0, 0)).length'), 1);
  assert.strictEqual(P('PLAN.przedzialy(PLAN.maluj(PLAN.wszystkie(0, 0), 68, 88, PLAN.komorka(10, 0))).length'), 2);
  // przedział przez północ: 22:00 - 07:00 tworzy jeden przedział, nie dwa
  assert.strictEqual(P('PLAN.przedzialy(PLAN.maluj(PLAN.wszystkie(0, 0), 88, 28, PLAN.komorka(11, 0))).length'), 2);
  assert.strictEqual(P('(() => { const r = PLAN.przedzialy(PLAN.maluj(PLAN.wszystkie(0, 0), 88, 28, PLAN.komorka(11, 0))); return r.find((x) => x.s === 11).dl; })()'), 36);
  // maluj na całą dobę z północy (b = 0) i zbicie po wstawieniu tego samego ekranu obok
  assert.strictEqual(P('PLAN.przedzialy(PLAN.maluj(PLAN.maluj(PLAN.wszystkie(0, 0), 68, 88, PLAN.komorka(10, 0)), 88, 0, PLAN.komorka(10, 0))).length'), 2);

  // 2. Ładunek szesnastkowy: ten sam ciąg dekoduje test C++ (tests/test_plan_uzytkownika.cpp, user_plan_kodek_zapisu).
  const WZOR_HEX = '01010401' + '180001' + '300b00' + '480a00' + '58c800' + '000b00';
  const hex = P(`(() => {
    let r = PLAN.wszystkie(200, 0);
    r = PLAN.maluj(r, 24, 48, PLAN.komorka(0, 1));
    r = PLAN.maluj(r, 48, 72, PLAN.komorka(11, 0));
    r = PLAN.maluj(r, 72, 88, PLAN.komorka(10, 0));
    return PLAN.ladunek({ rob: r, wek: PLAN.wszystkie(11, 0), f5: true });
  })()`);
  assert.strictEqual(hex, WZOR_HEX);
  assert.strictEqual(P('PLAN.ladunek(PLAN.planDomyslny())'), '0101010100000000000000'.slice(0, 8) + '000000' + '000000');
  assert.strictEqual(P('PLAN.ladunek({ rob: PLAN.wszystkie(0, 0), wek: PLAN.wszystkie(0, 0), f5: false })'), '0100010100000000000000'.slice(0, 8) + '000000' + '000000');
  // odczyt z odpowiedzi tablicy daje te same komórki, a zapis daje ten sam ładunek (okrągło)
  const okraglo = P(`(() => {
    const o = { swieta: true, rob: [[24, 0, 1], [48, 11, 0], [72, 10, 0], [88, 200, 0]], wek: [[0, 11, 0]] };
    const plan = PLAN.planZOdpowiedzi(o);
    return PLAN.ladunek(plan);
  })()`);
  assert.strictEqual(okraglo, WZOR_HEX);
  assert.strictEqual(P('PLAN.rozmiarBloba(PLAN.planZOdpowiedzi({ swieta: true, rob: [[24, 0, 1], [48, 11, 0], [72, 10, 0], [88, 200, 0]], wek: [[0, 11, 0]] }))'), 6 + 3 * 5);
  assert.strictEqual(P('PLAN.planZOdpowiedzi({ rob: [], wek: [[0, 0, 0]] })'), null);
  assert.strictEqual(P('PLAN.planZOdpowiedzi({ rob: Array(13).fill([0, 0, 0]), wek: [[0, 0, 0]] })'), null);
  // przedział, który zaczyna się o północy, a kończy przez północ (wpis [0..] i ostatni sięga do początku pierwszego)
  assert.strictEqual(P('PLAN.przedzialy(PLAN.komorkiZWpisow([[28, 0, 0], [88, 11, 0]])).map((r) => r.a + ":" + r.dl).join()'), '28:60,88:36');

  // 3. Formularz: pusty przedział, więcej niż 12, usuwanie.
  assert.ok(P('PLAN.wstaw(PLAN.wszystkie(0, 0), { a: 20, b: 20, cala: false, s: 10, okno: false }).blad.length') > 0);
  assert.strictEqual(P('PLAN.wstaw(PLAN.wszystkie(0, 0), { a: 20, b: 20, cala: true, s: 10, okno: false }).blad.length'), 0);
  const dwanascie = `(() => { let c = PLAN.wszystkie(0, 0); for (let k = 0; k < 12; k++) c = PLAN.maluj(c, k * 8, (k + 1) * 8 % 96, PLAN.komorka(k % 2 ? 11 : 10, 0)); return c; })()`;
  assert.strictEqual(P(`PLAN.przedzialy(${dwanascie}).length`), 12);
  assert.ok(P(`PLAN.wstaw(${dwanascie}, { a: 3, b: 5, cala: false, s: 0, okno: false }).blad.length`) > 0);  // 13. przedział
  assert.strictEqual(P(`PLAN.wstaw(${dwanascie}, { a: 0, b: 8, cala: false, s: 11, okno: false }).blad.length`), 0);  // zlanie nie dodaje przedziału
  assert.strictEqual(P('PLAN.przedzialy(PLAN.usunPrzedzial(PLAN.maluj(PLAN.wszystkie(0, 0), 68, 88, PLAN.komorka(10, 0)), 0)).length'), 1);
  assert.strictEqual(P('PLAN.przedzialy(PLAN.usunPrzedzial(PLAN.wszystkie(0, 0), 0)).length'), 1);  // jedynego nie usuwa
  // okienka mapy tylko przy NOTOWANIACH
  assert.strictEqual(P('PLAN.wstaw(PLAN.wszystkie(0, 0), { a: 4, b: 8, cala: false, s: 10, okno: true }).nowe[4].m'), 0);
  // F8 i Rysowanie niedostępne w planie, Mandelbrot i cykl nocny dostępne
  assert.ok(P('PLAN.powod(14, stan)').includes('tylko na czas'));
  assert.strictEqual(P('PLAN.powod(15, stan)'), '');
  assert.strictEqual(P('PLAN.powod(200, stan)'), '');

  // 4. Strona: sekcja istnieje w index.html, stylach i serwerze, bez styli w atrybutach (CSP style-src 'self').
  for (const id of ['plan-sek', 'plan-lista', 'plan-forma', 'plan-zapisz', 'plan-domyslny', 'plan-teraz', 'plan-os-pas', 'plan-swieta']) assert.ok(html.includes(`id="${id}"`), id);
  assert.ok(html.includes('<script src="/plan.js"></script>'));
  assert.ok(!/ style="/.test(html), 'inline style zablokuje CSP');
  assert.ok(!/innerHTML|setAttribute\('style'/.test(plan), 'plan.js buduje DOM bez innerHTML i atrybutów style');
  for (const klasa of ['.teraz', '.zakladki', '.os-pas', '.przedzial', '.forma', '.glowny', '.pig']) assert.ok(css.includes(klasa), klasa);

  // 5. Przepływ: dodaj przedział, zapisz (POST z ładunkiem), przywróć domyślny.
  const PO_ZAPISIE = odpowiedzPlanu([[68, 10, 0], [88, 0, 0]], [[0, 0, 0]]);
  const q = page((adres, opcje) => {
    if (adres === '/api/plan' && opcje.method === 'POST') return { json: PO_ZAPISIE };
    if (adres === '/api/plan/podglad') return { json: { ...PO_ZAPISIE, podglad: true } };
    if (adres === '/api/plan/domyslny') return { json: odpowiedzPlanu(DOMYSLNY, DOMYSLNY, false, 2) };
    if (adres === '/api/plan') return { json: odpowiedzPlanu(DOMYSLNY, DOMYSLNY, false, 0) };
    return null;  // /api/stan i klatka nie wracają
  });
  q.context.stan = { wyborDost: Array(18).fill(0), teraz: 1000000 };
  q.run('stan = this.stan; sparowany = true');
  const E = q.elements;
  E['plan-dodaj'].click();
  assert.strictEqual(E['plan-forma'].hidden, false);
  assert.strictEqual(E['plan-f-ok'].disabled, false);
  assert.strictEqual(E['plan-zapisz'].disabled, true);  // nic jeszcze nie zmieniono
  E['plan-f-ok'].click();
  assert.strictEqual(E['plan-forma'].hidden, true);
  assert.strictEqual(E['plan-lista'].children.length, 2);
  assert.strictEqual(E['plan-zapisz'].disabled, false);
  assert.strictEqual(E['plan-pig-nowy'].hidden, false);
  E['plan-zapisz'].click();
  await czekaj();
  const zapis = q.wywolania.find((w) => w.adres === '/api/plan' && w.metoda === 'POST');
  assert.ok(zapis, 'zapis planu poszedł POST-em');
  assert.strictEqual(zapis.body, '01010201' + '440a00' + '580000' + '000000');
  assert.strictEqual(zapis.naglowki['X-Pilot'], '1');
  assert.strictEqual(E['plan-pig-rodzaj'].textContent, 'Plan własny');
  assert.strictEqual(E['plan-zapisz'].disabled, true);
  assert.strictEqual(E['plan-wynik'].hidden, false);
  assert.ok(E['plan-teraz'].children.length >= 2, 'teraz i za godzinę z odpowiedzi tablicy');
  // przywrócenie domyślnego: dwa dotknięcia, jedno polecenie POST /api/plan/domyslny
  E['plan-domyslny'].click();
  assert.ok(!q.wywolania.some((w) => w.adres === '/api/plan/domyslny'), 'pierwsze dotknięcie tylko prosi o potwierdzenie');
  E['plan-domyslny'].click();
  await czekaj();
  assert.ok(q.wywolania.some((w) => w.adres === '/api/plan/domyslny' && w.metoda === 'POST'));
  assert.strictEqual(E['plan-pig-rodzaj'].textContent, 'Plan domyślny');
  assert.strictEqual(E['plan-lista'].children.length, 1);

  // 6. Tablica odrzuciła plan (400): komunikat z powodem, szkic zostaje.
  const r = page((adres, opcje) => (adres === '/api/plan' && opcje.method === 'POST' ? { status: 400, json: { blad: 'zly plan', powod: 'zla tresc polecenia' } } : null));
  r.context.stan = { wyborDost: Array(18).fill(0), teraz: 1000000 };
  r.run('stan = this.stan');
  r.elements['plan-dodaj'].click();
  r.elements['plan-f-ok'].click();
  r.elements['plan-zapisz'].click();
  await czekaj();
  assert.ok(r.elements['plan-wynik'].textContent.includes('zla tresc polecenia'));
  assert.strictEqual(r.elements['plan-wynik'].className, 'komunikat');
  assert.strictEqual(r.elements['plan-zapisz'].disabled, false);

  console.log('plan.test.js: OK');
})().catch((e) => { console.error(e); process.exit(1); });
