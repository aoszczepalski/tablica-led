// Klatka makiety F7 "Mandelbrot" jako piksele (jak render_ref.js dla pozostałych makiet).
//   node makieta_f7.js <F7_Mandelbrot.dc.html> '<przełączniki JSON>' <czas ISO UTC>
// Przełączniki: cel ("po kolei", "koniki morskie", "spirala", "slonie"), paleta, t (sekundy od wejścia na ekran).
//
// Odstępstwo od makiety (zapisane z właścicielem, 1.12.2026): na tablicy liczby podwójnej precyzji są
// programowe, więc iteracja i kolor są liczone w float. Tu to samo z Math.fround przy każdym działaniu,
// z własnym logarytmem (identycznym w C++), żeby wynik zgadzał się co do bitu na każdej platformie.
// BEZ_ODSTEPSTW=1 daje makietę bez zmian (podwójna precyzja).
process.env.TZ = 'Europe/Warsaw';
const fs = require('fs');
const path = require('path');

const KORZEN = path.join(__dirname, '..', '..');

// Pętla po diodach w makiecie (od pierwszej do ostatniej linii) i jej odpowiednik w float.
const POCZATEK = '    for (let j = 0; j < H; j++) {';
const KONIEC = '    L.label(fb, 1, 1, \'MANDELBROT\'';
const PETLA = `    const fl = Math.fround, bity = new Float32Array(1), liczba = new Int32Array(bity.buffer);
    const K = [2.8853900817779268, 0.9617966939259756, 0.5770780163555854, 0.4121985831111324, 0.3205988979753252].map(fl);
    const log2f = (x) => {
      bity[0] = x;
      let e = ((liczba[0] >> 23) & 255) - 127;
      liczba[0] = (liczba[0] & 0x007fffff) | 0x3f800000;
      let m = bity[0];
      if (m > fl(1.41421356)) { m = fl(m * 0.5); e++; }
      const s = fl(fl(m - 1) / fl(m + 1)), s2 = fl(s * s);
      let p = fl(K[3] + fl(s2 * K[4]));
      p = fl(K[2] + fl(s2 * p)); p = fl(K[1] + fl(s2 * p)); p = fl(K[0] + fl(s2 * p));
      return fl(e + fl(s * p));
    };
    const przesuniecie = fl(faza), siedem = fl(0.7);
    for (let j = 0; j < H; j++) {
      const ci = fl(y0 - (j + 0.5) * st);
      for (let i = 0; i < W; i++) {
        const cr = fl(x0 + (i + 0.5) * st);
        let zr = 0, zi = 0, zr2 = 0, zi2 = 0, n = 0;
        const a = fl(cr - 0.25), ci2 = fl(ci * ci), q = fl(fl(a * a) + ci2), b = fl(cr + 1);
        if (fl(q * fl(q + a)) <= fl(0.25 * ci2) || fl(fl(b * b) + ci2) <= 0.0625) n = maxIt;
        while (n < maxIt && fl(zr2 + zi2) <= 256) {
          zi = fl(fl(fl(2 * zr) * zi) + ci); zr = fl(fl(zr2 - zi2) + cr); zr2 = fl(zr * zr); zi2 = fl(zi * zi); n++;
        }
        if (n >= maxIt) continue;
        const nu = fl(fl(n + 1) - log2f(fl(log2f(fl(zr2 + zi2)) * 0.5)));
        let v = fl(fl(log2f(Math.max(nu, 1)) * siedem) + przesuniecie);
        v = fl(v - Math.floor(v));
        let idx = Math.floor(fl(v * N));
        if (idx >= N) idx -= N;
        fb.px[j * W + i] = pal[idx];
      }
    }
`;

const [,, plik, propsJson = '{}', iso] = process.argv;
const props = JSON.parse(propsJson);
const CHWILA = Date.parse(iso);
const Prawdziwa = Date;
global.Date = class extends Prawdziwa {
  constructor(...a) { if (a.length === 0) super(CHWILA); else super(...a); }
  static now() { return CHWILA; }
};

const strona = fs.readFileSync(plik, 'utf8').replace(/\r\n/g, '\n');
let kod = strona.split('data-dc-script')[1].split('>').slice(1).join('>').split('</script>')[0];
const wzorzec = fs.readFileSync(path.join(KORZEN, 'design', 'finalna', 'zrodla_js', 'mandelbrot.js'), 'utf8').replace(/\r\n/g, '\n');
for (const czesc of wzorzec.trim().split('\n\n')) {
  if (!kod.includes(czesc)) throw new Error('Makieta F7 i zrodla_js/mandelbrot.js sie roznia');
}
if (!process.env.BEZ_ODSTEPSTW) {
  const a = kod.indexOf(POCZATEK), b = kod.indexOf(KONIEC);
  if (a < 0 || b < a || kod.indexOf(POCZATEK, a + 1) >= 0) throw new Error('Makieta F7 sie zmienila (petla)');
  kod = kod.slice(0, a) + PETLA + kod.slice(b);
}
const C = new Function('DCLogic', kod + '\nreturn Component;')(class { constructor() { this.props = {}; } });
const c = new C();
c.props = { cel: props.cel, paleta: props.paleta };
c.t0 = CHWILA - Math.round((props.t ?? 38) * 1000);
const px = c.renderVals().px.map((r) => ({ x: parseInt(r.x) / 8, y: parseInt(r.y) / 8, w: parseInt(r.w) / 8, c: r.c }));
process.stdout.write(JSON.stringify({ file: plik, props, czas_utc: iso, piksele: px }));
