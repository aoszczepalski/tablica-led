  core() {
    if (this._core) return this._core;
    const F5 = {
      '0':['.###.','#...#','#..##','#.#.#','##..#','#...#','.###.'],
      '1':['..#..','.##..','..#..','..#..','..#..','..#..','.###.'],
      '2':['.###.','#...#','....#','...#.','..#..','.#...','#####'],
      '3':['#####','...#.','..#..','...#.','....#','#...#','.###.'],
      '4':['...#.','..##.','.#.#.','#..#.','#####','...#.','...#.'],
      '5':['#####','#....','####.','....#','....#','#...#','.###.'],
      '6':['..##.','.#...','#....','####.','#...#','#...#','.###.'],
      '7':['#####','....#','...#.','..#..','.#...','.#...','.#...'],
      '8':['.###.','#...#','#...#','.###.','#...#','#...#','.###.'],
      '9':['.###.','#...#','#...#','.####','....#','...#.','.##..'],
      'A':['.###.','#...#','#...#','#####','#...#','#...#','#...#'],
      'B':['####.','#...#','#...#','####.','#...#','#...#','####.'],
      'C':['.###.','#...#','#....','#....','#....','#...#','.###.'],
      'D':['###..','#..#.','#...#','#...#','#...#','#..#.','###..'],
      'E':['#####','#....','#....','####.','#....','#....','#####'],
      'F':['#####','#....','#....','####.','#....','#....','#....'],
      'G':['.###.','#...#','#....','#.###','#...#','#...#','.####'],
      'H':['#...#','#...#','#...#','#####','#...#','#...#','#...#'],
      'I':['###','.#.','.#.','.#.','.#.','.#.','###'],
      'J':['..###','...#.','...#.','...#.','...#.','#..#.','.##..'],
      'K':['#...#','#..#.','#.#..','##...','#.#..','#..#.','#...#'],
      'L':['#....','#....','#....','#....','#....','#....','#####'],
      'M':['#...#','##.##','#.#.#','#.#.#','#...#','#...#','#...#'],
      'N':['#...#','#...#','##..#','#.#.#','#..##','#...#','#...#'],
      'O':['.###.','#...#','#...#','#...#','#...#','#...#','.###.'],
      'P':['####.','#...#','#...#','####.','#....','#....','#....'],
      'Q':['.###.','#...#','#...#','#...#','#.#.#','#..#.','.##.#'],
      'R':['####.','#...#','#...#','####.','#.#..','#..#.','#...#'],
      'S':['.####','#....','#....','.###.','....#','....#','####.'],
      'T':['#####','..#..','..#..','..#..','..#..','..#..','..#..'],
      'U':['#...#','#...#','#...#','#...#','#...#','#...#','.###.'],
      'V':['#...#','#...#','#...#','#...#','#...#','.#.#.','..#..'],
      'W':['#...#','#...#','#...#','#.#.#','#.#.#','#.#.#','.#.#.'],
      'X':['#...#','#...#','.#.#.','..#..','.#.#.','#...#','#...#'],
      'Y':['#...#','#...#','.#.#.','..#..','..#..','..#..','..#..'],
      'Z':['#####','....#','...#.','..#..','.#...','#....','#####'],
      '.':['.','.','.','.','.','.','#'],
      ',':['..','..','..','..','..','.#','#.'],
      ':':['.','.','#','.','#','.','.'],
      '-':['...','...','...','###','...','...','...'],
      '+':['...','...','.#.','###','.#.','...','...'],
      '%':['##..#','##.#.','...#.','..#..','.#...','.#.##','#..##'],
      "'":['#','#','.','.','.','.','.'],
      '!':['#','#','#','#','#','.','#'],
      '/':['....#','...#.','...#.','..#..','.#...','.#...','#....'],
      '$':['..#..','.####','#.#..','.###.','..#.#','####.','..#..'],
      ' ':['..','..','..','..','..','..','..']
    };
    const F3 = {
      '0':['###','#.#','#.#','#.#','###'], '1':['.#.','##.','.#.','.#.','###'], '2':['###','..#','###','#..','###'],
      '3':['###','..#','###','..#','###'], '4':['#.#','#.#','###','..#','..#'], '5':['###','#..','###','..#','###'],
      '6':['###','#..','###','#.#','###'], '7':['###','..#','..#','.#.','.#.'], '8':['###','#.#','###','#.#','###'],
      '9':['###','#.#','###','..#','###'],
      'A':['.#.','#.#','###','#.#','#.#'], 'B':['##.','#.#','##.','#.#','##.'], 'C':['.##','#..','#..','#..','.##'],
      'D':['##.','#.#','#.#','#.#','##.'], 'E':['###','#..','###','#..','###'], 'F':['###','#..','###','#..','#..'],
      'G':['.##','#..','#.#','#.#','.##'], 'H':['#.#','#.#','###','#.#','#.#'], 'I':['###','.#.','.#.','.#.','###'],
      'J':['..#','..#','..#','#.#','.#.'], 'K':['#.#','#.#','##.','#.#','#.#'], 'L':['#..','#..','#..','#..','###'],
      'M':['#...#','##.##','#.#.#','#...#','#...#'], 'N':['#..#','##.#','#.##','#..#','#..#'],
      'O':['.#.','#.#','#.#','#.#','.#.'], 'P':['##.','#.#','##.','#..','#..'], 'Q':['.#.','#.#','#.#','###','.##'],
      'R':['##.','#.#','##.','#.#','#.#'], 'S':['.##','#..','.#.','..#','##.'], 'T':['###','.#.','.#.','.#.','.#.'],
      'U':['#.#','#.#','#.#','#.#','###'], 'V':['#.#','#.#','#.#','#.#','.#.'], 'W':['#...#','#...#','#.#.#','##.##','#...#'],
      'X':['#.#','#.#','.#.','#.#','#.#'], 'Y':['#.#','#.#','.#.','.#.','.#.'], 'Z':['###','..#','.#.','#..','###'],
      '.':['.','.','.','.','#'], ',':['.','.','.','#','#'], ':':['.','#','.','#','.'], '-':['...','...','###','...','...'],
      '+':['...','.#.','###','.#.','...'], '%':['#.#','..#','.#.','#..','#.#'], "'":['#','#','.','.','.'],
      '!':['#','#','#','.','#'], '/':['..#','..#','.#.','#..','#..'], '(':['.#','#.','#.','#.','.#'], ')':['#.','.#','.#','.#','#.'],
      ' ':['.','.','.','.','.']
    };
    const DEG5 = ['.#.','#.#','.#.','...','...','...','...'];
    const DEG3 = ['##','##','..','..','..'];
    const FLAGS = {
      PL:['WWWWWWW','WWWWWWW','WWWWWWW','RRRRRRR','RRRRRRR'],
      US:['BBBRRRR','BBBWWWW','BBBRRRR','WWWWWWW','RRRRRRR'],
      GB:['WNNRNNW','NWNRNWN','RRRRRRR','NWNRNWN','WNNRNNW'],
      JP:['WWWWWWW','WWWRWWW','WWRRRWW','WWWRWWW','WWWWWWW'],
      AU:['WRWNNNN','RRRNWNN','WRWNNNW','NNNNWNN','NWNNNWN'],
      AT:['RRRRRRR','RRRRRRR','WWWWWWW','RRRRRRR','RRRRRRR'],
      BE:['KKYYYRR','KKYYYRR','KKYYYRR','KKYYYRR','KKYYYRR'],
      CA:['RRWWWRR','RRWRWRR','RRRRRRR','RRWRWRR','RRWWWRR'],
      CL:['BBBWWWW','BWBWWWW','BBBWWWW','RRRRRRR','RRRRRRR'],
      CO:['YYYYYYY','YYYYYYY','YYYYYYY','BBBBBBB','RRRRRRR'],
      CR:['BBBBBBB','WWWWWWW','RRRRRRR','WWWWWWW','BBBBBBB'],
      CZ:['BWWWWWW','BBWWWWW','BBBRRRR','BBRRRRR','BRRRRRR'],
      DK:['RRWRRRR','RRWRRRR','WWWWWWW','RRWRRRR','RRWRRRR'],
      EE:['LLLLLLL','LLLLLLL','KKKKKKK','WWWWWWW','WWWWWWW'],
      FI:['WWBWWWW','WWBWWWW','BBBBBBB','WWBWWWW','WWBWWWW'],
      FR:['BBWWWRR','BBWWWRR','BBWWWRR','BBWWWRR','BBWWWRR'],
      DE:['KKKKKKK','KKKKKKK','RRRRRRR','YYYYYYY','YYYYYYY'],
      GR:['BWBBBBB','WWWWWWW','BWBBBBB','WWWWWWW','BBBBBBB'],
      HU:['RRRRRRR','RRRRRRR','WWWWWWW','GGGGGGG','GGGGGGG'],
      IS:['BWRWBBB','WWRWWWW','RRRRRRR','WWRWWWW','BWRWBBB'],
      IE:['GGWWWOO','GGWWWOO','GGWWWOO','GGWWWOO','GGWWWOO'],
      IL:['BBBBBBB','WWWBWWW','WWBWBWW','WWWBWWW','BBBBBBB'],
      IT:['GGWWWRR','GGWWWRR','GGWWWRR','GGWWWRR','GGWWWRR'],
      KR:['KWWWWWK','WWRRRWW','WWWWWWW','WWBBBWW','KWWWWWK'],
      LV:['MMMMMMM','MMMMMMM','WWWWWWW','MMMMMMM','MMMMMMM'],
      LT:['YYYYYYY','YYYYYYY','GGGGGGG','RRRRRRR','RRRRRRR'],
      LU:['RRRRRRR','RRRRRRR','WWWWWWW','LLLLLLL','LLLLLLL'],
      MX:['GGWWWRR','GGWWWRR','GGWOWRR','GGWWWRR','GGWWWRR'],
      NL:['RRRRRRR','RRRRRRR','WWWWWWW','BBBBBBB','BBBBBBB'],
      NZ:['WRWNNNN','RRRNNRN','WRWNRNR','NNNNNRN','NNNNNNN'],
      NO:['RWBWRRR','WWBWWWW','BBBBBBB','WWBWWWW','RWBWRRR'],
      PT:['GGGRRRR','GGYRRRR','GYYYRRR','GGYRRRR','GGGRRRR'],
      SK:['WWWWWWW','WRWWWWW','BRBBBBB','RBRRRRR','RRRRRRR'],
      SI:['WWWWWWW','WBWWWWW','BBBBBBB','RRRRRRR','RRRRRRR'],
      ES:['RRRRRRR','YYYYYYY','YRYYYYY','YYYYYYY','RRRRRRR'],
      SE:['BBYBBBB','BBYBBBB','YYYYYYY','BBYBBBB','BBYBBBB'],
      CH:['RRRRRRR','RRRWRRR','RRWWWRR','RRRWRRR','RRRRRRR'],
      TR:['RRRRRRR','RWWRRRR','WRRRWRR','RWWRRRR','RRRRRRR'],
      EZ:['BBBBBBB','BBBYBBB','BBYBYBB','BBBYBBB','BBBBBBB']
    };
    const FC = { R:'#e01428', W:'#d8d8d8', B:'#1e3cc8', N:'#14288c', L:'#5aaae6', G:'#009640', Y:'#ffc800', K:'#3c3c3c', O:'#ff7800', M:'#962030' };
    const ICONS = {
      sun:['...Y...','.Y.Y.Y.','..YYY..','YYYYYYY','..YYY..','.Y.Y.Y.','...Y...'],
      cloud:['.......','..WW...','.WWWWW.','WWWWWWW','WWWWWWW','.......','.......'],
      part:['.Y.....','YYYWW..','.YWWWWW','.WWWWWW','WWWWWWW','.......','.......'],
      rain:['..WW...','.WWWWW.','WWWWWWW','.......','L.L.L..','.L.L.L.','.......'],
      snow:['..WW...','.WWWWW.','WWWWWWW','.......','W.W.W..','.W.W.W.','.......'],
      moon:['..YY...','.YY....','YY.....','YY.....','YY.....','.YY....','..YY...'],
      drop:['...L...','..LLL..','.LLLLL.','LLLLLLL','LLLLLLL','.LLLLL.','..LLL..'],
      therm:['..W....','.W.W...','.WRW...','.WRW...','WRRRW..','WRRRW..','.WWW...'],
      star:['...Y...','...Y...','YYYYYYY','.YYYYY.','..YYY..','.YY.YY.','YY...YY'],
      eye:['.......','..WWW..','.W.L.W.','W.LLL.W','.W.L.W.','..WWW..','.......'],
      npart:['.YY....','YY.WW..','YYWWWWW','.WWWWWW','WWWWWWW','.......','.......'],
      fog:['.WWWW..','WWWWWWW','.......','WWWWWW.','.......','.WWWWWW','.......'],
      storm:['..WW...','.WWWWW.','WWWWWWW','..YY...','.YY....','.YYYY..','...YY..'],
      thermc:['..W....','.W.W...','.WLW...','.WLW...','WLLLW..','WLLLW..','.WWW...']
    };
    const IC = { Y:'#ffd23f', W:'#c8c8d2', L:'#5ab4ff', R:'#ff3b2f' };
    const make = (w, h) => ({ w, h, px: new Array(w * h).fill(null) });
    const set = (fb, x, y, c) => { if (x >= 0 && y >= 0 && x < fb.w && y < fb.h) fb.px[y * fb.w + x] = c; };
    const rect = (fb, x, y, w, h, c) => { for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) set(fb, x + i, y + j, c); };
    const glyph = (font, ch) => font[ch] || font[' '];
    const textW = (s, font, sc = 1) => { let w = 0; for (const ch of s) { const g = ch === '°' ? (font === F5 ? DEG5 : DEG3) : glyph(font, ch); w += (g[0].length + 1) * sc; } return Math.max(0, w - sc); };
    const text = (fb, x, y, s, font, c, sc = 1) => {
      let cx = x;
      for (const ch of s) {
        const g = ch === '°' ? (font === F5 ? DEG5 : DEG3) : glyph(font, ch);
        for (let r = 0; r < g.length; r++) for (let k = 0; k < g[r].length; k++) if (g[r][k] === '#') rect(fb, cx + k * sc, y + r * sc, sc, sc, c);
        cx += (g[0].length + 1) * sc;
      }
      return cx - x - sc;
    };
    const textR = (fb, xr, y, s, font, c, sc = 1) => text(fb, xr - textW(s, font, sc) + 1, y, s, font, c, sc);
    const textC = (fb, xc, y, s, font, c, sc = 1) => text(fb, Math.round(xc - textW(s, font, sc) / 2), y, s, font, c, sc);
    const pix = (fb, x, y, rows, pal) => { for (let r = 0; r < rows.length; r++) for (let k = 0; k < rows[r].length; k++) { const ch = rows[r][k]; if (ch !== '.' && pal[ch]) set(fb, x + k, y + r, pal[ch]); } };
    const flag = (fb, x, y, code) => pix(fb, x, y, FLAGS[code] || FLAGS.EZ, FC);
    const icon = (fb, x, y, name) => pix(fb, x, y, ICONS[name], IC);
    const arrow = (fb, x, y, d, cUp, cDn, cFlat) => {
      if (d > 0.004) { set(fb, x + 2, y, cUp); rect(fb, x + 1, y + 1, 3, 1, cUp); rect(fb, x, y + 2, 5, 1, cUp); }
      else if (d < -0.004) { rect(fb, x, y, 5, 1, cDn); rect(fb, x + 1, y + 1, 3, 1, cDn); set(fb, x + 2, y + 2, cDn); }
      else rect(fb, x + 1, y + 1, 3, 1, cFlat);
    };
    const runs = (fb, ox = 0, oy = 0) => {
      const out = [];
      for (let y = 0; y < fb.h; y++) {
        let x = 0;
        while (x < fb.w) {
          const c = fb.px[y * fb.w + x];
          if (!c) { x++; continue; }
          let e = x + 1;
          while (e < fb.w && fb.px[y * fb.w + e] === c) e++;
          out.push({ x: ((x + ox) * 8) + 'px', y: ((y + oy) * 8) + 'px', w: ((e - x) * 8) + 'px', c });
          x = e;
        }
      }
      return out;
    };
    const fmt2 = (v) => (Math.round(v * 100) / 100).toFixed(2);
    const sgn = (v, d = 2) => (v > 0 ? '+' : v < 0 ? '-' : '') + Math.abs(v).toFixed(d);
    const hm = (x) => { const v = ((Math.round(x) % 1440) + 1440) % 1440; return String(Math.floor(v / 60)).padStart(2, '0') + ':' + String(v % 60).padStart(2, '0'); };
    const sunAlt = (lat, lon, utcMs) => {
      const d = (utcMs - Date.UTC(2000, 0, 1, 12)) / 86400000;
      const g = (357.529 + 0.98560028 * d) * Math.PI / 180;
      const q = 280.459 + 0.98564736 * d;
      const L = (q + 1.915 * Math.sin(g) + 0.020 * Math.sin(2 * g)) * Math.PI / 180;
      const e = (23.439 - 0.00000036 * d) * Math.PI / 180;
      const dec = Math.asin(Math.sin(e) * Math.sin(L));
      const ra = Math.atan2(Math.cos(e) * Math.sin(L), Math.cos(L));
      const gmst = (18.697374558 + 24.06570982441908 * d) % 24;
      const ha = ((gmst * 15 + lon) * Math.PI / 180) - ra;
      const la = lat * Math.PI / 180;
      return { alt: Math.asin(Math.sin(la) * Math.sin(dec) + Math.cos(la) * Math.cos(dec) * Math.cos(ha)) * 180 / Math.PI, dec: dec * 180 / Math.PI, ra, gmst };
    };
    const moonPhase = (utcMs) => { const syn = 29.530588853; const ref = Date.UTC(2000, 0, 6, 18, 14); let p = ((utcMs - ref) / 86400000 / syn) % 1; if (p < 0) p += 1; return p; };
    const RAD = Math.PI / 180;
    const jd = (ms) => (ms - Date.UTC(2000, 0, 1, 12)) / 86400000;
    const lst = (ms, lon) => ((280.46061837 + 360.98564736629 * jd(ms) + lon) % 360 + 360) % 360 * RAD;
    const moonPos = (ms) => {
      const d = jd(ms), e = 23.4397 * RAD;
      const L = (218.316 + 13.176396 * d) * RAD, M = (134.963 + 13.064993 * d) * RAD, F = (93.272 + 13.229350 * d) * RAD;
      const D = (297.850 + 12.190749 * d) * RAD, Ms = (357.529 + 0.98560028 * d) * RAD;
      const l = L + RAD * (6.289 * Math.sin(M) + 1.274 * Math.sin(2 * D - M) + 0.658 * Math.sin(2 * D) + 0.214 * Math.sin(2 * M) - 0.186 * Math.sin(Ms) - 0.114 * Math.sin(2 * F));
      const b = RAD * 5.128 * Math.sin(F);
      const ra = Math.atan2(Math.sin(l) * Math.cos(e) - Math.tan(b) * Math.sin(e), Math.cos(l));
      const dec = Math.asin(Math.sin(b) * Math.cos(e) + Math.cos(b) * Math.sin(e) * Math.sin(l));
      return { ra, dec, lon: l };
    };
    const altOf = (ra, dec, lat, lon, ms) => {
      const H = lst(ms, lon) - ra, la = lat * RAD;
      return { alt: Math.asin(Math.sin(la) * Math.sin(dec) + Math.cos(la) * Math.cos(dec) * Math.cos(H)) / RAD, H };
    };
    this._core = { F5, F3, make, set, rect, text, textW, textR, textC, pix, flag, icon, arrow, runs, fmt2, sgn, hm, sunAlt, moonPhase, moonPos, altOf, lst, jd, RAD, FC, IC };
    return this._core;
  }
