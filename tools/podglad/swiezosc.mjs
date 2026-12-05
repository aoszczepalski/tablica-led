// Renderuje klatki Notowań dla listy scenariuszy: node tools/podglad/swiezosc.mjs scenariusze.json katalog
// Każdy scenariusz: {nazwa, teraz (ms UTC), dane (obiekt dane.json)}. Wynik: katalog/<nazwa>.rgb (128x64x3).
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const baza = path.resolve('build/pages');
const { wczytajRdzen } = await import(pathToFileURL(path.join(baza, 'rdzen.js')));
const r = await wczytajRdzen(fs.readFileSync(path.join(baza, 'symulator.wasm')));
const [, , plik, wyjscie] = process.argv;
fs.mkdirSync(wyjscie, { recursive: true });
for (const s of JSON.parse(fs.readFileSync(plik, 'utf8'))) {
  r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 100, bity: 8, wygaszenieMs: 0,
                 ogranicznik: false, wygladPanelu: false });
  r.wczytajDane(JSON.stringify(s.dane));
  r.polecenie('plan', 0, 0, s.teraz);
  r.polecenie('ekran', 0, 0, s.teraz);
  r.rysuj({ teraz: s.teraz, wygladPanelu: false });
  fs.writeFileSync(path.join(wyjscie, s.nazwa + '.rgb'), Buffer.from(r.klatka()));
}
