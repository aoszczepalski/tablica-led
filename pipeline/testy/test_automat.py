"""Testy automatu na prawdziwych odpowiedziach źródeł nagranych 29.11.2026 (katalog nagrania/).
Bez sieci. Nowe nagranie:  python -m pipeline --nagraj pipeline/testy/nagrania --teraz <chwila UTC>
(i poprawa stałych poniżej)."""
import json
import os
import re
import shutil
import tempfile
import unittest
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from unittest import mock

import requests

from pipeline.__main__ import sprawdz_schemat, uruchom
from pipeline.serie import zmiana_miesieczna
from pipeline.siec import BladZrodla, Odtwarzanie, Siec, bez_klucza, pelny_adres
from pipeline.skladanie import na_tekst, noc_prognozy, ostrzezenia, teraz_z_prognozy
from pipeline.stan import Stan
from pipeline.zrodla import niebo, rentownosci, rynki, stopy, wspolne
from pipeline.zrodla.kalendarze import kalendarz, ostatnia_sesja

for klucz_api in ("FRED_API_KEY", "ECOS_API_KEY"):
    os.environ.pop(klucz_api, None)  # nagrania powstały bez kluczy
NAGRANIA = Path(__file__).resolve().parent / "nagrania"
TERAZ = datetime(2026, 11, 29, 18, 40, tzinfo=timezone.utc)
BUDZET_ROZMIARU = 28 * 1024  # dane.json (limit tablicy 200 KB)


class Podmiana(Odtwarzanie):
    """Nagrania z udawanymi awariami i zmienioną treścią. `zamiany`: fragment adresu -> funkcja tekstu."""

    def __init__(self, awarie=(), zamiany=None):
        super().__init__(NAGRANIA, awarie)
        self.zamiany = zamiany or {}

    def tekst(self, url, params=None, naglowki=None):
        wynik = super().tekst(url, params, naglowki)
        for fragment, funkcja in self.zamiany.items():
            if fragment in self.zapytania[-1]:
                wynik = funkcja(wynik)
        return wynik


def kody_awarii(dane):
    return {k for o in dane["ostrzezenia"] for k in o["kody"]}


def po_kodzie(lista, klucz="kod"):
    return {e[klucz]: e for e in lista}


