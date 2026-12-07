// Pilot w symulatorze (/pilot/): strona ma wszystkie swoje pliki, a przejściówka sim/web/pilot_adapter.js odpowiada
// na każdy adres, o który pytają skrypty pilota. Prawdziwe pliki z build/pages, prawdziwy rdzeń (.wasm).
//   node tests/sim/pilot_strona.mjs   (po python tools/buduj_symulator.py)
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const strony = path.resolve('build/pages');
const zrodlo = path.resolve('firmware/pilot');
const czytaj = (p) => fs.readFileSync(p, 'utf8');

// ---------- 1. każdy skrypt i arkusz strony istnieje w zbudowanym symulatorze ----------
const html = czytaj(path.join(strony, 'pilot', 'index.html'));
const oryginal = czytaj(path.join(zrodlo, 'index.html'));
const dolaczane = [...html.matchAll(/<(?:script src|link rel="stylesheet" href)="([^"]+)"/g)].map((m) => m[1]);
for (const a of dolaczane) {
  assert.ok(!a.startsWith('/'), 'adres od korzenia nie zadziała na GitHub Pages: ' + a);
  assert.ok(fs.existsSync(path.join(strony, 'pilot', a)), 'strona pilota dołącza plik, którego nie ma: ' + a);
}
const skrypty = [...oryginal.matchAll(/<script src="\/([^"]+)"><\/script>/g)].map((m) => m[1]);
assert.ok(skrypty.length >= 6 && skrypty.includes('plan.js') && skrypty.includes('akt.js'));
for (const nazwa of skrypty) {
  assert.ok(dolaczane.includes(nazwa), 'symulator zgubił skrypt ' + nazwa);
  assert.equal(czytaj(path.join(strony, 'pilot', nazwa)), czytaj(path.join(zrodlo, nazwa)), nazwa + ' różni się od tablicy');
}
assert.ok(dolaczane.indexOf('../pilot_adapter.js') >= 0 && dolaczane.indexOf('../pilot_adapter.js') < dolaczane.indexOf('pilot.js'));

// ---------- 2. przejściówka z prawdziwym rdzeniem ----------
// Zegar stały (dzień z przykładowych danych): wynik nie zależy od daty i godziny przebiegu, więc test nie zacznie
// sam padać za miesiąc ani w nocy. Upływ czasu (limity, restart, potwierdzenie) dodajemy ręcznie.
let przesuniecie = 0;
Date.now = () => Date.UTC(2026, 11, 1, 14, 42) + przesuniecie;
const plik = async (adres) => {
  const url = new URL(String(adres));
  if (url.protocol !== 'file:') return new Response('', { status: 404 });
  const p = fileURLToPath(url);
  return fs.existsSync(p) ? new Response(fs.readFileSync(p)) : new Response('', { status: 404 });
};
const pamiec = new Map();
globalThis.window = { fetch: plik };
globalThis.document = { currentScript: { src: pathToFileURL(path.join(strony, 'pilot_adapter.js')).href }, addEventListener: () => {} };
globalThis.location = { pathname: '/pilot/', origin: 'http://symulator.test' };
Object.defineProperty(globalThis, 'localStorage', {
  configurable: true,
  value: { getItem: (k) => pamiec.get(k) ?? null, setItem: (k, v) => pamiec.set(k, String(v)), removeItem: (k) => pamiec.delete(k) },
});
(0, eval)(czytaj(path.join(strony, 'pilot_adapter.js')));

const api = (adres, metoda = 'GET', tresc) => globalThis.window.fetch(adres, { method: metoda, body: tresc });
const obiekt = async (adres, metoda, tresc) => (await api(adres, metoda, tresc)).json();
const stan = () => obiekt('/api/stan');
const polecenie = (q) => api('/api/polecenie?' + q, 'POST');
const klatka = async () => Buffer.from(await (await api('/api/klatka')).arrayBuffer());
const dioda = (b) => b.some((v) => v !== 0);

