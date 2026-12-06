"""Jednorazowo: buduje heat_sklad.json (sklad i kapitalizacje odniesienia plansz heat map) w katalogu prywatnym.

    python tools/podglad/zbuduj_sklad_heat.py DANE.json KATALOG_NAGRAN KATALOG_PRYWATNY

Plik heat_sklad.json laduje w KATALOG_PRYWATNY (katalog stanu automatu: build/heatmapy, a stamtad `tools/prywatne_heat.py zapisz`
wysyla go do prywatnego repo, galaz heatmapy). NIE do publicznego repo: licencja zrodel kapitalizacji jest niejasna.

DANE.json: jednorazowy zbior z kapitalizacjami (build/heat_dane.json, docs/13_heat_mapy.md: Nasdaq.com screener, companiesmarketcap).
KATALOG_NAGRAN: prywatny katalog, w ktorym zostaja odpowiedzi Yahoo (jedno pobranie, ponowny bieg bierze z nich zamiast z sieci).
Kursy odniesienia (kurs_ref) to ostatnie kursy z Yahoo; kap_ref w mld waluty planszy. Odswiezac raz na kwartal.
Pozycje poza limitem planszy nie maja kursu (kurs_ref 0): wchodza tylko do mianownika udzialu grupy ("M7 32%").
"""
import json
import sys
import time
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from heat_makieta import alias_z_tickera  # noqa: E402
from pipeline import heatmapy  # noqa: E402
from pipeline.siec import BladZrodla, Nagrywanie, pelny_adres, bez_klucza  # noqa: E402

LIMITY = {"sp500": 200, "wig": 80, "stoxx": 131}
KAFELKI = {"sp500": 170}  # ile najwiekszych kafelkow rysowac (plik heatmapy.json ponizej 8 KB)
M7 = ["NVDA", "AAPL", "MSFT", "GOOG", "AMZN", "META", "TSLA"]
WYKLUCZ_KRYPTO = ["tether", "usd-coin", "usds", "ethena-usde", "dai", "first-digital-usd", "paypal-usd", "usd1-wlfi",
                  "figure-heloc", "global-dollar", "ripple-usd", "blackrock-usd-institutional-digital-liquidity-fund"]


class Pamietajaca(Nagrywanie):
    """Jak Nagrywanie, ale odpowiedz juz zapisana (bez bledu) bierze z katalogu zamiast z sieci."""

    def __init__(self, katalog, **kw):
        super().__init__(katalog, lambda adres, tekst: tekst, **kw)
        spis = self.katalog / "spis.json"
        if spis.exists():
            self.spis = json.loads(spis.read_text(encoding="utf-8"))

    def tekst(self, url, params=None, naglowki=None):
        adres = bez_klucza(pelny_adres(url, params))
        wpis = self.spis.get(adres)
        if wpis and "plik" in wpis and (self.katalog / wpis["plik"]).exists():
            return (self.katalog / wpis["plik"]).read_text(encoding="utf-8")
        return super().tekst(url, params, naglowki)


def symbol_yahoo(klucz, ticker):
    return ticker.replace(".", "-") if klucz == "sp500" else ticker


def zapisz_sklad(sklad, wyjscie):
    wyjscie.write_text("{\n" + ",\n".join(
        f' "{k}": ' + (json.dumps(v, ensure_ascii=False) if k.startswith("_") or k == "krypto" else
                       "{" + ", ".join(f'"{a}": {json.dumps(b, ensure_ascii=False)}' for a, b in v.items() if a != "poz")
                       + ',\n  "poz": [\n   ' + ",\n   ".join(json.dumps(p, ensure_ascii=False) for p in v["poz"]) + "\n  ]}")
        for k, v in sklad.items()) + "\n}\n", encoding="utf-8", newline="\n")