class Automat(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.katalog = Path(tempfile.mkdtemp())
        cls.siec = Podmiana()
        kod, cls.dane, cls.wynik, cls.pob = uruchom(cls.siec, TERAZ, cls.katalog / "stan",
                                                    cls.katalog / "dane.json")
        assert kod == 0, "dane z nagrań nie przeszły schematu"

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.katalog, ignore_errors=True)

    def kopia_stanu(self):
        cel = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, cel, ignore_errors=True)
        shutil.copytree(self.katalog / "stan", cel / "stan")
        return cel / "stan"

    def test_komplet_danych(self):
        d = self.dane
        self.assertFalse(d["mock"])
        self.assertEqual(sum(e["wartosc"] is not None for e in d["stopy"]), 37)  # bez Kostaryki
        self.assertEqual(sum(e["wartosc"] is not None for e in d["rentownosci_10y"]), 37)  # bez Turcji
        self.assertEqual(sum(e["wartosc"] is not None for e in d["pasek"]), 20)
        self.assertEqual(len(d["gieldy"]), 37)
        self.assertEqual(len(d["pogoda"]["noc"]), 14)
        # Chmury i opad bieżącej godziny dla ekranu świątecznego.
        self.assertEqual(set(d["pogoda"]["teraz"]), {"temp", "ikona", "chm_n", "chm_s", "chm_w", "opad"})
        self.assertEqual(d["ostrzezenia"], [])
        self.assertIn("iss_tle", d)
        self.assertIn("voyager1", d)

    def test_wartosci_z_nagran(self):
        stopy, y = po_kodzie(self.dane["stopy"]), po_kodzie(self.dane["rentownosci_10y"])
        pasek = po_kodzie(self.dane["pasek"], "nazwa")
        self.assertEqual((stopy["PL"]["wartosc"], stopy["PL"]["zrodlo"]), (3.75, "nbp_stopa"))
        self.assertEqual((stopy["US"]["wartosc"], stopy["US"]["zrodlo"]), (4.0, "nyfed"))  # górna granica
        self.assertEqual(stopy["DE"]["wartosc"], stopy["FR"]["wartosc"])
        self.assertIsNone(stopy["CR"]["wartosc"])
        self.assertEqual((y["PL"]["wartosc"], y["PL"]["data"], y["PL"]["zrodlo"]), (6.05, "2026-11-27", "bondspot"))
        self.assertAlmostEqual(y["PL"]["zmiana_1m"], -0.37, places=2)
        self.assertEqual((y["US"]["wartosc"], y["US"]["data"]), (4.94, "2026-11-27"))
        self.assertEqual((y["EE"]["data"], y["EE"]["zrodlo"]), ("2026-10-31", "ebc_10y"))
        self.assertIsNone(y["TR"]["wartosc"])
        self.assertEqual(pasek["WIG"]["wartosc"], 154629.67)
        self.assertEqual(pasek["WIG"]["ath_data"], "2026-11-16")
        self.assertEqual(pasek["ZLOTO"]["zmiana_proc_1d"], 2.94)  # zmiana z nagrania Yahoo przyciętego do chwili testu
        self.assertNotIn("ath", pasek["EURPLN"])
        for p in pasek.values():
            if "ath" in p:
                self.assertLessEqual(p["wartosc"], p["ath"])
                self.assertEqual(p["od_szczytu_proc"] == 0, p["wartosc"] >= p["ath"])

    def test_spx_i_ropa_z_yahoo_sa_z_ostatniej_sesji(self):
        pasek = po_kodzie(self.dane["pasek"], "nazwa")
        for nazwa, zrodlo in (("SPX", "yahoo_^GSPC"), ("ROPA", "yahoo_BZ=F")):
            self.assertEqual((pasek[nazwa]["zrodlo"], pasek[nazwa]["data"]), (zrodlo, "2026-11-27"))
        self.assertFalse([p["nazwa"] for p in self.dane["pasek"] if p.get("opozniony")])

    def test_nasdaq_i_nikkei_z_yahoo_a_fred_zapasem_bez_skoku_na_styku(self):
        # Źródłem głównym jest Yahoo (^NDX, ^N225), jak dla SPX; FRED zostaje zapasem.
        pasek = po_kodzie(self.dane["pasek"], "nazwa")
        self.assertEqual(pasek["NASDAQ"]["zrodlo"], "yahoo_^NDX")
        self.assertEqual(pasek["NIKKEI"]["zrodlo"], "yahoo_^N225")
        _, zapas, _, _ = uruchom(Podmiana(awarie=("^NDX", "^N225")), TERAZ)
        zapas = po_kodzie(zapas["pasek"], "nazwa")
        self.assertEqual(zapas["NASDAQ"]["zrodlo"], "fred_NASDAQ100")
        self.assertEqual(zapas["NIKKEI"]["zrodlo"], "fred_NIKKEI225")
        for nazwa in ("NASDAQ", "NIKKEI"):
            glowny, drugi = pasek[nazwa], zapas[nazwa]
            self.assertEqual(glowny["data"], drugi["data"])
            # Te same zamknięcia z obu źródeł (różnica tylko z zaokrągleń), więc zmiany M, W i D się zgadzają (ATH sprawdzone na żywo: Yahoo i FRED różnią się o 0,001 %).
            self.assertAlmostEqual(glowny["wartosc"] / drugi["wartosc"], 1, places=4)
            for pole in ("zmiana_proc_1m", "zmiana_proc_1w", "zmiana_proc_1d"):
                self.assertAlmostEqual(glowny[pole], drugi[pole], delta=0.05, msg=f"{nazwa} {pole}")
            # ATH z historii Yahoo (pełna od 1985 i 1971); przy awarii Yahoo zostaje zapamiętany szczyt z poprzednich przebiegów.
            self.assertLessEqual(glowny["wartosc"], glowny["ath"])

    def test_zapas_z_fred_jest_oznaczony_jako_opozniony(self):
        # Bez Yahoo dla tych dwóch: zapas z FRED. Oznaczenie "opozniony" ma dokładnie to, co jest starsze
        # niż ostatnia sesja giełdy (w obecnych nagraniach FRED sięga 27.11, więc nic).
        _, d, _, _ = uruchom(Podmiana(awarie=("^GSPC", "BZ=F")), TERAZ)
        pasek = po_kodzie(d["pasek"], "nazwa")
        self.assertEqual(pasek["SPX"]["zrodlo"], "fred_SP500")
        self.assertEqual(pasek["ROPA"]["zrodlo"], "fred_DCOILBRENTEU")
        for p in d["pasek"]:
            if p["nazwa"] in ("SPX", "ROPA"):
                gielda = "XNYS" if p["nazwa"] == "SPX" else "XLON"
                starsze = p["data"] < ostatnia_sesja(gielda, TERAZ).isoformat()
                self.assertEqual(bool(p.get("opozniony")), starsze)

    def test_plik_jest_maly_i_zgodny_ze_schematem(self):
        tekst = (self.katalog / "dane.json").read_text(encoding="utf-8")
        self.assertEqual(json.loads(tekst), self.dane)
        self.assertLess(len(tekst.encode("utf-8")), BUDZET_ROZMIARU)
        zepsute = json.loads(tekst)
        zepsute["rentownosci_10y"][0]["wartosc"] = 400
        self.assertTrue(sprawdz_schemat(zepsute))

    def test_plik_w_dzien_roboczy_miesci_sie_w_budzecie(self):
        # Pełny zestaw z fixtury (37 stóp i 10Y, 20 pozycji paska, wszystkie kraje) z sesjami giełd z 48 h
        # poniedziałkowego południa (najdłuższa sekcja "gieldy"). Budżet 28 KB (limit tablicy 200 KB);
        # audyt 12.2026 (B12) zmierzył 19,9 KB w sobotę.
        d = json.loads(json.dumps(self.dane))
        gieldy, fazy, _ = kalendarz(TERAZ.replace(day=30, hour=10, minute=0), 48)
        d["gieldy"] = [{"kod": k, "sesje_utc": v} for k, v in gieldy.items()]
        d["gpw_fazy_utc"] = fazy
        # Najgorszy przypadek pola "kwarantanna": 8 pozycji (docs/03_dane.md).
        d["kwarantanna"] = [{"poz": "STOPA TR", "wartosc": 123.4567, "od_utc": "2026-11-30T10:00:00Z"}] * 8
        # Najgorszy przypadek pola "kontrola_serii" (zamrożone i cofnięte daty): 8 pozycji o najdłuższej nazwie.
        d["kontrola_serii"] = [{"poz": "STOXX600 NASDAQ", "powod": "ZAMROZONA", "data": "2026-11-17"}] * 8
        self.assertEqual(sum(e["wartosc"] is not None for e in d["pasek"]), 20)
        self.assertEqual(len(d["gieldy"]), 37)
        self.assertFalse(sprawdz_schemat(d))
        rozmiar = len(na_tekst(d).encode("utf-8"))
        # Zmierzone 6.12.2026: 22 613 B z kwarantanną, 23 170 B z kontrolą serii (8 pozycji), budżet 28 672 B.
        self.assertLess(rozmiar, BUDZET_ROZMIARU)
        self.assertGreater(rozmiar, len(na_tekst(self.dane).encode("utf-8")))

    def test_bez_sieci_po_chwili_nie_ma_ostrzezen(self):
        # Krótki zanik: wartości z pamięci źródeł, nic nie straszy na tablicy.
        _, d, _, _ = uruchom(Podmiana(awarie=("http",)), TERAZ + timedelta(hours=1), self.kopia_stanu())
        self.assertEqual(d["ostrzezenia"], [])
        self.assertEqual(d["rentownosci_10y"], self.dane["rentownosci_10y"])

    def test_padniete_zrodlo_dzienne_zostawia_ostatnia_wartosc(self):
        _, d, _, _ = uruchom(Podmiana(awarie=("bondspot",)), TERAZ + timedelta(days=2), self.kopia_stanu())
        pl = po_kodzie(d["rentownosci_10y"])["PL"]
        # Zapasowa średnia miesięczna jest starsza niż ostatni fixing, więc zostaje fixing z datą.
        self.assertEqual((pl["wartosc"], pl["data"], pl["zrodlo"]), (6.05, "2026-11-27", "bondspot"))
        moje = [o for o in d["ostrzezenia"] if "10Y_PL" in o["kody"]]
        self.assertEqual(moje[0]["tekst"], "BRAK: 10Y PL (BONDSPOT), POKAZUJE 27.11")
        self.assertEqual(moje[0]["poziom"], "awaria")

    def test_pierwsze_uruchomienie_bierze_zrodlo_zapasowe(self):
        _, d, wynik, _ = uruchom(Podmiana(awarie=("bondspot",)), TERAZ)
        pl = po_kodzie(d["rentownosci_10y"])["PL"]
        self.assertEqual((pl["zrodlo"], pl["data"]), ("ebc_10y", "2026-10-31"))
        self.assertNotIn("10Y_PL", kody_awarii(d))
        self.assertTrue(any("10y_PL: użyte źródło zapasowe" in u for u in wynik.uwagi))

    def test_brytyjskie_10y_z_zapasu(self):
        self.assertEqual(po_kodzie(self.dane["rentownosci_10y"])["GB"]["zrodlo"], "riksbank_GB")
        # Bank Anglii nie odpowiedział przy nagraniu, więc bez Riksbanku zostaje średnia miesięczna.
        _, d, _, _ = uruchom(Podmiana(awarie=("GBGVB10Y",)), TERAZ)
        self.assertEqual(po_kodzie(d["rentownosci_10y"])["GB"]["zrodlo"], "oecd_10y")

    def test_dzienne_zrodla_bankow_centralnych(self):
        y = po_kodzie(self.dane["rentownosci_10y"])
        oczekiwane = {
            "FR": ("riksbank_FR", "2026-11-27", 4.707), "NL": ("riksbank_NL", "2026-11-27", 3.398),
            "DK": ("riksbank_DK", "2026-11-27", 3.084), "FI": ("riksbank_FI", "2026-11-27", 3.675),
            "GB": ("riksbank_GB", "2026-11-27", 5.178), "ES": ("bde", "2026-11-25", 3.846),
            "BE": ("nbb", "2026-11-27", 4.32), "CL": ("bcch", "2026-11-26", 6.03),
            "IS": ("sedlabanki", "2026-11-26", 6.723),
        }
        for kod, (zrodlo, data, wartosc) in oczekiwane.items():
            self.assertEqual((y[kod]["zrodlo"], y[kod]["data"]), (zrodlo, data), kod)
            self.assertAlmostEqual(y[kod]["wartosc"], wartosc, places=3, msg=kod)
            self.assertIn("zmiana_1m", y[kod])
        # Korea bez klucza ECOS zostaje przy danych miesięcznych, bez ostrzeżenia.
        self.assertEqual(y["KR"]["zrodlo"], "oecd_10y")
        self.assertEqual({k for k, e in y.items() if e.get("bez_benchmarku")}, {"EE", "LV", "LT", "LU", "CR"})

    def test_stopy_wprost_z_bankow_centralnych(self):
        stopy = po_kodzie(self.dane["stopy"])
        self.assertEqual((stopy["NO"]["zrodlo"], stopy["NO"]["wartosc"], stopy["NO"]["data"]),
                         ("norges_stopa", 4.5, "2026-11-26"))
        self.assertEqual((stopy["HU"]["zrodlo"], stopy["HU"]["wartosc"], stopy["HU"]["data"]),
                         ("mnb", 5.5, "2026-11-29"))
        self.assertEqual(stopy["HU"]["zmiana_1m"], 0)  # ostatnia zmiana weszła w sierpniu
        # RBA odmówił przy nagraniu, KR nie ma klucza, Izrael celowo z BIS.
        for kod in ("AU", "KR", "IL"):
            self.assertEqual(stopy[kod]["zrodlo"], "bis", kod)

    def test_wszystko_pada_po_czterech_dniach(self):
        _, d, _, _ = uruchom(Podmiana(awarie=("http",)), TERAZ + timedelta(days=4), self.kopia_stanu())
        self.assertEqual(sprawdz_schemat(d), [])
        self.assertEqual(po_kodzie(d["stopy"])["PL"]["wartosc"], 3.75)
        kody = kody_awarii(d)
        self.assertTrue({"STOPA_PL", "10Y_PL", "PASEK_SPX", "PASEK_DAX", "POGODA"} <= kody, kody)
        teksty = [o["tekst"] for o in d["ostrzezenia"]]
        self.assertLessEqual(len(teksty), 20)
        self.assertEqual(len(teksty), len(set(teksty)))
        # Przy tak dużej awarii zostaje po jednym komunikacie na rodzaj.
        self.assertTrue(any(re.match(r"BRAK: STOPY X\d+ \(ROZNE ZRODLA\), POKAZUJE OSTATNIE", t) for t in teksty), teksty)
        self.assertIn("BRAK: POGODA (OPEN-METEO)", teksty)
        self.assertNotIn("temp", d["pogoda"]["teraz"])  # stara temperatura nie udaje bieżącej
        self.assertEqual(len(d["gieldy"]), 37)  # kalendarze liczone lokalnie

    def test_pogoda_teraz_z_prognozy_gdy_open_meteo_milczy_dluzej_niz_3_godziny(self):
        # Kafel pogody znikal ("brak pogody" na tablicy), gdy Open-Meteo nie odpowiadal ponad 3 h, choc zapisana
        # prognoza godzinowa nadal zna biezaca godzine. Do 12 h: pogoda z prognozy bez ostrzezenia, do 24 h z ostrzezeniem.
        zapisane = self.pob.stan.dane["zrodla"]["openmeteo"]["wynik"]["godziny"]
        for godzin, ostrzezenie in ((5, False), (20, True)):
            teraz = TERAZ + timedelta(hours=godzin)
            _, d, wynik, _ = uruchom(Podmiana(awarie=("open-meteo",)), teraz, self.kopia_stanu())
            self.assertEqual(sprawdz_schemat(d), [], godzin)
            chwila = teraz.replace(minute=0, second=0, microsecond=0).strftime("%Y-%m-%dT%H:%M:%SZ")
            punkt = next(g for g in zapisane if g["czas_utc"] == chwila)
            self.assertEqual(d["pogoda"]["teraz"]["temp"], punkt["T"], godzin)
            self.assertIn("ikona", d["pogoda"]["teraz"])
            self.assertEqual(len(d["pogoda"]["noc"]), 14, godzin)
            self.assertEqual("POGODA" in kody_awarii(d), ostrzezenie, godzin)
            self.assertTrue(any("pogoda teraz z prognozy" in u for u in wynik.uwagi), godzin)

    def test_teraz_z_prognozy_wybor_godziny_ikony_i_braki(self):
        godziny = [{"czas_utc": "2026-12-06T12:00:00Z", "T": -1.5, "kod": 0, "chm_n": 0, "opad": 0},
                   {"czas_utc": "2026-12-06T22:00:00Z", "T": -4.0, "kod": 0},
                   {"czas_utc": "2026-12-06T23:00:00Z", "T": -4.5},  # bez kodu: nie da się dobrać ikony
                   {"czas_utc": "2026-12-07T01:00:00Z", "kod": 3}]  # bez temperatury
        utc = timezone.utc
        self.assertEqual(teraz_z_prognozy(godziny, datetime(2026, 12, 6, 12, 20, tzinfo=utc)),
                         {"temp": -1.5, "ikona": "sun", "chm_n": 0, "opad": 0})
        self.assertEqual(teraz_z_prognozy(godziny, datetime(2026, 12, 6, 22, 59, tzinfo=utc))["ikona"], "moon")
        self.assertIsNone(teraz_z_prognozy(godziny, datetime(2026, 12, 6, 23, 10, tzinfo=utc)))
        self.assertIsNone(teraz_z_prognozy(godziny, datetime(2026, 12, 7, 1, 10, tzinfo=utc)))
        self.assertIsNone(teraz_z_prognozy(godziny, datetime(2026, 12, 8, 1, 10, tzinfo=utc)))  # godziny nie ma w prognozie

    def test_pusty_start_bez_sieci_niczego_nie_zmysla(self):
        _, d, _, _ = uruchom(Podmiana(awarie=("http",)), TERAZ)
        self.assertEqual(sprawdz_schemat(d), [])
        for lista in ("stopy", "rentownosci_10y", "pasek"):
            self.assertTrue(all(e["wartosc"] is None for e in d[lista]), lista)
        self.assertEqual(d["pogoda"], {"teraz": {}, "noc": []})
        self.assertNotIn("iss_tle", d)
        self.assertNotIn("voyager1", d)

    def test_bzdury_ze_zrodla_sa_odrzucane(self):
        siec = Podmiana(zamiany={
            "bondspot": lambda t: t.replace("6.05", "60.5"),
            "^GSPC?range": lambda t: re.sub(r'("regularMarketChangePercent":)[\d.eE+-]+', r"\g<1>99", t),
            "SP500&cosd": lambda t: re.sub(r"2026-11-25,[\d.]+", "2026-11-25,9999", t),
        })
        _, d, wynik, _ = uruchom(siec, TERAZ)
        self.assertNotEqual(po_kodzie(d["rentownosci_10y"])["PL"]["wartosc"], 60.5)
        spx = po_kodzie(d["pasek"], "nazwa")["SPX"]
        self.assertIsNone(spx["wartosc"])
        self.assertIn("PASEK_SPX", kody_awarii(d))
        self.assertTrue(any("poza zakresem" in u for u in wynik.uwagi))

    def test_strona_antybotowa_to_blad_zrodla(self):
        strona = lambda t: "<!DOCTYPE html><html><noscript>verify your browser</noscript></html>"
        _, d, _, _ = uruchom(Podmiana(zamiany={"http": strona}), TERAZ)
        self.assertTrue(all(e["wartosc"] is None for e in d["stopy"]))
        self.assertEqual(sprawdz_schemat(d), [])


