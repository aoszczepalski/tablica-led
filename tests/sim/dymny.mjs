// Test zbudowanego symulatora: ten sam plik .wasm i ten sam rdzen.js, których używa strona.
//   node tests/sim/dymny.mjs   (po python tools/buduj_symulator.py)
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import { pathToFileURL } from 'node:url';
import path from 'node:path';

const katalog = path.resolve('build/pages');
// Skrypty strony muszą się w ogóle parsować (przeglądarka inaczej pokazuje pustą stronę).
for (const plik of ['app.js', 'prywatne.js', 'rdzen.js', 'zrodla.js', 'pilot_adapter.js']) {
  execFileSync(process.execPath, ['--input-type=module', '--check'],
    { input: fs.readFileSync(path.join(katalog, plik)), stdio: ['pipe', 'ignore', 'inherit'] });
}
const { wczytajRdzen, EKRANY } = await import(pathToFileURL(path.join(katalog, 'rdzen.js')));
const r = await wczytajRdzen(fs.readFileSync(path.join(katalog, 'symulator.wasm')));

r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0 });
const czas = (g, m) => r.czasWarszawski(2026, 12, 1, g, m);
assert.equal(czas(15, 42), Date.UTC(2026, 11, 1, 14, 42));
assert.equal(r.progOstrzezenia, 3.5);
assert.equal(r.bezpiecznik, 5);

const plan = [[7, 0, 5], [7, 2, 0], [15, 42, 0], [22, 0, 2], [22, 30, 3], [22, 35, 1], [22, 50, 2]];
for (const [g, m, ekran] of plan) {
  const s = r.rysuj({ teraz: czas(g, m) });
  assert.equal(s.pokazany, ekran, `${g}:${m} powinno być: ${EKRANY[ekran]}`);
  assert.equal(s.godzina, g);
  assert.equal(s.minuta, m);
  assert.ok(s.poczatek <= czas(g, m) && czas(g, m) < s.koniec);
  assert.ok(s.ampery > 0.8 && s.ampery <= r.progOstrzezenia, 'prąd poza zakresem: ' + s.ampery);
  assert.equal(r.klatka().length, 128 * 64 * 3);
  assert.equal(r.podglad().length, 128 * 64 * 4);
}

// Pilot: te same polecenia, które przyjmie tablica. Czas jest czasem symulacji.
{
  const t0 = czas(12, 10);
  assert.throws(() => r.polecenie('nie-ma'), /nieznane polecenie/);
  assert.equal(r.polecenie('ekran', 99, 15, t0), false, 'zły numer ekranu');
  assert.equal(r.polecenie('ekran', 3, 15, t0), true);
  let s = r.rysuj({ teraz: t0 + 14 * 60000 });
  assert.equal(s.pokazany, 3);
  assert.ok(s.reczny && s.recznyOd === t0 && s.recznyDo === t0 + 15 * 60000);
  assert.equal(s.wedlugPlanu, 0);
  s = r.rysuj({ teraz: t0 + 15 * 60000 });  // po 15 minutach z powrotem plan
  assert.ok(!s.reczny && s.pokazany === s.wedlugPlanu);
  r.polecenie('ekran', 1, 0, t0);
  r.polecenie('ciemniej', 0, 0, t0);
  r.polecenie('ciemniej', 0, 0, t0);
  s = r.rysuj({ teraz: t0 + 3 * 3600000 });
  assert.ok(s.reczny && s.recznyDo === -1 && s.jasnoscReczna === -20);
  assert.equal(s.jasnosc <= 80, true);
  r.polecenie('wygas', 0, 0, t0);
  s = r.rysuj({ teraz: t0 });
  assert.ok(s.wygaszona && s.jasnosc === 0);
  r.polecenie('plan', 0, 0, t0);
  s = r.rysuj({ teraz: t0 });
  assert.ok(!s.reczny && !s.wygaszona && s.jasnoscReczna === 0);
  r.polecenie('f8', 0, 0, t0);
  assert.equal(r.rysuj({ teraz: t0 + 60000 }).pokazany, 7);
  r.polecenie('plan', 0, 0, t0);
}