def main():
    argv = [a for a in sys.argv[1:] if not a.startswith("--")]
    dane = json.loads(Path(argv[0]).read_text(encoding="utf-8"))
    siec = Pamietajaca(argv[1])
    wyjscie = Path(argv[2]) / heatmapy.NAZWA_SKLADU
    wyjscie.parent.mkdir(parents=True, exist_ok=True)
    mapa_isin = {m["yahoo"]: i for i, m in json.loads((KORZEN / "pipeline" / "dane_ref" / "wig20_mapa.json").read_text(encoding="utf-8"))["spolki"].items()}
    sklad = {"_opis": "Sklad i kapitalizacje odniesienia plansz heat map (pipeline/heatmapy.py). Poz: [alias, symbol Yahoo, kap_ref w mld "
                      "waluty planszy, kurs_ref w walucie notowania, ISIN (tylko WIG)]. Kapitalizacje przyblizone (zrodla w docs/13_heat_mapy.md), "
                      "odswiezane recznie raz na kwartal narzedziem tools/podglad/zbuduj_sklad_heat.py."}
    for klucz, wejscie, gielda, waluta in (("sp500", "sp500", "XNYS", "USD"), ("wig", "wig", "XWAR", "PLN"), ("stoxx", "stoxx600", "XETR", "EUR")):
        spolki = sorted((s for s in dane[wejscie]["spolki"] if s.get("kapitalizacja")), key=lambda s: -s["kapitalizacja"])
        if klucz == "sp500":  # GOOGL (klasa A) zastepuje GOOG z listy M7 jako jedna pozycja, alias GOOG
            spolki = [s for s in spolki]
        wynik, ile = [], LIMITY[klucz]
        symbole = ["GOOG" if s["ticker"] == "GOOGL" else symbol_yahoo(klucz, s["ticker"]) for s in spolki[:ile]]
        kursy = {}
        for n in range(0, len(symbole), heatmapy.PACZKA_SPARK):  # Yahoo spark: paczki do 20 symboli, 1 s odstepu
            try:
                kursy.update(heatmapy.pobierz_spark(siec, symbole[n:n + heatmapy.PACZKA_SPARK]))
            except BladZrodla as e:
                print("brak kursow paczki", symbole[n], str(e)[:60])
            time.sleep(1.0)
        for i, s in enumerate(spolki):
            alias = alias_z_tickera(s["ticker"])
            sym = "GOOG" if s["ticker"] == "GOOGL" else symbol_yahoo(klucz, s["ticker"])
            kap = round(s["kapitalizacja"] / 1e9, 2)
            k = kursy.get(sym) if i < ile else None
            if k is None:
                if i < ile:
                    print("brak kursu", sym)
                wynik.append([alias, "", kap, 0])
                continue
            poz = [alias, sym, kap, round(k["kurs"], 4)]
            if klucz == "wig":
                poz.append(mapa_isin.get(sym, ""))
            wynik.append(poz)
        # pozycje bez kursu na koncu, w obrebie limitu odpadaja z rysowania
        wynik = [p for p in wynik if p[1]] [:ile] + [p for p in wynik if not p[1]]
        sklad[klucz] = {"gielda": gielda, "waluta": waluta, "limit": min(ile, sum(1 for p in wynik if p[1])),
                        "kafelki": KAFELKI.get(klucz, 200), "poz": wynik, **({"napisy": False} if klucz == "stoxx" else {})}
    sklad["sp500"]["dom"] = {"nazwa": "M7", "aliasy": M7}
    sklad["wig"]["dom"] = {"nazwa": "WIG20", "aliasy": [m["t"] for m in json.loads(
        (KORZEN / "pipeline" / "dane_ref" / "wig20_mapa.json").read_text(encoding="utf-8"))["spolki"].values()]}
    sklad["krypto"] = {"limit": 14, "pobierz": 30, "wyklucz": WYKLUCZ_KRYPTO}
    zapisz_sklad(sklad, wyjscie)
    print(wyjscie, wyjscie.stat().st_size, "B", {k: len(v["poz"]) for k, v in sklad.items() if "poz" in v})


if __name__ == "__main__":
    main()
