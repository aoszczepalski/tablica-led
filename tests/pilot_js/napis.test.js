// Sekcja "Napis i odliczanie" (C5): normalizacja zgodna z rdzeniem (wspólne wektory), adresy poleceń, formularz.
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const korzen = path.join(__dirname, '..', '..');
const czytaj = (p) => fs.readFileSync(path.join(korzen, p), 'utf8');
const kod = czytaj('firmware/pilot/napis.js');
const html = czytaj('firmware/pilot/index.html');

function element(id) {
  const e = {
    id, value: '', textContent: '', className: '', hidden: false, disabled: false, checked: true, dataset: {}, attrs: {},
    children: [], handlers: {},
    addEventListener(nazwa, f) { this.handlers[nazwa] = f; },
    setAttribute(k, v) { this.attrs[k] = v; },
    append(...c) { this.children.push(...c); },
    replaceChildren(...c) { this.children = c; },
  };
  return e;
}

function strona({ zSekcja = true } = {}) {
  const elementy = {};
  const $ = (id) => (elementy[id] ||= element(id));
  const grupa = (atrybut, wartosci) => wartosci.map((w) => { const e = element(atrybut + w); e.dataset[atrybut] = String(w); return e; });
  const grupy = { '[data-nk]': grupa('nk', [0, 1, 2, 3]), '[data-npas]': grupa('npas', [15, 60, 180, 1440]), '[data-nekran]': grupa('nekran', [15, 60, 0]) };
  const wyslane = [];
  let odswiez = null;
  const context = {
    $, console,
    stan: null,
    sparowany: true,
    godzina: { format: () => '12:34' },
    zaplanujStan: () => {},
    wyslij: async (adres, metoda) => { wyslane.push([metoda, adres]); return { ok: true, json: async () => ({}) }; },
    setInterval: (f) => { odswiez = f; },
    document: {
      getElementById: (id) => (zSekcja ? $(id) : null),
      querySelectorAll: (s) => grupy[s] || [],
      createElement: (z) => element(z),
    },
  };
  vm.createContext(context);
  vm.runInContext(kod, context);
  return { context, $, grupy, wyslane, odswiez: () => odswiez(), model: vm.runInContext('NAPIS_MODEL', context) };
}

const czekaj = () => new Promise((r) => setTimeout(r, 10));

