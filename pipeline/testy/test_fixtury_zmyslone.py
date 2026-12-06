"""Testy automatu na ZMYSLONYCH nagraniach (fixtury wariantu B, docs/10_prywatne_repo.md, etap 3).

Nagrania w `fixtury_zmyslone/<scenariusz>/` generuje `zrob_fixtury.py`: uklad prawdziwych odpowiedzi Yahoo, FRED,
CoinGecko, GPW Benchmark i BondSpot, ale wszystkie liczby wymyslone, bez zadnego prawdziwego notowania. Pokrywaja
przypadki z N2: zla swieca, BTC x100, cofnieta data, pusta odpowiedz, zamrozona seria. Testy opisuja, jak automat
reaguje TERAZ (odrzucenie, ostrzezenie, ostatnia dobra wartosc); gdzie reakcja jest slabsza, niz zakladal N2, test
nosi nazwe `ustalenie_...` i zapisuje stan faktyczny (nie zmienia logiki).

Chwila odniesienia: 3.12.2026 22:30 UTC. Przebieg bazowy 7 godzin wczesniej (ten sam dzien, bo adresy zalezne od daty).
Bez sieci.
"""
import json
import shutil
import tempfile
import unittest
from datetime import timedelta
from pathlib import Path

from pipeline.__main__ import sprawdz_schemat, uruchom
from pipeline.siec import Odtwarzanie
from pipeline.testy.zrob_fixtury import KATALOG, SCENARIUSZE, TERAZ, generuj
from pipeline.zrodla import rynki

PRZED = TERAZ - timedelta(hours=7)
POZYCJE = ("SPX", "ZLOTO", "WIG", "BTC")


def pozycje(dane):
    return {p["nazwa"]: p for p in dane["pasek"]}


def kody(dane):
    return {k for o in dane["ostrzezenia"] for k in o["kody"]}


def pl10(dane):
    return next(e for e in dane["rentownosci_10y"] if e["kod"] == "PL")


