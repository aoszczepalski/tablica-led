// Zgodnosc podgladu w makiecie (JS) z rdzeniem (C++): maski diod pelnoekranowego napisu dla 6 przykladow.
//   python tools/podglad/c5_c6_zrzuty.py --fonty-i-parytet     (buduje build/c5_parytet.json z rdzenia)
//   node tools/podglad/c5_parytet.mjs
// Bierze kod rysujacy z docs/makiety/pilot_napis_odliczanie.html (miedzy znacznikami PODGLAD-START i PODGLAD-END).
import { readFileSync } from 'node:fs';

const html = readFileSync(new URL('../../docs/makiety/pilot_napis_odliczanie.html', import.meta.url), 'utf8');
const kod = html.slice(html.indexOf('/*PODGLAD-START*/'), html.indexOf('/*PODGLAD-END*/'));
const przyklady = JSON.parse(readFileSync(new URL('../../build/c5_parytet.json', import.meta.url), 'utf8'));
const tablica = ['URLOP W GORACH', 'WITAJ W DOMU, ALEKSANDER', 'OBIAD O 18:00, PROSZE NIE SPOZNIAC SIE', 'ZAL',
  'A B C D E F G H I J K L M N O P R S T', 'NAJDLUZSZESLOWOPOZAZWYCZAJNIEDLUGIE12345'];
const f = new Function(kod + '; return { normalizuj, pelnyEkran, MAX_NAPIS, KOL };')();

let zle = 0;
przyklady.forEach((p, i) => {
  const piksele = new Array(128 * 64).fill('#000000');
  const pow = { rect: (x, y, w, h, kol) => { for (let yy = y; yy < y + h; yy++) for (let xx = x; xx < x + w; xx++) if (xx >= 0 && xx < 128 && yy >= 0 && yy < 64) piksele[yy * 128 + xx] = kol; } };
  const t = f.normalizuj(tablica[i], f.MAX_NAPIS).tekst;
  f.pelnyEkran(pow, t, f.KOL.bialy, 0, 0, 0);
  const maska = piksele.map((k) => (k !== '#000000' ? '1' : '0')).join('').slice(12 * 128);
  const ok = t === p.t && maska === p.mask;
  if (!ok) zle++;
  console.log((ok ? 'ZGODNE   ' : 'ROZNE    ') + JSON.stringify(t));
});
console.log(zle === 0 ? 'wszystkie zgodne (' + przyklady.length + ')' : 'NIEZGODNE: ' + zle);
process.exit(zle ? 1 : 0);
