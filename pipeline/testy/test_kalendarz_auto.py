"""Testy automatu kalendarza (pipeline/kalendarz_auto.py, kalendarz_zrodla.py) na fixturach w kalendarz_fixtury/.
Bez sieci. Liczby w fixturach sa wymyslone (tylko do testow)."""
import json
import os
import tempfile
import unittest
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from unittest import mock

from pipeline import kalendarz as kal
from pipeline import kalendarz_auto as auto
from pipeline import kalendarz_zrodla as zr
from pipeline import okna_otwarcia
from pipeline.pobieracz import Pobieracz
from pipeline.siec import BladZrodla, bez_klucza, pelny_adres
from pipeline.stan import Stan

FIX = Path(__file__).resolve().parent / "kalendarz_fixtury"
KORZEN = Path(__file__).resolve().parents[2]
KLUCZ = "tajnyklucztestowy123"


def f(nazwa):
    return (FIX / nazwa).read_text(encoding="utf-8")


def t(tekst):
    return datetime.strptime(tekst, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def fred_json(punkty):
    return json.dumps({"observations": [{"date": d, "value": str(v)} for d, v in punkty.items()]})


class SiecFix:
    """Odpowiada z fixtur: lista (fragment adresu bez klucza, tekst | wyjatek | funkcja adresu)."""

    def __init__(self, *trasy):
        self.trasy = list(trasy)
        self.zapytania = []

    def tekst(self, url, params=None, naglowki=None):
        adres = bez_klucza(pelny_adres(url, params))
        self.zapytania.append(adres)
        for fragment, odp in self.trasy:
            if fragment in adres:
                if isinstance(odp, Exception):
                    raise odp
                return odp(adres) if callable(odp) else odp
        raise BladZrodla("brak trasy: " + adres.split("?")[0])


class Wynik:
    def __init__(self):
        self.uwagi = []


def poz(id_, data, godzina, strefa, **extra):
    p = {"id": id_, "data": data, "godzina": godzina, "strefa": strefa, "godzina_status": "potwierdzona", "waznosc": 3,
         "kraj": "US", "etykieta": "NFP", "rodzaj": "dane"}
    p.update(extra)
    return p


def tekst_yaml(*pozycje):
    def w(v):
        if v is None:
            return "null"
        if isinstance(v, bool):
            return "true" if v else "false"
        if isinstance(v, int):
            return str(v)
        return '"' + str(v).replace("\\", "\\\\").replace('"', '\\"') + '"'
    linie = ["wersja: 1", "zdarzenia:"]
    for p in pozycje:
        linie.append("  - {" + ", ".join(f"{k}: {w(v)}" for k, v in p.items()) + "}")
    return "\n".join(linie) + "\n"


class Przebieg:
    """Jeden przebieg automatu kalendarza na katalogu tymczasowym; stan mozna przekazac do kolejnego przebiegu."""

    def __init__(self, test, pozycje, siec, teraz, stan=None, klucz=KLUCZ, wymus=False, yaml_tekst=None):
        self.katalog = Path(tempfile.mkdtemp())
        test.addCleanup(lambda: __import__("shutil").rmtree(self.katalog, ignore_errors=True))
        self.plik = self.katalog / "terminy.yaml"
        if yaml_tekst is not False:
            self.plik.write_text(yaml_tekst or tekst_yaml(*pozycje), encoding="utf-8")
        self.stan = stan or Stan()
        self.siec, self.teraz = siec, t(teraz)
        env = {"FRED_API_KEY": klucz} if klucz else {}
        with mock.patch.dict(os.environ, env, clear=False):
            if not klucz:
                os.environ.pop("FRED_API_KEY", None)
            self.pob = Pobieracz(siec, self.stan, self.teraz)
            self.wynik = Wynik()
            self.dane = auto.uruchom(self.pob, self.wynik, self.katalog, wymus, self.plik)
        self.uwagi = self.wynik.uwagi

    def zdarzenie(self, id_):
        return next(z for z in self.dane["zdarzenia"] if z["id"] == id_)

    def plik_json(self):
        return self.katalog / "kalendarz.json"


NFP = poz("nfp", "2026-12-04", "08:30", "America/New_York", wartosc="fred:PAYEMS:roznica:K")


def siec_nfp():
    return SiecFix(("series_id=PAYEMS", f("fred_payems.json")))


class Parsery(unittest.TestCase):
    def test_ical_bea_zlozone_linie_i_znaki_ucieczki(self):
        z = zr.czytaj_ical(f("ical_bea.ics"))
        self.assertEqual(len(z), 3)  # zdarzenie z zepsutym czasem pominiete
        self.assertEqual(z[0]["utc"], "2026-12-23T13:30:00Z")
        self.assertEqual(z[0]["opis"], "GDP (Third Estimate), Industries, Corporate Profits, State GDP, and State Personal Income, 3rd Quarter 2026")

    def test_ical_bls_strefa_tzid_i_sama_data(self):
        z = zr.czytaj_ical(f("ical_bls.ics"))
        # 8:30 w Nowym Jorku: 13.03.2026 USA juz na czasie letnim (EDT), Europa jeszcze nie: 12:30Z, w Warszawie 13:30 (5 h).
        self.assertEqual(z[0]["utc"], "2026-03-13T12:30:00Z")
        self.assertEqual(z[1]["utc"], "2026-12-04T13:30:00Z")  # zima: 6 h
        self.assertEqual((z[2]["utc"], z[2]["dzien"]), (None, "2026-12-10"))

    def test_ical_uszkodzony(self):
        for zly in ("<html>Access Denied</html>", "BEGIN:VCALENDAR\nBEGIN:VEVENT\nSUMMARY:x\nDTSTART:zle\nEND:VEVENT\nEND:VCALENDAR\n"):
            with self.assertRaises(BladZrodla):
                zr.czytaj_ical(zly)

    def test_fred_obserwacje_i_czas(self):
        self.assertEqual(zr.fred_obserwacje(f("fred_payems.json"), "M")["2026-11"], 158260.0)
        self.assertNotIn("2026-12", zr.fred_obserwacje(f("fred_payems.json"), "M"))  # "." to brak wartosci
        self.assertEqual(zr.fred_obserwacje(fred_json({"2026-07-01": 2.5}), "Q"), {"2026-Q3": 2.5})
        self.assertEqual(zr.fred_aktualizacja(f("fred_series.json")), "2026-12-23T14:51:03Z")
        for zly in ("nie json", "{}", '{"observations": [{"date": "x", "value": "1"}]}'):
            with self.assertRaises(BladZrodla):
                zr.fred_obserwacje(zly, "M")

    def test_eurostat_jsonstat(self):
        s = zr.eurostat_jsonstat(f("eurostat_hicp.json"))
        self.assertEqual(s["punkty"]["2026-11"], 2.4)
        self.assertEqual(s["aktualizacja"], "2026-12-01T10:00:00Z")  # 11:00 CET = 10:00Z
        self.assertEqual(zr.eurostat_jsonstat(f("eurostat_pkb.json"))["punkty"]["2026-Q3"], 0.4)
        for zly in ("<html>", '{"error":[{"status":400}]}', '{"class":"dataset","id":["geo","time"],"size":[2,1],"value":{}}'):
            with self.assertRaises(BladZrodla):
                zr.eurostat_jsonstat(zly)

    def test_ons(self):
        s = zr.ons_szereg(f("ons_cpi.json"))
        self.assertEqual(s["punkty"]["2026-11"], 3.4)
        self.assertEqual(zr.ons_szereg(f("ons_pkb.json"))["punkty"]["2026-Q2"], 0.5)
        with self.assertRaises(BladZrodla):
            zr.ons_szereg('{"description": {}}')

    def test_gus_bdl_roczne(self):
        self.assertEqual(zr.bdl_szereg(f("gus_bdl.json"))["punkty"], {"2025": 103.0})
        with self.assertRaises(BladZrodla):
            zr.bdl_szereg('{"results": [{"values": [{"val": 1}]}]}')


class Obliczenia(unittest.TestCase):
    def test_okresy_i_formaty(self):
        self.assertEqual(auto.okres_docelowy(date(2026, 12, 4), "M"), "2026-11")
        self.assertEqual(auto.okres_docelowy(date(2027, 1, 6), "M"), "2026-12")
        self.assertEqual(auto.okres_docelowy(date(2026, 12, 23), "Q"), "2026-Q3")
        self.assertEqual(auto.okres_docelowy(date(2027, 2, 15), "Q"), "2026-Q4")
        self.assertEqual([auto.formatuj(x, "pct") for x in (0.31, -0.04, 12.5)], ["+0.3%", "0.0%", "+12.5%"])
        self.assertEqual((auto.formatuj(100, "K"), auto.formatuj(-61.4, "K"), auto.formatuj(3.5, "st")), ("+100K", "-61K", "3.50"))
        self.assertIsNone(auto.formatuj(12345678, "K"))  # ponad 7 znakow: B/D zamiast przyciecia
        with self.assertRaises(ValueError):
            auto.parsuj_spec("fred:X:nieznany:K")


class Fred(unittest.TestCase):
    def test_pozycja_bez_wyn_przed_publikacja(self):
        # 4.12 08:30 w Nowym Jorku = 13:30Z. O 13:00Z szereg ma juz listopad, ale WYN nie moze sie pokazac.
        p = Przebieg(self, [NFP], siec_nfp(), "2026-12-04T13:00:00Z")
        z = p.zdarzenie("nfp")
        self.assertEqual(z["pop"], "+60K")
        self.assertNotIn("wyn", z)

    def test_wyn_po_publikacji(self):
        p = Przebieg(self, [NFP], siec_nfp(), "2026-12-04T13:40:00Z")
        z = p.zdarzenie("nfp")
        self.assertEqual((z["pop"], z["wyn"]), ("+60K", "+100K"))

    def test_wyn_czeka_na_dane_zrodla(self):
        # Po terminie, ale zrodlo jeszcze nie ma listopada: brak WYN, bez bledu.
        bez_listopada = fred_json({"2026-09-01": 158100, "2026-10-01": 158160})
        p = Przebieg(self, [NFP], SiecFix(("series_id=PAYEMS", bez_listopada)), "2026-12-04T13:40:00Z")
        self.assertNotIn("wyn", p.zdarzenie("nfp"))
        self.assertEqual(p.uwagi, [])

    def test_pop_zamrozony_przed_publikacja(self):
        stan = Stan()
        Przebieg(self, [NFP], siec_nfp(), "2026-12-04T12:00:00Z", stan=stan)
        # Po publikacji pazdziernik skorygowano (+80K zamiast +60K): POP zostaje taki, jaki widzielismy przed publikacja.
        po = fred_json({"2026-08-01": 158000, "2026-09-01": 158100, "2026-10-01": 158180, "2026-11-01": 158280})
        p = Przebieg(self, [NFP], SiecFix(("series_id=PAYEMS", po)), "2026-12-04T13:45:00Z", stan=stan)
        z = p.zdarzenie("nfp")
        self.assertEqual((z["pop"], z["wyn"]), ("+60K", "+100K"))

    def test_brak_klucza_fred_to_bd_i_ostrzezenie(self):
        siec = siec_nfp()
        p = Przebieg(self, [NFP, poz("zwykla", "2026-12-08", None, "Asia/Tokyo", kraj="JP", godzina_status="brak")], siec,
                     "2026-12-05T10:00:00Z", klucz="")
        z = p.zdarzenie("nfp")
        self.assertNotIn("pop", z)
        self.assertNotIn("wyn", z)
        self.assertEqual(siec.zapytania, [])  # bez klucza FRED nie pytamy
        self.assertTrue(any("brak FRED_API_KEY" in u for u in p.uwagi))
        self.assertTrue(p.plik_json().exists())  # plik powstaje mimo braku klucza

    def test_klucz_nie_trafia_do_pliku_ani_uwag(self):
        p = Przebieg(self, [NFP], SiecFix(("series_id=PAYEMS", BladZrodla("HTTP 500: " + bez_klucza(
            "https://api.stlouisfed.org/fred/series/observations?api_key=" + KLUCZ)))), "2026-12-04T13:40:00Z")
        self.assertNotIn(KLUCZ, p.plik_json().read_text(encoding="utf-8") + "".join(p.uwagi) + json.dumps(p.stan.dane))

    def test_uszkodzona_odpowiedz_daje_bd_i_uwage(self):
        p = Przebieg(self, [NFP], SiecFix(("series_id=PAYEMS", "<html>awaria</html>")), "2026-12-04T13:40:00Z")
        z = p.zdarzenie("nfp")
        self.assertNotIn("wyn", z)
        self.assertNotIn("pop", z)
        self.assertTrue(any("FRED" in u for u in p.uwagi))
        self.assertTrue(p.plik_json().exists())

    def test_stara_odpowiedz_z_pamieci_ma_limit_wieku(self):
        stan = Stan()
        Przebieg(self, [NFP], siec_nfp(), "2026-12-03T10:00:00Z", stan=stan)
        awaria = SiecFix(("series_id=PAYEMS", BladZrodla("HTTP 503")))
        # Odpowiedz sprzed 3 h (limit wyrozumialosci 9 h): POP jeszcze z niej.
        p = Przebieg(self, [NFP], awaria, "2026-12-03T13:00:00Z", stan=stan, wymus=True)
        self.assertEqual(p.zdarzenie("nfp")["pop"], "+60K")
        # Sprzed doby: za stara, B/D.
        stan2 = Stan()
        Przebieg(self, [NFP], siec_nfp(), "2026-12-02T10:00:00Z", stan=stan2)
        p2 = Przebieg(self, [NFP], awaria, "2026-12-03T13:00:00Z", stan=stan2, wymus=True)
        self.assertNotIn("pop", p2.zdarzenie("nfp"))

    def test_stala_pop_z_yaml_wygrywa(self):
        p = Przebieg(self, [dict(NFP, pop="B/D*")], siec_nfp(), "2026-12-04T13:40:00Z")
        z = p.zdarzenie("nfp")
        self.assertEqual((z["pop"], z["wyn"]), ("B/D*", "+100K"))

    def test_rewizja_pkb_po_aktualizacji_zrodla(self):
        pkb = poz("pkb", "2026-12-23", "08:30", "America/New_York", etykieta="PKB", wartosc="fred:A191RL1Q225SBEA:rewizja:pctb:Q")
        stare = fred_json({"2026-04-01": 2.0, "2026-07-01": 2.5})
        nowe = fred_json({"2026-04-01": 2.0, "2026-07-01": 3.1})
        stan = Stan()
        przed = Przebieg(self, [pkb], SiecFix(("fred/series/observations", stare), ("fred/series?", f("fred_series.json"))),
                         "2026-12-23T12:00:00Z", stan=stan)
        self.assertEqual(przed.zdarzenie("pkb")["pop"], "2.5%")
        self.assertNotIn("wyn", przed.zdarzenie("pkb"))
        # Po terminie (13:30Z) zrodlo ma last_updated 14:51Z: publikacja jest widoczna.
        po = Przebieg(self, [pkb], SiecFix(("fred/series/observations", nowe), ("fred/series?", f("fred_series.json"))),
                      "2026-12-23T15:00:00Z", stan=stan)
        self.assertEqual((po.zdarzenie("pkb")["pop"], po.zdarzenie("pkb")["wyn"]), ("2.5%", "3.1%"))
        # Zrodlo zaktualizowane przed terminem (stary last_updated): to jeszcze poprzedni odczyt, WYN nie moze sie pokazac.
        wczesniej = f("fred_series.json").replace("2026-12-23 08:51:03-06", "2026-11-25 08:51:03-06")
        stary = Przebieg(self, [pkb], SiecFix(("fred/series/observations", stare), ("fred/series?", wczesniej)),
                         "2026-12-23T13:40:00Z", stan=Stan())
        self.assertNotIn("wyn", stary.zdarzenie("pkb"))


def stan_ze_stopa(kod, wartosc, dzien, zrodlo, stan=None, historia=None):
    """Stan automatu z jedna stopa tablicy (to, co `skladanie.stopy` zapisuje w stan["ostatnie"] przed kalendarzem)."""
    stan = stan or Stan()
    stan.dane["ostatnie"]["stopa_" + kod] = {"wartosc": wartosc, "zmiana_1m": 0, "data": date.fromisoformat(dzien), "zrodlo": zrodlo}
    if historia is not None:
        stan.dane["historia"]["stopa_" + kod] = [[date.fromisoformat(d), v] for d, v in historia]
    return stan


EBC = poz("ebc", "2026-12-17", "14:15", "Europe/Berlin", kraj="EZ", etykieta="EBC", rodzaj="bank", wartosc="stopy:DE:bank:st:6")
FOMC = poz("fomc", "2026-12-09", "14:00", "America/New_York", etykieta="FOMC", rodzaj="bank", wartosc="stopy:US:bank:st:1")


class DecyzjeBankow(unittest.TestCase):
    """WYN decyzji banku to stopa z mechanizmu stop tablicy (dane `stopy`), nie FRED; POP zamrozony przed decyzja."""

    def przebieg(self, pozycja, teraz, stan, siec=None, klucz=""):
        return Przebieg(self, [pozycja], siec or SiecFix(), teraz, stan=stan, klucz=klucz)

    def test_ebc_zmieniona_stopa_wyn_w_pierwszym_przebiegu_po_decyzji(self):
        # 17.12.2026 14:15 w Berlinie to 13:15Z. Przed decyzja: POP zamrozony, WYN brak.
        stan = stan_ze_stopa("DE", 2.5, "2026-12-17", "ebc_stopa")
        przed = self.przebieg(EBC, "2026-12-17T13:10:00Z", stan)
        self.assertEqual(przed.zdarzenie("ebc")["pop"], "2.50")
        self.assertNotIn("wyn", przed.zdarzenie("ebc"))
        # Pierwszy przebieg po decyzji (okno +2 min): stopy juz po decyzji (stopa 2.25 w odczycie z dnia decyzji) -> WYN od razu.
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan)
        self.assertEqual((po.zdarzenie("ebc")["pop"], po.zdarzenie("ebc")["wyn"]), ("2.50", "2.25"))
        # Nie po 6 dniach: ten sam wynik w tym samym dniu, bez czekania na wejscie w zycie.
        self.assertEqual(po.zdarzenie("ebc")["dzien"], "2026-12-17")

    def test_stopy_jeszcze_stare_po_terminie_brak_wyn(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan)
        # Termin minal, ale stopy maja odczyt sprzed dnia decyzji: to nie jest wynik, wiec brak WYN (nie stara wartosc).
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan)
        self.assertEqual(po.zdarzenie("ebc")["pop"], "2.50")
        self.assertNotIn("wyn", po.zdarzenie("ebc"))
        # Odczyt z dnia decyzji, ale ta sama stopa i przed dniem wejscia w zycie (6 dni): zmiany jeszcze nie wykluczymy.
        stan_ze_stopa("DE", 2.5, "2026-12-17", "ebc_stopa", stan=stan)
        self.assertNotIn("wyn", self.przebieg(EBC, "2026-12-17T14:00:00Z", stan).zdarzenie("ebc"))
        # Ta sama stopa po dniu wejscia w zycie (odczyt z 23.12): brak zmiany jest pewny.
        stan_ze_stopa("DE", 2.5, "2026-12-23", "ebc_stopa", stan=stan)
        po_dniach = self.przebieg(EBC, "2026-12-23T08:00:00Z", stan)
        self.assertEqual((po_dniach.zdarzenie("ebc")["pop"], po_dniach.zdarzenie("ebc")["wyn"]), ("2.50", "2.50"))

    def test_fomc_wyn_ze_stop_a_nie_z_fred(self):
        # 9.12.2026 14:00 w Nowym Jorku to 19:00Z. FRED w ogole nie jest pytany o WYN (brak tras w SiecFix).
        stan = stan_ze_stopa("US", 3.5, "2026-12-08", "nyfed")
        przed = self.przebieg(FOMC, "2026-12-09T18:55:00Z", stan)
        self.assertEqual(przed.zdarzenie("fomc")["pop"], "3.50")
        # Odczyt sprzed decyzji po terminie: brak WYN.
        self.assertNotIn("wyn", self.przebieg(FOMC, "2026-12-09T19:05:00Z", stan).zdarzenie("fomc"))
        # Stopy po decyzji: gorna granica 3.25 w odczycie z dnia wejscia w zycie (10.12).
        stan_ze_stopa("US", 3.25, "2026-12-10", "nyfed", stan=stan)
        po = self.przebieg(FOMC, "2026-12-10T14:05:00Z", stan)
        self.assertEqual((po.zdarzenie("fomc")["pop"], po.zdarzenie("fomc")["wyn"]), ("3.50", "3.25"))

    def test_pop_zamrozony_nie_przechodzi_na_nowa_stope(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-17", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:00:00Z", stan)
        zam = stan.dane["kalendarz"]["pop"]["ebc"]
        self.assertEqual((zam["okres"], zam["pop"]), ("bank", 2.5))
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)
        for teraz in ("2026-12-17T13:17:00Z", "2026-12-18T09:00:00Z"):
            self.assertEqual(self.przebieg(EBC, teraz, stan).zdarzenie("ebc")["pop"], "2.50")

    def test_pop_z_historii_gdy_nie_widzielismy_przebiegu_przed_decyzja(self):
        stan = stan_ze_stopa("GB", 3.5, "2026-12-17", "boe_stopa", historia=[("2026-12-15", 3.75), ("2026-12-16", 3.75), ("2026-12-17", 3.5)])
        boe = poz("boe", "2026-12-17", "12:00", "Europe/London", kraj="GB", etykieta="BOE", rodzaj="bank", wartosc="stopy:GB:bank:st:0")
        po = self.przebieg(boe, "2026-12-17T12:05:00Z", stan)
        self.assertEqual((po.zdarzenie("boe")["pop"], po.zdarzenie("boe")["wyn"]), ("3.75", "3.50"))

    def test_bez_odczytu_stopy_brak_wartosci_i_ostrzezenie_po_dobie(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:00:00Z", stan)
        wczesnie = self.przebieg(EBC, "2026-12-17T13:30:00Z", stan)
        self.assertFalse(any("brak swiezej stopy" in u for u in wczesnie.uwagi))
        pozno = self.przebieg(EBC, "2026-12-18T14:00:00Z", stan)
        self.assertNotIn("wyn", pozno.zdarzenie("ebc"))
        self.assertTrue(any("ebc: po decyzji brak swiezej stopy" in u for u in pozno.uwagi))
        self.assertFalse(any("2.5" in u for u in pozno.uwagi))  # bez liczb w raporcie

    def test_fred_to_tylko_kontrola_wsteczna(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-17", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:00:00Z", stan)
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)
        # FRED jeszcze nie ma odczytu z dnia wejscia w zycie (23.12): bez ostrzezenia, WYN bez zmian.
        wczesnie = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, SiecFix(("series_id=ECBDFR", fred_json({"2026-12-17": 2.5}))), KLUCZ)
        self.assertEqual(wczesnie.zdarzenie("ebc")["wyn"], "2.25")
        self.assertFalse(any("FRED" in u for u in wczesnie.uwagi))
        # FRED po czasie zgodny: cisza.
        zgodny = self.przebieg(EBC, "2026-12-24T09:00:00Z", stan, SiecFix(("series_id=ECBDFR", fred_json({"2026-12-23": 2.25}))), KLUCZ)
        self.assertEqual(zgodny.zdarzenie("ebc")["wyn"], "2.25")
        self.assertFalse(any("FRED" in u for u in zgodny.uwagi))
        # FRED po czasie inny niz WYN ze stop: ostrzezenie bez liczb, WYN dalej ze stop.
        inny = self.przebieg(EBC, "2026-12-24T14:00:00Z", stan, SiecFix(("series_id=ECBDFR", fred_json({"2026-12-23": 2.0}))), KLUCZ)
        self.assertEqual(inny.zdarzenie("ebc")["wyn"], "2.25")
        ost = [u for u in inny.uwagi if "FRED ECBDFR" in u]
        self.assertEqual(len(ost), 1)
        self.assertNotRegex(ost[0], r"\d\.\d\d(?!-)")  # w tekscie tylko data odczytu, bez stop

    def test_stala_pop_z_yaml_wygrywa_i_zle_specyfikacje(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-17", "ebc_stopa")
        z_pop = dict(EBC, pop="B/D*")
        self.przebieg(z_pop, "2026-12-17T13:00:00Z", stan)
        self.assertEqual(self.przebieg(z_pop, "2026-12-17T13:17:00Z", stan).zdarzenie("ebc")["pop"], "B/D*")
        for zle in ("fred:DFEDTARU:bank:st:1", "stopy:XX:bank:st:0", "stopy:DE:poziom:st"):
            with self.assertRaises(ValueError):
                auto.parsuj_spec(zle)

    def test_okno_kalendarza_w_minutach_decyzji_i_zrodla_od_nowa(self):
        p = self.przebieg(EBC, "2026-12-17T13:00:00Z", stan_ze_stopa("DE", 2.5, "2026-12-17", "ebc_stopa"))
        # Okna: 13:15Z (14:15 CET) plus 2, 7, 15, 30 minut (bez opoznienia zrodla), jak okna paska i rentownosci.
        self.assertEqual([(r, a.strftime("%H:%M")) for r, a in okna_otwarcia.publikacje_kalendarza(t("2026-12-17T13:50:00Z"), wstecz=timedelta(hours=1), plik=p.plik)],
                         [("KAL ebc", "13:15")])
        ok, opis, rodzaje = okna_otwarcia.potrzebne(t("2026-12-17T13:18:00Z"), t("2026-12-17T13:10:00Z"))
        self.assertTrue(ok)
        self.assertIn("kalendarz", rodzaje)
        # Dane zbudowane po punkcie +5 (cykl co 5 minut dla decyzji bankow, komunikaty) nie wymuszaja nastepnego przed +7.
        self.assertFalse(okna_otwarcia.potrzebne(t("2026-12-17T13:21:00Z"), t("2026-12-17T13:20:30Z"))[0]
                         and "kalendarz" in okna_otwarcia.potrzebne(t("2026-12-17T13:21:00Z"), t("2026-12-17T13:20:30Z"))[2])
        # Zrodla stop decyzji (lancuch EBC, potem BIS) sa brane od nowa w 12 h po terminie, przed i po nie.
        self.assertEqual(auto.zrodla_stop_w_oknie(t("2026-12-17T13:17:00Z"), p.plik), ["ebc_stopa", "bis"])
        self.assertEqual(auto.zrodla_stop_w_oknie(t("2026-12-17T13:10:00Z"), p.plik), [])
        self.assertEqual(auto.zrodla_stop_w_oknie(t("2026-12-18T01:16:00Z"), p.plik), [])

    def test_zrodla_stop_wchodza_do_swiezych_pobieracza(self):
        # Przebieg `python -m pipeline`: zrodla decyzji nie ida z pamieci, wiec stopy w dane.json widza zmiane w oknie.
        from pipeline import __main__ as glowny
        with mock.patch.object(auto, "zrodla_stop_w_oknie", return_value=["ebc_stopa", "bis"]) as m, \
                mock.patch.object(glowny, "zloz", side_effect=RuntimeError("stop")):
            with self.assertRaises(RuntimeError):
                glowny.uruchom(SiecFix(), t("2026-12-17T13:17:00Z"), kalendarz=True)
        m.assert_called_once()


class Zrodla(unittest.TestCase):
    def test_eurostat_hicp_po_publikacji_i_przed(self):
        hicp = poz("hicp", "2026-12-01", "11:00", "Europe/Berlin", kraj="EZ", etykieta="HICP FLASH", wartosc="eurostat:hicp:poziom:pctb")
        siec = lambda: SiecFix(("prc_hicp_minr", f("eurostat_hicp.json")))
        przed = Przebieg(self, [hicp], siec(), "2026-12-01T09:30:00Z", klucz="")
        self.assertEqual(przed.zdarzenie("hicp")["pop"], "2.2%")
        self.assertNotIn("wyn", przed.zdarzenie("hicp"))
        po = Przebieg(self, [hicp], siec(), "2026-12-01T10:05:00Z", klucz="")
        self.assertEqual((po.zdarzenie("hicp")["pop"], po.zdarzenie("hicp")["wyn"]), ("2.2%", "2.4%"))

    def test_eurostat_rewizja_stara_aktualizacja(self):
        pkb = poz("ezpkb", "2026-12-07", "11:00", "Europe/Berlin", kraj="EZ", etykieta="PKB", wartosc="eurostat:pkb:rewizja:pct:Q")
        # Zbior zaktualizowany 4.12 23:00 (22:00Z), czyli przed terminem 7.12 10:00Z: odczyt jeszcze stary.
        p = Przebieg(self, [pkb], SiecFix(("namq_10_gdp", f("eurostat_pkb.json"))), "2026-12-07T10:30:00Z", klucz="")
        self.assertNotIn("wyn", p.zdarzenie("ezpkb"))
        self.assertEqual(p.zdarzenie("ezpkb")["pop"], "+0.4%")

    def test_ons_cpi_i_pkb(self):
        cpi = poz("ukcpi", "2026-12-16", "07:00", "Europe/London", kraj="GB", etykieta="CPI", wartosc="ons:cpi:poziom:pctb")
        pkb = poz("ukpkb", "2026-12-22", "07:00", "Europe/London", kraj="GB", etykieta="PKB", wartosc="ons:pkb:poziom:pct:Q")
        siec = SiecFix(("d7g7", f("ons_cpi.json")), ("ihyq", f("ons_pkb.json")))
        p = Przebieg(self, [cpi, pkb], siec, "2026-12-22T09:00:00Z", klucz="")
        self.assertEqual((p.zdarzenie("ukcpi")["pop"], p.zdarzenie("ukcpi")["wyn"]), ("3.2%", "3.4%"))
        # PKB Q3 jeszcze nie ma w QNA: POP to Q2, bez WYN.
        self.assertEqual(p.zdarzenie("ukpkb")["pop"], "+0.5%")
        self.assertNotIn("wyn", p.zdarzenie("ukpkb"))

    def test_zrodlo_milczy_to_bd_nie_awaria(self):
        cpi = poz("ukcpi", "2026-12-16", "07:00", "Europe/London", kraj="GB", etykieta="CPI", wartosc="ons:cpi:poziom:pctb")
        p = Przebieg(self, [cpi], SiecFix(("d7g7", BladZrodla("Timeout", 1))), "2026-12-16T09:00:00Z", klucz="")
        self.assertNotIn("wyn", p.zdarzenie("ukcpi"))
        self.assertTrue(any("ONS" in u for u in p.uwagi))
        self.assertIn("kal_ons_cpi_M", p.stan.dane["wstrzymane"])  # wstrzymanie po timeoucie jak w innych zrodlach

    def test_ical_bea_poprawia_termin_i_godzine(self):
        pce = poz("pce", "2026-12-22", "14:30", "Europe/Warsaw", etykieta="PCE", godzina_status="zwyczajowa",
                  termin="bea:Personal Income and Outlays")
        p = Przebieg(self, [pce], SiecFix(("bea.gov", f("ical_bea.ics"))), "2026-12-05T10:00:00Z", klucz="")
        z = p.zdarzenie("pce")
        self.assertEqual((z["dzien"], z["utc"], z["godzina_status"]), ("2026-12-23", "2026-12-23T13:30:00Z", "potwierdzona"))
        self.assertTrue(any("iCal podaje" in u for u in p.uwagi))

    def test_ical_blokada_403_zostawia_yaml(self):
        pce = poz("pce", "2026-12-23", "08:30", "America/New_York", etykieta="PCE", termin="bls:cos")
        p = Przebieg(self, [pce], SiecFix(("bls.gov", BladZrodla("HTTP 403: https://www.bls.gov/x", 6))), "2026-12-05T10:00:00Z", klucz="")
        self.assertEqual(p.zdarzenie("pce")["utc"], "2026-12-23T13:30:00Z")
        self.assertIn("kal_ical_bls", p.stan.dane["wstrzymane"])


class Plik(unittest.TestCase):
    def test_brak_yaml_zostawia_poprzedni_plik(self):
        p = Przebieg(self, [], SiecFix(), "2026-12-05T10:00:00Z", yaml_tekst=False)
        self.assertIsNone(p.dane)
        self.assertFalse(p.plik_json().exists())
        self.assertTrue(any("lista terminow niedostepna" in u for u in p.uwagi))

    def test_polecenie_bez_klucza_bez_sieci(self):
        import subprocess, sys
        env = dict(os.environ, FRED_API_KEY="")
        r = subprocess.run([sys.executable, "-m", "pipeline", "--sprawdz-fred"], cwd=KORZEN, env=env, capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        wiersze = r.stdout.splitlines()
        self.assertEqual(len(wiersze), len(auto.serie_fred()))
        self.assertTrue(all(w.startswith("SERIA: ") and w.endswith("BLAD: brak klucza FRED_API_KEY") for w in wiersze))

    def test_uszkodzony_yaml(self):
        p = Przebieg(self, [], SiecFix(), "2026-12-05T10:00:00Z", yaml_tekst="wersja: 1\nzdarzenia:\n  - {id: a, id: b}\n")
        self.assertIsNone(p.dane)
        self.assertTrue(any("niedostepna" in u for u in p.uwagi))

    def test_tydzien_z_roznica_5_h(self):
        # 13.03.2026: USA w czasie letnim, Europa jeszcze w zimowym: 8:30 w Nowym Jorku to 12:30Z (14:30 -> 13:30 w Warszawie).
        cpi = poz("cpi", "2026-03-13", "08:30", "America/New_York", wartosc="fred:CPIAUCSL:mm:pct")
        p = Przebieg(self, [cpi], SiecFix(), "2026-03-10T10:00:00Z", klucz="")
        self.assertEqual(p.zdarzenie("cpi")["utc"], "2026-03-13T12:30:00Z")
        # Okna odswiezania w tym tygodniu licza sie od 12:30Z (plus szacowane 10 min zwloki FRED), nie od 13:30Z.
        punkty = okna_otwarcia.publikacje_kalendarza(t("2026-03-13T12:45:00Z"), plik=p.plik)
        self.assertEqual([(r, a.strftime("%H:%M")) for r, a in punkty], [("KAL cpi", "12:40")])
        self.assertEqual(okna_otwarcia.publikacje_kalendarza(t("2026-03-13T12:35:00Z"), plik=p.plik), [])
        # Zima: 13:30Z.
        zima = Przebieg(self, [dict(NFP, id="zima")], SiecFix(), "2026-12-01T10:00:00Z", klucz="")
        self.assertEqual(okna_otwarcia.publikacje_kalendarza(t("2026-12-04T13:45:00Z"), plik=zima.plik)[0][1], t("2026-12-04T13:40:00Z"))

    def test_przycinanie_do_budzetu(self):
        pozycje = []
        for i in range(120):
            pozycje.append(poz(f"z{i:03d}", (date(2026, 12, 5) + timedelta(days=i % 50)).isoformat(), "10:00", "Europe/Warsaw",
                               kraj="PL", etykieta="PKB", waznosc=1 + i % 3, uwaga="x"))
        pozycje.append(poz("wazne_dalekie", "2027-01-30", "10:00", "Europe/Warsaw", kraj="PL", etykieta="RPP", waznosc=3))
        p = Przebieg(self, pozycje, SiecFix(), "2026-12-05T10:00:00Z", klucz="")
        rozmiar = len(p.plik_json().read_bytes())
        self.assertLessEqual(rozmiar, auto.BUDZET_B)
        self.assertLess(len(p.dane["zdarzenia"]), 121)
        self.assertTrue(any("ucieto" in u for u in p.uwagi))
        # Najmniej wazne i najdalsze odpadaja pierwsze: wazne zostaje, zdarzenia waznosci 3 zostaja z reguly przed waznoscia 1.
        ids = {z["id"] for z in p.dane["zdarzenia"]}
        self.assertIn("wazne_dalekie", ids)
        self.assertLessEqual(min(z["waznosc"] for z in p.dane["zdarzenia"]), 3)
        self.assertGreaterEqual(sum(z["waznosc"] == 3 for z in p.dane["zdarzenia"]), sum(z["waznosc"] == 1 for z in p.dane["zdarzenia"]))
        json.loads(p.plik_json().read_text(encoding="utf-8"))  # plik poprawny

    def test_przypomnienie_30_dni_tylko_gdy_da_sie_ustalic(self):
        z_data = poz("a", None, None, "Europe/Warsaw", kraj="EZ", etykieta="BEZROBOCIE", oczekiwana="2026-12-20")
        daleka = poz("b", None, None, "Europe/Warsaw", kraj="PL", etykieta="PKB", oczekiwana="2027-03-01")
        bez_pola = poz("c", None, None, "Europe/Warsaw", kraj="KR", etykieta="BOK")
        p = Przebieg(self, [z_data, daleka, bez_pola], SiecFix(), "2026-12-05T10:00:00Z", klucz="")
        przyp = [u for u in p.uwagi if "do uzupelnienia" in u]
        self.assertEqual(len(przyp), 1)
        self.assertIn("EZ BEZROBOCIE", przyp[0])
        self.assertNotIn("PKB", przyp[0])
        self.assertNotIn("BOK", przyp[0])
        self.assertEqual(p.dane["bez_daty"], [["EZ", "BEZROBOCIE"], ["PL", "PKB"], ["KR", "BOK"]])  # lista bez zmian

    def test_produkcyjny_yaml_buduje_plik_w_budzecie_bez_klucza(self):
        # Bez klucza FRED i bez sieci: plik powstaje, jest w budzecie, pozycje bez wartosci.
        wynik, katalog = Wynik(), Path(tempfile.mkdtemp())
        self.addCleanup(lambda: __import__("shutil").rmtree(katalog, ignore_errors=True))
        with mock.patch.dict(os.environ, {}, clear=False):
            os.environ.pop("FRED_API_KEY", None)
            pob = Pobieracz(SiecFix(), Stan(), t("2026-12-05T10:00:00Z"))
            dane = auto.uruchom(pob, wynik, katalog)
        tekst = (katalog / "kalendarz.json").read_text(encoding="utf-8")
        self.assertLess(len(tekst.encode("utf-8")), auto.BUDZET_B)
        self.assertEqual(dane["wersja"], 1)
        self.assertNotIn("mock", dane)
        self.assertTrue(any("brak FRED_API_KEY" in u for u in wynik.uwagi))
        self.assertTrue(any("do uzupelnienia" in u for u in wynik.uwagi))  # protokol FOMC: oczekiwany 30.12, w oknie 30 dni
        self.assertNotIn("wyn", tekst)

    def test_stan_ma_pole_kalendarza(self):
        self.assertEqual(Stan().dane["kalendarz"], {})


class SprawdzFred(unittest.TestCase):
    """Tryb diagnostyczny --sprawdz-fred: linie bez wartosci obserwacji i bez klucza."""

    def uruchom(self, siec, klucz=KLUCZ):
        with mock.patch.dict(os.environ, {"FRED_API_KEY": klucz}):
            return auto.sprawdz_fred(siec)

    def test_serie_z_produkcyjnego_yaml(self):
        serie = auto.serie_fred()
        for oczekiwana in ("PAYEMS", "CPIAUCNS", "CPIAUCSL", "PPIFIS", "RSAFS", "PCEPI", "A191RL1Q225SBEA", "DFEDTARU", "ECBDFR"):
            self.assertIn(oczekiwana, serie)
        self.assertEqual(len(serie), len(set(serie)))

    def test_wymaganie_cpi_rr_nsa_mm_sa(self):
        specs = {}
        for p in kal.czytaj_yaml(auto.PLIK_YAML.read_text(encoding="utf-8"))["zdarzenia"]:
            if p.get("wartosc", "").startswith("fred:CPI"):
                s = auto.parsuj_spec(p["wartosc"])
                specs[s.tryb] = s.seria
        self.assertEqual(specs, {"rr": "CPIAUCNS", "mm": "CPIAUCSL"})

    def test_ok_i_blad_bez_wartosci_i_klucza(self):
        odp = fred_json({"2026-11-01": 158260, "2026-10-01": 158160}).replace("158260", "987654.321")
        siec = SiecFix(("series_id=PAYEMS", odp),
                       ("series_id=PPIFIS", BladZrodla("HTTP 400: " + bez_klucza("https://x/?api_key=" + KLUCZ))),
                       ("series_id=RSAFS", "<html>awaria</html>"),
                       ("series_id=", fred_json({"2026-07-01": 1})))
        with mock.patch.object(auto, "serie_fred", return_value=["PAYEMS", "PPIFIS", "RSAFS", "DFEDTARU"]):
            linie, bledy = self.uruchom(siec)
        self.assertEqual(linie, ["SERIA: PAYEMS, ostatnia data: 2026-11-01, OK",
                                 "SERIA: PPIFIS, BLAD: HTTP 400",
                                 "SERIA: RSAFS, BLAD: zla odpowiedz",
                                 "SERIA: DFEDTARU, ostatnia data: 2026-07-01, OK"])
        self.assertEqual(bledy, 2)
        tekst = " | ".join(linie)
        self.assertNotIn(KLUCZ, tekst)
        self.assertNotIn("987654", tekst)

    def test_pomija_brak_wartosci_i_bierze_najnowsza_date(self):
        odp = json.dumps({"observations": [{"date": "2026-12-04", "value": "."}, {"date": "2026-11-01", "value": "1.5"}]})
        with mock.patch.object(auto, "serie_fred", return_value=["X"]):
            linie, _ = self.uruchom(SiecFix(("series_id=X", odp)))
        self.assertEqual(linie, ["SERIA: X, ostatnia data: 2026-11-01, OK"])

    def test_brak_klucza_nie_pyta_sieci(self):
        siec = SiecFix()
        with mock.patch.object(auto, "serie_fred", return_value=["PAYEMS"]):
            linie, bledy = self.uruchom(siec, klucz="")
        self.assertEqual(siec.zapytania, [])
        self.assertEqual((linie, bledy), (["SERIA: PAYEMS, BLAD: brak klucza FRED_API_KEY"], 1))

    def test_uszkodzony_yaml(self):
        with tempfile.TemporaryDirectory() as k:
            plik = Path(k, "t.yaml")
            plik.write_text("to nie jest yaml: [", encoding="utf-8")
            with mock.patch.dict(os.environ, {"FRED_API_KEY": KLUCZ}):
                linie, bledy = auto.sprawdz_fred(SiecFix(), plik)
        self.assertEqual(bledy, 1)
        self.assertTrue(linie[0].startswith("SERIA: lista terminow, BLAD"))


if __name__ == "__main__":
    unittest.main()
