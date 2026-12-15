// "Test po wgraniu": przebieg na udawanym zegarze (tempo, cisza bez zapytań, czas), progi oceny, przerwania i restart,
// wynik bez sekretów, wstrzymanie reszty strony i kopiowanie bez navigator.clipboard.
// Uruchomienie: node tests/pilot_js/samotest.test.js
'use strict';
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const korzen = path.join(__dirname, '..', '..');
const czytaj = (p) => fs.readFileSync(path.join(korzen, p), 'utf8').replace(/\r\n/g, '\n');
const kod = czytaj('firmware/pilot/samotest.js');
const pilot = czytaj('firmware/pilot/pilot.js');
const serwer = ['pilot_stan.h', 'pilot_trasy.cpp', 'pilot_serwer.cpp'].map((p) => czytaj('firmware/src/tablica/' + p)).join('\n');

const sam = { document: { getElementById: () => null } };
vm.createContext(sam);
vm.runInContext(kod, sam);
const M = vm.runInContext('SAMOTEST_MODEL', sam);

// ---------- tempo i czasy zgodne z kodem ----------
const odstep = Number(/const ODSTEP_STANU_MS = (\d+);/.exec(pilot)[1]);
assert.match(pilot, /setInterval\(odswiezStan, ODSTEP_STANU_MS\)/, 'test pyta w tempie normalnego odświeżania');
const P = M.parametry(odstep);
assert.equal(P.zapytan, 500);
assert.equal(P.ciszaMs, Number(/constexpr uint32_t kSettleMs = (\d+);/.exec(serwer)[1]), 'cisza jak w pomiarze serwera');
assert.equal(P.progB, 1024);
assert.equal(M.przewidywanyMs(P), 2 * 130000 + 500 * odstep + 4 * odstep);
assert.equal(M.trwanie(M.przewidywanyMs(P)), '29 min 32 s');

// ---------- przebieg na udawanym zegarze ----------
function swiat(zmiany = {}) {
  const x = { t: 1000000, log: [], zapytania: 0, stany: 0, probki: 0, bootS: 5000, start: 77, sygnal: { powod: '' }, ...zmiany };
  const od = x.t;
  const uptime = () => x.bootS + Math.floor((x.t - od) / 1000);
  x.io = {
    teraz: () => x.t,
    spij: async (ms) => { x.t += ms; if (x.poSpaniu) x.poSpaniu(x, ms); },
    probka: async () => {
      x.probki++;
      x.log.push(['probka', x.t]);
      if (x.blad && x.blad(x, 'probka')) throw new TypeError('sieć');
      x.zapytania++;
      return {
        wolna: x.wolna ? x.wolna(x) : 90000, blok: x.blok ? x.blok(x) : 40000, minimum: 30000, buforPoj: 20480, buforZmian: 0,
        buforSzczyt: 15000, buforZbudowano: x.stany, gniazda: 1, gniazdaMax: 3, zamkKlient: 4, zamkSerwer: 2, zamkInne: 0,
        zapytania: x.zapytania, odStartuS: uptime(), start: x.start, wersja: 'abc1234', restart: 'wlaczenie zasilania', sym: x.sym || 0,
        // Pola, których wynik nie może przepisać, nawet gdyby się tu znalazły.
        ip: '192.168.1.50', pin: '482100', token: 'deadbeefcafe', wifiSiec1: 'MojaSiec',
      };
    },
    stan: async () => {
      x.log.push(['stan', x.t]);
      if (x.blad && x.blad(x, 'stan')) throw new TypeError('sieć');
      x.zapytania++;
      x.stany++;
      return { odStartuS: uptime() };
    },
    postep: () => {},
  };
  return x;
}
const uruchom = async (zmiany) => {
  const x = swiat(zmiany);
  const w = await M.przebieg(M.parametry(odstep), x.io, x.sygnal);
  return { x, w, o: M.ocen(w) };
};

