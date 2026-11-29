# Podgląd makiet bez przeglądarki

Rysuje ekran z zatwierdzonej makiety do PNG 128x64 (1 dioda = 1 piksel) z zamrożonym czasem. Służy do tworzenia wzorców golden dla rdzenia C++.

```
python render_png.py ../../design/finalna/F1_Dzien.dc.html '{"godzina":"15:42","stan_danych":"ok"}' 2026-12-01T14:42:00Z dzien_1542.png
python render_png.py ../../design/finalna/F2_Mapa.dc.html '{"godzina":"12:00","miesiac":"lipiec","animacja":"nie"}' 2026-07-15T10:00:00Z mapa_lipiec.png 8
python render_png.py ../../design/finalna/F3_Niebo.dc.html '{"godzina":"23:14","pogoda":"cirrusy"}' 2026-11-29T22:14:00Z niebo.png
python render_png.py ../../design/finalna/F4_Uklad.dc.html '{"data":"dzis"}' 2026-11-29T21:00:00Z uklad.png
```

Ostatni argument to opcjonalne powiększenie. Wymaga `node` i `Pillow`.

Komplet wzorców naraz: `python tools/golden/generuj.py` (z katalogu projektu).

Uwagi:
- `render_ref.js` sam ustawia strefę Europe/Warsaw i dokłada zmiany z `odstepstwa.js` (nawiasy w F5).
- Makiety biorą godzinę z przełącznika `godzina` (czas Warszawy), a datę z zamrożonego czasu. Mapa w trybie `animacja: tak` pokazuje fazę animacji zależną od czasu, do wzorców używać `nie`.
- Noc na mapie składana jest w Pythonie z `assets/mapy/128x64` (dzień, noc, zmierzch = dzień przyciemniony o połowę).
