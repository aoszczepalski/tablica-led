"""Generator zmyslonych nagran odpowiedzi zrodel (fixtury "wariant B", docs/10_prywatne_repo.md, etap 3).

Wszystkie liczby, daty notowan i nazwy serii sa ZMYSLONE (deterministyczny ruch losowy z ziarnem z nazwy), nie ma tu
zadnego prawdziwego notowania. Uklad odpowiedzi jest taki jak prawdziwych: Yahoo (chart v8), FRED (CSV), CoinGecko
(simple/price i market_chart), GPW Benchmark (chart-json), BondSpot (strona HTML fixingu). Oznaczenie: w kazdej
odpowiedzi JSON pole "zmyslone": true, w stronach HTML komentarz ZMYSLONE, w kazdym wpisie spis.json "zmyslone": true,
a FRED (CSV bez miejsca na pole) wylacznie we wpisie spisu.

Katalog wynikowy ma uklad nagran (spis.json + pliki), wiec dziala z `python -m pipeline --odtworz KATALOG --teraz ...`.
Adresy zapytan bierze z samego pipeline'u (zrodla z plan_zrodel), wiec nie trzeba ich liczyc recznie.

    python -m pipeline.testy.zrob_fixtury            # zapis do pipeline/testy/fixtury_zmyslone/<scenariusz>/
    python -m pipeline.testy.zrob_fixtury KATALOG    # zapis gdzie indziej (test odtwarzalnosci)

Chwila odniesienia: czwartek 3.12.2026 22:30 UTC (po sesji w USA i w Warszawie). Scenariusze (przypadki z N2,
docs/audyt, kwarantanna pozycji i dane dzienne):

    baza                  dobre dane (punkt wyjscia)
    zla_swieca_ath        jedna swieca x50 w srodku historii SPX (ATH nie moze jej uznac)
    zla_swieca_biezaca    ostatnia swieca: SPX -60%, ZLOTO -25%, WIG zero
    btc_x100              CoinGecko podaje kurs BTC sto razy za duzy
    cofnieta_data         zrodla oddaja dane o dwa dni starsze niz juz pokazane
    pusta_odpowiedz       poprawna forma, brak danych (null, puste tablice, sam naglowek, pusty tekst)
    zamrozona_seria       stala wartosc przy dalej plynacych datach, urwane daty, stary znacznik czasu
"""
import json
import math
import random
import shutil
import sys
from datetime import date, datetime, time, timedelta, timezone
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
from zoneinfo import ZoneInfo

from pipeline.plan_zrodel import wszystkie_zrodla
from pipeline.siec import BladZrodla, Siec, bez_klucza, klucz, pelny_adres

KATALOG = Path(__file__).resolve().parent / "fixtury_zmyslone"
TERAZ = datetime(2026, 12, 3, 22, 30, tzinfo=timezone.utc)
DZIS = TERAZ.date()
WARSZAWA = ZoneInfo("Europe/Warsaw")
SCENARIUSZE = ("baza", "zla_swieca_ath", "zla_swieca_biezaca", "btc_x100", "cofnieta_data", "pusta_odpowiedz",
               "zamrozona_seria")
DNI_HISTORII = 150  # sesje (dni robocze) w "pelnej historii" do szczytu; prawdziwa historia jest dluzsza

NAZWA_YAHOO = {"^GSPC": "ZMYSLONE indeks A", "GC=F": "ZMYSLONE kontrakt B Feb 27"}
ISIN_GPW = "PL9999999995"  # ten sam numer co prawdziwy WIG: pipeline zna go z kodu, w odpowiedzi liczby sa zmyslone
SERIE_FIXINGU = {  # nazwa -> przesuniecie wzgledem benchmarku (pp), wszystko zmyslone; DS0436 to benchmark 10Y
    "PS0527": -2.6, "DS0727": -2.4, "OK0128": -1.5, "WS0428": -1.4, "DS1035": -0.3, "DS0436": 0.0}
