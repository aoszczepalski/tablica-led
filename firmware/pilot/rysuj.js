'use strict';
// Rysowanie z telefonu (sekcja "Rysowanie" strony pilota, C11). Układ i zachowanie: docs/makiety/pilot_rysowanie.html i
// docs/18_rysowanie.md. Telefon trzyma własną kopię płótna (do rysowania bez opóźnienia) i wysyła na tablicę małe paczki
// (POST /api/rysuj, do 256 B, co ok. 80 ms), nie obrazy. Prawdą jest płótno w tablicy: po błędzie numeru paczki (409 "seq")
// i po otwarciu rysunku strona pobiera je na nowo (GET /api/plotno). Jasność i limit prądu liczy tablica; tu jest tylko
// ostrzeżenie z miernikiem (bez blokowania kolorów), liczone tym samym modelem co core/power_estimate (przybliżenie).
// Format paczki: core/drawing.h. Wymaga pilot.js (globalne: $, stan, polecenie, tryb, godzina, dzien, WYBOR).

// model (czyste funkcje i kolejka paczek, testowane w tests/pilot_js/rysuj.test.js)
const RYS_MODEL = (() => {
  const W = 128, H = 64;
  const MAX_PUNKTOW = 120;      // kDrawMaxPoints
  const MAX_PACZKA = 256;       // kDrawPacketMax
  const KROKI = 50;             // kDrawUndoSteps
  const OP_LINIA = 1, OP_COFNIJ = 2, OP_PONOW = 3, OP_WYCZYSC = 4;
  const MODEL_PRADU = { spoczynek: 0.8, pelnaBiel: 16 };  // jak core/power_estimate (domyślny model), przybliżenie
  const hex = (s) => [1, 3, 5].map((i) => parseInt(s.slice(i, i + 2), 16));

  // Bity pierwszego bajtu po numerze: 0 koniec pociągnięcia, 1 gumka, 2-3 grubość minus 1.
  const flagi = (gumka, grubosc, koniec) => (koniec ? 1 : 0) | (gumka ? 2 : 0) | ((grubosc - 1) << 2);

  function paczkaLinii(seq, fl, rgb, punkty) {
    const n = punkty.length;
    const b = new Uint8Array(8 + 2 * n);
    b[0] = OP_LINIA; b[1] = seq & 255; b[2] = (seq >> 8) & 255; b[3] = fl;
    b[4] = rgb[0]; b[5] = rgb[1]; b[6] = rgb[2]; b[7] = n;
    for (let i = 0; i < n; i++) { b[8 + 2 * i] = punkty[i][0]; b[9 + 2 * i] = punkty[i][1]; }
    return b;
  }
  const paczkaProsta = (op, seq) => Uint8Array.of(op, seq & 255, (seq >> 8) & 255);

  // Kolejka paczek do wysłania po kolei. Pociągnięcie to jedna pozycja, do której dochodzą punkty (jedna paczka może nieść
  // ich do 120, dłuższe dzielimy, a każda następna zaczyna od ostatniego punktu poprzedniej, więc linia jest ciągła).
  // Numer paczki nadajemy dopiero przy wysyłaniu i zatwierdzamy po odpowiedzi; ponowienie tej samej paczki jest bezpieczne
  // (tablica rozpoznaje powtórzony numer).
  class Kolejka {
    constructor() { this.zeruj(0); }
    // zachowaj: pociągnięcia jeszcze niewysłane zostają w kolejce (po pobraniu płótna z tablicy rysuje się je na nim
    // ponownie, a potem lecą na tablicę), żeby sieć nigdy nie zabierała kresek z ekranu telefonu. Operacje (cofnij, wyczyść) giną.
    zeruj(seq, zachowaj) {
      this.pozycje = zachowaj && this.pozycje ? this.pozycje.filter((p) => p.linia) : [];
      this.seq = seq & 65535;
      this.wLocie = null;
    }
    // Rysuje na `piksele` pociągnięcia czekające w kolejce (kreska: M.kreska).
    odtworz(piksele) {
      for (const p of this.pozycje) {
        if (!p.linia) continue;
        const rgb = p.gumka ? [0, 0, 0] : p.rgb;
        for (let i = 0; i < p.pkt.length; i++) {
          const a = i === 0 ? p.pkt[0] : p.pkt[i - 1];
          kreska(piksele, a[0], a[1], p.pkt[i][0], p.pkt[i][1], p.grubosc, rgb);
        }
      }
    }
    poczatek(gumka, grubosc, rgb) {
      this.pozycje.push({ linia: true, gumka, grubosc, rgb, pkt: [], przeniesiony: false, koniec: false });
    }
    otwarta() { const o = this.pozycje[this.pozycje.length - 1]; return o && o.linia && !o.koniec ? o : null; }
    punkt(x, y) {
      const o = this.otwarta();
      if (!o) return;
      const ost = o.pkt[o.pkt.length - 1];
      if (ost && ost[0] === x && ost[1] === y) return;
      o.pkt.push([x, y]);
    }
    zakoncz() { const o = this.otwarta(); if (o) o.koniec = true; }
    operacja(op) { this.pozycje.push({ linia: false, op }); }
    nowych(o) { return o.pkt.length - (o.przeniesiony ? 1 : 0); }
    gotowa() {
      const p = this.pozycje[0];
      if (!p) return false;
      return !p.linia || this.nowych(p) > 0 || p.koniec;
    }
    // Następna paczka {bajty, seq} albo null. Do czasu potwierdz() ta sama paczka jest zwracana ponownie.
    wez() {
      if (this.wLocie) return this.wLocie;
      if (!this.gotowa()) return null;
      const p = this.pozycje[0];
      const seq = (this.seq + 1) & 65535;
      if (!p.linia) { this.wLocie = { bajty: paczkaProsta(p.op, seq), seq, wziete: 0, koniec: true }; return this.wLocie; }
      const wziete = Math.min(MAX_PUNKTOW, p.pkt.length);
      const koniec = p.koniec && p.pkt.length <= MAX_PUNKTOW;
      const bajty = paczkaLinii(seq, flagi(p.gumka, p.grubosc, koniec), p.rgb, p.pkt.slice(0, wziete));
      this.wLocie = { bajty, seq, wziete, koniec };
      return this.wLocie;
    }
    potwierdz() {
      const w = this.wLocie;
      if (!w) return;
      this.wLocie = null;
      this.seq = w.seq;
      const p = this.pozycje[0];
      if (w.koniec) { this.pozycje.shift(); return; }
      p.pkt = p.pkt.slice(w.wziete - 1);  // ostatni wysłany punkt zostaje jako początek następnej paczki
      p.przeniesiony = true;
    }
    pusta() { return !this.pozycje.length; }
  }

  // Wartość kanału po gamma CIE (jak core/panel_model) i średnia moc obrazu 0-1 (8 bitów).
  const lin = (v) => { const L = v * 100 / 255; return L <= 8 ? L / 903.3 : Math.pow((L + 16) / 116, 3); };
  const TAB = Array.from({ length: 256 }, (_, i) => Math.floor(lin(i) * 255 + 0.5) / 255);
  function sredniaMoc(piksele) {
    let s = 0;
    for (let i = 0; i < piksele.length; i++) s += TAB[piksele[i]];
    return piksele.length ? s / piksele.length : 0;
  }
  const prad = (moc, jasnosc, m = MODEL_PRADU) => m.spoczynek + moc * m.pelnaBiel * jasnosc / 100;
  // Jasność po ograniczniku (w procentach, jedno miejsce po przecinku w dół), jak limitedBrightness w rdzeniu.
  function jasnoscPoLimicie(moc, jasnosc, limit, m = MODEL_PRADU) {
    if (prad(moc, jasnosc, m) <= limit) return jasnosc;
    return Math.max(0, Math.floor((limit - m.spoczynek) / (moc * m.pelnaBiel / 100) * 10) / 10);
  }

  // Pozycja palca na płótnie. Obrót: płótno obrócone o 90 stopni w prawo w pionowym telefonie.
  function punktNaPlotnie(x, y, skala, obrot) {
    const lx = obrot ? y / skala : x / skala;
    const ly = obrot ? (H * skala - x) / skala : y / skala;
    return [Math.max(0, Math.min(W - 1, Math.floor(lx))), Math.max(0, Math.min(H - 1, Math.floor(ly)))];
  }

  // Ta sama kreska co w rdzeniu (Bresenham, kwadratowy pędzel), do rysowania na kopii w telefonie.
  function kreska(piksele, x0, y0, x1, y1, rozmiar, rgb) {
    const stempel = (x, y) => {
      const a = -((rozmiar - 1) >> 1);
      for (let dy = 0; dy < rozmiar; dy++) for (let dx = 0; dx < rozmiar; dx++) {
        const px = x + a + dx, py = y + a + dy;
        if (px < 0 || py < 0 || px >= W || py >= H) continue;
        const i = (py * W + px) * 3;
        piksele[i] = rgb[0]; piksele[i + 1] = rgb[1]; piksele[i + 2] = rgb[2];
      }
    };
    const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    let e = dx + dy;
    for (;;) {
      stempel(x0, y0);
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }

  // Ruch palca na płótnie telefonu. Nic tu nie czeka na sieć: każdy punkt od razu rysuje się lokalnie (`maluj`, synchronicznie
  // w zdarzeniu dotyku) i trafia do kolejki paczek, którą w tle wysyła pompa. `opcje`: pix, kolejka, parametry() ->
  // {gumka, grubosc, rgb}, maluj(x0, y0, x1, y1, grubosc), zmiana(), odswiez().
  class Pedzel {
    constructor(opcje) { this.o = opcje; this.rysuje = false; this.ost = null; }
    poczatek(p) {
      const par = this.o.parametry();
      this.rysuje = true;
      this.ost = null;
      this.o.kolejka.poczatek(par.gumka, par.grubosc, par.rgb);
      this.ruch(p);
    }
    ruch(p) {
      if (!this.rysuje) return;
      if (this.ost && this.ost[0] === p[0] && this.ost[1] === p[1]) return;
      const par = this.o.parametry();
      const a = this.ost || p;
      kreska(this.o.pix, a[0], a[1], p[0], p[1], par.grubosc, par.gumka ? [0, 0, 0] : par.rgb);
      if (this.o.maluj) this.o.maluj(a[0], a[1], p[0], p[1], par.grubosc);
      this.ost = p;
      this.o.kolejka.punkt(p[0], p[1]);
      this.o.zmiana();
      this.o.odswiez();
    }
    koniec() {
      if (!this.rysuje) return;
      this.rysuje = false;
      this.ost = null;
      this.o.kolejka.zakoncz();
      this.o.odswiez();
    }
  }

  // Tekst błędu (pole "kod" z odpowiedzi tablicy).
  const KODY = {
    zajete: 'Rysuje inny telefon.',
    brak_sesji: 'Sesja rysowania wygasła (10 minut bez rysowania). Rysunek zapisał się jako Szkic.',
    seq: 'Paczki rozjechały się z tablicą, pobieram płótno z tablicy.',
    za_czesto: 'Za dużo paczek naraz, spróbuj za chwilę.',
    pamiec: 'Tablica nie ma pamięci na płótno.',
    nazwa: 'Nazwa rysunku jest niepoprawna (do 16 znaków, bez cudzysłowu i ukośnika).',
    numer: 'Zły numer rysunku.',
    pelne: 'Pamięć rysunków pełna (16 z 16): nadpisz jeden albo usuń.',
    miejsce: 'Za mało miejsca w pamięci plików tablicy.',
    zapis: 'Zapis w pamięci tablicy się nie udał.',
    brak: 'Nie ma takiego rysunku.',
    uszkodzony: 'Plik rysunku jest uszkodzony.',
    paczka: 'Tablica odrzuciła paczkę.',
    za_duze: 'Paczka za duża.',
  };
  const tekstBledu = (kod) => KODY[kod] || 'Tablica odrzuciła polecenie.';

  return { W, H, MAX_PUNKTOW, MAX_PACZKA, KROKI, OP_COFNIJ, OP_PONOW, OP_WYCZYSC, MODEL_PRADU, hex, flagi, paczkaLinii, paczkaProsta, Kolejka,
    sredniaMoc, prad, jasnoscPoLimicie, punktNaPlotnie, kreska, tekstBledu, Pedzel };
})();

// strona
(() => {
  if (typeof document === 'undefined' || !document.getElementById('rys-sek')) return;
  const M = RYS_MODEL;
  const { W, H } = M;
  const IND_RYS = WYBOR.findIndex((w) => w[0] === 'inne.rysowanie');
  const przecinek = (x, d) => x.toFixed(d).replace('.', ',');

  // Numer tej strony (losowy, w telefonie): tablica wpuszcza do rysowania jedną stronę naraz.
  let wlasciciel = 0;
  try { wlasciciel = Number(localStorage.getItem('rysId')) || 0; } catch { /* tryb prywatny bez zapisu */ }
  if (!wlasciciel) {
    const los = new Uint32Array(1);
    crypto.getRandomValues(los);
    wlasciciel = (los[0] % 4294967294) + 1;
    try { localStorage.setItem('rysId', String(wlasciciel)); } catch { /* bez zapisu też działa, numer do końca karty */ }
  }

  const pix = new Uint8Array(W * H * 3);
  const kolejka = new M.Kolejka();
  let sesja = false;          // ta strona rysuje (tablica zaakceptowała start)
  let zajete = false;         // rysuje inny telefon
  let zmiany = false;         // niezapisane zmiany na płótnie
  let wysylanie = false;
  let blad = 0;
  let nazwaPlotna = '';
  let lista = [];             // rysunki z tablicy [{n, nazwa, b, k, m, t}]
  let limitInfo = null;

  // sieć
  async function zapytanie(adres, metoda, tresc) {
    if (typeof pilotWstrzymany !== 'undefined' && pilotWstrzymany) throw new Error('trwa test po wgraniu');
    const opcje = { method: metoda, credentials: 'same-origin', cache: 'no-store', headers: metoda === 'POST' ? { 'X-Pilot': '1' } : {} };
    if (tresc !== undefined) { opcje.body = tresc; opcje.headers['Content-Type'] = typeof tresc === 'string' ? 'text/plain; charset=utf-8' : 'application/octet-stream'; }
    return fetch(adres, opcje);
  }
  const adres = (sciezka, n) => `${sciezka}?o=${wlasciciel}` + (n !== undefined ? `&n=${n}` : '');
  async function json(odp) { try { return await odp.json(); } catch { return { ok: false, kod: 'blad' }; } }

  function komunikat(tekst, zly = true) {
    const e = $('rys-info');
    e.textContent = tekst;
    e.className = zly ? 'komunikat' : 'opis';
    e.hidden = !tekst;
  }

  async function pobierzPlotno() {
    const odp = await zapytanie(adres('/api/plotno'), 'GET');
    if (!odp.ok) { const j = await json(odp); return j; }
    const bajty = new Uint8Array(await odp.arrayBuffer());
    if (bajty.length !== W * H * 3) return { ok: false, kod: 'blad' };
    pix.set(bajty);
    // Kreski narysowane, zanim płótno z tablicy doszło, zostają: rysujemy je na nim ponownie, a potem lecą na tablicę.
    kolejka.zeruj(Number(odp.headers.get('X-Seq')) || 0, true);
    kolejka.odtworz(pix);
    odmaluj();
    return { ok: true };
  }

  // Jedna próba otwarcia sesji naraz; po nieudanej następna najwcześniej po sekundzie (dotyk nie zalewa tablicy zapytaniami).
  let startuje = null, ostatniStart = 0;
  function start() {
    if (sesja) return Promise.resolve(true);
    if (!startuje) {
      ostatniStart = Date.now();
      startuje = otworzSesje().finally(() => { startuje = null; });
    }
    return startuje;
  }
  const mozeStartowac = () => !sesja && !startuje && Date.now() - ostatniStart > 1000;

  async function otworzSesje() {
    if (sesja) return true;
    let odp;
    try { odp = await zapytanie(adres('/api/rysuj/sesja') + '&k=start', 'POST'); } catch { komunikat('Brak połączenia z tablicą.'); return false; }
    const j = await json(odp);
    if (!j.ok) {
      zajete = j.kod === 'zajete';
      komunikat(M.tekstBledu(j.kod));
      pokazStan();
      return false;
    }
    zajete = false;
    sesja = true;
    komunikat('');
    const p = await pobierzPlotno().catch(() => ({ ok: false }));
    if (!p.ok) { sesja = false; komunikat(M.tekstBledu(p.kod)); return false; }
    pokazStan();
    return true;
  }

  async function zakonczSesje() {
    if (!sesja) return;
    await wyslijWszystko();
    try { await zapytanie(adres('/api/rysuj/sesja') + '&k=stop', 'POST'); } catch { /* sesja i tak wygaśnie */ }
    sesja = false;
    komunikat('Zakończono rysowanie. Płótno zostało w tablicy, niezapisany rysunek jest w Szkicu.', false);
    pokazStan();
    odswiezListe();
  }

  // Wysyła paczki po jednej (następna dopiero po odpowiedzi). Zdalne odrzucenia: seq (pobranie płótna), brak sesji.
  async function pompa() {
    if (wysylanie) return;
    if (!sesja) {  // sesja otwiera się w tle; do tego czasu kreski czekają w kolejce, a na ekranie telefonu już są
      if (!kolejka.pusta() && mozeStartowac()) start().then((ok) => { if (ok) pompa(); });
      return;
    }
    wysylanie = true;
    try {
      for (;;) {
        const paczka = kolejka.wez();
        if (!paczka) break;
        let odp;
        try { odp = await zapytanie(adres('/api/rysuj'), 'POST', paczka.bajty); } catch {
          blad++;
          if (blad > 4) { komunikat('Brak połączenia z tablicą. Rysunek na telefonie jest, na tablicy mogą brakować ostatnich kresek.'); break; }
          await new Promise((r) => setTimeout(r, 400 * blad));
          continue;
        }
        blad = 0;
        const j = await json(odp);
        if (j.ok) { kolejka.potwierdz(); continue; }
        if (j.kod === 'za_czesto') { await new Promise((r) => setTimeout(r, 200)); continue; }
        if (j.kod === 'seq' || j.kod === 'brak_sesji') {
          komunikat(M.tekstBledu(j.kod), j.kod !== 'seq');
          kolejka.zeruj(0, true);
          sesja = false;
          if (await start()) komunikat(M.tekstBledu(j.kod), j.kod !== 'seq');
          break;
        }
        if (j.kod === 'zajete') { sesja = false; zajete = true; kolejka.zeruj(0); komunikat(M.tekstBledu(j.kod)); pokazStan(); break; }
        kolejka.zeruj(j.seq || 0);
        komunikat(M.tekstBledu(j.kod));
        break;
      }
    } finally { wysylanie = false; }
  }
  async function wyslijWszystko() {
    for (let i = 0; i < 20 && (!kolejka.pusta() || wysylanie); i++) {
      if (!wysylanie) await pompa();
      else await new Promise((r) => setTimeout(r, 50));
      if (blad > 4) break;
    }
  }

  // płótno
  const cv = $('rys-c'), cx = cv.getContext('2d');
  let rafWisi = false;
  function narysuj() {
    const img = cx.createImageData(W, H), d = img.data;
    for (let i = 0, o = 0; i < pix.length; i += 3, o += 4) { d[o] = pix[i]; d[o + 1] = pix[i + 1]; d[o + 2] = pix[i + 2]; d[o + 3] = 255; }
    cx.putImageData(img, 0, 0);
  }
  function odswiez() {
    if (rafWisi) return;
    rafWisi = true;
    requestAnimationFrame(() => { rafWisi = false; narysuj(); pokazPrad(); pokazStan(); });
  }
  // Kreska od razu, synchronicznie w zdarzeniu dotyku, bez czekania na klatkę ani na sieć: przemalowuje tylko prostokąt
  // odcinka (bez argumentów całe płótno). Pełne odświeżenie z odswiez() robi resztę (miernik prądu, stan).
  function odmaluj(x0, y0, x1, y1, rozm) {
    if (x0 === undefined) { narysuj(); odswiez(); return; }
    const r = rozm + 1;
    const xa = Math.max(0, Math.min(x0, x1) - r), ya = Math.max(0, Math.min(y0, y1) - r);
    const xb = Math.min(W, Math.max(x0, x1) + r + 1), yb = Math.min(H, Math.max(y0, y1) + r + 1);
    const w = xb - xa, h = yb - ya;
    if (w <= 0 || h <= 0) return;
    const img = cx.createImageData(w, h), d = img.data;
    for (let y = 0, o = 0; y < h; y++) {
      for (let x = 0, i = ((ya + y) * W + xa) * 3; x < w; x++, i += 3, o += 4) { d[o] = pix[i]; d[o + 1] = pix[i + 1]; d[o + 2] = pix[i + 2]; d[o + 3] = 255; }
    }
    cx.putImageData(img, xa, ya);
  }

  // prąd: tylko ostrzeżenie i miernik
  function pokazPrad() {
    const s = stan || {};
    const limit = s.limitPradu > 0 ? s.limitPradu : 3.5;
    const jasn = s.jasnoscZadana > 0 ? s.jasnoscZadana : 60;
    const moc = M.sredniaMoc(pix);
    const a = M.prad(moc, jasn);
    const jOgr = M.jasnoscPoLimicie(moc, jasn, limit);
    const ogr = jOgr < jasn;
    $('rys-p-prad').textContent = przecinek(a, 1) + ' A' + (ogr ? ' (po limicie ' + przecinek(M.prad(moc, jOgr), 1) + ' A)' : '');
    $('rys-p-jasn').textContent = Math.round(jasn) + '%' + (ogr ? ' (limit: ' + przecinek(jOgr, 1) + '%)' : '');
    const pasek = $('rys-m-pasek');
    pasek.style.width = Math.min(100, a / 4 * 100) + '%';
    pasek.className = ogr ? 'duzo' : '';
    $('rys-m-limit').style.left = Math.min(100, limit / 4 * 100) + '%';
    const o = $('rys-p-ostrz');
    o.hidden = !ogr;
    if (ogr) {
      o.textContent = 'Za dużo jasnych diod: przy jasności ' + Math.round(jasn) + '% rysunek brałby ok. ' + przecinek(a, 1) + ' A. Limit prądu to ' + przecinek(limit, 1) +
        ' A, więc tablica przyciemni CAŁY rysunek do ' + przecinek(jOgr, 1) + '% (nie tylko białe miejsca). Ciemniejsze kolory albo mniej wypełnienia: obraz zostanie jaśniejszy.';
    }
    const bialy = Math.floor((limit - M.MODEL_PRADU.spoczynek) / M.MODEL_PRADU.pelnaBiel * 1000) / 10;
    $('rys-p-info').textContent = 'Cały ekran biały tablica pokaże najwyżej z jasnością ' + przecinek(bialy, 1) + '% (limit ' + przecinek(limit, 1) +
      ' A). Szacunek z modelu, nie pomiar: ' + przecinek(M.MODEL_PRADU.spoczynek, 1) + ' A pusty, ' + M.MODEL_PRADU.pelnaBiel + ' A pełna biel.';
    $('rys-fs-t').textContent = przecinek(a, 1) + ' A' + (ogr ? ', przyciemni do ' + Math.round(jOgr) + '%' : ', bez limitu');
  }

  // stan sesji i tablicy
  function pokazStan() {
    const s = stan || {};
    const inny = zajete || (s.rysS === 1 && !sesja);
    const cofniec = sesja && s.rysK >= 0 ? s.rysK : 0;
    $('rys-cofnij').disabled = !sesja;
    $('rys-ponow').disabled = !sesja;
    $('rys-kroki').textContent = sesja ? 'Do cofnięcia: ' + cofniec + ' z ' + M.KROKI : '';
    $('rys-zajete').hidden = !inny;
    $('rys-zajete').textContent = 'Rysuje inny telefon. Możesz obejrzeć rysunki z listy, ale rysować będzie można, gdy tamten skończy (najpóźniej po 10 minutach bez rysowania).';
    $('rys-stage').style.opacity = inny ? '.45' : '1';
    $('rys-zakoncz').hidden = !sesja;
    $('rys-odczyt-zmiany').textContent = !sesja ? 'nie rysujesz' : zmiany ? 'niezapisane zmiany' : 'bez zmian';
    const na = s.ekran === 12;
    $('rys-baner').className = na ? 'baner' : 'baner szary';
    $('rys-baner').textContent = na
      ? 'Na tablicy jest RYSOWANIE.' + (s.wyborCzas === IND_RYS && s.wyborCzasDo > s.teraz ? ' Do ' + godzina.format(s.wyborCzasDo) + ', potem wraca do poprzedniego ekranu.' : ' Na stałe (po restarcie wraca).')
      : 'Rysunek jest na płótnie tablicy tylko wtedy, gdy ktoś rysuje. Tablica go nie pokazuje: wybierz czas nad listą ekranów i dotknij "Pokaż rysunek na tablicy".';
    $('rys-plan').hidden = !na;
    $('rys-tryb-opis').textContent = tryb === 0
      ? 'Na stałe: tablica pokazuje ZAPISANY rysunek (z listy niżej) i po restarcie sama go wczytuje.'
      : 'Rysunek pokaże się na ' + (tryb === 15 ? '15 minut' : tryb === 60 ? '1 godzinę' : '3 godziny') + ' (także niezapisany), potem tablica wróci do poprzedniego ekranu.';
  }

  // układ: zwykły i pełny ekran z obrotem
  let pelny = false, obrot = true, siatka = true, skala = 3, rotAkt = false, rect = null;
  const stage = $('rys-stage'), box = $('rys-box'), sg = $('rys-siatka');
  function rysujSiatke() {
    const g = sg.getContext('2d');
    g.clearRect(0, 0, 1024, 512);
    g.lineWidth = 2;
    for (let x = 0; x <= W; x++) { g.strokeStyle = x % 8 === 0 ? 'rgba(255,255,255,.34)' : 'rgba(255,255,255,.13)'; g.beginPath(); g.moveTo(x * 8, 0); g.lineTo(x * 8, 512); g.stroke(); }
    for (let y = 0; y <= H; y++) { g.strokeStyle = y % 8 === 0 ? 'rgba(255,255,255,.34)' : 'rgba(255,255,255,.13)'; g.beginPath(); g.moveTo(0, y * 8); g.lineTo(1024, y * 8); g.stroke(); }
  }
  function uklad() {
    rect = null;
    const wys = window.innerHeight > window.innerWidth;
    rotAkt = pelny && obrot && wys;
    const bw = box.clientWidth || 300, bh = pelny ? box.clientHeight : 1e9;
    const lw = rotAkt ? H : W, lh = rotAkt ? W : H;
    skala = Math.max(1, Math.min((bw - 2) / lw, (bh - 2) / lh));
    stage.style.width = (lw * skala + 2) + 'px';
    stage.style.height = (lh * skala + 2) + 'px';
    for (const el of [cv, sg]) {
      el.style.width = (W * skala) + 'px';
      el.style.height = (H * skala) + 'px';
      el.style.transform = rotAkt ? 'translate(' + (H * skala) + 'px,0) rotate(90deg)' : 'none';
      el.style.left = '1px';
      el.style.top = '1px';
    }
    sg.classList.toggle('wyl', !siatka);
    $('rys-fs-siatka').setAttribute('aria-pressed', String(siatka));
    $('rys-fs-obroc').setAttribute('aria-pressed', String(obrot));
    $('rys-fs-obroc').hidden = !wys;
  }
  function pelnyEkran(on) {
    pelny = on;
    $('rys-studio').classList.toggle('fs', on);
    document.body.classList.toggle('blok', on);
    if (on) window.scrollTo(0, 0);
    uklad();
    odswiez();
  }
  $('rys-fs-otworz').addEventListener('click', async () => { if (await start()) pelnyEkran(true); });
  $('rys-fs-zamknij').addEventListener('click', () => pelnyEkran(false));
  $('rys-fs-obroc').addEventListener('click', () => { obrot = !obrot; uklad(); });
  $('rys-fs-siatka').addEventListener('click', () => { siatka = !siatka; $('rys-siatka-chk').checked = siatka; uklad(); });
  $('rys-siatka-chk').addEventListener('change', (e) => { siatka = e.target.checked; uklad(); });
  window.addEventListener('resize', uklad);
  window.addEventListener('orientationchange', () => setTimeout(uklad, 150));

  // narzędzia
  const KOLORY = [['czerwony', '#ff2a2a'], ['pomarańczowy', '#ff8a1a'], ['żółty', '#ffd400'], ['limonkowy', '#a6ff2a'], ['zielony', '#39ff6a'], ['turkusowy', '#19e6c8'],
    ['błękitny', '#8ff0ff'], ['niebieski', '#3a6bff'], ['fioletowy', '#9a4bff'], ['magenta', '#ff3df0'], ['różowy', '#ff8fb8'], ['biały', '#ffffff'], ['szary', '#808080'], ['brązowy', '#8a4b1a']];
  let kolor = KOLORY[0][1], grub = 3, gumka = false;
  const pal = $('rys-pal');
  for (const [nazwa, h] of KOLORY) {
    const b = document.createElement('button');
    b.type = 'button'; b.className = 'sw'; b.style.background = h; b.dataset.h = h;
    b.setAttribute('aria-label', nazwa);
    b.setAttribute('aria-pressed', String(h === kolor));
    b.addEventListener('click', () => { kolor = h; gumka = false; zaznacz(); });
    pal.append(b);
  }
  const wl = document.createElement('label');
  wl.className = 'sw wlasny';
  wl.setAttribute('aria-label', 'własny kolor');
  const wi = document.createElement('input');
  wi.type = 'color'; wi.value = '#ff7a00';
  wi.addEventListener('input', () => { kolor = wi.value; gumka = false; zaznacz(); });
  wl.append(wi);
  pal.append(wl);
  function zaznacz() {
    for (const b of pal.querySelectorAll('button.sw')) b.setAttribute('aria-pressed', String(!gumka && b.dataset.h === kolor));
    for (const b of $('rys-narz').querySelectorAll('[data-g]')) b.setAttribute('aria-pressed', String(Number(b.dataset.g) === grub));
    $('rys-gumka').setAttribute('aria-pressed', String(gumka));
  }
  for (const b of $('rys-narz').querySelectorAll('[data-g]')) b.addEventListener('click', () => { grub = Number(b.dataset.g); zaznacz(); });
  $('rys-gumka').addEventListener('click', () => { gumka = !gumka; zaznacz(); });
  zaznacz();

  async function operacja(op) {
    if (!(await start())) return;
    kolejka.operacja(op);
    zmiany = true;
    if (op === M.OP_WYCZYSC) { pix.fill(0); odswiez(); }
    await wyslijWszystko();
    if (op !== M.OP_WYCZYSC) await pobierzPlotno().catch(() => {});
  }
  // Cofnięcie i ponowienie liczy tablica (kolejka kroków jest u niej), więc po paczce pobieramy płótno.
  $('rys-cofnij').addEventListener('click', () => operacja(M.OP_COFNIJ));
  $('rys-ponow').addEventListener('click', () => operacja(M.OP_PONOW));
  let wyczyscTimer = 0;
  $('rys-wyczysc').addEventListener('click', () => {
    const b = $('rys-wyczysc');
    if (!b.classList.contains('potw')) {
      b.classList.add('potw'); b.textContent = 'Na pewno?';
      wyczyscTimer = setTimeout(() => { b.classList.remove('potw'); b.textContent = 'Wyczyść'; }, 3000);
      return;
    }
    clearTimeout(wyczyscTimer);
    b.classList.remove('potw'); b.textContent = 'Wyczyść';
    operacja(M.OP_WYCZYSC);
  });

  // pociągnięcia: Pointer Events (iOS Safari 13+), a bez nich zdarzenia dotyku. Kreska rysuje się lokalnie od razu
  // w zdarzeniu, niezależnie od sieci; paczki idą w tle co 60 ms (limit tablicy: 20 na sekundę), pierwsza od razu.
  let flushT = 0;
  const pedzel = new M.Pedzel({
    pix, kolejka,
    parametry: () => ({ gumka, grubosc: grub, rgb: M.hex(kolor) }),
    maluj: odmaluj,
    zmiana: () => { zmiany = true; },
    odswiez,
  });
  // Prostokąt sceny liczymy raz na dotknięcie (nie przy każdym punkcie: getBoundingClientRect wymusza układ strony).
  function punktZ(x, y) {
    const r = rect || (rect = stage.getBoundingClientRect());
    return M.punktNaPlotnie(x - r.left - 1, y - r.top - 1, skala, rotAkt);
  }
  function dotkniecie(x, y) {
    rect = null;
    if (zajete && !sesja) { start(); return false; }  // ktoś inny rysuje: tylko próba otwarcia sesji
    pedzel.poczatek(punktZ(x, y));
    if (!sesja) start().then((ok) => { if (ok) pompa(); });
    clearInterval(flushT);
    flushT = setInterval(pompa, 60);
    pompa();
    return true;
  }
  function przesuniecie(x, y) {
    const p = punktZ(x, y);
    $('rys-odczyt-poz').textContent = 'dioda x ' + p[0] + ', y ' + p[1];
    if (pedzel.rysuje) pedzel.ruch(p);
  }
  function koniecRysowania() {
    if (!pedzel.rysuje) return;
    pedzel.koniec();
    clearInterval(flushT);
    pompa();
  }
  if (window.PointerEvent) {
    stage.addEventListener('pointerdown', (ev) => {
      if (ev.pointerType === 'mouse' && ev.button !== 0) return;
      ev.preventDefault();
      if (dotkniecie(ev.clientX, ev.clientY)) {
        try { stage.setPointerCapture(ev.pointerId); } catch { /* Safari bez przechwycenia też działa */ }
      }
    });
    stage.addEventListener('pointermove', (ev) => {
      if (pedzel.rysuje) ev.preventDefault();
      const lista2 = pedzel.rysuje && ev.getCoalescedEvents ? ev.getCoalescedEvents() : [];
      for (const e of (lista2.length ? lista2 : [ev])) przesuniecie(e.clientX, e.clientY);
    });
    stage.addEventListener('pointerup', koniecRysowania);
    stage.addEventListener('pointercancel', koniecRysowania);
  } else {
    stage.addEventListener('touchstart', (ev) => { const t = ev.changedTouches[0]; if (t) dotkniecie(t.clientX, t.clientY); });
    stage.addEventListener('touchmove', (ev) => { for (const t of ev.changedTouches) przesuniecie(t.clientX, t.clientY); });
    stage.addEventListener('touchend', koniecRysowania);
    stage.addEventListener('touchcancel', koniecRysowania);
  }
  // Safari: bez tego strona potrafi się przewijać albo powiększać mimo touch-action: none.
  for (const t of ['touchstart', 'touchmove']) stage.addEventListener(t, (e) => e.preventDefault(), { passive: false });
  for (const t of ['gesturestart', 'gesturechange', 'contextmenu', 'dblclick']) stage.addEventListener(t, (e) => e.preventDefault());
  document.addEventListener('touchmove', (e) => { if (pelny && !e.target.closest('.pal')) e.preventDefault(); }, { passive: false });
  // Pasek adresu Safari chowa się i wraca: układ liczymy od nowa także przy zmianie widocznego obszaru.
  if (window.visualViewport) window.visualViewport.addEventListener('resize', () => { rect = null; uklad(); });
  // galeria: lista z tablicy, zapis, otwarcie, usunięcie
  async function odswiezListe() {
    try {
      const odp = await zapytanie('/api/rysunki', 'GET');
      if (!odp.ok) return;
      const j = await odp.json();
      lista = j.r || [];
      limitInfo = j;
      pokazListe();
    } catch { /* lista odświeży się przy następnej okazji */ }
  }
  const blokKB = (b) => Math.ceil(b / 4096) * 4;
  let usunPotw = -1;
  function przycisk(tekst, fn, klasa) {
    const b = document.createElement('button');
    b.type = 'button'; b.textContent = tekst;
    if (klasa) b.className = klasa;
    b.addEventListener('click', fn);
    return b;
  }
  function pokazListe() {
    const L = $('rys-lista');
    L.replaceChildren();
    for (const r of lista) {
      const d = document.createElement('div');
      d.className = 'rys';
      const n = document.createElement('div');
      n.className = 'nazwa';
      n.textContent = (r.n ? '#' + r.n + ' ' : 'Szkic: ') + (r.n ? r.nazwa : r.nazwa) + (limitInfo && limitInfo.pin === r.n ? ' (na stałe)' : '');
      const m = document.createElement('div');
      m.className = 'meta';
      m.textContent = przecinek(r.b / 1024, 1) + ' KB (' + (r.m === 1 ? 'paleta + RLE' : 'surowy RGB') + ', ' + r.k + ' kol.), w pamięci plików ' + blokKB(r.b) + ' KB' +
        (r.t > 1e9 ? ', ' + dzien.format(r.t * 1000) + ' ' + godzina.format(r.t * 1000) : '');
      const a = document.createElement('div');
      a.className = 'akcje';
      a.append(
        przycisk('Otwórz', () => otworz(r)),
        przycisk('Na tablicę', () => naTablice(r)),
        przycisk(usunPotw === r.n ? 'Na pewno?' : 'Usuń', () => usun(r), 'ostrozny' + (usunPotw === r.n ? ' potw' : '')),
      );
      d.append(n, m, a);
      L.append(d);
    }
    const zapisane = lista.filter((r) => r.n > 0);
    const razem = lista.reduce((s, r) => s + r.b, 0), blok = lista.reduce((s, r) => s + blokKB(r.b), 0);
    $('rys-lista-suma').textContent = 'Zapisane: ' + zapisane.length + ' z ' + (limitInfo ? limitInfo.max : 16) + ' (plus Szkic). Razem ' + przecinek(razem / 1024, 1) +
      ' KB, w pamięci plików z zaokrągleniem do bloków 4 KB: ' + blok + ' KB.' + (limitInfo ? ' Wolne w pamięci tablicy: ' + Math.floor(limitInfo.wolne / 1024) + ' KB.' : '');
    const sel = $('rys-gdzie');
    const poprzedni = sel.value;
    sel.replaceChildren();
    const pelne = zapisane.length >= (limitInfo ? limitInfo.max : 16);
    const nowy = document.createElement('option');
    nowy.value = '0';
    nowy.textContent = pelne ? 'Pełno: nadpisz jeden' : 'Nowy';
    nowy.disabled = pelne;
    sel.append(nowy);
    for (const r of zapisane) {
      const op = document.createElement('option');
      op.value = String(r.n);
      op.textContent = 'Nadpisz #' + r.n + ' ' + r.nazwa;
      sel.append(op);
    }
    sel.value = [...sel.options].some((o) => o.value === poprzedni && !o.disabled) ? poprzedni : (pelne && zapisane.length ? String(zapisane[0].n) : '0');
  }
  async function otworz(r) {
    if (zmiany && $('rys-info').dataset.otw !== String(r.n)) {
      $('rys-info').dataset.otw = String(r.n);
      komunikat('Masz niezapisane zmiany. Dotknij "Otwórz" jeszcze raz, żeby je porzucić i otworzyć: ' + r.nazwa + '.');
      return;
    }
    $('rys-info').dataset.otw = '';
    if (!(await start())) return;
    await wyslijWszystko();
    const odp = await zapytanie(adres('/api/rysunki/otworz', r.n), 'POST');
    const j = await json(odp);
    if (!j.ok) { komunikat(M.tekstBledu(j.kod)); return; }
    const p = await pobierzPlotno().catch(() => ({ ok: false }));
    if (!p.ok) { komunikat(M.tekstBledu(p.kod)); return; }
    zmiany = false;
    nazwaPlotna = r.nazwa;
    komunikat('Otwarto: ' + r.nazwa + ' (historia cofania wyczyszczona).', false);
  }
  async function usun(r) {
    if (usunPotw !== r.n) {
      usunPotw = r.n;
      pokazListe();
      setTimeout(() => { if (usunPotw === r.n) { usunPotw = -1; pokazListe(); } }, 3000);
      return;
    }
    usunPotw = -1;
    const odp = await zapytanie(adres('/api/rysunki/usun', r.n), 'POST');
    const j = await json(odp);
    komunikat(j.ok ? 'Usunięto: ' + r.nazwa + '.' : M.tekstBledu(j.kod), !j.ok);
    odswiezListe();
  }
  $('rys-zapisz').addEventListener('click', async () => {
    if (!(await start())) return;
    await wyslijWszystko();
    const nazwa = ($('rys-nazwa').value || nazwaPlotna || 'Bez nazwy').slice(0, 16);
    $('rys-zapisz').disabled = true;
    komunikat('Zapisuję w pamięci tablicy...', false);
    try {
      const odp = await zapytanie(adres('/api/rysunki/zapisz', Number($('rys-gdzie').value)), 'POST', nazwa);
      const j = await json(odp);
      if (!j.ok) { komunikat(M.tekstBledu(j.kod)); return; }
      zmiany = false;
      nazwaPlotna = nazwa;
      komunikat('Zapisano "' + nazwa + '" jako #' + j.n + '. Zapis trwa chwilę, tablica rysuje dalej.', false);
      odswiezListe();
    } catch { komunikat('Brak połączenia z tablicą.'); } finally { $('rys-zapisz').disabled = false; pokazStan(); }
  });
  $('rys-zakoncz').addEventListener('click', zakonczSesje);

  // co pokazuje tablica
  // Na stałe: zapisany rysunek (n) wczytuje się do osobnego bufora w tablicy i dopiero wtedy kafel jest dostępny.
  async function pokazNaTablicy(slot) {
    if (tryb === 0) {
      let n = slot;
      if (n === undefined) n = stan && stan.rysP > 0 ? stan.rysP : (lista.find((r) => r.n > 0) || {}).n;
      if (!n) { komunikat('Na stałe da się pokazać tylko zapisany rysunek (po restarcie tablica wczytuje go z pamięci plików). Zapisz rysunek albo wybierz 15 min, 1 h lub 3 h.'); return false; }
      const odp = await zapytanie(adres('/api/rysunki/stale', n), 'POST');
      const j = await json(odp);
      if (!j.ok) { komunikat(M.tekstBledu(j.kod)); return false; }
    } else if (!sesja && !(await start())) {
      return false;  // na czas pokazujemy bieżące płótno, a ono istnieje tylko w sesji
    } else {
      await wyslijWszystko();
    }
    komunikat('');
    await polecenie('wybor', IND_RYS, tryb);
    odswiezListe();
    return true;
  }
  async function naTablice(r) {
    if (tryb === 0) { await pokazNaTablicy(r.n); return; }
    await otworz(r);
    if (!zmiany) await pokazNaTablicy();
  }
  $('rys-pokaz').addEventListener('click', () => pokazNaTablicy());
  $('rys-plan').addEventListener('click', () => polecenie('plan'));
  for (const b of document.querySelectorAll('.tryb button')) b.addEventListener('click', () => setTimeout(pokazStan, 0));

  // Kafel RYSOWANIE na liście ekranów: otwiera sekcję i pokazuje rysunek w wybranym czasie (pilot.js, wybierz()).
  window.RYS_KAFEL = async () => {
    $('rys-sek').open = true;
    $('rys-sek').scrollIntoView({ block: 'start' });
    return pokazNaTablicy();
  };

  $('rys-sek').addEventListener('toggle', () => {
    if (!$('rys-sek').open) return;
    uklad();
    odswiezListe();
    start();
  });
  // Stan tablicy (rysS, rysK, ekran) przychodzi razem ze stanem pilota: odświeżamy ekran sekcji po każdym.
  setInterval(() => { if ($('rys-sek').open && !document.hidden) { pokazPrad(); pokazStan(); } }, 3000);

  rysujSiatke();
  uklad();
  narysuj();
  pokazStan();
})();
