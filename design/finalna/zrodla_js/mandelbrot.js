    const ramp = (stops, n) => {
      const hex = (s) => [1, 3, 5].map((k) => parseInt(s.slice(k, k + 2), 16));
      const out = [];
      for (let i = 0; i < n; i++) {
        const t = i / n * stops.length, a = Math.floor(t), f = t - a;
        const A = hex(stops[a % stops.length]), B = hex(stops[(a + 1) % stops.length]);
        out.push('#' + A.map((v, k) => Math.round(v + (B[k] - v) * f).toString(16).padStart(2, '0')).join(''));
      }
      return out;
    };
    // 24 kolory w kolku: na tablicy i tak jest 4-6 bitow na kanal, a mniej kolorow = dluzsze odcinki.
    // Palety pod daltonizm (01.12.2026): w kazdym obiegu jasnosc idzie od prawie czarnego do bieli i z powrotem,
    // a odcienie tylko z osi niebieski-zolty. Sasiednie pasy roznia sie wiec jasnoscia, nie para czerwony/zielony.
    const PAL = {
      'zloto i blekit': ramp(['#000614', '#0a2a78', '#2a6ee0', '#a0ccff', '#ffffff', '#ffe066', '#e09a1e', '#5a3000'], 24),
      lod: ramp(['#000410', '#06205c', '#1656d0', '#5aaeff', '#d8f0ff', '#ffffff', '#4a90e8', '#0a2a70'], 24),
      szarosci: ramp(['#000000', '#3a3a3a', '#8a8a8a', '#e0e0e0', '#ffffff', '#b8b8b8', '#5a5a5a', '#141414'], 24)
    };

  renderVals() {
    const L = this.core();
    const W = 128, H = 64;
    // cele zoomu: znane miejsca na brzegu zbioru, glebokosc tak, zeby float na ESP32 jeszcze dawal ostry obraz
    const CELE = {
      'koniki morskie': { x: -0.743643887037151, y: 0.131825904205330, z: 100000, n: 'KONIKI MORSKIE' },
      'spirala': { x: -0.7746806106269039, y: -0.1374168856037867, z: 100000, n: 'SPIRALA' },
      'slonie': { x: 0.2869318689, y: 0.0142866939, z: 100000, n: 'DOLINA SLONI' }
    };
    const lista = Object.keys(CELE);
    const ruch = (this.props.ruch ?? 'zoom') === 'zoom';
    const t = ruch ? (Date.now() - (this.t0 || Date.now())) / 1000 : 38;
    // cykl 2 min: 110 s zoomu (lagodny start i hamowanie), 10 s zatrzymania z plynacymi kolorami
    const CYKL = 120, ZOOM = 110;
    const nr = Math.floor(t / CYKL), tc = t - nr * CYKL;
    const wyb = this.props.cel ?? 'po kolei';
    const cel = CELE[wyb === 'po kolei' ? lista[nr % lista.length] : wyb] || CELE['koniki morskie'];
    const u = Math.min(tc, ZOOM) / ZOOM, e = u * u * (3 - 2 * u);
    const zoom = Math.pow(cel.z, e);
    // start: caly zbior na srodku; srodek widoku plynnie dojezdza do celu
    const S = { x: -0.62, y: 0 };
    // do x100 cel plynnie przesuwa sie na srodek ekranu, potem zoom idzie dokladnie w niego
    const f = Math.max(0, 1 - Math.log10(zoom) / 2);
    const cx = cel.x + (S.x - cel.x) * f / zoom, cy = cel.y + (S.y - cel.y) * f / zoom;
    const maxIt = Math.min(600, Math.round(60 + 45 * Math.log2(zoom)));
    const pal = L.PAL[this.props.paleta ?? 'zloto i blekit'] || L.PAL['zloto i blekit'], N = pal.length;
    const faza = t * 0.02;
    const fb = L.make(W, H);
    const w = 3.2 / zoom, h = w * H / W, x0 = cx - w / 2, y0 = cy + h / 2, st = w / W;
    for (let j = 0; j < H; j++) {
      const ci = y0 - (j + 0.5) * st;
      for (let i = 0; i < W; i++) {
        const cr = x0 + (i + 0.5) * st;
        let zr = 0, zi = 0, zr2 = 0, zi2 = 0, n = 0;
        // szybki test: glowna kardioida i duze kolo sa w srodku zbioru, nie trzeba iterowac
        const q = (cr - 0.25) * (cr - 0.25) + ci * ci;
        if (q * (q + (cr - 0.25)) <= 0.25 * ci * ci || (cr + 1) * (cr + 1) + ci * ci <= 0.0625) n = maxIt;
        while (n < maxIt && zr2 + zi2 <= 256) { zi = 2 * zr * zi + ci; zr = zr2 - zi2 + cr; zr2 = zr * zr; zi2 = zi * zi; n++; }
        if (n >= maxIt) continue;
        // gladkie kolorowanie: ulamkowa liczba krokow, potem kolor z palety w kolku
        const nu = n + 1 - Math.log2(Math.log2(zr2 + zi2) / 2);
        const idx = Math.floor(((Math.log2(Math.max(nu, 1)) * 0.7 + faza) % 1 + 1) % 1 * N) % N;
        fb.px[j * W + i] = pal[idx];
      }
    }
    L.label(fb, 1, 1, 'MANDELBROT', '#7a7a7a');
    const zs = 'X' + String(Math.round(zoom)).replace(/\B(?=(\d{3})+(?!\d))/g, ' ');
    L.label(fb, 127 - L.textW(zs), 1, zs, '#e6e6e6');
    L.label(fb, 1, 58, cel.n, '#ffb000');
    const now = new Date(), p2 = (v) => String(v).padStart(2, '0');
    const hm = p2(now.getHours()) + ':' + p2(now.getMinutes());
    L.label(fb, 127 - L.textW(hm), 58, hm, '#5ab4ff');
    return { px: L.runs(fb) };
  }