ISIN_FIXINGU = {n: f"PL990000{i:04d}" for i, n in enumerate(SERIE_FIXINGU, start=1)}  # fikcyjne ISIN-y


# ---------- zmyslone szeregi ----------
def dni_robocze(koniec, ile):
    dni, d = [], koniec
    while len(dni) < ile:
        if d.weekday() < 5:
            dni.append(d)
        d -= timedelta(days=1)
    return dni[::-1]


def dni_kalendarzowe(koniec, ile):
    return [koniec - timedelta(days=ile - 1 - i) for i in range(ile)]


def ruch(nazwa, dni, start, sigma, miejsca=2):
    """Deterministyczny ruch losowy: ziarno z napisu (sha512 w Pythonie 3), wiec ten sam wynik na kazdym komputerze."""
    r = random.Random("zmyslone/" + nazwa)
    v, wynik = start, []
    for d in dni:
        v *= 1 + r.gauss(0, sigma)
        wynik.append((d, round(v, miejsca)))
    return wynik


class Swiat:
    """Zmyslone dane jednego scenariusza (model, z ktorego powstaja odpowiedzi)."""

    def __init__(self):
        self.spx = ruch("spx", dni_robocze(DZIS, DNI_HISTORII), 5000.0, 0.007)
        self.zloto = ruch("zloto", dni_robocze(DZIS, DNI_HISTORII), 2000.0, 0.008)
        self.wig = ruch("wig", dni_robocze(DZIS, DNI_HISTORII), 30000.0, 0.006)
        # FRED publikuje z dniem opoznienia: ostatnia obserwacja z poprzedniego dnia roboczego.
        self.spx_fred = self.spx[:-1]
        self.btc_fred = ruch("btc", dni_kalendarzowe(DZIS - timedelta(days=1), DNI_HISTORII), 50000.0, 0.02)
        # CoinGecko: kurs bieżący z chwili `btc_czas` i dzienne punkty (północ UTC) do dnia przed nim.
        self.btc_czas = datetime(2026, 12, 3, 22, 25, tzinfo=timezone.utc)
        self.btc_kurs = round(self.btc_fred[-1][1] * 1.004, 0)
        self.btc_zmiana24 = 0.4
        self.btc_dzienne = [(d, v) for d, v in self.btc_fred[-35:]]
        self.fixing = {}  # data -> {seria: rentownosc}
        self.fixing_nr = {}  # data -> "DRUGI" albo "PIERWSZY"
        wart = ruch("pl10y", [d for d in dni_robocze(DZIS, 60)], 5.5, 0.004, 3)
        for d, v in wart:
            self.fixing[d] = {n: round(v + o, 2) for n, o in SERIE_FIXINGU.items()}
            self.fixing_nr[d] = "DRUGI"
        # Pola zastepujace "meta" Yahoo (None = policz z szeregu) i rodzaje odpowiedzi.
        self.yahoo_meta_cena = {}
        self.yahoo_zmiana = {}
        self.yahoo_wyjatek = {}  # symbol -> gotowy tekst odpowiedzi zamiast liczonej
        self.fred_wyjatek = {}  # seria -> gotowy tekst
        self.gpw_wyjatek = None
        self.cg_wyjatek = None
        self.bond_wyjatek = None  # funkcja (data) -> tekst
        self.btc_fred_wyjatek = None