class ZrodlaZapasowe(unittest.TestCase):
    def test_stopa_usa_i_orbita_maja_zapas(self):
        _, d, _, _ = uruchom(Podmiana(awarie=("newyorkfed", "celestrak")), TERAZ)
        self.assertEqual(po_kodzie(d["stopy"])["US"]["zrodlo"], "fed")
        self.assertIn("iss_tle", d)
        self.assertEqual(d["ostrzezenia"], [])

    def test_milczacy_serwer_jest_pytany_raz(self):
        siec = Siec()
        wywolania = []

        def cisza(adres, **kw):
            wywolania.append(adres)
            raise requests.ReadTimeout()

        siec.sesja.get = cisza
        for sciezka in ("a", "b", "c"):
            with self.assertRaises(BladZrodla):
                siec.tekst("https://przyklad.invalid/" + sciezka)
        self.assertEqual(len(wywolania), 1)

    def test_riksbank_najwyzej_piec_zapytan_na_minute(self):
        zegar = [1000.0]
        chwile = []
        siec = Siec()
        siec.sesja.get = lambda adres, **kw: chwile.append(zegar[0]) or mock.Mock(status_code=200, content=b"[]")
        with mock.patch("pipeline.siec.time.monotonic", lambda: zegar[0]),                 mock.patch("pipeline.siec.time.sleep", lambda s: zegar.__setitem__(0, zegar[0] + s)):
            for i in range(8):
                siec.tekst(f"https://api.riksbank.se/swea/v1/Observations/{i}")
            siec.tekst("https://przyklad.invalid/inny")
        for i in range(len(chwile) - 6):
            self.assertGreater(chwile[i + 5] - chwile[i], 60)  # szóste zapytanie po ponad minucie
        self.assertEqual(chwile[8], chwile[7])  # inne serwery bez czekania

    def test_ecos_z_kluczem_nie_zdradza_klucza(self):
        class Udawana:
            def tekst(self, url, params=None, naglowki=None):
                self.adres = pelny_adres(url, params)
                return json.dumps({"StatisticSearch": {"row": [{"TIME": "20261126", "DATA_VALUE": "3.9"},
                                                               {"TIME": "20261127", "DATA_VALUE": "3.832"}]}})

        siec = Udawana()
        with mock.patch.dict(os.environ, {"ECOS_API_KEY": "tajne456"}):
            szereg = rentownosci.korea(siec, date(2026, 11, 29))
        self.assertEqual(szereg[-1], (date(2026, 11, 27), 3.832))
        self.assertIn("/817Y002/D/", siec.adres)
        self.assertNotIn("tajne456", bez_klucza(siec.adres))
        # Odmowa serwera: komunikat błędu też bez klucza.
        prawdziwa = Siec()
        prawdziwa.sesja.get = lambda adres, **kw: mock.Mock(status_code=403)
        with self.assertRaises(BladZrodla) as blad:
            prawdziwa.tekst(siec.adres)
        self.assertNotIn("tajne456", str(blad.exception))
        with self.assertRaises(BladZrodla):
            rentownosci.korea(siec, date(2026, 11, 29))  # bez klucza w ogóle nie pytamy

    def test_stopa_australii_z_arkusza_rba(self):
        class Udawana:
            def tekst(self, url, params=None, naglowki=None):
                # Układ pliku F1 z 29.11.2026: nagłówek, opisy, wiersze dzienne; ostatni bywa pusty.
                return ("F1 INTEREST RATES\r\nTitle,Cash Rate Target,Change\r\nDescription,x,y\r\n"
                        "25-Nov-2026,4.85,\r\n26-Nov-2026,4.85,\r\n27-Nov-2026,,\r\n")

        self.assertEqual(stopy.australia(Udawana(), date(2026, 11, 29))[-1], (date(2026, 11, 26), 4.85))

    def test_rentownosc_australii_z_tabeli_f2(self):
        class Udawana:
            def tekst(self, url, params=None, naglowki=None):
                # Układ pliku F2 (RBA, 3.12.2026): nagłówek z tytułami, opisy, wiersze dzienne; ostatni bywa pusty.
                lines = ["F2 CAPITAL MARKET YIELDS", "Title,Australian Government 2 year bond,Australian Government 10 year bond",
                         "Description,x,y", "24-Nov-2026,4.20,4.847", "25-Nov-2026,4.18,4.823", "26-Nov-2026,,"]
                return chr(13).join(lines[:1]) + chr(10) + (chr(13) + chr(10)).join(lines[1:])

        self.assertEqual(rentownosci.australia(Udawana(), date(2026, 11, 29))[-1], (date(2026, 11, 25), 4.823))

        class BezKolumny:
            def tekst(self, url, params=None, naglowki=None):
                return "Title,Cos innego" + chr(10) + "25-Nov-2026,1.0"

        with self.assertRaises(BladZrodla):
            rentownosci.australia(BezKolumny(), date(2026, 11, 29))

    def test_stopa_kanady_z_valet(self):
        class Udawana:
            def tekst(self, url, params=None, naglowki=None):
                self.adres = pelny_adres(url, params)
                return json.dumps({"observations": [{"d": "2026-11-30", "V39079": {"v": "2.50"}},
                                                    {"d": "2026-12-01", "V39079": {"v": "2.50"}}]})

        siec = Udawana()
        self.assertEqual(stopy.kanada(siec, date(2026, 12, 3))[-1], (date(2026, 12, 1), 2.5))
        self.assertIn("/valet/observations/V39079/json", siec.adres)

    def test_kolejnosc_zrodel_stop_wprost_z_banku_przed_bis(self):
        from pipeline import plan_zrodel as plan
        # Strefa euro: EBC przed BIS; kraje z własnym źródłem: bank przed BIS; reszta: BIS.
        self.assertEqual([o.zrodlo.nazwa for o in plan.lancuch_stopy("DE")], ["ebc_stopa", "bis"])
        for kod, bank in (("CA", "boc_stopa"), ("SE", "riksbank_stopa"), ("NO", "norges_stopa"), ("AU", "rba")):
            nazwy = [o.zrodlo.nazwa for o in plan.lancuch_stopy(kod)]
            self.assertEqual(nazwy, [bank, "bis"], kod)
        # Decyzje właściciela 3.12.2026: NBP, ČNB, Dania, SNB i Bank Anglii wprost; BIS zapasem.
        for kod, bank in (("PL", "nbp_stopa"), ("CZ", "cnb_stopa"), ("DK", "dk_stopa"), ("CH", "snb_stopa"),
                          ("GB", "boe_stopa")):
            self.assertEqual([o.zrodlo.nazwa for o in plan.lancuch_stopy(kod)], [bank, "bis"], kod)
        # Japonia (stopa wyliczana) i Izrael (warunki zabraniają publikacji) zostają przy BIS.
        for kod in ("JP", "IL"):
            self.assertEqual(plan.lancuch_stopy(kod)[0].zrodlo.nazwa, "bis", kod)
        # Źródła bezpośrednie sprawdzamy co godzinę, BIS co 6 godzin.
        self.assertEqual(plan.EBC_STOPA.co_ile_h, 1)
        self.assertEqual(plan.BIS.co_ile_h, 6)

    def test_stopy_czechy_dania_szwajcaria_wielka_brytania(self):
        dzis = date(2026, 12, 3)
        n = chr(10)

        class Czechy:
            def tekst(self, url, params=None, naglowki=None):
                return n.join(["PLATNA_OD|CNB_REPO_SAZBA_V_%", "20250509|3,50", "20260619|3,75", "20261106|4,00", ""])

        szereg = stopy.czechy(Czechy(), dzis)
        self.assertEqual(szereg[-1], (dzis, 4.0))
        self.assertIn((date(2026, 11, 6), 4.0), szereg)
        self.assertEqual(zmiana_miesieczna(szereg, False, True), 0.25)  # 3,75 -> 4,00 w ostatnich 30 dniach

        class Dania:
            def tekst(self, url, params=None, naglowki=None):
                self.adres = pelny_adres(url, params)
                return n.join(["INSTRUMENT;LAND;OPGOER;TID;INDHOLD", "x;DK;y;2026M12D01;2.1000",
                               "x;DK;y;2026M12D02;2.1000", "x;DK;y;2026M12D04;..", ""])

        siec = Dania()
        self.assertEqual(stopy.dania(siec, dzis)[-1], (date(2026, 12, 2), 2.1))
        self.assertIn("INSTRUMENT=OIBNAA", siec.adres)
        self.assertIn("2026M", siec.adres)

        class Szwajcaria:
            def tekst(self, url, params=None, naglowki=None):
                return n.join(['"CubeId";"snbgwdzid"', '"PublishingDate";"2026-11-30 10:00"', "", '"Date";"D0";"Value"',
                               '"2026-11-26";"LZ";"0"', '"2026-11-26";"SARON";"-0.04"', '"2026-11-27";"LZ";"0"',
                               '"2026-11-27";"ENG";"0.25"', ""])

        self.assertEqual(stopy.szwajcaria(Szwajcaria(), dzis), [(date(2026, 11, 26), 0.0), (date(2026, 11, 27), 0.0)])

        class Anglia:
            def tekst(self, url, params=None, naglowki=None):
                self.adres = pelny_adres(url, params)
                return n.join(["DATE,IUDBEDR", "01 Dec 2026,3.75", "02 Dec 2026,3.75", ""])

        siec = Anglia()
        self.assertEqual(stopy.wielka_brytania(siec, dzis)[-1], (date(2026, 12, 2), 3.75))
        self.assertIn("SeriesCodes=IUDBEDR", siec.adres)

    def test_zmiana_stopy_wegier_z_arkusza(self):
        _, d, _, _ = uruchom(Odtwarzanie(NAGRANIA), TERAZ)
        siec = Odtwarzanie(NAGRANIA)
        szereg = stopy.wegry(siec, date(2026, 9, 10))  # dwa tygodnie po zmianie z 26.08
        self.assertEqual(szereg[-1], (date(2026, 9, 10), 5.5))
        self.assertAlmostEqual(zmiana_miesieczna(szereg, False, True), 5.5 - szereg[-3][1])

    def test_fred_z_kluczem_uzywa_api_i_nie_zdradza_klucza(self):
        class Udawana:
            def tekst(self, url, params=None, naglowki=None):
                self.adres = pelny_adres(url, params)
                return json.dumps({"observations": [{"date": "2026-11-24", "value": "."},
                                                    {"date": "2026-11-25", "value": "7182.78"}]})

        siec = Udawana()
        with mock.patch.dict(os.environ, {"FRED_API_KEY": "tajne123"}):
            self.assertEqual(wspolne.fred(siec, "SP500", date(2026, 11, 1)), [(date(2026, 11, 25), 7182.78)])
        self.assertIn("api.stlouisfed.org", siec.adres)
        self.assertNotIn("tajne123", bez_klucza(siec.adres))

    def test_gpw_dzisiejszy_kurs_z_trybu_day(self):
        # RANGE bez dzisiejszej świecy (4.12.2026 w sesji): ostatni kurs bierzemy z trybu DAY (pole p).
        def siec_z(day):
            class Udawana:
                def tekst(self, url, params=None, naglowki=None):
                    tryb = json.loads(params["req"])[0]["mode"]
                    if tryb == "RANGE":
                        return json.dumps([{"mode": "RANGE", "data": [{"t": 1796252400, "c": 157488.11}]}])
                    return json.dumps([{"mode": "DAY", "data": day}])
            return Udawana()

        dzien = [{"t": 1796373000, "p": 158000.5}, {"t": 1796373600, "p": 158111.25}]
        punkty = rynki._gpw(siec_z(dzien), "PL9999999995", date(2026, 11, 1), date(2026, 12, 4))
        self.assertEqual(punkty[-1], (date(2026, 12, 4), 158111.25))
        self.assertEqual(punkty[-2], (date(2026, 12, 3), 157488.11))
        # Pusty DAY (np. poza sesją, brak dzisiejszej sesji): zostaje to, co dał RANGE.
        punkty = rynki._gpw(siec_z([]), "PL9999999995", date(2026, 11, 1), date(2026, 12, 4))
        self.assertEqual(punkty[-1], (date(2026, 12, 3), 157488.11))
        # DAY z wczorajszą datą nie jest dzisiejszym kursem.
        punkty = rynki._gpw(siec_z([{"t": 1796290000, "p": 1.0}]), "PL9999999995", date(2026, 11, 1), date(2026, 12, 4))
        self.assertEqual(punkty[-1], (date(2026, 12, 3), 157488.11))


