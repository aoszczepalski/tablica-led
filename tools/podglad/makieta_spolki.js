// Makiety ekranow SPOLKI (WIG20 i MAG 7): rysuje 128x64 czcionkami F5 i F3 z design/finalna/zrodla_js/core.js.
//   node tools/podglad/makieta_spolki.js dane.json klatki.json   ->  na stdout: [{plik, px:[128*64 kolorow #rrggbb albo null], ...}]
// klatki.json: [{plik, dane (opcjonalnie), ekran: "wig20"|"m7", teraz: "2026-12-04T17:07:27.4" (czas Warszawy), pasek: przesuniecie paska w diodach}]
// Tylko makieta do akceptacji (docs/14_spolki_makiety.md), bez rdzenia C++. Kolory z core/colors.h, bez nowych odcieni.
const fs = require('fs');
const { wczytajRdzen } = require('./rdzen_makiety');
const c = wczytajRdzen();
c.F3['$'] = ['.##', '##.', '.#.', '.##', '##.'];  // do dopisania w czcionce F3 rdzenia przy kodzie ekranu (jak '&')

const BLUE = '#5ab4ff', SEKUNDY = '#3a7fc0', WHITE = '#e6e6e6', AMBER = '#ffb000', GREEN = '#39ff6a', RED = '#ff3b2f',
  YELLOW = '#ffc400', WARM = '#b0a690', BEIGE = '#b09a7a', SEP = '#262626', FAINT = '#3a3a3a', HEAD = '#9fdcff';

const DNI = ['ND', 'PN', 'WT', 'SR', 'CZ', 'PT', 'SB'];
const p2 = (n) => String(n).padStart(2, '0');

function dim(col, k) {
  const h = col.replace('#', '');
  return '#' + [0, 2, 4].map((i) => Math.round(parseInt(h.substr(i, 2), 16) * k).toString(16).padStart(2, '0')).join('');
}

// Zaokrąglenie od zera (Math.round zaokrągla -10,5 do -10).
const zaokr = (x) => Math.sign(x) * Math.round(Math.abs(x));
// Od 10% bez części dziesiętnej (decyzja właściciela). Zwraca {tekst z znakiem, znak: -1/0/1}.
function procent(v, procentNa) {
  let a = Math.abs(v), t;
  if (a >= 9.95) t = String(zaokr(a)); else t = a.toFixed(1);
  const zero = parseFloat(t) === 0;
  const znak = zero ? 0 : v > 0 ? 1 : -1;
  return { tekst: (znak > 0 ? '+' : znak < 0 ? '-' : '') + t + (procentNa ? '%' : ''), znak };
}
const kolorZnaku = (z) => (z > 0 ? GREEN : z < 0 ? RED : WHITE);

// Strzałka 3x2: do góry albo w dół, płaska to kreska 3x1.
function strzalka(fb, x, y, znak, kol) {
  if (znak > 0) { c.set(fb, x + 1, y + 1, kol); c.rect(fb, x, y + 2, 3, 1, kol); }
  else if (znak < 0) { c.rect(fb, x, y + 1, 3, 1, kol); c.set(fb, x + 1, y + 2, kol); }
  else c.rect(fb, x, y + 2, 3, 1, kol);
}

// ---- czas i świeżość ----
function czasWarszawy(tekst) {  // "2026-12-04T17:07:27.4" -> {ms (UTC), dzien: Date UTC o północy, godz, min, sek, ms}
  const m = tekst.match(/(\d+)-(\d+)-(\d+)T(\d+):(\d+):(\d+)(?:\.(\d+))?/);
  const [y, mo, d, h, mi, s] = m.slice(1, 7).map(Number);
  const ul = m[7] ? Math.round(parseFloat('0.' + m[7]) * 1000) : 0;
  return { y, mo, d, h, mi, s, ul, min: h * 60 + mi, dzien: Date.UTC(y, mo - 1, d) };
}
const dzienRoboczy = (ms) => { const w = new Date(ms).getUTCDay(); return w !== 0 && w !== 6; };