def swiat(scenariusz):
    s = Swiat()
    if scenariusz == "zla_swieca_ath":
        i = len(s.spx) // 2
        s.spx[i] = (s.spx[i][0], round(s.spx[i][1] * 50, 2))
    elif scenariusz == "zla_swieca_biezaca":
        d, v = s.spx[-1]
        s.spx[-1] = (d, round(s.spx[-2][1] * 0.4, 2))
        d, v = s.zloto[-1]
        s.zloto[-1] = (d, round(s.zloto[-2][1] * 0.75, 2))
        s.wig[-1] = (s.wig[-1][0], 0.0)
    elif scenariusz == "btc_x100":
        s.btc_kurs = round(s.btc_kurs * 100, 0)
    elif scenariusz == "cofnieta_data":
        for nazwa in ("spx", "zloto", "wig"):
            setattr(s, nazwa, getattr(s, nazwa)[:-2])
        s.spx_fred = s.spx_fred[:-2]
        s.btc_czas -= timedelta(days=2)
        s.btc_dzienne = s.btc_dzienne[:-2]
        s.btc_fred = s.btc_fred[:-2]
        s.fixing_nr[DZIS] = "PIERWSZY"  # rano pokazuje pierwszy fixing dnia: zostaje poprzednia sesja
    elif scenariusz == "pusta_odpowiedz":
        s.yahoo_wyjatek["GC=F"] = {"chart": {"result": None, "error": {
            "code": "Not Found", "description": "ZMYSLONE: brak danych dla symbolu"}}, "zmyslone": True}
        s.yahoo_wyjatek["^GSPC"] = "puste_tablice"
        s.fred_wyjatek["SP500"] = "observation_date,SP500\n"
        s.fred_wyjatek["CBBTCUSD"] = "observation_date,CBBTCUSD\n"
        s.gpw_wyjatek = "brak_swiec"
        s.cg_wyjatek = {"zmyslone": True}
        s.bond_wyjatek = lambda d: ""
    elif scenariusz == "zamrozona_seria":
        # SPX: ostatnie 12 sesji ta sama cena, daty biegna dalej (zrodlo powtarza ostatni kurs).
        stala = s.spx[-13][1]
        s.spx = s.spx[:-12] + [(d, stala) for d, _ in s.spx[-12:]]
        s.spx_fred = s.spx_fred[:-12] + [(d, stala) for d, _ in s.spx_fred[-12:]]
        # ZLOTO: urwane daty, ostatnia swieca sprzed 13 dni (zrodlo stanelo).
        s.zloto = s.zloto[:-9]
        # WIG: stale wartosci, daty dalej biegna.
        stala = s.wig[-13][1]
        s.wig = s.wig[:-12] + [(d, stala) for d, _ in s.wig[-12:]]
        # BTC: stary znacznik czasu (3 dni) i ten sam kurs.
        s.btc_czas -= timedelta(days=3)
        s.btc_kurs = s.btc_dzienne[-1][1]
        # 10Y PL: te same rentownosci przez ostatnie 5 sesji.
        dni = sorted(s.fixing)
        for d in dni[-4:]:
            s.fixing[d] = dict(s.fixing[dni[-5]])
    return s


# ---------- odpowiedzi w ukladzie prawdziwych zrodel ----------
def _json(obiekt):
    return json.dumps(obiekt, ensure_ascii=False, separators=(",", ":"))


def _t_yahoo(d):
    return int(datetime.combine(d, time(14, 30), timezone.utc).timestamp())


def yahoo(s, symbol, szereg, ile):
    wyjatek = s.yahoo_wyjatek.get(symbol)
    if isinstance(wyjatek, dict):
        return _json(wyjatek)
    szereg = szereg[-ile:] if ile else szereg
    ost = szereg[-1]
    poprz = szereg[-2][1]
    meta = {"currency": "USD", "symbol": symbol, "shortName": NAZWA_YAHOO[symbol], "instrumentType": "ZMYSLONE",
            "gmtoffset": -18000, "timezone": "EST",
            "regularMarketTime": int(datetime.combine(ost[0], time(21, 0), timezone.utc).timestamp()),
            "regularMarketPrice": s.yahoo_meta_cena.get(symbol, ost[1]),
            "regularMarketChangePercent": s.yahoo_zmiana.get(symbol, round((ost[1] / poprz - 1) * 100, 3)),
            "zmyslone": True}
    if wyjatek == "puste_tablice":
        return _json({"chart": {"result": [{"meta": meta, "timestamp": [], "indicators": {"quote": [{"close": []}]}}],
                                "error": None}, "zmyslone": True})
    return _json({"chart": {"result": [{
        "meta": meta, "timestamp": [_t_yahoo(d) for d, _ in szereg],
        "indicators": {"quote": [{"close": [v for _, v in szereg]}]}}], "error": None}, "zmyslone": True})


