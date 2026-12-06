"""Testy automatu na ZMYSLONYCH nagraniach (fixtury wariantu B, docs/10_prywatne_repo.md, etap 3).

Nagrania w `fixtury_zmyslone/<scenariusz>/` generuje `zrob_fixtury.py`: uklad prawdziwych odpowiedzi Yahoo, FRED,
CoinGecko, GPW Benchmark i BondSpot, ale wszystkie liczby wymyslone, bez zadnego prawdziwego notowania. Pokrywaja
przypadki z N2: zla swieca, BTC x100, cofnieta data, pusta odpowiedz, zamrozona seria. Testy opisuja, jak automat
reaguje (odrzucenie, ostrzezenie, ostatnia dobra wartosc). Testy `ustalenie_...` zapisuja stan faktyczny tam, gdzie
reakcja jest slabsza, niz zakladal N2, a decyzji o zmianie nie ma (spadek zlota o 25%, Yahoo z pusta lista swiec).
Cofnieta data i zamrozona seria paska i 10Y maja od wydania 6.12.2026 testy docelowe (decyzja wlasciciela,
docs/03_dane.md, "Zamrozona seria"); wzorcem porownawczym jest zamrozenie spolek po zerowym wolumenie (PZU, SPOLKI).

Chwila odniesienia: 3.12.2026 22:30 UTC. Przebieg bazowy 7 godzin wczesniej (ten sam dzien, bo adresy zalezne od daty).
Bez sieci.
"""
import json
import shutil
import tempfile
import unittest
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

from pipeline.__main__ import sprawdz_schemat, uruchom
from pipeline import skladanie, spolki, zamrozenie
from pipeline.plan_zrodel import Ogniwo
from pipeline.pobieracz import Pobieracz, Zrodlo
from pipeline.siec import Odtwarzanie
from pipeline.stan import Stan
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


def kontrola(dane):
    """{(poz, powod): data} z pola `kontrola_serii` (Diagnostyka)."""
    return {(k["poz"], k["powod"]): k["data"] for k in dane.get("kontrola_serii", [])}


