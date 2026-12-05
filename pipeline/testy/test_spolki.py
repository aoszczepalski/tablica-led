"""Automat ekranow SPOLKI (pipeline/spolki.py) na fixturach: bez sieci, bez kluczy. Dane w testach sa zmyslone."""
import json
import math
import subprocess
import sys
import tempfile
import unittest
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from unittest import mock

from pipeline import pomiar_gpw, spolki, spolki_zrodla as zr
from pipeline.siec import BladZrodla

KORZEN = Path(__file__).resolve().parents[2]
FIXTURY = Path(__file__).parent / "spolki"
sys.path.insert(0, str(KORZEN / "tools"))
import prywatne_spolki  # noqa: E402

try:
    import xlrd  # noqa: F401
    BRAK_XLRD = False
except ImportError:
    BRAK_XLRD = True

M7_PELNE = """data_aktualizacji: 2026-11-15
akcje_mln:
  NVDA: 24300
  AAPL: 14700
  MSFT: 7430
  GOOG: 12100
  AMZN: 10700
  META: 2520
  TSLA: 3200
stan_na:
  NVDA: 2026-11-10
  AAPL: 2026-10-23
  MSFT: 2026-10-22
  GOOG: 2026-10-21
  AMZN: 2026-10-21
  META: 2026-10-16
  TSLA: 2026-10-15
"""
WTOREK = datetime(2026, 12, 1, tzinfo=timezone.utc)