// Stan świeżości jak na Notowaniach: 0 = zamknięcie ostatniej sesji (biało), 1 = jedna zamknięta sesja później (ciepły szary),
// 2 = dwie i więcej (żółto z datą). Sesja liczy się, gdy już się zamknęła (po `zamkniecieMin`); dni bez sesji nie postarzają.
function swiezosc(dzienKursu, teraz, zamkniecieMin) {
  const [y, mo, d] = dzienKursu.split('-').map(Number);
  let n = 0;
  for (let ms = Date.UTC(y, mo - 1, d) + 86400000; ms <= teraz.dzien; ms += 86400000) {
    if (!dzienRoboczy(ms)) continue;
    if (ms < teraz.dzien || teraz.min >= zamkniecieMin) n++;
  }
  return Math.min(n, 2);
}
const kolorCeny = (st) => (st === 0 ? WHITE : st === 1 ? WARM : YELLOW);

// ---- nagłówek, sekundnik, tracker ----
function naglowek(fb, nazwa, opisSkali, tekstKursow, kolorKursow, t) {
  const w = c.text(fb, 0, 0, nazwa, c.F5, BLUE);
  const x1 = w + 5;
  const w2 = c.text(fb, x1, 0, opisSkali, c.F5, BEIGE);
  c.text(fb, x1 + w2 + 5, 2, tekstKursow, c.F3, kolorKursow);
  const hm = p2(t.h) + ':' + p2(t.mi), ss = ':' + p2(t.s);
  const xz = 127 - c.textW(hm, c.F5) - 1 - c.textW(ss, c.F3);
  c.text(fb, xz, 0, hm, c.F5, BLUE);
  c.text(fb, xz + c.textW(hm, c.F5) + 1, 2, ss, c.F3, SEKUNDY);
}

function sekundnik(fb, t) {  // kreska y=14, jak pasek minuty na Notowaniach (wariant C), sekundy i milisekundy z jednego zegara
  const pos = (t.s + t.ul / 1000) / 60 * 128, i0 = Math.floor(pos), fr = pos - i0;
  for (let i = 0; i < 128; i++) c.set(fb, i, 14, i < i0 ? dim(BLUE, 0.28) : SEP);
  c.set(fb, i0, 14, dim(HEAD, 1 - 0.35 * fr));
  c.set(fb, i0 + 1, 14, dim(HEAD, 0.65 * fr));
  c.set(fb, i0 - 1, 14, dim(HEAD, 0.45));
}

function tracker(fb, z) {  // linia 2: Y M W D na całą szerokość, F3 w y8 (4 komórki po 32 diody)
  [['Y', z.Y], ['M', z.M], ['W', z.W], ['D', z.D]].forEach(([l, v], i) => {
    const x0 = i * 32;
    const w = c.text(fb, x0 + 1, 8, l, c.F3, BEIGE);
    if (v == null) { c.text(fb, x0 + 1 + w + 2, 8, 'B/D', c.F3, WHITE); return; }
    const p = procent(v, true);
    const kol = kolorZnaku(p.znak);
    strzalka(fb, x0 + 1 + w + 2, 8, p.znak, kol);
    c.text(fb, x0 + 1 + w + 2 + 3 + 2, 8, p.tekst, c.F3, kol);
  });
}

