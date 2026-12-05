"""tools/odswiezono.py: publiczny czas odświeżenia i zabezpieczenie przed publikacją prawdziwych danych."""
import json
import sys
import tempfile
import unittest
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
import odswiezono  # noqa: E402


class Odswiezono(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.baza = Path(t.name)
        self.strona = self.baza / "strona"
        self.strona.mkdir()
        self.prawdziwe = self.baza / "dane.json"
        self.prawdziwe.write_text('{"wygenerowano_utc":"2026-12-06T15:30:00Z","stopy":[1]}', encoding="utf-8")
        (self.strona / "dane.json").write_text('{"mock":true,"wygenerowano_utc":"2026-12-01T14:42:00Z"}', encoding="utf-8")

    def test_zapisuje_sam_czas(self):
        odswiezono.zrob(self.prawdziwe, self.strona)
        self.assertEqual(json.loads((self.strona / "odswiezono.json").read_text()),
                         {"wygenerowano_utc": "2026-12-06T15:30:00Z"})

    def test_mock_z_repo_jest_mockiem_i_ma_czas(self):
        mock = json.loads((KORZEN / "mock" / "dane.json").read_text(encoding="utf-8"))
        self.assertIs(mock["mock"], True)

    def test_publiczny_nie_jest_przykladowy_to_blad(self):
        (self.strona / "dane.json").write_text('{"wygenerowano_utc":"2026-12-06T15:30:00Z"}', encoding="utf-8")
        with self.assertRaises(SystemExit):
            odswiezono.zrob(self.prawdziwe, self.strona)
        self.assertFalse((self.strona / "odswiezono.json").exists())

    def test_kopia_prawdziwego_to_blad(self):
        (self.strona / "dane.json").write_bytes(self.prawdziwe.read_bytes())
        with self.assertRaises(SystemExit):
            odswiezono.zrob(self.prawdziwe, self.strona)

    def test_zly_czas_to_blad(self):
        self.prawdziwe.write_text('{"wygenerowano_utc":"wczoraj"}', encoding="utf-8")
        with self.assertRaises(SystemExit):
            odswiezono.zrob(self.prawdziwe, self.strona)


if __name__ == "__main__":
    unittest.main()
