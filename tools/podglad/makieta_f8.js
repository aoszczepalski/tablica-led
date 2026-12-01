// Klatka makiety F8 "Warszawa z samolotami" jako piksele (jak render_ref.js dla pozostałych makiet).
//   node makieta_f8.js <F8_Warszawa.dc.html> '<przełączniki JSON>' <czas ISO UTC>
// Przełączniki makiety (pora, pogoda, temp, samoloty, dom) oraz t: sekundy animacji i nagrania.
process.env.TZ = 'Europe/Warsaw';
const fs = require('fs');
const path = require('path');
const { zastosuj } = require('./odstepstwa_f8');

// Buduje makietę dla zadanej chwili; zwraca komponent gotowy do renderVals().
function zaladuj(plik, chwilaMs, props) {
  const Prawdziwa = Date;
  global.Date = class extends Prawdziwa {
    constructor(...a) { if (a.length === 0) super(chwilaMs); else super(...a); }
    static now() { return chwilaMs; }
  };
  const strona = fs.readFileSync(plik, 'utf8').replace(/\r\n/g, '\n');
  const kod = zastosuj(strona.split('data-dc-script')[1].split('>').slice(1).join('>').split('</script>')[0]);
  const Klasa = new Function('DCLogic', kod + '\nreturn Component;')(class { constructor() { this.props = {}; } });
  const c = new Klasa();
  c.props = { ...props };
  c.t0 = chwilaMs - Math.round((props.t ?? 21) * 1000);
  return c;
}

module.exports = { zaladuj, DOMYSLNA: path.join(__dirname, '..', '..', 'design', 'finalna', 'F8_Warszawa.dc.html') };

if (require.main === module) {
  if (new Date(Date.UTC(2026, 11, 1)).getTimezoneOffset() !== -60) throw new Error('Nie udalo sie ustawic strefy Europe/Warsaw');
  const [, , plik, propsJson = '{}', iso] = process.argv;
  const c = zaladuj(plik, Date.parse(iso), JSON.parse(propsJson));
  const px = c.renderVals().px.map((r) => ({ x: parseInt(r.x) / 8, y: parseInt(r.y) / 8, w: parseInt(r.w) / 8, c: r.c }));
  process.stdout.write(JSON.stringify({ file: plik, props: c.props, czas_utc: iso, piksele: px }));
}