class BondSpotFixing(unittest.TestCase):
    """Audyt 12.2026, A3: PL 10Y tylko z drugiego fixingu."""
    ADRES = "https://www.bondspot.pl/fixing_obligacji?date=20261127&month=11&year=2026"

    def strona(self, zamiana=None):
        tekst = (NAGRANIA / Odtwarzanie(NAGRANIA).spis[self.ADRES]["plik"]).read_text(encoding="utf-8")
        return tekst.replace(*zamiana) if zamiana else tekst

    class Strona:
        def __init__(self, strony):
            self.strony = strony  # data (YYYYMMDD) -> tekst strony

        def tekst(self, url, params=None, naglowki=None):
            return self.strony[params["date"]]

    def test_drugi_fixing_jest_przyjety(self):
        wynik = rentownosci.bondspot_dzien(self.Strona({"20261127": self.strona()}), date(2026, 11, 27))
        self.assertEqual(wynik["DS0436"], 6.05)

    def test_pierwszy_fixing_nie_jest_przyjety(self):
        pierwszy = self.strona(("FIXING DRUGI SPW, Data", "FIXING PIERWSZY SPW, Data"))
        self.assertEqual(rentownosci.bondspot_dzien(self.Strona({"20261127": pierwszy}), date(2026, 11, 27)), {})

    def test_rano_zostaje_poprzedni_dzien(self):
        # Rano w dniu 30.11 strona pokazuje pierwszy fixing dnia: PL zostaje z 27.11 (drugi fixing).
        rano = self.strona(("FIXING DRUGI SPW, Data: 2026-11-27", "FIXING PIERWSZY SPW, Data: 2026-11-30"))
        siec = self.Strona({"20261130": rano, "20261127": self.strona(), "20261030": self.strona(
            ("Data: 2026-11-27", "Data: 2026-10-30"))})
        dzien, wynik = rentownosci.ostatni_fixing(siec, date(2026, 11, 30))
        self.assertEqual(dzien, date(2026, 11, 27))
        self.assertEqual(wynik["DS0436"], 6.05)


class CofanieDaty(unittest.TestCase):
    """Audyt 12.2026, A2: kandydat starszy niż pokazywana wartość nie zastępuje jej i nie daje fałszywej nowości."""
    TERAZ = datetime(2026, 12, 4, 19, 46, tzinfo=timezone.utc)

    def wartosc(self, ostatnia, zrodla, rodzaj="10y", teraz=None, klucz="10y_NZ"):
        from pipeline.plan_zrodel import Ogniwo
        from pipeline.pobieracz import Pobieracz, Zrodlo
        from pipeline.skladanie import Wynik, _wartosc
        stan = Stan()
        stan.dane["ostatnie"][klucz] = ostatnia
        stan.dane["historia"][klucz] = [[ostatnia["data"], ostatnia["wartosc"]]]

        def zrodlo(nazwa, szereg, miesieczne):
            def pobierz(siec, dzis):
                if szereg is None:
                    raise BladZrodla("udawana awaria")
                return szereg
            return Ogniwo(Zrodlo(nazwa, nazwa.upper(), pobierz, miesieczne=miesieczne))
        lancuch = [zrodlo(n, s, m) for n, s, m in zrodla]
        pob = Pobieracz(None, stan, teraz or self.TERAZ)
        wynik = Wynik()
        return _wartosc(pob, wynik, klucz, lancuch, rodzaj), wynik, stan

    def test_nz_i_cr_4_12_oecd_bez_listopada_nie_cofa_wartosci(self):
        for kod, listopad, pazdziernik in (("NZ", 4.78, 5.01), ("CR", 6.194, 6.226)):
            ostatnia = {"wartosc": listopad, "zmiana_1m": -0.23, "data": date(2026, 11, 30), "zrodlo": "oecd_10y"}
            oecd = [(date(2026, 9, 30), 4.9), (date(2026, 10, 31), pazdziernik)]
            wpis, wynik, stan = self.wartosc(ostatnia, [("oecd_10y", oecd, True), ("fred_10y_" + kod, oecd, True)],
                                             klucz="10y_" + kod)
            self.assertEqual((wpis["wartosc"], wpis["data"]), (listopad, date(2026, 11, 30)), kod)
            self.assertNotIn("nowe_od", wpis)
            self.assertEqual(wynik.awarie, [])
            self.assertEqual(stan.dane["ostatnie"]["10y_" + kod], ostatnia)  # pamięć bez zmian

    def test_us_1_12_zapas_fred_starszy_nie_cofa_wartosci(self):
        ostatnia = {"wartosc": 4.93, "zmiana_1m": -0.02, "data": date(2026, 11, 30), "zrodlo": "ustreasury"}
        fred = [(date(2026, 11, 25), 4.9), (date(2026, 11, 27), 4.94)]
        wpis, wynik, _ = self.wartosc(ostatnia, [("ustreasury", None, False), ("fred_dgs10", fred, False)],
                                      teraz=datetime(2026, 12, 1, 21, 11, tzinfo=timezone.utc), klucz="10y_US")
        self.assertEqual((wpis["wartosc"], wpis["data"], wpis["zrodlo"]), (4.93, date(2026, 11, 30), "ustreasury"))
        self.assertNotIn("nowe_od", wpis)
        # Główne źródło padło: ostatnia wartość zostaje, ale awaria jest zgłoszona (jak przy dawnej "podmianie").
        self.assertEqual([(a[1], a[4]) for a in wynik.awarie], [("10Y_US", date(2026, 11, 30))])

    def test_nowsza_data_i_ta_sama_data_przechodza(self):
        ostatnia = {"wartosc": 4.78, "zmiana_1m": 0.0, "data": date(2026, 11, 30), "zrodlo": "oecd_10y"}
        nowsza = [(date(2026, 10, 31), 5.01), (date(2026, 12, 31), 4.7)]
        wpis, _, _ = self.wartosc(ostatnia, [("oecd_10y", nowsza, True)], teraz=datetime(2027, 1, 2, tzinfo=timezone.utc))
        self.assertEqual((wpis["wartosc"], wpis["data"]), (4.7, date(2026, 12, 31)))
        self.assertIn("nowe_od", wpis)
        ta_sama = [(date(2026, 10, 31), 5.01), (date(2026, 11, 30), 4.80)]
        wpis, _, _ = self.wartosc(ostatnia, [("oecd_10y", ta_sama, True)])
        self.assertEqual((wpis["wartosc"], wpis["data"]), (4.8, date(2026, 11, 30)))  # korekta wsteczna
        self.assertNotIn("nowe_od", wpis)


class PamiecOdmow(unittest.TestCase):
    """Audyt 12.2026, B8: po 403 i 429 źródło odpoczywa 6 godzin, po timeoucie 1 godzinę."""
    START = datetime(2026, 12, 5, 10, 0, tzinfo=timezone.utc)

    class Odp:
        def __init__(self, kod, tresc=b"ok"):
            self.status_code, self.content = kod, tresc

    def siec(self, odpowiedz):
        siec = Siec()
        siec.zapytania = []

        def get(url, headers=None, timeout=None):
            siec.zapytania.append(url)
            if isinstance(odpowiedz, Exception):
                raise odpowiedz
            return odpowiedz
        siec.sesja.get = get
        return siec

    def zrodlo(self):
        from pipeline.pobieracz import Zrodlo
        return Zrodlo("testowe", "TESTOWE", lambda siec, dzis: siec.tekst("https://a.example/x"), co_ile_h=0.1)

    def przebieg(self, stan, odpowiedz, kiedy):
        from pipeline.pobieracz import Pobieracz
        siec = self.siec(odpowiedz)
        pob = Pobieracz(siec, stan, kiedy)
        try:
            pob.wez(self.zrodlo())
        except BladZrodla:
            pass
        return len(siec.zapytania)

    def test_403_i_429_wstrzymuja_na_6_godzin(self):
        for kod in (403, 429):
            stan = Stan()
            self.assertEqual(self.przebieg(stan, self.Odp(kod), self.START), 1)
            for godziny in (0.5, 5.9):  # nadal wstrzymane: zero zapytań
                self.assertEqual(self.przebieg(stan, self.Odp(200), self.START + timedelta(hours=godziny)), 0, kod)
            self.assertEqual(self.przebieg(stan, self.Odp(200), self.START + timedelta(hours=6.1)), 1, kod)
            self.assertNotIn("testowe", stan.dane["wstrzymane"])  # sukces zdejmuje wstrzymanie

    def test_timeout_wstrzymuje_na_godzine(self):
        stan = Stan()
        self.assertEqual(self.przebieg(stan, requests.Timeout(), self.START), 1)
        self.assertEqual(self.przebieg(stan, self.Odp(200), self.START + timedelta(minutes=50)), 0)
        self.assertEqual(self.przebieg(stan, self.Odp(200), self.START + timedelta(minutes=61)), 1)

    def test_zwykly_blad_serwera_nie_wstrzymuje(self):
        stan = Stan()
        with mock.patch("time.sleep"):
            self.przebieg(stan, self.Odp(503), self.START)
            self.assertEqual(self.przebieg(stan, self.Odp(200), self.START + timedelta(minutes=10)), 1)

    def test_wstrzymanie_przetrwa_zapis_a_stary_plik_stanu_dziala(self):
        katalog = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, katalog, ignore_errors=True)
        stan = Stan(katalog)
        self.przebieg(stan, self.Odp(429), self.START)
        stan.zapisz()
        wczytany = Stan(katalog)
        self.assertEqual(self.przebieg(wczytany, self.Odp(200), self.START + timedelta(hours=1)), 0)
        # Plik sprzed zmiany (bez pola "wstrzymane") wczytuje się i działa.
        stary = json.loads((katalog / "stan.json").read_text(encoding="utf-8"))
        del stary["wstrzymane"]
        (katalog / "stan.json").write_text(json.dumps(stary), encoding="utf-8")
        bez_pola = Stan(katalog)
        self.assertEqual(bez_pola.dane["wstrzymane"], {})
        self.assertEqual(self.przebieg(bez_pola, self.Odp(200), self.START), 1)


