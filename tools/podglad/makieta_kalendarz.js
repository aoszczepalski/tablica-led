// Makieta ekranu KALENDARZ (3 widoki), grudzien 2026: rysuje 128x64 czcionkami z design/finalna/zrodla_js/core.js.
//   node tools/podglad/makieta_kalendarz.js   ->  na stdout: [{nazwa, px:[128*64 kolorow #rrggbb albo null]}, ...]
// Obrazy robi tools/podglad/kalendarz_makieta.py. Dane i zalozenia: docs/15_kalendarz_makiety.md.
// Nic tu nie jest kodem rdzenia: to tylko podglad do akceptacji wlasciciela.
const { wczytajRdzen } = require('./rdzen_makiety');
const c = wczytajRdzen();

// Brakujace w F3 znaki (do dodania w czcionkach rdzenia po akceptacji): > ? *
c.F3['>'] = ['#..', '.#.', '..#', '.#.', '#..'];
c.F3['?'] = ['##.', '..#', '.#.', '...', '.#.'];
c.F3['*'] = ['...', '#.#', '.#.', '#.#', '...'];

const BLUE = '#5ab4ff', SEK = '#3a7fc0', WHITE = '#e6e6e6', BEZ = '#b09a7a', DIM = '#6e6250', SEP = '#2a241a';
const GREEN = '#39ff6a', RED = '#ff3b2f', YEL = '#ffc400', AMBER = '#ffb000';
const DNI = ['ND', 'PN', 'WT', 'SR', 'CZ', 'PT', 'SO'];
const dow = (d) => new Date(Date.UTC(2026, 11, d)).getUTCDay();
const p2 = (n) => String(n).padStart(2, '0');

// Zdarzenia grudnia 2026. t: godzina PL (null = godzina nieznana, 'ZAM' = caly dzien zamkniete), imp: waznosc 1-3,
// mon: etykieta 3 znaki w miesiacu, pop i wyn: z pliku wartosci (argument 2, domyslnie przykladowe), bank: rzad "POP>WYN", ex: przyklad.
const E = [
  { d: 2, t: null, cc: 'KR', lbl: 'CPI', imp: 2, mon: 'CPI' },
  { d: 4, t: '14:30', cc: 'US', lbl: 'NFP', imp: 3, mon: 'NFP' },
  { d: 8, t: '00:50', cc: 'JP', lbl: 'PKB', imp: 2, mon: 'PKB' },
  { d: 9, t: '00:00', cc: 'KR', lbl: 'PKB', imp: 2, mon: 'PKB' },
  { d: 9, t: '20:00', cc: 'US', lbl: 'FOMC', imp: 3, bank: true, mon: 'FED' },
  { d: 10, t: '14:30', cc: 'US', lbl: 'CPI', imp: 3, pop: 'B/D*', mon: 'CPI' },
  { d: 10, t: '14:30', cc: 'US', lbl: 'CPI M/M', tyg: 'CPI M', imp: 2, mon: 'CPI' },
  { d: 15, t: '14:30', cc: 'US', lbl: 'PPI', imp: 2, mon: 'PPI' },
  { d: 16, t: '08:00', cc: 'GB', lbl: 'CPI', imp: 2, mon: 'CPI' },
  { d: 16, t: '14:30', cc: 'US', lbl: 'SPRZ.DET', imp: 2, mon: 'RET' },
  { d: 17, t: '13:00', cc: 'GB', lbl: 'BOE', imp: 3, bank: true, mon: 'BOE' },
  { d: 17, t: '14:15', cc: 'EZ', lbl: 'EBC', imp: 3, bank: true, mon: 'EBC' },
  { d: 17, t: null, cc: 'JP', lbl: 'BOJ', imp: 3, po: 'POSIEDZENIE', mon: 'BOJ' },
  { d: 18, t: '00:30', cc: 'JP', lbl: 'CPI', imp: 2, mon: 'CPI' },
  { d: 18, t: 'DZIEN', cc: 'JP', lbl: 'BOJ', imp: 3, bank: true, mon: 'BOJ' },
  { d: 18, t: null, cc: 'PL', lbl: 'REW.WIG20', tyg: 'WIG20', imp: 1, po: 'PO SESJI', mon: 'W20' },
  { d: 18, t: null, cc: 'PL', lbl: 'WYGASANIE', tyg: 'WYG.', imp: 1, po: 'WG REGULY', mon: 'WYG' },
  { d: 22, t: '08:00', cc: 'GB', lbl: 'PKB', imp: 2, mon: 'PKB' },
  { d: 23, t: '14:30', cc: 'US', lbl: 'PCE', imp: 2, mon: 'PCE' },
  { d: 23, t: '14:30', cc: 'US', lbl: 'PKB', imp: 2, mon: 'PKB' },
  { d: 24, t: '19:00', cc: 'US', lbl: 'NYSE 1/2', imp: 0, amb: true, mon: '1/2' },
  { d: 24, t: 'ZAM', cc: 'PL', lbl: 'GPW ZAM', imp: 0, amb: true, mon: 'GPW' },
  { d: 25, t: 'ZAM', cc: 'US', lbl: 'NYSE ZAM', imp: 0, amb: true, mon: 'NYS' },
  { d: 25, t: 'ZAM', cc: 'PL', lbl: 'GPW ZAM', imp: 0, amb: true, mon: 'GPW' },
  { d: 30, t: null, cc: 'PL', lbl: 'CPI FLASH', imp: 3, mon: 'CPI', ex: true },
  { d: 31, t: 'ZAM', cc: 'PL', lbl: 'GPW ZAM', imp: 0, amb: true, mon: 'GPW' },
];
// Wartosci POP i WYN wchodza z pliku JSON {"<dzien>_<kraj>_<etykieta>": {"pop": "...", "wyn": "..."}} (argument 2).
// Repo zawiera tylko wartosci PRZYKLADOWE (tools/podglad/kalendarz_przyklad_wartosci.json).
{
  const plik = process.argv[2];
  const w = plik ? JSON.parse(require('fs').readFileSync(plik, 'utf8')) : {};
  for (const e of E) { const k = w[`${e.d}_${e.cc}_${e.lbl}`]; if (k) Object.assign(e, k); }
}
const minuty = (t) => (t && /^\d\d:\d\d$/.test(t) ? +t.slice(0, 2) * 60 + +t.slice(3) : null);
const porzadek = (a, b) => (minuty(a.t) ?? 9999) - (minuty(b.t) ?? 9999) || b.imp - a.imp;
const dzienEv = (d) => E.filter((e) => e.d === d).sort(porzadek);

