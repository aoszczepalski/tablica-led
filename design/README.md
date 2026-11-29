# Makiety

## `finalna/` (zatwierdzone 29.11.2026, wzorzec prawdy)

Podgląd na żywo (konto właściciela, strona "Wersja finalna"): https://claude.ai/artifact/G1YcwFw7X7jDapVJ1cVd72

| Plik | Ekran |
|---|---|
| `F0_Plan.dc.html` | plan doby |
| `F1_Dzien.dc.html` | ekran dzienny 7-22 |
| `F2_Mapa.dc.html` | mapa świata z zegarami, ISS, animacją startu |
| `F3_Niebo.dc.html` | Księżyc i warunki obserwacji |
| `F4_Uklad.dc.html` | Układ Słoneczny + Voyager 1 |
| `canvas.json` | układ kanwy i notatki |
| `podglad/` | gotowe PNG kilku ekranów (powiększenie 8x), żeby od razu zobaczyć, jak wyglądają |
| `zrodla_js/` | ten sam kod rysujący rozbity na pliki: `core.js` (czcionki, flagi, ikony, prymitywy, Słońce, Księżyc), `dzien.js`, `mapa.js`, `niebo.js`, `uklad.js` |

Jak czytać plik `.dc.html`: poza kanwą Claude Design nie otworzy się w przeglądarce (potrzebuje `support.js`), ale:
- skrypt `class Component extends DCLogic` na dole zawiera `core()` (wspólna biblioteka) i `renderVals()` (rysowanie ekranu do bufora 128x64 i zamiana na poziome odcinki `runs`),
- HTML na górze tylko wyświetla te odcinki (1 dioda = 8 px) i maskę diod,
- `data-props` to przełączniki podglądu (Tweaks), np. godzina, stan danych, scenariusz pogody.
- W `F3_Niebo.dc.html` getter `ALB` zawiera mapę Księżyca (base64, to samo co `assets/ksiezyc/moon96.gray8.bin`).
- Adresy `/_blob/...` w mapie wskazują na `assets/mapy/1024x512/` (day_01 ... day_12, night); `.nite` to `night.png`.

Renderowanie bez przeglądarki (wzorce golden): `tools/podglad/`.

Wszystkie liczby rynkowe i pogoda w makietach są przykładowe. Do `mock/dane.json` przenieść dokładnie te wartości (tabela `D` i lista `T` w `dzien.js`, scenariusze `S` w `niebo.js`), żeby rdzeń C++ dał identyczne piksele.

## `archiwum/`

Wcześniejsze wzory. Nie implementować.
