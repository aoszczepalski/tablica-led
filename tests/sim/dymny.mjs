// Test zbudowanego symulatora: ten sam plik .wasm i ten sam rdzen.js, których używa strona.
//   node tests/sim/dymny.mjs   (po python tools/buduj_symulator.py)
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { pathToFileURL } from 'node:url';
import path from 'node:path';

const katalog = path.resolve('build/pages');
const { wczytajRdzen, EKRANY } = await import(pathToFileURL(path.join(katalog, 'rdzen.js')));
const r = await wczytajRdzen(fs.readFileSync(path.join(katalog, 'symulator.wasm')));

r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0 });
const czas = (g, m) => r.czasWarszawski(2026, 12, 1, g, m);
assert.equal(czas(15, 42), Date.UTC(2026, 11, 1, 14, 42));
assert.equal(r.progOstrzezenia, 3.5);
assert.equal(r.bezpiecznik, 5);

const plan = [[7, 0, 1], [7, 2, 0], [15, 42, 0], [22, 0, 2], [22, 30, 3], [22, 35, 1], [22, 50, 2]];
for (const [g, m, ekran] of plan) {
  const s = r.rysuj({ teraz: czas(g, m) });
  assert.equal(s.pokazany, ekran, `${g}:${m} powinno być: ${EKRANY[ekran]}`);
  assert.equal(s.godzina, g);
  assert.equal(s.minuta, m);
  assert.ok(s.poczatek <= czas(g, m) && czas(g, m) < s.koniec);
  assert.ok(s.ampery > 0.8 && s.ampery < 3.5, 'prąd poza zakresem: ' + s.ampery);
  assert.equal(r.klatka().length, 128 * 64 * 3);
  assert.equal(r.podglad().length, 128 * 64 * 4);
}

// Wybór ręczny, jasność i surowe kolory.
const dzien = r.rysuj({ teraz: czas(12, 10), ekran: 4 });
assert.equal(dzien.pokazany, 4);
assert.equal(dzien.wedlugPlanu, 0);
assert.equal(dzien.jasnosc, 100);
const noc = r.rysuj({ teraz: czas(12, 10), ekran: 4, trybJasnosci: 2 });
assert.equal(noc.jasnosc, 25);
assert.ok(noc.ampery < dzien.ampery);
r.rysuj({ teraz: czas(12, 10), ekran: 4, wygladPanelu: false });
const rgb = r.klatka(), rgba = r.podglad();
for (let i = 0; i < 128 * 64; i++) {
  assert.ok(rgb[i * 3] === rgba[i * 4] && rgb[i * 3 + 1] === rgba[i * 4 + 1] && rgb[i * 3 + 2] === rgba[i * 4 + 2]);
}
assert.ok(rgb.some((v) => v > 0));

const doba = r.planDoby(2026, 12, 1);
assert.equal(doba[0].poczatek, czas(0, 0));
assert.equal(doba.at(-1).koniec, r.czasWarszawski(2026, 12, 2, 0, 0));
doba.slice(1).forEach((o, i) => assert.equal(o.poczatek, doba[i].koniec));

// Zmiana ustawień działa od razu.
r.ustawienia({ poczatekDnia: 480, poczatekNocy: 1200, jasnoscDzien: 60, jasnoscNoc: 10, bity: 6, wygaszenieMs: 0 });
const wieczor = r.rysuj({ teraz: czas(20, 5) });
assert.equal(wieczor.pokazany, 2);
assert.equal(wieczor.jasnosc, 10);

console.log(`symulator: ${plan.length} momentów planu, doba z ${doba.length} odcinków, wszystko zgodne`);
