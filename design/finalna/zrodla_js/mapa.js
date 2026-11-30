  renderVals() {
    const L = this.core();
    const now = new Date();
    const pick = this.props.godzina ?? '12:00';
    const [hh, mm] = pick.split(':').map(Number);
    // stan biezacy od razu przy wejsciu na ekran, bez zadnej animacji
    const wm = hh * 60 + mm;
    const names = ['styczen','luty','marzec','kwiecien','maj','czerwiec','lipiec','sierpien','wrzesien','pazdziernik','listopad','grudzien'];
    const mp = this.props.miesiac ?? 'teraz';
    const mon = mp === 'teraz' ? now.getMonth() : names.indexOf(mp);
    const day = mp === 'teraz' ? now.getDate() : 15;
    const summer = mon >= 3 && mon <= 9;
    const utcMin = wm - (summer ? 120 : 60);
    const utcMs = Date.UTC(now.getFullYear(), mon, day, 0, 0) + utcMin * 60000;
    const rad = Math.PI / 180;
    const doy = Math.floor((Date.UTC(now.getFullYear(), mon, day) - Date.UTC(now.getFullYear(), 0, 0)) / 86400000);
    const dec = -23.44 * Math.cos(2 * Math.PI / 365 * (doy + 10));
    const sunLon = ((-(utcMin / 60 - 12) * 15) + 540) % 360 - 180;
    const tw = Math.sin(-6 * rad);
    const cols = [];
    for (let i = 0; i < 128; i++) {
      const H = (-180 + (i + 0.5) * 2.8125 - sunLon) * rad;
      const k = [];
      for (let j = 0; j < 64; j++) {
        const lat = (90 - (j + 0.5) * 2.8125) * rad;
        const s = Math.sin(lat) * Math.sin(dec * rad) + Math.cos(lat) * Math.cos(dec * rad) * Math.cos(H);
        k.push(s < tw ? 2 : (s < 0 ? 1 : 0));
      }
      let a = 0; while (a < 64 && k[a] === 2) a++;
      let b = a; while (b < 64 && k[b] === 1) b++;
      let c = 63; while (c >= b && k[c] === 2) c--;
      let d = c; while (d >= b && k[d] === 1) d--;
      const nB = 63 - c, tB = c - d, x = -i * 8;
      cols.push({ nT: a * 8 + 'px', tT: (b - a) * 8 + 'px', tB: tB * 8 + 'px', nB: nB * 8 + 'px', pT: x + 'px 0px', pB: x + 'px ' + (-(64 - nB) * 8) + 'px' });
    }
    const fb = L.make(128, 64);
    const P = (lon, lat) => [Math.floor(((lon + 540) % 360) / 2.8125), Math.floor((90 - lat) / 2.8125)];
    const BLACK = '#050505';
    // ISS: model przykladowy (orbita kolowa 51,6 st., 92,9 min). W wersji docelowej pozycja z TLE.
    const t0 = Date.UTC(2026, 10, 29, 0, 0);
    const iss = (ms) => {
      const tm = (ms - t0) / 60000;
      const u = 2 * Math.PI * tm / 92.9, inc = 51.64 * rad;
      const lat = Math.asin(Math.sin(inc) * Math.sin(u)) / rad;
      const lon = (Math.atan2(Math.cos(inc) * Math.sin(u), Math.cos(u)) / rad) - 360 * tm / 1436.07 + 40;
      return [((lon % 360) + 540) % 360 - 180, lat];
    };
    for (let m = 1; m <= 45; m++) { const [lo, la] = iss(utcMs - m * 60000); const [x, y] = P(lo, la); if (m % 2 === 0) L.set(fb, x, y, '#1f6f8b'); }
    for (let m = 1; m <= 30; m++) { const [lo, la] = iss(utcMs + m * 60000); const [x, y] = P(lo, la); if (m % 4 === 0) L.set(fb, x, y, '#174a5c'); }
    const [ix, iy] = P(...iss(utcMs));
    L.rect(fb, ix - 1, iy - 1, 3, 3, '#7fe7ff'); L.set(fb, ix, iy, '#ffffff');
    const lab = 'ISS';
    const lx = ix + 3 + 13 > 127 ? ix - 3 - 11 : ix + 3;
    L.rect(fb, lx - 1, iy - 3, 13, 7, BLACK); L.text(fb, lx, iy - 2, lab, L.F3, '#7fe7ff');
    // slonce
    const [sx, sy] = P(sunLon, dec);
    L.rect(fb, sx - 1, sy - 1, 3, 3, '#ffd23f');
    // zegary swiata: kropki na mapie bez godzin, godziny w ramce pod zegarem glownym
    const us = mon >= 2 && mon <= 9, eu = summer, south = mon <= 2 || mon >= 9;
    const C = [['HON', -157.9, 21.3, -600], ['LA', -118.2, 34.1, us ? -420 : -480], ['NY', -74, 40.7, us ? -240 : -300], ['RIO', -43.2, -22.9, -180],
      ['LON', -0.1, 51.5, eu ? 60 : 0], ['DUB', 55.3, 25.2, 240], ['MALE', 73.5, 4.2, 300], ['BANG', 100.5, 13.8, 420], ['HONG', 114.2, 22.3, 480], ['SEUL', 127, 37.6, 540], ['TOK', 139.7, 35.7, 540],
      ['MELB', 145, -37.8, south ? 660 : 600]];
    const wawOff = summer ? 120 : 60;
    const tod = (c) => ((Math.round(wm - wawOff + c[3]) % 1440) + 1440) % 1440;
    const order = C.map((c, i) => i).sort((a, b) => tod(C[a]) - tod(C[b]));
    const nSteps = Math.ceil(C.length / 2);
    const step = Math.floor(Date.now() / 4000) % nSteps;
    const sel = order.slice(2 * step, 2 * step + 2);
    C.forEach((c, i) => { const [x, y] = P(c[1], c[2]); const on = sel.includes(i); L.set(fb, x, y, on ? (Math.floor(Date.now() / 500) % 2 ? '#ffffff' : '#ffd23f') : '#8a8a8a'); });
    // ramka w ksztalcie L na Pacyfiku: nie zaslania zadnego ladu (wybrzeze Ameryki Pd. zaczyna sie od kolumny 37)
    // ramka: gorna czesc poszerzona o sekundy obok daty (nadal tylko Pacyfik)
    const dTxt = String(day).padStart(2, '0') + '.' + String(mon + 1).padStart(2, '0');
    const secX = 1 + L.textW(dTxt, L.F3) + 3;
    const topW = Math.max(28, secX + L.textW(':00', L.F3) + 2);
    L.rect(fb, 0, 29, topW, 14, BLACK);
    L.rect(fb, 0, 43, 37, 13, BLACK);
    L.text(fb, 1, 30, L.hm(wm), L.F5, '#5ab4ff');
    L.text(fb, 1, 38, dTxt, L.F3, '#6a6a6a');
    L.text(fb, secX, 38, ':' + String(now.getSeconds()).padStart(2, '0'), L.F3, '#3a7fc0');   // sekundnik obok daty
    sel.forEach((ci, r) => {
      const c = C[ci], y = 44 + r * 6;
      L.text(fb, 1, y, c[0], L.F3, '#ffb000');
      L.textR(fb, 36, y, L.hm(wm - wawOff + c[3]), L.F3, '#e6e6e6');
    });
    const out = { cols, px: L.runs(fb) };
    for (let m = 0; m < 12; m++) out['m' + (m + 1)] = m === mon;
    return out;
  }