class Fixtury(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.katalog = Path(tempfile.mkdtemp())
        kod, cls.baza, _, _ = uruchom(Odtwarzanie(KATALOG / "baza"), PRZED, cls.katalog / "stan")
        assert kod == 0
        cls.pasek = pozycje(cls.baza)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.katalog, ignore_errors=True)

    def przebieg(self, scenariusz, awarie=(), z_pamiecia=True):
        """(dane, wynik): przebieg na fixturach scenariusza, domyslnie z pamiecia po przebiegu bazowym."""
        stan = None
        if z_pamiecia:
            kopia = Path(tempfile.mkdtemp())
            self.addCleanup(shutil.rmtree, kopia, ignore_errors=True)
            shutil.copytree(self.katalog / "stan", kopia / "stan")
            stan = kopia / "stan"
        kod, d, w, _ = uruchom(Odtwarzanie(KATALOG / scenariusz, awarie), TERAZ, stan)
        self.assertEqual(kod, 0, "plik ma przejsc schemat mimo wadliwej odpowiedzi jednego zrodla")
        self.assertEqual(sprawdz_schemat(d), [])
        return d, w

    def uwagi(self, wynik, *fragmenty):
        return [u for u in wynik.uwagi if all(f in u for f in fragmenty)]

    # ---------- oznaczenie i odtwarzalnosc ----------
    def test_wszystkie_nagrania_sa_oznaczone_jako_zmyslone(self):
        self.assertEqual(sorted(p.name for p in KATALOG.iterdir()), sorted(SCENARIUSZE))
        for sc in SCENARIUSZE:
            spis = json.loads((KATALOG / sc / "spis.json").read_text(encoding="utf-8"))
            for adres, wpis in spis.items():
                self.assertIs(wpis.get("zmyslone"), True, (sc, adres))
                tresc = (KATALOG / sc / wpis["plik"]).read_text(encoding="utf-8")
                if "fredgraph.csv" in adres or not tresc.strip():
                    continue  # CSV i pusty tekst nie maja miejsca na pole: oznaczenie tylko we wpisie spisu
                self.assertIn("zmyslone" if tresc.lstrip().startswith(("{", "[")) else "ZMYSLONE", tresc, (sc, adres))

    def test_generator_jest_deterministyczny_i_odtwarza_fixtury_bajt_w_bajt(self):
        cel = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, cel, ignore_errors=True)
        generuj(cel)
        pliki = sorted(p.relative_to(cel).as_posix() for p in cel.rglob("*") if p.is_file())
        zapisane = sorted(p.relative_to(KATALOG).as_posix() for p in KATALOG.rglob("*") if p.is_file())
        self.assertEqual(pliki, zapisane)
        for p in pliki:
            self.assertEqual((cel / p).read_bytes(), (KATALOG / p).read_bytes(), p)

    # ---------- baza ----------
    def test_baza_komplet_pozycji_i_zrodla(self):
        self.assertEqual({n: (p["zrodlo"], p["data"]) for n, p in self.pasek.items() if n in POZYCJE}, {
            "SPX": ("yahoo_^GSPC", "2026-12-03"), "ZLOTO": ("yahoo_GC=F", "2026-12-03"),
            "WIG": ("gpw", "2026-12-03"), "BTC": ("coingecko", "2026-12-03")})
        for n in POZYCJE:
            self.assertTrue({"zmiana_proc_1m", "zmiana_proc_1w", "ath"} <= set(self.pasek[n]), n)
            self.assertLessEqual(self.pasek[n]["wartosc"], self.pasek[n]["ath"])
        self.assertEqual((pl10(self.baza)["zrodlo"], pl10(self.baza)["data"]), ("bondspot", "2026-12-03"))
        self.assertNotIn("kwarantanna", self.baza)
        self.assertFalse({"PASEK_SPX", "PASEK_ZLOTO", "PASEK_WIG", "PASEK_BTC", "10Y_PL"} & kody(self.baza))

    # ---------- zla swieca ----------
    def test_zla_swieca_w_historii_nie_ustawia_ath(self):
        d, _ = self.przebieg("zla_swieca_ath", z_pamiecia=False)  # ATH liczy sie z pelnej historii, wiec pusty stan
        kod, czyste, _, _ = uruchom(Odtwarzanie(KATALOG / "baza"), TERAZ, None)
        spx, wzor = pozycje(d)["SPX"], pozycje(czyste)["SPX"]
        self.assertEqual((spx["ath"], spx["ath_data"]), (wzor["ath"], wzor["ath_data"]))
        # Surowa najwyzsza swieca bylaby ok. 50 razy wyzsza: odfiltrowala ja bez_odstajacych (prog 3x mediana sasiadow).
        surowa = json.loads((KATALOG / "zla_swieca_ath" / self.plik_spisu("zla_swieca_ath", "^GSPC?period1"))
                            .read_text(encoding="utf-8"))["chart"]["result"][0]["indicators"]["quote"][0]["close"]
        self.assertGreater(max(surowa), 10 * spx["ath"])
        self.assertEqual(rynki.najwyzsza([(i, v) for i, v in enumerate(surowa)])[0], spx["ath"])

    def plik_spisu(self, sc, fragment):
        spis = json.loads((KATALOG / sc / "spis.json").read_text(encoding="utf-8"))
        return next(w["plik"] for a, w in spis.items() if fragment in a)

    def test_zla_swieca_biezaca_spx_odrzucony_zapas_z_fred(self):
        d, w = self.przebieg("zla_swieca_biezaca")
        self.assertTrue(self.uwagi(w, "pasek_SPX", "skok dzienny -60.0% poza zakresem"))
        spx = pozycje(d)["SPX"]
        self.assertEqual(spx["zrodlo"], "fred_SP500")  # zapas, a nie wadliwa swieca Yahoo
        self.assertLess(abs(spx["wartosc"] / self.pasek["SPX"]["wartosc"] - 1), 0.05)

    def test_ustalenie_zapas_fred_cofa_date_pozycji_paska(self):
        # USTALENIE: zapas FRED ma date poprzedniego dnia, a pasek (inaczej niz rentownosci, `_wartosc`) nie porownuje
        # daty z tym, co juz pokazuje. Pozycja cofa sie z 3.12 na 2.12 bez ostrzezenia w pliku.
        d, _ = self.przebieg("zla_swieca_biezaca")
        self.assertEqual((self.pasek["SPX"]["data"], pozycje(d)["SPX"]["data"]), ("2026-12-03", "2026-12-02"))
        self.assertNotIn("PASEK_SPX", kody(d))

    def test_zla_swieca_biezaca_bez_zapasu_zostaje_ostatnia_dobra_wartosc(self):
        d, _ = self.przebieg("zla_swieca_biezaca", awarie=("fredgraph.csv?id=SP500",))
        spx = pozycje(d)["SPX"]
        self.assertEqual((spx["wartosc"], spx["data"], spx["zrodlo"]),
                         (self.pasek["SPX"]["wartosc"], self.pasek["SPX"]["data"], "yahoo_^GSPC"))
        self.assertIn("PASEK_SPX", kody(d))

    def test_zla_swieca_biezaca_zero_na_wig_jest_odrzucone(self):
        d, w = self.przebieg("zla_swieca_biezaca")
        self.assertTrue(self.uwagi(w, "pasek_WIG", "poza zakresem: 0.0"))
        wig = pozycje(d)["WIG"]
        self.assertEqual((wig["wartosc"], wig["data"]), (self.pasek["WIG"]["wartosc"], self.pasek["WIG"]["data"]))
        self.assertIn("PASEK_WIG", kody(d))

    def test_ustalenie_spadek_zlota_o_25_proc_przechodzi_limit_kontraktu(self):
        # USTALENIE: limit kontraktu to 30% (LIMITY_SKOKU), a limit dzienny 15% dotyczy tylko indeksow. Spadek -25% w
        # dzien trafia na tablice razem z ATH liczonym od nowego poziomu (bez ostrzezenia, bez kwarantanny).
        d, _ = self.przebieg("zla_swieca_biezaca")
        zloto = pozycje(d)["ZLOTO"]
        self.assertEqual((zloto["zmiana_proc_1d"], zloto["zrodlo"]), (-25.0, "yahoo_GC=F"))
        self.assertLess(zloto["wartosc"], 0.8 * self.pasek["ZLOTO"]["wartosc"])
        self.assertNotIn("PASEK_ZLOTO", kody(d))
        self.assertNotIn("kwarantanna", d)

    # ---------- BTC x100 ----------
    def test_btc_x100_odrzucony_zostaje_zapas_z_fred_bez_x100(self):
        d, w = self.przebieg("btc_x100")
        self.assertTrue(self.uwagi(w, "pasek_BTC", "kwarantanna: skok", "ponad limit typu krypto"))
        btc = pozycje(d)["BTC"]
        self.assertEqual(btc["zrodlo"], "fred_CBBTCUSD")
        self.assertLess(btc["wartosc"], 2 * self.pasek["BTC"]["wartosc"])
        # Zapas z FRED ma date poprzedniego dnia (jak wyzej: pasek nie pilnuje cofniecia daty).
        self.assertEqual(btc["data"], "2026-12-02")

    def test_btc_x100_bez_zapasu_zostaje_ostatnia_dobra_wartosc_i_widac_kwarantanne(self):
        d, _ = self.przebieg("btc_x100", awarie=("CBBTCUSD",))
        btc = pozycje(d)["BTC"]
        self.assertEqual((btc["wartosc"], btc["data"]), (self.pasek["BTC"]["wartosc"], self.pasek["BTC"]["data"]))
        self.assertIn("PASEK_BTC", kody(d))
        self.assertEqual([(k["poz"], k["wartosc"]) for k in d["kwarantanna"]], [("BTC", 100 * self.pasek["BTC"]["wartosc"])])

    def test_btc_x100_bez_poprzedniej_wartosci_odpada_tylko_ta_pozycja(self):
        kod, d, _, _ = uruchom(Odtwarzanie(KATALOG / "btc_x100", ("CBBTCUSD",)), TERAZ, None)
        self.assertEqual(kod, 0)
        self.assertEqual(sprawdz_schemat(d), [])
        # Bez ostatniej dobrej wartosci kwarantanna sie nie wlacza (brak punktu odniesienia), ale schemat pliku ma
        # gorny limit zmiany procentowej (zmiana_proc_1m max 1000): pozycja x100 odpada dopiero na kontroli schematu,
        # czyli ratuje ja tu przypadek, nie kontrola wartosci.
        self.assertIsNone(pozycje(d)["BTC"]["wartosc"])
        self.assertIn("PASEK_BTC", kody(d))

    # ---------- cofnieta data ----------
    def test_cofnieta_data_rentownosc_pl_zostaje_przy_nowszej_wartosci(self):
        d, w = self.przebieg("cofnieta_data")
        pl = pl10(d)
        self.assertEqual((pl["wartosc"], pl["data"]), (pl10(self.baza)["wartosc"], "2026-12-03"))
        self.assertTrue(self.uwagi(w, "10y_PL", "starsza niż pokazywana"))
        self.assertNotIn("10Y_PL", kody(d))  # zrodlo dziala, tylko nie ma nowszej daty: bez awarii
        self.assertNotIn("nowe_od_utc", pl)  # i bez falszywej nowosci w rotacji

    def test_ustalenie_cofnieta_data_pozycji_paska_zastepuje_nowsza_wartosc(self):
        # USTALENIE: dla paska nie ma ochrony z `_wartosc` (A2): starsza data ze zrodla zastepuje nowsza. Pozycja dostaje
        # tylko flage "opozniony" (data przed ostatnia sesja), bez ostrzezenia w pliku i bez zachowania nowszej liczby.
        d, _ = self.przebieg("cofnieta_data")
        for n in POZYCJE:
            nowa = pozycje(d)[n]
            self.assertEqual(nowa["data"], "2026-12-01", n)
            if n != "BTC":  # kurs BTC z CoinGecko jest biezacy niezaleznie od znacznika czasu
                self.assertNotEqual(nowa["wartosc"], self.pasek[n]["wartosc"], n)
            self.assertTrue(nowa.get("opozniony"), n)
            self.assertNotIn("PASEK_" + n, kody(d), n)

    # ---------- pusta odpowiedz ----------
    def test_pusta_odpowiedz_zostaje_ostatnia_dobra_wartosc_z_ostrzezeniem(self):
        d, w = self.przebieg("pusta_odpowiedz")
        p = pozycje(d)
        for n in ("ZLOTO", "WIG", "BTC"):
            self.assertEqual((p[n]["wartosc"], p[n]["data"]), (self.pasek[n]["wartosc"], self.pasek[n]["data"]), n)
            self.assertIn("PASEK_" + n, kody(d), n)
        self.assertEqual(pl10(d)["wartosc"], pl10(self.baza)["wartosc"])
        self.assertIn("10Y_PL", kody(d))
        self.assertTrue(self.uwagi(w, "pasek_ZLOTO", "Yahoo: zła odpowiedź"))
        self.assertTrue(self.uwagi(w, "pasek_WIG", "pusty szereg"))
        self.assertTrue(self.uwagi(w, "pasek_BTC", "CoinGecko: zła odpowiedź"))
        self.assertTrue(self.uwagi(w, "pasek_BTC", "fred_CBBTCUSD", "pusty szereg"))
        self.assertTrue(self.uwagi(w, "10y_PL", "to nie jest strona fixingu"))

    def test_pusta_odpowiedz_bez_pamieci_niczego_nie_zmysla(self):
        kod, d, _, _ = uruchom(Odtwarzanie(KATALOG / "pusta_odpowiedz"), TERAZ, None)
        self.assertEqual(kod, 0)
        self.assertEqual(sprawdz_schemat(d), [])
        p = pozycje(d)
        for n in ("ZLOTO", "WIG", "BTC"):
            self.assertIsNone(p[n]["wartosc"], n)
        self.assertIsNone(pl10(d)["wartosc"])

    def test_ustalenie_yahoo_bez_swiec_ale_z_cena_w_meta_daje_pozycje_bez_zmian_m_i_w(self):
        # USTALENIE: pusta lista swiec z poprawnym `meta` (cena i znacznik czasu) nie jest bledem zrodla, bo kurs biezacy
        # z meta zastepuje swiece dnia. Pozycja istnieje, ale bez zmiany 1M i 1W (brak szeregu).
        d, _ = self.przebieg("pusta_odpowiedz")
        spx = pozycje(d)["SPX"]
        self.assertEqual((spx["wartosc"], spx["zrodlo"]), (self.pasek["SPX"]["wartosc"], "yahoo_^GSPC"))
        self.assertNotIn("zmiana_proc_1m", spx)
        self.assertNotIn("zmiana_proc_1w", spx)

    # ---------- zamrozona seria ----------
    def test_zamrozona_seria_ze_starymi_datami_jest_odrzucona(self):
        d, w = self.przebieg("zamrozona_seria")
        self.assertTrue(self.uwagi(w, "pasek_ZLOTO", "dane za stare: 2026-11-20"))
        zloto = pozycje(d)["ZLOTO"]
        self.assertEqual((zloto["wartosc"], zloto["data"]), (self.pasek["ZLOTO"]["wartosc"], self.pasek["ZLOTO"]["data"]))
        self.assertIn("PASEK_ZLOTO", kody(d))

    def test_zamrozona_seria_btc_ze_starym_znacznikiem_dostaje_flage_opoznienia(self):
        d, _ = self.przebieg("zamrozona_seria")
        btc = pozycje(d)["BTC"]
        self.assertEqual(btc["data"], "2026-11-30")
        self.assertTrue(btc.get("opozniony"))
        self.assertNotIn("PASEK_BTC", kody(d))  # 3 dni to jeszcze nie awaria (limit 10 dni), tylko szary kolor

    def test_ustalenie_stala_wartosc_przy_plynacych_datach_nie_jest_wykrywana(self):
        # USTALENIE: pasek i rentownosci nie wykrywaja zamrozonej serii o biezacych datach (jak robi to SPOLKI przez zerowy
        # wolumen, pipeline/spolki.py). Dwanascie sesji tej samej ceny to wartosc biezaca ze zmiana 0, bez ostrzezenia.
        d, w = self.przebieg("zamrozona_seria")
        p = pozycje(d)
        for n in ("SPX", "WIG"):
            self.assertEqual((p[n]["zmiana_proc_1d"], p[n]["zmiana_proc_1w"], p[n]["data"]), (0.0, 0.0, "2026-12-03"), n)
            self.assertNotIn("PASEK_" + n, kody(d), n)
            self.assertFalse(p[n].get("opozniony"), n)
        self.assertEqual(pl10(d)["data"], "2026-12-03")
        self.assertNotIn("10Y_PL", kody(d))
        self.assertFalse(self.uwagi(w, "pasek_SPX"))


if __name__ == "__main__":
    unittest.main()