class UszkodzonyStan(unittest.TestCase):
    """Audyt 12.2026, B3: uszkodzony stan.json nie zatrzymuje przebiegu."""

    def katalog(self):
        k = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, k, ignore_errors=True)
        return k

    def test_pusty_stan_z_ostrzezeniem_a_szczyty_wracaja_z_historii_zrodel(self):
        k = self.katalog()
        (k / "stan.json").write_text('{"wersja":1,"zrodla":{', encoding="utf-8")  # przypadek z B_przypadki_reszta.py
        kod, d, w, pob = uruchom(Podmiana(), TERAZ, k)
        self.assertEqual(kod, 0)
        self.assertTrue(pob.stan.pusty_po_uszkodzeniu)
        self.assertEqual([o["tekst"] for o in d["ostrzezenia"]], ["BRAK: PAMIEC AUTOMATU (AUTOMAT)"])
        self.assertTrue(any("uszkodzony stan.json" in u for u in w.uwagi))
        # Skutek pustego stanu dla ATH: szczyty liczą się od nowa z pełnej historii źródeł (tu nagrania).
        spx = po_kodzie(d["pasek"], "nazwa")["SPX"]
        self.assertGreaterEqual(spx["ath"], spx["wartosc"])
        # Plik został zapisany od nowa, następny przebieg jest czysty.
        _, d2, _, _ = uruchom(Podmiana(), TERAZ + timedelta(hours=1), k)
        self.assertEqual(d2["ostrzezenia"], [])

    def test_szczyt_nie_wraca_gdy_zrodlo_historii_milczy(self):
        k = self.katalog()
        (k / "stan.json").write_text("nie json", encoding="utf-8")
        _, d, _, _ = uruchom(Podmiana(awarie=("period1=0",)), TERAZ, k)
        spx = po_kodzie(d["pasek"], "nazwa")["SPX"]
        self.assertNotIn("ath", spx)  # bez pełnej historii szczytu się nie zgaduje

    def test_poprzedni_commit_galezi_dane(self):
        import subprocess
        from pipeline.stan import koduj
        k = self.katalog()

        def repo(*a):
            subprocess.run(["git", "-C", str(k), "-c", "user.name=t", "-c", "user.email=t@example.com", *a],
                           check=True, capture_output=True)
        repo("init", "-q")
        dobry = Stan()
        dobry.dane["szczyty"]["SPX"] = [7818.93, date(2026, 10, 6)]
        (k / "stan.json").write_text(json.dumps(koduj(dobry.dane)), encoding="utf-8")
        repo("add", "-A")
        repo("commit", "-q", "-m", "dobry")
        (k / "stan.json").write_text('{"wersja":1,"zrodla":{', encoding="utf-8")
        repo("add", "-A")
        repo("commit", "-q", "-m", "uszkodzony")
        stan = Stan(k)
        self.assertFalse(stan.pusty_po_uszkodzeniu)
        self.assertEqual(stan.dane["szczyty"]["SPX"], [7818.93, date(2026, 10, 6)])
        self.assertTrue(any("poprzedniego commitu" in u for u in stan.uwagi))


class ZnacznikKopii(unittest.TestCase):
    """Audyt 12.2026, B11: nieudana kopia w prywatnym repo nie jest cicha."""

    def test_znacznik_daje_ostrzezenie_a_udana_kopia_je_kasuje(self):
        from pipeline.kopia_znacznik import zapisz
        k = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, k, ignore_errors=True)
        self.assertFalse(zapisz(k, "success"))  # nic do kasowania
        self.assertTrue(zapisz(k, "failure", TERAZ))
        self.assertFalse(zapisz(k, "failure", TERAZ + timedelta(hours=1)))  # zostaje czas pierwszej awarii
        self.assertEqual(Stan(k).dane["kopia_prywatna"]["blad_od"], "2026-11-29T18:40:00Z")
        kod, d, w, _ = uruchom(Podmiana(), TERAZ, k)
        self.assertEqual(kod, 0)  # ostrzeżenie przechodzi schemat
        self.assertEqual([o["tekst"] for o in d["ostrzezenia"]], ["BRAK: KOPIA PRYWATNA (GITHUB)"])
        self.assertTrue(any("prywatnym repo" in u for u in w.uwagi))
        self.assertTrue(zapisz(k, "success"))
        _, d2, _, _ = uruchom(Podmiana(), TERAZ + timedelta(hours=1), k)
        self.assertEqual(d2["ostrzezenia"], [])

    def test_workflow_ma_czerwony_krok_po_publikacji(self):
        # Bez biblioteki YAML: sprawdzamy kluczowe linie. Samego przebiegu w Actions lokalnie nie da się uruchomić.
        tekst = (Path(__file__).resolve().parents[2] / ".github" / "workflows" / "strona.yml").read_text(encoding="utf-8")
        for fragment in ("id: kopia\n", "kopia: ${{ steps.kopia.outcome }}", "kopia_kontrola:",
                         "needs: [budowa, publikacja]", "needs.budowa.outputs.kopia == 'failure'",
                         "python -m pipeline.kopia_znacznik"):
            self.assertIn(fragment, tekst)


def mnoz_yahoo(f):
    """Przypadek z B_przypadki_pasek.py: mnoży zamknięcia i bieżącą cenę odpowiedzi Yahoo."""
    def g(t):
        d = json.loads(t)
        r = d["chart"]["result"][0]
        r["meta"]["regularMarketPrice"] *= f
        r["indicators"]["quote"][0]["close"] = [c * f if c else c for c in r["indicators"]["quote"][0]["close"]]
        return json.dumps(d)
    return g


def bis_punkt(kod, f):
    """Przypadek z B_przypadki_reszta.py: ostatni punkt kraju w odpowiedzi BIS razy f."""
    def g(t):
        wiersze = t.split("\n")
        idx = [i for i, w in enumerate(wiersze) if w.split(",")[0] == kod]
        c = wiersze[idx[-1]].split(",")
        c[2] = str(float(c[2]) * f)
        wiersze[idx[-1]] = ",".join(c)
        return "\n".join(wiersze)
    return g


