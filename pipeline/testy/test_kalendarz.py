"""Testy konwertera kalendarza (pipeline/kalendarz.py): czytnik YAML, strefy i DST, pola, zgodnosc mock/kalendarz.json."""
import json
import unittest
from datetime import datetime, timezone
from pathlib import Path

from pipeline import kalendarz

KORZEN = Path(__file__).resolve().parents[2]
TERAZ = datetime(2026, 12, 5, 10, 0, tzinfo=timezone.utc)


def pozycja(id_, data, godzina, strefa, **dodatkowe):
    p = {"id": id_, "data": data, "godzina": godzina, "strefa": strefa, "godzina_status": "potwierdzona", "waznosc": 3,
         "kraj": "US", "etykieta": "NFP", "rodzaj": "dane"}
    p.update(dodatkowe)
    return p


def zbuduj(*pozycje, **kw):
    return kalendarz.zbuduj({"wersja": 1, "zdarzenia": list(pozycje)}, teraz=TERAZ, **kw)


class CzytnikYaml(unittest.TestCase):
    def test_pozycja_w_jednej_linii(self):
        d = kalendarz.czytaj_yaml(
            '# komentarz\nwersja: 1\nzdarzenia:\n  - {id: a, data: 2026-12-04, godzina: "08:30", uwaga: "tekst, z przecinkiem i \\"cudzyslowem\\"", x: null, y: true, n: 3}\n')
        self.assertEqual(d["wersja"], 1)
        p = d["zdarzenia"][0]
        self.assertEqual((p["id"], p["data"], p["godzina"], p["x"], p["y"], p["n"]), ("a", "2026-12-04", "08:30", None, True, 3))
        self.assertEqual(p["uwaga"], 'tekst, z przecinkiem i "cudzyslowem"')

    def test_bledy_maja_numer_linii(self):
        for zly in ("zdarzenia:\n  - {id: a, id: b}\n", "zdarzenia:\n  - {id: [1]}\n", "zdarzenia:\n  - id: a\n",
                    "zdarzenia:\n  - {id: \"a}\n", "  wciecie: 1\n", "zdarzenia:\n  - {id: a b: c}\n"):
            with self.assertRaises(kalendarz.BladYaml, msg=zly) as k:
                kalendarz.czytaj_yaml(zly)
            self.assertIn("linia", str(k.exception))


class Strefy(unittest.TestCase):
    def utc(self, p):
        return zbuduj(p)["zdarzenia"][0]["utc"]

    def test_tydzien_z_roznica_5_h_wzgledem_usa(self):
        # USA przechodza na czas letni 8.03.2026, Europa 29.03.2026: 8:30 w Nowym Jorku to 12:30Z, w Warszawie 13:30 (5 h).
        z = zbuduj(pozycja("a", "2026-03-13", "08:30", "America/New_York"))["zdarzenia"][0]
        self.assertEqual(z["utc"], "2026-03-13T12:30:00Z")
        self.assertEqual(z["dzien"], "2026-03-13")
        # Jesienia odwrotnie: Europa wraca na zimowy 25.10, USA 1.11: w tygodniu 26.10-30.10 znow 5 h.
        self.assertEqual(self.utc(pozycja("b", "2026-10-28", "08:30", "America/New_York")), "2026-10-28T12:30:00Z")
        # Zima i lato: 6 h.
        self.assertEqual(self.utc(pozycja("c", "2026-12-04", "08:30", "America/New_York")), "2026-12-04T13:30:00Z")
        self.assertEqual(self.utc(pozycja("d", "2026-07-02", "08:30", "America/New_York")), "2026-07-02T12:30:00Z")

    def test_inne_strefy_i_dzien_warszawski(self):
        # Tokio 08:50 (UTC+9) 8.12 to 7.12 23:50Z, czyli 8.12 00:50 w Warszawie.
        z = zbuduj(pozycja("a", "2026-12-08", "08:50", "Asia/Tokyo", kraj="JP"))["zdarzenia"][0]
        self.assertEqual((z["utc"], z["dzien"]), ("2026-12-07T23:50:00Z", "2026-12-08"))
        # Londyn zima = UTC, lato = UTC+1; Berlin zima UTC+1, lato UTC+2.
        self.assertEqual(self.utc(pozycja("b", "2026-12-16", "07:00", "Europe/London")), "2026-12-16T07:00:00Z")
        self.assertEqual(self.utc(pozycja("c", "2026-07-16", "07:00", "Europe/London")), "2026-07-16T06:00:00Z")
        self.assertEqual(self.utc(pozycja("d", "2026-12-17", "14:15", "Europe/Berlin")), "2026-12-17T13:15:00Z")
        self.assertEqual(self.utc(pozycja("e", "2026-07-17", "14:15", "Europe/Berlin")), "2026-07-17T12:15:00Z")
        # Dzien zmiany czasu w Europie: 29.03.2026 02:30 nie istnieje, 04:00 jest czasu letniego.
        self.assertEqual(self.utc(pozycja("f", "2026-03-29", "04:00", "Europe/Warsaw", kraj="PL")), "2026-03-29T02:00:00Z")

    def test_brak_godziny_zostawia_date_zrodla(self):
        z = zbuduj(pozycja("a", "2026-12-17", None, "Asia/Tokyo", godzina_status="brak"))["zdarzenia"][0]
        self.assertNotIn("utc", z)
        self.assertEqual(z["dzien"], "2026-12-17")


