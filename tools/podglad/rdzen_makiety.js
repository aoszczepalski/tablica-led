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
  return new Function('return ({\n' + kod + '\n});')().core();
}

module.exports = { KORZEN, CORE_JS, wczytajRdzen };