(async () => {
  const bez = strona({ zSekcja: false });
  const M = bez.model;

  // 1. Te same wektory co w tests/test_napis.cpp.
  const odkoduj = (t) => t.replaceAll('\\t', '\t').replaceAll('\\n', '\n').replaceAll('\\r', '\r');
  let wektory = 0;
  for (const wiersz of czytaj('tests/vectors/napis_translit.tsv').split('\n')) {
    if (!wiersz) continue;
    const [wej, wyj] = wiersz.split('\t');
    assert.strictEqual(M.normalizuj(odkoduj(wej), M.MAX_NAPIS).tekst, wyj, `wektor: ${wej}`);
    assert.strictEqual(M.normalizuj(wyj, M.MAX_NAPIS).tekst, wyj, `drugi raz bez zmian: ${wyj}`);
    wektory++;
  }
  assert.ok(wektory >= 30);
  // vm daje tablice z innego świata: porównujemy przez JSON.
  assert.strictEqual(JSON.stringify(M.normalizuj('a * b *', 40).pominiete), '["*"]', 'pominięty znak raz');
  assert.strictEqual(M.normalizuj('x'.repeat(41), 40).uciety, true);
  assert.strictEqual(M.normalizuj('x'.repeat(40), 40).uciety, false);

  // 2. Adresy poleceń i wiersz wyboru zgodny z rdzeniem.
  assert.strictEqual(M.adresNapisu("A+B & C'", 2), "/api/polecenie?c=napis&kol=2&t=A%2BB%20%26%20C'");
  assert.strictEqual(M.adresOdliczania(1, 'URLOP', '2027-02-03', 3, false), '/api/polecenie?c=odlicz&n=1&d=20270203&kol=3&pasek=0&t=URLOP');
  const wybor = czytaj('firmware/pilot/pilot.js');
  const wiersze = [...wybor.slice(wybor.indexOf('const WYBOR = ['), wybor.indexOf('const SEKCJE')).matchAll(/\['([a-z0-9.]+)'/g)].map((m) => m[1]);
  assert.strictEqual(wiersze.indexOf('inne.napis'), M.WIERSZ_NAPIS);

  // 3. Formularz odliczania: data wg Warszawy, przeszłość, limit, trzy miejsca.
  const teraz = Date.UTC(2026, 11, 7, 23, 30);  // w Warszawie już 8.12
  assert.strictEqual(M.bladOdliczania('URLOP', '2026-12-08', teraz), '');
  assert.strictEqual(M.bladOdliczania('URLOP', '2026-12-07', teraz), 'Ta data już minęła.');
  assert.strictEqual(M.bladOdliczania('***', '2026-12-30', teraz), 'Podaj nazwę (litery i cyfry).');
  assert.strictEqual(M.bladOdliczania('URLOP', '', teraz), 'Wybierz datę.');
  assert.strictEqual(M.bladOdliczania('URLOP', '2027-02-30', teraz), 'Wybierz datę.');
  assert.strictEqual(M.bladOdliczania('URLOP', '2060-01-01', teraz), 'Data jest dalej niż 9999 dni.');
  assert.strictEqual(M.wolneMiejsce([]), 0);
  assert.strictEqual(M.wolneMiejsce([{ n: 0 }, { n: 2 }]), 1);
  assert.strictEqual(M.wolneMiejsce([{ n: 0 }, { n: 1 }, { n: 2 }]), -1);

  // 4. Strona: zapis napisu wysyła tekst po normalizacji, stan wypełnia listę odliczań.
  const s = strona();
  s.$('napis-tekst').value = 'cześć *';
  s.$('napis-zapisz').handlers.click();
  await czekaj();
  assert.deepStrictEqual(s.wyslane.at(-1), ['POST', '/api/polecenie?c=napis&kol=0&t=CZESC']);
  s.$('napis-tekst').value = '***';
  const przed = s.wyslane.length;
  s.$('napis-zapisz').handlers.click();
  await czekaj();
  assert.strictEqual(s.wyslane.length, przed, 'pusty napis nic nie wysyła');
  s.context.stan = { teraz, napis: 'CZESC', napisKol: 1, napisPasek: 5, odl: [{ n: 0, t: 'URLOP', d: 20261224, k: 0, p: 1, dni: 16 }] };
  s.odswiez();
  assert.ok(s.$('napis-stan').textContent.includes('CZESC') && s.$('napis-stan').textContent.includes('do 12:34'));
  assert.strictEqual(s.$('odl-lista').children.length, 1);
  assert.strictEqual(s.$('odl-lista').children[0].children[1].textContent, '16 dni, 24.12.2026, bursztyn, także w pasku');
  s.$('odl-nazwa').value = 'zjazd';
  s.$('odl-data').value = '2027-01-10';
  s.$('odl-kolor').value = '3';
  s.$('odl-dodaj').handlers.click();
  await czekaj();
  assert.deepStrictEqual(s.wyslane.at(-1), ['POST', '/api/polecenie?c=odlicz&n=1&d=20270110&kol=3&pasek=1&t=ZJAZD']);
  s.grupy['[data-npas]'][1].handlers.click();
  s.grupy['[data-nekran]'][2].handlers.click();
  await czekaj();
  assert.deepStrictEqual(s.wyslane.slice(-2).map((x) => x[1]), ['/api/polecenie?c=napispasek&min=60', `/api/polecenie?c=wybor&v=${M.WIERSZ_NAPIS}&min=0`]);

  // 5. Zasady strony: bez innerHTML i atrybutów style (CSP), skrypt ma swój adres, długości jak w rdzeniu.
  assert.ok(!kod.includes('innerHTML') && !/\.style\b/.test(kod));
  assert.ok(html.includes('src="/napis.js"') && !/\sstyle="/.test(html));
  const rdzen = czytaj('core/text_input.h');
  assert.strictEqual(M.MAX_NAPIS, Number(/kCustomTextMax = (\d+)/.exec(rdzen)[1]));
  assert.strictEqual(M.MAX_NAZWA, Number(/kCountdownNameMax = (\d+)/.exec(rdzen)[1]));

  console.log(`napis.test.js: OK (${wektory} wektorów)`);
})().catch((e) => { console.error(e); process.exit(1); });