class Pola(unittest.TestCase):
    def test_etykiety_miesiaca_tylko_z_listy(self):
        z = zbuduj(pozycja("a", "2026-12-16", "08:30", "America/New_York", etykieta="SPRZ.DET"))["zdarzenia"][0]
        self.assertEqual((z["etykieta"], z["tydzien"], z["miesiac"]), ("SPRZ.DET", "SPRZ.", "RET"))
        # Etykieta bez miejsca w liscie: pusty skrot miesiaca (rdzen nie pokaze jej w siatce miesiaca).
        z = zbuduj(pozycja("b", "2026-12-03", "15:00", "Europe/Warsaw", kraj="PL", etykieta="NBP KONF"))["zdarzenia"][0]
        self.assertEqual(z["miesiac"], "")
        with self.assertRaises(kalendarz.BladYaml):
            zbuduj(pozycja("c", "2026-12-03", None, "Europe/Warsaw", etykieta_miesiac="KPI"))

    def test_sesje_gield_osobno(self):
        w = zbuduj(pozycja("a", "2026-12-24", "13:00", "America/New_York", waznosc=0, rodzaj="sesja", etykieta="NYSE 1/2"),
                   pozycja("b", "2026-12-24", None, "Europe/Warsaw", waznosc=0, rodzaj="sesja", etykieta="GPW ZAM", kraj="PL"))
        self.assertEqual(w["zdarzenia"], [])
        self.assertEqual(w["sesje"], [{"dzien": "2026-12-24", "gielda": "NYSE", "stan": "skrocona", "zamkniecie_utc": "2026-12-24T18:00:00Z"},
                                      {"dzien": "2026-12-24", "gielda": "GPW", "stan": "zamknieta"}])

    def test_pozycje_bez_daty_trafiaja_na_liste_przypomnienia(self):
        w = zbuduj(pozycja("a", None, None, "Europe/Warsaw", kraj="PL", etykieta="PKB"))
        self.assertEqual(w["bez_daty"], [["PL", "PKB"]])
        self.assertEqual(w["zdarzenia"], [])

    def test_wartosci_po_id_i_po_kluczu_dnia(self):
        p = pozycja("us_nfp", "2026-12-04", "08:30", "America/New_York")
        z = zbuduj(p, wartosci={"4_US_NFP": {"pop": "+100K", "wyn": "+60K"}})["zdarzenia"][0]
        self.assertEqual((z["pop"], z["wyn"]), ("+100K", "+60K"))
        z = zbuduj(p, wartosci={"us_nfp": {"pop": "+1K"}})["zdarzenia"][0]
        self.assertEqual((z["pop"], "wyn" in z), ("+1K", False))

    def test_zle_pozycje(self):
        for zla in (pozycja("a", "2026-12-04", "8:30", "America/New_York"), pozycja("a", "2026-12-04", "08:30", "Nigdzie/Nic"),
                    pozycja("a", "2026-12-04", "08:30", "Europe/Warsaw", literowka=1), pozycja("a", "2026-12-04", "08:30", "Europe/Warsaw", waznosc=4)):
            with self.assertRaises((kalendarz.BladYaml, Exception)):
                zbuduj(zla)
        with self.assertRaises(kalendarz.BladYaml):
            zbuduj(pozycja("a", None, None, "Europe/Warsaw"), pozycja("a", None, None, "Europe/Warsaw"))


class Mock(unittest.TestCase):
    def test_mock_zgodny_z_yaml_i_wartosciami_przykladowymi(self):
        dane = kalendarz.czytaj_yaml((KORZEN / "mock" / "kalendarz_2026-12.yaml").read_text(encoding="utf-8"))
        self.assertEqual(len(dane["zdarzenia"]), 40)
        wartosci = json.loads((KORZEN / "tools" / "podglad" / "kalendarz_przyklad_wartosci.json").read_text(encoding="utf-8"))
        wynik = kalendarz.zbuduj(dane, wartosci, TERAZ, mock=True)
        self.assertEqual((len(wynik["zdarzenia"]), len(wynik["sesje"]), len(wynik["bez_daty"])), (27, 5, 8))
        plik = (KORZEN / "mock" / "kalendarz.json").read_text(encoding="utf-8")
        self.assertEqual(kalendarz.na_tekst(wynik), plik, "mock/kalendarz.json nieaktualny: python -m pipeline.kalendarz ... (docs/03_dane.md)")
        self.assertLess(len(plik.encode("utf-8")), 8000)


if __name__ == "__main__":
    unittest.main()
