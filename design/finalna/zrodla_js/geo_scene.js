// geo_scene.js - F5 "Swieta" z niebem geochronu: plynne swiatlo dnia, prawdziwe Slonce, Ksiezyc, planety i gwiazdy nad Warszawa.
// Wejscie: stan (czas UTC, data lokalna, pogoda, uklad), wyjscie: bufor 128x64 RGB.
// Wszystko liczone z wysokosci Slonca (h), a nie z godziny zegara, wiec scena sama dopasowuje sie do kazdego dnia sezonu.
(function (root) {
  const W = 128, H = 64, RAD = Math.PI / 180, DEG = 180 / Math.PI;
  const LAT = 52.2297, LON = 21.0122;

  // ---------------- rzutowanie nieba na ekran ----------------
  // Panorama od NE (az 40) przez S (180, srodek x=63,5) do NW (az 320): 280 st. na 128 kolumn = 2,19 st./diode.
  // Wysokosc: y = HZ - HH * sin(h)^P. P<1 rozciaga niskie wysokosci (wschody, zachody, zmierzch dostaja najwiecej diod).
  const PROJ = { AZ0: 40, AZ1: 320, HZ: 49, HH: 46, P: 0.75 };
  const xOf = (az) => (az - PROJ.AZ0) / (PROJ.AZ1 - PROJ.AZ0) * (W - 1);
  const yOf = (alt) => alt >= 0 ? PROJ.HZ - PROJ.HH * Math.pow(Math.sin(alt * RAD), PROJ.P) : PROJ.HZ - alt * 0.9;
  const azOfX = (x) => PROJ.AZ0 + x / (W - 1) * (PROJ.AZ1 - PROJ.AZ0);
  const altOfY = (y) => { if (y >= PROJ.HZ) return -(y - PROJ.HZ) / 0.9; const s = Math.pow((PROJ.HZ - y) / PROJ.HH, 1 / PROJ.P); return Math.asin(Math.min(1, s)) * DEG; };

  // ---------------- male narzedzia ----------------
  const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
  const lerp = (a, b, t) => a + (b - a) * t;
  const mix = (c1, c2, t) => [lerp(c1[0], c2[0], t), lerp(c1[1], c2[1], t), lerp(c1[2], c2[2], t)];
  const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
  const hex = (s) => [parseInt(s.slice(1, 3), 16), parseInt(s.slice(3, 5), 16), parseInt(s.slice(5, 7), 16)];
  const toHex = (c) => '#' + c.map((v) => clamp(Math.round(v), 0, 255).toString(16).padStart(2, '0')).join('');
  const angDiff = (a, b) => { let d = ((a - b) % 360 + 540) % 360 - 180; return Math.abs(d); };
  const hash = (n) => { const s = Math.sin(n * 127.1 + 311.7) * 43758.5453; return s - Math.floor(s); };

  // ---------------- klatki kluczowe swiatla wg wysokosci Slonca ----------------
  // h: wysokosc srodka Slonca [st.]; Z: zenit, Hz: horyzont, G: kolor poswiaty od strony Slonca, g: jej sila, gw: szerokosc [st.],
  // A: swiatlo otoczenia dla obiektow (mnoznik RGB), S: swiatlo dla sniegu (mnoznik RGB, snieg jasniejszy niz reszta w nocy).
  const KEYS = [
    { h: -18, Z: [9, 26, 82],    Hz: [56, 88, 156],  G: [80, 60, 100],   g: 0.00, gw: 70, A: [0.34, 0.37, 0.58], S: [0.36, 0.43, 0.72] },
    { h: -12, Z: [9, 24, 78],    Hz: [46, 70, 136],   G: [80, 60, 100],   g: 0.08, gw: 70, A: [0.34, 0.37, 0.58], S: [0.36, 0.43, 0.72] },
    { h: -9,  Z: [11, 24, 76],   Hz: [44, 54, 116],   G: [130, 70, 90],   g: 0.22, gw: 70, A: [0.35, 0.37, 0.58], S: [0.38, 0.44, 0.72] },
    { h: -6,  Z: [16, 28, 82],   Hz: [66, 60, 112],   G: [190, 85, 70],   g: 0.45, gw: 66, A: [0.40, 0.40, 0.60], S: [0.44, 0.46, 0.70] },
    { h: -3,  Z: [24, 34, 92],   Hz: [118, 70, 102],  G: [230, 95, 60],   g: 0.70, gw: 60, A: [0.52, 0.46, 0.62], S: [0.58, 0.50, 0.68] },
    { h: -1,  Z: [30, 42, 104],  Hz: [160, 86, 88],   G: [250, 112, 55],  g: 0.82, gw: 55, A: [0.66, 0.52, 0.58], S: [0.70, 0.56, 0.62] },
    { h: 1,   Z: [32, 52, 116],  Hz: [176, 112, 98],  G: [255, 140, 62],  g: 0.78, gw: 50, A: [0.82, 0.66, 0.62], S: [0.80, 0.66, 0.62] },
    { h: 4,   Z: [28, 58, 122],  Hz: [128, 118, 138], G: [255, 190, 110], g: 0.48, gw: 45, A: [0.95, 0.86, 0.80], S: [0.84, 0.78, 0.76] },
    { h: 8,   Z: [28, 70, 148],  Hz: [100, 136, 182],  G: [255, 225, 170], g: 0.26, gw: 40, A: [1.00, 0.98, 0.96], S: [0.80, 0.82, 0.85] },
    { h: 15,  Z: [30, 78, 160],  Hz: [104, 146, 198],  G: [255, 240, 205], g: 0.16, gw: 40, A: [1.00, 1.00, 1.00], S: [0.80, 0.82, 0.86] },
  ];
  function keyAt(h) {
    if (h <= KEYS[0].h) return KEYS[0];
    if (h >= KEYS[KEYS.length - 1].h) return KEYS[KEYS.length - 1];
    let i = 0; while (KEYS[i + 1].h < h) i++;
    const a = KEYS[i], b = KEYS[i + 1], t = (h - a.h) / (b.h - a.h);
    const o = {};
    for (const k of ['Z', 'Hz', 'G', 'A', 'S']) o[k] = mix(a[k], b[k], t);
    o.g = lerp(a.g, b.g, t); o.gw = lerp(a.gw, b.gw, t); o.h = h;
    return o;
  }
  // nazwa fazy dnia (dla opisu i testow)
  const phaseName = (h) => h >= 6 ? 'dzien' : h >= 0 ? 'zlota godzina' : h >= -6 ? 'zmierzch cywilny (niebieska godzina)' : h >= -12 ? 'zmierzch zeglarski' : h >= -18 ? 'zmierzch astronomiczny' : 'noc';

  // kolor Slonca wg wysokosci
  const SUNC = [[-1, [255, 96, 52]], [1, [255, 150, 74]], [3, [255, 198, 116]], [6, [255, 232, 172]], [12, [255, 246, 222]]];
  const sunColor = (h) => { if (h <= SUNC[0][0]) return SUNC[0][1]; for (let i = 0; i < SUNC.length - 1; i++) if (h <= SUNC[i + 1][0]) return mix(SUNC[i][1], SUNC[i + 1][1], (h - SUNC[i][0]) / (SUNC[i + 1][0] - SUNC[i][0])); return SUNC[SUNC.length - 1][1]; };

  // pogoda -> zachmurzenie, opad, mgla
  const WX = {
    snieg: { cover: 1.0, broken: false, flakes: 62, fog: 0.0 },
    zachmurzenie: { cover: 0.95, broken: false, flakes: 30, fog: 0.0 },
    przejasnienia: { cover: 0.55, broken: true, flakes: 30, fog: 0.0 },
    pogodnie: { cover: 0.0, broken: false, flakes: 30, fog: 0.0 },
    deszcz: { cover: 1.0, broken: false, flakes: 0, fog: 0.0, rain: true },
    mgla: { cover: 0.85, broken: false, flakes: 30, fog: 0.55 },
  };
  // szum do chmur klebiastych (deterministyczny)
  const vnoise = (x, y) => {
    const xi = Math.floor(x), yi = Math.floor(y), xf = x - xi, yf = y - yi;
    const r = (a, b) => hash(a * 57.31 + b * 113.7);
    const u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    return lerp(lerp(r(xi, yi), r(xi + 1, yi), u), lerp(r(xi, yi + 1), r(xi + 1, yi + 1), u), v);
  };

  function make(Comp) {
    const L = Comp.core(), SPR = Comp.SPR;

    function render(st) {
      const t = st.tMs;                       // zegar animacji [ms]
      const wx = WX[st.pogoda] || WX.pogodnie;
      const sky = GEO_ASTRO.sky(st.utcMs, LAT, LON);
      const sun = sky.sun, moon = sky.moon;
      const h = sun.alt, K = keyAt(h);
      const day = smooth(-8, 6, h);           // 0 noc ... 1 dzien
      const dark = 1 - smooth(-7, 2, h);      // jak bardzo "swiatla sa potrzebne"
      // ile swiatla daje Ksiezyc (oswietlenie tarczy, wysokosc nad horyzontem, noc, chmury)
      const moonUp = clamp(Math.sin(Math.max(moon.alt, 0) * RAD) / Math.sin(25 * RAD), 0, 1);
      const moonLight = Math.pow(moon.k, 1.3) * moonUp * (1 - day) * (1 - 0.7 * wx.cover);
      const info = { h, sunAz: sun.az, moonAz: moon.az, moonAlt: moon.alt, moonK: moon.k, faza: phaseName(h), moonLight, day };

      // bufor RGB
      const buf = new Float32Array(W * H * 3);
      const get = (x, y) => { const i = (y * W + x) * 3; return [buf[i], buf[i + 1], buf[i + 2]]; };
      const put = (x, y, c, a = 1) => { x = Math.round(x); y = Math.round(y); if (x < 0 || y < 0 || x >= W || y >= H) return; const i = (y * W + x) * 3; buf[i] += (c[0] - buf[i]) * a; buf[i + 1] += (c[1] - buf[i + 1]) * a; buf[i + 2] += (c[2] - buf[i + 2]) * a; };
      const add = (x, y, c, a) => { x = Math.round(x); y = Math.round(y); if (x < 0 || y < 0 || x >= W || y >= H) return; const i = (y * W + x) * 3; buf[i] += c[0] * a; buf[i + 1] += c[1] * a; buf[i + 2] += c[2] * a; };

      // ---------- 1. niebo ----------
      const ovDay = [128, 136, 150], ovNight = [40, 46, 70];
      const ovCol = mix(mix(ovNight, ovDay, day), mix(K.Hz, ovDay, 0.5), 0.25 * (1 - Math.abs(day - 0.5) * 2)); // chmury w zmierzchu lekko zabarwione
      const anti = (sun.az + 180) % 360;
      const belt = 0.45 * clamp(1 - Math.abs(h + 2) / 3.5, 0, 1); // pas Wenus i cien Ziemi (h od -5,5 do +1,5)
      const skyAt = [];
      for (let y = 0; y < H; y++) {
        const alt = altOfY(y), s = clamp((PROJ.HZ - y) / PROJ.HH, 0, 1), tt = Math.pow(s, 0.8);
        for (let x = 0; x < W; x++) {
          const az = azOfX(x);
          let c = mix(K.Hz, K.Z, tt);
          // poswiata od strony Slonca (takze gdy jest pod horyzontem)
          const dA = angDiff(az, sun.az);
          const g = K.g * Math.exp(-Math.pow(dA / K.gw, 2)) * Math.exp(-Math.max(alt, 0) / (10 + 6 * (1 - day)));
          c = mix(c, K.G, Math.min(0.92, g));
          // pas Wenus (rozowy) i cien Ziemi (szaroniebieski) naprzeciw Slonca
          if (belt > 0) {
            const dB = angDiff(az, anti), f = Math.exp(-Math.pow(dB / 60, 2)) * belt;
            if (alt < 3) c = mix(c, [52, 62, 100], f * 0.8);
            else if (alt < 12) c = mix(c, [196, 118, 150], f * 0.6 * Math.sin((alt - 3) / 9 * Math.PI));
          }
          // zachmurzenie
          let cov = wx.cover;
          if (wx.broken) {
            const n = 0.65 * vnoise(x / 14 + t / 90000, y / 4.5) + 0.35 * vnoise(x / 5 + t / 60000, y / 2.2 + 7);
            cov = smooth(0.42, 0.62, n) * (y < PROJ.HZ ? 1 : 0);
          }
          if (cov > 0) {
            let cc = ovCol;
            if (wx.broken) {
              // brzegi chmur od strony Slonca biora kolor poswiaty (zachody!)
              const lit = mix(mix([46, 52, 82], [214, 218, 228], day), K.G, Math.min(0.85, g * 1.4));
              cc = mix(mix([36, 40, 64], [150, 158, 176], day), lit, 0.55);
              cc = mix(cc, [150, 160, 190], 0.35 * moonLight);
            }
            c = mix(c, cc, cov * (wx.broken ? 0.92 : 0.88));
          }
          skyAt.push(cov);
          const i = (y * W + x) * 3; buf[i] = c[0]; buf[i + 1] = c[1]; buf[i + 2] = c[2];
        }
      }
      const coverAt = (x, y) => { x = Math.round(x); y = Math.round(y); if (x < 0 || y < 0 || x >= W || y >= H) return 1; return skyAt[y * W + x]; };

      // ---------- 2. gwiazdy i planety ----------
      const mlim = 3.3 - 1.4 * Math.pow(moon.k, 1.5) * moonUp;   // Ksiezyc i miasto gasza slabe gwiazdy
      const objs = sky.planets.concat(sky.stars);
      let first = null;
      objs.forEach((o, idx) => {
        if (o.alt < 1.5) return;
        const hv = -2.6 - 1.55 * (o.mag + 1);                    // wysokosc Slonca, przy ktorej obiekt sie pojawia
        const vis = clamp((hv - h) / 1.5, 0, 1);
        if (vis <= 0 || o.mag > mlim) return;
        const x = xOf(o.az), y = yOf(o.alt);
        if (x < -1 || x > W) return;
        const cv = 1 - coverAt(x, y); if (cv < 0.15) return;
        const ext = smooth(1.5, 8, o.alt);                        // ekstynkcja przy horyzoncie
        let b = clamp((mlim - o.mag) / 3, 0.28, 1) * vis * cv * (0.55 + 0.45 * ext);
        if (!o.planet) b *= 0.78 + 0.22 * Math.sin(t / (260 + idx * 23) + idx * 1.7) * (1.2 - ext * 0.6); // migotanie tylko gwiazd
        const col = hex(o.col);
        if (o.name === 'Plejady') { put(x, y, col, b * 0.7); put(x - 1, y - 1, col, b * 0.45); put(x + 1, y, col, b * 0.35); return; }
        put(x, y, col, b);
        const halo = o.mag < -1 ? (o.planet ? 0.55 : 0.45) : o.mag < 0.6 ? 0.16 : 0;
        if (halo) [[1, 0], [-1, 0], [0, 1], [0, -1]].forEach((d) => put(x + d[0], y + d[1], col, b * halo));
        if (!first || hv > first.hv) first = { o, hv, x, y, b };
      });
      info.pierwsza = first ? first.o.name : null;

      // ---------- 3. Ksiezyc ----------
      const vec = (az, alt) => [Math.cos(alt * RAD) * Math.sin(az * RAD), Math.cos(alt * RAD) * Math.cos(az * RAD), Math.sin(alt * RAD)];
      if (moon.alt > -1.5) {
        const mx = xOf(moon.az), my = yOf(moon.alt), R = 4.2;
        if (mx > -R - 1 && mx < W + R) {
          const M = vec(moon.az, moon.alt), S = vec(sun.az, sun.alt);
          const dot = M[0] * S[0] + M[1] * S[1] + M[2] * S[2];
          let tv = [S[0] - dot * M[0], S[1] - dot * M[1], S[2] - dot * M[2]];
          const up0 = [-M[2] * M[0], -M[2] * M[1], 1 - M[2] * M[2]], un = Math.hypot(...up0) || 1, up = up0.map((v) => v / un);
          const east = [Math.cos(moon.az * RAD), -Math.sin(moon.az * RAD), 0];
          let ax = tv[0] * east[0] + tv[1] * east[1], ay = -(tv[0] * up[0] + tv[1] * up[1] + tv[2] * up[2]);
          const an = Math.hypot(ax, ay) || 1; ax /= an; ay /= an;
          const psi = moon.el * RAD, Lx = ax * Math.sin(psi), Ly = ay * Math.sin(psi), Lz = -Math.cos(psi);
          info.moonTilt = Math.round(Math.atan2(ay, ax) * DEG);
          const cvm = 1 - coverAt(mx, my) * 0.85;
          const litCol = day > 0.5 ? null : [250, 244, 214];
          for (let dy = -6; dy <= 6; dy++) for (let dx = -6; dx <= 6; dx++) {
            const px = Math.round(mx) + dx, py = Math.round(my) + dy;
            const u = (px - mx) / R, v = (py - my) / R, rr = u * u + v * v;
            const cov = clamp(R + 0.5 - Math.sqrt((px - mx) ** 2 + (py - my) ** 2), 0, 1);
            if (cov <= 0) continue;
            const z = Math.sqrt(Math.max(0, 1 - Math.min(rr, 1)));
            const lum = smooth(-0.12, 0.12, u * Lx + v * Ly + z * Lz);
            // morza ksiezycowe (uproszczone plamy; w rdzeniu uzyc mapy z F3)
            const mare = (Math.hypot(u + 0.25, v + 0.3) < 0.32 || Math.hypot(u - 0.2, v + 0.05) < 0.26 || Math.hypot(u + 0.05, v - 0.45) < 0.2) ? 0.82 : 1;
            const under = get(px, py);
            let c;
            if (litCol) {
              const lc = litCol.map((q) => q * mare * (0.86 + 0.14 * z));
              const earth = mix(under, [44, 50, 76], 0.8 * (1 - smooth(0.15, 0.45, moon.k)));   // swiatlo popielate przy cienkim sierpie
              c = mix(earth, lc, lum);
              // w zmierzchu tarcza mniej kontrastowa
              c = mix(c, mix(under, lc, lum * 0.7), day * 2);
            } else {
              const lc = mix(under, [226, 234, 246].map((q) => q * mare), 0.6);
              c = mix(under, lc, lum);
            }
            put(px, py, c, cov * cvm);
          }
          // poswiata wokol jasnego Ksiezyca w nocy
          if (moon.k > 0.3 && day < 0.6) for (let dy = -9; dy <= 9; dy++) for (let dx = -9; dx <= 9; dx++) {
            const d = Math.hypot(dx, dy); if (d <= R + 0.6 || d > 9) continue;
            add(mx + dx, my + dy, [70, 82, 112], 0.22 * Math.pow(moon.k, 2) * (1 - day) * Math.pow(1 - (d - R) / (9 - R), 2) * cvm);
          }
        }
      }

      // ---------- 4. Slonce ----------
      if (h > -1.5) {
        const sx = xOf(sun.az), sy = yOf(h), sc = sunColor(h);
        const cv = wx.cover;                        // chmury: tarcza znika, zostaje rozmyta jasna plama
        const R = 2.3 + 0.6 * (1 - smooth(2, 8, h));
        const haloR = 7 + 4 * cv, haloS = (0.35 + 0.3 * (1 - smooth(1, 8, h))) * (1 - 0.4 * cv);
        for (let dy = -11; dy <= 11; dy++) for (let dx = -11; dx <= 11; dx++) {
          const px = Math.round(sx) + dx, py = Math.round(sy) + dy;
          const d = Math.hypot(px - sx, py - sy);
          const loc = wx.broken ? coverAt(px, py) : cv;
          if (d < haloR) put(px, py, sc, haloS * Math.pow(1 - d / haloR, 2));
          const cov = clamp(R + 0.5 - d, 0, 1) * (1 - 0.9 * loc);
          if (cov > 0) put(px, py, mix(sc, [255, 255, 245], 0.25 * smooth(4, 12, h)), cov);
        }
        info.sunX = +sx.toFixed(1); info.sunY = +sy.toFixed(1);
      }
      if (moon.alt > -1.5) { info.moonX = +xOf(moon.az).toFixed(1); info.moonY = +yOf(moon.alt).toFixed(1); }

      // ---------- 5. fajerwerki (31.12 i 1.01, tylko po zmroku) ----------
      const M0 = st.M, D0 = st.D;
      if (((M0 === 11 && D0 === 31) || (M0 === 0 && D0 === 1)) && h < -4) {
        const FW = [[46, 27, '#ff4a4a'], [100, 21, '#ffd23f'], [66, 19, '#5ad0ff'], [28, 24, '#7dff7d']];
        FW.forEach((f, b) => {
          const per = 3600 + b * 650, ph = ((t + b * 1300) % per) / per;
          if (ph < 0.18) { const yy = 46 - (46 - f[1]) * (ph / 0.18); put(f[0], yy, hex('#fff3b0')); put(f[0], yy + 2, hex('#ffd23f')); put(f[0], yy + 4, hex('#a86a1c')); return; }
          const u = (ph - 0.18) / 0.62; if (u > 1) return;
          const r = 1 + u * 12;
          for (let k = 0; k < 18; k++) {
            const a = k / 18 * Math.PI * 2 + b, px = f[0] + Math.cos(a) * r, py = f[1] + Math.sin(a) * r * 0.9 + u * u * 5;
            if (u > 0.75 && (k & 1)) continue;
            put(px, py, hex(u < 0.55 ? f[2] : '#c8d8f0'));
            if (u < 0.6) put(f[0] + Math.cos(a) * r * 0.55, f[1] + Math.sin(a) * r * 0.5 + u * u * 3, hex('#fff3b0'));
          }
        });
      }

      // ---------- 6. krajobraz (warstwa z materialami, potem oswietlenie) ----------
      // material: 's' snieg, 'o' obiekt, 'f' daleki las/wzgorza, 'e' swiatlo wlasne (lampki, okna), 'g' szyba
      const lay = new Array(W * H).fill(null);
      const lset = (x, y, c, m) => { x = Math.round(x); y = Math.round(y); if (x < 0 || y < 0 || x >= W || y >= H) return; lay[y * W + x] = [typeof c === 'string' ? hex(c) : c, m]; };
      const lrect = (x, y, w, hh, c, m) => { for (let j = 0; j < hh; j++) for (let i = 0; i < w; i++) lset(x + i, y + j, c, m); };
      const lpix = (x, y, rows, pal, m) => { for (let r = 0; r < rows.length; r++) for (let k = 0; k < rows[r].length; k++) { const ch = rows[r][k]; if (ch !== '.' && pal[ch]) lset(x + k, y + r, pal[ch], m); } };
      const PAL = { R: '#ff2d2d', r: '#b3121c', W: '#ffffff', w: '#dfe9f7', S: '#ffc49b', K: '#4a2a14', B: '#b0642c', b: '#d98f4e', Y: '#ffd23f', y: '#c79a1c', G: '#12a043', N: '#ff3030', k: '#4a2a14' };
      const lightsOn = h < 3;     // okna zapalaja sie, gdy Slonce schodzi nizej niz 3 st.

      // wzgorza z lasem (w dzien snieg na grzbiecie, bardziej szare od mgly powietrza)
      const hillY = (x) => 48 + Math.round(1.8 * Math.sin(x / 9 + 0.4) + 1.2 * Math.sin(x / 3.1));
      for (let x = 0; x < W; x++) { const hy = hillY(x); lset(x, hy, [214, 228, 246], 's'); for (let y = hy + 1; y < 58; y++) lset(x, y, [104, 132, 172], 'f'); }
      [34, 39, 45, 51, 58, 66, 72, 78, 85, 91, 96].forEach((c) => {
        const base = hillY(c); const hw = [0, 1, 1, 2, 2, 3];
        for (let r = 0; r < 6; r++) for (let i = -hw[r]; i <= hw[r]; i++) lset(c + i, base - 6 + r, r === 0 ? [226, 238, 255] : [26, 84, 92], r === 0 ? 's' : 'f');
      });
      // domek
      const hx = 110;
      for (let r = 0; r <= 8; r++) { const hw = Math.round(r * 1.35); for (let i = -hw; i <= hw; i++) lset(hx + i, 36 + r, r <= 1 ? '#ffffff' : (r === 8 && (i & 1) === 0 ? '#ffffff' : '#b3121c'), r <= 1 || (r === 8 && (i & 1) === 0) ? 's' : 'o'); }
      lrect(115, 33, 3, 8, '#8a3b2a', 'o'); lrect(114, 32, 5, 1, '#ffffff', 's');
      for (let y = 45; y < 58; y++) for (let x = 102; x < 119; x++) lset(x, y, (y & 1) ? '#b8774a' : '#c9895a', 'o');
      [[104, 46], [113, 46]].forEach((w, k) => {
        if (lightsOn) { const warm = hash(Math.floor(t / 700) + k * 9) > 0.86 ? '#ffb02e' : '#ffd45a'; lrect(w[0], w[1], 4, 4, warm, 'e'); }
        else lrect(w[0], w[1], 4, 4, mix([60, 86, 124], K.Z, 0.3), 'g');
        lrect(w[0] + 2, w[1], 1, 4, '#7a4a2a', 'o'); lrect(w[0], w[1] + 2, 4, 1, '#7a4a2a', 'o');
      });
      lrect(108, 49, 3, 9, '#6b3a1e', 'o'); lset(110, 53, '#ffd23f', lightsOn ? 'e' : 'o');
      // dym z komina
      for (let k = 0; k < 4; k++) {
        const age = ((t / 1000) * 0.18 + k * 0.25) % 1;
        const sx = 116 + Math.sin(age * 5 + k) * 2 + age * 5, sy = 31 - age * 15;
        const sc = age < 0.6 ? [236, 240, 248] : [178, 196, 224];
        lset(sx, sy, sc, 'o'); if (age < 0.35) { lset(sx + 1, sy, sc, 'o'); lset(sx, sy + 1, sc, 'o'); }
      }
      // snieg na ziemi
      const gY = (x) => 53 + Math.round(1.5 * Math.sin(x / 7) + 1.0 * Math.sin(x / 2.7 + 1));
      for (let x = 0; x < W; x++) { const g = gY(x); for (let y = g; y < H; y++) lset(x, y, y === g ? '#ffffff' : y === g + 1 ? '#f4f9ff' : y < 60 ? '#e8f1fc' : '#d9e8fa', 's'); }
      if (lightsOn) [[104, 107], [113, 117]].forEach((a) => { for (let x = a[0]; x <= a[1]; x++) { const g = gY(x); if ((x & 1) === 0) lset(x, g + 1, '#fff0c0', 'e'); } });
      // choinka
      const cx = 16, tiers = [[22, 6, 9], [27, 8, 13], [33, 9, 17], [40, 10, 21]];
      lrect(cx - 1, 49, 3, 7, '#6b3a1e', 'o');
      tiers.forEach((tr, ti) => {
        const y0 = tr[0], hh = tr[1], wm = tr[2];
        for (let r = 0; r < hh; r++) {
          const w = 1 + Math.round((wm - 1) * r / (hh - 1)), x0 = cx - Math.floor(w / 2);
          for (let i = 0; i < w; i++) { let c = '#12a043'; if (i >= w - 3 && w > 3) c = '#2fd05a'; else if (i < 2 && w > 3) c = '#0a6a2c'; if (r === hh - 1) c = '#0a5a26'; lset(x0 + i, y0 + r, c, 'o'); }
          if (r === hh - 1 && ti < 3) for (let i = 1; i < w - 1; i += 3) lset(x0 + i, y0 + r, '#ffffff', 's');
        }
      });
      [[12, 29], [14, 30], [17, 30], [19, 29], [9, 36], [11, 37], [14, 38], [18, 38], [21, 37], [23, 36], [6, 44], [9, 45], [13, 46], [18, 46], [22, 45], [25, 44]].forEach((g) => lset(g[0], g[1], '#ffd23f', 'o'));
      const cols = ['#ff2a2a', '#ffe14a', '#3aa0ff', '#ffffff', '#38e860'];
      const event = st.event, speed = event ? 180 : 350;
      [[16, 24], [13, 28], [19, 29], [11, 33], [16, 34], [21, 33], [8, 41], [13, 42], [18, 41], [23, 41], [16, 46], [10, 47], [22, 47]].forEach((l, i) => {
        const k = Math.floor(t / speed); if ((k + i * 3) % 7 === 0) return; lset(l[0], l[1], cols[(i + k) % 5], 'e');
      });
      [[13, 37, '#ff3b3b'], [19, 36, '#ffd23f'], [11, 45, '#3aa0ff'], [20, 45, '#ff3b3b'], [16, 40, '#ffffff']].forEach((b) => { lrect(b[0], b[1], 2, 2, b[2], 'o'); lset(b[0], b[1], '#ffffff', 'o'); });
      lpix(cx - 2, 16, SPR.STAR, { Y: Math.floor(t / 400) % 2 ? '#ffd23f' : '#fff3a0' }, 'e');
      lpix(1, 52, SPR.GA, PAL, 'o'); lpix(8, 55, SPR.GB, PAL, 'o'); lpix(21, 54, SPR.GC, PAL, 'o');
      // balwan: bialy jak snieg (to samo swiatlo), prawa strona cieniowana, marchewka, szalik, kapelusz, rece z patykow
      const SNOWMAN = [
        '....KKK....',
        '....KKK....',
        '...KKKKK...',
        '....WWw....',
        '...WKWKw...',
        '...WWWOOO..',
        '....WWw....',
        '...RRRRR...',
        '.B.WWWWw.B.',
        '..BWWKWwB..',
        '..WWWWWww..',
        '.WWWWKWWww.',
        '.WWWWWWWww.',
        '..WWWWWww..',
      ];
      const smX = 88, smY = gY(93) - 13;
      for (let r = 0; r < SNOWMAN.length; r++) for (let k = 0; k < 11; k++) {
        const ch = SNOWMAN[r][k]; if (ch === '.') continue;
        const c = { K: [32, 32, 40], W: [246, 250, 255], w: [206, 220, 238], O: [255, 138, 30], R: [212, 20, 31], B: [107, 58, 30] }[ch];
        lset(smX + k, smY + r, c, ch === 'W' || ch === 'w' ? 's' : 'o');
      }
      if (lightsOn) [0, 1, 2].forEach((k) => lset(smX + 3 + k * 2, gY(smX + 3 + k * 2) + 1, '#ffe7b0', 'e')); // cieply odblask okien u stop balwana

      // oswietlenie i ewentualne lustrzane odbicie krajobrazu
      const flip = st.uklad !== 'klasyczny';
      const A = K.A.map((v, i) => v + moonLight * [0.10, 0.12, 0.16][i]);
      const Sn = K.S.map((v, i) => v + moonLight * [0.20, 0.22, 0.24][i]);
      const fogC = mix([40, 48, 72], [190, 196, 206], day);
      const hazeHz = mix(K.Hz, ovCol, wx.cover * 0.7);
      for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
        const e = lay[y * W + (flip ? W - 1 - x : x)]; if (!e) continue;
        let [c, m] = e;
        if (m === 'e') {
          if (day > 0.3) c = mix(c.map((v) => v * 0.8), [200, 200, 190], 0.15 * day); // lampki w dzien slabsze
        } else if (m === 's') c = [c[0] * Sn[0], c[1] * Sn[1], c[2] * Sn[2]];
        else if (m === 'g') c = c;
        else { c = [c[0] * A[0], c[1] * A[1], c[2] * A[2]]; if (m === 'f') c = mix(c, hazeHz, 0.22 + 0.15 * day); }
        if (wx.fog > 0 && m !== 'e') c = mix(c, fogC, wx.fog * (m === 'f' ? 1 : y < 52 ? 0.45 : 0.25));
        put(x, y, c);
      }
      // poswiata lampek w ciemnosci (1 dioda wokol)
      if (dark > 0.4) for (let y = 1; y < H - 1; y++) for (let x = 1; x < W - 1; x++) {
        const e = lay[y * W + (flip ? W - 1 - x : x)]; if (!e || e[1] !== 'e') continue;
        [[1, 0], [-1, 0], [0, 1], [0, -1]].forEach((d) => { const n = lay[(y + d[1]) * W + (flip ? W - 1 - (x + d[0]) : x + d[0])]; if (!n || n[1] !== 'e') add(x + d[0], y + d[1], e[0], 0.12 * dark); });
      }
      const gYs = (x) => gY(flip ? W - 1 - x : x);

      // ---------- 7. sanie ----------
      const P = st.sanie;
      if (P !== 'brak') {
        // co drugi przelot w przeciwna strone (lewo->prawo, potem prawo->lewo), drugi przelot nieco wyzej
        const period = event ? 14000 : 24000, flight = event ? 9500 : 15500;
        const cont = P === 'bez przerwy';
        const n = Math.floor(t / (cont ? flight : period)), q = cont ? t % flight : t % period;
        if (q < flight) {
          const dir = n % 2 === 0 ? 1 : -1, u = q / flight, GW = 56;
          const baseX = dir > 0 ? Math.round(-62 + u * 196) : Math.round(132 - u * 196);
          const sy = Math.round((dir > 0 ? 17 : 13) + 4 * Math.sin(q / 1500));
          info.sanie = dir > 0 ? 'w prawo' : 'w lewo';
          // swiatlo na saniach: ten sam odcien co otoczenie (cieply o zachodzie, niebieski w nocy, srebrny przy pelni),
          // ale najjasniejszy kanal nie spada ponizej 0,8, zeby Mikolaj byl zawsze czytelny
          const mxA = Math.max(...A), f = Math.max(1, 0.8 / mxA); let sA = A.map((v) => Math.min(1.05, v * f));
          sA = mix(sA, [0.86, 0.9, 0.98], 0.6 * moonLight * dark); // przy pelni srebrzyscie
          info.saniaSwiatlo = sA.map((v) => +v.toFixed(2));
          const lp = (x, y, c, emit) => put(baseX + (dir > 0 ? x : GW - 1 - x), sy + y, emit ? c : [c[0] * sA[0], c[1] * sA[1], c[2] * sA[2]]);
          const sp = (x0, y0, rows, pal) => { for (let r = 0; r < rows.length; r++) for (let k = 0; k < rows[r].length; k++) { const ch = rows[r][k]; if (ch !== '.' && pal[ch]) lp(x0 + k, y0 + r, hex(pal[ch]), ch === 'N'); } };
          const fr = Math.floor(t / 170) % 2;
          for (let x = 22; x < 56; x += 2) lp(x, Math.round(9 + Math.sin((baseX + x) / 5)), hex('#ffd23f'), dark > 0.5);
          sp(0, 0, SPR.SLED, PAL);
          [0, 1].forEach((k) => sp(27 + k * 15, 3 + Math.round(Math.sin(t / 260 + k * 1.6)), fr ? SPR.RD1 : SPR.RD0, k === 1 ? PAL : Object.assign({}, PAL, { N: '#4a2a14' })));
          const rx = 27 + 15 + 11, ry = 6 + Math.round(Math.sin(t / 260 + 1.6));
          if (Math.floor(t / 250) % 2) { lp(rx + 1, ry, hex('#ff9a9a'), true); lp(rx, ry - 1, hex('#ff7070'), true); lp(rx, ry + 1, hex('#ff7070'), true); }
          for (let k = 0; k < 12; k++) { if ((k + Math.floor(t / 130)) % 3 === 0) continue; lp(Math.round(-2 - k * 3.2), 12 + Math.round(2 * Math.sin(k * 1.3 + t / 200)), hex(k < 4 ? '#fff3b0' : k < 8 ? '#ffd23f' : '#b8d4ff'), true); }
        }
      }

      // ---------- 8. platki sniegu / deszcz ----------
      const flC = mix([168, 196, 232], [255, 255, 255], day), flC2 = mix([110, 140, 190], [214, 228, 246], day);
      for (let i = 0; i < wx.flakes; i++) {
        const v = 5 + hash(i) * 9, y = (hash(i + 99) * 64 + t * v / 1000) % 64;
        const x = ((hash(i + 7) * 128 + Math.sin(t / 1100 + i) * 2.4) % 128 + 128) % 128;
        if (y >= gYs(Math.round(x)) - 1) continue;
        const near = hash(i + 31) > 0.78;
        put(x, y, near ? flC : flC2);
        if (near) [[1, 0], [-1, 0], [0, 1], [0, -1]].forEach((d) => put(x + d[0], y + d[1], flC2, 0.6));
      }
      if (wx.rain) for (let i = 0; i < 40; i++) { const y = (hash(i + 5) * 64 + t * 0.05) % 64, x = hash(i + 17) * 128; if (y < gYs(Math.round(x)) - 1) { put(x, y, mix([70, 90, 130], [150, 170, 200], day), 0.8); put(x, y - 1, mix([50, 66, 100], [120, 140, 170], day), 0.5); } }

      // ---------- 9. "pierwsza gwiazdka" w Wigilie ----------
      if (st.M === 11 && st.D === 24 && first && sun.az > 180 && h < Math.min(first.hv, -0.8) && h > first.hv - 3.5) {
        const a = 0.55 + 0.45 * Math.sin(t / 300);
        [[2, 0], [-2, 0], [0, 2], [0, -2]].forEach((d) => put(first.x + d[0], first.y + d[1], [255, 236, 150], a * 0.7));
        [[1, 1], [-1, 1], [1, -1], [-1, -1]].forEach((d) => put(first.x + d[0], first.y + d[1], [255, 236, 150], a * 0.25));
      }

      // ---------- 10. do bufora rdzenia + teksty ----------
      const fb = L.make(W, H);
      for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { const i = (y * W + x) * 3; fb.px[y * W + x] = toHex([buf[i], buf[i + 1], buf[i + 2]]); }
      // cien pod tekstem, gdy pod nim jasne niebo (czytelnosc w dzien)
      const shade = '#0a1a3c';
      const txt = (x, y, s, font, c) => { if (day > 0.35) L.text(fb, x + 1, y + 1, s, font, shade); L.text(fb, x, y, s, font, c); };
      txt(2, 1, st.clockTxt, L.F5, '#ffffff');
      txt(2 + L.textW(st.clockTxt, L.F5) + 2, 3, st.secTxt, L.F3, day > 0.35 ? '#d8eaff' : '#8fc2ff');
      txt(2, 10, st.dateTxt, L.F3, day > 0.35 ? '#ffffff' : '#bcd8ff');
      const Wt = st.wx, tS = Math.round(Wt.T) + '°';
      if (day > 0.35) L.textR(fb, 128, 1, tS, L.F5, shade);
      L.textR(fb, 127, 0, tS, L.F5, '#ffffff');
      const thX = 127 - L.textW(tS, L.F5) - 8;
      L.icon(fb, thX, 0, Math.round(Wt.T) < 0 ? 'thermc' : 'therm');
      L.icon(fb, thX - 9, 0, Wt.icon);
      let msg = st.msg;
      if (st.M === 11 && st.D === 24 && first && sun.az > 180 && h < Math.min(first.hv, -0.8) && h > first.hv - 6) msg = L.textW('PIERWSZA GWIAZDKA!', L.F3) <= 64 ? 'PIERWSZA GWIAZDKA!' : 'JEST GWIAZDKA!';
      info.msg = msg;
      const tw = L.textW(msg, L.F3), tx = Math.round(64 - tw / 2) + 1;
      if (event) {
        const bw = Math.min(72, tw + 8), bx = Math.round(64 - bw / 2) + 1;
        L.rect(fb, bx, 55, bw, 9, '#c4121c');
        for (let x = bx; x < bx + bw; x++) L.set(fb, x, 55, ((x + Math.floor(t / 150)) % 4 === 0) ? '#ffd23f' : '#7a0a12');
        L.text(fb, tx, 58, msg, L.F3, '#ffffff');
      } else L.text(fb, tx, 57, msg, L.F3, day > 0.5 ? '#c40f1a' : '#ff3a40');
      return { fb, info };
    }

    // stan wejsciowy z daty/godziny lokalnej (CET = UTC+1 w grudniu i styczniu)
    function stateFor(Y, M, D, hh, mm, ss, tMs, pogoda, uklad, sanie) {
      const p2 = (v) => String(v).padStart(2, '0');
      const utcMs = Date.UTC(Y, M, D, hh - 1, mm, ss);
      const dObj = new Date(Y, M, D), dayMs = 86400000;
      const WD = ['ND', 'PN', 'WT', 'SR', 'CZ', 'PT', 'SB'][dObj.getDay()];
      const daysTo = (m, d) => Math.round((new Date(m === 0 && M === 11 ? Y + 1 : Y, m, d) - dObj) / dayMs);
      const dni = (n) => n + (n === 1 ? ' DZIEN' : ' DNI');
      let event = false, msgs;
      if (M === 11 && D === 6) { event = true; msgs = ['MIKOLAJKI DZIS!']; }
      else if (M === 11 && D === 24) { event = true; msgs = ['WESOLEJ WIGILII!']; }
      else if (M === 11 && (D === 25 || D === 26)) { event = true; msgs = ['WESOLYCH SWIAT!']; }
      else if (M === 11 && D === 31) { event = true; msgs = ['SYLWESTER DZIS!']; }
      else if (M === 0 && D === 1) { event = true; msgs = ['SZCZESLIWEGO ' + Y]; }
      else if (M === 0 && D === 6) { event = true; msgs = ['TRZECH KROLI']; }
      else if (M === 0) { msgs = [WD + ' ' + p2(D) + '.' + p2(M + 1)]; }
      else if (M === 11 && D >= 27) { const n = daysTo(11, 31); msgs = ['DO SYLWESTRA ' + dni(n), 'SYLWESTER ZA ' + n + 'D']; }
      else if (M === 11 && D === 23) { msgs = ['WIGILIA JUTRO!']; }
      else { const n = daysTo(11, 24); msgs = ['DO WIGILII ' + dni(n), 'WIGILIA ZA ' + n + 'D']; }
      let msg = msgs[msgs.length - 1];
      for (const m of msgs) if (L.textW(m, L.F3) <= 66) { msg = m; break; }
      const h = GEO_ASTRO.sky(utcMs, LAT, LON).sun.alt;
      const day = h > 0;
      const WXI = { snieg: [-2, 'snow'], zachmurzenie: [1, 'cloud'], przejasnienia: [2, day ? 'part' : 'npart'], pogodnie: [-4, day ? 'sun' : 'moon'], deszcz: [5, 'rain'], mgla: [0, 'fog'] }[pogoda];
      return {
        utcMs, Y, M, D, tMs, pogoda, uklad, sanie, event, msg,
        clockTxt: p2(hh) + ':' + p2(mm), secTxt: ':' + p2(ss),
        dateTxt: M === 0 && D >= 2 && D <= 5 ? '' : WD + ' ' + p2(D) + '.' + p2(M + 1),
        wx: { T: WXI[0], icon: WXI[1] },
      };
    }
    return { render, stateFor, PROJ, KEYS, keyAt, xOf, yOf, phaseName };
  }
  root.GEO_SCENE = { make, PROJ, KEYS };
  if (typeof module !== 'undefined') module.exports = root.GEO_SCENE;
})(typeof window !== 'undefined' ? window : globalThis);
