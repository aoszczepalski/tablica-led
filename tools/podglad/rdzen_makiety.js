// Ładuje wspólną bibliotekę makiet (design/finalna/zrodla_js/core.js) w Node,
// razem z tabelami FLAGS, ICONS i znakami stopnia.
const fs = require('fs');
const path = require('path');
const { ZNACZNIK, zastosuj } = require('./odstepstwa');

const KORZEN = path.resolve(__dirname, '..', '..');
const CORE_JS = path.join(KORZEN, 'design', 'finalna', 'zrodla_js', 'core.js');

function wczytajRdzen() {
  const kod = zastosuj(fs.readFileSync(CORE_JS, 'utf8'))
    .replace(ZNACZNIK, () => ZNACZNIK + ' FLAGS, ICONS, DEG5, DEG3,');
  const rdzen = new Function('return ({\n' + kod + '\n});')().core();
  // Znak & (decyzja właściciela 5.12.2026, potrzebny w "S&P500"): makiety w design/ go nie mają, więc dopisujemy tu,
  // dla generatora czcionek rdzenia i makiet podglądu.
  rdzen.F5['&'] = ['.##..', '#..#.', '#..#.', '.##..', '#.#.#', '#..#.', '.##.#'];
  rdzen.F3['&'] = ['.#.', '#.#', '.#.', '#.#', '.##'];
  // Znak $ w F3 (ekran MAG 7: "M7 21.2 BLN $", docs/14_spolki_makiety.md); makieta spolki miala go lokalnie.
  rdzen.F3['$'] = ['.##', '##.', '.#.', '.##', '##.'];
  // Znaki > ? * w F3 (decyzja właściciela 5.12.2026, ekran KALENDARZ: "POP>WYN", "CPI FLASH*", "B/D*"): dopisane tak samo jak &.
  rdzen.F3['>'] = ['#..', '.#.', '..#', '.#.', '#..'];
  rdzen.F3['?'] = ['##.', '..#', '.#.', '...', '.#.'];
  rdzen.F3['*'] = ['...', '#.#', '.#.', '#.#', '...'];
  return rdzen;
}

module.exports = { KORZEN, CORE_JS, wczytajRdzen };
