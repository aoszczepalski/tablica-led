// Renderuje ekran z makiety .dc.html do JSON (piksele 128x64) bez przegladarki.
// Uzycie: node render_ref.js <plik.dc.html> '<props JSON>' <czas ISO UTC>
// Czas jest zamrazany (Date), wiec wynik jest powtarzalny: nadaje sie na wzorzec "golden" dla rdzenia C++.
// Strefa jest zawsze warszawska: makiety liczą daty w czasie lokalnym, więc w CI (UTC) wyszłyby inne obrazy.
process.env.TZ = 'Europe/Warsaw';
const fs = require('fs');
const { zastosuj } = require('./odstepstwa');
if (new Date(Date.UTC(2026, 0, 1)).getTimezoneOffset() !== -60 || new Date(Date.UTC(2026, 6, 1)).getTimezoneOffset() !== -120) {
  throw new Error('Nie udalo sie ustawic strefy Europe/Warsaw');
}
const [,, file, propsJson = '{}', iso = '2026-11-29T21:00:00Z'] = process.argv;
const FIXED = Date.parse(iso);
const RealDate = Date;
class FixedDate extends RealDate {
  constructor(...a) { if (a.length === 0) super(FIXED); else super(...a); }
  static now() { return FIXED; }
}
FixedDate.UTC = RealDate.UTC; FixedDate.parse = RealDate.parse;
global.Date = FixedDate;
global.atob = (b) => Buffer.from(b, 'base64').toString('binary');
const s = fs.readFileSync(file, 'utf8');
const code = s.split('data-dc-script')[1].split('>').slice(1).join('>').split('</script>')[0];
const C = new Function('DCLogic', zastosuj(code) + '\nreturn Component;')(class { constructor() { this.props = {}; } });
const c = new C(); c.props = JSON.parse(propsJson); c.t0 = FIXED - 20000;
const v = c.renderVals();
const px = (r) => ({ x: parseInt(r.x) / 8, y: parseInt(r.y) / 8, w: parseInt(r.w) / 8, c: r.c });
const out = { file, props: c.props, czas_utc: iso, piksele: v.px.map(px) };
if (v.tk) out.pasek = { y: parseInt(v.tk.top) / 8, piksele: v.tk.px.map(px) };
if (v.cols) out.noc = v.cols.map((k) => ({ nT: parseInt(k.nT) / 8, tT: parseInt(k.tT) / 8, tB: parseInt(k.tB) / 8, nB: parseInt(k.nB) / 8 }));
for (let m = 1; m <= 12; m++) if (v['m' + m]) out.miesiac = m;
process.stdout.write(JSON.stringify(out));
