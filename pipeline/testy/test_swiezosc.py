"""Terminy świeżości (pipeline/swiezosc.py): momenty z zamówienia właściciela 5.12.2026 i okna odświeżania."""
import unittest
from datetime import date, datetime, timezone

from pipeline import okna_otwarcia as o
from pipeline import swiezosc


def t(tekst):
    return datetime.strptime(tekst, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


TERAZ = t("2026-12-05T09:55:00Z")  # sobota


class Swiezosc(unittest.TestCase):
    def test_nasdaq_biala_do_otwarcia_nastepnej_sesji(self):
        # Cena z piątku 4.12: szara dopiero od otwarcia w poniedziałek 7.12, 15:30 w Warszawie = 14:30 UTC.
        self.assertEqual(swiezosc.pasek("XNYS", "yahoo_^NDX", date(2026, 12, 4), TERAZ), "2026-12-07T14:40:00Z")  # 14:30 + 5 + 5
        # Cena z poniedziałku: kolejne otwarcie we wtorek.
        self.assertEqual(swiezosc.pasek("XNYS", "yahoo_^NDX", date(2026, 12, 7), t("2026-12-07T15:00:00Z")),
                         "2026-12-08T14:40:00Z")

    def test_nbp_i_ebc_wedlug_fixingu_nastepnego_dnia_roboczego(self):
        self.assertEqual(swiezosc.pasek("XWAR", "nbp_usd", date(2026, 12, 4), TERAZ), "2026-12-07T11:15:00Z")  # 12:00 W-wa + 10 + 5
        self.assertEqual(swiezosc.pasek("XWAR", "nbp_usd", date(2026, 12, 7), TERAZ), "2026-12-08T11:15:00Z")
        self.assertEqual(swiezosc.pasek("XETR", "ebc_eurusd", date(2026, 12, 4), TERAZ), "2026-12-07T15:10:00Z")  # 16:00 CET + 5 + 5
        self.assertIsNone(swiezosc.pasek(None, "coingecko", date(2026, 12, 5), TERAZ))  # krypto: reguła godziny w rdzeniu

    def test_rentownosc_us_po_publikacji_treasury(self):
        # Wartość ze środy 3.12 (stan z 5.12 rano): piątek miał zamknięcie 4.12 21:00 UTC, publikacja ok. 3,5 h później.
        szara, zolta = swiezosc.rentownosc("US", "ustreasury", date(2026, 12, 3), TERAZ)
        self.assertEqual(szara, "2026-12-05T00:35:00Z")  # termin piątkowej publikacji minął, nowej wartości nie ma
        self.assertEqual(zolta, "2026-12-08T00:35:00Z")  # poniedziałkowa publikacja (weekend nie przesuwa Treasury)
        # Wartość z piątku: szara od poniedziałkowej publikacji, żółta od wtorkowej.
        self.assertEqual(swiezosc.rentownosc("US", "ustreasury", date(2026, 12, 4), TERAZ),
                         ("2026-12-08T00:35:00Z", "2026-12-09T00:35:00Z"))

    def test_rentownosc_z_publikacja_nastepnego_dnia_omija_weekend(self):
        # Riksbank (GB, ok. 19,5 h po zamknięciu): wartość ze środy; piątkowa publikacja przypada w sobotę, więc w poniedziałek.
        szara, zolta = swiezosc.rentownosc("GB", "riksbank_GB", date(2026, 12, 3), TERAZ)
        self.assertEqual(szara[:10], "2026-12-07")
        self.assertEqual(zolta[:10], "2026-12-08")

    def test_pl_szara_dopiero_po_drugim_fixingu_bondspot(self):
        # Lag bondspot +1,0 h (było -5,5 h przy wstępnym fixingu, audyt A3 i N4): wartość z piątku 4.12 zostaje biała
        # przez cały poniedziałek 7.12, szara od 17:05 UTC (zamknięcie GPW 16:00 UTC + 1 h + margines 5 min).
        # Dawniej szarzała w poniedziałek o 10:35, zanim opublikowano drugi fixing (po 16:00 UTC).
        szara, zolta = swiezosc.rentownosc("PL", "bondspot", date(2026, 12, 4), TERAZ)
        self.assertEqual((szara, zolta), ("2026-12-07T17:05:00Z", "2026-12-08T17:05:00Z"))
        self.assertGreater(t(szara), t("2026-12-07T16:00:00Z"))  # po zamknięciu sesji i drugim fixingu
        # Czwartek 3.12: szara od piątku 4.12 17:05 UTC, nie wcześniej.
        self.assertEqual(swiezosc.rentownosc("PL", "bondspot", date(2026, 12, 3), TERAZ)[0], "2026-12-04T17:05:00Z")
        # Ten sam plik pomiarów: bondspot ma dodatni lag (drugi fixing po sesji), nie ujemny (wstępny w trakcie sesji).
        self.assertEqual(swiezosc.LAGI["bondspot"]["lag_h"], 1.0)

    def test_zrodlo_bez_pomiaru_i_miesieczne_bez_terminow(self):
        self.assertIsNone(swiezosc.rentownosc("IT", "ebc_10y", date(2026, 10, 31), TERAZ))
        self.assertIsNone(swiezosc.rentownosc("CR", "oecd_10y", date(2026, 10, 31), TERAZ))

    def test_okna_po_fixingu_i_publikacji_rentownosci(self):
        # NBP: poniedziałek 7.12 fixing 12:00 W-wa = 11:00 UTC, punkt +2 min.
        trzeba, opis, rodzaje = o.potrzebne(t("2026-12-07T11:03:00Z"), t("2026-12-07T10:50:00Z"))
        self.assertTrue(trzeba)
        self.assertIn("pasek", rodzaje)
        # EBC 16:00 CET = 15:00 UTC.
        self.assertIn("pasek", o.potrzebne(t("2026-12-07T15:03:00Z"), t("2026-12-07T14:50:00Z"))[2])
        # US 10Y: publikacja ok. 3,5 h po zamknięciu (21:00 UTC), czyli o 00:30 UTC; punkt +2.
        trzeba, opis, rodzaje = o.potrzebne(t("2026-12-08T00:33:00Z"), t("2026-12-08T00:20:00Z"))
        self.assertTrue(trzeba)
        self.assertIn("10y", rodzaje)
        # Londyn (ropa Brent) otwiera o 8:00 UTC zimą.
        self.assertTrue(o.potrzebne(t("2026-12-07T08:03:00Z"), t("2026-12-07T07:50:00Z"))[0])


if __name__ == "__main__":
    unittest.main()
