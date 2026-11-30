  renderVals() {
    const L = this.core();
    const BLUE = '#5ab4ff', WHITE = '#e6e6e6', AMBER = '#ffb000', GREEN = '#39ff6a', RED = '#ff3b2f', YEL = '#ffc400', GRAY = '#7a7a7a', SEP = '#262626', GOLD = '#ffd23f';
    const pick = this.props.godzina ?? '15:42';
    const stan = this.props.stan_danych ?? 'ok';
    const [hh, mm] = pick.split(':').map(Number);
    const wm = hh * 60 + mm;
    const fb = L.make(128, 64);
    // wiersz A: zegar + faza GPW. W trakcie notowan ciaglych (NOTOWANIA) male sekundy i pasek minuty z jasna glowka (milisekundy) w linii y8
    const V = (this.props.sekundnik ?? 'tak') === 'tak' ? 'C' : 'x';
    const nowD = new Date(); const ss = nowD.getSeconds(), ms = nowD.getMilliseconds();
    const inR = (x, a, b) => x >= a && x < b;
    let ph;
    if (inR(wm, 510, 540)) ph = ['PRZED OTW.', YEL];
    else if (inR(wm, 540, 1010)) ph = ['NOTOWANIA', GREEN];
    else if (inR(wm, 1010, 1020)) ph = ['PRZED ZAMK.', YEL];
    else if (inR(wm, 1020, 1025)) ph = ['DOGRYWKA', YEL];
    else ph = ['ZAMKNIETA', RED];
    const live = ph[0] === 'NOTOWANIA' && V !== 'x';
    const p2 = (n) => String(n).padStart(2, '0');
    const dim = (c, k) => { const h = c.replace('#', ''); const v = [0, 2, 4].map((i) => Math.round(parseInt(h.substr(i, 2), 16) * k)); return '#' + v.map((n) => n.toString(16).padStart(2, '0')).join(''); };
    let bar = false;
    if (!live) {
      L.text(fb, 0, 0, L.hm(wm), L.F5, BLUE);
      L.text(fb, 33, 1, 'GPW', L.F3, GRAY);
      L.rect(fb, 47, 2, 3, 3, ph[1]);
      L.text(fb, 52, 1, ph[0], L.F3, ph[1]);
    } else {
      // zegar HH:MM bez zmian, male sekundy, a linia pod nim jest paskiem minuty z jasna glowka (plynna dzieki milisekundom)
      const t1 = L.hm(wm);
      L.text(fb, 0, 0, t1, L.F5, BLUE);
      const x1 = L.textW(t1, L.F5) + 1;
      L.text(fb, x1, 2, ':' + p2(ss), L.F3, dim(BLUE, 0.62));
      const x3 = x1 + L.textW(':00', L.F3) + 5;
      L.rect(fb, x3, 2, 3, 3, ph[1]);
      L.text(fb, x3 + 5, 1, ph[0], L.F3, ph[1]);
      bar = true;
    }
    if (stan !== 'ok') L.rect(fb, 126, 0, 2, 2, stan === 'awaria' ? RED : YEL);
    const temp = '-3°';
    const tw = L.textW(temp, L.F5);
    L.textR(fb, 123, 0, temp, L.F5, WHITE);
    L.icon(fb, 123 - tw - 9, 0, 'part');
    if (bar) {
      const pos = (ss + ms / 1000) / 60 * 128, i0 = Math.floor(pos), fr = pos - i0;
      const HEAD = '#9fdcff';
      for (let i = 0; i < 128; i++) {
        let c = i < i0 ? dim(BLUE, 0.28) : SEP;
        if (i === i0) c = dim(HEAD, 1 - fr * 0.35);
        else if (i === i0 + 1) c = dim(HEAD, fr * 0.65);
        else if (i === i0 - 1) c = dim(HEAD, 0.45);
        L.set(fb, i, 8, c);
      }
    } else L.rect(fb, 0, 8, 128, 1, SEP);
    // gieldy: [strefa zima min, sesje lokalne] - makieta zaklada dzien roboczy (docelowo kalendarze gield z danych)
    const EX = {
      PL:[60,[[540,1020]]], US:[-300,[[570,960]]], CA:[-300,[[570,960]]], MX:[-360,[[510,900]]], CL:[-180,[[570,960]]], CO:[-300,[[570,960]]], CR:[-360,[[540,780]]],
      GB:[0,[[480,990]]], IE:[0,[[480,990]]], PT:[0,[[480,990]]], IS:[0,[[570,930]]],
      DE:[60,[[540,1050]]], FR:[60,[[540,1050]]], IT:[60,[[540,1050]]], ES:[60,[[540,1050]]], NL:[60,[[540,1050]]], BE:[60,[[540,1050]]], LU:[60,[[540,1050]]], AT:[60,[[540,1050]]], CH:[60,[[540,1050]]],
      SE:[60,[[540,1050]]], NO:[60,[[540,980]]], DK:[60,[[540,1020]]], CZ:[60,[[540,980]]], HU:[60,[[540,1020]]], SK:[60,[[660,930]]], SI:[60,[[555,840]]],
      FI:[120,[[600,1110]]], EE:[120,[[600,960]]], LV:[120,[[600,960]]], LT:[120,[[600,960]]], GR:[120,[[615,1040]]], IL:[120,[[600,1045]]], TR:[180,[[600,1080]]],
      JP:[540,[[540,690],[750,930]]], KR:[540,[[540,930]]], AU:[660,[[600,960]]], NZ:[780,[[600,1005]]]
    };
    const isOpen = (c) => { const e = EX[c]; const lm = ((wm - 60 + e[0]) % 1440 + 1440) % 1440; return e[1].some((s) => lm >= s[0] && lm < s[1]); };
    // rentownosci: PL + para rotujaca co godzine
    const D = {
      PL:[4.00,0,5.21,-0.18], AU:[3.60,0,4.41,0.07], AT:[2.00,0,2.93,0.03], BE:[2.00,0,3.08,0.02], CA:[2.25,-0.25,3.21,-0.05],
      CL:[4.50,0,5.62,0.11], CO:[9.00,-0.25,11.20,-0.32], CR:[3.75,0,6.48,0.05], CZ:[3.50,0,4.31,0.06], DK:[1.60,0,2.52,0.04],
      EE:[2.00,0,null,0], FI:[2.00,0,2.98,0.03], FR:[2.00,0,3.45,0.08], DE:[2.00,0,2.68,0.04], GR:[2.00,0,3.39,-0.02],
      HU:[6.50,0,6.92,-0.15], IS:[7.25,-0.25,6.81,-0.09], IE:[2.00,0,2.91,0.02], IL:[4.25,0,4.09,-0.04], IT:[2.00,0,3.52,0.05],
      JP:[0.75,0.25,1.78,0.12], KR:[2.50,0,3.02,0.01], LV:[2.00,0,3.41,0.00], LT:[2.00,0,3.33,0.02], LU:[2.00,0,2.81,0.03],
      MX:[7.00,-0.25,8.87,-0.21], NL:[2.00,0,2.84,0.04], NZ:[2.50,0,4.52,0.09], NO:[4.00,0,4.01,-0.03], PT:[2.00,0,3.11,0.03],
      SK:[2.00,0,3.48,0.04], SI:[2.00,0,3.19,0.02], ES:[2.00,0,3.22,0.05], SE:[1.75,0,2.61,0.03], CH:[0.00,0,0.31,0.02],
      TR:[38.00,-1.50,30.50,-0.80], GB:[3.75,-0.25,4.45,-0.09], US:[3.75,-0.25,4.12,0.06]
    };
    const OECD = ['DE','GB','JP','FR','IT','ES','NL','CH','SE','NO','DK','FI','AT','BE','IE','PT','GR','CZ','HU','SK','SI','EE','LV','LT','LU','CA','MX','CL','CO','CR','AU','NZ','KR','IL','TR','IS'];
    const npairs = OECD.length / 2;
    const today = new Date();
    const doy = Math.floor((today - new Date(today.getFullYear(), 0, 0)) / 86400000);
    const pi = ((doy * 15 + (hh - 7)) % npairs + npairs) % npairs;
    const pair = [OECD[2 * pi], OECD[2 * pi + 1]];
    L.textR(fb, 53, 10, 'STOPA', L.F3, GRAY);
    L.textR(fb, 87, 10, '10Y', L.F3, GRAY);
    L.textR(fb, 127, 10, 'ZM. 1M', L.F3, GRAY);
    L.text(fb, 0, 10, (pi + 1) + '/' + npairs, L.F3, '#3a3a3a');
    ['PL', 'US', pair[0], pair[1]].forEach((c, i) => {
      const y = 17 + i * 9;
      const d = D[c];
      L.flag(fb, 0, y + 1, c);
      L.text(fb, 9, y, c, L.F5, WHITE);
      L.rect(fb, 22, y + 2, 2, 3, isOpen(c) ? GREEN : RED);
      L.textR(fb, 53, y, L.fmt2(d[0]), L.F5, AMBER);
      L.arrow(fb, 55, y + 2, d[1], GREEN, RED, '#4a4a4a');
      const broken = stan === 'awaria' && c === 'PL';
      if (d[2] === null) { L.textR(fb, 87, y + 2, 'B/D', L.F3, GRAY); L.textR(fb, 127, y + 2, 'BRAK 10Y', L.F3, '#4a4a4a'); return; }
      L.textR(fb, 87, y, L.fmt2(d[2]), L.F5, broken ? YEL : WHITE);
      L.arrow(fb, 89, y + 2, d[3], GREEN, RED, '#4a4a4a');
      if (broken) L.textR(fb, 127, y + 2, 'Z 27.11', L.F3, YEL);
      else L.textR(fb, 127, y, L.sgn(d[3]), L.F5, d[3] > 0.004 ? GREEN : d[3] < -0.004 ? RED : GRAY);
    });
    L.rect(fb, 0, 52, 128, 1, SEP);
    // pasek dolny
    const T = [
      ['SPX','6812',0.31,0], ['NASDAQ','23950',0.52,-4.2], ['BTC','91200',-1.24,-27.5], ['WIG','112450',0.84,0],
      ['DAX','24110',-0.22,-2.1], ['STOXX600','571.2',0.12,-0.8], ['NIKKEI','49800',0.65,-3.4], ['EURUSD','1.1620',-0.08,null],
      ['EURPLN','4.2350',0.03,null], ['USDPLN','3.6450',0.11,null], ['ZLOTO','4120',0.44,-2.9], ['SREBRO','51.20',1.10,0], ['ROPA','63.40',1.05,-57.0]
    ];
    const strip = L.make(3000, 7);
    let x = 2;
    if (stan === 'awaria') { x += L.text(strip, x, 0, '! BRAK: 10Y PL (STOOQ), POKAZUJE 27.11', L.F5, RED) + 10; }
    if (stan === 'stare') { x += L.text(strip, x, 0, '! DANE Z 27.11 18:30, BRAK POLACZENIA', L.F5, YEL) + 10; }
    T.forEach((t) => {
      x += L.text(strip, x, 0, t[0], L.F5, BLUE) + 4;
      x += L.text(strip, x, 0, t[1], L.F5, WHITE) + 4;
      x += L.text(strip, x, 0, L.sgn(t[2]) + '%', L.F5, t[2] > 0 ? GREEN : t[2] < 0 ? RED : GRAY) + 4;
      if (t[3] === 0) { L.set(strip, x + 1, 2, GOLD); L.rect(strip, x, 3, 3, 1, GOLD); L.set(strip, x + 1, 4, GOLD); x += 5; x += L.text(strip, x, 2, 'ATH', L.F3, GOLD) + 4; }
      else if (t[3] !== null) { x += L.text(strip, x, 2, 'ATH ' + L.sgn(t[3], 1) + '%', L.F3, GRAY) + 4; }
      L.set(strip, x + 3, 3, '#3a3a3a');
      x += 9;
    });
    const W = x;
    const two = L.make(W * 2, 7);
    for (let yy = 0; yy < 7; yy++) for (let xx = 0; xx < W; xx++) { const c = strip.px[yy * strip.w + xx]; two.px[yy * two.w + xx] = c; two.px[yy * two.w + xx + W] = c; }
    return {
      px: L.runs(fb),
      tk: { top: (55 * 8) + 'px', w2: (W * 16) + 'px', steps: W, dur: (W / 22).toFixed(1), px: L.runs(two) }
    };
  }