const wypelnij = (fb, x, y, w, h, kol) => c.rect(fb, x, y, w, h, kol);
function slupki(fb, x, y, n, kolor) {  // 3 slupki rosnace (2,3,5 diod), zapalone n
  [2, 3, 5].forEach((h, i) => wypelnij(fb, x + 2 * i, y + 5 - h, 1, h, i < n ? kolor : DIM));
}
const strzalka = (fb, x, y, kier) => c.arrow(fb, x, y, kier, GREEN, RED, DIM);
const liczba = (s) => { const m = /-?\d+(\.\d+)?/.exec(s || ''); return m ? parseFloat(m[0]) : null; };
const odliczenie = (min) => (min >= 1440 ? `${Math.floor(min / 1440)}D ${Math.floor((min % 1440) / 60)}H`
  : min >= 60 ? `${Math.floor(min / 60)}H ${min % 60}M` : `${min}M`);
// Krotka forma do kolumny WYN widoku dnia (max 6 znakow): "ZA 19M", "2H15M", "1D3H".
const odlKrotkie = (min) => (min >= 1440 ? `${Math.floor(min / 1440)}D${Math.floor((min % 1440) / 60)}H`
  : min >= 60 ? `${Math.floor(min / 60)}H${p2(min % 60)}M` : `ZA ${min}M`);

// Naglowek jak na innych ekranach: z lewej nazwa F5 i widok F3, z prawej zegar z sekundami; druga linia (y8): data, licznik stron, odliczenie.
function naglowek(fb, now, widok, strona = 0, stron = 1, bezOdliczania = false) {
  const wt = c.text(fb, 0, 0, 'KALENDARZ', c.F5, BLUE);
  c.text(fb, wt + 4, 2, widok, c.F3, BEZ);
  const zegar = p2(now.h) + ':' + p2(now.m), sek = ':' + p2(now.s);
  const xz = 127 - c.textW(zegar, c.F5) - 2 - c.textW(sek, c.F3);
  c.text(fb, xz, 0, zegar, c.F5, BLUE);
  c.text(fb, xz + c.textW(zegar, c.F5) + 2, 2, sek, c.F3, SEK);
  const wd = c.text(fb, 0, 8, `${DNI[dow(now.d)]} ${p2(now.d)}.12`, c.F3, BEZ);
  if (stron > 1) c.text(fb, wd + 5, 8, `${strona + 1}/${stron}`, c.F3, BEZ);
  const od = najblizsza3(now);
  if (od && !bezOdliczania) c.textR(fb, 127, 8, od.t, c.F3, YEL);
}
function najblizsza3(now) {
  const t0 = now.d * 1440 + now.h * 60 + now.m;
  let best = null;
  for (const e of E) {
    if (e.imp !== 3 || e.ex || minuty(e.t) === null) continue;
    const t = e.d * 1440 + minuty(e.t);
    if (t > t0 && (!best || t < best.t)) best = { t, e };
  }
  return best ? { t: `${best.e.lbl} ZA ${odliczenie(best.t - t0)}`, e: best.e, kr: odlKrotkie(best.t - t0) } : null;
}

