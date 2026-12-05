"""Zapisuje dane PRZYKLADOWE (zmyslone) do makiet SPOLKI: dane_spolki_przyklad.json i dane_spolki_przyklad_dyw.json.

    python tools/podglad/generuj_przyklad_spolki.py

Tickery to prawdziwe skroty, ale wszystkie liczby (kursy, zmiany, wagi, kapitalizacje) sa wymyslone i nie odpowiadaja zadnym
prawdziwym notowaniom. Deterministyczne (stala tabela, bez losowosci), sledzone w repo. Format jak w zbierz_spolki.py.
Przypadki pokazane celowo: spolka bez danych (B/D), rekord (TERAZ), dzien odciecia dywidendy (DYW), zmiany spoza skali paska MAG 7.
"""
import json
from pathlib import Path

KATALOG = Path(__file__).resolve().parent

# etykieta: (waga %, kurs, D, W, M, Y, odleglosc od ATH %)  None = brak danych
WIG20 = [
    ("PKO", 14.2, 63.40, 0.4, 1.9, 4.2, 28.0, -6.1), ("PKN", 12.1, 88.15, -0.8, -1.4, 6.5, 19.0, -9.4),
    ("ALE", 11.0, 41.20, 1.7, 3.1, -2.8, 62.0, -12.0), ("PEO", 8.3, 190.50, -0.3, 0.6, 2.1, 17.0, -4.0),
    ("KGH", 7.4, 140.00, -1.9, -4.8, -7.3, 6.0, -21.0), ("PZU", 6.8, 55.30, None, None, None, 9.0, None),
    ("LPP", 6.1, 18400.0, 5.6, 8.2, 12.4, 44.0, -3.2), ("EBP", 5.2, 520.00, 0.1, 0.9, -0.4, 33.0, -2.5),
    ("CDR", 4.0, 210.30, 2.4, 6.7, 15.8, 14.0, 0.0), ("MBK", 3.6, 980.00, -2.2, -3.5, 1.2, 41.0, -8.8),
    ("DNP", 3.1, 29.80, 0.9, -1.1, -3.9, -4.0, -27.0), ("ZAB", 2.8, 24.60, -0.5, 0.3, 0.8, 36.0, -5.5),
    ("KTY", 2.6, 870.00, -1.3, -2.4, -1.6, 22.0, -7.7), ("PGE", 2.3, 11.90, 3.0, 7.9, 9.4, 71.0, -18.0),
    ("ALR", 2.0, 98.20, -3.4, -5.0, -6.2, 26.0, -11.0), ("TPE", 1.8, 7.20, -0.2, 1.8, 3.6, 8.0, -15.0),
    ("PCO", 1.6, 38.40, 1.1, 2.9, 5.0, 52.0, -6.8), ("BDX", 1.5, 540.00, -2.7, -6.1, -2.9, 12.0, -10.0),
    ("KRU", 1.3, 230.00, -1.0, -2.0, -8.5, -21.0, -30.0), ("MDV", 1.2, 96.00, 2.9, 1.4, 27.0, 11.0, -48.0),
]
# ticker: (kapitalizacja bln USD, kurs, D, W, M, Y, odleglosc od ATH %)
M7 = [
    ("NVDA", 4.2, 118.40, -4.1, -5.6, -22.0, -16.0, -35.0), ("AAPL", 3.9, 270.10, -0.6, -2.9, -0.8, 19.0, -3.0),
    ("MSFT", 3.6, 485.00, -2.4, -6.8, -15.0, -4.0, -14.0), ("GOOGL", 3.1, 250.60, 1.2, 3.4, 8.0, 12.0, -6.5),
    ("AMZN", 2.4, 210.80, -1.1, 0.5, 14.0, 9.0, -4.8), ("META", 1.7, 590.20, -0.4, -1.0, -0.3, -7.0, -17.0),
    ("TSLA", 1.1, 330.00, -3.0, 2.2, 5.5, -11.0, -13.0),
]


def zmiany(d, w, m, y):
    return {"D": d, "W": w, "M": m, "Y": y}


def zloz(dzien, czas_wig, czas_us, dyw=None):
    return {
        "przyklad": True,
        "UWAGA": "DANE PRZYKLADOWE (zmyslone): tickery prawdziwe, wszystkie liczby wymyslone, nie sa notowaniami. Tylko do makiet SPOLKI.",
        "wig20": {
            "indeks": {"zmiany": zmiany(0.7, 1.9, 2.6, 24.0)},
            "spolki": [{"etykieta": e, "skrot_gpw": e, "waga": w, "kurs": k, "dzien_kursu": dzien, "czas_kursu_utc": czas_wig,
                        "zmiany": zmiany(d, ww, m, y), "od_ath": a, "dywidenda_w_dniu": None}
                       for e, w, k, d, ww, m, y, a in WIG20],
        },
        "m7": {
            "koszyk": {"kapitalizacja_usd": sum(x[1] for x in M7) * 1e12, "zmiany": zmiany(-1.9, -3.1, -7.4, -2.0)},
            "akcje": [{"ticker": t, "kapitalizacja_usd": c * 1e12, "kurs": k, "dzien_kursu": dzien, "czas_kursu_utc": czas_us,
                       "zmiany": zmiany(d, w, m, y), "od_ath": a, "dywidenda_w_dniu": 0.25 if t == dyw else None}
                      for t, c, k, d, w, m, y, a in M7],
        },
    }


def main():
    (KATALOG / "dane_spolki_przyklad.json").write_text(
        json.dumps(zloz("2026-12-04", "2026-12-04T16:00:00Z", "2026-12-04T21:00:00Z"), ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    (KATALOG / "dane_spolki_przyklad_dyw.json").write_text(
        json.dumps(zloz("2026-12-02", "2026-12-02T16:00:00Z", "2026-12-02T21:00:00Z", dyw="AAPL"), ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
