"""Okna odświeżania po otwarciu rynków paska: punkty +2, +7, +15, +30 minut, zmiany czasu, weekend i święta."""
import unittest
from datetime import datetime, timedelta, timezone

from pipeline import okna_otwarcia as o
from pipeline.pobieracz import Pobieracz
from pipeline.stan import Stan


def t(tekst):
    return datetime.strptime(tekst, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


class OknaOtwarcia(unittest.TestCase):
    def test_gpw_zima_otwarcie_o_8_utc_punkty_co_kilka_minut(self):
        # Piątek 4.12.2026: GPW i Xetra otwierają się o 9:00 czasu warszawskiego (8:00 UTC).
        self.assertFalse(o.potrzebne(t("2026-12-04T07:59:00Z"), t("2026-12-04T07:50:00Z"))[0])
        self.assertTrue(o.potrzebne(t("2026-12-04T08:03:00Z"), t("2026-12-04T07:50:00Z"))[0])
        # Dane zbudowane po punkcie +2: następny punkt (+7) jeszcze nie minął.
        self.assertFalse(o.potrzebne(t("2026-12-04T08:05:00Z"), t("2026-12-04T08:03:00Z"))[0])
        self.assertTrue(o.potrzebne(t("2026-12-04T08:13:00Z"), t("2026-12-04T08:03:00Z"))[0])
        self.assertTrue(o.potrzebne(t("2026-12-04T08:23:00Z"), t("2026-12-04T08:13:00Z"))[0])  # +15
        self.assertTrue(o.potrzebne(t("2026-12-04T08:33:00Z"), t("2026-12-04T08:23:00Z"))[0])  # +30
        self.assertFalse(o.potrzebne(t("2026-12-04T08:43:00Z"), t("2026-12-04T08:33:00Z"))[0])

    def test_gpw_nie_ma_okna_po_otwarciu(self):
        # GPW Benchmark publikuje indeksy po sesji, więc otwarcie GPW nie jest powodem odświeżania.
        self.assertNotIn("XWAR", o.GIELDY)
        self.assertEqual({r for r, _ in o.otwarcia(t("2026-12-04T08:03:00Z"))}, {"XETR", "XLON"})
        # Xetra i Londyn otwierają się o tej samej godzinie, więc okno zostaje, ale już nie z powodu GPW.
        self.assertTrue(o.potrzebne(t("2026-12-04T08:03:00Z"), t("2026-12-04T07:50:00Z"))[0])
        self.assertNotIn("XWAR", o.potrzebne(t("2026-12-04T08:03:00Z"), t("2026-12-04T07:50:00Z"))[1])

    def test_usa_lato_i_zima_wedlug_kalendarza(self):
        # 15:30 czasu warszawskiego: zimą 14:30 UTC, latem (obie strefy w DST) też 13:30 UTC.
        self.assertTrue(o.potrzebne(t("2026-12-04T14:33:00Z"), t("2026-12-04T14:20:00Z"))[0])
        self.assertTrue(o.potrzebne(t("2026-07-08T13:33:00Z"), t("2026-07-08T13:20:00Z"))[0])
        self.assertFalse(o.potrzebne(t("2026-07-08T14:43:00Z"), t("2026-07-08T14:35:00Z"))[0])  # po oknie otwarcia i po punktach fixingu EBC

    def test_azja_i_weekend_i_swieto(self):
        self.assertTrue(o.potrzebne(t("2026-12-04T00:03:00Z"), t("2026-12-03T23:50:00Z"))[0])  # Tokio i Seul 9:00 lokalnie
        sobota = o.potrzebne(t("2026-12-05T08:03:00Z"), t("2026-12-05T07:50:00Z"))
        self.assertFalse(sobota[0])
        # 25.12 wszystkie giełdy z paska zamknięte (kontrakty: noc z niedzieli na poniedziałek i dni robocze).
        self.assertFalse(o.potrzebne(t("2026-12-25T08:03:00Z"), t("2026-12-25T07:50:00Z"))[0])

    def test_kontrakty_niedziela_wieczor(self):
        # Niedziela 6.12.2026 18:00 w Nowym Jorku = 23:00 UTC.
        self.assertTrue(o.potrzebne(t("2026-12-06T23:03:00Z"), t("2026-12-06T22:50:00Z"))[0])

    def test_bez_poprzedniego_pliku_okno_wymusza_odswiezenie(self):
        self.assertTrue(o.potrzebne(t("2026-12-04T08:03:00Z"), None)[0])

    def test_pobieracz_pomija_pamiec_dla_zrodel_okna(self):
        class Siec:
            pass

        stan = Stan()
        teraz = t("2026-12-04T08:10:00Z")
        stan.dane["zrodla"]["yahoo_X"] = {"czas": "2026-12-04T08:05:00Z", "wynik": "stary"}
        from pipeline.pobieracz import Zrodlo
        z = Zrodlo("yahoo_X", "YAHOO", lambda siec, dzis: "nowy", co_ile_h=0.4)
        self.assertEqual(Pobieracz(Siec(), stan, teraz).wez(z), "stary")
        self.assertEqual(Pobieracz(Siec(), stan, teraz, ["yahoo_X"]).wez(z), "nowy")


if __name__ == "__main__":
    unittest.main()
