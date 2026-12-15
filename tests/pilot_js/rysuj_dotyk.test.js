// Rysowanie z telefonu: kreska pod palcem ma byc widac od razu, niezaleznie od sieci (zadanie 2, 11.12.2026).
// Uruchamia prawdziwy kod strony (firmware/pilot/rysuj.js) na udawanym DOM z wirtualnym zegarem i siecia, ktora
// potrafi milczec albo odpowiadac po 40 ms, i symuluje dotyk (Pointer Events oraz zdarzenia dotyku bez nich).
// Uruchomienie: node tests/pilot_js/rysuj_dotyk.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert');

const kod = fs.readFileSync(path.join(__dirname, '../../firmware/pilot/rysuj.js'), 'utf8');
const W = 128, H = 64;

function srodowisko({ pointerEvents, siec }) {
  let teraz = 0;
  const timery = [];
  let idTimera = 0;
  const dodaj = (f, ms, powtarzaj) => { const t = { id: ++idTimera, o: teraz + ms, f, ms, powtarzaj }; timery.push(t); return t.id; };
  const ekran = new Uint8Array(W * H * 4);  // to, co widac na plotnie telefonu (putImageData)
  const zadania = [];                         // zapytania do tablicy: {t, url, metoda, dlugosc}
  const klatki = [];                          // rAF czeka na reczne odpalenie (tak jak przegladarka robi to co 16 ms)

  const noop = () => {};
  const kontekst = new Proxy({}, { get: (c, k) => (k === 'createImageData' ? (w, h) => ({ width: w, height: h, data: new Uint8ClampedArray(w * h * 4) })
    : k === 'putImageData' ? (img, x, y) => {
      for (let j = 0; j < img.height; j++) for (let i = 0; i < img.width; i++) {
        const s = (j * img.width + i) * 4, d = ((y + j) * W + x + i) * 4;
        for (let c2 = 0; c2 < 4; c2++) ekran[d + c2] = img.data[s + c2];
      }
    } : noop), set: () => true });

  const elementy = {};
  function element(id) {
    if (elementy[id]) return elementy[id];
    const obsluga = {};
    const e = {
      id, obsluga, style: {}, dataset: {}, hidden: false, disabled: false, textContent: '', value: '', checked: false, className: '', open: false, options: [],
      clientWidth: 392, clientHeight: 800,
      classList: { add: noop, remove: noop, toggle: noop, contains: () => false },
      addEventListener(typ, f) { (obsluga[typ] = obsluga[typ] || []).push(f); },
      setAttribute: noop, append: noop, replaceChildren: noop, scrollIntoView: noop, closest: () => null, querySelectorAll: () => [],
      getContext: () => kontekst,
      getBoundingClientRect: () => ({ left: 10, top: 100, width: 392, height: 195 }),
    };
    return (elementy[id] = e);
  }
  const document = {
    hidden: false, body: element('body'),
    getElementById: element, createElement: () => element('nowy' + Math.random()), querySelectorAll: () => [], addEventListener: noop,
  };

  const odpowiedz = (url, metoda) => {
    const json = (o) => ({ ok: true, json: async () => o, arrayBuffer: async () => new ArrayBuffer(0), headers: { get: () => null } });
    if (url.includes('/api/plotno')) return { ok: true, json: async () => ({}), arrayBuffer: async () => new Uint8Array(W * H * 3).buffer, headers: { get: () => '0' } };
    if (url.includes('/api/rysunki')) return json({ r: [] });
    return json({ ok: true });
  };
  const fetch = (url, opcje) => {
    zadania.push({ t: teraz, url, metoda: opcje.method, dlugosc: opcje.body ? opcje.body.length : 0 });
    if (siec === 'milczy') return new Promise(() => {});
    return new Promise((res) => dodaj(() => res(odpowiedz(url, opcje.method)), siec, false));
  };

  const ctx = {
    console, Uint8Array, Uint8ClampedArray, Uint32Array, ArrayBuffer, Math, Promise, Number, String, Array, Object, Error, JSON,
    document, fetch, Date: { now: () => teraz },
    WYBOR: [['inne.rysowanie']], stan: {}, tryb: 0, godzina: { format: String }, polecenie: async () => {}, pilotWstrzymany: false,
    crypto: { getRandomValues: (a) => { a[0] = 7; } },
    localStorage: { getItem: () => null, setItem: noop },
    setInterval: (f, ms) => dodaj(f, ms, true), clearInterval: (id) => { const i = timery.findIndex((t) => t.id === id); if (i >= 0) timery.splice(i, 1); },
    setTimeout: (f, ms) => dodaj(f, ms || 0, false), clearTimeout: (id) => { const i = timery.findIndex((t) => t.id === id); if (i >= 0) timery.splice(i, 1); },
    requestAnimationFrame: (f) => { klatki.push(f); },
    innerHeight: 800, innerWidth: 400, scrollTo: noop, addEventListener: noop,
  };
  ctx.$ = (id) => document.getElementById(id);
  ctx.window = ctx;
  if (pointerEvents) ctx.PointerEvent = function PointerEvent() {};
  vm.createContext(ctx);
  vm.runInContext(kod, ctx);

  const api = {
    ekran, zadania,
    // Czas biegnie, timery i sieć odpowiadają, mikrozadania się wykonują.
    async uplyw(ms) {
      const koniec = teraz + ms;
      for (;;) {
        for (let i = 0; i < 20; i++) await Promise.resolve();
        timery.sort((a, b) => a.o - b.o);
        const t = timery.find((x) => x.o <= koniec);
        if (!t) break;
        teraz = Math.max(teraz, t.o);
        if (t.powtarzaj) t.o += t.ms; else timery.splice(timery.indexOf(t), 1);
        t.f();
      }
      teraz = koniec;
      for (let i = 0; i < 20; i++) await Promise.resolve();
    },
    klatka() { const f = klatki.splice(0); for (const g of f) g(); },
    zdarzenie(id, typ, pola) {
      const ev = Object.assign({ type: typ, preventDefault: noop, button: 0, pointerType: 'touch', pointerId: 1, getCoalescedEvents: () => [] }, pola);
      for (const f of element(id).obsluga[typ] || []) f(ev);
    },
    czerwone() { let n = 0; for (let i = 0; i < ekran.length; i += 4) if (ekran[i] === 255 && ekran[i + 1] === 0x2a && ekran[i + 2] === 0x2a) n++; return n; },
    teraz: () => teraz,
  };
  return api;
}