// ---- pasek przewijany ----
function pasekDlugi(pozycje, teraz, zamk, fmtCena) {
  const strip = c.make(9000, 7);
  const poczatki = {};
  let x = 2;
  for (const p of pozycje) {
    poczatki[p.etykieta] = x;
    x += c.text(strip, x, 0, p.etykieta, c.F5, WHITE) + 4;
    const st = swiezosc(p.dzien_kursu, teraz, zamk);
    x += c.text(strip, x, 0, fmtCena(p.kurs), c.F5, kolorCeny(st)) + 4;  // kurs nominalny (close)
    for (const k of ['Y', 'M', 'W', 'D']) {  // ta sama kolejność co w trackerze
      const v = p.zmiany[k];  // zmiany z kursów korygowanych o dywidendy i splity
      x += c.text(strip, x, 2, k, c.F3, BEIGE) + 2;
      if (v == null) { x += c.text(strip, x, 2, 'B/D', c.F3, WHITE) + 4; continue; }
      const pr = procent(v, true), kol = kolorZnaku(pr.znak);
      strzalka(strip, x, 2, pr.znak, kol); x += 4;
      x += c.text(strip, x, 0, pr.tekst, c.F5, kol) + 4;
    }
    if (p.od_ath == null) x += c.text(strip, x, 2, 'ATH B/D', c.F3, BEIGE) + 4;
    else if (p.od_ath >= -0.05) x += c.text(strip, x, 2, 'TERAZ', c.F3, AMBER) + 4;
    else x += c.text(strip, x, 2, 'ATH ' + procent(p.od_ath, true).tekst, c.F3, BEIGE) + 4;
    if (p.dywidenda_w_dniu != null) x += c.text(strip, x, 2, 'DYW', c.F3, WHITE) + 4;  // dzień odcięcia dywidendy
    if (st >= 2) {
      const [, mm, dd] = p.dzien_kursu.split('-');
      x += c.text(strip, x, 2, 'Z ' + dd + '.' + mm, c.F3, YELLOW) + 4;
    }
    c.set(strip, x + 3, 3, FAINT);
    x += 9;
  }
  return { strip, dlugosc: x, poczatki };
}

function narysujPasek(fb, pasek, przes) {
  c.rect(fb, 0, 52, 128, 1, SEP);
  const { strip, dlugosc } = pasek;
  for (let y = 0; y < 7; y++) for (let x = 0; x < 128; x++) {
    const sx = ((x + przes) % dlugosc + dlugosc) % dlugosc;
    const kol = strip.px[y * strip.w + sx];
    if (kol) c.set(fb, x, 55 + y, kol);
  }
}

// ---- dane ----
let dane = JSON.parse(fs.readFileSync(process.argv[2], 'utf8'));
const daneDomyslne = dane;
const klatki = JSON.parse(fs.readFileSync(process.argv[3], 'utf8'));

function czasKursow(pozycje, strefaMin) {  // najstarszy kurs narysowanych pozycji (czas Warszawy, zasada z heat map)
  const t = pozycje.map((p) => Date.parse(p.czas_kursu_utc)).reduce((a, b) => Math.min(a, b));
  const d = new Date(t + strefaMin * 60000);
  return { dzien: DNI[d.getUTCDay()], hm: p2(d.getUTCHours()) + ':' + p2(d.getUTCMinutes()), data: p2(d.getUTCDate()) + '.' + p2(d.getUTCMonth() + 1),
    dzienIso: d.toISOString().slice(0, 10) };
}

function ekranWig20(t, przes) {
  const fb = c.make(128, 64);
  const sp = dane.wig20.spolki;  // posortowane od największej wagi
  const ck = czasKursow(sp, 60);
  const st = swiezosc(ck.dzienIso, t, 17 * 60 + 5);
  const tekst = st >= 2 ? ck.data + ' ' + ck.hm : ck.dzien + ' ' + ck.hm;
  naglowek(fb, 'WIG20', '1M', tekst, st === 0 ? BLUE : st === 1 ? WARM : YELLOW, t);
  sekundnik(fb, t);
  tracker(fb, dane.wig20.indeks.zmiany);
  // siatka 4 kolumny x 5 wierszy: wiersze co 7 diod (F3 ma 5), y 17..49, środek między kreską (14) a paskiem (52)
  for (const x of [31, 63, 95]) c.rect(fb, x, 16, 1, 35, SEP);  // słabe linie w odstępach kolumn
  sp.forEach((s, i) => {
    const x0 = (i % 4) * 32, y = 17 + Math.floor(i / 4) * 7;
    c.text(fb, x0 + 1, y, s.etykieta, c.F3, WHITE);
    const v = s.zmiany.M;
    if (v == null) { c.textR(fb, x0 + 29, y, 'B/D', c.F3, WHITE); return; }  // brak wiarygodnych danych źródła
    const p = procent(v, false);
    c.textR(fb, x0 + 29, y, p.tekst, c.F3, kolorZnaku(p.znak));
  });
  const pasek = pasekDlugi(sp, t, 17 * 60 + 5, (v) => (Math.abs(v) >= 1000 ? v.toFixed(0) : v.toFixed(2)));
  narysujPasek(fb, pasek, przes);
  return { fb, dlugoscPaska: pasek.dlugosc };
}

