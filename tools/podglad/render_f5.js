// Klatka makiety F5 "niebo jak geochron" jako piksele (jak render_ref.js dla pozostałych makiet).
//   node render_f5.js <strona.html> '<przełączniki JSON>' <czas ISO UTC>
// Przełączniki: pogoda (pogodnie...), sanie ("brak", "co jakis czas", "bez przerwy"), t (zegar animacji, ms).
process.env.TZ = 'Europe/Warsaw';
const { zaladuj } = require('./makieta_f5');

if (new Date(Date.UTC(2026, 11, 1)).getTimezoneOffset() !== -60) throw new Error('Nie udalo sie ustawic strefy Europe/Warsaw');
const [,, plik, propsJson = '{}', iso] = process.argv;
const p = JSON.parse(propsJson);
const d = new Date(iso);
const { scena } = zaladuj();
const stan = scena.stateFor(d.getFullYear(), d.getMonth(), d.getDate(), d.getHours(), d.getMinutes(), d.getSeconds(),
  p.t ?? 21000, p.pogoda ?? 'pogodnie', 'zamieniony', p.sanie ?? 'brak');
const { fb, info } = scena.render(stan);
const piksele = [];
fb.px.forEach((c, i) => { if (c) piksele.push({ x: i % 128, y: Math.floor(i / 128), w: 1, c }); });
process.stdout.write(JSON.stringify({ file: plik, props: p, czas_utc: iso, info, piksele }));
