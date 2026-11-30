  get SPR() {
    const pad = (rows) => { const w = Math.max(...rows.map((r) => r.length)); return rows.map((r) => r.padEnd(w, '.')); };
    return {
      // renifer (zwrocony w prawo), dwie klatki galopu; N = nos Rudolfa (u pierwszego), k = zwykly nos
      RD0: pad([
        '........K.K.',
        '........KKK.',
        '.........BB.',
        'WBBBBBBBBBBN',
        '.bbbbbbbBB..',
        '.bbbbbbb....',
        '.BB.....BB..',
        'B........BB.',
      ]),
      RD1: pad([
        '........K.K.',
        '........KKK.',
        '.........BB.',
        'WBBBBBBBBBBN',
        '.bbbbbbbBB..',
        '.bbbbbbb....',
        '..B..B..B.B.',
        '..B..B..B.B.',
      ]),
      // Mikolaj na saniach (w prawo)
      SLED: pad([
        '......WW..................',
        '.....WWRRR................',
        '......RRRRR...............',
        '......WWWWWW..............',
        '......WSSSSW..............',
        '......WSSKSW..............',
        '......WWWWWW..............',
        '..RY..RWWWWRR.............',
        '..BbBBRRRRRRRR............',
        '.BBbBBRRRRRRRRR...........',
        '.BBBBRRRRRRRRRRRRRRRR..RR.',
        '..RRRRRRRRRRRRRRRRRRRRRRR.',
        '.RYYYYYYYYYYYYYYYYYYYYYRR.',
        '..RRRRRRRRRRRRRRRRRRRRR...',
        'yyyyyyyyyyyyyyyyyyyyyyyyy.',
        '.y...................y.y.',
      ]),
      GA: ['..YY..', 'RRYYRR', 'RRYYRR', 'YYYYYY', 'RRYYRR'],
      GB: ['..WW..', 'GGWWGG', 'GGWWGG', 'WWWWWW', 'GGWWGG'],
      GC: ['..RR..', 'BBRRBB', 'BBRRBB', 'RRRRRR', 'BBRRBB'],
      HOLLY: ['.GG.G.', 'GGGGGG', '.GRRG.', '..RR..'],
      STAR: ['..Y..', '.YYY.', 'YYYYY', '.YYY.', '.Y.Y.'],
    };
  }
  renderVals() {
    const L = this.core();
    const fb = L.make(128, 64);
    const P = this.props;
    const SPR = this.SPR;
    const t = Date.now();
    const nowR = new Date();
    const p2 = (v) => String(v).padStart(2, '0');
    const hash = (n) => { const s = Math.sin(n * 127.1 + 311.7) * 43758.5453; return s - Math.floor(s); };
    const set = (x, y, c) => L.set(fb, Math.round(x), Math.round(y), c);
    const rect = (x, y, w, h, c) => L.rect(fb, x, y, w, h, c);
    const PAL = { R: '#ff2d2d', r: '#b3121c', W: '#ffffff', w: '#dfe9f7', S: '#ffc49b', K: '#4a2a14', B: '#b0642c', b: '#d98f4e', Y: '#ffd23f', y: '#c79a1c', G: '#12a043', N: '#ff3030', k: '#4a2a14' };
    const pix = (x, y, rows, pal) => L.pix(fb, Math.round(x), Math.round(y), rows, pal || PAL);

    // ---------- data i tryb (event) ----------
    const dsel = P.data ?? 'teraz';
    const DS = { '1.12': [11, 1], '6.12 Mikolajki': [11, 6], '23.12': [11, 23], '24.12 Wigilia': [11, 24], '25.12': [11, 25], '31.12': [11, 31], '1.01': [0, 1] };
    let Y = nowR.getFullYear(), M = nowR.getMonth(), D = nowR.getDate();
    if (DS[dsel]) { M = DS[dsel][0]; D = DS[dsel][1]; if (M === 0) Y = nowR.getFullYear() + 1; }
    const dayMs = 86400000;
    const dObj = new Date(Y, M, D);
    const WD = ['ND', 'PN', 'WT', 'SR', 'CZ', 'PT', 'SB'][dObj.getDay()];
    const dateTxt = WD + ' ' + p2(D) + '.' + p2(M + 1);
    const daysTo = (m, d) => Math.round((new Date(Y, m, d) - dObj) / dayMs);
    const dni = (n) => n + (n === 1 ? ' DZIEN' : ' DNI');
    let event = false, msgs;
    if (M === 11 && D === 6) { event = true; msgs = ['MIKOLAJKI DZIS!']; }
    else if (M === 11 && D === 24) { event = true; msgs = ['WESOLEJ WIGILII!']; }
    else if (M === 11 && (D === 25 || D === 26)) { event = true; msgs = ['WESOLYCH SWIAT!']; }
    else if (M === 11 && D === 31) { event = true; msgs = ['SYLWESTER DZIS!']; }
    else if (M === 0 && D === 1) { event = true; msgs = ['SZCZESLIWEGO ' + Y]; }
    else if (M === 11 && D >= 27) { const n = daysTo(11, 31); msgs = ['DO SYLWESTRA ' + dni(n), 'SYLWESTER ZA ' + n + 'D']; }
    else if (M === 11 && D === 23) { msgs = ['WIGILIA JUTRO!']; }
    else { const n = daysTo(11, 24); msgs = ['DO WIGILII ' + dni(n), 'WIGILIA ZA ' + n + 'D']; }
    let msg = msgs[msgs.length - 1];
    for (const m of msgs) if (L.textW(m, L.F3) <= 66) { msg = m; break; }

    // ---------- czas ----------
    let hh = nowR.getHours(), mm = nowR.getMinutes();
    if ((P.godzina ?? 'teraz') !== 'teraz') { hh = parseInt(P.godzina.slice(0, 2), 10); mm = parseInt(P.godzina.slice(3), 10); }
    const clockTxt = p2(hh) + ':' + p2(mm), secTxt = ':' + p2(nowR.getSeconds());

    // ---------- niebo ----------
    const SKY = ['#091a52', '#0b2262', '#0e2c74', '#143a88', '#1c4a9a', '#285eae', '#3b74c0', '#5a8ccf'];
    const SB = [0, 9, 17, 24, 31, 37, 42, 47];
    for (let y = 0; y < 64; y++) {
      let b = 0; for (let i = 0; i < 8; i++) if (y >= SB[i]) b = i;
      for (let x = 0; x < 128; x++) {
        let bb = b;
        if (b < 7 && y === SB[b + 1] - 1 && ((x + y) & 1) === 0) bb = b + 1;
        set(x, y, SKY[bb]);
      }
    }
    // gwiazdy
    const STARS = [[5, 19], [24, 22], [40, 17], [52, 31], [60, 20], [70, 15], [100, 16], [119, 24], [96, 33], [112, 38], [34, 34], [64, 36], [124, 14], [8, 33]];
    STARS.forEach((s, i) => {
      const v = (Math.sin(t / 520 + i * 2.1) + 1) / 2;
      const c = v > 0.66 ? '#ffffff' : v > 0.33 ? '#a9c4f0' : '#6f90d0';
      set(s[0], s[1], c);
      if (v > 0.8 && i % 3 === 0) { set(s[0] - 1, s[1], '#7fa2e0'); set(s[0] + 1, s[1], '#7fa2e0'); set(s[0], s[1] - 1, '#7fa2e0'); set(s[0], s[1] + 1, '#7fa2e0'); }
    });
    // ksiezyc
    const mx = 82, my = 27;
    for (let dy = -11; dy <= 11; dy++) for (let dx = -11; dx <= 11; dx++) {
      const d = Math.hypot(dx, dy);
      if (d <= 8.2) set(mx + dx, my + dy, (dx + dy > 9) ? '#f1e29a' : '#fff6c8');
      else if (d <= 10.8 && ((dx + dy) & 1) === 0) set(mx + dx, my + dy, '#4a7fd0');
    }
    [[-3, -2], [-4, -1], [2, 3], [3, 2], [1, -4], [-2, 4], [3, -1], [4, -1]].forEach((c) => set(mx + c[0], my + c[1], '#ecd985'));

    // zorza fajerwerkow (Sylwester, Nowy Rok)
    if ((M === 11 && D === 31) || (M === 0 && D === 1)) {
      const FW = [[46, 27, '#ff4a4a'], [100, 21, '#ffd23f'], [66, 19, '#5ad0ff'], [28, 24, '#7dff7d']];
      FW.forEach((f, b) => {
        const per = 3600 + b * 650, ph = ((t + b * 1300) % per) / per;
        if (ph < 0.18) { const yy = 46 - (46 - f[1]) * (ph / 0.18); set(f[0], yy, '#fff3b0'); set(f[0], yy + 2, '#ffd23f'); set(f[0], yy + 4, '#a86a1c'); return; }
        const u = (ph - 0.18) / 0.62; if (u > 1) return;
        const r = 1 + u * 12;
        for (let k = 0; k < 18; k++) {
          const a = k / 18 * Math.PI * 2 + b, px = f[0] + Math.cos(a) * r, py = f[1] + Math.sin(a) * r * 0.9 + u * u * 5;
          if (u > 0.75 && (k & 1)) continue;
          set(px, py, u < 0.55 ? f[2] : '#c8d8f0');
          if (u < 0.6) set(f[0] + Math.cos(a) * r * 0.55, f[1] + Math.sin(a) * r * 0.5 + u * u * 3, '#fff3b0');
        }
        if (u < 0.2) { set(f[0], f[1], '#ffffff'); }
      });
    }
    // spadajaca gwiazda co ok. 9 s
    { const u = (t % 9000) / 9000; if (u < 0.08) { const p = u / 0.08, gx = 120 - p * 46, gy = 9 + p * 13; set(gx, gy, '#ffffff'); set(gx + 1, gy - 0.4, '#bcd8ff'); set(gx + 2, gy - 0.8, '#7fa2e0'); set(gx + 3.5, gy - 1.3, '#4a6fb8'); } }

    // ---------- tlo: wzgorza, sosny, domek ----------
    const hillY = (x) => 48 + Math.round(1.8 * Math.sin(x / 9 + 0.4) + 1.2 * Math.sin(x / 3.1));
    for (let x = 0; x < 128; x++) { const hy = hillY(x); set(x, hy, '#9cc2f0'); for (let y = hy + 1; y < 58; y++) set(x, y, '#2e5fa6'); }
    [34, 39, 45, 51, 58, 66, 72, 78, 85, 91, 96].forEach((c) => {
      const base = hillY(c); const hw = [0, 1, 1, 2, 2, 3];
      for (let r = 0; r < 6; r++) for (let i = -hw[r]; i <= hw[r]; i++) set(c + i, base - 6 + r, r === 0 ? '#cfe4ff' : '#17506a');
    });
    // domek
    const hx = 110;
    for (let r = 0; r <= 8; r++) {
      const hw = Math.round(r * 1.35);
      for (let i = -hw; i <= hw; i++) set(hx + i, 36 + r, r <= 1 ? '#ffffff' : (r === 8 && (i & 1) === 0 ? '#ffffff' : '#b3121c'));
    }
    rect(115, 33, 3, 8, '#8a3b2a'); rect(114, 32, 5, 1, '#ffffff');
    for (let y = 45; y < 58; y++) for (let x = 102; x < 119; x++) set(x, y, (y & 1) ? '#b8774a' : '#c9895a');
    [[104, 46], [113, 46]].forEach((w, k) => {
      const warm = hash(Math.floor(t / 700) + k * 9) > 0.86 ? '#ffb02e' : '#ffd45a';
      rect(w[0], w[1], 4, 4, warm); rect(w[0] + 2, w[1], 1, 4, '#7a4a2a'); rect(w[0], w[1] + 2, 4, 1, '#7a4a2a');
    });
    rect(108, 49, 3, 9, '#6b3a1e'); set(110, 53, '#ffd23f');
    // dym z komina
    for (let k = 0; k < 4; k++) {
      const age = ((t / 1000) * 0.18 + k * 0.25) % 1;
      const sx = 116 + Math.sin(age * 5 + k) * 2 + age * 5, sy = 31 - age * 15;
      set(sx, sy, age < 0.6 ? '#f0f5ff' : '#a9c4f0'); if (age < 0.35) { set(sx + 1, sy, '#f0f5ff'); set(sx, sy + 1, '#f0f5ff'); }
    }

    // ---------- snieg na ziemi ----------
    const gY = (x) => 53 + Math.round(1.5 * Math.sin(x / 7) + 1.0 * Math.sin(x / 2.7 + 1));
    for (let x = 0; x < 128; x++) {
      const g = gY(x);
      for (let y = g; y < 64; y++) set(x, y, y === g ? '#ffffff' : y === g + 1 ? '#f4f9ff' : y < 60 ? '#e8f1fc' : '#d9e8fa');
    }
    // ciepla poswiata okien na sniegu
    [[104, 107], [113, 117]].forEach((a) => { for (let x = a[0]; x <= a[1]; x++) { const g = gY(x); if ((x & 1) === 0) set(x, g + 1, '#fff0c0'); } });

    // ---------- choinka ----------
    const cx = 16;
    const tiers = [[22, 6, 9], [27, 8, 13], [33, 9, 17], [40, 10, 21]];
    rect(cx - 1, 49, 3, 7, '#6b3a1e');
    tiers.forEach((tr, ti) => {
      const y0 = tr[0], h = tr[1], wm = tr[2];
      for (let r = 0; r < h; r++) {
        const w = 1 + Math.round((wm - 1) * r / (h - 1));
        const x0 = cx - Math.floor(w / 2);
        for (let i = 0; i < w; i++) {
          let c = '#12a043';
          if (i >= w - 3 && w > 3) c = '#2fd05a'; else if (i < 2 && w > 3) c = '#0a6a2c';
          if (r === h - 1) c = '#0a5a26';
          set(x0 + i, y0 + r, c);
        }
        if (r === h - 1 && ti < 3) for (let i = 1; i < w - 1; i += 3) set(x0 + i, y0 + r, '#ffffff');
      }
    });
    // girlanda zlota
    [[12, 29], [14, 30], [17, 30], [19, 29], [9, 36], [11, 37], [14, 38], [18, 38], [21, 37], [23, 36], [6, 44], [9, 45], [13, 46], [18, 46], [22, 45], [25, 44]].forEach((g) => set(g[0], g[1], '#ffd23f'));
    // lampki
    const cols = ['#ff2a2a', '#ffe14a', '#3aa0ff', '#ffffff', '#38e860'];
    const speed = event ? 180 : 350;
    [[16, 24], [13, 28], [19, 29], [11, 33], [16, 34], [21, 33], [8, 41], [13, 42], [18, 41], [23, 41], [16, 46], [10, 47], [22, 47]].forEach((l, i) => {
      const k = Math.floor(t / speed);
      if ((k + i * 3) % 7 === 0) return;
      set(l[0], l[1], cols[(i + k) % 5]);
    });
    [[13, 37, '#ff3b3b'], [19, 36, '#ffd23f'], [11, 45, '#3aa0ff'], [20, 45, '#ff3b3b'], [16, 40, '#ffffff']].forEach((b) => { rect(b[0], b[1], 2, 2, b[2]); set(b[0], b[1], '#ffffff'); });
    pix(cx - 2, 16, SPR.STAR, { Y: Math.floor(t / 400) % 2 ? '#ffd23f' : '#fff3a0' });
    // prezenty
    pix(1, 52, SPR.GA); pix(8, 55, SPR.GB); pix(21, 54, SPR.GC);

    // ---------- Mikolaj na saniach ----------
    const period = event ? 14000 : 24000, flight = event ? 9500 : 15500;
    const q = t % period;
    if ((P.sanie ?? 'co jakis czas') === 'bez przerwy' || q < flight) {
      const qq = (P.sanie ?? 'co jakis czas') === 'bez przerwy' ? (t % flight) : q;
      const sx = -62 + (qq / flight) * (128 + 62 + 6);
      const sy = 17 + 4 * Math.sin(qq / 1500);
      const fr = Math.floor(t / 170) % 2;
      // lina
      for (let x = sx + 22; x < sx + 56; x += 2) set(x, sy + 9 + Math.sin(x / 5), '#ffd23f');
      pix(sx, sy, SPR.SLED);
      [0, 1].forEach((k) => {
        const rx = sx + 27 + k * 15, ry = sy + 3 + Math.round(Math.sin(t / 260 + k * 1.6));
        const spr = fr ? SPR.RD1 : SPR.RD0;
        pix(rx, ry, spr, k === 1 ? PAL : Object.assign({}, PAL, { N: '#4a2a14' }));
        // nos Rudolfa swieci (pierwszy renifer, k=1 jest z przodu)
      });
      const rudX = sx + 27 + 15 + 11, rudY = sy + 6 + Math.round(Math.sin(t / 260 + 1.6));
      if (Math.floor(t / 250) % 2) { set(rudX + 1, rudY, '#ff9a9a'); set(rudX, rudY - 1, '#ff7070'); set(rudX, rudY + 1, '#ff7070'); }
      // iskry za saniami
      for (let k = 0; k < 12; k++) {
        if ((k + Math.floor(t / 130)) % 3 === 0) continue;
        set(sx - 2 - k * 3.2, sy + 12 + Math.round(2 * Math.sin(k * 1.3 + t / 200)), k < 4 ? '#fff3b0' : k < 8 ? '#ffd23f' : '#b8d4ff');
      }
    }

    // ---------- sniegowe platki ----------
    const wx = (P.pogoda ?? 'snieg') === 'snieg' ? 62 : 30;
    for (let i = 0; i < wx; i++) {
      const v = 5 + hash(i) * 9;
      const y = (hash(i + 99) * 64 + t * v / 1000) % 64;
      const x = ((hash(i + 7) * 128 + Math.sin(t / 1100 + i) * 2.4) % 128 + 128) % 128;
      if (y >= gY(Math.round(x)) - 1) continue;
      const near = hash(i + 31) > 0.78;
      set(x, y, near ? '#ffffff' : '#c6dcf6');
      if (near) { set(x - 1, y, '#9ec0ee'); set(x + 1, y, '#9ec0ee'); set(x, y - 1, '#9ec0ee'); set(x, y + 1, '#9ec0ee'); }
    }

    // ---------- tekst: gora ----------
    L.text(fb, 2, 1, clockTxt, L.F5, '#ffffff');
    L.text(fb, 2 + L.textW(clockTxt, L.F5) + 2, 3, secTxt, L.F3, '#8fc2ff');
    L.text(fb, 2, 10, dateTxt, L.F3, '#bcd8ff');
    // pogoda + temperatura
    const W = { 'snieg': [-2, 'snow'], 'zachmurzenie': [3, 'cloud'], 'przejasnienia': [5, 'npart'], 'pogodnie': [1, (hh >= 7 && hh < 16) ? 'sun' : 'moon'], 'deszcz': [6, 'rain'], 'mgla': [0, 'fog'] }[P.pogoda ?? 'snieg'];
    const T = W[0], tS = Math.round(T) + '°';
    L.textR(fb, 127, 0, tS, L.F5, '#ffffff');
    const thX = 127 - L.textW(tS, L.F5) - 8;
    L.icon(fb, thX, 0, Math.round(T) < 0 ? 'thermc' : 'therm');
    L.icon(fb, thX - 9, 0, W[1]);

    // ---------- dol: odliczanie / event ----------
    const tw = L.textW(msg, L.F3), tx = Math.round(64 - tw / 2) + 1;
    if (event) {
      const bw = Math.min(72, tw + 8), bx = Math.round(64 - bw / 2) + 1;
      rect(bx, 55, bw, 9, '#c4121c');
      for (let x = bx; x < bx + bw; x++) { set(x, 55, ((x + Math.floor(t / 150)) % 4 === 0) ? '#ffd23f' : '#7a0a12'); }
      L.text(fb, tx, 58, msg, L.F3, '#ffffff');
    } else {
      L.text(fb, tx, 57, msg, L.F3, '#d4141f');
    }
    return { px: L.runs(fb) };
  }