// Wybór ekranu z pilota (core/screen_choice): bez danych heat przycisk nieaktywny, z danymi ekran zostaje bez końca.
{
  const t0 = czas(12, 10);
  assert.equal(r.dostepnoscWyboru(2), 3, 'heat bez wczytanego pliku: brak danych');
  assert.equal(r.wybierzEkran(2, t0), false, 'nieaktywny wiersz nie przełącza');
  assert.notEqual(r.rysuj({ teraz: t0 }).pokazany, 8);
  assert.equal(r.wczytajHeat(fs.readFileSync('mock/heatmapy.json', 'utf8')), 4);
  assert.equal(r.dostepnoscWyboru(2), 0);
  assert.equal(r.dostepnoscWyboru(5), 3, 'WIG20 bez wczytanego spolki.json: brak danych');
  assert.equal(r.wybierzEkran(5, t0), false);
  assert.deepEqual(Array.from(r.wczytajSpolki(fs.readFileSync('mock/spolki.json', 'utf8'))), [20, 7]);
  assert.equal(r.dostepnoscWyboru(5), 0);
  assert.equal(r.dostepnoscWyboru(6), 0);
  assert.equal(r.wybierzEkran(6, t0), true);
  assert.equal(r.rysuj({ teraz: t0 }).pokazany, 10, 'MAG 7 zostaje bez wygasania');
  assert.equal(r.wybierzEkran(5, t0), true);
  assert.equal(r.rysuj({ teraz: t0 + 86400000 }).pokazany, 9, 'WIG20 zostaje bez wygasania');
  assert.equal(r.wybierzEkran(0, t0), true);
  assert.equal(r.wybierzEkran(2, t0), true);
  for (const dni of [0, 1, 9]) assert.equal(r.rysuj({ teraz: t0 + dni * 86400000 }).pokazany, 8, 'heat zostaje bez wygasania');
  assert.equal(r.wybierzEkran(0, t0), true, 'NOTOWANIA czyści wybór');
  assert.notEqual(r.rysuj({ teraz: t0 }).pokazany, 8);
  r.polecenie('plan', 0, 0, t0);
}

// Kalendarz: bez pliku przyciski nieaktywne, z plikiem wybór widoku zostaje bez końca (ekran 11).
{
  const t0 = czas(12, 10);
  assert.equal(r.dostepnoscWyboru(7), 3, 'kalendarz bez wczytanego pliku: brak danych');
  assert.equal(r.wybierzEkran(7, t0), false);
  assert.equal(r.wczytajKalendarz(fs.readFileSync('mock/kalendarz.json', 'utf8')), 32);
  assert.equal(r.dostepnoscWyboru(9), 0);
  for (const wiersz of [7, 8, 9]) {
    assert.equal(r.wybierzEkran(wiersz, t0), true);
    assert.equal(r.rysuj({ teraz: t0 }).pokazany, 11);
    assert.ok(r.klatka().some((v) => v > 0));
  }
  assert.equal(r.wybierzEkran(0, t0), true);
  r.polecenie('plan', 0, 0, t0);
}

