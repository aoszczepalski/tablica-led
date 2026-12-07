// Sekcja "Alarmy cen" (C6): tabela nazw zgodna z rdzeniem, pola progów, ostrzeżenie o progu już przekroczonym, polecenia.
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const korzen = path.join(__dirname, '..', '..');
const czytaj = (p) => fs.readFileSync(path.join(korzen, p), 'utf8');
const kod = czytaj('firmware/pilot/alarmy.js');
const html = czytaj('firmware/pilot/index.html');

function element(id) {
  return {
    id, value: '', textContent: '', className: '', hidden: false, disabled: false, open: false, children: [], handlers: {},
    addEventListener(nazwa, f) { this.handlers[nazwa] = f; },
    append(...c) { this.children.push(...c); },
    replaceChildren(...c) { this.children = c; },
  };
}

function strona(odpowiedz) {
  const elementy = {};
  const $ = (id) => (elementy[id] ||= element(id));
  const wyslane = [];
  let odswiez = null;
  const context = {
    $, console,
    stan: null,
    sparowany: true,
    zaplanujStan: () => {},
    wyslij: async (adres, metoda = 'GET') => {
      wyslane.push([metoda, adres]);
      return { ok: true, json: async () => JSON.parse(JSON.stringify(odpowiedz)) };
    },
    setInterval: (f) => { odswiez = f; },
    setTimeout: () => {},
    document: { getElementById: (id) => $(id), createElement: (z) => element(z) },
  };
  vm.createContext(context);
  vm.runInContext(kod, context);
  return { context, $, wyslane, odswiez: () => odswiez(), model: vm.runInContext('ALARMY_MODEL', context) };
}

const czekaj = () => new Promise((r) => setTimeout(r, 10));
const ceny = Array.from({ length: 20 }, () => [null, 0, 1, '']);
ceny[11] = [101250, 0, 0, '07.12'];
ceny[14] = [4.2512, 4, 0, '07.12'];

(async () => {
  const s = strona({ p: [{ n: 14, g: 4.3, d: 4.2, sg: 1, sd: 1, og: '', od: '' }], ceny });
  const M = s.model;

  // 1. Tabela nazw: ta sama kolejność co w rdzeniu (numer pozycji idzie do tablicy i do pamięci nieulotnej).
  const rdzen = czytaj('core/alarms.cpp');
  const blok = rdzen.slice(rdzen.indexOf('kAlarmNames[kAlarmItems] = {'), rdzen.indexOf('};', rdzen.indexOf('kAlarmNames[kAlarmItems]')));
  assert.deepStrictEqual(blok.match(/"[A-Z0-9]+"/g).map((x) => x.slice(1, -1)), JSON.parse(JSON.stringify(M.NAZWY)));

  // 2. Pola progów: przecinek jak kropka, dolny poniżej górnego.
  assert.strictEqual(M.tekstProgu('4,25'), '4.25');
  assert.strictEqual(M.tekstProgu('100 000'), '100000');
  assert.strictEqual(M.tekstProgu(''), '');
  for (const zle of ['0', '-1', '1e5', 'abc', '1,2,3', '.', '2000000000']) assert.strictEqual(M.tekstProgu(zle), null, zle);
  assert.strictEqual(M.blad('5', '4'), '');
  assert.strictEqual(M.blad('5', ''), '');
  assert.strictEqual(M.blad('5', '5'), 'Próg dolny musi być niższy od górnego.');
  assert.strictEqual(M.blad('', ''), 'Podaj próg górny albo dolny.');
  assert.ok(M.blad('x', '').startsWith('Próg to liczba'));
  assert.strictEqual(M.adres(11, '100 000', '', true), '/api/polecenie?c=alarm&n=11&g=100000&d=&zap=1');

  // 3. Próg już przekroczony: ostrzeżenie z poziomem uzbrojenia (0,5%).
  assert.strictEqual(M.ostrzezenie('BTC', '100000', '', 101250, 0),
    'BTC jest już powyżej progu: alarm zadziała po spadku poniżej 99500 i ponownym przekroczeniu.');
  assert.strictEqual(M.ostrzezenie('EURPLN', '', '4,2', 4.2, 2),
    'EURPLN jest już poniżej progu: alarm zadziała po wzroście powyżej 4.22 i ponownym przekroczeniu.');
  assert.strictEqual(M.ostrzezenie('BTC', '110000', '90000', 101250, 0), '');
  assert.strictEqual(M.stanStrony(3, '14:05', true), 'WYWOŁANY od 14:05');
  assert.strictEqual(M.stanStrony(1, '', true), 'DANE STARE: wstrzymany');
  assert.strictEqual(M.stanStrony(1, '', false), 'GOTOWY');
  assert.strictEqual(M.stanStrony(2, '', false), 'PO PRZEKROCZENIU');

  // 4. Strona: wczytanie po rozwinięciu, nowa pozycja, zapis tylko zmian (do pamięci raz, przy ostatniej).
  s.$('alarmy-sek').open = true;
  s.$('alarmy-sek').handlers.toggle();
  await czekaj();
  assert.strictEqual(s.$('alarmy-progi').children.length, 1);
  assert.strictEqual(s.$('alarmy-nowa').children.length, 19);
  assert.strictEqual(s.$('alarmy-miejsce').textContent, 'Progi ma 1 z 20 pozycji.');
  s.$('alarmy-zapisz').handlers.click();
  await czekaj();
  assert.ok(!s.wyslane.some((w) => w[0] === 'POST'), 'bez zmian nic nie idzie do tablicy');
  const pola = (karta) => karta.children.filter((c) => c.id === 'label').map((l) => l.children[0]);
  const [gora] = pola(s.$('alarmy-progi').children[0]);
  gora.value = '4,35';
  gora.handlers.input();
  s.$('alarmy-nowa').value = '11';
  s.$('alarmy-dodaj').handlers.click();
  const btc = s.$('alarmy-progi').children[0];  // numer 11 przed 14
  const [btcGora] = pola(btc);
  btcGora.value = '100000';
  btcGora.handlers.input();
  s.$('alarmy-zapisz').handlers.click();
  await czekaj();
  assert.deepStrictEqual(s.wyslane.filter((w) => w[0] === 'POST').map((w) => w[1]),
    ['/api/polecenie?c=alarm&n=11&g=100000&d=&zap=0', '/api/polecenie?c=alarm&n=14&g=4.35&d=4.2&zap=1']);

  // 5. Wywołany alarm: karta z przyciskiem, wiersz Diagnostyki.
  s.context.stan = { alarmN: 2, alarmW: 1, alarmy: [{ n: 11, k: 1, od: '14:05', st: 0 }] };
  s.odswiez();
  await czekaj();
  assert.strictEqual(s.$('alarmy-wywolane').children.length, 1);
  assert.strictEqual(s.$('alarmy-diag').textContent, 'Alarmy cen: pozycje z progami 2, wstrzymane przez stare dane 1, wywołane 1.');
  s.$('alarmy-wywolane').children[0].children[2].handlers.click();
  await czekaj();
  assert.ok(s.wyslane.some((w) => w[1] === '/api/polecenie?c=alarmkasuj&n=11'));

  // 6. Zasady strony.
  assert.ok(!kod.includes('innerHTML') && !/\.style\b/.test(kod));
  assert.ok(html.includes('src="/alarmy.js"') && !/\sstyle="/.test(html));

  console.log('alarmy.test.js: OK');
})().catch((e) => { console.error(e); process.exit(1); });
