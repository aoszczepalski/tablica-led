"""Automat heat map (pipeline/heatmapy.py) na zmyslonym swiecie: bez sieci, bez kluczy. Wszystkie liczby wymyslone."""
import json
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

from pipeline import heat, heatmapy
from pipeline.siec import BladZrodla
from pipeline.testy.swiat_heat import M7_PUSTY, TERAZ, Swiat, odpowiedz_krypto, uruchom_zmyslony, zmyslony_sklad

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
import prywatne_heat  # noqa: E402
sys.path.insert(0, str(KORZEN / "tools" / "podglad"))
import uzupelnij_isin_wig  # noqa: E402

CZAS = "%Y-%m-%dT%H:%M:%SZ"


def t_utc(tekst):
    return datetime.strptime(tekst, CZAS).replace(tzinfo=timezone.utc)


class Plik(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.katalog = Path(self.tmp.name)

    def test_cztery_plansze_w_kolejnosci_i_format_dla_rdzenia(self):
        kod, doc, uwagi, dziennik = uruchom_zmyslony(self.katalog)
        self.assertEqual((kod, uwagi), (0, []))
        self.assertEqual(doc["wersja"], 1)
        self.assertEqual([p["nazwa"] for p in doc["plansze"]], ["S&P500", "WIG", "STOXX600", "KRYPTO"])
        self.assertEqual(t_utc(doc["wygenerowano_utc"]), TERAZ)
        for p in doc["plansze"]:
            self.assertTrue(p["k"])
            for x, y, w, h, zm, alias in p["k"]:  # to samo sprawdza parseHeatBoards: poza ekranem odpada
                self.assertTrue(all(isinstance(v, int) for v in (x, y, w, h, zm)) and isinstance(alias, str))
                self.assertTrue(w >= 1 and h >= 1 and x >= 0 and y >= 14 and x + w <= 111 and y + h <= 64)
                self.assertLessEqual(len(alias), 7)
                self.assertLessEqual(abs(zm), 1000)  # zmiana w dziesiatych procenta, skala do +-10%
            kafelki = {(x, y) for x, y, *_ in p["k"]}
            self.assertEqual(len(kafelki), len(p["k"]))
        self.assertEqual(doc["plansze"][0]["dom"][:5], "TOP3 ")
        self.assertEqual(doc["plansze"][3]["dom"], "BTC 57%")
        self.assertNotIn("dom", doc["plansze"][2])

    def test_kafelki_nie_nachodza_i_pokrywaja_pole_mapy(self):
        _, doc, _, _ = uruchom_zmyslony(self.katalog)
        for p in doc["plansze"]:
            zajete = set()
            for x, y, w, h, *_ in p["k"]:
                for i in range(x, x + w):
                    for j in range(y, y + h):
                        self.assertNotIn((i, j), zajete)
                        zajete.add((i, j))
            self.assertGreater(len(zajete), 0.95 * 111 * 50)

    def test_pusty_alias_tylko_tam_gdzie_rdzen_nie_narysuje_napisu(self):
        _, doc, _, _ = uruchom_zmyslony(self.katalog)
        pusty = nie_pusty = 0
        for p in doc["plansze"]:
            if p["nazwa"] == "STOXX600":
                continue  # ta plansza jest bez podpisow w calosci
            for x, y, w, h, zm, alias in p["k"]:
                if alias == "":
                    pusty += 1
                    self.assertTrue(h - 1 < 7 or w - 1 < heat.ETYKIETA_MIN_W)
                else:
                    nie_pusty += 1
                    self.assertTrue(h - 1 >= 7 and w - 1 >= heat.ETYKIETA_MIN_W)
        self.assertTrue(pusty and nie_pusty)

    def test_rozmiar_ponizej_budzetu_i_kursy_z_realnym_czasem(self):
        _, doc, uwagi, _ = uruchom_zmyslony(self.katalog)
        tekst = (self.katalog / "heatmapy.json").read_text(encoding="utf-8")
        self.assertLess(len(tekst.encode()), heatmapy.BUDZET_B)
        sp, wig, stoxx, krypto = doc["plansze"]
        self.assertEqual(sp["kursy_utc"], "2026-12-04T21:00:00Z")
        self.assertEqual(stoxx["kursy_utc"], "2026-12-04T16:30:00Z")  # zamkniecie Xetra 17:30 CET wg kalendarza
        self.assertEqual(wig["kursy_utc"], "2026-12-04T16:00:00Z")  # zamkniecie sesji GPW wg kalendarza (archiwum i spark)
        self.assertEqual(krypto["kursy_utc"], "2026-12-04T22:30:00Z")  # najstarszy last_updated sposrod narysowanych
        for p in doc["plansze"]:
            self.assertGreater(t_utc(p["szara_od_utc"]), t_utc(p["kursy_utc"]))
        self.assertEqual(t_utc(krypto["szara_od_utc"]) - t_utc(krypto["kursy_utc"]), timedelta(hours=heatmapy.KRYPTO_SZARA_PO_H))
        # szara przed otwarciem nastepnej sesji nie nastepuje: S&P szara dopiero w poniedzialek po otwarciu USA
        self.assertGreaterEqual(t_utc(sp["szara_od_utc"]), datetime(2026, 12, 7, 14, 30, tzinfo=timezone.utc))

    def test_wig_bierze_kursy_z_archiwum_gpw_po_isin(self):
        swiat = Swiat()
        uruchom_zmyslony(self.katalog, swiat)
        wig_yahoo = [s for paczka in swiat.paczki for s in paczka if s.endswith(".WA")]
        self.assertEqual(len(wig_yahoo), 15)  # polowa pozycji (bez ISIN) z Yahoo, reszta z archiwum

    def test_dominacja_liczona_z_udzialu_grupy(self):
        _, doc, _, _ = uruchom_zmyslony(self.katalog)
        udzial = int(re.search(r"(\d+)%", doc["plansze"][0]["dom"]).group(1))
        sklad = zmyslony_sklad()["sp500"]["poz"]
        spodziewany = sum(p[2] for p in sklad[:3]) / sum(p[2] for p in sklad) * 100
        self.assertAlmostEqual(udzial, spodziewany, delta=4)  # zywe kapitalizacje odbiegaja od odniesienia o kilka procent

    def test_krypto_bez_stablecoinow_i_dominacja_z_listy_gdy_global_pada(self):
        _, doc, uwagi, _ = uruchom_zmyslony(self.katalog, Swiat(awarie=["coins/global", "/global"]))
        self.assertEqual(doc["plansze"][3]["dom"][:4], "BTC ")
        self.assertTrue(any("/global" in u for u in uwagi))
        pozycje, suma = heatmapy.parsuj_krypto(odpowiedz_krypto(), {"stabilna-moneta"})
        self.assertNotIn("STB", [p["nazwa"] for p in pozycje])
        self.assertGreater(suma, sum(p["kap_pelna"] for p in pozycje))

    def test_zmiana_poza_limitem_i_stare_pozycje_odpadaja(self):
        sklad = zmyslony_sklad()
        kursy = {"A": {"kurs": 200.0, "poprzedni": 100.0, "data": datetime(2026, 12, 4).date(), "czas": TERAZ},
                 "B": {"kurs": 101.0, "poprzedni": 100.0, "data": datetime(2026, 12, 4).date(), "czas": TERAZ},
                 "C": {"kurs": 101.0, "poprzedni": 100.0, "data": datetime(2026, 11, 20).date(), "czas": TERAZ}}
        sklad["sp500"]["poz"] = [["A", "A", 10, 100.0], ["B", "B", 10, 100.0], ["C", "C", 10, 100.0]]
        poz = heatmapy.pozycje_akcji("sp500", sklad, kursy, heatmapy.czytaj_m7(M7_PUSTY), TERAZ)
        self.assertEqual([p["nazwa"] for p in poz], ["B", "C"])  # A: +100% to blad danych (split)
        uwagi = []
        self.assertEqual([p["nazwa"] for p in heatmapy.odrzuc_stare(poz, uwagi, "X")], ["B"])
        self.assertTrue(uwagi)

    def test_m7_kapitalizacja_z_liczby_akcji(self):
        sklad = zmyslony_sklad()
        sklad["sp500"]["poz"] = [["NVDA", "NVDA", 1.0, 100.0]]
        sklad["sp500"]["dom"] = {"nazwa": "M7", "aliasy": ["NVDA"]}
        kursy = {"NVDA": {"kurs": 120.0, "poprzedni": 110.0, "data": datetime(2026, 12, 4).date(), "czas": TERAZ}}
        poz = heatmapy.pozycje_akcji("sp500", sklad, kursy, heatmapy.czytaj_m7("akcje_mln:\n  NVDA: 24000\n"), TERAZ)
        self.assertAlmostEqual(poz[0]["kap"], 24000 * 120 / 1e3)  # mld USD
        self.assertAlmostEqual(poz[0]["zmiana"], 9.1)


class Awarie(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.katalog = Path(self.tmp.name)

    def test_odmowa_yahoo_wstrzymuje_zrodlo_bez_obchodzenia_i_bez_ponawiania(self):
        swiat = Swiat(awarie=["finance/spark"], wstrzymaj_h=6)
        kod, doc, uwagi, _ = uruchom_zmyslony(self.katalog, swiat)
        self.assertEqual(kod, 0)
        # Yahoo wstrzymane w calym przebiegu: jedno zapytanie i koniec (bez petli po 60 + 30 + 40 spolkach); WIG ma tylko pol skladu
        # w archiwum GPW (za malo na plansze), wiec zostaje sama plansza krypto.
        self.assertEqual([p["nazwa"] for p in doc["plansze"]], ["KRYPTO"])
        self.assertEqual(sum(1 for u in swiat.zapytania if u.startswith(heatmapy.SPARK)), 1)
        self.assertTrue(any("wstrzymane" in u for u in uwagi))
        stan = json.loads((self.katalog / "heatmapy_stan.json").read_text(encoding="utf-8"))
        self.assertIsNone(stan["cykl"])  # cykl niezakonczony
        self.assertIn("yahoo", stan["wstrzymaj"])
        # Ponowienie za 31 minut przy dalej wstrzymanym zrodle: zero zapytan do Yahoo (ostatnie dane z data zostaja w pliku).
        zdrowy = Swiat(teraz=TERAZ + timedelta(minutes=31))
        uruchom_zmyslony(self.katalog, zdrowy, TERAZ + timedelta(minutes=31))
        self.assertEqual([u for u in zdrowy.zapytania if u.startswith(heatmapy.SPARK)], [])
        # Po 7 h wstrzymanie wygasa (6 h) i pobieranie rusza od nowa.
        pozniej = TERAZ + timedelta(hours=7)
        zdrowy = Swiat(teraz=pozniej)
        _, doc, _, _ = uruchom_zmyslony(self.katalog, zdrowy, pozniej)
        self.assertTrue([u for u in zdrowy.zapytania if u.startswith(heatmapy.SPARK)])
        self.assertEqual(len(doc["plansze"]), 4)

    def test_plansza_z_awarii_zostaje_z_poprzedniego_pliku(self):
        uruchom_zmyslony(self.katalog)
        poprzedni = json.loads((self.katalog / "heatmapy.json").read_text(encoding="utf-8"))
        nastepny = TERAZ + timedelta(days=1)  # sobota: kolejny cykl, ale sesje oczekiwane nadal z piatku
        swiat = Swiat(awarie=["coins/markets"])
        kod, doc, uwagi, _ = uruchom_zmyslony(self.katalog, swiat, nastepny)
        self.assertEqual(kod, 0)
        self.assertEqual([p["nazwa"] for p in doc["plansze"]], ["S&P500", "WIG", "STOXX600", "KRYPTO"])
        self.assertEqual(doc["plansze"][3], poprzedni["plansze"][3])  # krypto bez zmian (stare czasy, wiec szare)
        self.assertTrue(any("KRYPTO" in u for u in uwagi))

    def test_za_malo_cen_to_brak_planszy(self):
        sklad = zmyslony_sklad()
        swiat = Swiat()
        oryginal = swiat.tekst

        def bez_parzystych(url, params=None, naglowki=None):  # spark bez co drugiej spolki STOXX (jak zawieszone notowania)
            odp = oryginal(url, params, naglowki)
            if not url.startswith(heatmapy.SPARK):
                return odp
            return json.dumps({k: v for k, v in json.loads(odp).items()
                               if not (k.startswith("E") and int(re.search(r"E(\d+)", k).group(1)) % 2 == 0)})
        swiat.tekst = bez_parzystych
        kod, doc, uwagi, _ = uruchom_zmyslony(self.katalog, swiat, sklad=sklad)
        self.assertNotIn("STOXX600", [p["nazwa"] for p in doc["plansze"]])
        self.assertTrue(any("STOXX600" in u and "nie jest zapisana" in u for u in uwagi))

    def test_wszystko_pada_kod_2_i_brak_pliku(self):
        swiat = Swiat(awarie=["finance/spark", "coins"])
        kod, doc, _, _ = uruchom_zmyslony(self.katalog, swiat)
        self.assertEqual((kod, doc), (2, None))
        self.assertFalse((self.katalog / "heatmapy.json").exists())


class Cykl(unittest.TestCase):
    def test_jeden_przebieg_na_cykl_i_ponowienia(self):
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            stan, _ = heatmapy.wczytaj_stan(katalog)
            self.assertTrue(heatmapy.potrzebne(TERAZ, stan, False))
            uruchom_zmyslony(katalog)
            stan, _ = heatmapy.wczytaj_stan(katalog)
            self.assertFalse(heatmapy.potrzebne(TERAZ + timedelta(minutes=20), stan, True))
            self.assertFalse(heatmapy.potrzebne_akcje(TERAZ + timedelta(hours=5), stan, True))  # ten sam cykl (do 22:30 nastepnego dnia)
            self.assertTrue(heatmapy.potrzebne_krypto(TERAZ + timedelta(hours=5), stan, True))  # krypto co godzine
            self.assertTrue(heatmapy.potrzebne_akcje(TERAZ + timedelta(hours=24), stan, True))
            self.assertTrue(heatmapy.potrzebne(TERAZ + timedelta(minutes=40), stan, False))  # pliku nie ma (po odstepie ponowien)

    def test_cykl_zmienia_sie_o_22_30_czasu_warszawskiego(self):
        self.assertEqual(heatmapy.cykl(datetime(2026, 12, 4, 21, 29, tzinfo=timezone.utc)), "2026-12-03")
        self.assertEqual(heatmapy.cykl(datetime(2026, 12, 4, 21, 30, tzinfo=timezone.utc)), "2026-12-04")
        self.assertEqual(heatmapy.cykl(datetime(2026, 6, 4, 20, 30, tzinfo=timezone.utc)), "2026-06-04")  # lato: UTC+2

    def test_ponowienia_co_30_minut_i_limit_prob(self):
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            swiat = Swiat(awaria_paczki=lambda p: p[0].startswith("S"))  # S&P pada (bez odmowy), reszta ok: cykl niezakonczony
            teraz = TERAZ
            uruchom_zmyslony(katalog, swiat, teraz)
            stan, _ = heatmapy.wczytaj_stan(katalog)
            self.assertFalse(heatmapy.potrzebne_akcje(teraz + timedelta(minutes=10), stan, True))
            self.assertTrue(heatmapy.potrzebne_akcje(teraz + timedelta(minutes=31), stan, True))
            for n in range(1, heatmapy.MAX_PROB_NA_CYKL):
                teraz += timedelta(minutes=31)
                uruchom_zmyslony(katalog, swiat, teraz)
            stan, _ = heatmapy.wczytaj_stan(katalog)
            self.assertEqual(stan["proby"]["n"], heatmapy.MAX_PROB_NA_CYKL)
            self.assertFalse(heatmapy.potrzebne_akcje(teraz + timedelta(minutes=40), stan, True))  # wyczerpane

    def test_ponowienie_nie_pobiera_ponownie_zrobionych_plansz(self):
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            uruchom_zmyslony(katalog, Swiat(awaria_paczki=lambda p: p[0].startswith("S")))
            swiat = Swiat(teraz=TERAZ + timedelta(minutes=31))
            uruchom_zmyslony(katalog, swiat, TERAZ + timedelta(minutes=31))
            self.assertTrue(swiat.paczki and all(s.startswith("S") for paczka in swiat.paczki for s in paczka))  # tylko S&P: WIG i STOXX z poprzedniej proby
            self.assertEqual([u for u in swiat.zapytania if "coins" in u], [])  # krypto swieze (godzina jeszcze nie minela)

    def test_krypto_co_godzine_reszta_raz_na_cykl(self):
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            _, doc0, _, _ = uruchom_zmyslony(katalog)
            _, doc, _, _ = uruchom_zmyslony(katalog, Swiat(), TERAZ + timedelta(minutes=30))
            self.assertIsNone(doc)  # nic do zrobienia
            godzina = TERAZ + timedelta(minutes=56)
            swiat = Swiat(teraz=godzina)
            _, doc, _, _ = uruchom_zmyslony(katalog, swiat, godzina)
            self.assertTrue(swiat.zapytania and all("coingecko" in u for u in swiat.zapytania))  # tylko krypto
            self.assertEqual(doc["plansze"][:3], doc0["plansze"][:3])
            self.assertEqual(t_utc(doc["wygenerowano_utc"]), godzina)

    def test_krypto_szare_po_2_h_i_zolte_po_24_h(self):
        _, doc, _, _ = uruchom_zmyslony(Path(tempfile.mkdtemp()))
        k = doc["plansze"][3]
        ref = t_utc(k["kursy_utc"])
        self.assertEqual(t_utc(k["szara_od_utc"]) - ref, timedelta(hours=2))
        self.assertEqual(t_utc(k["zolta_od_utc"]) - ref, timedelta(hours=24))
        for p in doc["plansze"][:3]:  # akcje: szara od otwarcia nastepnej sesji, zolta od otwarcia drugiej
            self.assertLess(t_utc(p["kursy_utc"]), t_utc(p["szara_od_utc"]))
            self.assertLess(t_utc(p["szara_od_utc"]), t_utc(p["zolta_od_utc"]))

    def test_odstep_miedzy_zapytaniami_co_najmniej_sekunda(self):
        self.assertGreaterEqual(heatmapy.ODSTEP_YAHOO_S, 1.0)
        zegar, pauzy = [0.0], []
        ctx = heatmapy.Kontekst(Swiat(), TERAZ, heatmapy.pusty_stan(), 1.0, [])
        with mock.patch.object(heatmapy.time, "monotonic", lambda: zegar[0]), \
                mock.patch.object(heatmapy.time, "sleep", lambda s: (pauzy.append(s), zegar.__setitem__(0, zegar[0] + s))):
            ctx.odczekaj()
            zegar[0] += 0.2  # zapytanie trwalo 0,2 s
            ctx.odczekaj()
        self.assertAlmostEqual(sum(pauzy), 1.8, places=6)  # drugie zapytanie najwczesniej 1 s po poprzednim


class UkladZamrozony(unittest.TestCase):
    def rect(self, doc):
        return [[tuple(k[:4]) for k in p["k"]] for p in doc["plansze"]]

    def test_ten_sam_uklad_przez_tydzien_zmienia_sie_w_poniedzialek(self):
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            start = datetime(2026, 12, 6, 22, 40, tzinfo=timezone.utc)  # niedziela 23:40 w Warszawie: nowy tydzien
            _, pierwszy, _, _ = uruchom_zmyslony(katalog, Swiat(teraz=start, dryf=0.0), start)
            uklad0 = self.rect(pierwszy)
            for dzien in range(1, 7):  # pon.-sob. (22:40 UTC) ze zmienionymi kursami (dryf), uklad ten sam
                kiedy = start + timedelta(days=dzien)
                _, doc, _, _ = uruchom_zmyslony(katalog, Swiat(teraz=kiedy, dryf=dzien * 0.9), kiedy)
                self.assertEqual(self.rect(doc), uklad0, f"dzien {dzien}")
            self.assertNotEqual(  # czasy kursow zyja dalej: plik sie zmienia
                [p["kursy_utc"] for p in doc["plansze"][:3]], [p["kursy_utc"] for p in pierwszy["plansze"][:3]])
            # Nastepna niedziela po 22:30: nowy tydzien, uklad liczony od nowa na biezacych kapitalizacjach.
            kiedy = start + timedelta(days=7)
            _, nowy, _, _ = uruchom_zmyslony(katalog, Swiat(teraz=kiedy, dryf=6.3), kiedy)
            self.assertNotEqual(self.rect(nowy)[:3], uklad0[:3])
            # i znowu stoi przez kolejne dni
            kiedy2 = kiedy + timedelta(days=2)
            _, nast, _, _ = uruchom_zmyslony(katalog, Swiat(teraz=kiedy2, dryf=1.1), kiedy2)
            self.assertEqual(self.rect(nast), self.rect(nowy))

    def test_uklad_liczony_od_nowa_po_zmianie_skladu(self):
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            _, a, _, _ = uruchom_zmyslony(katalog)
            sklad = zmyslony_sklad(ile=(61, 30, 40))  # sklad S&P wiekszy o jedna pozycje, ten sam tydzien
            _, b, _, _ = uruchom_zmyslony(katalog, Swiat(), TERAZ + timedelta(days=1), sklad=sklad)
            self.assertNotEqual(self.rect(a)[0], self.rect(b)[0])
            self.assertEqual(len(b["plansze"][0]["k"]), 61)

    def test_tydzien_ukladu_zaczyna_sie_w_niedziele_po_22_30(self):
        self.assertEqual(heatmapy.tydzien_ukladu(datetime(2026, 12, 6, 21, 0, tzinfo=timezone.utc)), "2026-11-30")  # 22:00 Warszawa
        self.assertEqual(heatmapy.tydzien_ukladu(datetime(2026, 12, 6, 21, 30, tzinfo=timezone.utc)), "2026-12-07")  # 22:30
        self.assertEqual(heatmapy.tydzien_ukladu(datetime(2026, 12, 11, 21, 30, tzinfo=timezone.utc)), "2026-12-07")  # piatek
        self.assertEqual(heatmapy.tydzien_ukladu(datetime(2026, 12, 13, 21, 30, tzinfo=timezone.utc)), "2026-12-14")


class Sklad(unittest.TestCase):
    def test_sklad_tylko_prywatnie_brak_skladu_to_blad(self):
        self.assertFalse((KORZEN / "pipeline" / "dane_ref" / "heat_sklad.json").exists())
        ignorowane = (KORZEN / ".gitignore").read_text(encoding="utf-8")
        self.assertIn("pipeline/dane_ref/heat_sklad.json", ignorowane)
        with tempfile.TemporaryDirectory() as t:
            kod, doc, uwagi, _ = heatmapy.uruchom(Swiat(), TERAZ, Path(t), odstep_s=0.0, m7_tekst=M7_PUSTY)
            self.assertEqual((kod, doc), (2, None))
            self.assertTrue(any(heatmapy.NAZWA_SKLADU in u for u in uwagi))
            self.assertFalse((Path(t) / "heatmapy.json").exists())

    def test_stoxx_bez_napisow_reszta_z_napisami(self):
        _, doc, _, _ = uruchom_zmyslony(Path(tempfile.mkdtemp()))
        stoxx = doc["plansze"][2]
        self.assertEqual({k[5] for k in stoxx["k"]}, {""})
        for p in (doc["plansze"][0], doc["plansze"][3]):
            self.assertTrue(any(k[5] for k in p["k"]))

    def test_isin_wig_tylko_przy_zgodnym_kursie_i_podanej_nazwie(self):
        wiersze = [{"nazwa": "ALFA", "isin": "PLALFA000011", "zamkniecie": 100.0}, {"nazwa": "BETA", "isin": "PLBETA000012", "zamkniecie": 100.2},
                   {"nazwa": "GAMMA", "isin": "PLGAMMA00013", "zamkniecie": 55.0}, {"nazwa": "DELTA", "isin": "PLDELTA00014", "zamkniecie": 9.0}]
        sklad = {"wig": {"limit": 4, "poz": [["AAA", "AAA.WA", 1.0, 100.0], ["BBB", "BBB.WA", 1.0, 100.0], ["CCC", "CCC.WA", 1.0, 70.0],
                                             ["DDD", "DDD.WA", 1.0, 9.0, "PLDELTA00014"]]}}
        zmienione, otwarte = uzupelnij_isin_wig.dopasuj(sklad, wiersze, {"AAA": "ALFA", "CCC": "GAMMA"})
        self.assertEqual([z[0] for z in zmienione], ["AAA"])  # CCC: nazwa podana, ale kurs 55 to nie 70: nie zgadujemy
        self.assertEqual(sklad["wig"]["poz"][0][4], "PLALFA000011")
        self.assertEqual(len(sklad["wig"]["poz"][1]), 4)  # BBB bez nazwy: dwaj kandydaci, zostaje bez ISIN
        self.assertEqual(sorted(a for a, _ in otwarte), ["BBB", "CCC"])
        self.assertEqual(dict(otwarte)["BBB"], ["ALFA", "BETA"])

    def test_sklad_trafia_do_prywatnego_repo(self):
        self.assertIn("heat_sklad.json", prywatne_heat.PLIKI)


class Zrodla(unittest.TestCase):
    def test_parsuj_spark_zmiana_ze_swiec_a_nie_z_chartPreviousClose(self):
        # Ksztalt prawdziwej odpowiedzi (sprawdzony 6.12.2026, zmyslone liczby): swiece dzienne, chartPreviousClose sprzed okna,
        # fulldayChangePercent z innej bazy. Zmiana ma byc ta sama co z chart v8: ostatnia swieca wobec swiecy poprzedniej sesji.
        tekst = json.dumps({"AAA": {"timestamp": [1796049000, 1796135400, 1796221800], "close": [10.0, None, 12.0],
                                    "chartPreviousClose": 5.0, "fulldayChangePercent": 99.0, "symbol": "AAA"},
                            "BBB": {"timestamp": [1796049000], "close": [10.0]}, "CCC": None})
        w = heatmapy.parsuj_spark(tekst, ["AAA", "BBB", "CCC", "DDD"])
        self.assertEqual(list(w), ["AAA"])  # reszta bez danych: nie wchodzi do wyniku
        self.assertEqual((w["AAA"]["kurs"], w["AAA"]["poprzedni"]), (12.0, 10.0))
        self.assertEqual(w["AAA"]["data"], date(2026, 12, 2))
        with self.assertRaises(BladZrodla):
            heatmapy.parsuj_spark("nie json", ["AAA"])
        with self.assertRaises(BladZrodla):
            heatmapy.parsuj_spark("[1]", ["AAA"])

    def test_czas_kursu_to_zamkniecie_sesji_nie_poczatek_swiecy(self):
        with tempfile.TemporaryDirectory() as t:
            _, doc, _, _ = uruchom_zmyslony(Path(t))
        sp = doc["plansze"][0]
        self.assertEqual(sp["kursy_utc"], "2026-12-04T21:00:00Z")  # zamkniecie NYSE 4.12 (16:00 czasu nowojorskiego)
        stoxx = doc["plansze"][2]
        self.assertEqual(stoxx["kursy_utc"], "2026-12-04T16:30:00Z")  # zamkniecie Xetra 17:30 CET

    def test_paczki_do_20_symboli_i_odstep_miedzy_paczkami(self):
        swiat = Swiat()
        uruchom_zmyslony(Path(tempfile.mkdtemp()), swiat)
        self.assertEqual([len(p) for p in swiat.paczki], [20, 20, 20, 15, 20, 20])  # S&P 60, WIG 15 (reszta z archiwum), STOXX 40
        self.assertEqual(sum(1 for u in swiat.zapytania if u.startswith(heatmapy.SPARK)), 6)  # zamiast 115 zapytan chart

    def test_odmowa_401_wstrzymuje_jak_429(self):
        with tempfile.TemporaryDirectory() as t:
            swiat = Swiat(awarie=["finance/spark"], kod_odmowy=401)
            uruchom_zmyslony(Path(t), swiat)
            self.assertEqual(sum(1 for u in swiat.zapytania if u.startswith(heatmapy.SPARK)), 1)
            stan = json.loads((Path(t) / "heatmapy_stan.json").read_text(encoding="utf-8"))
            self.assertIn("yahoo", stan["wstrzymaj"])

    def test_swieto_lokalne_nie_pyta_o_symbole_zamknietej_gieldy(self):
        # 24.12.2026: NYSE handluje (skrocona sesja), Xetra i GPW zamkniete. Kafle WIG i STOXX zostaja z kursem z 23.12, bez zapytan.
        with tempfile.TemporaryDirectory() as t:
            katalog = Path(t)
            wczoraj = datetime(2026, 12, 23, 22, 40, tzinfo=timezone.utc)
            uruchom_zmyslony(katalog, Swiat(teraz=wczoraj), wczoraj)
            dzis = datetime(2026, 12, 24, 22, 40, tzinfo=timezone.utc)
            swiat = Swiat(teraz=dzis)
            _, doc, uwagi, _ = uruchom_zmyslony(katalog, swiat, dzis)
            symbole = [s for paczka in swiat.paczki for s in paczka]
            self.assertTrue(symbole and all(s.startswith("S") for s in symbole))  # tylko S&P
            self.assertEqual(len(doc["plansze"]), 4)
            self.assertEqual(doc["plansze"][2]["kursy_utc"], "2026-12-23T16:30:00Z")  # STOXX: kurs i data z ostatniej sesji
            self.assertTrue(any("bez zapytania" in u for u in uwagi))


class Prywatnosc(unittest.TestCase):
    def test_workflow_i_strona_nie_publikuja_heatmap_z_automatu(self):
        strona = (KORZEN / ".github" / "workflows" / "strona.yml").read_text(encoding="utf-8")
        self.assertNotIn("build/heatmapy", strona)
        wf = (KORZEN / ".github" / "workflows" / "heatmapy.yml").read_text(encoding="utf-8")
        self.assertNotIn("upload-pages-artifact", wf)
        self.assertNotIn("refs/heads/dane", wf)
        self.assertIn("prywatne_heat.py zapisz", wf)
        self.assertNotIn("schedule:", wf)

    def test_raport_i_ostrzezenia_bez_kursow(self):
        with tempfile.TemporaryDirectory() as t:
            _, _, uwagi, dziennik = uruchom_zmyslony(Path(t), Swiat(awarie=["coins"]))
        self.assertNotRegex(" ".join(dziennik + uwagi), r"\d+\.\d{2}\b")

    def test_przyklad_publiczny_jest_zmyslony_i_zgodny_z_automatem(self):
        plik = KORZEN / "pipeline" / "testy" / "heatmapy" / "przyklad_zmyslony.json"
        doc = json.loads(plik.read_text(encoding="utf-8"))
        self.assertTrue(doc["mock"])
        self.assertIn("zmyslone", doc["zrodlo"])
        with tempfile.TemporaryDirectory() as t:
            _, nowy, _, _ = uruchom_zmyslony(Path(t))
        self.assertEqual(doc["plansze"], nowy["plansze"])  # odswiez: python -m pipeline.testy.swiat_heat PLIK


class KopiaPrywatna(unittest.TestCase):
    def test_gałąź_heatmapy_zwykle_commity_bez_force(self):
        with tempfile.TemporaryDirectory() as t:
            cel = Path(t) / "cel.git"
            subprocess.run(["git", "init", "-q", "--bare", str(cel)], check=True)
            roboczy = Path(t) / "r"
            self.assertFalse(prywatne_heat.pobierz(str(cel), roboczy))
            (roboczy / "heatmapy_stan.json").write_text("{}\n")
            (roboczy / "heatmapy.json").write_text("{}\n")
            self.assertIn("heatmapy.json", prywatne_heat.zapisz(roboczy, str(cel)))
            self.assertEqual(prywatne_heat.zapisz(roboczy, str(cel)), [])
            drugi = Path(t) / "d"
            self.assertTrue(prywatne_heat.pobierz(str(cel), drugi))
            (drugi / "heatmapy.json").write_text('{"a":1}\n')
            prywatne_heat.zapisz(drugi, str(cel))
            n = subprocess.run(["git", "rev-list", "--count", "heatmapy"], cwd=cel, capture_output=True, text=True).stdout.strip()
            self.assertEqual(n, "2")
            with self.assertRaises(prywatne_heat.Blad):
                prywatne_heat.pobierz(str(Path(t) / "nie-ma.git"), Path(t) / "x")


if __name__ == "__main__":
    unittest.main()