// Strona wybiera ekrany tabelą rdzenia (core/screen_choice), a pilot z firmware/pilot dostaje stan i polecenia z rdzenia.
{
  const { ETYKIETY_WYBORU } = await import(pathToFileURL(path.join(katalog, 'rdzen.js')));
  const tabela = r.tabelaWyboru();
  assert.equal(tabela.length, 18);
  for (const w of tabela) assert.ok(ETYKIETY_WYBORU[w.id], 'brak napisu dla wiersza ' + w.id);
  assert.equal(Object.keys(ETYKIETY_WYBORU).length, tabela.length, 'napis bez wiersza w tabeli rdzenia');
  assert.deepEqual(tabela.filter((w) => w.tylkoNaCzas).map((w) => w.id), ['inne.f8']);
  const wiersz = (id) => tabela.findIndex((w) => w.id === id);

  const t0 = czas(12, 10);
  r.polecenie('plan', 0, 0, t0);
  r.rysuj({ teraz: t0 });
  const stan = () => JSON.parse(r.stanPilota(t0));
  let st = stan();
  assert.equal(st.wyborDost.length, 18);
  assert.equal(st.teraz, t0);
  // Wszystkie nowe ekrany mają dane z mocka (heat, WIG20, MAG 7, kalendarz) i rysują coś na tablicy.
  const ekrany = { 'heat.sp500': 8, 'heat.wig': 8, 'heat.stoxx600': 8, 'heat.krypto': 8, 'omowienia.wig20': 9,
    'omowienia.mag7': 10, 'kalendarz.dzien': 11, 'kalendarz.tydzien': 11, 'kalendarz.miesiac': 11,
    'swiat.mapa': 1, 'swiat.niebo': 2, 'swiat.uklad': 3, 'swiat.swieta': 5, 'inne.mandelbrot': 6 };
  const klatki = new Map();
  for (const [id, ekran] of Object.entries(ekrany)) {
    const w = wiersz(id);
    assert.equal(st.wyborDost[w], 0, id + ' powinien być dostępny z danymi z paczki');
    assert.equal(r.wybierzEkran(w, t0), true, id);
    assert.equal(r.rysuj({ teraz: t0, naEkranie: 5000 }).pokazany, ekran, id);
    const k = Buffer.from(r.klatka());
    assert.ok(k.some((v) => v > 0), id + ': pusta klatka');
    klatki.set(id, k);
  }
  for (const grupa of [['heat.sp500', 'heat.wig', 'heat.stoxx600', 'heat.krypto'], ['kalendarz.dzien', 'kalendarz.tydzien', 'kalendarz.miesiac']]) {
    for (let i = 0; i < grupa.length; i++) for (let j = i + 1; j < grupa.length; j++) {
      assert.ok(!klatki.get(grupa[i]).equals(klatki.get(grupa[j])), `${grupa[i]} i ${grupa[j]} wyglądają tak samo`);
    }
  }
  // Rysowanie (C11): ta sama usługa co na tablicy. Wiersz dostępny, "na stałe" tylko z zapisanym rysunkiem, na czas pokazuje płótno.
  {
    const w = wiersz('inne.rysowanie');
    const ja = 123456789;
    assert.equal(st.wyborDost[w], 0, 'Rysowanie jest dostępne w symulatorze');
    assert.equal(r.wybierzEkran(w, t0), false, 'na stałe bez zapisanego rysunku rdzeń odrzuca');
    assert.equal(r.rysunekOp(0, ja, 0, undefined, t0).status, 0, 'start sesji');
    assert.equal(r.rysunekOp(0, 987, 0, undefined, t0).status, 2, 'drugi telefon dostaje "zajęte"');
    const paczka = Uint8Array.of(1, 1, 0, 1 | (2 << 2), 255, 40, 40, 2, 10, 10, 60, 30);  // linia czerwona, grubość 3, koniec
    const odp = r.rysunekOp(2, ja, 0, paczka, t0);
    assert.equal(odp.status, 0);
    assert.equal(odp.seq, 1);
    assert.equal(r.rysunekOp(2, ja, 0, paczka, t0).status, 1, 'powtórzona paczka to powtórka, nie rysuje drugi raz');
    const plotno = r.plotnoRysowania();
    assert.equal(plotno.length, 128 * 64 * 3);
    assert.deepEqual(Array.from(plotno.slice((10 * 128 + 10) * 3, (10 * 128 + 10) * 3 + 3)), [255, 40, 40]);
    assert.equal(r.wybierzEkranNaCzas(w, 15, t0), true, 'na czas pokazuje bieżące płótno');
    assert.equal(r.rysuj({ teraz: t0 }).pokazany, 12);
    assert.ok(Buffer.from(r.klatka()).some((v) => v > 200), 'rysunek jest na klatce');
    const zapis = r.rysunekOp(3, ja, 0, new TextEncoder().encode('Domek'), t0);
    assert.equal(zapis.status, 0);
    assert.equal(zapis.slot, 1);
    assert.equal(r.rysunekOp(6, ja, 1, undefined, t0).status, 0, 'rysunek na stałe');
    const lista = JSON.parse(r.listaRysunkow());
    assert.equal(lista.pin, 1);
    assert.equal(lista.r.find((x) => x.n === 1).nazwa, 'Domek');
    assert.equal(r.wybierzEkran(w, t0), true, 'na stałe z zapisanym rysunkiem');
    assert.equal(r.rysuj({ teraz: t0 }).pokazany, 12);
    assert.ok(Buffer.from(r.klatka()).some((v) => v > 200), 'zapisany rysunek jest na klatce');
    assert.equal(r.rysunekOp(1, ja, 0, undefined, t0).status, 0, 'koniec sesji');
    r.wybierzEkran(0, t0);
    r.rysunekOp(7, ja, 0, undefined, t0);
  }
  // Napis i odliczanie (C5): te same polecenia co na tablicy (logika/napis_zapis), pełny ekran i pasek.
  {
    const w = wiersz('inne.napis');
    assert.equal(st.wyborDost[w], 3, 'bez napisu wiersz jest "brak danych"');
    assert.equal(r.polecenieTresci('c=wybor&v=1', t0), 0, 'zwykłe polecenie idzie dalej');
    assert.equal(r.polecenieTresci('c=napis&t=ma%C5%82e', t0), -1, 'tablica odrzuca tekst bez normalizacji');
    assert.equal(r.polecenieTresci('c=napis&kol=0&t=WITAJ%20W%20DOMU', t0), 1);
    assert.equal(r.polecenieTresci('c=odlicz&n=0&d=20261224&kol=2&t=URLOP', t0), 1);
    assert.equal(stan().napis, 'WITAJ W DOMU');
    assert.equal(stan().odl[0].t, 'URLOP');
    assert.equal(r.wybierzEkranNaCzas(w, 15, t0), true);
    assert.equal(r.rysuj({ teraz: t0 }).pokazany, 13);
    const napis = Buffer.from(r.klatka());
    r.rysuj({ teraz: t0, naEkranie: 9000 });
    assert.ok(!napis.equals(Buffer.from(r.klatka())), 'druga strona to odliczanie');
    r.wybierzEkran(0, t0);
    assert.equal(r.poleceniePilota('napispasek', '0', '15', t0), true);
    assert.equal(stan().napisPasek, t0 + 15 * 60000);
    r.polecenieTresci('c=napiskasuj', t0);
    r.polecenieTresci('c=odliczkasuj&n=0', t0);
    assert.equal(stan().napisPasek, 0);
    r.polecenie('plan', 0, 0, t0);
  }
  // Alarmy cen (C6): te same polecenia i ta sama ocena co na tablicy; alarm zapala dopiero nowy plik danych.
  {
    const plik = fs.readFileSync('mock/dane.json', 'utf8');
    const drozej = plik.replace('"wygenerowano_utc":"2026-12-01T14:42:00Z"', '"wygenerowano_utc":"2026-12-01T14:57:00Z"')
      .replace('"nazwa":"BTC","wartosc":91200', '"nazwa":"BTC","wartosc":95000');
    assert.notEqual(drozej, plik);
    r.wczytajDane(plik);
    r.rysuj({ teraz: t0, ekran: 0 });
    const bez = Buffer.from(r.klatka());
    assert.equal(r.polecenieTresci('c=alarm&n=11&g=1&d=2', t0), -1);
    assert.equal(r.polecenieTresci('c=alarm&n=11&g=93000&d=&zap=1', t0), 1);
    r.rysuj({ teraz: t0, ekran: 0 });
    assert.equal(JSON.parse(r.alarmy()).p[0].sg, 1, 'gotowy');
    assert.equal(stan().alarmy.length, 0);
    r.wczytajDane(drozej);
    r.rysuj({ teraz: t0, ekran: 0 });
    assert.equal(stan().alarmy[0].n, 11);
    assert.ok(!bez.equals(Buffer.from(r.klatka())), 'baner na pasku');
    assert.equal(r.polecenieTresci('c=alarmkasuj&n=11', t0), 1);
    assert.equal(r.polecenieTresci('c=alarmusun&n=11', t0), 1);
    r.rysuj({ teraz: t0, ekran: 0 });
    assert.equal(stan().alarmN, 0);
    r.wczytajDane(plik);
  }
  assert.equal(st.wyborDost[wiersz('inne.f8')], 0, 'F8 jest w symulatorze włączone');
  assert.equal(r.wybierzEkran(wiersz('inne.f8'), t0), false, 'F8 na stałe rdzeń odrzuca');

  // Wybór z czasem (tryby 15 min, 1 h, 3 h): po czasie wraca poprzedni wybór na stałe.
  r.wybierzEkran(wiersz('swiat.mapa'), t0);
  for (const minuty of [15, 60, 180]) {
    assert.equal(r.wybierzEkranNaCzas(wiersz('omowienia.mag7'), minuty, t0), true);
    let s = r.rysuj({ teraz: t0 + (minuty - 1) * 60000 });
    assert.equal(s.pokazany, 10);
    assert.equal(s.wyborCzas, wiersz('omowienia.mag7'));
    assert.equal(s.wyborCzasDo, t0 + minuty * 60000);
    s = r.rysuj({ teraz: t0 + minuty * 60000 + 1000 });
    assert.equal(s.pokazany, 1, 'po czasie wraca wybór na stałe (mapa)');
  }
  assert.equal(r.wybierzEkranNaCzas(wiersz('inne.f8'), 15, t0), true, 'F8 na czas jest dozwolone');
  r.polecenie('plan', 0, 0, t0);

  // Pilot: to samo polecenie z adresu (nazwa, v, min jako teksty) i stan JSON jak /api/stan tablicy.
  assert.equal(r.poleceniePilota('wybor', String(wiersz('kalendarz.tydzien')), '60', t0), true);
  r.rysuj({ teraz: t0 });
  st = JSON.parse(r.stanPilota(t0));
  assert.equal(st.wyborCzas, wiersz('kalendarz.tydzien'));
  assert.equal(st.wyborCzasDo, t0 + 3600000);
  assert.equal(st.ekran, 11);
  assert.equal(r.poleceniePilota('wybor', '999', '0', t0), false, 'zły wiersz');
  assert.equal(r.poleceniePilota('nie-ma-takiego', '0', '0', t0), false);
  assert.equal(r.poleceniePilota('wybor', 'abc', '0', t0), false);
  assert.equal(r.poleceniePilota('plan', '0', '0', t0), true);
  r.rysuj({ teraz: t0 });
  st = JSON.parse(r.stanPilota(t0));
  assert.equal(st.wyborCzas, -1);
  assert.equal(st.wybor, -1);
  assert.equal(st.wersja, 'symulator');
}

