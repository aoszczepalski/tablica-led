  renderVals() {
    const L = this.core();
    const R = L.RAD;
    const BLUE = '#5ab4ff', WHITE = '#e6e6e6', GRAY = '#7a7a7a', DIM = '#4a4a4a', SEP = '#262626', GREEN = '#39ff6a', YEL = '#ffc400', RED = '#ff3b2f', ORG = '#ff9f43';
    const LAT = 52.23, LON = 21.01;
    const now = new Date();
    const offs = { 'dzis': 0, '+4 dni': 4, '+8 dni': 8, '+11 dni': 11, '+15 dni': 15, '+22 dni': 22 };
    const off = offs[this.props.dzien ?? 'dzis'] ?? 0;
    const pick = this.props.godzina ?? '23:14';
    const [hh, mm] = pick.split(':').map(Number);
    const ev = new Date(now.getFullYear(), now.getMonth(), now.getDate() + off - (hh < 12 ? 0 : 0));
    const nightStart = new Date(ev.getFullYear(), ev.getMonth(), ev.getDate());
    const mon = nightStart.getMonth();
    const tz = (mon >= 3 && mon <= 9) ? 120 : 60;
    const utcAt = (minFrom18) => Date.UTC(nightStart.getFullYear(), nightStart.getMonth(), nightStart.getDate()) + (18 * 60 + minFrom18 - tz) * 60000;
    const tMin = (hh < 12 ? hh + 24 : hh) * 60 + mm - 18 * 60;
    const nowMs = utcAt(tMin);
    const locHM = (ms) => L.hm(((ms / 60000 + tz) % 1440 + 1440) % 1440);

    // --- pogoda: prognoza godzinowa 18:00-07:00 (13 punktow), scenariusze przykladowe ---
    const S = {
      pogodnie:      { low: [0], mid: [0], high: [5, 5, 0], T: [0, -1, -2, -3, -4, -4, -5, -5, -6, -6, -6, -6, -6, -5], Td: [-9, -9, -9, -9, -9, -8, -8, -8, -8, -8, -8, -8, -8, -8], w: [2], g: [4], jet: [22], aod: [0.07] },
      cirrusy:       { low: [0], mid: [10], high: [40, 60, 75, 80, 80, 80, 70, 70, 60, 60, 50, 50, 50, 40], T: [1, 0, 0, -1, -1, -2, -2, -2, -3, -3, -3, -3, -3, -3], Td: [-6], w: [3], g: [7], jet: [48], aod: [0.12] },
      mgla:          { low: [0, 0, 0, 0, 0, 0, 10, 40, 80, 90, 90, 90, 90, 90], mid: [0], high: [0], T: [3, 2, 1, 1, 0, 0, -1, -1, -1, -1, -1, -1, -1, -1], Td: [-1, -1, -1, -1, -1, -1, -1.5, -1.5, -1.5, -1.5, -1.5, -1.5, -1.5, -1.5], w: [1], g: [2], jet: [18], aod: [0.25] },
      przejasnienia: { low: [95, 95, 90, 90, 85, 80, 70, 40, 15, 5, 5, 5, 5, 10], mid: [40, 40, 30, 20, 10, 5, 0], high: [10], T: [2, 2, 1, 1, 0, 0, -1, -2, -3, -3, -4, -4, -4, -4], Td: [-1, -1, -2, -2, -3, -3, -4, -5, -6, -6, -6, -6, -6, -6], w: [5, 5, 4, 4, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2], g: [11, 10, 9, 8, 7, 6, 5, 4, 4, 4, 4, 4, 4, 4], jet: [32], aod: [0.06] },
      pochmurno:     { low: [95], mid: [70], high: [50], T: [3], Td: [1], w: [4], g: [8], jet: [35], aod: [0.2] },
      deszcz:        { low: [100], mid: [90], high: [70], T: [4], Td: [3.5], w: [6], g: [12], jet: [40], aod: [0.15], pr: [1.2] },
      snieg:         { low: [100], mid: [95], high: [80], T: [-2], Td: [-2.5], w: [4], g: [8], jet: [30], aod: [0.15], pr: [0.8] }
    };
    const sc = S[this.props.pogoda ?? 'pogodnie'] || S.pogodnie;
    const at = (arr, m) => { if (arr.length === 1) return arr[0]; const x = Math.max(0, Math.min(arr.length - 1.001, m / 60)); const i = Math.floor(x), f = x - i; const a = arr[Math.min(i, arr.length - 1)], b = arr[Math.min(i + 1, arr.length - 1)]; return a + (b - a) * f; };
    const rh = (T, Td) => Math.min(100, 100 * Math.exp(17.625 * Td / (243.04 + Td)) / Math.exp(17.625 * T / (243.04 + T)));

    // --- Ksiezyc: pozycja, faza, orientacja ---
    const mpos = (ms) => L.moonPos(ms);
    const sun = (ms) => L.sunAlt(LAT, LON, ms);
    const moonAlt = (ms) => { const p = mpos(ms); return L.altOf(p.ra, p.dec, LAT, LON, ms).alt; };
    const mp = mpos(nowMs), sp = sun(nowMs);
    const sDec = sp.dec * R, sRa = sp.ra;
    const cosE = Math.sin(sDec) * Math.sin(mp.dec) + Math.cos(sDec) * Math.cos(mp.dec) * Math.cos(sRa - mp.ra);
    const El = Math.acos(Math.max(-1, Math.min(1, cosE)));
    const iA = Math.PI - El;
    const illum = (1 + Math.cos(iA)) / 2;
    const chi = Math.atan2(Math.cos(sDec) * Math.sin(sRa - mp.ra), Math.sin(sDec) * Math.cos(mp.dec) - Math.cos(sDec) * Math.sin(mp.dec) * Math.cos(sRa - mp.ra));
    const mAlt = L.altOf(mp.ra, mp.dec, LAT, LON, nowMs);
    const q = Math.atan2(Math.sin(mAlt.H), Math.tan(LAT * R) * Math.cos(mp.dec) - Math.sin(mp.dec) * Math.cos(mAlt.H));
    const pPh = L.moonPhase(nowMs);
    const waxing = pPh < 0.5;

    if (!this._alb) { const b = atob(this.ALB); const a = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) a[i] = b.charCodeAt(i); this._alb = a; }
    const alb = this._alb, N = 96;
    const sampleA = (tx, ty) => { const x = Math.max(0, Math.min(N - 1, Math.floor((tx + 1) / 2 * N))), y = Math.max(0, Math.min(N - 1, Math.floor((ty + 1) / 2 * N))); return alb[y * N + x] / 255; };
    const fb = L.make(128, 64);
    const cx = 16, cy = 16, r = 15.5;
    const bA = chi - q;
    const bx = -Math.sin(bA), by = -Math.cos(bA);
    const si = Math.sin(iA), ci = Math.cos(iA);
    const es = illum < 0.4 ? 0.03 : 0;
    const SSN = 4;
    for (let py = 0; py < 33; py++) for (let px = 0; px < 33; px++) {
      let acc = 0, n = 0;
      for (let sy = 0; sy < SSN; sy++) for (let sx = 0; sx < SSN; sx++) {
        const X = (px + (sx + 0.5) / SSN - cx) / r, Y = (py + (sy + 0.5) / SSN - cy) / r;
        const rr = X * X + Y * Y; if (rr >= 1) continue;
        n++;
        const nz = Math.sqrt(1 - rr);
        const rho = Math.sqrt(rr), phi = Math.atan2(-X, -Y), th = phi + q;
        const a = sampleA(-rho * Math.sin(th), -rho * Math.cos(th));
        const mu0 = (X * bx + Y * by) * si + nz * ci;
        let v;
        if (mu0 > 0) { v = a * 2 * mu0 / (mu0 + nz); v = Math.min(1, v * (0.75 + 0.25 * Math.min(1, mu0 * 4))); }
        else v = a * es;
        acc += v;
      }
      if (!n) continue;
      const cov = n / (SSN * SSN);
      const v = acc / (SSN * SSN);
      if (v < 0.035) { if (es > 0) { const e = Math.round(9 + 30 * Math.min(1, v / Math.max(0.01, es))) ; const h2 = e.toString(16).padStart(2, '0'); L.set(fb, px, py, '#' + h2 + h2 + (e + 6).toString(16).padStart(2, '0')); } continue; }
      const g = Math.pow(v, 0.85);
      const hex = (k) => Math.round(Math.min(255, k)).toString(16).padStart(2, '0');
      L.set(fb, px, py, '#' + hex(250 * g) + hex(242 * g) + hex(214 * g));
    }
    let nm;
    if (illum < 0.03) nm = 'NOW'; else if (illum > 0.97) nm = 'PELNIA'; else if (illum < 0.42) nm = 'SIERP'; else if (illum < 0.58) nm = 'KWADRA'; else nm = 'GARB';
    const cl = (y, t, c) => { const w = L.textW(t, L.F3); L.text(fb, Math.max(0, Math.round(cx - w / 2)), y, t, L.F3, c); };
    cl(35, nm, WHITE);
    cl(41, Math.round(illum * 100) + '% ' + (illum > 0.97 || illum < 0.03 ? '' : (waxing ? 'ROSN' : 'MAL')), '#d8cf9a');
    // wschod / zachod Ksiezyca
    let ev2 = null, up = moonAlt(nowMs) > 0.13, prevA = null;
    for (let m = 0; m <= 26 * 60; m += 6) { const a = moonAlt(nowMs + m * 60000); if (prevA !== null && ((prevA > 0.13) !== (a > 0.13))) { ev2 = nowMs + m * 60000; break; } prevA = a; }
    const mT = ev2 ? locHM(ev2) : '--:--';
    const tw = L.textW(mT, L.F3) + 7;
    const mx = Math.round(cx - tw / 2);
    L.arrow(fb, mx, 48, up ? -1 : 1, GREEN, ORG, GRAY);
    L.text(fb, mx + 7, 47, mT, L.F3, up ? ORG : GREEN);

    // --- prawa kolumna ---
    const X0 = 37;
    L.text(fb, X0, 0, L.hm((hh * 60 + mm)), L.F5, BLUE);
    L.text(fb, X0 + L.textW(L.hm((hh * 60 + mm)), L.F5) + 2, 2, ':' + String(now.getSeconds()).padStart(2, '0'), L.F3, '#3a7fc0');   // sekundnik
    const T = at(sc.T, tMin), Td = at(sc.Td, tMin);
    const tS = Math.round(T) + '°';
    L.textR(fb, 127, 0, tS, L.F5, WHITE);
    const thX = 127 - L.textW(tS, L.F5) - 8;
    L.icon(fb, thX, 0, Math.round(T) < 0 ? 'thermc' : 'therm');   // ponizej 0 st. termometr na niebiesko
    // ikona obecnej pogody (noc) tuz przy termometrze
    {
      const lo0 = at(sc.low, tMin) / 100, mi0 = at(sc.mid, tMin) / 100, hi0 = at(sc.high, tMin) / 100;
      const eff0 = 1 - (1 - lo0) * (1 - 0.85 * mi0) * (1 - 0.45 * hi0);
      const dm0 = T - Td, h0 = rh(T, Td), pr0 = at(sc.pr || [0], tMin);
      const wi = pr0 > 0.1 ? (T <= 0.5 ? 'snow' : 'rain') : (dm0 < 1.5 && h0 > 90) ? 'fog' : eff0 < 0.2 ? 'moon' : eff0 < 0.6 ? 'npart' : 'cloud';
      L.icon(fb, thX - 9, 0, wi);
    }

    // ocena dla minuty m (od 18:00)
    const rate = (m) => {
      const lo = at(sc.low, m) / 100, mi = at(sc.mid, m) / 100, hi = at(sc.high, m) / 100;
      const eff = 1 - (1 - lo) * (1 - 0.85 * mi) * (1 - 0.45 * hi);
      const t = at(sc.T, m), td = at(sc.Td, m), h = rh(t, td), dm = t - td;
      const fog = dm < 1.5 && h > 90;
      const cS = eff < 0.1 ? 5 : eff < 0.25 ? 4 : eff < 0.45 ? 3 : eff < 0.7 ? 2 : 1;
      let tr = 5; if (h > 90) tr -= 2; else if (h > 80) tr -= 1; if (hi > 0.3) tr -= 1; const ao = at(sc.aod, m); if (ao > 0.5) tr -= 2; else if (ao > 0.25) tr -= 1; tr = Math.max(1, tr);
      const j = at(sc.jet, m); let se = j > 45 ? 2 : j > 35 ? 3 : j > 25 ? 4 : 5; if (at(sc.g, m) > 10) se -= 1; if (at(sc.w, m) > 6) se -= 1; se = Math.max(1, se);
      const ms = utcAt(m);
      const ma = moonAlt(ms);
      const il = illum;
      const dark = ma < 0 || il < 0.25 ? 1 : il < 0.6 ? 0.5 : 0;
      let pts = cS * 1.2 + (tr - 1) / 4 * 2 + (se - 1) / 4 * 2;
      if (dm < 1.5) pts -= 3; else if (dm < 3) pts -= 1.5;
      if (eff >= 0.7 || fog) pts = Math.min(pts, 2);
      return { eff, lo, mi, hi, h, dm, fog, cS, tr, se, pts: Math.max(0, Math.min(10, pts)), sunA: sun(ms).alt, ma };
    };
    const cur = rate(tMin);
    const col = (k) => k >= 4 ? GREEN : k >= 3 ? YEL : RED;
    const row = (y, lab, val, c) => { L.text(fb, X0, y, lab, L.F3, GRAY); L.textR(fb, 127, y, val, L.F3, c); };
    // chmury + slupki warstw (nisk. / sr. / wys.)
    row(9, 'CHMURY', Math.round(cur.eff * 100) + '%', col(cur.cS));
    [[cur.lo, '#8fa3b8'], [cur.mi, '#8fa3b8'], [cur.hi, '#8fa3b8']].forEach((b, i) => {
      const x = 104 + i * 3; L.rect(fb, x, 9, 2, 5, '#1c2026');
      const hgt = Math.round(b[0] * 5); if (hgt) L.rect(fb, x, 14 - hgt, 2, hgt, b[1]);
    });
    row(16, 'WILGOTN.', Math.round(cur.h) + '%', cur.h > 90 ? RED : cur.h > 80 ? YEL : GREEN);
    row(23, 'PKT ROSY', (cur.fog ? 'MGLA ' : '') + Math.round(Td) + '°', cur.dm < 1 ? RED : cur.dm < 3 ? YEL : GREEN);
    row(30, 'SEEING', cur.se + '/5', col(cur.se));
    row(37, 'PRZEJRZ.', cur.tr + '/5', col(cur.tr));
    const p = Math.round(cur.pts);
    const vd = cur.pts >= 8.5 ? ['SWIETNE', GREEN] : cur.pts >= 7 ? ['DOBRE', GREEN] : cur.pts >= 5 ? ['SREDNIE', YEL] : cur.pts >= 3 ? ['SLABE', ORG] : ['ZLE', RED];
    L.icon(fb, X0, 44, 'star');
    L.text(fb, X0 + 9, 44, vd[0], L.F5, vd[1]);
    L.textR(fb, 127, 46, p + '/10', L.F3, vd[1]);
    L.rect(fb, 0, 52, 128, 1, SEP);
    // noc astronomiczna + najlepsze okno
    let a18 = null, b18 = null, ps = null;
    for (let m = -240; m <= 14 * 60; m += 2) { const a = sun(utcAt(m)).alt; if (ps !== null) { if (ps >= -18 && a < -18) a18 = m; if (ps < -18 && a >= -18) b18 = m; } ps = a; }
    let x = L.text(fb, 0, 54, 'NOC ASTR.', L.F3, GRAY) + 3;
    L.text(fb, x, 54, (a18 === null ? '--:--' : locHM(utcAt(a18))) + '-' + (b18 === null ? '--:--' : locHM(utcAt(b18))), L.F3, '#9fb4ff');
    let best = null, run = null;
    for (let m = Math.max(tMin, a18 ?? 0); m <= (b18 ?? 13 * 60); m += 10) {
      const k = rate(m); const ok = k.eff < 0.3 && !k.fog && (k.ma < 0 || illum < 0.4) && k.sunA < -18;
      if (ok) { if (!run) run = [m, m]; run[1] = m; if (!best || run[1] - run[0] > best[1] - best[0]) best = run.slice(); } else run = null;
    }
    x = L.text(fb, 0, 59, 'CIEMNE NIEBO', L.F3, GRAY) + 3;
    if (best && best[1] - best[0] >= 30) L.text(fb, x, 59, locHM(utcAt(best[0])) + '-' + locHM(utcAt(best[1])), L.F3, GREEN);
    else L.text(fb, x, 59, cur.eff >= 0.7 ? 'CHMURY' : (illum > 0.4 ? 'KSIEZYC' : 'BRAK'), L.F3, ORG);
    // prawy dolny rog: wschod i zachod Slonca nadchodzacego dnia
    let sr = null, ss = null, pa = sun(nowMs).alt;
    for (let m = 2; m <= 36 * 60; m += 2) {
      const t = nowMs + m * 60000, a = sun(t).alt;
      if (sr === null && pa < -0.833 && a >= -0.833) sr = t;
      if (sr !== null && pa >= -0.833 && a < -0.833) { ss = t; break; }
      pa = a;
    }
    const sR = sr ? locHM(sr) : '--:--', sS = ss ? locHM(ss) : '--:--';
    const tx = 127 - L.textW(sR, L.F3) + 1;
    L.arrow(fb, tx - 7, 55, 1, '#ffd23f', ORG, GRAY);
    L.text(fb, tx, 54, sR, L.F3, '#ffd23f');
    L.arrow(fb, tx - 7, 60, -1, '#ffd23f', ORG, GRAY);
    L.text(fb, tx, 59, sS, L.F3, ORG);
    return { px: L.runs(fb) };
  }
