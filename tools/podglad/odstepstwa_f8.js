// Zmiany względem makiety F8 (F8_Warszawa.dc.html), za wiedzą właściciela. Pliku w design/ nie zmieniają.
// BEZ_ODSTEPSTW=1 wyłącza je wszystkie.
// Przełącznik "samoloty": "brak" (tylko dla wzorców samego miasta, etap F8.1): bez samolotów i napisów,
// zegar pokazuje chwilę makiety. Bez tego przełącznika makieta rysuje jak w oryginale.
// Plynny ruch samolotow (propozycja przyjeta 2.12.2026): przez 1,5 s po nowym odczycie rysowana pozycja
// przesuwa sie z miejsca wedlug poprzedniego odczytu do pozycji z nowego. Rodzaj, napisy i warunki
// liczone sa z surowej pozycji, tak jak w rdzeniu (core/f8_traffic.cpp).
// Szara kropka braku danych w lewym dolnym rogu (decyzja właściciela, 1.12.2026). Makieta nie ma
// przerw w danych, więc włącza ją przełącznik "kropka"; kiedy się pojawia, decyduje rdzeń.
const ZAMIANY = [
  ["const nagr = (this.props.samoloty ?? 'nagranie 01.12') !== 'symulacja' && L.REC;",
    "const bez = this.props.samoloty === 'brak';\n    const nagr = !bez && (this.props.samoloty ?? 'nagranie 01.12') !== 'symulacja' && L.REC;"],
  ['const pokaz = nagr ? NG.zd.slice(0, 2) : zdarz.slice(0, 2),', 'const pokaz = bez ? [] : nagr ? NG.zd.slice(0, 2) : zdarz.slice(0, 2),'],
  ['} else stan.forEach(({ l, f }) => {', '} else if (!bez) stan.forEach(({ l, f }) => {'],
  ['return { px: L.runs(fb) };',
    "if (this.props.kropka) { L.rect(fb, 0, 60, 4, 4, '#000000'); L.rect(fb, 1, 61, 2, 2, '#7a7a7a'); }\n    return { px: L.runs(fb) };"],
  ["        lista.push({ x, y, typ, znak, sl, id: a.id, gasnie:",
    "        let xs = x, ys = y;\n        const pr = k >= 1 ? row(k - 1, a.id) : null;\n        if (pr && dtS < 1.5 && (pr.seen || 0) + dtS + STEP <= 20 + STEP) {\n          const o = px(...dr(pr.lat, pr.lon, pr.gs, pr.trk, Math.min((pr.seen || 0) + dtS + STEP, 20))), w = dtS / 1.5;\n          xs = o[0] + (x - o[0]) * w; ys = o[1] + (y - o[1]) * w;\n        }\n        lista.push({ x: xs, y: ys, typ, znak, sl, id: a.id, gasnie:"],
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