// Odświeżenie strony = restart tablicy: wybór na stałe wraca (zapis jak NVS), tryby czasowe i F8 nie.
{
  const { przywrocWybor, zapamietajWybor } = await import(pathToFileURL(path.join(katalog, 'zrodla.js')));
  const tabela = r.tabelaWyboru();
  const wiersz = (id) => tabela.findIndex((w) => w.id === id);
  const dysk = new Map();
  const magazyn = { getItem: (k) => dysk.get(k) ?? null, setItem: (k, v) => dysk.set(k, v), removeItem: (k) => dysk.delete(k) };
  const t0 = czas(12, 10);
  const nowy = async (zDanymi) => {
    const x = await wczytajRdzen(fs.readFileSync(path.join(katalog, 'symulator.wasm')));
    x.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0 });
    if (zDanymi) {
      x.wczytajHeat(fs.readFileSync('mock/heatmapy.json', 'utf8'));
      x.wczytajSpolki(fs.readFileSync('mock/spolki.json', 'utf8'));
      x.wczytajKalendarz(fs.readFileSync('mock/kalendarz.json', 'utf8'));
    }
    return x;
  };
  const a = await nowy(true);
  a.polecenie('plan', 0, 0, t0);
  assert.equal(a.wybierzEkran(wiersz('omowienia.mag7'), t0), true);
  a.rysuj({ teraz: t0 });
  zapamietajWybor(a, magazyn);
  assert.equal(dysk.get('tablica-led-wybor'), '1:omowienia.mag7');
  assert.equal(a.wybierzEkranNaCzas(wiersz('swiat.mapa'), 60, t0), true);  // czas nie nadpisuje zapisu
  a.rysuj({ teraz: t0 });
  zapamietajWybor(a, magazyn);
  assert.equal(dysk.get('tablica-led-wybor'), '1:omowienia.mag7');
  assert.equal(a.wybierzEkranNaCzas(wiersz('inne.f8'), 15, t0), true);
  a.rysuj({ teraz: t0 });
  zapamietajWybor(a, magazyn);
  assert.equal(dysk.get('tablica-led-wybor'), '1:omowienia.mag7', 'F8 nie jest zapisywany');

  // "Restart": nowy rdzeń, ten sam zapis. Wybór na stałe wraca, czasowy znika.
  const b = await nowy(true);
  przywrocWybor(b, magazyn);
  let s = b.rysuj({ teraz: t0 });
  assert.equal(s.pokazany, 10, 'MAG 7 wrócił po restarcie');
  assert.equal(s.wybor, wiersz('omowienia.mag7'));
  assert.equal(s.wyborCzas, -1, 'wybór na czas nie przeżywa restartu');

  // Zapis z ekranem, który stracił dane (brak plików): jak na tablicy wraca do planu, a zapis znika.
  const c = await nowy(false);
  przywrocWybor(c, magazyn);
  s = c.rysuj({ teraz: t0 });
  assert.notEqual(s.pokazany, 10);
  assert.equal(s.wybor, -1);
  assert.equal(c.tekstWyboru(), '');

  // Wróć do planu doby kasuje zapis; śmieci w zapisie są ignorowane.
  a.polecenie('plan', 0, 0, t0);
  a.rysuj({ teraz: t0 });
  zapamietajWybor(a, magazyn);
  assert.equal(dysk.has('tablica-led-wybor'), false);
  dysk.set('tablica-led-wybor', '1:nie.ma.takiego');
  przywrocWybor(b, magazyn);
  assert.equal(b.rysuj({ teraz: t0 }).wybor, -1);
}