const adresy = new Set();
for (const nazwa of skrypty) {
  for (const m of czytaj(path.join(zrodlo, nazwa)).matchAll(/['"`](\/api\/[a-z/]+)/g)) adresy.add(m[1]);
}
assert.ok(adresy.size >= 18, 'adresy pilota: ' + adresy.size);
for (const a of adresy) {
  const r = await api(a, 'POST');
  const tekst = r.headers.get('Content-Type') === 'application/octet-stream' ? '' : await r.text();
  assert.ok(!tekst.includes('nie ma takiego adresu'), 'symulator nie obsługuje ' + a);
}

// ---------- plan doby ----------
await polecenie('c=plan');
let p = await obiekt('/api/plan');
assert.ok(Array.isArray(p.rob) && Array.isArray(p.wek));
assert.equal((await stan()).planWlasny, false);
const samaMapa = '01000101' + '000a00' + '000a00';  // cała doba, oba rodzaje dni: mapa świata
let r = await api('/api/plan/podglad', 'POST', samaMapa);
assert.equal(r.status, 200);
assert.equal((await stan()).planWlasny, false, 'podgląd niczego nie zapisuje');
przesuniecie += 3000;
r = await api('/api/plan', 'POST', samaMapa);
assert.equal(r.status, 200);
assert.equal((await api('/api/plan', 'POST', samaMapa)).status, 429, 'zapis najwyżej co 2 s, jak na tablicy');
let s = await stan();
assert.equal(s.planWlasny, true);
assert.equal(s.ekran, 1, 'po zapisie symulator pokazuje mapę z planu');
p = await obiekt('/api/plan');
assert.deepEqual(p.rob, [[0, 10, 0]]);
assert.equal((await api('/api/plan', 'POST', 'zz')).status, 400);
assert.equal((await api('/api/plan/domyslny', 'POST')).status, 200);
assert.equal((await stan()).planWlasny, false);

// ---------- rysowanie ----------
assert.equal((await obiekt('/api/rysuj/sesja?o=7&k=start', 'POST')).ok, true);
assert.equal((await api('/api/plotno?o=7')).status, 200);
assert.equal((await obiekt('/api/rysunki/zapisz?o=7&n=1', 'POST', 'proba')).ok, true);
assert.ok((await obiekt('/api/rysunki')).r.some((x) => x.n === 1 && x.nazwa === 'proba'));
assert.equal((await obiekt('/api/rysunki/otworz?o=7&n=1', 'POST')).ok, true);
assert.equal((await obiekt('/api/rysunki/usun?o=7&n=1', 'POST')).ok, true);
assert.equal((await obiekt('/api/rysuj/sesja?o=7&k=stop', 'POST')).ok, true);

// ---------- druga sieć w Diagnostyce (udawane nazwy) ----------
s = await stan();
assert.equal(s.wifiSieci, 2);
assert.equal(s.wifiSiecNr, 1);
assert.match(s.wifiSiec1, /SYMULACJA/);
assert.match(s.wifiSiec2, /SYMULACJA/);

// ---------- C3: przypięty kraj, pauza i tempo paska ----------
assert.equal((await polecenie('c=kraj&v=3')).status, 200);
assert.equal((await stan()).krajPrzypiety, 3);
assert.equal((await polecenie('c=tasma&v=1')).status, 200);
assert.equal((await stan()).tasmaPauza, true);
assert.equal((await polecenie('c=tasmatempo&v=2')).status, 200);
await polecenie('c=plan');

// ---------- C5: napis i odliczanie ----------
assert.equal((await polecenie('c=napis&kol=1&t=DZIEN%20DOBRY')).status, 200);
assert.match(JSON.stringify(await stan()), /DZIEN DOBRY/);
assert.equal((await polecenie('c=odlicz&n=0&d=20261231&kol=1&pasek=0&t=SYLWESTER')).status, 200);
assert.match(JSON.stringify(await stan()), /SYLWESTER/);
assert.equal((await polecenie('c=napispasek&min=15')).status, 200);
assert.equal((await polecenie('c=wybor&v=17&min=15')).status, 200);
assert.equal((await stan()).ekran, 13);
assert.ok(dioda(await klatka()));
await polecenie('c=odliczkasuj&n=0');
await polecenie('c=napiskasuj');
await polecenie('c=plan');

// ---------- C6: alarmy ----------
assert.equal((await polecenie('c=alarm&n=0&g=100000000&d=&zap=1')).status, 200);
let al = await obiekt('/api/alarmy');
assert.ok(al.ceny.length > 0 && al.p.length === 1, 'próg widać w /api/alarmy');
assert.equal((await polecenie('c=alarmkasuj&n=0')).status, 400, 'niewywołanego alarmu nie ma czego kasować, jak na tablicy');
assert.equal((await polecenie('c=alarmusun&n=0')).status, 200);
al = await obiekt('/api/alarmy');
assert.equal(al.p.length, 0);

// ---------- Test po wgraniu: cały przebieg na udawanym zegarze, z udawanymi liczbami z rdzenia ----------
{
  const strona = {};
  new Function('document', 'wynik', czytaj(path.join(zrodlo, 'samotest.js')) + '\nwynik.M = SAMOTEST_MODEL;')({ getElementById: () => null }, strona);
  const M = strona.M;
  const w = await M.przebieg(M.parametry(3000), {
    teraz: () => Date.now(),
    spij: async (ms) => { przesuniecie += ms; },
    probka: () => obiekt('/api/samotest'),
    stan,
    postep: () => {},
  }, { powod: '' });
  const o = M.ocen(w);
  assert.ok(w.sym && o.zaliczony && w.udane === 500, o.powody.join(' '));
  assert.match(M.tekst(w, o, 'x'), /SYMULACJA/);
  assert.ok(!/SYMULACJA-DOM|SYMULACJA-TELEFON/.test(M.tekst(w, o, 'x')), 'wynik bez nazw sieci');
}

// ---------- C2: udawana aktualizacja ----------
const akt = () => obiekt('/api/akt');
let a = await akt();
assert.equal(a.sym, 1);
assert.equal((await polecenie('c=aktsprawdz')).status, 200);
a = await akt();
assert.equal(a.s, 2, 'udawane nowsze wydanie');
assert.match(a.opis, /SYMULACJA/);
const przedKodem = await klatka();
assert.equal((await polecenie(`c=aktkod&v=${a.num}`)).status, 200);
const zKodem = await klatka();
assert.ok(!zKodem.equals(przedKodem), 'kod widać na tablicy symulatora');
assert.ok(!JSON.stringify(await akt()).includes('"kod"'), 'kod nie idzie do telefonu');
// Kod "czyta się z tablicy": w symulatorze losuje go przejściówka, więc podstawiamy znane losowanie.
await polecenie('c=aktprzerwij');
const los = Math.random;
Math.random = () => 4821 / 0x100000000;
assert.equal((await polecenie(`c=aktkod&v=${a.num}`)).status, 200);
Math.random = los;
let zle = await polecenie(`c=aktinstaluj&v=${a.num}&kod=0000`);
assert.equal(zle.status, 403);
assert.equal((await zle.json()).kod, 'zly_kod');
assert.equal((await polecenie(`c=aktinstaluj&v=${a.num}&kod=4821`)).status, 200);
const etapy = new Set();
let czarna = false;
for (let i = 0; i < 80; i++) {
  a = await akt();
  etapy.add(a.s);
  if (a.s === 7) czarna ||= !dioda(await klatka());
  if (a.s === 9) break;
}
assert.ok(etapy.has(7) && etapy.has(9), 'etapy: ' + [...etapy]);
assert.ok(czarna, 'panele czarne w trakcie zapisu');
przesuniecie += 5000;
s = await stan();
assert.equal(s.wersja, a.w);
assert.equal(s.aktualizacjaCzeka, true);
assert.equal((await polecenie('c=aktsprawdz')).status, 200);
przesuniecie += 60000;
s = await stan();
assert.equal(s.aktualizacjaCzeka, false);
a = await akt();
assert.equal(a.sym, 1);

console.log(`pilot w symulatorze: ${skrypty.length} skryptów na miejscu, ${adresy.size} adresów obsłużonych, plan, rysowanie, ` +
  'sieci, C3, C5, C6 i udawana aktualizacja działają');
