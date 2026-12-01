// geo_astro.js - astronomia dla F5 (Slonce, Ksiezyc, planety, gwiazdy) we wspolrzednych horyzontalnych Warszawy.
// Algorytmy: P. Schlyter "How to compute planetary positions" (dokladnosc ok. 1-2 minut katowych),
// paralaksa Ksiezyca w wysokosci. W rdzeniu C++ uzyc istniejacych funkcji (te same, co F2/F3/F4),
// ta wersja sluzy tylko makiecie i sprawdzeniu liczb.
(function (root) {
  const RAD = Math.PI / 180, DEG = 180 / Math.PI;
  const rev = (x) => ((x % 360) + 360) % 360;
  const sind = (x) => Math.sin(x * RAD), cosd = (x) => Math.cos(x * RAD);
  const atan2d = (y, x) => Math.atan2(y, x) * DEG;
  // dzien Schlytera: 0.0 = 1999-12-31 00:00 UT
  const dS = (ms) => (ms - Date.UTC(1999, 11, 31, 0, 0)) / 86400000;
  const obl = (d) => 23.4393 - 3.563e-7 * d;

  function sunEcl(d) {
    const w = 282.9404 + 4.70935e-5 * d, e = 0.016709 - 1.151e-9 * d, M = rev(356.0470 + 0.9856002585 * d);
    let E = M + DEG * e * sind(M) * (1 + e * cosd(M));
    const xv = cosd(E) - e, yv = Math.sqrt(1 - e * e) * sind(E);
    const v = atan2d(yv, xv), r = Math.hypot(xv, yv);
    return { lon: rev(v + w), r, M, w };
  }
  function kepler(M, e) {
    let E = M + DEG * e * sind(M) * (1 + e * cosd(M));
    for (let k = 0; k < 8; k++) { const dE = (E - DEG * e * sind(E) - M) / (1 - e * cosd(E)); E -= dE; if (Math.abs(dE) < 1e-6) break; }
    return E;
  }
  function orbit(N, i, w, a, e, M) {
    const E = kepler(rev(M), e);
    const xv = a * (cosd(E) - e), yv = a * Math.sqrt(1 - e * e) * sind(E);
    const v = atan2d(yv, xv), r = Math.hypot(xv, yv);
    const x = r * (cosd(N) * cosd(v + w) - sind(N) * sind(v + w) * cosd(i));
    const y = r * (sind(N) * cosd(v + w) + cosd(N) * sind(v + w) * cosd(i));
    const z = r * sind(v + w) * sind(i);
    return { x, y, z, r, lon: rev(atan2d(y, x)), lat: atan2d(z, Math.hypot(x, y)) };
  }
  function moonEcl(d) {
    const N = 125.1228 - 0.0529538083 * d, i = 5.1454, w = 318.0634 + 0.1643573223 * d, M = rev(115.3654 + 13.0649929509 * d);
    const o = orbit(N, i, w, 60.2666, 0.054900, M);
    const s = sunEcl(d), Ms = s.M, Ls = rev(s.M + s.w), Lm = rev(M + w + N), D = Lm - Ls, F = Lm - N;
    let lon = o.lon
      - 1.274 * sind(M - 2 * D) + 0.658 * sind(2 * D) - 0.186 * sind(Ms) - 0.059 * sind(2 * M - 2 * D)
      - 0.057 * sind(M - 2 * D + Ms) + 0.053 * sind(M + 2 * D) + 0.046 * sind(2 * D - Ms) + 0.041 * sind(M - Ms)
      - 0.035 * sind(D) - 0.031 * sind(M + Ms) - 0.015 * sind(2 * F - 2 * D) + 0.011 * sind(M - 4 * D);
    let lat = o.lat - 0.173 * sind(F - 2 * D) - 0.055 * sind(M - F - 2 * D) - 0.046 * sind(M + F - 2 * D) + 0.033 * sind(F + 2 * D) + 0.017 * sind(2 * M + F);
    const r = o.r - 0.58 * cosd(M - 2 * D) - 0.46 * cosd(2 * D);
    return { lon: rev(lon), lat, r };
  }
  const PL = {
    Wenus: (d) => [76.6799 + 2.46590e-5 * d, 3.3946 + 2.75e-8 * d, 54.8910 + 1.38374e-5 * d, 0.723330, 0.006773 - 1.302e-9 * d, 48.0052 + 1.6021302244 * d],
    Mars: (d) => [49.5574 + 2.11081e-5 * d, 1.8497 - 1.78e-8 * d, 286.5016 + 2.92961e-5 * d, 1.523688, 0.093405 + 2.516e-9 * d, 18.6021 + 0.5240207766 * d],
    Jowisz: (d) => [100.4542 + 2.76854e-5 * d, 1.3030 - 1.557e-7 * d, 273.8777 + 1.64505e-5 * d, 5.20256, 0.048498 + 4.469e-9 * d, 19.8950 + 0.0830853001 * d],
    Saturn: (d) => [113.6634 + 2.38980e-5 * d, 2.4886 - 1.081e-7 * d, 339.3939 + 2.97661e-5 * d, 9.55475, 0.055546 - 9.499e-9 * d, 316.9670 + 0.0334442282 * d],
  };
  function planetEcl(name, d) {
    const el = PL[name](d);
    const o = orbit(el[0], el[1], el[2], el[3], el[4], el[5]);
    let lon = o.lon, lat = o.lat;
    if (name === 'Jowisz' || name === 'Saturn') {
      const Mj = rev(19.8950 + 0.0830853001 * d), Msa = rev(316.9670 + 0.0334442282 * d);
      if (name === 'Jowisz') lon += -0.332 * sind(2 * Mj - 5 * Msa - 67.6) - 0.056 * sind(2 * Mj - 2 * Msa + 21) + 0.042 * sind(3 * Mj - 5 * Msa + 21) - 0.036 * sind(Mj - 2 * Msa) + 0.022 * cosd(Mj - Msa) + 0.023 * sind(2 * Mj - 3 * Msa + 52) - 0.016 * sind(Mj - 5 * Msa - 69);
      else { lon += 0.812 * sind(2 * Mj - 5 * Msa - 67.6) - 0.229 * cosd(2 * Mj - 4 * Msa - 2) + 0.119 * sind(Mj - 2 * Msa - 3) + 0.046 * sind(2 * Mj - 6 * Msa - 69) + 0.014 * sind(Mj - 3 * Msa + 32); lat += -0.020 * cosd(2 * Mj - 4 * Msa - 2) + 0.018 * sind(2 * Mj - 6 * Msa - 49); }
    }
    const rr = o.r;
    const xh = rr * cosd(lon) * cosd(lat), yh = rr * sind(lon) * cosd(lat), zh = rr * sind(lat);
    const s = sunEcl(d); const xs = s.r * cosd(s.lon), ys = s.r * sind(s.lon);
    const xg = xh + xs, yg = yh + ys, zg = zh;
    return { lon: rev(atan2d(yg, xg)), lat: atan2d(zg, Math.hypot(xg, yg)), r: Math.hypot(xg, yg, zg), rh: rr };
  }
  function ecl2eq(lon, lat, d) {
    const e = obl(d);
    const x = cosd(lon) * cosd(lat), y = sind(lon) * cosd(lat), z = sind(lat);
    const ye = y * cosd(e) - z * sind(e), ze = y * sind(e) + z * cosd(e);
    return { ra: rev(atan2d(ye, x)), dec: atan2d(ze, Math.hypot(x, ye)) };
  }
  function lstDeg(ms, lonE) { const jd = (ms - Date.UTC(2000, 0, 1, 12)) / 86400000; return rev(280.46061837 + 360.98564736629 * jd + lonE); }
  // az od polnocy przez wschod (0=N, 90=E, 180=S, 270=W)
  function eq2hor(ra, dec, ms, lat, lonE) {
    const H = lstDeg(ms, lonE) - ra;
    const x = cosd(H) * cosd(dec), y = sind(H) * cosd(dec), z = sind(dec);
    const xh = x * sind(lat) - z * cosd(lat), zh = x * cosd(lat) + z * sind(lat);
    return { az: rev(atan2d(y, xh) + 180), alt: atan2d(zh, Math.hypot(xh, y)) };
  }
  // precesja J2000 -> data (uproszczona, dla gwiazd; blad < 0,01 st.)
  function precess(raDeg, dec, ms) {
    const T = (ms - Date.UTC(2000, 0, 1, 12)) / 86400000 / 36525;
    const m = 1.2812323 * T, n = 0.5567530 * T;
    return { ra: raDeg + m + n * sind(raDeg) * Math.tan(dec * RAD), dec: dec + n * cosd(raDeg) };
  }

  const STARS = [
    // nazwa, RA [h], Dec [st.], mag, kolor
    ['Syriusz', 6.7525, -16.716, -1.46, '#cfe0ff'], ['Kapella', 5.2782, 45.998, 0.08, '#fff2c4'], ['Wega', 18.6156, 38.784, 0.03, '#e8f0ff'],
    ['Rigel', 5.2423, -8.202, 0.13, '#cfdcff'], ['Procjon', 7.6550, 5.225, 0.34, '#fff8e8'], ['Betelgeza', 5.9195, 7.407, 0.50, '#ffb070'],
    ['Altair', 19.8464, 8.868, 0.76, '#f4f6ff'], ['Aldebaran', 4.5987, 16.509, 0.86, '#ffbe84'], ['Polluks', 7.7553, 28.026, 1.14, '#ffd8a0'],
    ['Deneb', 20.6905, 45.280, 1.25, '#f0f4ff'], ['Regulus', 10.1395, 11.967, 1.35, '#dfe8ff'], ['Kastor', 7.5767, 31.888, 1.58, '#f0f4ff'],
    ['Bellatriks', 5.4189, 6.350, 1.64, '#d8e4ff'], ['Alnilam', 5.6036, -1.202, 1.69, '#d8e4ff'], ['Alnitak', 5.6793, -1.943, 1.77, '#d8e4ff'],
    ['Mintaka', 5.5334, -0.299, 2.23, '#d8e4ff'], ['Saiph', 5.7959, -9.670, 2.09, '#d8e4ff'], ['Elnath', 5.4382, 28.608, 1.65, '#e8eeff'],
    ['Menkalinan', 5.9921, 44.947, 1.90, '#f0f4ff'], ['Alhena', 6.6285, 16.399, 1.93, '#f0f4ff'], ['Mirfak', 3.4054, 49.861, 1.79, '#fff4dc'],
    ['Algol', 3.1361, 40.956, 2.10, '#e8eeff'], ['Hamal', 2.1196, 23.463, 2.00, '#ffd8a8'], ['Alferatz', 0.1398, 29.090, 2.06, '#eef2ff'],
    ['Mirach', 1.1622, 35.621, 2.06, '#ffc890'], ['Szedar', 0.6751, 56.537, 2.24, '#ffd8a0'], ['Kaf', 0.1530, 59.150, 2.28, '#fff8e8'],
    ['GammaCas', 0.9451, 60.717, 2.47, '#e8eeff'], ['Ruchbah', 1.4303, 60.235, 2.68, '#eef2ff'], ['Dubhe', 11.0621, 61.751, 1.79, '#ffd8a0'],
    ['Merak', 11.0307, 56.382, 2.37, '#eef2ff'], ['Alioth', 12.9004, 55.960, 1.77, '#eef2ff'], ['Mizar', 13.3988, 54.925, 2.23, '#eef2ff'],
    ['Alkaid', 13.7923, 49.313, 1.86, '#e8eeff'], ['Phecda', 11.8972, 53.695, 2.44, '#eef2ff'], ['Arktur', 14.2610, 19.182, -0.05, '#ffcc90'],
    ['Spika', 13.4199, -11.161, 0.97, '#d8e4ff'], ['Fomalhaut', 22.9608, -29.622, 1.16, '#eef2ff'], ['Denebola', 11.8177, 14.572, 2.14, '#eef2ff'],
    ['Plejady', 3.7914, 24.105, 2.87, '#cfe0ff'],
  ];
  const PL_STYLE = { Wenus: [-4.2, '#fffbe6'], Jowisz: [-2.3, '#fff2d8'], Mars: [0.5, '#ffa070'], Saturn: [0.8, '#ffe6b0'] };

  function sky(ms, lat, lonE) {
    const d = dS(ms);
    const s = sunEcl(d), se = ecl2eq(s.lon, 0, d), sh = eq2hor(se.ra, se.dec, ms, lat, lonE);
    const m = moonEcl(d), me = ecl2eq(m.lon, m.lat, d), mh = eq2hor(me.ra, me.dec, ms, lat, lonE);
    const par = Math.asin(1 / m.r) * DEG;          // paralaksa horyzontalna (~0,9-1,0 st.)
    mh.alt -= par * cosd(mh.alt);                  // wysokosc topocentryczna
    // elongacja i oswietlenie tarczy
    const el = Math.acos(cosd(m.lat) * cosd(m.lon - s.lon)) * DEG;
    const k = (1 - cosd(el)) / 2;
    const waxing = rev(m.lon - s.lon) < 180;
    const planets = Object.keys(PL).map((n) => {
      const p = planetEcl(n, d), pe = ecl2eq(p.lon, p.lat, d), ph = eq2hor(pe.ra, pe.dec, ms, lat, lonE);
      return { name: n, az: ph.az, alt: ph.alt, mag: PL_STYLE[n][0], col: PL_STYLE[n][1], planet: true };
    });
    const stars = STARS.map((st) => {
      const p = precess(st[1] * 15, st[2], ms), h = eq2hor(p.ra, p.dec, ms, lat, lonE);
      return { name: st[0], az: h.az, alt: h.alt, mag: st[3], col: st[4], planet: false };
    });
    return { sun: sh, moon: { az: mh.az, alt: mh.alt, k, el, waxing, dist: m.r }, planets, stars };
  }

  root.GEO_ASTRO = { sky, dS, eq2hor, lstDeg };
  if (typeof module !== 'undefined') module.exports = root.GEO_ASTRO;
})(typeof window !== 'undefined' ? window : globalThis);