// Wybór ręczny, jasność i surowe kolory.
const dzien = r.rysuj({ teraz: czas(12, 10), ekran: 4 });
assert.equal(dzien.pokazany, 4);
assert.equal(dzien.wedlugPlanu, 0);
assert.equal(dzien.jasnosc, 100);
const noc = r.rysuj({ teraz: czas(12, 10), ekran: 4, trybJasnosci: 2 });
assert.equal(noc.jasnosc, 25);
assert.ok(noc.ampery < dzien.ampery);
r.rysuj({ teraz: czas(12, 10), ekran: 4, wygladPanelu: false });
const rgb = r.klatka(), rgba = r.podglad();
for (let i = 0; i < 128 * 64; i++) {
  assert.ok(rgb[i * 3] === rgba[i * 4] && rgb[i * 3 + 1] === rgba[i * 4 + 1] && rgb[i * 3 + 2] === rgba[i * 4 + 2]);
}
assert.ok(rgb.some((v) => v > 0));

const doba = r.planDoby(2026, 12, 1);
assert.equal(doba[0].poczatek, czas(0, 0));
assert.equal(doba.at(-1).koniec, r.czasWarszawski(2026, 12, 2, 0, 0));
doba.slice(1).forEach((o, i) => assert.equal(o.poczatek, doba[i].koniec));