def fred(s, seria, od):
    if seria in s.fred_wyjatek:
        return s.fred_wyjatek[seria]
    dane = {"SP500": s.spx_fred, "CBBTCUSD": s.btc_fred}.get(seria)
    if dane is None:
        return None
    wiersze = [f"{d.isoformat()},{v:.2f}" for d, v in dane if od is None or d >= od]
    return f"observation_date,{seria}\n" + "\n".join(wiersze) + "\n"


def coingecko_cena():
    return None  # (miejsce na przyszle potrzeby: osobna funkcja dla ETH)


def coingecko(s, sciezka):
    if s.cg_wyjatek is not None:
        return _json(s.cg_wyjatek)
    if sciezka.endswith("/simple/price"):
        return _json({"bitcoin": {"usd": s.btc_kurs, "usd_24h_change": s.btc_zmiana24,
                                  "last_updated_at": int(s.btc_czas.timestamp())}, "zmyslone": True})
    if sciezka.endswith("/coins/bitcoin/market_chart"):
        return _json({"prices": [[int(datetime.combine(d, time(), timezone.utc).timestamp()) * 1000, v]
                                 for d, v in s.btc_dzienne], "zmyslone": True})
    return None


def _t_gpw(d):
    return int(datetime.combine(d, time(), WARSZAWA).timestamp())


def gpw(s, isin, tryb, od, do):
    if isin != ISIN_GPW:
        return None
    if tryb == "DAY":  # po sesji brak notowan biezacych: RANGE ma juz swieca dnia
        return _json([{"mode": "DAY", "isin": isin, "from": do.isoformat(), "to": do.isoformat(), "data": [],
                       "zmyslone": True}])
    swiece = [] if s.gpw_wyjatek == "brak_swiec" else [
        {"t": _t_gpw(d), "o": v, "c": v, "h": round(v * 1.003, 2), "l": round(v * 0.997, 2)}
        for d, v in s.wig if od <= d <= do]
    return _json([{"mode": "RANGE", "isin": isin, "from": od.isoformat(), "to": do.isoformat(), "data": swiece,
                   "zmyslone": True}])


def bondspot(s, dzien):
    if s.bond_wyjatek is not None:
        return s.bond_wyjatek(dzien)
    if dzien not in s.fixing:
        return strona_fixingu(dzien, "DRUGI", {})  # dzien bez notowan: strona bez tabeli
    return strona_fixingu(dzien, s.fixing_nr[dzien], s.fixing[dzien])


def strona_fixingu(dzien, numer, rentownosci):
    """Strona w ukladzie prawdziwego bondspot.pl/fixing_obligacji: naglowek, akapit "BondSpot SA -  FIXING ...",
    tabela z kolumnami LP, Nazwa, ISIN, Cena K, Cena S, Rent.K, Rent.S, Cena fix, Rent fix."""
    wiersze = []
    for i, (nazwa, rent) in enumerate(rentownosci.items(), start=1):
        komorki = [str(i), nazwa, ISIN_FIXINGU[nazwa], "100.00", "100.10", f"{rent + 0.05:.2f}", f"{rent - 0.05:.2f}",
                   "100.05", f"{rent:.2f}"]
        wiersze.append("<tr>" + "".join(f"<td>{k}</td>" for k in komorki) + "</tr>")
    tabela = ("<table class=\"tab_01\"><thead><tr><th>LP</th><th>Nazwa</th><th>ISIN</th><th>Cena K</th><th>Cena S</th>"
              "<th>Rent.K</th><th>Rent.S</th><th>Cena fix</th><th>Rent fix</th></tr></thead><tbody>\n"
              + "\n".join(wiersze) + "\n</tbody></table>") if wiersze else ""
    return ("<!DOCTYPE html>\n<html><head><title>BondSpot - Fixing obligacji</title></head>\n<body>\n"
            "<!-- ZMYSLONE: fixtura testowa, wszystkie liczby wymyslone -->\n"
            "<div class=\"header\"><h2>Fixing obligacji</h2></div>\n"
            f"<p>BondSpot SA -  FIXING {numer} SPW, Data: {dzien.isoformat()}</p>\n{tabela}\n</body></html>\n")


