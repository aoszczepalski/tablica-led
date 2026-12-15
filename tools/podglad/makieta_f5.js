// Ładuje kod makiety F5 "niebo jak geochron": czcionki i sprite'y ze strony makiety, astronomię
// i scenę z design/finalna/zrodla_js. Plików w design/ nie zmienia.
//
// Odstępstwo od makiety (punkt 6 specyfikacji docs/F5_niebo_geochron.md): zamiast trzech
// uproszczonych plam tarcza Księżyca bierze morza z mapy z ekranu F3 (assets/ksiezyc), obróconej
// tak, że północ Księżyca wskazuje północny biegun nieba. To samo liczy core/screens/xmas_screen.
// Drugie odstępstwo (decyzja właściciela, 1.12.2026): napis JEST GWIAZDKA! pojawia się w Wigilię
// także przy chmurach, według pierwszego obiektu, który byłoby widać na czystym niebie.
// Trzecie odstępstwo (decyzja właściciela, 3.12.2026): napis odliczania na dole (bez wydarzenia) na ciemnogranatowej
// podkładce z jasnobursztynowymi literami i czerwonym obramowaniem, bo czerwień ginęła na śniegu.
// Czwarte odstępstwo (decyzja właściciela, 15.12.2026): przelot sań (poza trybem 'bez przerwy') trwa dłużej o ogon iskier,
// przy tej samej prędkości, żeby ostatnia iskra zjechała za brzeg ekranu zamiast zniknąć razem z saniami (core/screens/xmas_internal.h).
// BEZ_ODSTEPSTW=1 daje makietę bez zmian (do porównania z obrazkami od właściciela).
const fs = require('fs');
const path = require('path');

const KORZEN = path.join(__dirname, '..', '..');
const FINALNA = path.join(KORZEN, 'design', 'finalna');
const czytaj = (...p) => fs.readFileSync(path.join(...p), 'utf8').replace(/\r\n/g, '\n');

const PLAMY = 'const mare = (Math.hypot(u + 0.25, v + 0.3) < 0.32 || Math.hypot(u - 0.2, v + 0.05) < 0.26 || ' +
  'Math.hypot(u + 0.05, v - 0.45) < 0.2) ? 0.82 : 1;';
const KIERUNEK = 'const an = Math.hypot(ax, ay) || 1; ax /= an; ay /= an;';
const ZAKRYCIE = 'const cv = 1 - coverAt(x, y); if (cv < 0.15) return;';
const NAPIS = 'if (st.M === 11 && st.D === 24 && first && sun.az > 180 && h < Math.min(first.hv, -0.8) && ' +
  'h > first.hv - 6) msg';
const ZAMIANY = [
  ['let first = null;', 'let first = null, pierwszyNaNiebie = null;'],
  [ZAKRYCIE, "if (o.name !== 'Plejady' && (pierwszyNaNiebie === null || hv > pierwszyNaNiebie)) pierwszyNaNiebie = hv;\n        " +
    ZAKRYCIE],
  [NAPIS, 'if (st.M === 11 && st.D === 24 && pierwszyNaNiebie !== null && sun.az > 180 && ' +
    'h < Math.min(pierwszyNaNiebie, -0.8) && h > pierwszyNaNiebie - 6) msg'],
  [PLAMY, 'const mare = morze(px, py, mx, my, nx, ny);'],
  [KIERUNEK, KIERUNEK + `
          const biegun = vec(0, LAT), ile = M[0] * biegun[0] + M[1] * biegun[1] + M[2] * biegun[2];
          const tn = [biegun[0] - ile * M[0], biegun[1] - ile * M[1], biegun[2] - ile * M[2]];
          let nx = tn[0] * east[0] + tn[1] * east[1], ny = -(tn[0] * up[0] + tn[1] * up[1] + tn[2] * up[2]);
          const dn = Math.hypot(nx, ny) || 1; nx /= dn; ny /= dn;`],
];