CZAS_TERAZ = TERAZ.strftime("%Y-%m-%dT%H:%M:%SZ")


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

    def przebieg(self, scenariusz, awarie=(), z_pamiecia=True, historia=None, teraz=TERAZ):
        """(dane, wynik): przebieg na fixturach scenariusza, domyslnie z pamiecia po przebiegu bazowym. `historia`:
        {klucz stanu: [(data, wartosc)]} dopisane do pamieci przed przebiegiem (pamiec sprzed kilku dni)."""
        stan = None
        if z_pamiecia:
            kopia = Path(tempfile.mkdtemp())
            self.addCleanup(shutil.rmtree, kopia, ignore_errors=True)
            shutil.copytree(self.katalog / "stan", kopia / "stan")
            stan = kopia / "stan"
            if historia:
                pamiec = Stan(stan)
                for klucz, punkty in historia.items():
                    pamiec.dane["historia"][klucz] = [list(x) for x in punkty] + pamiec.dane["historia"].get(klucz, [])
                pamiec.zapisz()
        kod, d, w, _ = uruchom(Odtwarzanie(KATALOG / scenariusz, awarie), teraz, stan)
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
        self.assertNotIn("kontrola_serii", self.baza)  # pierwszy przebieg: nic cofnietego ani zamrozonego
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

    def test_zla_swieca_biezaca_spx_odrzucony_zapas_fred_nie_cofa_daty(self):
        # Swieca Yahoo odrzucona, a zapas FRED ma date poprzedniego dnia: ochrona N5 (jak dla 10Y i stop) nie pozwala mu
        # cofnac pozycji z 3.12 na 2.12. Zostaje ostatnia dobra wartosc z awaria (zrodlo glowne nie dalo wartosci).
        d, w = self.przebieg("zla_swieca_biezaca")
        self.assertTrue(self.uwagi(w, "pasek_SPX", "skok dzienny -60.0% poza zakresem"))
        self.assertTrue(self.uwagi(w, "pasek_SPX", "fred_SP500", "starsza niż pokazywana"))
        spx = pozycje(d)["SPX"]
        for pole in ("wartosc", "data", "zrodlo"):
            self.assertEqual(spx[pole], self.pasek["SPX"][pole], pole)
        self.assertIn("PASEK_SPX", kody(d))
        self.assertNotIn(("SPX", "COFNIETA"), kontrola(d))  # cofnal sie tylko zapas, a glowne zrodlo samo zawiodlo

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
    def test_btc_x100_odrzucony_zapas_z_fred_nie_cofa_daty(self):
        d, w = self.przebieg("btc_x100")
        self.assertTrue(self.uwagi(w, "pasek_BTC", "kwarantanna: skok", "ponad limit typu krypto"))
        btc = pozycje(d)["BTC"]
        # Zapas z FRED ma date poprzedniego dnia: po kwarantannie nie cofa pozycji (N5), zostaje ostatnia dobra wartosc
        # (nie x100) z awaria, a kwarantanna jest widoczna w pliku.
        self.assertTrue(self.uwagi(w, "pasek_BTC", "fred_CBBTCUSD", "starsza niż pokazywana"))
        self.assertEqual((btc["zrodlo"], btc["wartosc"], btc["data"]),
                         (self.pasek["BTC"]["zrodlo"], self.pasek["BTC"]["wartosc"], self.pasek["BTC"]["data"]))
        self.assertIn("PASEK_BTC", kody(d))
        self.assertEqual([(k["poz"], k["wartosc"]) for k in d["kwarantanna"]], [("BTC", 100 * self.pasek["BTC"]["wartosc"])])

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
        self.assertEqual(kontrola(d)[("10Y PL", "COFNIETA")], "2026-12-02")  # wpis dla Diagnostyki

    def test_cofnieta_data_pozycji_paska_nie_zastepuje_nowszej_wartosci(self):
        # Ta sama ochrona co dla 10Y i stop (N5, audyt A2): starsza data ze zrodla nie nadpisuje nowszej wartosci. Zrodlo
        # dziala, tylko nie ma nowszej daty, wiec bez awarii na tablicy; ostrzezenie w uwagach i w polu `kontrola_serii`
        # (Diagnostyka), pozycja nie jest "opozniona".
        d, w = self.przebieg("cofnieta_data")
        for n in POZYCJE:
            nowa = pozycje(d)[n]
            for pole in ("wartosc", "data", "zrodlo"):
                self.assertEqual(nowa[pole], self.pasek[n][pole], (n, pole))
            self.assertFalse(nowa.get("opozniony"), n)
            self.assertNotIn("PASEK_" + n, kody(d), n)
            self.assertEqual(kontrola(d)[(n, "COFNIETA")], "2026-12-01", n)  # odrzucona starsza data ze zrodla
            self.assertTrue(self.uwagi(w, "pasek_" + n, "starsza niż pokazywana"), n)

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

    def test_zamrozona_seria_btc_ze_starym_znacznikiem_nie_cofa_pozycji(self):
        # Zrodlo oddaje znacznik sprzed 3 dni: starsza data nie nadpisuje nowszej wartosci (N5), zostaje wartosc z 3.12,
        # a Diagnostyka dostaje wpis o cofnietej dacie.
        d, _ = self.przebieg("zamrozona_seria")
        btc = pozycje(d)["BTC"]
        self.assertEqual((btc["data"], btc["wartosc"]), (self.pasek["BTC"]["data"], self.pasek["BTC"]["wartosc"]))
        self.assertEqual(kontrola(d)[("BTC", "COFNIETA")], "2026-11-30")
        self.assertNotIn("PASEK_BTC", kody(d))

    # ---------- zamrozona seria: pasek i 10Y (sesje rynku), waluty i krypto (godziny) ----------
    def test_stala_wartosc_przy_plynacych_datach_jest_zamrozona(self):
        # Pasek: ta sama wartosc przez 3+ sesje rynku = ostrzezenie w Diagnostyce, a na tablicy wartosc stara wg reguly
        # swiezosci: szara od zaraz (`szara_od_utc`) i z data ostatniej prawdziwej zmiany ("Z dd.mm"), nie biala.
        d, w = self.przebieg("zamrozona_seria")
        p = pozycje(d)
        for n in ("SPX", "WIG"):
            self.assertEqual((p[n]["zmiana_proc_1d"], p[n]["zmiana_proc_1w"]), (0.0, 0.0), n)  # tak mowi zrodlo
            self.assertEqual(p[n]["data"], "2026-11-17", n)  # ostatnia prawdziwa zmiana, 12 sesji temu
            self.assertTrue(p[n]["opozniony"], n)
            self.assertLessEqual(p[n]["szara_od_utc"], CZAS_TERAZ, n)
            self.assertEqual(kontrola(d)[(n, "ZAMROZONA")], "2026-11-17", n)
            self.assertTrue(self.uwagi(w, n, "seria zamrożona od"), n)
            self.assertNotIn("PASEK_" + n, kody(d), n)  # to nie awaria zrodla, tylko stara wartosc
            self.assertIsNotNone(p[n]["wartosc"], n)  # wartosc zostaje, zmienia sie tylko jej swiezosc
        # Pozycje niezamrozone: zloto (urwane daty, odrzucone jako stare) i BTC (cofnieta data, inna kontrola).
        self.assertFalse({("ZLOTO", "ZAMROZONA"), ("BTC", "ZAMROZONA")} & set(kontrola(d)))

    def test_zamrozona_seria_10y_pl_liczy_fixingi_bondspot_z_historii(self):
        # PL liczy kolejne fixingi BondSpot z historii pamieci (zrodlo oddaje tylko ostatni fixing i jeden sprzed 30 dni).
        # Fixtura: te same rentownosci w ostatnich 5 fixingach; pamiec ma trzy poprzednie dni z ta sama wartoscia.
        wartosc = pl10(self.przebieg("zamrozona_seria")[0])["wartosc"]
        historia = {"10y_PL": [(date(2026, 11, 30), wartosc), (date(2026, 12, 1), wartosc), (date(2026, 12, 2), wartosc)]}
        d, w = self.przebieg("zamrozona_seria", historia=historia)
        pl = pl10(d)
        self.assertEqual(pl["wartosc"], wartosc)
        self.assertEqual(pl["data"], "2026-11-30")  # data ostatniej prawdziwej zmiany, nie dzien ostatniego fixingu
        self.assertEqual(kontrola(d)[("10Y PL", "ZAMROZONA")], "2026-11-30")
        # Rentownosc stara od zaraz: szara i zolta (z data), nie biala.
        self.assertLessEqual(pl["zolta_od_utc"], CZAS_TERAZ)
        self.assertEqual(pl["szara_od_utc"], pl["zolta_od_utc"])
        self.assertNotIn("10Y_PL", kody(d))
        # Dwa fixingi z ta sama wartoscia (12.02 i 12.03) to jeszcze nie zamrozenie.
        d2, _ = self.przebieg("zamrozona_seria", historia={"10y_PL": [(date(2026, 12, 2), wartosc)]})
        self.assertNotIn(("10Y PL", "ZAMROZONA"), kontrola(d2))
        self.assertEqual(pl10(d2)["data"], "2026-12-03")

    def test_normalna_seria_nie_jest_zamrozona(self):
        d, _ = self.przebieg("baza", teraz=PRZED + timedelta(hours=1))
        self.assertFalse([k for k in kontrola(d) if k[1] == "ZAMROZONA" and k[0] != "BTC"])

    def test_zamrozenie_liczy_sesje_rynku_a_nie_dni_kalendarzowe(self):
        # NYSE: 26.11.2026 (Thanksgiving) bez sesji. 25.11 i 27.11 to dwie sesje mimo trzech dni kalendarzowych.
        czas = datetime(2026, 12, 1, 22, 0, tzinfo=timezone.utc)
        dwie = [(date(2026, 11, 24), 100.0), (date(2026, 11, 25), 101.0), (date(2026, 11, 27), 101.0)]
        self.assertIsNone(zamrozenie.zamrozona_wg_sesji(dwie, "XNYS", czas))
        trzy = dwie + [(date(2026, 11, 30), 101.0)]
        self.assertEqual(zamrozenie.zamrozona_wg_sesji(trzy, "XNYS", czas), date(2026, 11, 25))
        # Weekend: piatek i poniedzialek to dwie sesje, wtorek trzecia.
        pn = [(date(2026, 11, 27), 5.0), (date(2026, 11, 30), 5.0)]
        self.assertIsNone(zamrozenie.zamrozona_wg_sesji(pn, "XWAR", czas))
        self.assertEqual(zamrozenie.zamrozona_wg_sesji(pn + [(date(2026, 12, 1), 5.0)], "XWAR", czas), date(2026, 11, 27))
        # Zmiana w ostatniej sesji zeruje odcinek, a wartosc sprzed przerwy nie liczy sie do niego.
        self.assertIsNone(zamrozenie.zamrozona_wg_sesji(trzy + [(date(2026, 12, 1), 102.0)], "XNYS", czas))
        # Fixingi (PL) liczymy po punktach, takze dla dat niepolaczonych kalendarzem.
        self.assertEqual(zamrozenie.zamrozona_wg_sesji(
            [(date(2026, 12, d), 5.5) for d in (1, 2, 3)], None, czas, fixingi=True), date(2026, 12, 1))

    def test_waluty_i_krypto_progi_w_godzinach(self):
        # Wartosc, ktora automat widzi bez zmiany co najmniej PROG_GODZIN, jest zamrozona; krotszy czas nie.
        class Falszywy:
            dane = {}
        stan = Falszywy()
        t0 = datetime(2026, 12, 1, 12, 0, tzinfo=timezone.utc)
        self.assertEqual(zamrozenie.PROG_GODZIN, {"waluta": 144, "krypto_zywe": 6, "krypto_dzienne": 72})
        for rodzaj, godziny in zamrozenie.PROG_GODZIN.items():
            stan.dane = {}
            klucz = "pasek_" + rodzaj
            self.assertIsNone(zamrozenie.zamrozona_wg_godzin(stan, klucz, 1.1234, t0, rodzaj))
            przed = t0 + timedelta(hours=godziny) - timedelta(minutes=1)
            self.assertIsNone(zamrozenie.zamrozona_wg_godzin(stan, klucz, 1.1234, przed, rodzaj), rodzaj)
            self.assertEqual(zamrozenie.zamrozona_wg_godzin(stan, klucz, 1.1234, t0 + timedelta(hours=godziny), rodzaj),
                             t0.date(), rodzaj)
            # Zmiana wartosci zeruje licznik.
            self.assertIsNone(zamrozenie.zamrozona_wg_godzin(stan, klucz, 1.1235, t0 + timedelta(hours=godziny, minutes=5),
                                                             rodzaj), rodzaj)

    def test_btc_bez_zmiany_przez_godziny_w_przebiegu_jest_zamrozony(self):
        # Fixtury sa statyczne: kurs BTC z przebiegu bazowego (7 h wczesniej) jest ten sam, wiec po progu 6 h pozycja jest
        # zamrozona (szara przez `opozniony`, z data pierwszego zobaczenia kursu). Po 5 h jeszcze nie.
        d, w = self.przebieg("baza")
        btc = pozycje(d)["BTC"]
        self.assertEqual(kontrola(d)[("BTC", "ZAMROZONA")], PRZED.date().isoformat())
        self.assertTrue(btc["opozniony"])
        self.assertEqual(btc["data"], PRZED.date().isoformat())
        self.assertNotIn("szara_od_utc", btc)  # krypto: o szarosci decyduje rdzen po `opozniony` (bez giełdy)
        d5, _ = self.przebieg("baza", teraz=PRZED + timedelta(hours=5))
        self.assertNotIn(("BTC", "ZAMROZONA"), kontrola(d5))
        self.assertFalse(pozycje(d5)["BTC"].get("opozniony"))

    def test_stopy_bankow_centralnych_sa_wylaczone_z_kontroli_zamrozenia(self):
        # Ta sama stala wartosc w dlugim szeregu: stopa (rzadko sie zmienia) nie daje ostrzezenia ani starej wartosci,
        # rentownosc 10Y z tych samych punktow tak.
        class Falszywy:
            def __init__(self):
                self.stan = Stan(None)
                self.teraz = TERAZ
                self.dziennik = {}
        szereg = [(date(2026, 11, 17) + timedelta(days=k), 4.25) for k in range(17) if (k % 7) not in (5, 6)]
        zrodlo = Zrodlo("probne", "PROBNE", lambda siec, dzis: szereg)
        pob = Falszywy()
        pob.wez = lambda z: szereg
        wynik = skladanie.Wynik()
        skladanie._wartosc(pob, wynik, "stopa_DE", [Ogniwo(zrodlo)], "stopa")
        self.assertEqual((wynik.kontrola, wynik.zamrozone), ({}, {}))
        skladanie._wartosc(pob, wynik, "10y_DE", [Ogniwo(zrodlo)], "10y")
        self.assertEqual(set(wynik.kontrola), {("10Y DE", "ZAMROZONA")})
        self.assertEqual(wynik.zamrozone["10y_DE"], date(2026, 11, 17))

    # ---------- wzorzec porownawczy: zamrozenie spolek (SPOLKI), PZU ----------
    def test_wzorzec_pzu_zerowy_wolumen_to_zamrozenie_w_spolkach(self):
        # PZU (zmyslone liczby): w SPOLKI seria jest zamrozona, gdy ostatnie ZAMROZENIE_SESJI (2) swiece maja wolumen 0
        # (sygnal mocny: bez obrotu kurs nie powstaje). Pasek i 10Y nie maja wolumenu, wiec patrza na te sama wartosc przez
        # 3 sesje (sygnal slabszy, stad wyzszy prog). Oba mechanizmy maja ten sam skutek: wartosc stara z data ostatniej
        # prawdziwej zmiany.
        aktywne = [("2026-11-30", 50.0, 50.0, 1200.0), ("2026-12-01", 50.4, 50.4, 900.0)]
        zero = [("2026-12-02", 50.4, 50.4, 0.0), ("2026-12-03", 50.4, 50.4, 0.0)]
        czyste, zamrozona, od, ile = spolki.czysc_zamrozone(aktywne + zero)
        self.assertEqual((czyste, zamrozona, od, ile), (aktywne, True, "2026-12-02", 2))
        # Pojedyncze zero (zawieszenie) nie wyzwala reguly.
        self.assertFalse(spolki.czysc_zamrozone(aktywne + zero[:1])[1])
        # Ta sama cena bez wolumenu: pasek wymaga 3 sesji (12.01, 12.02, 12.03) i data wskazuje 12.01 (ostatnia zmiana 50.4).
        punkty = [(date.fromisoformat(b[0]), b[1]) for b in aktywne + zero]
        czas = datetime(2026, 12, 3, 22, 0, tzinfo=timezone.utc)
        self.assertEqual(zamrozenie.zamrozona_wg_sesji(punkty, "XWAR", czas), date(2026, 12, 1))
        self.assertIsNone(zamrozenie.zamrozona_wg_sesji(punkty[:-1], "XWAR", czas))  # dwie sesje: jeszcze nie

    def test_10y_prog_cztery_fixingi_indeksy_trzy(self):
        czas = datetime(2026, 12, 3, 22, 0, tzinfo=timezone.utc)
        trzy = [(date(2026, 11, 30), 5.0), (date(2026, 12, 1), 5.0), (date(2026, 12, 2), 5.0)]
        cztery = [(date(2026, 11, 27), 5.0)] + trzy
        # 10Y PL liczy fixingi BondSpot: 3 jeszcze nie, 4 tak (decyzja wlasciciela 6.12.2026); indeksy zostaja na 3 sesjach
        self.assertIsNone(zamrozenie.zamrozona_wg_sesji(trzy, None, czas, fixingi=True, prog=zamrozenie.ZAMROZENIE_SESJI_10Y))
        self.assertEqual(zamrozenie.zamrozona_wg_sesji(cztery, None, czas, fixingi=True, prog=zamrozenie.ZAMROZENIE_SESJI_10Y), date(2026, 11, 27))
        self.assertEqual(zamrozenie.ZAMROZENIE_SESJI, 3)
        self.assertEqual(zamrozenie.ZAMROZENIE_SESJI_10Y, 4)

if __name__ == "__main__":
    unittest.main()