// Dane: ten sam plik, który strona pobiera, czytany przez rdzeń.
const mock = fs.readFileSync(path.join(katalog, 'dane', 'mock.json'), 'utf8');
const klatkaDla = (opcje) => { r.rysuj(opcje); return Buffer.from(r.klatka()); };
const opcjeDnia = { teraz: czas(15, 42), ekran: 0 };
r.bezDanych();
const bez = klatkaDla(opcjeDnia);
const opis = r.wczytajDane(mock);
assert.deepEqual([opis.mock, opis.krajow, opis.notowan], [true, 38, 20]);
const zDanymi = klatkaDla(opcjeDnia);
assert.ok(!zDanymi.equals(bez), 'dane nie zmieniły ekranu dziennego');

// Odrzucone pobranie (token): inne kolory, dane zostają; udane wczytanie wraca do zwykłego widoku.
r.brakDostepu();
const zablokowane = klatkaDla(opcjeDnia);
assert.ok(!zablokowane.equals(zDanymi) && !zablokowane.equals(bez), 'brak dostępu ma pokazać stare dane');
r.wczytajDane(mock);
assert.ok(klatkaDla(opcjeDnia).equals(zDanymi));

// Błędny plik nie psuje wczytanych danych.
assert.throws(() => r.wczytajDane('{"wersja": 2,'), /poprawny plik JSON/);
assert.throws(() => r.wczytajDane('{"cos": 1}'), /dane\.json/);
assert.throws(() => r.wczytajDane(' '.repeat(1000001)), /1 MB/);
assert.ok(klatkaDla(opcjeDnia).equals(zDanymi));

// Pasek się przewija, miasta na mapie się zmieniają, licznik Voyagera płynie.
assert.ok(!klatkaDla({ ...opcjeDnia, naEkranie: 1000 }).equals(zDanymi));
const mapa = { teraz: czas(12, 0), ekran: 1, naEkranie: 10000 };  // para miast co 10 s
assert.ok(!klatkaDla({ ...mapa, naEkranie: 20000 }).equals(klatkaDla(mapa)));
// Bez animacji startowej: pierwsza klatka jest taka sama jak po pełnym obiegu par miast (90 s).
assert.ok(klatkaDla({ ...mapa, naEkranie: 0 }).equals(klatkaDla({ ...mapa, naEkranie: 90000 })),
  'mapa nie może mieć animacji startowej');