(async () => {
  let { x, w, o } = await uruchom();
  assert.ok(o.zaliczony, o.powody.join(' '));
  assert.equal(x.stany, 500);
  assert.equal(x.probki, 1 + 3 + 3);
  assert.equal(w.czasMs, M.przewidywanyMs(P), 'pokazany czas to faktyczny przebieg');
  assert.equal(w.obce, 0);
  const stany = x.log.filter((l) => l[0] === 'stan').map((l) => l[1]);
  assert.ok(stany.slice(1).every((t, i) => t - stany[i] === odstep), 'zapytania nie częściej niż normalne odświeżanie');
  // Cisza: między rozpoznaniem a pierwszym pomiarem i między ostatnim zapytaniem a drugim pomiarem nic nie idzie.
  assert.equal(x.log[1][1] - x.log[0][1], 130000);
  const ostatni = x.log.map((l) => l[0]).lastIndexOf('stan');
  assert.equal(x.log[ostatni + 1][0], 'probka');
  assert.equal(x.log[ostatni + 1][1] - x.log[ostatni][1], 130000);

  // ---------- progi ----------
  const po = (pole, delta) => ({ [pole]: (s) => (pole === 'wolna' ? 90000 : 40000) + (s.stany >= 500 ? delta : 0) });
  for (const [delta, zalicza] of [[-1024, true], [-1025, false], [1024, true], [1025, false]]) {
    ({ o } = await uruchom(po('wolna', delta)));
    assert.equal(o.zaliczony, zalicza, 'netto ' + delta);
    assert.equal(o.netto, delta);
  }
  ({ o } = await uruchom(po('blok', -1)));
  assert.ok(!o.zaliczony && /blok zmalał/.test(o.powody.join(' ')));
  ({ o } = await uruchom(po('blok', 4000)));
  assert.ok(o.zaliczony, 'większy blok to nie błąd');
  // Chwilowy dołek w jednej z trzech próbek (trwające pobieranie danych) nie udaje ubytku.
  ({ o } = await uruchom({ wolna: (s) => (s.probki === 5 ? 70000 : 90000) }));
  assert.ok(o.zaliczony);

  // ---------- restart, anulowanie, uśpienie, brak łączności: nigdy ZALICZONY ----------
  ({ x, w, o } = await uruchom({ poSpaniu: (s) => { if (s.stany === 100 && !s.byl) { s.byl = 1; s.bootS = -100000; } } }));
  assert.ok(!o.zaliczony && w.restart && /uruchomiła się ponownie/.test(o.powody[0]));
  assert.equal(x.stany, 101, 'po restarcie test od razu kończy');
  ({ w, o } = await uruchom({ poSpaniu: (s) => { if (s.stany === 500) s.start = 78; } }));  // dłuższy czas od startu, inny numer
  assert.ok(!o.zaliczony && w.restart);

  ({ x, w, o } = await uruchom({ poSpaniu: (s) => { if (s.stany === 10) s.sygnal.powod = 'anulowany przyciskiem'; } }));
  assert.ok(!o.zaliczony && /anulowany/.test(o.powody[0]) && x.stany === 10 && w.po === null);
  // Anulowanie w ostatniej ciszy, gdy pamięć jest w porządku.
  ({ o } = await uruchom({ poSpaniu: (s) => { if (s.stany === 500) s.sygnal.powod = 'strona zniknęła z ekranu'; } }));
  assert.ok(!o.zaliczony);
  ({ o } = await uruchom({ poSpaniu: (s) => { if (s.stany === 200 && !s.byl) { s.byl = 1; s.t += 40000; } } }));
  assert.ok(!o.zaliczony && /uśpił/.test(o.powody[0]));
  ({ o } = await uruchom({ blad: (s) => s.stany >= 50 }));
  assert.ok(!o.zaliczony && /brak łączności/.test(o.powody[0]));
  ({ w, o } = await uruchom({ blad: (s, co) => co === 'stan' && s.log.length % 50 === 0 }));
  assert.ok(o.zaliczony && w.udane === 500 && w.nieudane > 0 && /Nieudane/.test(o.uwagi.join(' ')));
  // Inny telefon w trakcie: uwaga w wyniku.
  ({ o } = await uruchom({ poSpaniu: (s) => { if (s.stany === 300 && !s.byl) { s.byl = 1; s.zapytania += 40; } } }));
  assert.ok(/spoza testu/.test(o.uwagi.join(' ')));

  // ---------- tekst wyniku ----------
  ({ w, o } = await uruchom());
  const tekst = M.tekst(w, o, '7.12.2026, 21:00:00');
  assert.match(tekst, /^TEST PO WGRANIU: ZALICZONY\n/);
  for (const czesc of ['Wersja programu: abc1234', 'Od startu tablicy:', 'Wolna pamięć wewnętrzna: przed 90000 B, po 90000 B',
    'Netto po ciszy: 0 B', 'Największy wolny blok: przed 40000 B', 'Bufor stanu', 'Gniazda otwarte', 'Zamknięcia przez telefon',
    'cisza przed i po: 130 s', '500 z 500']) assert.ok(tekst.includes(czesc), czesc);
  for (const sekret of ['192.168', '482100', 'deadbeef', 'MojaSiec']) assert.ok(!tekst.includes(sekret), sekret);
  assert.ok(!tekst.includes('SYMULACJA'));
  assert.ok(!/—|--/.test(kod + tekst), 'bez pauz i podwójnych myślników');

  // ---------- symulator: szybko i wyraźnie opisany ----------
  ({ w, o } = await uruchom({ sym: 1 }));
  assert.ok(w.sym && w.czasMs < 30000);
  assert.match(M.tekst(w, o, 'x'), /SYMULACJA: to nie jest pomiar tablicy/);

  await strona();
  console.log(`test po wgraniu: 500 zapytań co ${odstep / 1000} s, ${M.trwanie(M.przewidywanyMs(P))}, progi, przerwania i wynik bez sekretów`);
})().catch((e) => { console.error(e); process.exit(1); });

