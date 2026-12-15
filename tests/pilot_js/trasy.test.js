// Serwer pilota ma osobne miejsce na każdą trasę (max_uri_handlers). Raz miał 24 miejsca na 26 tras i ostatnie
// (parowanie) po cichu się nie rejestrowały. Pilnujemy: liczba miejsc wynika z tabeli tras, każdy plik i adres,
// o który pyta strona, ma trasę, a aktualizacja z pilota nie obchodzi powrotu do poprzedniej wersji.
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');

const korzen = path.join(__dirname, '..', '..');
const czytaj = (p) => fs.readFileSync(path.join(korzen, p), 'utf8');
// Serwer (tabela tras, start) i obsługa tras są w osobnych plikach.
const serwer = czytaj('firmware/src/tablica/pilot_serwer.cpp') + czytaj('firmware/src/tablica/pilot_trasy.cpp');

const tabela = serwer.slice(serwer.indexOf('kRoutes[] = {'), serwer.indexOf('};', serwer.indexOf('kRoutes[] = {')));
const trasy = [...tabela.matchAll(/\{"([^"]+)", HTTP_(GET|POST), (\w+)\}/g)].map((m) => ({ adres: m[1], metoda: m[2] }));
assert.ok(trasy.length >= 31, 'tabela tras: ' + trasy.length);
assert.equal((tabela.match(/HTTP_(GET|POST)/g) || []).length, trasy.length, 'każdy wiersz tabeli rozpoznany');
assert.equal(new Set(trasy.map((t) => t.metoda + ' ' + t.adres)).size, trasy.length, 'trasa wpisana dwa razy');

// Miejsca na trasy liczone z tabeli, nigdzie indziej nie ma drugiej liczby ani drugiej rejestracji.
assert.match(serwer, /cfg\.max_uri_handlers = static_cast<uint16_t>\(sizeof kRoutes \/ sizeof kRoutes\[0\]\);/);
assert.equal((serwer.match(/max_uri_handlers\s*=/g) || []).length, 1);
assert.equal((serwer.match(/httpd_register_uri_handler\(/g) || []).length, 1);
const limit = Number(/static_assert\(sizeof kRoutes \/ sizeof kRoutes\[0\] <= (\d+)/.exec(serwer)[1]);
assert.ok(trasy.length <= limit);

// Wszystko, co dołącza strona, i wszystkie adresy /api/ ze skryptów mają trasę.
const html = czytaj('firmware/pilot/index.html');
const dolaczane = [...html.matchAll(/(?:src|href)="(\/[^"]*)"/g)].map((m) => m[1]);
assert.ok(dolaczane.length >= 9);
const adresy = new Set(trasy.map((t) => t.adres));
for (const a of dolaczane) assert.ok(adresy.has(a), 'strona dołącza ' + a + ', a serwer nie ma takiej trasy');
for (const plik of fs.readdirSync(path.join(korzen, 'firmware', 'pilot')).filter((p) => p.endsWith('.js'))) {
  for (const m of czytaj('firmware/pilot/' + plik).matchAll(/['"`](\/api\/[a-z/]+)/g)) {
    assert.ok(adresy.has(m[1]), `${plik} pyta o ${m[1]}, a serwer nie ma takiej trasy`);
  }
}

// ---------- zakazy przy aktualizacji (docs/22, zasada 9) ----------
const zrodla = [];
const zbierz = (katalog) => {
  for (const e of fs.readdirSync(path.join(korzen, katalog), { withFileTypes: true })) {
    const p = katalog + '/' + e.name;
    if (e.isDirectory()) zbierz(p);
    else if (/\.(cpp|h)$/.test(e.name)) zrodla.push([p, czytaj(p)]);
  }
};
zbierz('firmware/src');
zbierz('firmware/logika');
zbierz('core');
const gdzie = (wzor) => zrodla.filter(([, t]) => wzor.test(t)).map(([p]) => p);
// Potwierdzenie nowej wersji tylko w pętli tablicy, po warunkach z logika/potwierdzenie.
assert.deepEqual(gdzie(/esp_ota_mark_app_valid_cancel_rollback\s*\(/), ['firmware/src/tablica/main.cpp']);
assert.match(czytaj('firmware/src/tablica/main.cpp'), /fw::readyToConfirm\(inputs\) && esp_ota_mark_app_valid_cancel_rollback\(\)/);
assert.match(czytaj('firmware/src/tablica/main.cpp'), /verifyRollbackLater\(\) \{ return true; \}/);
// Partycję startową ustawia tylko aktualizacja z pilota (po sprawdzeniu sumy; portal robi to biblioteką).
assert.deepEqual(gdzie(/esp_ota_set_boot_partition\s*\(/), ['firmware/src/tablica/aktualizacja_sprzet.cpp']);
// Nic, co zablokowałoby cofnięcie wersji instalatorem przez kabel (bezpieczniki, anty-rollback, kasowanie otadata).
assert.deepEqual(gdzie(/esp_efuse_|secure_version|esp_ota_erase_last_boot_app_partition|esp_partition_erase_range/), []);
assert.ok(!/ANTI_ROLLBACK|SECURE_BOOT|FLASH_ENCRYPTION/i.test(czytaj('firmware/platformio.ini')));
// Pilot nie przyjmuje pliku programu.
assert.ok(!/wgraj|Update\.begin/.test(serwer));
console.log(`trasy serwera pilota: ${trasy.length}, wszystkie adresy strony obsłużone`);
