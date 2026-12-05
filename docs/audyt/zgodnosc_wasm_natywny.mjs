// Audyt D, R1: porównuje klatki z WebAssembly (build/pages) z klatkami natywnego testu ekranów (build/wyniki/ekran_*.ppm).
// Uruchomienie z korzenia repo po `python tools/testy.py` (czyli po budowie symulatora):  node docs/audyt/zgodnosc_wasm_natywny.mjs
// Wynik 5.12.2026: 72 z 84 klatek identycznych; 12 klatek mapy różni się w pasie śladu ISS (test natywny podaje uproszczoną
// orbitę z makiety, WebAssembly liczy SGP4). Nie jest podpięty do testów.
// Porównanie klatek WebAssembly (build/pages) z klatkami natywnego testu (build/wyniki/ekran_*.ppm), te same dane i chwile.
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const korzen = process.cwd();
const strona = path.join(korzen, 'build/pages');
const { wczytajRdzen } = await import(pathToFileURL(path.join(strona, 'rdzen.js')));
const r = await wczytajRdzen(fs.readFileSync(path.join(strona, 'symulator.wasm')));
// colorBits 8, bez ogranicznika; surowy bufor klatki nie zależy od jasności
r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0, ogranicznik: false });
r.slonce(false, 6, -6);
const lista = fs.readFileSync(path.join(korzen, 'build/wektory/ekrany/przypadki.tsv'), 'utf8').trim().split('\n');
let razem = 0, rowne = 0;
const roznice = [];
for (const linia of lista) {
  const [nazwa, ekran, teraz, naEkranie, plik, odrzucone] = linia.split('\t');
  const ppm = path.join(korzen, 'build/wyniki', `ekran_${nazwa}.ppm`);
  if (!fs.existsSync(ppm)) continue;
  const wzor = fs.readFileSync(ppm).subarray(-128 * 64 * 3);
  r.bezDanych();
  r.wczytajDane(fs.readFileSync(path.join(korzen, 'build/wektory/ekrany', plik), 'utf8'));
  r.brakDostepu(odrzucone === '1');
  r.rysuj({ teraz: Number(teraz), naEkranie: Number(naEkranie), ekran: Number(ekran), wygladPanelu: false });
  const k = r.klatka();
  let ile = 0;
  for (let i = 0; i < k.length; i += 3) if (k[i] !== wzor[i] || k[i + 1] !== wzor[i + 1] || k[i + 2] !== wzor[i + 2]) ++ile;
  ++razem;
  if (ile === 0) ++rowne; else roznice.push(`${nazwa}: ${ile} roznych diod`);
}
console.log(`porownano ${razem} klatek, identycznych ${rowne}`);
console.log(roznice.join('\n'));