// ---- DZIEN ----
function czasTekst(e, fb, x, y) {
  if (e.t === null) c.text(fb, x, y, '-', c.F3, DIM);
  else if (e.t === 'ZAM') c.text(fb, x, y, 'CALY', c.F3, AMBER);
  else if (e.t === 'DZIEN') c.text(fb, x, y, 'DZIEN', c.F3, BLUE);
  else c.text(fb, x, y, e.t, c.F3, BLUE);
}
function dzien(now, strona = 0, opcje = {}) {
  const fb = c.make(128, 64);
  const wszystkie = [...dzienEv(now.d).map((e) => ({ e, jutro: false })), ...dzienEv(now.d + 1).map((e) => ({ e, jutro: true }))];
  const stron = Math.max(1, Math.ceil(wszystkie.length / 4));
  const widoczne = wszystkie.slice(strona * 4, strona * 4 + 4);
  const od = najblizsza3(now);
  const odWidoczne = od && widoczne.some((w) => w.e === od.e);
  naglowek(fb, now, 'DZIEN', strona, stron, odWidoczne);
  if (odWidoczne || !od) {  // gdy odliczenie wraca do drugiej linii, naglowki kolumn ustepuja mu miejsca
    c.textR(fb, 94, 8, 'POP', c.F3, BEZ);
    c.textR(fb, 119, 8, 'WYN', c.F3, BEZ);
  }
  wypelnij(fb, 0, 14, 128, 1, SEP);
  const mm = now.h * 60 + now.m;
  if (!wszystkie.length) c.textC(fb, 64, 34, 'BRAK ZDARZEN', c.F3, DIM);
  let rzad = 0, jutroNarysowane = false;
  widoczne.forEach(({ e, jutro }) => {
    if (jutro && !jutroNarysowane) {
      const yj = 16 + 9 * rzad++;
      const tx = `JUTRO ${DNI[dow(now.d + 1)]} ${p2(now.d + 1)}.12`;
      const w = c.text(fb, 2, yj + 1, tx, c.F3, AMBER);
      wypelnij(fb, w + 6, yj + 3, 128 - w - 6, 1, AMBER);
      jutroNarysowane = true;
    }
    const y = 16 + 9 * rzad++;
    if (!jutro && minuty(e.t) !== null && minuty(e.t) === mm && opcje.miganie) wypelnij(fb, 0, y - 1, 128, 8, '#12324f');
    czasTekst(e, fb, 2, y + 1);
    c.flag(fb, 21, y + 1, e.cc);
    if (e.imp) slupki(fb, 30, y + 1, e.imp, WHITE);
    c.text(fb, e.imp ? 37 : 30, y + 1, e.lbl + (e.ex ? '*' : ''), c.F3, e.amb ? AMBER : WHITE);
    if (e.po) { c.textR(fb, 119, y + 1, e.po, c.F3, BEZ); return; }
    if (e.amb) return;
    const po = e.wyn && minuty(e.t) !== null && (e.d < now.d || minuty(e.t) <= mm);
    if (e.bank) {
      const odl = odWidoczne && od.e === e;
      const a = e.pop || '--', b = po ? e.wyn : odl ? od.kr : '--:--';
      const x0 = 119 - c.textW(a + '>' + b, c.F3) + 1;
      c.text(fb, x0, y + 1, a, c.F3, BEZ);
      c.text(fb, x0 + c.textW(a, c.F3) + 1, y + 1, '>', c.F3, BEZ);
      c.text(fb, x0 + c.textW(a + '>', c.F3) + 2, y + 1, b, c.F3, po ? WHITE : odl ? YEL : DIM);
      return;
    }
    c.textR(fb, 94, y + 1, e.pop || 'B/D', c.F3, e.pop && !e.pop.startsWith('B/D') ? BEZ : DIM);
    if (po) {
      const d = liczba(e.pop) === null ? 0 : liczba(e.wyn) - liczba(e.pop);
      c.textR(fb, 119, y + 1, e.wyn, c.F3, d > 0 ? GREEN : d < 0 ? RED : WHITE);
      strzalka(fb, 122, y + 2, d);
    } else if (odWidoczne && od.e === e) c.textR(fb, 119, y + 1, od.kr, c.F3, YEL);
    else c.textR(fb, 119, y + 1, '--:--', c.F3, DIM);
  });
  return fb;
}