class Kwarantanna(unittest.TestCase):
    """Audyt 12.2026, B1, B2, B4: odrzucamy tylko wadliwą pozycję, zostaje ostatnia dobra wartość z ostrzeżeniem."""
    # Nagrania mają adresy zależne od daty, więc oba przebiegi muszą wypaść tego samego dnia (29.11.2026 UTC).
    PRZED = TERAZ - timedelta(hours=7)
    PO = TERAZ

    @classmethod
    def setUpClass(cls):
        cls.katalog = Path(tempfile.mkdtemp())
        kod, cls.baza, _, _ = uruchom(Podmiana(), cls.PRZED, cls.katalog / "stan")
        assert kod == 0
        cls.pasek = po_kodzie(cls.baza["pasek"], "nazwa")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.katalog, ignore_errors=True)

    def przebieg(self, zamiany=None, awarie=(), teraz=None, stan=None):
        kopia = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, kopia, ignore_errors=True)
        shutil.copytree(stan or self.katalog / "stan", kopia / "stan")
        kod, d, w, pob = uruchom(Podmiana(awarie, zamiany), teraz or self.PO, kopia / "stan")
        self.assertEqual(kod, 0, "jedna wadliwa pozycja nie może zatrzymać pliku")
        self.assertFalse(sprawdz_schemat(d))
        # Test ma sens tylko, gdy zmieniona odpowiedź naprawdę trafiła do automatu (brak nagrania dałby po cichu starą).
        self.assertTrue(any("kwarantanna" in u for u in w.uwagi), w.uwagi[:5])
        return d, w, pob

    def test_zloto_x100_zostaje_ostatnia_dobra_wartosc_z_ostrzezeniem(self):
        d, w, _ = self.przebieg({"GC=F?range": mnoz_yahoo(100)})
        zloto = po_kodzie(d["pasek"], "nazwa")["ZLOTO"]
        self.assertEqual((zloto["wartosc"], zloto["data"]), (self.pasek["ZLOTO"]["wartosc"], self.pasek["ZLOTO"]["data"]))
        self.assertIn("BRAK: ZLOTO (YAHOO), POKAZUJE 27.11", [o["tekst"] for o in d["ostrzezenia"]])
        # Reszta paska bez zmian.
        self.assertEqual(po_kodzie(d["pasek"], "nazwa")["SREBRO"]["wartosc"], self.pasek["SREBRO"]["wartosc"])

    def test_kwarantanna_jest_widoczna_w_pliku(self):
        # Pozycja, odrzucona wartość i od kiedy (Diagnostyka pilota); bez kwarantanny pola w pliku nie ma.
        self.assertNotIn("kwarantanna", self.baza)
        d, _, _ = self.przebieg({"GC=F?range": mnoz_yahoo(100)})
        wpisy = d["kwarantanna"]
        self.assertEqual([w["poz"] for w in wpisy], ["ZLOTO"])
        self.assertAlmostEqual(wpisy[0]["wartosc"], self.pasek["ZLOTO"]["wartosc"] * 100, delta=self.pasek["ZLOTO"]["wartosc"])
        self.assertEqual(wpisy[0]["od_utc"], self.PO.strftime("%Y-%m-%dT%H:%M:%SZ"))
        # Kolejny przebieg z tą samą odrzuconą wartością (ten sam stan) zachowuje pierwotne "od".
        kopia = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, kopia, ignore_errors=True)
        shutil.copytree(self.katalog / "stan", kopia / "stan")
        for minuty in (0, 10):
            _, d2, _, _ = uruchom(Podmiana((), {"GC=F?range": mnoz_yahoo(100)}), self.PO + timedelta(minutes=minuty), kopia / "stan")
        self.assertEqual(d2["kwarantanna"][0]["od_utc"], wpisy[0]["od_utc"])

    def test_nazwy_pozycji_w_kwarantannie(self):
        from pipeline.skladanie import MAX_KWARANTANNA_W_PLIKU, pozycje_w_kwarantannie
        stan = Stan()
        for i, klucz in enumerate(("stopa_TR", "10y_PL", "pasek_SPX") + tuple(f"pasek_X{i}" for i in range(10))):
            stan.dane.setdefault("kwarantanna", {})[klucz] = {"od": f"2026-11-29T{i:02d}:00:00Z", "wartosc": 1.23456789}
        wpisy = pozycje_w_kwarantannie(stan)
        self.assertEqual(len(wpisy), MAX_KWARANTANNA_W_PLIKU)
        self.assertEqual([w["poz"] for w in wpisy[:3]], ["STOPA TR", "10Y PL", "SPX"])
        self.assertEqual(wpisy[0]["wartosc"], 1.2346)
        pelny = json.loads(json.dumps(self.baza))
        pelny["kwarantanna"] = wpisy
        self.assertFalse(sprawdz_schemat(pelny))
        self.assertLess(len(json.dumps(wpisy)), 1000)  # budżet pliku: do 8 pozycji po ok. 70 B

    def test_ropa_podzielona_przez_100_jest_odrzucona(self):
        d, _, _ = self.przebieg({"BZ=F?range": mnoz_yahoo(0.01)}, awarie=("DCOILBRENTEU",))
        self.assertEqual(po_kodzie(d["pasek"], "nazwa")["ROPA"]["wartosc"], self.pasek["ROPA"]["wartosc"])

    def test_spx_x100_odrzucony_zostaje_zapas_z_fred(self):
        d, _, _ = self.przebieg({"^GSPC?range": mnoz_yahoo(100)})
        spx = po_kodzie(d["pasek"], "nazwa")["SPX"]
        self.assertLess(spx["wartosc"], 2 * self.pasek["SPX"]["wartosc"])  # nie x100

    def test_btc_x100_nie_zatrzymuje_pliku(self):
        def btc(t):
            d = json.loads(t)
            d["bitcoin"]["usd"] *= 100
            return json.dumps(d)
        # Z poprzednią wartością: kwarantanna.
        d, _, _ = self.przebieg({"simple/price?ids=bitcoin": btc}, awarie=("CBBTCUSD",))
        self.assertEqual(po_kodzie(d["pasek"], "nazwa")["BTC"]["wartosc"], self.pasek["BTC"]["wartosc"])
        # Bez poprzedniej wartości (pusty stan): tylko ta pozycja odpada, plik się zapisuje (dawniej kod 2).
        kod, d, _, _ = uruchom(Podmiana(("CBBTCUSD",), {"simple/price?ids=bitcoin": btc}), self.PO)
        self.assertEqual(kod, 0)
        self.assertIsNone(po_kodzie(d["pasek"], "nazwa")["BTC"]["wartosc"])
        self.assertIn("BRAK: BTC (COINGECKO)", [o["tekst"] for o in d["ostrzezenia"]])

    def test_kurs_nbp_x10_jest_odrzucony(self):
        def nbp(t):
            d = json.loads(t)
            for r in d["rates"]:
                r["mid"] *= 10
            return json.dumps(d)
        d, _, _ = self.przebieg({"rates/A/EUR": nbp}, awarie=("EXR/D.PLN",))
        self.assertEqual(po_kodzie(d["pasek"], "nazwa")["EURPLN"]["wartosc"], self.pasek["EURPLN"]["wartosc"])

    def test_stopy_jp_x10_i_nz_x10_sa_odrzucone(self):
        bazowe = po_kodzie(self.baza["stopy"])
        for kod, f in (("JP", 10), ("NZ", 10)):
            d, _, _ = self.przebieg({"stats.bis.org": bis_punkt(kod, f)}, awarie=("snb", "boc", "norges", "rba"))
            e = po_kodzie(d["stopy"])[kod]
            self.assertEqual(e["wartosc"], bazowe[kod]["wartosc"], kod)
            self.assertIn(f"STOPA_{kod}", kody_awarii(d))

    def test_10y_us_podzielone_przez_10_jest_odrzucone(self):
        def us(t):
            wiersze = t.replace("\r", "").strip().split("\n")
            naglowek = [x.strip('"') for x in wiersze[0].split(",")]
            kolumna = naglowek.index("10 Yr")
            pierwszy = wiersze[1].split(",")
            pierwszy[kolumna] = str(float(pierwszy[kolumna].strip('"')) / 10)
            wiersze[1] = ",".join(pierwszy)
            return "\n".join(wiersze) + "\n"
        d, _, _ = self.przebieg({"daily-treasury-rates": us}, awarie=("DGS10",))
        self.assertEqual(po_kodzie(d["rentownosci_10y"])["US"]["wartosc"], po_kodzie(self.baza["rentownosci_10y"])["US"]["wartosc"])

    def test_jedna_swieca_x50_nie_ustawia_trwalego_ath(self):
        def swieca(t):
            d = json.loads(t)
            zamkniecia = d["chart"]["result"][0]["indicators"]["quote"][0]["close"]
            zamkniecia[len(zamkniecia) // 2] *= 50
            return json.dumps(d)
        k = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, k, ignore_errors=True)
        kod, d, _, _ = uruchom(Podmiana(zamiany={"^GSPC?period1": swieca}), self.PRZED, k)
        self.assertEqual(kod, 0)
        spx = po_kodzie(d["pasek"], "nazwa")["SPX"]
        self.assertEqual((spx["ath"], spx["ath_data"]), (self.pasek["SPX"]["ath"], self.pasek["SPX"]["ath_data"]))
        # Kolejny przebieg z poprawną historią (ten sam stan) nic nie zmienia.
        _, d2, _, _ = uruchom(Podmiana(), self.PO, k)
        self.assertEqual(po_kodzie(d2["pasek"], "nazwa")["SPX"]["ath"], self.pasek["SPX"]["ath"])

    def test_odstajaca_swieca_w_historii_jest_pominieta(self):
        szereg = [(date(2026, 1, 1) + timedelta(days=i), 100.0 + i) for i in range(40)]
        szereg[20] = (szereg[20][0], 5000.0)
        self.assertEqual(rynki.najwyzsza(szereg), (139.0, date(2026, 2, 9)))
        # Prawdziwy trend (ponad 3x w całym szeregu, ale nie względem sąsiadów) zostaje.
        trend = [(date(2020, 1, 1) + timedelta(days=i), 100.0 * 1.02 ** i) for i in range(400)]
        self.assertEqual(rynki.najwyzsza(trend)[1], trend[-1][0])

    def test_kwarantanna_konczy_sie_po_dobie(self):
        from pipeline.pobieracz import Pobieracz
        from pipeline.skladanie import _kontrola_skoku
        stan = Stan()
        stan.dane["ostatnie"]["pasek_BTC"] = {"wartosc": 100.0, "data": date(2026, 11, 29)}
        start = datetime(2026, 11, 29, 12, 0, tzinfo=timezone.utc)

        def probuj(godziny, wartosc):
            pob = Pobieracz(None, stan, start + timedelta(hours=godziny))
            _kontrola_skoku(pob, "pasek_BTC", "krypto", date(2026, 11, 30), wartosc)
        with self.assertRaises(BladZrodla):
            probuj(0, 10000.0)
        with self.assertRaises(BladZrodla):
            probuj(12, 10500.0)  # ta sama zmiana, jeszcze za wcześnie
        probuj(25, 10200.0)  # utrzymuje się ponad dobę: prawdziwa zmiana
        self.assertNotIn("pasek_BTC", stan.dane["kwarantanna"])
        # Wartość, która wróciła do normy, kasuje kwarantannę i zaczyna ją od nowa.
        with self.assertRaises(BladZrodla):
            probuj(30, 100000.0)
        probuj(31, 105.0)
        self.assertNotIn("pasek_BTC", stan.dane["kwarantanna"])


    def test_miesieczne_10y_prog_z_historii_serii(self):
        # 10Y LT, 7.12.2026: EBC poprawił wstecz czerwiec-październik; ostatnia dobra 2,88, nowa 4,57 z tą samą datą.
        from pipeline.pobieracz import Pobieracz
        from pipeline.skladanie import SUFIT_MIESIECZNY_PP, _kontrola_skoku, limit_miesieczny
        daty = [date(2026, m, 28) for m in range(5, 11)]
        lt = list(zip(daty, [2.88, 3.79, 3.69, 3.69, 3.69, 4.57]))
        self.assertAlmostEqual(limit_miesieczny(lt), 1.82)
        stan = Stan()
        stan.dane["ostatnie"]["10y_LT"] = {"wartosc": 2.88, "data": daty[-1]}
        stan.dane["kwarantanna"] = {"10y_LT": {"od": "2026-12-07T20:31:36Z", "wartosc": 4.57}}
        pob = Pobieracz(None, stan, datetime(2026, 12, 7, 21, 0, tzinfo=timezone.utc))
        _kontrola_skoku(pob, "10y_LT", "10y", daty[-1], 4.57, True, limit_miesieczny(lt))
        self.assertNotIn("10y_LT", stan.dane["kwarantanna"])
        # Płaska historia: zostaje zwykłe 1,5 pp, a błąd (np. 45,7 zamiast 4,57) dalej trafia do kwarantanny.
        plaska = list(zip(daty, [2.88] * 5 + [45.7]))
        self.assertEqual(limit_miesieczny(plaska), 1.5)
        with self.assertRaises(BladZrodla):
            _kontrola_skoku(pob, "10y_LT", "10y", daty[-1], 45.7, True, limit_miesieczny(plaska))
        # Najnowsza obserwacja nie podnosi własnego progu, a rozchwiana historia nie przekracza sufitu.
        self.assertEqual(limit_miesieczny(list(zip(daty, [3.0, 3.0, 3.0, 3.0, 3.0, 9.0]))), 1.5)
        self.assertEqual(limit_miesieczny(list(zip(daty, [3.0, 9.0, 3.0, 9.0, 3.0, 3.0]))), SUFIT_MIESIECZNY_PP)
        self.assertEqual(limit_miesieczny(lt[-1:]), 1.5)

    def _stopa(self, stara=36.0):
        from pipeline.pobieracz import Pobieracz
        from pipeline.skladanie import _kontrola_skoku
        stan = Stan()
        stan.dane["ostatnie"]["stopa_TR"] = {"wartosc": stara, "data": date(2026, 11, 29)}
        start = datetime(2026, 11, 30, 12, 0, tzinfo=timezone.utc)

        def probuj(minuty, wartosc, swiezy=True):
            pob = Pobieracz(None, stan, start + timedelta(minutes=minuty))
            _kontrola_skoku(pob, "stopa_TR", "stopa", date(2026, 11, 30), wartosc, swiezy)
        return stan, probuj

    def test_stopa_turcji_7_5_pp_nie_wchodzi_w_kwarantanne(self):
        # Limit 10 pp (decyzja właściciela 5.12.2026): prawdziwe decyzje Turcji (+6,5 i +7,5 pp w 2023) przechodzą od razu.
        stan, probuj = self._stopa()
        probuj(0, 43.5)
        probuj(0, 29.5)
        self.assertNotIn("stopa_TR", stan.dane.get("kwarantanna", {}))

    def test_stopa_ponad_10_pp_wychodzi_z_kwarantanny_po_3_odczytach_co_30_min(self):
        stan, probuj = self._stopa()  # Rosja 2022: +10,5 pp
        with self.assertRaises(BladZrodla):
            probuj(0, 46.5)  # odczyt 1
        self.assertEqual(stan.dane["kwarantanna"]["stopa_TR"]["od"], "2026-11-30T12:00:00Z")
        with self.assertRaises(BladZrodla):
            probuj(10, 46.5)  # za wcześnie (10 min), nie liczy się
        with self.assertRaises(BladZrodla):
            probuj(30, 46.5)  # odczyt 2
        with self.assertRaises(BladZrodla):
            probuj(45, 46.5)  # za wcześnie po odczycie 2
        probuj(60, 46.5)  # odczyt 3, 30 min po drugim: prawdziwa decyzja, dużo przed dobą
        self.assertNotIn("stopa_TR", stan.dane["kwarantanna"])

    def test_stopa_odczyt_z_pamieci_nie_liczy_sie_do_trzech(self):
        stan, probuj = self._stopa()
        with self.assertRaises(BladZrodla):
            probuj(0, 46.5)
        for minuty in (40, 80, 120):
            with self.assertRaises(BladZrodla):
                probuj(minuty, 46.5, swiezy=False)  # ta sama odpowiedź z pamięci automatu
        self.assertEqual(stan.dane["kwarantanna"]["stopa_TR"]["potw"], 1)

    def test_stopa_pojedynczy_blad_nadal_odrzucony(self):
        stan, probuj = self._stopa()
        with self.assertRaises(BladZrodla):
            probuj(0, 360.0)  # x10: błąd źródła
        with self.assertRaises(BladZrodla):
            probuj(30, 36.0 + 11.0)  # inna wartość: licznik od nowa
        self.assertEqual(stan.dane["kwarantanna"]["stopa_TR"]["potw"], 1)
        probuj(35, 36.0)  # wartość wróciła do normy: kwarantanna zdjęta
        self.assertNotIn("stopa_TR", stan.dane["kwarantanna"])

    def test_stopa_pozostaje_24h_jako_gorna_granica(self):
        stan, probuj = self._stopa()
        with self.assertRaises(BladZrodla):
            probuj(0, 50.0)
        probuj(24 * 60, 50.0, swiezy=False)
        self.assertNotIn("stopa_TR", stan.dane["kwarantanna"])