// Mapa, niebo i Układ mają sekundy: klatka sekundę później jest inna (strona rysuje ją na bieżąco).
for (const ekran of [1, 2, 3]) {
  const teraz = czas(22, 32) + 7000;
  assert.ok(!klatkaDla({ teraz, ekran }).equals(klatkaDla({ teraz: teraz + 1000, ekran })), 'brak sekund: ' + EKRANY[ekran]);
}
const uklad = { teraz: czas(22, 32), ekran: 3 };
assert.ok(!klatkaDla({ ...uklad, teraz: uklad.teraz + 1000 }).equals(klatkaDla(uklad)));

// Pobór prądu czterech ekranów przy pełnej jasności, w kilku porach roku: bez ogranicznika i z nim.
const najwiecej = [0, 0, 0, 0];
const najnizszaJasnosc = [100, 100, 100, 100];
for (let miesiac = 1; miesiac <= 12; miesiac++) {
  for (let godzina = 0; godzina < 24; godzina++) {
    const teraz = r.czasWarszawski(2026 + (miesiac < 12 ? 1 : 0), miesiac, 15, godzina, 0);
    for (let ekran = 0; ekran < 4; ekran++) {
      const s = r.rysuj({ teraz, ekran, naEkranie: 10000, trybJasnosci: 1 });
      najwiecej[ekran] = Math.max(najwiecej[ekran], s.amperyBezLimitu);
      najnizszaJasnosc[ekran] = Math.min(najnizszaJasnosc[ekran], s.jasnosc);
      assert.equal(s.jasnoscUstawiona, 100);
      assert.ok(s.ampery <= r.progOstrzezenia, 'ogranicznik przepuścił ' + s.ampery);
      // Przyciemniane są tylko klatki, które bez tego przekroczyłyby limit.
      assert.equal(s.jasnosc < 100, s.amperyBezLimitu > r.progOstrzezenia);
    }
  }
}
// Ekran świąteczny: cały sezon, różne chwile animacji (sanie, fajerwerki), pełna jasność.
let swietaMin = 100, swietaMax = 0, swietaNajmniej = Infinity;
for (let d = 0; d <= 36; d++) {
  for (let ms = 0; ms < 24000; ms += 700) {
    const s = r.rysuj({ teraz: r.czasWarszawski(2026, 12, 1 + d, 12, 0) + ms, ekran: 5, trybJasnosci: 1 });
    swietaMax = Math.max(swietaMax, s.amperyBezLimitu);
    swietaNajmniej = Math.min(swietaNajmniej, s.amperyBezLimitu);
    swietaMin = Math.min(swietaMin, s.jasnosc);
    assert.ok(s.ampery <= r.progOstrzezenia, 'ogranicznik przepuścił ' + s.ampery);
  }
}
console.log(`ekran świąteczny: ${swietaNajmniej.toFixed(2)}-${swietaMax.toFixed(2)} A bez ogranicznika, ` +
  `z nim jasność co najmniej ${swietaMin.toFixed(1)}%`);
const noca = r.rysuj({ teraz: czas(12, 0), ekran: 5, trybJasnosci: 2 });
assert.ok(noca.jasnosc === 25 && noca.ampery < r.progOstrzezenia);

// Mandelbrot: poza planem, wybierany ręcznie; trzy palety, prąd w całym zoomie.
let fraktalNajwiecej = 0, fraktalJasnosc = 100;
const klatkiPalet = [];
for (const paleta of [0, 1, 2]) {
  r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0,
    paleta });
  klatkiPalet.push(klatkaDla({ teraz: czas(12, 0), ekran: 6, naEkranie: 55000 }));
  for (let ms = 0; ms < 360000; ms += 1900) {
    const s = r.rysuj({ teraz: czas(12, 0), ekran: 6, naEkranie: ms, trybJasnosci: 1 });
    fraktalNajwiecej = Math.max(fraktalNajwiecej, s.amperyBezLimitu);
    fraktalJasnosc = Math.min(fraktalJasnosc, s.jasnosc);
    assert.ok(s.ampery <= r.progOstrzezenia, 'ogranicznik przepuścił ' + s.ampery);
  }
}
assert.ok(!klatkiPalet[0].equals(klatkiPalet[1]) && !klatkiPalet[1].equals(klatkiPalet[2]), 'palety wyglądają tak samo');
console.log(`Mandelbrot: do ${fraktalNajwiecej.toFixed(2)} A bez ogranicznika, z nim jasność co najmniej ` +
  `${fraktalJasnosc.toFixed(1)}%`);
