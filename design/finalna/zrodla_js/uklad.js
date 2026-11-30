  renderVals() {
    const L = this.core();
    const R = L.RAD;
    const now = new Date();
    const offs = { 'dzis': 0, '+1 mies.': 30, '+3 mies.': 91, '+6 mies.': 182, '+1 rok': 365, '+5 lat': 1826 };
    const off = offs[this.props.data ?? 'dzis'] ?? 0;
    const ms = Date.UTC(now.getFullYear(), now.getMonth(), now.getDate() + off, 21, 0);
    const T = L.jd(ms) / 36525;
    // JPL: elementy Keplera 1800-2050 [a, e, I, L, peri, wezel] + tempo na stulecie
    const EL = {
      MERKURY: [[0.38709927, 0.20563593, 7.00497902, 252.25032350, 77.45779628, 48.33076593], [0.00000037, 0.00001906, -0.00594749, 149472.67411175, 0.16047689, -0.12534081]],
      WENUS: [[0.72333566, 0.00677672, 3.39467605, 181.97909950, 131.60246718, 76.67984255], [0.00000390, -0.00004107, -0.00078890, 58517.81538729, 0.00268329, -0.27769418]],
      ZIEMIA: [[1.00000261, 0.01671123, -0.00001531, 100.46457166, 102.93768193, 0], [0.00000562, -0.00004392, -0.01294668, 35999.37244981, 0.32327364, 0]],
      MARS: [[1.52371034, 0.09339410, 1.84969142, -4.55343205, -23.94362959, 49.55953891], [0.00001847, 0.00007882, -0.00813131, 19140.30268499, 0.44441088, -0.29257343]],
      JOWISZ: [[5.20288700, 0.04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909], [-0.00011607, -0.00013253, -0.00183714, 3034.74612775, 0.21252668, 0.20469106]],
      SATURN: [[9.53667594, 0.05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448], [-0.00125060, -0.00050991, 0.00193609, 1222.49362201, -0.41897216, -0.28867794]],
      URAN: [[19.18916464, 0.04725744, 0.77263783, 313.23810451, 170.95427630, 74.01692503], [-0.00196176, -0.00004397, -0.00242939, 428.48202785, 0.40805281, 0.04240589]],
      NEPTUN: [[30.06992276, 0.00859048, 1.77004347, -55.12002969, 44.96476227, 131.78422574], [0.00026291, 0.00005105, 0.00035372, 218.45945325, -0.32241464, -0.00508664]]
    };
    const kep = (n, Mov) => {
      const [e0, r0] = EL[n]; const el = e0.map((v, i) => v + r0[i] * T);
      const [a, e, I, Lm, wb, Om] = el; const w = wb - Om;
      let M = ((Lm - wb) % 360 + 540) % 360 - 180; if (Mov !== undefined) M = Mov;
      let E = M + (e / R) * Math.sin(M * R);
      for (let k = 0; k < 8; k++) E -= (E - (e / R) * Math.sin(E * R) - M) / (1 - e * Math.cos(E * R));
      const xp = a * (Math.cos(E * R) - e), yp = a * Math.sqrt(1 - e * e) * Math.sin(E * R);
      const cw = Math.cos(w * R), sw = Math.sin(w * R), cO = Math.cos(Om * R), sO = Math.sin(Om * R), cI = Math.cos(I * R), sI = Math.sin(I * R);
      return { x: (cw * cO - sw * sO * cI) * xp + (-sw * cO - cw * sO * cI) * yp, y: (cw * sO + sw * cO * cI) * xp + (-sw * sO + cw * cO * cI) * yp, z: (sw * sI) * xp + (cw * sI) * yp, a };
    };
    const fb = L.make(128, 64);
    const cx = 64, cy = 32, ky = 0.46;
    // promienie na tablicy: nie w skali, rowne odstepy, wewnetrzne planety rozsuniete
    const PL = [
      ['MERKURY', 8.5, '#b4b4b4', 1, 0], ['WENUS', 13, '#f0e0a0', 1, 0], ['ZIEMIA', 17.5, '#3c8cff', 1, 1], ['MARS', 22.5, '#ff5a3c', 1, 0],
      ['JOWISZ', 31, '#ffb46e', 3, 1], ['SATURN', 40, '#e6c878', 2, 1], ['URAN', 49, '#78e6e6', 1, 1], ['NEPTUN', 57, '#5a78ff', 1, 1]
    ];
    const toS = (p, Rd) => { const r = Math.hypot(p.x, p.y), k = Rd * r / p.a; const lam = Math.atan2(p.y, p.x); return [cx + k * Math.cos(lam), cy - k * ky * Math.sin(lam)]; };
    PL.forEach((pl) => {
      const n = Math.max(48, Math.round(pl[1] * 8));
      for (let i = 0; i < n; i++) { const [x, y] = toS(kep(pl[0], -180 + 360 * i / n), pl[1]); L.set(fb, Math.round(x), Math.round(y), pl[0] === 'ZIEMIA' ? '#1a2440' : '#1e1e28'); }
    });
    // Slonce 5x5 z poswiata
    const glow = '#5a3a00';
    for (let y = -3; y <= 3; y++) for (let x = -4; x <= 4; x++) { const d = Math.hypot(x, y * 1.15); if (d < 3.6 && d >= 2.6) L.set(fb, cx + x, cy + y, glow); }
    L.rect(fb, cx - 1, cy - 2, 3, 5, '#ffd23f'); L.rect(fb, cx - 2, cy - 1, 5, 3, '#ffd23f'); L.set(fb, cx, cy, '#fff4c0');
    const pos = {}, labels = [];
    PL.forEach((pl) => {
      const p = kep(pl[0]); pos[pl[0]] = p;
      const [fx, fy] = toS(p, pl[1]);
      const s = pl[3], x = Math.round(fx - (s - 1) / 2), y = Math.round(fy - (s - 1) / 2);
      if (pl[0] === 'JOWISZ') { L.rect(fb, x, y, 3, 3, '#ffb46e'); L.rect(fb, x, y + 1, 3, 1, '#c8824a'); L.set(fb, x + 1, y + 1, '#ffd2a0'); }
      else if (pl[0] === 'SATURN') { L.rect(fb, x, y, 2, 2, pl[2]); L.set(fb, x - 1, y + 1, '#8c7848'); L.set(fb, x + 2, y, '#8c7848'); }
      else L.rect(fb, x, y, s, s, pl[2]);
      labels.push([pl[0], x, y, s, pl[2], pl[4]]);
    });
    const boxes = [[cx - 4, cy - 3, 9, 7]];
    labels.forEach((lb) => boxes.push([lb[1] - 1, lb[2] - 1, lb[3] + 2, lb[3] + 2]));
    const hit = (b) => b[0] < 0 || b[1] < 7 || b[0] + b[2] > 128 || b[1] + b[3] > 58 || boxes.some((q) => b[0] < q[0] + q[2] && q[0] < b[0] + b[2] && b[1] < q[1] + q[3] && q[1] < b[1] + b[3]);
    labels.filter((lb) => lb[5]).forEach((lb) => {
      const [nm, x, y, s, c] = lb; const w = L.textW(nm, L.F3);
      const cand = [[x + s + 2, y - 2], [x - w - 2, y - 2], [x - (w >> 1), y - 7], [x - (w >> 1), y + s + 2], [x + s + 2, y - 7], [x - w - 2, y + 2], [x + s + 2, y + 2], [x - w - 2, y - 7], [x - (w >> 1), y - 9], [x - (w >> 1), y + s + 4], [x - w - 2, y + 5], [x - w - 2, y - 9], [x - w + 2, y + 4], [x - w + 2, y - 8], [x - w - 2, y + 7], [x - w - 2, y - 11], [x - w + 2, y + 7]];
      for (const k of cand) { const b = [k[0] - 1, k[1] - 1, w + 2, 7]; if (!hit(b)) { boxes.push(b); L.text(fb, k[0], k[1], nm, L.F3, c); return; } }
      if (typeof DEBUGL !== "undefined") console.log("fail", nm, x, y, JSON.stringify(boxes));
    });
    const dt = new Date(ms);
    // Voyager 1: lot prosto od Slonca (RA 17h17m, Dec +12,4 st., 16,92 km/s), odleglosc liczona od Ziemi na jej orbicie.
    // Kalibracja: 1 dzien swietlny od Ziemi 18.11.2026 10:16:07 UTC (NASA).
    const AU = 149597870.7, eps0 = 23.4393 * R;
    const ra = (17 + 17 / 60) * 15 * R, de = 12.42 * R;
    const qx = Math.cos(de) * Math.cos(ra), qy = Math.cos(de) * Math.sin(ra), qz = Math.sin(de);
    const ux = qx, uy = qy * Math.cos(eps0) + qz * Math.sin(eps0), uz = -qy * Math.sin(eps0) + qz * Math.cos(eps0);
    const vAU = 16.92 * 86400 / AU;
    const kepAt = (t) => { const T0 = L.jd(t) / 36525; const [e0, r0] = EL.ZIEMIA; const el = e0.map((v, i) => v + r0[i] * T0); const [a, e, , Lm, wb] = el; let M = ((Lm - wb) % 360 + 540) % 360 - 180; let E = M + (e / R) * Math.sin(M * R); for (let k = 0; k < 8; k++) E -= (E - (e / R) * Math.sin(E * R) - M) / (1 - e * Math.cos(E * R)); const xp = a * (Math.cos(E * R) - e), yp = a * Math.sqrt(1 - e * e) * Math.sin(E * R); const w = wb * R; return [Math.cos(w) * xp - Math.sin(w) * yp, Math.sin(w) * xp + Math.cos(w) * yp, 0]; };
    const t0 = Date.UTC(2026, 10, 18, 10, 16, 7), LD = 299792.458 * 86400 / AU;
    const E0 = kepAt(t0), b0 = E0[0] * ux + E0[1] * uy, c0 = E0[0] * E0[0] + E0[1] * E0[1] - LD * LD;
    const r0V = b0 + Math.sqrt(b0 * b0 - c0);
    const tNow = off === 0 ? Date.now() : ms;
    const rV = r0V + vAU * (tNow - t0) / 86400000;
    const Ev = kepAt(tNow);
    const dKm = Math.hypot(rV * ux - Ev[0], rV * uy - Ev[1], rV * uz - Ev[2]) * AU;
    const big = String(Math.round(dKm)).replace(/\B(?=(\d{3})+(?!\d))/g, ' ') + ' KM';
    L.text(fb, 0, 0, 'VOYAGER 1', L.F3, '#7a7a7a');
    L.textR(fb, 127, 0, big, L.F3, '#e6e6e6');
    // widocznosc z Warszawy dzis w nocy: wysokosc > 10 st. (Merkury > 5) przy Sloncu < -8 st.
    const E = pos.ZIEMIA, eps = 23.4393 * R;
    const night = Date.UTC(dt.getUTCFullYear(), dt.getUTCMonth(), dt.getUTCDate(), 14, 0);
    const SH = { MERKURY: ['MER', '#b4b4b4'], WENUS: ['WEN', '#f0e0a0'], MARS: ['MAR', '#ff5a3c'], JOWISZ: ['JOW', '#ffb46e'], SATURN: ['SAT', '#e6c878'] };
    const vis = [];
    Object.keys(SH).forEach((n) => {
      const P = pos[n]; const gx = P.x - E.x, gy = P.y - E.y, gz = P.z - E.z;
      const ex = gx, ey = gy * Math.cos(eps) - gz * Math.sin(eps), ez = gy * Math.sin(eps) + gz * Math.cos(eps);
      const ra = Math.atan2(ey, ex), dec = Math.atan2(ez, Math.hypot(ex, ey));
      let ok = false;
      for (let m = 0; m <= 18 * 60 && !ok; m += 15) { const t = night + m * 60000; if (L.sunAlt(52.23, 21.01, t).alt < -8 && L.altOf(ra, dec, 52.23, 21.01, t).alt > (n === 'MERKURY' ? 5 : 10)) ok = true; }
      if (ok) vis.push(n);
    });
    let lx = L.text(fb, 0, 59, 'WIDAC:', L.F3, '#7a7a7a') + 3;
    if (!vis.length) lx += L.text(fb, lx, 59, 'BRAK PLANET', L.F3, '#7a7a7a');
    vis.forEach((n) => { lx += L.text(fb, lx, 59, SH[n][0], L.F3, SH[n][1]) + 4; });
    // zegar w prawym dolnym rogu: HH:MM:SS, a gdy lista planet jest zbyt dluga, samo HH:MM
    const p2 = (v) => String(v).padStart(2, '0');
    const hm = p2(now.getHours()) + ':' + p2(now.getMinutes()), sec = ':' + p2(now.getSeconds());
    const withSec = lx + 2 + L.textW(hm + sec, L.F3) <= 128;
    const cw = L.textW(hm + (withSec ? sec : ''), L.F3), cx0 = 127 - cw + 1;
    L.text(fb, cx0, 59, hm, L.F3, '#5ab4ff');
    if (withSec) L.text(fb, cx0 + L.textW(hm, L.F3) + 1, 59, sec, L.F3, '#3a7fc0');
    return { px: L.runs(fb) };
  }