function ekranM7(t, przes) {
  const fb = c.make(128, 64);
  const ak = dane.m7.akcje.slice().sort((a, b) => b.kapitalizacja_usd - a.kapitalizacja_usd);
  ak.forEach((a) => { a.etykieta = a.ticker === 'GOOGL' ? 'GOOG' : a.ticker; });
  const ck = czasKursow(ak, 60);
  const st = swiezosc(ck.dzienIso, t, 22 * 60);
  const tekst = st >= 2 ? ck.data + ' ' + ck.hm : ck.dzien + ' ' + ck.hm;
  naglowek(fb, 'MAG7', '1M', tekst, st === 0 ? BLUE : st === 1 ? WARM : YELLOW, t);
  sekundnik(fb, t);
  tracker(fb, dane.m7.koszyk.zmiany);
  c.rect(fb, 63, 16, 1, 34, SEP);
  ak.forEach((a, i) => {
    const kolumna = i < 4 ? 0 : 1, wiersz = i < 4 ? i : i - 4;
    const x0 = kolumna * 65, y = 16 + wiersz * 9;
    c.text(fb, x0, y, a.etykieta, c.F5, WHITE);
    const v = a.zmiany.M, cx = x0 + 38, polowa = 12;
    const poza = Math.abs(v) > 15;
    const dl = poza ? polowa : Math.max(1, Math.round(Math.abs(v) / 15 * polowa));
    const kol = v > 0 ? GREEN : v < 0 ? RED : WHITE;
    c.rect(fb, cx, y, 1, 7, FAINT);  // oś zera
    const xs = v >= 0 ? cx + 1 : cx - dl;
    c.rect(fb, xs, y + 1, dl, 5, kol);
    if (poza) c.rect(fb, v > 0 ? cx + dl : cx - dl, y, 1, 7, WHITE);  // koniec paska poza skalą: biała kreska
    const p = procent(v, false);
    c.textR(fb, x0 + 61, y + 1, p.tekst, c.F3, kolorZnaku(p.znak));  // prawa kolumna kończy się na x126: 1 dioda marginesu
  });
  // wolne miejsce prawej kolumny: kapitalizacja koszyka (kurs x liczba akcji)
  // wolne miejsce prawej kolumny: kapitalizacja koszyka (kurs x liczba akcji), F3 wyśrodkowane; '$' dopisany w makiecie (F3 go nie ma)
  const kapTxt = 'M7 ' + (dane.m7.koszyk.kapitalizacja_usd / 1e12).toFixed(1) + ' BLN $';
  const wk = c.textW(kapTxt, c.F3);
  c.text(fb, 65 + Math.floor((62 - wk) / 2), 16 + 3 * 9 + 1, kapTxt, c.F3, kolorCeny(st));
  const pasek = pasekDlugi(ak, t, 22 * 60, (v) => (v >= 1000 ? v.toFixed(0) : v.toFixed(2)));
  narysujPasek(fb, pasek, typeof przes === 'string' ? pasek.poczatki[przes.split('+')[0]] - 2 + Number(przes.split('+')[1] || 0) : przes);  // tekst: od pozycji paska, "NVDA+80" z przesunięciem
  return { fb, dlugoscPaska: pasek.dlugosc, szerokoscKap: wk };
}

const wynik = klatki.map((k) => {
  dane = k.dane ? JSON.parse(fs.readFileSync(k.dane, 'utf8')) : daneDomyslne;  // k.dane: inna migawka (np. dzień odcięcia dywidendy)
  const t = czasWarszawy(k.teraz);
  const r = k.ekran === 'wig20' ? ekranWig20(t, k.pasek) : ekranM7(t, k.pasek);
  return { plik: k.plik, opis: k.opis, px: r.fb.px, dlugoscPaska: r.dlugoscPaska, szerokoscKap: r.szerokoscKap };
});
process.stdout.write(JSON.stringify(wynik));