// Napis odliczania na dole (decyzja właściciela, 3.12.2026): ciemnogranatowa podkładka z 1 diodą marginesu,
// jasnobursztynowe litery, czerwone obramowanie jako świąteczny akcent (core/screens/xmas_screen, drawTexts).
const NAPIS_ODLICZANIA = "} else L.text(fb, tx, 57, msg, L.F3, day > 0.5 ? '#c40f1a' : '#ff3a40');";
const NAPIS_NA_PODKLADCE = `} else if (msg.length > 0) {
        const pw = Math.min(72, tw + 4), px = Math.round(64 - pw / 2) + 1;
        L.rect(fb, px, 55, pw, 9, '#c4121c');
        L.rect(fb, px + 1, 56, pw - 2, 7, '#0a1a3c');
        L.text(fb, tx, 57, msg, L.F3, '#ffe9a8');
      }`;
ZAMIANY.push([NAPIS_ODLICZANIA, NAPIS_NA_PODKLADCE]);

// Sanie: przelot dłuższy o 38 diod drogi (ogon iskier ma 37), prędkość bez zmian (u liczone od dawnego czasu przelotu).
ZAMIANY.push(['const period = event ? 14000 : 24000, flight = event ? 9500 : 15500;',
  "const period = event ? 14000 : 24000, ride = event ? 9500 : 15500, flight = P === 'bez przerwy' ? ride : ride + Math.ceil(ride * 38 / 196);"]);
ZAMIANY.push(['u = q / flight, GW = 56;', 'u = q / ride, GW = 56;']);

const MORZE = `
  function morze(px, py, mx, my, nx, ny) {
    let suma = 0, ile = 0;
    for (let sy = 0; sy < 4; sy++) for (let sx = 0; sx < 4; sx++) {
      const u = (px + (sx * 0.25 - 0.375) - mx) / 4.2, v = (py + (sy * 0.25 - 0.375) - my) / 4.2;
      if (u * u + v * v >= 1) continue;
      const tx = -ny * u + nx * v, ty = -nx * u - ny * v;
      const nr = (t) => Math.max(0, Math.min(95, Math.floor((t + 1) / 2 * 96)));
      suma += KSIEZYC[nr(ty) * 96 + nr(tx)]; ile++;
    }
    const a = ile > 0 ? suma / ile : 160;
    return 0.72 + 0.28 * Math.max(0, Math.min(1, (a - 60) / 100));
  }
`;

function zaladuj() {
  const strona = czytaj(FINALNA, 'F5_niebo_geochron.html');
  const rdzen = strona.split('<script>')[1].split('</script>')[0];
  const astro = czytaj(FINALNA, 'zrodla_js', 'geo_astro.js');
  let scena = czytaj(FINALNA, 'zrodla_js', 'geo_scene.js');
  for (const zrodlo of [astro, scena]) {
    if (!strona.includes(zrodlo.trim())) throw new Error('Strona makiety F5 i zrodla_js sie roznia');
  }
  if (!process.env.BEZ_ODSTEPSTW) {
    for (const [stare, nowe] of ZAMIANY) {
      if (scena.split(stare).length !== 2) throw new Error('Makieta F5 sie zmienila, brak: ' + stare);
      scena = scena.replace(stare, () => nowe);
    }
  }
  const ksiezyc = fs.readFileSync(path.join(KORZEN, 'assets', 'ksiezyc', 'moon96.gray8.bin'));
  const swiat = {};
  // Skrypty strony wpisują się do "window"; tu to zwykły obiekt.
  const kod = [rdzen, astro, 'const GEO_ASTRO = window.GEO_ASTRO;', MORZE, scena, 'return new Component();']
    .join('\n;\n').replace(/typeof module !== 'undefined'/g, 'false');
  const komponent = new Function('window', 'KSIEZYC', kod)(swiat, ksiezyc);
  return { scena: swiat.GEO_SCENE.make(komponent), astro: swiat.GEO_ASTRO };
}

module.exports = { zaladuj };