# ---------- "siec", ktora odpowiada zmyslonymi danymi i zapisuje nagranie ----------
class Zmyslona(Siec):
    """Odpowiada na adresy znane generatorowi, resztę uznaje za brak nagrania (nie zapisuje jej). Nic nie wychodzi do sieci."""

    def __init__(self, katalog, s):
        super().__init__()
        self.katalog = Path(katalog)
        self.katalog.mkdir(parents=True, exist_ok=True)
        self.swiat = s
        self.spis = {}

    def bajty(self, url, params=None):
        raise BladZrodla("brak odpowiedzi (generator zmyslonych fixtur nie ma plikow binarnych)")

    def tekst(self, url, params=None, naglowki=None):
        adres = bez_klucza(pelny_adres(url, params))
        tresc = self.odpowiedz(adres)
        if tresc is None:
            raise BladZrodla("brak odpowiedzi w generatorze: " + adres.split("?")[0])
        plik = klucz(adres) + ".txt"
        (self.katalog / plik).write_text(tresc, encoding="utf-8", newline="\n")
        self.spis[adres] = {"plik": plik, "zmyslone": True}
        (self.katalog / "spis.json").write_text(
            json.dumps(self.spis, ensure_ascii=False, indent=1, sort_keys=True) + "\n", encoding="utf-8", newline="\n")
        return tresc

    def odpowiedz(self, adres):
        s = self.swiat
        czesci = urlsplit(adres)
        q = {k: v[0] for k, v in parse_qs(czesci.query).items()}
        if czesci.netloc == "query1.finance.yahoo.com":
            symbol = czesci.path.rsplit("/", 1)[-1]
            szereg = {"^GSPC": s.spx, "GC=F": s.zloto}.get(symbol)
            if szereg is None:
                return None
            return yahoo(s, symbol, szereg, 63 if q.get("range") == "3mo" else 0 if "period1" in q else None)
        if czesci.netloc == "fred.stlouisfed.org":
            od = date.fromisoformat(q["cosd"]) if "cosd" in q else None
            return fred(s, q.get("id"), od)
        if czesci.netloc == "api.coingecko.com":
            return coingecko(s, czesci.path)
        if czesci.netloc == "gpwbenchmark.pl":
            zapytanie = json.loads(q["req"])[0]
            return gpw(s, zapytanie["isin"], zapytanie["mode"], date.fromisoformat(zapytanie["from"]),
                       date.fromisoformat(zapytanie["to"]))
        if czesci.netloc == "www.bondspot.pl":
            return bondspot(s, datetime.strptime(q["date"], "%Y%m%d").date())
        return None


def generuj(katalog, scenariusze=SCENARIUSZE):
    """Zapisuje zmyslone nagrania scenariuszy do `katalog/<scenariusz>/`. Zwraca {scenariusz: liczba plikow}."""
    katalog = Path(katalog)
    wynik = {}
    for nazwa in scenariusze:
        cel = katalog / nazwa
        if cel.exists():
            shutil.rmtree(cel)
        siec = Zmyslona(cel, swiat(nazwa))
        # Wszystkie zrodla planu (takze zapasowe i szczytowe), tak jak `--nagraj`: adresy bierze sam pipeline.
        for z in wszystkie_zrodla():
            try:
                z.pobierz(siec, TERAZ.date())
            except Exception:
                pass
        wynik[nazwa] = len(siec.spis)
    return wynik


if __name__ == "__main__":
    for nazwa, ile in generuj(sys.argv[1] if len(sys.argv) > 1 else KATALOG).items():
        print(f"{nazwa}: {ile} odpowiedzi")
