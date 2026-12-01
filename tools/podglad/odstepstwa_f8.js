// Zmiany względem makiety F8 (F8_Warszawa.dc.html), za wiedzą właściciela. Pliku w design/ nie zmieniają.
// BEZ_ODSTEPSTW=1 wyłącza je wszystkie.
// Przełącznik "samoloty": "brak" (tylko dla wzorców samego miasta, etap F8.1): bez samolotów i napisów,
// zegar pokazuje chwilę makiety. Bez tego przełącznika makieta rysuje jak w oryginale.
const ZAMIANY = [
  ["const nagr = (this.props.samoloty ?? 'nagranie 01.12') !== 'symulacja' && L.REC;",
    "const bez = this.props.samoloty === 'brak';\n    const nagr = !bez && (this.props.samoloty ?? 'nagranie 01.12') !== 'symulacja' && L.REC;"],
  ['const pokaz = nagr ? NG.zd.slice(0, 2) : zdarz.slice(0, 2),', 'const pokaz = bez ? [] : nagr ? NG.zd.slice(0, 2) : zdarz.slice(0, 2),'],
  ['} else stan.forEach(({ l, f }) => {', '} else if (!bez) stan.forEach(({ l, f }) => {'],
];

function zastosuj(kod) {
  if (process.env.BEZ_ODSTEPSTW) return kod;
  let wynik = kod;
  for (const [stare, nowe] of ZAMIANY) {
    if (wynik.split(stare).length !== 2) throw new Error('Makieta F8 sie zmienila, brak: ' + stare);
    wynik = wynik.replace(stare, () => nowe);
  }
  return wynik;
}

module.exports = { zastosuj };
