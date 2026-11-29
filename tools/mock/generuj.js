// Tworzy mock/dane.json z przykładowych wartości wpisanych w makiety (design/finalna/zrodla_js/).
// Żadnych liczb spoza makiet; plik ma "mock": true.
//   node tools/mock/generuj.js            zapisuje
//   node tools/mock/generuj.js --sprawdz  kończy błędem, gdy plik w repo jest nieaktualny
const fs = require('fs');
const path = require('path');

const KORZEN = path.resolve(__dirname, '..', '..');
const zrodlo = (n) => fs.readFileSync(path.join(KORZEN, 'design', 'finalna', 'zrodla_js', n), 'utf8');

// Wycina z kodu makiety literał stojący po "const NAZWA = " i go oblicza.
function literal(kod, nazwa) {
  const start = kod.indexOf('const ' + nazwa + ' = ');
  if (start < 0) throw new Error('Brak stalej ' + nazwa);
  let i = start + ('const ' + nazwa + ' = ').length;
  const poczatek = i;
  let glebokosc = 0, cudzyslow = null;
  for (; i < kod.length; i++) {
    const c = kod[i];
    if (cudzyslow) { if (c === cudzyslow) cudzyslow = null; continue; }
    if (c === "'" || c === '"') cudzyslow = c;
    else if (c === '{' || c === '[') glebokosc++;
    else if (c === '}' || c === ']') { glebokosc--; if (glebokosc === 0) break; }
  }
  return new Function('return (' + kod.slice(poczatek, i + 1) + ');')();
}

const dzien = zrodlo('dzien.js');
const D = literal(dzien, 'D');
const T = literal(dzien, 'T');
const EX = literal(dzien, 'EX');
const OECD = literal(dzien, 'OECD');
const S = literal(zrodlo('niebo.js'), 'S');

// Przykładowa doba: wtorek 1.12.2026, czas warszawski = UTC+1.
const DATA = '2026-11-30';
const utc = (dzienGrudnia, minuty) => new Date(Date.UTC(2026, 11, dzienGrudnia) + minuty * 60000).toISOString().replace('.000Z', 'Z');

const kody = ['PL', 'US', ...OECD];
const brakujace = kody.filter((k) => !D[k] || !EX[k]);
if (brakujace.length) throw new Error('Brak danych w makiecie dla: ' + brakujace.join(' '));

const warszawa = 60;
const gpw = [['PRZED OTW.', 510, 540], ['NOTOWANIA', 540, 1010], ['PRZED ZAMK.', 1010, 1020], ['DOGRYWKA', 1020, 1025]];
// Godziny faz jak w makiecie: sprawdzamy, że nadal tam są.
for (const [, a, b] of gpw) if (!dzien.includes('inR(wm, ' + a + ', ' + b + ')')) throw new Error('Fazy GPW w makiecie sie zmienily');

// Godzinowa prognoza 18:00-07:00 ze scenariusza "pogodnie" (krótsze tablice trzymają ostatnią wartość).
const sc = S.pogodnie;
const godz = (tab, i) => tab[Math.min(i, tab.length - 1)];
const noc = Array.from({ length: 14 }, (_, i) => ({
  czas_utc: utc(1, 18 * 60 + i * 60 - warszawa),
  T: godz(sc.T, i), Td: godz(sc.Td, i), chm_n: godz(sc.low, i), chm_s: godz(sc.mid, i), chm_w: godz(sc.high, i),
  wiatr: godz(sc.w, i), porywy: godz(sc.g, i), wiatr_250: godz(sc.jet, i), aod: godz(sc.aod, i),
}));

const dane = {
  wersja: 2,
  mock: true,
  wygenerowano_utc: utc(1, 14 * 60 + 42),
  stopy: kody.map((k) => ({ kod: k, wartosc: D[k][0], zmiana_1m: D[k][1], data: DATA, zrodlo: 'mock' })),
  rentownosci_10y: kody.map((k) => (D[k][2] === null
    ? { kod: k, wartosc: null }
    : { kod: k, wartosc: D[k][2], zmiana_1m: D[k][3], data: DATA, zrodlo: 'mock' })),
  pasek: T.map(([nazwa, wartosc, zmiana, odSzczytu]) => ({
    nazwa, wartosc: Number(wartosc), zmiana_proc_1d: zmiana,
    ...(odSzczytu === null ? {} : { od_szczytu_proc: odSzczytu }),
    czas_utc: utc(1, 14 * 60 + 42),
  })),
  gieldy: kody.map((k) => {
    const [strefa, sesje] = EX[k];
    return { kod: k, sesje_utc: [1, 2].flatMap((d) => sesje.map(([a, b]) => [utc(d, a - strefa), utc(d, b - strefa)])) };
  }),
  gpw_fazy_utc: [1, 2].flatMap((d) => gpw.map(([faza, a, b]) => ({ od: utc(d, a - warszawa), do: utc(d, b - warszawa), faza }))),
  // Temperatura i ikona z ekranu dziennego.
  pogoda: { teraz: { temp: -3, ikona: 'part' }, noc },
  ostrzezenia: [],
};
if (!dzien.includes("const temp = '-3°'") || !dzien.includes("'part'")) throw new Error('Temperatura w makiecie sie zmienila');

// Jedna pozycja listy na linię: plik jest mały i nadal czytelny.
const czesci = Object.entries(dane).map(([klucz, v]) => {
  if (Array.isArray(v) && v.length) return JSON.stringify(klucz) + ':[\n' + v.map((e) => JSON.stringify(e)).join(',\n') + '\n]';
  return JSON.stringify(klucz) + ':' + JSON.stringify(v);
});
const tresc = '{\n' + czesci.join(',\n') + '\n}\n';
JSON.parse(tresc);

const cel = path.join(KORZEN, 'mock', 'dane.json');
if (process.argv.includes('--sprawdz')) {
  const jest = fs.existsSync(cel) ? fs.readFileSync(cel, 'utf8').replace(/\r\n/g, '\n') : null;
  if (jest !== tresc) { console.error('NIEAKTUALNY: mock/dane.json. Uruchom: node tools/mock/generuj.js'); process.exit(1); }
  console.log('mock/dane.json aktualny');
} else {
  fs.mkdirSync(path.dirname(cel), { recursive: true });
  fs.writeFileSync(cel, tresc);
  console.log('zapisany mock/dane.json');
}
console.log('  ' + Buffer.byteLength(tresc) + ' bajtow, krajow ' + kody.length + ', notowan ' + T.length);