// ---- TYDZIEN ----
const KOL = [0, 26, 52, 77, 103, 128];
function tydzien(now, pn, faza = 0) {
  const fb = c.make(128, 64);
  naglowek(fb, now, 'TYDZIEN');
  for (let i = 0; i < 5; i++) {
    const d = pn + i, x = KOL[i], szer = KOL[i + 1] - KOL[i];
    const dzis = d === now.d, minal = d < now.d;
    if (i) wypelnij(fb, x, 14, 1, 50, SEP);
    c.text(fb, x + 2, 14, `${DNI[1 + i]} ${p2(d)}`, c.F3, minal ? DIM : BEZ);
    if (dzis) wypelnij(fb, x + 1, 20, szer - 1, 1, BLUE);
    const ev = dzienEv(d);
    const stron = Math.ceil(ev.length / 2);
    const f = faza % Math.max(1, stron);
    ev.slice(f * 2, f * 2 + 2).forEach((e, j) => {
      const y = 22 + 18 * j, xx = x + 2;
      c.flag(fb, xx, y, e.cc);
      if (e.imp) slupki(fb, xx + 9, y, e.imp, minal ? DIM : WHITE);
      const lab = e.tyg || e.lbl.split(' ')[0].slice(0, 5);
      c.text(fb, xx, y + 6, lab + (e.ex ? '*' : ''), c.F3, minal ? DIM : e.amb ? AMBER : WHITE);
      if (minal) c.text(fb, xx, y + 12, e.t === null ? '-' : e.t === 'ZAM' ? 'CALY' : e.t, c.F3, DIM);
      else czasTekst(e, fb, xx, y + 12);
    });
    if (stron > 1) c.textR(fb, x + szer - 2, 58, `${f + 1}/${stron}`, c.F3, BEZ);
  }
  return fb;
}

// ---- MIESIAC ----
function miesiac(now, faza = 0) {
  const fb = c.make(128, 64);
  naglowek(fb, now, 'MIESIAC');
  ['PN', 'WT', 'SR', 'CZ', 'PT'].forEach((n, i) => c.textC(fb, (KOL[i] + KOL[i + 1]) / 2, 14, n, c.F3, BEZ));
  wypelnij(fb, 0, 20, 128, 1, SEP);
  const tygodnie = [[0, 1, 2, 3, 4], [7, 8, 9, 10, 11], [14, 15, 16, 17, 18], [21, 22, 23, 24, 25], [28, 29, 30, 31, 0]];
  tygodnie.forEach((tyg, r) => tyg.forEach((d, i) => {
    if (!d) return;
    const x = KOL[i] + 1, y = 22 + 8 * r;
    const ev = dzienEv(d), minal = d < now.d;
    const zam = ev.some((e) => e.amb);
    c.text(fb, x, y + 1, p2(d), c.F3, minal ? DIM : zam ? AMBER : WHITE);
    if (ev.length) {
      const e = ev[faza % ev.length];
      c.text(fb, x + 9, y + 1, e.mon + (e.ex ? '*' : ''), c.F3, minal ? DIM : e.amb ? AMBER : e.imp === 3 ? WHITE : BEZ);
      if (ev.length > 1) ev.forEach((_, j) => c.set(fb, KOL[i + 1] - 3, y + j * 2, j === faza % ev.length ? BEZ : DIM));
    }
    if (d === now.d) wypelnij(fb, KOL[i] + 1, y + 6, KOL[i + 1] - KOL[i] - 2, 1, BLUE);
  }));
  return fb;
}

const t = (d, h, m, s = 0) => ({ d, h, m, s });
const wyniki = [];
const dodaj = (nazwa, fb) => wyniki.push({ nazwa, px: fb.px });
dodaj('kalendarz_dzien', dzien(t(9, 13, 22, 40)));
dodaj('kalendarz_dzien_odliczanie', dzien(t(10, 12, 15, 5)));
dodaj('kalendarz_dzien_miganie_a', dzien(t(10, 14, 30, 10), 0, { miganie: true }));
dodaj('kalendarz_dzien_miganie_b', dzien(t(10, 14, 30, 11), 0, { miganie: false }));
dodaj('kalendarz_dzien_po_publikacji', dzien(t(4, 15, 0, 20)));
dodaj('kalendarz_dzien_strona1', dzien(t(17, 12, 41, 15), 0));
dodaj('kalendarz_dzien_strona2', dzien(t(17, 12, 41, 21), 1));
dodaj('kalendarz_tydzien', tydzien(t(10, 12, 15, 5), 7));
dodaj('kalendarz_tydzien_17_a', tydzien(t(16, 9, 5, 12), 14, 0));
dodaj('kalendarz_tydzien_17_b', tydzien(t(16, 9, 5, 18), 14, 1));
dodaj('kalendarz_tydzien_swieta', tydzien(t(22, 9, 5, 12), 21));
dodaj('kalendarz_miesiac', miesiac(t(16, 9, 5, 12), 0));
dodaj('kalendarz_miesiac_b', miesiac(t(16, 9, 5, 18), 1));
dodaj('kalendarz_miesiac_c', miesiac(t(16, 9, 5, 24), 2));
process.stdout.write(JSON.stringify(wyniki));