class ResetSzczytu(unittest.TestCase):
    """`python -m pipeline --reset-szczytu POZYCJA`: ATH jednej pozycji od nowa z historii, bez świec odstających."""
    PRZED = Kwarantanna.PRZED

    def setUp(self):
        self.katalog = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.katalog, ignore_errors=True)
        kod, self.baza, _, _ = uruchom(Podmiana(), self.PRZED, self.katalog / "stan")
        self.assertEqual(kod, 0)
        self.stan = self.katalog / "stan"
        self.spx = po_kodzie(self.baza["pasek"], "nazwa")["SPX"]

    def wczytaj(self):
        return Stan(self.stan).dane["szczyty"]

    def test_blednie_wysoki_szczyt_wraca_do_prawdziwego(self):
        from pipeline.reset_szczytu import uruchom as reset
        stan = Stan(self.stan)
        stan.dane["szczyty"]["SPX"] = [99999.0, date(2026, 1, 2)]  # błędny, tylko rosnący szczyt
        stan.dane["szczyty"]["NASDAQ"] = [1.0, date(2026, 1, 2)]
        stan.zapisz()
        kod, opis = reset(Podmiana(), self.PRZED, self.stan, "spx")
        self.assertEqual(kod, 0)
        self.assertIn("reset szczytu SPX: zmieniony", opis)
        self.assertNotIn("99999", opis)  # wartości nie trafiają do publicznego dziennika
        self.assertNotIn(f"{self.spx['ath']}", opis)
        wpis = json.loads((Path(self.stan) / "stan.json").read_text(encoding="utf-8"))["resety_szczytow"][-1]
        self.assertEqual((wpis["poz"], wpis["stary"][0]), ("SPX", 99999.0))
        szczyty = self.wczytaj()
        self.assertEqual((round(szczyty["SPX"][0], 4), szczyty["SPX"][1].isoformat()), (self.spx["ath"], self.spx["ath_data"]))
        self.assertEqual(szczyty["NASDAQ"], [1.0, date(2026, 1, 2)])  # inne pozycje nietknięte

    def test_swieca_odstajaca_nie_ustawia_szczytu_przy_resecie(self):
        from pipeline.reset_szczytu import uruchom as reset

        def swieca(t):
            d = json.loads(t)
            zamkniecia = d["chart"]["result"][0]["indicators"]["quote"][0]["close"]
            zamkniecia[len(zamkniecia) // 2] *= 50
            return json.dumps(d)
        kod, _ = reset(Podmiana(zamiany={"^GSPC?period1": swieca}), self.PRZED, self.stan, "SPX")
        self.assertEqual(kod, 0)
        self.assertEqual(round(self.wczytaj()["SPX"][0], 4), self.spx["ath"])

    def test_bledy_nie_zmieniaja_stanu(self):
        from pipeline.reset_szczytu import uruchom as reset
        przed = self.wczytaj()
        self.assertEqual(reset(Podmiana(), self.PRZED, self.stan, "EURUSD")[0], 1)  # waluta bez ATH
        self.assertEqual(reset(Podmiana(), self.PRZED, self.stan, "XYZ")[0], 1)
        self.assertEqual(reset(Podmiana(), self.PRZED, self.katalog / "brak", "SPX")[0], 1)
        kod, opis = reset(Podmiana(awarie=("GSPC",)), self.PRZED, self.stan, "SPX")
        self.assertEqual(kod, 1, opis)  # źródło historii nie odpowiada: nie wolno zostać bez szczytu
        self.assertEqual(self.wczytaj(), przed)

    def test_workflow_reset_szczytu_skladnia_i_bezpieczenstwo(self):
        # Przebiegu w Actions nie uruchamiano: sprawdzamy tylko, co da się sprawdzić tekstem.
        tekst = (Path(__file__).resolve().parents[2] / ".github" / "workflows" / "reset-szczytu.yml").read_text(encoding="utf-8")
        for fragment in ("workflow_dispatch:", "pozycja:", "required: true", "group: pages", "cancel-in-progress: false",
                         'POZYCJA: ${{ inputs.pozycja }}', 'python -m pipeline --reset-szczytu "$POZYCJA" --stan build/stan',
                         "grep -q \"pobierz\" tools/prywatne_repo.py", "tools/prywatne_repo.py pobierz",
                         "tools/prywatne_repo.py zapisz", "github.ref == 'refs/heads/main'"):
            self.assertIn(fragment, tekst)
        self.assertNotIn("run: python -m pipeline --reset-szczytu ${{", tekst)  # pole nigdy w tekście polecenia
        self.assertNotIn("schedule:", tekst)
        self.assertNotIn("	", tekst)

    def test_cli(self):
        import subprocess
        import sys
        wynik = subprocess.run([sys.executable, "-W", "ignore", "-m", "pipeline", "--reset-szczytu", "NIEMA",
                                "--stan", str(self.stan), "--odtworz", str(NAGRANIA)], capture_output=True, text=True,
                               cwd=Path(__file__).resolve().parents[2])
        self.assertEqual(wynik.returncode, 1)
        self.assertIn("NIE WYKONANY", wynik.stderr)


def zmien_meta_yahoo(**pola):
    def g(t):
        d = json.loads(t)
        d["chart"]["result"][0]["meta"].update(pola)
        return json.dumps(d)
    return g


class Rolowanie(unittest.TestCase):
    """Audyt 12.2026, A1 (wariant tani, M6): po rolowaniu kontraktu M i W złota, srebra i ropy są ukryte (B/D)."""
    PRZED = Kwarantanna.PRZED
    PO = Kwarantanna.PO

    @classmethod
    def setUpClass(cls):
        cls.katalog = Path(tempfile.mkdtemp())
        kod, cls.baza, _, _ = uruchom(Podmiana(), cls.PRZED, cls.katalog / "stan")
        assert kod == 0
        cls.pasek = po_kodzie(cls.baza["pasek"], "nazwa")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.katalog, ignore_errors=True)

    def przebieg(self, zamiany, teraz=None):
        kopia = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, kopia, ignore_errors=True)
        shutil.copytree(self.katalog / "stan", kopia / "stan")
        kod, d, w, pob = uruchom(Podmiana(zamiany=zamiany), teraz or self.PO, kopia / "stan")
        self.assertEqual(kod, 0)
        return po_kodzie(d["pasek"], "nazwa"), w, pob

    def test_bez_rolowania_m_i_w_sa(self):
        for nazwa in ("ZLOTO", "SREBRO", "ROPA"):
            self.assertIn("zmiana_proc_1m", self.pasek[nazwa])
            self.assertIn("zmiana_proc_1w", self.pasek[nazwa])

    def test_zmiana_nazwy_kontraktu_ukrywa_m_i_w(self):
        pasek, w, pob = self.przebieg({"GC=F?range": zmien_meta_yahoo(shortName="Gold Apr 27")})
        zloto = pasek["ZLOTO"]
        self.assertNotIn("zmiana_proc_1m", zloto)
        self.assertNotIn("zmiana_proc_1w", zloto)
        self.assertIn("zmiana_proc_1d", zloto)  # D jest liczone przez Yahoo względem tego samego kontraktu
        self.assertEqual(zloto["wartosc"], self.pasek["ZLOTO"]["wartosc"])
        self.assertTrue(any("rolowanie" in u and "Gold Feb 27 -> Gold Apr 27" in u for u in w.uwagi))
        self.assertIn("zmiana_proc_1m", pasek["SREBRO"])  # inne pozycje bez zmian
        self.assertEqual(pob.stan.dane["rolowanie"]["ZLOTO"], date(2026, 11, 27))

    def test_rozjazd_zmiany_dziennej_wykrywa_rolowanie_ropy(self):
        # Ropa nie ma nazwy kontraktu w odpowiedzi Yahoo: wykrycie po rozjeździe zmiany dziennej. Poprzednia świeca
        # musi być z poprzedniego dnia roboczego (w nagraniu przed 27.11 jest święto, więc sprawdzamy funkcję).
        from pipeline.pobieracz import Pobieracz
        from pipeline.plan_zrodel import PASEK
        from pipeline.skladanie import Wynik, _rolowanie, _rolowanie_aktywne
        ropa = next(i for i in PASEK if i.nazwa == "ROPA")

        def wykryto(d_poprzedni, d_ostatni, v_poprzedni, v_ostatni, zmiana_zrodla):
            stan = Stan()
            pob = Pobieracz(None, stan, datetime.combine(d_ostatni, datetime.min.time(), timezone.utc))
            szereg = [(d_poprzedni, v_poprzedni), (d_ostatni, v_ostatni)]
            _rolowanie(pob, Wynik(), ropa, d_ostatni, szereg, None, zmiana_zrodla, None)
            return _rolowanie_aktywne(pob, ropa)
        # Czwartek -> piątek: nasza zmiana +5,0%, Yahoo +0,9% (inny kontrakt w poprzedniej świecy): rolowanie.
        self.assertTrue(wykryto(date(2026, 11, 19), date(2026, 11, 20), 90.0, 94.5, 0.9))
        # Zgodne zmiany (zaokrąglenia): nic.
        self.assertFalse(wykryto(date(2026, 11, 19), date(2026, 11, 20), 90.0, 94.5, 5.0))
        # Piątek -> poniedziałek jest ciągły (weekend), rozjazd to rolowanie.
        self.assertTrue(wykryto(date(2026, 11, 20), date(2026, 11, 23), 90.0, 94.5, 0.9))
        # Dziura po święcie (czwartek -> piątek z pominiętym dniem): rozjazd jest zwykły, bez wykrycia.
        self.assertFalse(wykryto(date(2026, 11, 25), date(2026, 11, 27), 90.0, 94.5, 0.9))

    def test_ukrycie_trwa_tylko_kilka_dni(self):
        from pipeline.pobieracz import Pobieracz
        from pipeline.plan_zrodel import PASEK
        from pipeline.skladanie import ROLOWANIE_UKRYJ_DNI, _rolowanie_aktywne
        zloto = next(i for i in PASEK if i.nazwa == "ZLOTO")
        stan = Stan()
        stan.dane["rolowanie"] = {"ZLOTO": date(2026, 11, 27)}
        at = lambda dni: _rolowanie_aktywne(Pobieracz(None, stan, datetime(2026, 11, 27, 12, tzinfo=timezone.utc)
                                                      + timedelta(days=dni)), zloto)
        self.assertTrue(at(0))
        self.assertTrue(at(ROLOWANIE_UKRYJ_DNI - 1))
        self.assertFalse(at(ROLOWANIE_UKRYJ_DNI))