def t_utc(tekst):
    return datetime.strptime(tekst, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def dni_robocze(do, ile):
    wynik, d = [], do
    while len(wynik) < ile:
        if d.weekday() < 5:
            wynik.append(d)
        d -= timedelta(days=1)
    return sorted(wynik)


class Swiat:
    """Zmyslony rynek: kursy deterministyczne, mozna je nadpisywac. Zrodlem sa Yahoo i arkusz GPW."""

    def __init__(self):
        self.koniec_yahoo = date(2026, 12, 4)       # ostatnia swieca Yahoo
        self.koniec_arch = date(2026, 12, 4)        # ostatni dzien opublikowany w archiwum GPW
        self.arch_blad = None                       # BladZrodla zamiast archiwum
        self.nadpisz = {}                           # (ticker, data) -> (close, adj, wolumen, zmiana_arch)
        self.splity, self.dyw = {}, {}
        self.zapytania = []

    def baza(self, t):
        return 50 + sum(map(ord, t)) % 100

    def swieca(self, t, d, zrodlo):
        if (t, d) in self.nadpisz and self.nadpisz[(t, d)].get(zrodlo, True) is not None:
            n = self.nadpisz[(t, d)]
            if zrodlo in n:
                return n[zrodlo]
        c = round(self.baza(t) * (1 + 0.02 * math.sin(d.toordinal() / 7)), 2)
        return {"close": c, "adj": c, "vol": 1000.0, "zm": None}

    def yahoo(self, symbol, calosc):
        t = symbol.replace(".WA", "")
        dni = dni_robocze(self.koniec_yahoo, 400 if calosc else 60)
        zn = []
        for d in dni:
            s = self.swieca(t, d, "yahoo")
            zn.append((d, s))
        ts = lambda d: int(datetime(d.year, d.month, d.day, 12, tzinfo=timezone.utc).timestamp())
        zdarzenia = {}
        if t in self.dyw:
            zdarzenia["dividends"] = {str(ts(d)): {"amount": 1, "date": ts(d)} for d in self.dyw[t]}
        if t in self.splity:
            zdarzenia["splits"] = {str(ts(d)): {"date": ts(d), "numerator": n, "denominator": m}
                                   for d, n, m in self.splity[t]}
        wynik = {"meta": {"gmtoffset": 0}, "timestamp": [ts(d) for d, _ in zn],
                 "indicators": {"quote": [{"close": [s["close"] for _, s in zn], "volume": [s["vol"] for _, s in zn]}],
                                "adjclose": [{"adjclose": [s["adj"] for _, s in zn]}]}}
        if zdarzenia:
            wynik["events"] = zdarzenia
        return json.dumps({"chart": {"result": [wynik]}})

    def archiwum(self, d):
        if self.arch_blad:
            raise self.arch_blad
        if d > self.koniec_arch:
            raise zr.NiePublikowane("archiwum GPW: brak notowan w pliku")
        wiersze = []
        for isin, m in spolki.MAPA["spolki"].items():
            s = self.swieca(m["t"], d, "arch")
            wiersze.append({"nazwa": m["nazwy"][0], "isin": isin, "zamkniecie": s["close"], "zmiana": s["zm"],
                            "wolumen": s["vol"], "obrot": s["vol"] * s["close"] / 1000})
        return {"data": d, "wiersze": wiersze, "ma_aktywnosc": True, "ma_zmiane": True}

    def portfel_html(self):
        wiersze = "".join(
            f'<tr><td><a href="x">{m["nazwy"][0]}</a></td><td>{isin}</td><td>1&nbsp;000</td><td>2&nbsp;000</td><td>5,000</td><td>1</td><td>2</td></tr>'
            for isin, m in spolki.MAPA["spolki"].items())
        return f"<div> 04-12-2026 <table>{wiersze}</table></div>"


class Siec:
    def __init__(self, swiat):
        self.swiat = swiat

    def tekst(self, url, params=None, naglowki=None):
        self.swiat.zapytania.append(url)
        if url.startswith(zr.YAHOO):
            return self.swiat.yahoo(url[len(zr.YAHOO):], bool(params and "period1" in params))
        if url.startswith(zr.AJAX_WIG20):
            return self.swiat.portfel_html()
        raise BladZrodla("brak nagrania: " + url)


class Przebieg(unittest.TestCase):
    """Wspolne: katalog tymczasowy, patch archiwum GPW na zmyslony swiat."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.katalog = Path(self.tmp.name) / "spolki"
        self.swiat = Swiat()
        self.siec = Siec(self.swiat)
        patch = mock.patch.object(spolki, "pobierz_archiwum", lambda siec, d: self.swiat.archiwum(d))
        patch.start()
        self.addCleanup(patch.stop)

    def biegnij(self, teraz, **kw):
        kw.setdefault("m7_tekst", M7_PELNE)
        return spolki.uruchom(self.siec, t_utc(teraz), self.katalog, self.katalog / "spolki.json", **kw)

    def pozycje(self, doc, plansza="wig20"):
        lista = doc["wig20"]["spolki"] if plansza == "wig20" else doc["m7"]["akcje"]
        return {p["t"]: p for p in lista}

    def start(self):
        """Pierwszy przebieg w piatek wieczorem po obu sesjach (seed z Yahoo plus archiwum)."""
        kod, doc, uwagi, dz = self.biegnij("2026-12-04T22:30:00Z")
        self.assertEqual(kod, 0)
        return doc


class Xls(unittest.TestCase):
    @unittest.skipIf(BRAK_XLRD, "brak xlrd (pip install -r pipeline/requirements.txt)")
    def test_parsuje_mini_arkusz(self):
        arch = zr.parsuj_archiwum_xls((FIXTURY / "archiwum_2026-12-04.xls").read_bytes(), date(2026, 12, 4))
        self.assertEqual(arch["data"], date(2026, 12, 4))
        self.assertEqual([w["nazwa"] for w in arch["wiersze"]], ["PKOBP", "PKNORLEN", "ZABKA"])
        pko = arch["wiersze"][0]
        self.assertEqual((pko["isin"], pko["zamkniecie"], pko["zmiana"], pko["wolumen"]), ("PLPKO0000016", 63.4, 0.4, 1200000))
        self.assertEqual(arch["wiersze"][2]["wolumen"], 0)
        self.assertTrue(arch["ma_aktywnosc"] and arch["ma_zmiane"])

    @unittest.skipIf(BRAK_XLRD, "brak xlrd")
    def test_stary_plik_to_niepublikowane(self):
        with self.assertRaises(zr.NiePublikowane):
            zr.parsuj_archiwum_xls((FIXTURY / "archiwum_2026-12-04.xls").read_bytes(), date(2026, 12, 7))

    @unittest.skipIf(BRAK_XLRD, "brak xlrd")
    def test_uszkodzony_plik_i_strona_html(self):
        dane = (FIXTURY / "archiwum_2026-12-04.xls").read_bytes()
        with self.assertRaises(BladZrodla) as e:
            zr.parsuj_archiwum_xls(dane[:700])  # sygnatura OLE jest, reszty brak
        self.assertNotIsInstance(e.exception, zr.NiePublikowane)
        with self.assertRaises(BladZrodla):
            zr.parsuj_archiwum_xls(b"<html>403</html>")

    def test_brak_pliku_to_blad_zrodla(self):
        class Milczy:
            def bajty(self, url, params=None):
                raise BladZrodla("HTTP 404: " + url)
        with self.assertRaises(BladZrodla):
            zr.pobierz_archiwum(Milczy(), date(2026, 12, 4))

    def test_adres_archiwum_bez_danych_wlasciciela(self):
        adres, params = zr.adres_archiwum(date(2026, 12, 4))
        self.assertEqual(params["date"], "04-12-2026")
        self.assertEqual(params["fetch"], "1")


class Zrodla(unittest.TestCase):
    def test_portfel_wig20(self):
        html = Swiat().portfel_html()
        p = zr.parsuj_portfel(html)
        self.assertEqual(len(p["pozycje"]), 20)
        self.assertEqual(p["data"], date(2026, 12, 4))
        with self.assertRaises(BladZrodla):
            zr.parsuj_portfel("<html>blad</html>")

    def test_mapa_pokrywa_sklad_i_skroty_sa_krotkie(self):
        skroty = [m["t"] for m in spolki.MAPA["spolki"].values()]
        self.assertEqual(len(skroty), 20)
        self.assertTrue(all(len(t) <= 4 for t in skroty + spolki.MAPA["m7"]))
        self.assertIn("GOOG", spolki.MAPA["m7"])
        self.assertNotIn("GOOGL", spolki.MAPA["m7"])

    def test_yahoo_parser(self):
        w = Swiat()
        w.dyw["PKO"] = [date(2026, 11, 20)]
        w.splity["NVDA"] = [(date(2026, 11, 10), 10, 1)]
        d = zr.parsuj_yahoo(w.yahoo("PKO.WA", False), "PKO.WA")
        self.assertEqual(d["dyw"], [date(2026, 11, 20)])
        self.assertEqual(d["bary"][-1][0], date(2026, 12, 4))
        self.assertEqual(zr.parsuj_yahoo(w.yahoo("NVDA", False))["splity"], [(date(2026, 11, 10), 10.0, 1.0)])
        with self.assertRaises(BladZrodla):
            zr.parsuj_yahoo("{}", "X")


class Plik(Przebieg):
    def test_pierwszy_przebieg_daje_plik_w_budzecie_ze_swiezoscia(self):
        doc = self.start()
        tekst = spolki.na_tekst(doc)
        self.assertLess(len(tekst.encode()), spolki.BUDZET_B)
        self.assertEqual(doc["wersja"], 1)
        self.assertFalse(doc["mock"])
        w = self.pozycje(doc)
        self.assertEqual(len(w), 20)
        pko = w["PKO"]
        # zamkniecie GPW 16:00 UTC, szara od publikacji nastepnej sesji (zalozenie 5 min), zolta od kolejnej
        self.assertEqual((pko["kurs_utc"], pko["szara_od_utc"], pko["zolta_od_utc"]),
                         ("2026-12-04T16:00:00Z", "2026-12-07T16:05:00Z", "2026-12-08T16:05:00Z"))
        nvda = self.pozycje(doc, "m7")["NVDA"]
        self.assertEqual((nvda["kurs_utc"], nvda["szara_od_utc"], nvda["zolta_od_utc"]),
                         ("2026-12-04T21:00:00Z", "2026-12-07T21:15:00Z", "2026-12-08T21:15:00Z"))
        self.assertEqual([k for k in pko], ["t", "waga", "kurs", "kurs_utc", "szara_od_utc", "zolta_od_utc", "zm", "ath"])
        self.assertEqual(set(pko["zm"]), {"Y", "M", "W", "D"})
        self.assertTrue(all(v is not None for v in pko["zm"].values()))
        self.assertLessEqual(pko["ath"], 0)

    def test_kapitalizacja_m7_z_yaml(self):
        doc = self.start()
        m = self.pozycje(doc, "m7")
        oczekiwana = m["AAPL"]["kurs"] * 14700 / 1e6
        self.assertAlmostEqual(m["AAPL"]["kap_bln"], oczekiwana, places=1)
        self.assertAlmostEqual(doc["m7"]["kap_bln"], sum(p["kap_bln"] for p in m.values()), places=1)
        self.assertIsNotNone(doc["m7"]["zm"]["M"])
        kapy = [p["kap_bln"] for p in doc["m7"]["akcje"]]
        self.assertEqual(kapy, sorted(kapy, reverse=True))

    def test_m7_yaml_stary_i_pusty_daja_ostrzezenia_a_kap_bd(self):
        # swiezy stan_na u wszystkich: bez ostrzezenia o wieku
        doc = self.biegnij("2026-12-04T22:30:00Z")[1]
        self.assertFalse(any("starsze niz" in u or "brak stan_na" in u for u in doc["ostrz"]))
        # jedna spolka (NVDA) ze stanem sprzed ponad 100 dni, reszta swieza, a data_aktualizacji nowa: ostrzezenie
        self.tmp3 = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp3.cleanup)
        self.katalog = Path(self.tmp3.name)
        stary = M7_PELNE.replace("NVDA: 2026-11-10", "NVDA: 2026-08-21")
        doc = self.biegnij("2026-12-04T22:30:00Z", m7_tekst=stary)[1]
        self.assertTrue(any("NVDA" in u and "starsze niz 100 dni" in u for u in doc["ostrz"]))
        self.assertIsNotNone(doc["m7"]["kap_bln"])
        # brak stan_na jednej spolki
        self.tmp4 = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp4.cleanup)
        self.katalog = Path(self.tmp4.name)
        doc = self.biegnij("2026-12-04T22:30:00Z", m7_tekst=M7_PELNE.replace("  TSLA: 2026-10-15\n", ""))[1]
        self.assertTrue(any("brak stan_na" in u and "TSLA" in u for u in doc["ostrz"]))
        self.tmp2 = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp2.cleanup)
        self.katalog = Path(self.tmp2.name)
        puste = ("data_aktualizacji: null\nakcje_mln:\n" + "".join(f"  {t}: null\n" for t in spolki.MAPA["m7"]))
        doc = self.biegnij("2026-12-04T22:30:00Z", m7_tekst=puste)[1]
        self.assertTrue(any("brak stan_na" in u for u in doc["ostrz"]))
        self.assertTrue(any("brak liczby akcji" in u for u in doc["ostrz"]))
        self.assertIsNone(doc["m7"]["kap_bln"])
        self.assertTrue(all(v is None for v in doc["m7"]["zm"].values()))  # tracker koszyka bez liczby akcji: B/D
        self.assertTrue(all(p["kap_bln"] is None for p in doc["m7"]["akcje"]))

    def test_czytnik_yaml_dostarczonego_pliku(self):
        m = spolki.czytaj_m7(spolki.YAML_M7.read_text(encoding="utf-8"))
        self.assertEqual(set(m["akcje_mln"]), set(spolki.MAPA["m7"]))
        self.assertEqual(set(m["stan_na"]), set(spolki.MAPA["m7"]))
        self.assertTrue(all(isinstance(v, date) for v in m["stan_na"].values()))
        self.assertEqual(m["akcje_mln"]["GOOG"], 12294)

    def test_wiek_liczy_sie_od_najstarszego_stan_na_a_nie_od_daty_wpisu(self):
        m = spolki.czytaj_m7(M7_PELNE)
        self.assertEqual(spolki.ostrzezenia_m7(m, datetime(2026, 12, 4, tzinfo=timezone.utc)), [])
        m["stan_na"]["TSLA"] = date(2026, 8, 25)  # 101 dni
        u = spolki.ostrzezenia_m7(m, datetime(2026, 12, 4, tzinfo=timezone.utc))
        self.assertEqual(len(u), 1)
        self.assertIn("TSLA", u[0])
        m["stan_na"]["TSLA"] = date(2026, 8, 26)  # 100 dni: jeszcze bez ostrzezenia
        self.assertEqual(spolki.ostrzezenia_m7(m, datetime(2026, 12, 4, tzinfo=timezone.utc)), [])

    def test_rozmiar_najgorszego_przypadku_miesci_sie_w_budzecie(self):
        doc = self.start()
        for p in doc["wig20"]["spolki"]:
            p.update(dyw=True, zam=True, kurs=12345.6789, ath=-99.99)
            p["zm"] = {k: -123.45 for k in "YMWD"}
        doc["ostrz"] = ["x" * 70] * 6
        self.assertLess(len(spolki.na_tekst(doc).encode()), spolki.BUDZET_B)

    def test_plik_jest_poprawny_dla_parsera_rdzenia_i_nie_ma_nowych_kluczy_poza_ostrz(self):
        doc = self.start()
        self.assertTrue(set(doc) <= {"wersja", "mock", "zrodlo", "wygenerowano_utc", "wig20", "m7", "ostrz"})
        json.loads(spolki.na_tekst(doc))


class Walidacja(Przebieg):
    def poniedzialek(self, teraz="2026-12-07T16:30:00Z"):
        self.start()
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 7)
        return self.biegnij(teraz)

    def test_zamrozona_seria_dwie_sesje_to_bd_i_wpis(self):
        for d in (date(2026, 12, 4), date(2026, 12, 7)):
            self.swiat.nadpisz[("ZAB", d)] = {"arch": {"close": 24.6, "adj": 24.6, "vol": 0.0, "zm": 0.0},
                                              "yahoo": {"close": 24.6, "adj": 24.6, "vol": 0.0, "zm": None}}
        self.start()  # piatek zamrozony od startu, w poniedzialek druga sesja z wolumenem 0
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 7)
        kod, doc, uwagi, dz = self.biegnij("2026-12-07T16:30:00Z")
        zab = self.pozycje(doc)["ZAB"]
        self.assertTrue(zab["zam"])
        self.assertTrue(all(v is None for v in zab["zm"].values()))
        self.assertIsNone(zab["ath"])
        self.assertTrue(any("ZAB: seria zamrozona" in u for u in uwagi))
        self.assertFalse(self.pozycje(doc)["PKO"].get("zam", False))

    def test_pojedyncza_sesja_z_wolumenem_0_nie_wyzwala_reguly(self):
        self.start()
        self.swiat.nadpisz[("ZAB", date(2026, 12, 7))] = {"arch": {"close": 24.6, "adj": 24.6, "vol": 0.0, "zm": 0.0}}
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 7)
        doc = self.biegnij("2026-12-07T16:30:00Z")[1]
        zab = self.pozycje(doc)["ZAB"]
        self.assertNotIn("zam", zab)
        self.assertIsNotNone(zab["zm"]["M"])

    def test_zamrozona_w_archiwum_ale_zapas_yahoo_ma_obrot(self):
        for d in (date(2026, 12, 4), date(2026, 12, 7)):
            self.swiat.nadpisz[("ZAB", d)] = {"arch": {"close": 24.6, "adj": 24.6, "vol": 0.0, "zm": 0.0}}
        self.start()
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 7)
        doc = self.biegnij("2026-12-07T16:30:00Z")[1]
        zab = self.pozycje(doc)["ZAB"]
        self.assertTrue(zab["zam"])  # wpis do Diagnostyki zostaje
        self.assertIsNotNone(zab["zm"]["D"])  # wartosc z zapasowego zrodla
        self.assertEqual(zab["kurs_utc"], "2026-12-07T16:00:00Z")

    def test_skok_60_proc_to_kwarantanna_a_po_dobie_prawdziwa_zmiana(self):
        self.start()
        pko4 = self.swiat.swieca("PKO", date(2026, 12, 4), "arch")["close"]
        self.swiat.nadpisz[("PKO", date(2026, 12, 7))] = {"arch": {"close": pko4 * 2.0, "adj": pko4 * 2.0, "vol": 5000.0, "zm": None}}
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 7)
        kod, doc, uwagi, dz = self.biegnij("2026-12-07T16:30:00Z")
        pko = self.pozycje(doc)["PKO"]
        self.assertEqual(pko["kurs_utc"], "2026-12-04T16:00:00Z")  # zostaje ostatnia dobra
        self.assertAlmostEqual(pko["kurs"], pko4, places=2)
        self.assertTrue(any("PKO: skok powyzej 60%" in u for u in uwagi))
        stan = json.loads((self.katalog / "spolki_stan.json").read_text(encoding="utf-8"))
        self.assertIn("PKO", stan["kwarantanna"])
        # ta sama wartosc ponad dobe pozniej: uznajemy
        stan["gpw_sesja"] = "2026-12-04"
        stan["proby"] = {}
        (self.katalog / "spolki_stan.json").write_text(json.dumps(stan), encoding="utf-8")
        doc = self.biegnij("2026-12-08T17:00:00Z")[1] if False else None
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 8)
        self.swiat.nadpisz[("PKO", date(2026, 12, 8))] = {"arch": {"close": pko4 * 2.0, "adj": pko4 * 2.0, "vol": 5000.0, "zm": None}}
        # sesja 7.12 wciaz do nadrobienia z archiwum (to ta sama wartosc, juz po dobie od pierwszego odrzucenia)
        doc = self.biegnij("2026-12-08T16:30:00Z")[1]
        self.assertAlmostEqual(self.pozycje(doc)["PKO"]["kurs"], pko4 * 2.0, places=2)

    def test_split_nvda_zmiany_i_ath_z_cen_skorygowanych(self):
        w = self.swiat
        d_split = date(2026, 11, 10)
        w.splity["NVDA"] = [(d_split, 10.0, 1.0)]
        for d in dni_robocze(date(2026, 12, 4), 400):
            s = w.swieca("NVDA", d, "yahoo")
            if d < d_split:  # zrodlo z nominalnymi kursami sprzed splitu, ale z adjclose skorygowanym
                w.nadpisz[("NVDA", d)] = {"yahoo": {"close": s["close"] * 10, "adj": s["close"], "vol": 1000.0, "zm": None}}
        doc = self.start()
        nvda = self.pozycje(doc, "m7")["NVDA"]
        self.assertLess(abs(nvda["zm"]["M"]), 30)  # nie -90 proc.
        self.assertLess(abs(nvda["zm"]["Y"]), 60)
        self.assertGreater(nvda["ath"], -60)       # ATH nie z kursu sprzed splitu x10
        stan = json.loads((self.katalog / "spolki_stan.json").read_text(encoding="utf-8"))
        self.assertLess(stan["ath"]["NVDA"]["v"], w.baza("NVDA") * 1.05)
        # split miedzy przebiegami: nominalny kurs spada 10x, adjclose bez skoku, kwarantanny nie ma
        w2 = Swiat()
        w2.splity["NVDA"] = [(date(2026, 12, 7), 10.0, 1.0)]
        c4 = w2.swieca("NVDA", date(2026, 12, 4), "yahoo")["close"]
        for d in dni_robocze(date(2026, 12, 4), 400):
            w2.nadpisz[("NVDA", d)] = {"yahoo": {"close": w2.swieca("NVDA", d, "yahoo")["close"] * 10, "adj": w2.swieca("NVDA", d, "yahoo")["close"], "vol": 1.0, "zm": None}}
        self.swiat = w2
        self.siec = Siec(w2)
        self.setUp_patch(w2)
        self.katalog = Path(self.tmp.name) / "drugi"
        self.start()
        w2.nadpisz[("NVDA", date(2026, 12, 7))] = {"yahoo": {"close": c4 * 10 / 10 * 1.01, "adj": c4 * 1.01, "vol": 1.0, "zm": None}}
        w2.koniec_yahoo = w2.koniec_arch = date(2026, 12, 7)
        doc = self.biegnij("2026-12-07T22:00:00Z")[1]
        nvda = self.pozycje(doc, "m7")["NVDA"]
        self.assertAlmostEqual(nvda["zm"]["D"], 1.0, places=1)
        self.assertNotIn("NVDA", json.loads((self.katalog / "spolki_stan.json").read_text(encoding="utf-8"))["kwarantanna"])

    def setUp_patch(self, swiat):
        mock.patch.object(spolki, "pobierz_archiwum", lambda siec, d: swiat.archiwum(d)).start()
        self.addCleanup(mock.patch.stopall)

    def test_dywidenda_zmiana_z_ceny_skorygowanej_i_znacznik_dyw(self):
        self.start()
        pko4 = self.swiat.swieca("PKO", date(2026, 12, 4), "arch")["close"]
        # dzien odciecia: kurs spada o 3 proc., ale zmiana wg archiwum (kurs odniesienia skorygowany) to -0,1 proc.
        self.swiat.nadpisz[("PKO", date(2026, 12, 7))] = {"arch": {"close": pko4 * 0.97, "adj": pko4 * 0.97, "vol": 5000.0, "zm": -0.1}}
        self.swiat.koniec_yahoo = self.swiat.koniec_arch = date(2026, 12, 7)
        pko = self.pozycje(self.biegnij("2026-12-07T16:30:00Z")[1])["PKO"]
        self.assertAlmostEqual(pko["zm"]["D"], -0.1, places=2)
        self.assertTrue(pko["dyw"])
        self.assertAlmostEqual(pko["kurs"], round(pko4 * 0.97, 2), places=2)  # kurs nominalny

    def test_seed_kontroluje_daty_szczytow_i_odrzuca_niezgodne(self):
        d_ath = date(2026, 6, 10)
        self.swiat.nadpisz[("KGH", d_ath)] = {"yahoo": {"close": self.swiat.baza("KGH") * 2.5, "adj": self.swiat.baza("KGH") * 2.5, "vol": 1000.0, "zm": None},
                                              "arch": {"close": 123.0, "adj": 123.0, "vol": 1000.0, "zm": None}}
        doc = self.start()
        stan = json.loads((self.katalog / "spolki_stan.json").read_text(encoding="utf-8"))
        self.assertEqual(stan["ath"]["KGH"]["d"], "2026-06-10")
        self.assertEqual(stan["ath"]["KGH"]["k"], "zle")
        self.assertIsNone(self.pozycje(doc)["KGH"]["ath"])  # B/D, a reszta spolki ma ATH
        self.assertIsNotNone(self.pozycje(doc)["PKO"]["ath"])
        self.assertEqual(stan["ath"]["PKO"]["k"], "ok")
        self.assertTrue(any("KGH" in u and "NIE zgadza" in u for u in doc["ostrz"]))


class Zrodlo(Przebieg):
    def test_archiwum_pada_twardo_zapas_yahoo_od_razu(self):
        self.start()
        self.swiat.arch_blad = BladZrodla("HTTP 403: gpw.pl", 6)
        self.swiat.koniec_yahoo = date(2026, 12, 7)
        kod, doc, uwagi, dz = self.biegnij("2026-12-07T16:10:00Z")
        pko = self.pozycje(doc)["PKO"]
        self.assertEqual(pko["kurs_utc"], "2026-12-07T16:00:00Z")
        self.assertIn("zapas Yahoo", doc["zrodlo"])

    def test_archiwum_jeszcze_nie_opublikowane_czeka_a_po_terminie_bierze_zapas(self):
        self.start()
        self.swiat.koniec_yahoo = date(2026, 12, 7)  # archiwum zostaje na piatku
        doc = self.biegnij("2026-12-07T16:10:00Z")[1]
        self.assertEqual(self.pozycje(doc)["PKO"]["kurs_utc"], "2026-12-04T16:00:00Z")  # czekamy (tylko archiwum)
        self.assertNotIn("zapas", doc["zrodlo"])
        doc = self.biegnij("2026-12-07T18:00:00Z")[1]  # 16:05 + 90 min = 17:35 minelo
        self.assertEqual(self.pozycje(doc)["PKO"]["kurs_utc"], "2026-12-07T16:00:00Z")
        self.assertIn("zapas Yahoo", doc["zrodlo"])

    def test_obie_sciezki_padaja_zostaje_ostatnia_dobra_a_swiezosc_idzie_z_kalendarza(self):
        self.start()
        self.swiat.arch_blad = BladZrodla("HTTP 500")
        self.swiat.koniec_yahoo = date(2026, 12, 4)
        doc = self.biegnij("2026-12-07T18:00:00Z")[1]
        pko = self.pozycje(doc)["PKO"]
        self.assertEqual(pko["kurs_utc"], "2026-12-04T16:00:00Z")
        self.assertEqual(pko["szara_od_utc"], "2026-12-07T16:05:00Z")  # tablica sama zszarzeje

    def test_us_nie_czeka_na_gpw_i_odwrotnie(self):
        self.start()
        self.swiat.koniec_yahoo = date(2026, 12, 7)
        self.swiat.arch_blad = BladZrodla("HTTP 500")
        doc = self.biegnij("2026-12-07T21:30:00Z")[1]
        self.assertEqual(self.pozycje(doc, "m7")["AAPL"]["kurs_utc"], "2026-12-07T21:00:00Z")


class Harmonogram(Przebieg):
    def test_plan_po_publikacji_i_ponowienia(self):
        stan = spolki.pusty_stan()
        stan["gpw_sesja"] = stan["us_sesja"] = "2026-12-04"
        self.assertEqual(spolki.plan_pobran(t_utc("2026-12-07T16:04:00Z"), stan), {})
        plan = spolki.plan_pobran(t_utc("2026-12-07T16:06:00Z"), stan)
        self.assertEqual(list(plan), ["gpw"])
        self.assertEqual(plan["gpw"][0], date(2026, 12, 7))
        self.assertEqual(list(spolki.plan_pobran(t_utc("2026-12-07T21:20:00Z"), stan)), ["gpw", "us"])
        # po probie: ponowienie dopiero po odstepie, a po wyczerpaniu prob czekamy na nastepna sesje
        spolki.zapisz_probe(stan, "gpw", date(2026, 12, 7), t_utc("2026-12-07T16:10:00Z"))
        self.assertNotIn("gpw", spolki.plan_pobran(t_utc("2026-12-07T16:15:00Z"), stan))
        self.assertIn("gpw", spolki.plan_pobran(t_utc("2026-12-07T16:25:00Z"), stan))
        stan["proby"]["gpw"]["n"] = spolki.PARAMETRY["max_prob_na_sesje"]
        self.assertNotIn("gpw", spolki.plan_pobran(t_utc("2026-12-07T19:00:00Z"), stan))
        self.assertIn("gpw", spolki.plan_pobran(t_utc("2026-12-08T16:10:00Z"), stan))

    def test_weekend_nie_budzi_automatu(self):
        stan = spolki.pusty_stan()
        stan["gpw_sesja"] = stan["us_sesja"] = "2026-12-04"
        self.assertEqual(spolki.plan_pobran(t_utc("2026-12-06T18:00:00Z"), stan), {})

    def test_po_sukcesie_nic_do_roboty_i_plik_zostaje(self):
        self.start()
        kod, doc, uwagi, dz = self.biegnij("2026-12-04T22:45:00Z")
        self.assertIsNone(doc)
        self.assertIn("nic do pobrania", dz)

    def test_czy_potrzebne_dla_workflow(self):
        self.start()
        stan, _ = spolki.wczytaj_stan(self.katalog)
        self.assertFalse(spolki.plan_pobran(t_utc("2026-12-05T10:00:00Z"), stan))
        self.assertTrue(spolki.plan_pobran(t_utc("2026-12-07T16:30:00Z"), stan))

    def test_parametry_godziny_gpw_maja_znacznik_do_pomiaru(self):
        opis = json.loads((KORZEN / "pipeline" / "opoznienia_publikacji.json").read_text(encoding="utf-8"))["_spolki"]
        self.assertIn("TODO", opis)
        self.assertIn("7.12.2026", opis)


class Pomiar(Przebieg):
    """Pomiar godziny publikacji archiwum GPW: tylko 7.12.2026, 17:05-18:30 czasu warszawskiego (16:05-17:30 UTC)."""

    def start_poniedzialek(self):
        self.start()  # stan po piatku, plik istnieje
        self.swiat.koniec_yahoo = date(2026, 12, 7)

    def test_okno_z_parametrow(self):
        o = pomiar_gpw.OKNO
        self.assertEqual((o["dzien"], o["od_min"], o["do_min"], o["probe_min"]), ("2026-12-07", 5, 90, 5))
        od, do = pomiar_gpw.granice()
        self.assertEqual((od, do), (t_utc("2026-12-07T16:05:00Z"), t_utc("2026-12-07T17:30:00Z")))
        for teraz, oczek in (("2026-12-07T16:04:59Z", False), ("2026-12-07T16:05:00Z", True), ("2026-12-07T17:30:00Z", True),
                             ("2026-12-07T17:30:01Z", False), ("2026-12-08T16:30:00Z", False), ("2026-11-30T16:30:00Z", False)):
            self.assertEqual(pomiar_gpw.w_oknie(t_utc(teraz)), oczek, teraz)

    def test_poza_oknem_zachowanie_normalne(self):
        self.start_poniedzialek()
        stan, _ = spolki.wczytaj_stan(self.katalog)
        for teraz in ("2026-12-07T16:04:00Z", "2026-12-07T17:31:00Z", "2026-12-08T16:30:00Z", "2026-12-14T16:30:00Z"):
            self.assertFalse(pomiar_gpw.czy_probowac(t_utc(teraz), stan), teraz)
            wywolania = []
            dz = []
            self.assertFalse(pomiar_gpw.probuj(t_utc(teraz), stan, lambda d: wywolania.append(d), dz))
            self.assertEqual((wywolania, dz), ([], []))
        self.assertNotIn("pomiar_gpw", stan)
        # bez pomiaru lag z zalozenia, plan jak dawniej (pierwsze pytanie 5 min po zamknieciu)
        self.assertEqual(spolki.lag_gpw(stan), spolki.PARAMETRY["gpw_publikacja_po_zamknieciu_min"])
        self.assertEqual(list(spolki.plan_pobran(t_utc("2026-12-07T16:06:00Z"), stan)), ["gpw"])
        # przebieg poza oknem nie dotyka archiwum ponad zwykle ani nie zostawia sladu pomiaru
        self.biegnij("2026-12-08T16:10:00Z")
        stan, _ = spolki.wczytaj_stan(self.katalog)
        self.assertNotIn("pomiar_gpw", stan)

    def test_probki_co_5_minut_i_pierwsza_z_danymi(self):
        self.start_poniedzialek()
        self.swiat.koniec_arch = date(2026, 12, 4)  # archiwum jeszcze bez 7.12
        zapytania = []
        orig = self.swiat.archiwum
        with mock.patch.object(spolki, "pobierz_archiwum", lambda siec, d: (zapytania.append(d), orig(d))[1]):
            for minuta in ("16:05", "16:10", "16:15", "16:20"):
                dz = self.biegnij(f"2026-12-07T{minuta}:00Z")[3]
                self.assertTrue(any("pomiar GPW, proba" in l and "bez sesji" in l for l in dz), dz)
            stan, _ = spolki.wczytaj_stan(self.katalog)
            self.assertEqual(stan["pomiar_gpw"]["proby"], 4)
            self.assertIsNone(stan["pomiar_gpw"]["min"])
            # zbyt wczesne ponowne wywolanie (2 min po probie) jest pomijane
            self.assertFalse(pomiar_gpw.czy_probowac(t_utc("2026-12-07T16:22:00Z"), stan))
            self.assertTrue(pomiar_gpw.czy_probowac(t_utc("2026-12-07T16:25:00Z"), stan))
            self.swiat.koniec_arch = date(2026, 12, 7)  # publikacja miedzy 16:20 a 16:25 UTC
            dz = self.biegnij("2026-12-07T16:25:30Z")[3]
        stan, _ = spolki.wczytaj_stan(self.katalog)
        pm = stan["pomiar_gpw"]
        self.assertEqual((pm["dzien"], pm["min"], pm["zaokr_min"], pm["proby"]), ("2026-12-07", 26, 30, 5))
        self.assertEqual((pm["poprz_wa"], pm["godz_wa"]), ("17:20", "17:25"))
        tekst = "\n".join(dz)
        self.assertIn("PIERWSZA probka", tekst)
        self.assertIn("spolki.gpw_publikacja_po_zamknieciu_min = 30", tekst)
        # po wyniku koniec probkowania
        self.assertFalse(pomiar_gpw.czy_probowac(t_utc("2026-12-07T16:40:00Z"), stan))
        # dziennik publiczny: bez kursow
        self.assertNotRegex(tekst, r"\d+\.\d{2}\b")

    def test_pomiar_uzywany_zamiast_zalozenia(self):
        self.start_poniedzialek()
        self.swiat.koniec_arch = date(2026, 12, 7)
        self.biegnij("2026-12-07T16:35:00Z")  # dane juz sa: 35 min po zamknieciu
        stan, _ = spolki.wczytaj_stan(self.katalog)
        self.assertEqual(stan["pomiar_gpw"]["min"], 35)
        self.assertEqual(spolki.lag_gpw(stan), 35)
        # nastepny dzien: oczekiwana publikacja = zamkniecie + 35, nie + 5
        stan["gpw_sesja"] = "2026-12-07"
        self.assertNotIn("gpw", spolki.plan_pobran(t_utc("2026-12-08T16:30:00Z"), stan))
        self.assertIn("gpw", spolki.plan_pobran(t_utc("2026-12-08T16:36:00Z"), stan))

    def test_zaokraglenie_i_zakres(self):
        self.assertEqual([pomiar_gpw.zaokr_w_gore(m) for m in (0, 1, 5, 6, 26, 35, 90)], [0, 5, 5, 10, 30, 35, 90])
        for m in (0, 1, 26, 35, 240):
            stan = {"pomiar_gpw": {"min": m}}
            self.assertGreaterEqual(pomiar_gpw.lag_gpw(stan, 5), m)
            self.assertEqual(pomiar_gpw.lag_gpw(stan, 5) % 5, 0)
        for zle in (-1, 241, None, "35", True, 12.5):
            self.assertEqual(pomiar_gpw.lag_gpw({"pomiar_gpw": {"min": zle}}, 5), 5, zle)
        self.assertEqual(pomiar_gpw.lag_gpw({}, 5), 5)

    def test_stary_plik_albo_zero_obrotu_to_nie_dane(self):
        self.start_poniedzialek()
        stan = {}
        zle = [{"data": date(2026, 12, 4), "wiersze": [{"wolumen": 5}], "ma_aktywnosc": True},
               {"data": date(2026, 12, 7), "wiersze": [{"wolumen": 0, "obrot": 0}, {"wolumen": None}], "ma_aktywnosc": True},
               {"data": date(2026, 12, 7), "wiersze": [{"zamkniecie": 1}], "ma_aktywnosc": False}]
        for i, arch in enumerate(zle):
            dz = []
            self.assertTrue(pomiar_gpw.probuj(t_utc("2026-12-07T16:30:00Z") + timedelta(minutes=5 * i), stan, lambda d: arch, dz))
            self.assertIsNone(stan["pomiar_gpw"]["min"], dz)
        self.assertEqual(stan["pomiar_gpw"]["proby"], 3)

    def test_blad_zrodla_nie_konczy_pomiaru(self):
        stan, dz = {}, []
        def padnij(d):
            raise BladZrodla("HTTP 500")
        self.assertTrue(pomiar_gpw.probuj(t_utc("2026-12-07T16:10:00Z"), stan, padnij, dz))
        self.assertIsNone(stan["pomiar_gpw"]["min"])
        self.assertIn("blad zrodla", dz[0])

    def test_czy_potrzebne_w_oknie(self):
        self.start_poniedzialek()
        stan, _ = spolki.wczytaj_stan(self.katalog)
        # w oknie probka jest potrzebna, nawet gdy nic nie wynika z planu
        stan["gpw_sesja"] = "2026-12-07"
        stan["us_sesja"] = "2026-12-04"
        self.assertFalse(spolki.plan_pobran(t_utc("2026-12-07T16:10:00Z"), stan))
        self.assertTrue(pomiar_gpw.czy_probowac(t_utc("2026-12-07T16:10:00Z"), stan))
        self.assertFalse(pomiar_gpw.czy_probowac(t_utc("2026-12-07T17:40:00Z"), stan))

    def test_cli_okno_i_workflow(self):
        for teraz, oczek in (("2026-12-07T16:30:00Z", "true"), ("2026-12-07T18:00:00Z", "false")):
            wynik = subprocess.run([sys.executable, "-m", "pipeline.pomiar_gpw", "--czy-okno", "--teraz", teraz],
                                   cwd=KORZEN, capture_output=True, text=True)
            self.assertEqual(wynik.stdout.strip(), oczek, wynik.stderr)
        strona = (KORZEN / ".github" / "workflows" / "strona.yml").read_text(encoding="utf-8")
        self.assertIn("pipeline.pomiar_gpw --czy-okno", strona)
        # nic nie edytuje opoznienia_publikacji.json ani nie robi commitow na main
        zrodlo = (KORZEN / "pipeline" / "pomiar_gpw.py").read_text(encoding="utf-8")
        self.assertNotIn("write_text", zrodlo)


class Prywatnosc(unittest.TestCase):
    def test_workflow_strony_nie_publikuje_spolek(self):
        strona = (KORZEN / ".github" / "workflows" / "strona.yml").read_text(encoding="utf-8")
        self.assertNotIn("spolki.json", strona)
        self.assertNotIn("build/spolki", strona)
        wf = (KORZEN / ".github" / "workflows" / "spolki.yml").read_text(encoding="utf-8")
        self.assertNotIn("upload-pages-artifact", wf)
        self.assertNotIn("refs/heads/dane", wf)
        self.assertIn("prywatne_spolki.py zapisz", wf)

    def test_raport_i_ostrzezenia_bez_kursow(self):
        uwagi = []
        sw = Swiat()
        stan = spolki.pusty_stan()
        with mock.patch.object(spolki, "pobierz_archiwum", lambda siec, d: sw.archiwum(d)):
            with tempfile.TemporaryDirectory() as t:
                kod, doc, uw, dz = spolki.uruchom(Siec(sw), t_utc("2026-12-04T22:30:00Z"), Path(t), None, m7_tekst=M7_PELNE)
        tekst = " ".join(dz + uw)
        self.assertNotRegex(tekst, r"\d+\.\d{2}\b")


class KopiaPrywatna(unittest.TestCase):
    def git(self, katalog, *p):
        return subprocess.run(["git", *p], cwd=katalog, check=True, capture_output=True, text=True).stdout

    def test_pierwszy_przebieg_zapis_bez_force_i_odczyt(self):
        with tempfile.TemporaryDirectory() as t:
            baza = Path(t)
            cel = baza / "cel.git"
            self.git(baza, "init", "-q", "--bare", str(cel))
            self.git(baza, "init", "-q", "--bare", str(baza / "inny.git"))
            roboczy = baza / "r1"
            self.assertFalse(prywatne_spolki.pobierz(str(cel), roboczy))  # galezi jeszcze nie ma
            (roboczy / "spolki_stan.json").write_text("{}\n")
            (roboczy / "spolki.json").write_text('{"wersja":1}\n')
            self.assertIn("spolki.json", prywatne_spolki.zapisz(roboczy, str(cel)))
            self.assertEqual(prywatne_spolki.zapisz(roboczy, str(cel)), [])  # bez zmian: bez commita
            drugi = baza / "r2"
            self.assertTrue(prywatne_spolki.pobierz(str(cel), drugi))
            self.assertEqual((drugi / "spolki.json").read_text(), '{"wersja":1}\n')
            (drugi / "spolki.json").write_text('{"wersja":1,"x":2}\n')
            prywatne_spolki.zapisz(drugi, str(cel))
            self.assertEqual(self.git(cel, "rev-list", "--count", "spolki").strip(), "2")  # zwykle commity
            self.assertNotIn("main", self.git(cel, "branch", "--list").replace("spolki", ""))  # main nietkniete

    def test_blad_dostepu_nie_udaje_braku_galezi(self):
        with tempfile.TemporaryDirectory() as t:
            with self.assertRaises(prywatne_spolki.Blad):
                prywatne_spolki.pobierz(str(Path(t) / "nie-ma.git"), Path(t) / "r")


if __name__ == "__main__":
    unittest.main()