// ---------- strona: pilot.js i samotest.js razem ----------
async function strona() {
  const elementy = {};
  const element = () => new Proxy({ hidden: false, textContent: '', value: '', className: '', style: {}, dataset: {}, handlers: {},
    addEventListener(n, f) { this.handlers[n] = f; } }, {
    get(t, k) { return k in t ? t[k] : () => {}; },
    set(t, k, v) { t[k] = v; return true; },
  });
  const $ = (id) => (elementy[id] ||= element());
  const wyslane = [];
  const naStronie = {};
  const kopie = [];
  let t = 0;
  let poZapytaniu = null;
  const context = {
    console, clearTimeout: () => {}, setInterval: () => 0, Intl, Uint8Array,
    setTimeout: (f, ms) => { t += ms || 0; setImmediate(f); return 1; },
    Date: class extends Date { static now() { return t; } },
    performance: { now: () => t }, navigator: {},  // jak iPhone po http: bez clipboard
    localStorage: { getItem: () => null, setItem: () => {} }, confirm: () => true,
    document: {
      hidden: false, getElementById: $, querySelectorAll: () => [], createElement: element,
      addEventListener: (n, f) => { naStronie[n] = f; },
      execCommand: (co) => { kopie.push(co); return true; },
    },
    fetch: async (adres) => {
      wyslane.push(adres);
      if (poZapytaniu) poZapytaniu(adres);
      const o = adres === '/api/samotest' ? { wolna: 1, blok: 1, odStartuS: 9, start: 1, zapytania: 0, wersja: 'abc' } : { odStartuS: 9 };
      return { ok: true, status: 200, json: async () => o, arrayBuffer: async () => new ArrayBuffer(0) };
    },
  };
  context.window = context;
  vm.createContext(context);
  vm.runInContext(pilot.replace("'use strict';", ''), context);
  await new Promise((r) => setImmediate(r));
  vm.runInContext('sparowany = true; zaplanujStan = () => {};', context);
  vm.runInContext(kod.replace("'use strict';", ''), context);
  assert.match($('st-czas').textContent, /29 min 32 s/);

  const koniec = async () => { while (vm.runInContext('pilotWstrzymany', context)) await new Promise((r) => setImmediate(r)); };
  // W trakcie testu odświeżanie i polecenia nie wychodzą ze strony.
  let sprawdzone = false;
  poZapytaniu = (adres) => {
    if (adres !== '/api/stan' || sprawdzone) return;
    sprawdzone = true;
    const przed = wyslane.length;
    vm.runInContext('czasKlatki = -10000; odswiezStan(); odswiezKlatke();', context);
    vm.runInContext("polecenie('jasniej').catch(() => {}); wyslij('/api/plan').catch(() => {});", context);
    assert.equal(wyslane.length, przed);
  };
  wyslane.length = 0;
  $('st-start').handlers.click();
  await koniec();
  assert.equal(wyslane.filter((a) => a === '/api/stan').length, 500);
  assert.ok(wyslane.every((a) => a === '/api/stan' || a === '/api/samotest'), 'tylko zapytania testu');
  assert.match($('st-ocena').textContent, /^ZALICZONY/);
  assert.match($('st-tekst').value, /^TEST PO WGRANIU: ZALICZONY/);
  $('st-kopiuj').handlers.click();
  assert.deepEqual(kopie, ['copy']);
  assert.equal($('st-kopia').textContent, 'Skopiowano.');
  context.document.execCommand = () => false;
  $('st-kopiuj').handlers.click();
  assert.match($('st-kopia').textContent, /przytrzymaj/);

  // Zgaszony ekran w trakcie: NIEZALICZONY, a strona wraca do pracy.
  let licznik = 0;
  poZapytaniu = (adres) => {
    if (adres === '/api/stan' && ++licznik === 20) { context.document.hidden = true; naStronie.visibilitychange(); }
  };
  $('st-start').handlers.click();
  await koniec();
  assert.match($('st-ocena').textContent, /^NIEZALICZONY.*zniknęła z ekranu/);
  assert.equal(licznik, 20);
  context.document.hidden = false;
  poZapytaniu = (adres) => { if (adres === '/api/stan') { poZapytaniu = null; $('st-anuluj').handlers.click(); } };
  $('st-start').handlers.click();
  await koniec();
  assert.match($('st-ocena').textContent, /^NIEZALICZONY.*anulowany/);
}
