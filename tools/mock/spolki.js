// Tworzy mock/spolki.json (ekrany WIG20 i MAG 7, docs/14_spolki_makiet.md) z danych PRZYKŁADOWYCH makiet
// (tools/podglad/dane_spolki_przyklad.json). Liczby są zmyślone, tickery prawdziwe; plik ma "mock": true.
//   node tools/mock/spolki.js            zapisuje mock/spolki.json
//   node tools/mock/spolki.js --sprawdz  kończy błędem, gdy plik w repo jest nieaktualny
// Funkcja zbuduj() służy też testom (tests/gen/spolki.js): te same dane trafiają do rdzenia i do makiety.
// Znaczniki świeżości (szara_od_utc, zolta_od_utc) liczy tu uproszczona reguła z makiety (dni robocze bez świąt,
// zamknięcie GPW 17:05 i USA 22:00 czasu warszawskiego). Prawdziwy automat ma liczyć je z kalendarzy giełd.
const fs = require('fs');
const path = require('path');

const KORZEN = path.resolve(__dirname, '..', '..');
const ZAMKNIECIE = { wig20: 17 * 60 + 5, m7: 22 * 60 };  // minuty od północy, czas warszawski

// Czas warszawski na UTC (ms), z regułami czasu letniego z bazy stref.
function warszawaNaUtc(y, mo, d, h, mi) {
  const fmt = new Intl.DateTimeFormat('en-US', { timeZone: 'Europe/Warsaw', hourCycle: 'h23', year: 'numeric', month: 'numeric',
    day: 'numeric', hour: 'numeric', minute: 'numeric' });
  const przesuniecie = (utc) => {
    const p = Object.fromEntries(fmt.formatToParts(new Date(utc)).map((x) => [x.type, Number(x.value)]));
    return Date.UTC(p.year, p.month - 1, p.day, p.hour, p.minute) - utc;
  };
  const cel = Date.UTC(y, mo - 1, d, h, mi);
  let utc = cel - przesuniecie(cel);
  utc = cel - przesuniecie(utc);
  return utc;
}
const iso = (ms) => new Date(ms).toISOString().replace('.000Z', 'Z');

// Chwila zamknięcia n-tej sesji (dnia roboczego) po dniu kursu.
function zamkniecieSesji(dzienKursu, n, rynek) {
  const [y, mo, d] = dzienKursu.split('-').map(Number);
  let dzien = Date.UTC(y, mo - 1, d);
  for (let i = 0; i < n;) {
    dzien += 86400000;
    const w = new Date(dzien).getUTCDay();
    if (w !== 0 && w !== 6) i++;
  }
  const t = new Date(dzien);
  const m = ZAMKNIECIE[rynek];
  return warszawaNaUtc(t.getUTCFullYear(), t.getUTCMonth() + 1, t.getUTCDate(), Math.floor(m / 60), m % 60);
}

const zm = (z) => ({ Y: z.Y ?? null, M: z.M ?? null, W: z.W ?? null, D: z.D ?? null });

function pozycja(p, rynek, etykieta) {
  const o = { t: etykieta };
  if (rynek === 'wig20') o.waga = p.waga;
  else o.kap_bln = p.kapitalizacja_usd / 1e12;
  if (p.kurs != null) {
    o.kurs = p.kurs;
    o.kurs_utc = p.czas_kursu_utc;
    o.szara_od_utc = iso(zamkniecieSesji(p.dzien_kursu, 1, rynek));
    o.zolta_od_utc = iso(zamkniecieSesji(p.dzien_kursu, 2, rynek));
  }
  o.zm = zm(p.zmiany);
  o.ath = p.od_ath ?? null;
  if (p.dywidenda_w_dniu != null) o.dyw = true;
  if (p.zamrozona) o.zam = true;
  return o;
}

function zbuduj(zrodlo, opcje = {}) {
  const wig = zrodlo.wig20.spolki.map((p) => pozycja(p, 'wig20', p.etykieta));
  const m7 = zrodlo.m7.akcje.map((a) => pozycja(a, 'm7', a.ticker === 'GOOGL' ? 'GOOG' : a.ticker));
  return {
    wersja: 1,
    mock: opcje.mock !== false,
    UWAGA: 'MOCK: tickery prawdziwe, wszystkie liczby wymyslone (tools/podglad/dane_spolki_przyklad.json), nie sa notowaniami.',
    zrodlo: 'mock z tools/mock/spolki.js',
    wygenerowano_utc: opcje.wygenerowano ?? '2026-12-04T21:05:00Z',
    wig20: { zm: zm(zrodlo.wig20.indeks.zmiany), spolki: wig },
    m7: { kap_bln: zrodlo.m7.koszyk.kapitalizacja_usd / 1e12, zm: zm(zrodlo.m7.koszyk.zmiany), akcje: m7 },
  };
}

function tekst(plik) {
  const lista = (a) => '[\n' + a.map((e) => '  ' + JSON.stringify(e)).join(',\n') + '\n ]';
  const k = (o) => JSON.stringify(o);
  return '{\n' + [
    '"wersja":1', '"mock":' + plik.mock, '"UWAGA":' + k(plik.UWAGA), '"zrodlo":' + k(plik.zrodlo),
    '"wygenerowano_utc":' + k(plik.wygenerowano_utc),
    '"wig20":{"zm":' + k(plik.wig20.zm) + ',"spolki":' + lista(plik.wig20.spolki) + '}',
    '"m7":{"kap_bln":' + k(plik.m7.kap_bln) + ',"zm":' + k(plik.m7.zm) + ',"akcje":' + lista(plik.m7.akcje) + '}',
  ].join(',\n') + '\n}\n';
}

module.exports = { zbuduj, tekst, warszawaNaUtc, KORZEN };

if (require.main === module) {
  const zrodlo = JSON.parse(fs.readFileSync(path.join(KORZEN, 'tools', 'podglad', 'dane_spolki_przyklad.json'), 'utf8'));
  const tresc = tekst(zbuduj(zrodlo));
  JSON.parse(tresc);
  const cel = path.join(KORZEN, 'mock', 'spolki.json');
  if (process.argv.includes('--sprawdz')) {
    const jest = fs.existsSync(cel) ? fs.readFileSync(cel, 'utf8').replace(/\r\n/g, '\n') : null;
    if (jest !== tresc) { console.error('NIEAKTUALNY: mock/spolki.json. Uruchom: node tools/mock/spolki.js'); process.exit(1); }
    console.log('mock/spolki.json aktualny');
  } else {
    fs.writeFileSync(cel, tresc);
    console.log('zapisany mock/spolki.json');
  }
  console.log('  ' + Buffer.byteLength(tresc) + ' bajtow');
}
