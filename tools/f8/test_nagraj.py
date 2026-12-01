"""Test przerabiania odpowiedzi adsb.fi na format nagrania (bez sieci)."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nagraj import przerob  # noqa: E402


class Przerabianie(unittest.TestCase):
    def test_pola_i_pojazdy(self):
        znane = {}
        odpowiedz = {"ac": [
            {"hex": "aaaaaa", "flight": "AAA1    ", "type": "adsb_icao", "category": "A3", "t": "A320",
             "lat": 52.12345, "lon": 20.98765, "alt_baro": "ground", "gs": 12.4, "calc_track": 81.6,
             "geom_rate": -64, "seen_pos": 0.6},
            {"hex": "bbbbbb", "type": "adsb_icao_nt", "category": "C2", "lat": 52.1, "lon": 20.9},
            {"hex": "cccccc", "type": "mlat", "lat": 52.2, "lon": 21.0, "alt_baro": 1500},
            {"hex": "dddddd", "alt_baro": 100},
        ]}
        self.assertEqual(przerob(odpowiedz, znane), [
            ["aaaaaa", 521234, 209876, -1, 12, 82, -64, 1],
            ["cccccc", 522000, 210000, 1500, None, None, None, None],
        ])
        self.assertEqual(znane, {"aaaaaa": ["AAA1", "a", "A3", "A320"], "cccccc": ["", "mlat", "", ""]})
        # Znak, który pojawił się później, uzupełnia opis.
        przerob({"ac": [{"hex": "cccccc", "flight": "CCC3", "type": "mlat", "lat": 52, "lon": 21}]}, znane)
        self.assertEqual(znane["cccccc"][0], "CCC3")


if __name__ == "__main__":
    unittest.main()