r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0 });

// F8: odtwarzanie nagrania samolotów (pliki z paczki symulatora, trasy zmyślone).
const lista = JSON.parse(fs.readFileSync(path.join(katalog, 'nagrania', 'lista.json'), 'utf8'));
assert.ok(lista.length >= 1);
r.wczytajTrasy(fs.readFileSync(path.join(katalog, 'nagrania', 'trasy_mock.json'), 'utf8'));
assert.throws(() => r.wczytajNagranie('{"zle": 1}'));
const nagranie = r.wczytajNagranie(fs.readFileSync(path.join(katalog, 'nagrania', lista[0].plik), 'utf8'));
assert.equal(nagranie.sekundy, 800);
const f8 = (ms, tryb = 1) => r.rysuj({ teraz: czas(12, 0), ekran: 7, naEkranie: ms, trybJasnosci: tryb });
const klatkaF8 = (ms) => { f8(ms); return Buffer.from(r.klatka()); };
const napisem = (b) => { let n = 0; for (let x = 0; x < 40; x++) { const i = (3 * 128 + x) * 3; n += b[i] === 0x38 && b[i + 1] === 0xd8 ? 1 : 0; } return n; };
assert.ok(napisem(klatkaF8(55000)) > 3, 'brak napisu odlotu w 55 s nagrania');
let f8Najwiecej = 0, f8Noc = 0;
for (let ms = 0; ms < 800000; ms += 3700) {
  const s = f8(ms);
  f8Najwiecej = Math.max(f8Najwiecej, s.amperyBezLimitu);
  assert.ok(s.ampery <= r.progOstrzezenia);
  f8Noc = Math.max(f8Noc, f8(ms, 2).ampery);
}
console.log(`F8 z nagrania: do ${f8Najwiecej.toFixed(2)} A bez ogranicznika, w nocnej jasności do ${f8Noc.toFixed(2)} A`);

console.log('przy jasności 100%, bez ogranicznika (A) i najniższa jasność z nim: ' +
  najwiecej.map((a, i) => `${EKRANY[i]} ${a.toFixed(2)} A, ${najnizszaJasnosc[i].toFixed(1)}%`).join('; '));
// Nowa mapa (3.12.2026) bierze najwyżej ok. 2,9 A, więc ogranicznik jej nie przyciemnia; działanie ogranicznika sprawdza test_panel i F8.

// Wyłączony ogranicznik pokazuje klatkę tak, jak ją ustawiono.
r.ustawienia({ poczatekDnia: 420, poczatekNocy: 1320, jasnoscDzien: 100, jasnoscNoc: 25, bity: 8, wygaszenieMs: 0,
  ogranicznik: false });
// Nowa mapa bierze najwyżej ok. 2,9 A, więc "ponad próg" pokazuje najjaśniejsza chwila F8 (ok. 3,7 A).
let bezLimitu = null;
for (let ms = 0; ms < 800000 && !bezLimitu; ms += 3700) {
  const s = r.rysuj({ teraz: czas(12, 0), ekran: 7, naEkranie: ms, trybJasnosci: 1 });
  if (s.ampery > r.progOstrzezenia) bezLimitu = s;
}
assert.ok(bezLimitu, 'F8 powinno przekroczyć próg ostrzeżenia bez ogranicznika');
assert.equal(bezLimitu.jasnosc, 100);
for (const a of najwiecej) assert.ok(a < r.bezpiecznik, 'prąd ponad bezpiecznik: ' + a);

// Zmiana ustawień działa od razu.
r.ustawienia({ poczatekDnia: 480, poczatekNocy: 1200, jasnoscDzien: 60, jasnoscNoc: 10, bity: 6, wygaszenieMs: 0 });
const wieczor = r.rysuj({ teraz: czas(20, 5) });
assert.equal(wieczor.pokazany, 2);
assert.equal(wieczor.jasnosc, 10);

console.log(`symulator: ${plan.length} momentów planu, doba z ${doba.length} odcinków, wszystko zgodne`);