// Palec rysuje poziomo przez plotno: x od 30 do 330 px na scenie przesunietej o (10, 100), y = 140.
const PUNKTY = [];
for (let x = 30; x <= 330; x += 10) PUNKTY.push([10 + x, 100 + 40]);

// 1. Pointer Events, sieci brak (zapytania wiszą): kreska widoczna natychmiast, bez klatki i bez odpowiedzi tablicy.
(async () => {
  const s = srodowisko({ pointerEvents: true, siec: 'milczy' });
  s.zdarzenie('rys-stage', 'pointerdown', { clientX: PUNKTY[0][0], clientY: PUNKTY[0][1] });
  const poPierwszym = s.czerwone();
  assert.ok(poPierwszym > 0, 'pierwszy punkt widac w tym samym zdarzeniu, nie po klatce ani po sieci');
  let poprzednie = poPierwszym;
  for (const [x, y] of PUNKTY.slice(1)) {
    s.zdarzenie('rys-stage', 'pointermove', { clientX: x, clientY: y });
    const teraz = s.czerwone();
    assert.ok(teraz >= poprzednie, 'kreska nigdy sie nie cofa');
    poprzednie = teraz;
  }
  assert.ok(poprzednie > 60, 'dluga kreska: ' + poprzednie + ' diod');
  // Odpowiada diodom pod palcem: skala sceny (392 - 2) / 128, wiec x = 330 px to dioda ok. 108.
  const dioda = Math.floor((PUNKTY[PUNKTY.length - 1][0] - 10 - 1) / ((392 - 2) / W));
  const wiersz = Math.floor((PUNKTY[0][1] - 100 - 1) / ((392 - 2) / W));
  assert.strictEqual(s.ekran[(wiersz * W + dioda) * 4], 255, 'ostatni punkt kreski lezy pod palcem');
  await s.uplyw(500);
  assert.ok(s.czerwone() >= poprzednie, 'sieć milczy, a kreska zostaje na ekranie telefonu');
  s.zdarzenie('rys-stage', 'pointerup', {});
  await s.uplyw(3000);
  assert.ok(s.czerwone() >= poprzednie, 'po puszczeniu palca i nieudanej sieci kreska zostaje');
  console.log('ok    kreska_widoczna_od_razu_bez_sieci (' + poprzednie + ' diod)');
})().then(async () => {
  // 2. Sieć odpowiada po 40 ms: sesja otwiera się w tle, płótno z tablicy (puste) nie zmazuje kresek, paczki lecą co >= 50 ms.
  const s = srodowisko({ pointerEvents: true, siec: 40 });
  s.zdarzenie('rys-stage', 'pointerdown', { clientX: PUNKTY[0][0], clientY: PUNKTY[0][1] });
  const start = s.teraz();
  let pierwszaPaczka = -1, zakres = 0;
  for (const [x, y] of PUNKTY.slice(1)) {
    s.zdarzenie('rys-stage', 'pointermove', { clientX: x, clientY: y });
    await s.uplyw(8);  // palec: punkt co 8 ms
    if (pierwszaPaczka < 0 && s.zadania.some((z) => z.url.includes('/api/rysuj?') && z.metoda === 'POST' && z.dlugosc > 0)) pierwszaPaczka = s.teraz() - start;
    zakres = Math.max(zakres, s.czerwone());
  }
  assert.ok(s.zadania.some((z) => z.url.includes('/api/rysuj/sesja')), 'sesja otwarta w tle przez pierwsze dotkniecie');
  assert.ok(s.czerwone() >= zakres && zakres > 60, 'pusty plotno z tablicy nie zmazalo kresek (odtworzone z kolejki)');
  s.zdarzenie('rys-stage', 'pointerup', {});
  await s.uplyw(1500);
  const paczki = s.zadania.filter((z) => z.url.includes('/api/rysuj?') && z.metoda === 'POST' && z.dlugosc > 0);
  assert.ok(paczki.length >= 3, 'paczki wysylane w tle w kilku porcjach: ' + paczki.length);
  for (let i = 1; i < paczki.length; i++) assert.ok(paczki[i].t - paczki[i - 1].t >= 40, 'odstep miedzy paczkami nie lamie limitu 20/s');
  assert.ok(pierwszaPaczka >= 0 && pierwszaPaczka <= 250, 'pierwsza paczka po otwarciu sesji (3 zapytania po 40 ms): ' + pierwszaPaczka + ' ms');
  assert.ok(s.czerwone() >= zakres, 'po wszystkim kreska nadal jest');
  console.log('ok    kreska_nie_znika_po_otwarciu_sesji_i_paczki_w_tle (pierwsza paczka po ' + pierwszaPaczka + ' ms)');
}).then(async () => {
  // 3. Bez Pointer Events (stare przegladarki): zdarzenia dotyku rysuja tak samo.
  const s = srodowisko({ pointerEvents: false, siec: 'milczy' });
  const t0 = PUNKTY[0];
  s.zdarzenie('rys-stage', 'touchstart', { changedTouches: [{ clientX: t0[0], clientY: t0[1] }] });
  for (const [x, y] of PUNKTY.slice(1, 15)) s.zdarzenie('rys-stage', 'touchmove', { changedTouches: [{ clientX: x, clientY: y }] });
  assert.ok(s.czerwone() > 20, 'dotyk bez Pointer Events rysuje od razu: ' + s.czerwone());
  s.zdarzenie('rys-stage', 'touchend', { changedTouches: [] });
  console.log('ok    dotyk_bez_pointer_events_rysuje_od_razu');
}).then(async () => {
  // 4. Zdarzenia zlaczone (getCoalescedEvents): wszystkie punkty trafiaja na plotno.
  const s = srodowisko({ pointerEvents: true, siec: 'milczy' });
  s.zdarzenie('rys-stage', 'pointerdown', { clientX: PUNKTY[0][0], clientY: PUNKTY[0][1] });
  const zlaczone = PUNKTY.slice(1, 12).map(([x, y]) => ({ clientX: x, clientY: y }));
  s.zdarzenie('rys-stage', 'pointermove', { clientX: zlaczone[zlaczone.length - 1].clientX, clientY: zlaczone[0].clientY, getCoalescedEvents: () => zlaczone });
  const sama = srodowisko({ pointerEvents: true, siec: 'milczy' });
  sama.zdarzenie('rys-stage', 'pointerdown', { clientX: PUNKTY[0][0], clientY: PUNKTY[0][1] });
  sama.zdarzenie('rys-stage', 'pointermove', { clientX: zlaczone[zlaczone.length - 1].clientX, clientY: zlaczone[0].clientY });
  assert.ok(s.czerwone() > 0 && sama.czerwone() > 0);
  console.log('ok    zlaczone_zdarzenia_ruchu');
}).then(() => console.log('rysuj_dotyk: wszystko OK')).catch((e) => { console.error(e); process.exit(1); });