class Czesci(unittest.TestCase):
    def test_benchmark_dziesiecioletni(self):
        seria = {"DS1033": 5.69, "DS1035": 6.01, "DS0436": 6.05, "WZ1138": 4.0, "PS0731": 5.0}
        self.assertEqual(rentownosci.benchmark(seria, date(2026, 11, 27)), "DS0436")
        with self.assertRaises(BladZrodla):
            rentownosci.benchmark({"PS0731": 5.0}, date(2026, 11, 27))

    def test_zmiana_miesieczna(self):
        dzienne = [(date(2026, 10, 27), 5.0), (date(2026, 10, 29), 5.1), (date(2026, 11, 27), 5.5)]
        self.assertAlmostEqual(zmiana_miesieczna(dzienne, False), 0.5)  # sesja z 27.10, miesiąc przed 27.11
        self.assertIsNone(zmiana_miesieczna(dzienne[-1:], False))

    def test_zmiana_liczona_od_daty_wartosci_a_nie_od_dzisiaj(self):
        from pipeline.serie import miesiac_wstecz
        self.assertEqual(miesiac_wstecz(date(2026, 10, 31)), date(2026, 9, 30))  # koniec miesiąca na koniec miesiąca
        self.assertEqual(miesiac_wstecz(date(2026, 3, 31)), date(2026, 2, 28))
        self.assertEqual(miesiac_wstecz(date(2026, 3, 30)), date(2026, 2, 28))
        self.assertEqual(miesiac_wstecz(date(2026, 1, 15)), date(2025, 12, 15))
        # Opóźniona rentowność miesięczna (Austria): październik minus wrzesień, bez względu na dzisiejszą datę.
        austria = [(date(2026, 8, 31), 3.4125), (date(2026, 9, 30), 3.6867), (date(2026, 10, 31), 3.6898)]
        self.assertAlmostEqual(zmiana_miesieczna(austria, True), 3.6898 - 3.6867)
        # Brakujący wrzesień: nie wolno podać zmiany dwumiesięcznej jako 1M.
        self.assertIsNone(zmiana_miesieczna([(date(2026, 8, 31), 3.4), (date(2026, 10, 31), 3.7)], True))
        # Opóźnione dane dzienne (ostatnia sesja 25.11, dziś 3.12): odniesienie to 25.10, nie 3.11.
        opoznione = [(date(2026, 10, 23), 4.0), (date(2026, 10, 26), 4.1), (date(2026, 11, 3), 4.9), (date(2026, 11, 25), 4.8)]
        self.assertAlmostEqual(zmiana_miesieczna(opoznione, False), 4.8 - 4.0)
        # Odniesienie sprzed ponad 10 dni przed granicą (dziura w danych) jest odrzucone.
        self.assertIsNone(zmiana_miesieczna([(date(2026, 9, 1), 4.0), (date(2026, 11, 25), 4.8)], False))
        # Okno danych kończy się dzień po granicy (BondSpot): najbliższa sesja po granicy, ale nie dalej niż 3 dni.
        self.assertAlmostEqual(zmiana_miesieczna([(date(2026, 10, 28), 6.42), (date(2026, 11, 27), 6.05)], False), -0.37)
        self.assertIsNone(zmiana_miesieczna([(date(2026, 11, 5), 6.42), (date(2026, 11, 27), 6.05)], False))
        # Seria schodkowa (stopy) nie ma limitu starości odniesienia.
        self.assertAlmostEqual(zmiana_miesieczna([(date(2026, 6, 19), 3.75), (date(2026, 12, 3), 4.0)], False, True), 0.25)

    def test_moment_dotarcia_wartosci_dla_rotacji_krajow(self):
        from pipeline.plan_zrodel import Ogniwo
        from pipeline.pobieracz import Pobieracz, Zrodlo
        from pipeline.skladanie import Wynik, _json_wartosci, _wartosc
        stan = Stan()

        def uruchom_raz(teraz, szereg):
            pob = Pobieracz(None, stan, teraz)
            z = Zrodlo("test_10y", "TEST", lambda siec, dzis: szereg, co_ile_h=0)
            return _json_wartosci("XX", _wartosc(pob, Wynik(), "10y_XX", [Ogniwo(z)], "10y"))

        t1 = datetime(2026, 12, 1, 12, 0, tzinfo=timezone.utc)
        pierwsze = uruchom_raz(t1, [(date(2026, 11, 27), 4.0), (date(2026, 11, 30), 4.1)])
        self.assertNotIn("nowe_od_utc", pierwsze)  # pierwsze uruchomienie: nieznane
        t2 = t1 + timedelta(hours=1)
        nowe = uruchom_raz(t2, [(date(2026, 11, 27), 4.0), (date(2026, 11, 30), 4.1), (date(2026, 12, 1), 4.2)])
        self.assertEqual(nowe["nowe_od_utc"], "2026-12-01T13:00:00Z")
        pozniej = uruchom_raz(t2 + timedelta(hours=3), [(date(2026, 11, 27), 4.0), (date(2026, 12, 1), 4.2)])
        self.assertEqual(pozniej["nowe_od_utc"], "2026-12-01T13:00:00Z")  # ta sama data: moment dotarcia zostaje

    def test_noc_prognozy(self):
        godziny = [{"czas_utc": (datetime(2026, 11, 28) + timedelta(hours=i)).strftime("%Y-%m-%dT%H:00:00Z"),
                    "T": 0, "Td": -1, "chm_n": 0, "chm_s": 0, "chm_w": 0} for i in range(96)]
        wieczorem = noc_prognozy(godziny, datetime(2026, 11, 29, 21, 0, tzinfo=timezone.utc))
        self.assertEqual((wieczorem[0]["czas_utc"], len(wieczorem)), ("2026-11-29T17:00:00Z", 14))
        nad_ranem = noc_prognozy(godziny, datetime(2026, 11, 30, 2, 0, tzinfo=timezone.utc))
        self.assertEqual(nad_ranem[0]["czas_utc"], "2026-11-29T17:00:00Z")
        po_swicie = noc_prognozy(godziny, datetime(2026, 11, 30, 9, 0, tzinfo=timezone.utc))
        self.assertEqual(po_swicie[0]["czas_utc"], "2026-11-30T17:00:00Z")

    def test_kalendarz_swieta_przerwy_i_fazy(self):
        gieldy, fazy, bledy = kalendarz(datetime(2026, 12, 23, 20, 0, tzinfo=timezone.utc), 48)
        self.assertEqual(bledy, [])
        self.assertEqual(gieldy["PL"], [])  # Wigilia i Boże Narodzenie
        self.assertEqual(fazy, [])
        gieldy, fazy, _ = kalendarz(datetime(2026, 12, 1, 5, 0, tzinfo=timezone.utc), 48)
        self.assertEqual(gieldy["JP"][0][1], "2026-12-01T06:30:00Z")
        self.assertEqual([f["faza"] for f in fazy[:4]], ["PRZED OTW.", "NOTOWANIA", "PRZED ZAMK.", "DOGRYWKA"])
        self.assertEqual((fazy[0]["od"], fazy[3]["do"]), ("2026-12-01T07:30:00Z", "2026-12-01T16:05:00Z"))

    def test_ostatnia_zakonczona_sesja(self):
        self.assertEqual(ostatnia_sesja("XNYS", TERAZ), date(2026, 11, 27))
        # W piątek przed końcem skróconej sesji ostatnia pełna to środa (czwartek to święto).
        piatek = datetime(2026, 11, 27, 16, 0, tzinfo=timezone.utc)
        self.assertEqual(ostatnia_sesja("XNYS", piatek), date(2026, 11, 25))

    def test_duza_awaria_daje_jeden_komunikat_na_rodzaj(self):
        awarie = [("10Y", f"10Y_K{i}", f"ZRODLO {i}", f"10Y K{i}", None) for i in range(25)]
        wynik = ostrzezenia(awarie)
        self.assertEqual([o["tekst"] for o in wynik], ["BRAK: 10Y X25 (ROZNE ZRODLA)"])
        self.assertEqual(len(wynik[0]["kody"]), 25)

    def test_ostrzezenia_grupowane_i_bez_polskich_znakow(self):
        awarie = [("10Y", "10Y_FR", "EBC", "10Y FR", date(2026, 10, 31)),
                  ("10Y", "10Y_IT", "EBC", "10Y IT", None), ("ISS", "ISS", "CELESTRAK", "ISS", None)]
        wynik = ostrzezenia(awarie)
        self.assertEqual([o["tekst"] for o in wynik],
                         ["BRAK: 10Y X2 (EBC), POKAZUJE OSTATNIE", "BRAK: ISS (CELESTRAK)"])
        self.assertEqual([o["kody"] for o in wynik], [["10Y_FR", "10Y_IT"], ["ISS"]])

    def test_tle_i_ikony(self):
        linia = "1 25544U 98067A   26332.87866778  .00004847  00000+0  93977-4 0  9994"
        self.assertTrue(niebo.suma_kontrolna_ok(linia))
        self.assertFalse(niebo.suma_kontrolna_ok(linia[:-1] + "5"))
        self.assertEqual([niebo.ikona(k, d) for k, d in ((0, 1), (0, 0), (2, 1), (3, 1), (61, 1), (73, 0), (45, 1), (48, 0))],
                         ["sun", "moon", "part", "cloud", "rain", "snow", "fog", "fog"])

    def test_stan_przetrwa_zapis(self):
        with tempfile.TemporaryDirectory() as k:
            stan = Stan(k)
            for i in range(90):
                stan.zapamietaj("10y_PL", {"wartosc": i, "zmiana_1m": 0, "data": date(2026, 1, 1) + timedelta(days=i),
                                           "zrodlo": "x"})
            stan.zapisz()
            drugi = Stan(k)
            self.assertEqual(drugi.dane["ostatnie"]["10y_PL"]["data"], date(2026, 3, 31))
            self.assertLessEqual(len(drugi.dane["historia"]["10y_PL"]), 48)
            self.assertEqual(len((Path(k) / "historia" / "2026.csv").read_text(encoding="utf-8").splitlines()), 91)

    def test_zapis_pliku(self):
        tekst = na_tekst({"wersja": 2, "lista": [{"a": 1}, {"a": None}], "pusta": []})
        self.assertEqual(json.loads(tekst), {"wersja": 2, "lista": [{"a": 1}, {"a": None}], "pusta": []})


if __name__ == "__main__":
    unittest.main()
