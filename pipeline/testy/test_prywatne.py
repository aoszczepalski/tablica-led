"""Kopia danych w prywatnym repo (tools/prywatne_repo.py) na lokalnym repo zamiast GitHuba."""
import base64
import hashlib
import io
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
import prywatne_repo  # noqa: E402


def git(katalog, *polecenie):
    return subprocess.run(["git", *polecenie], cwd=katalog, check=True, capture_output=True, text=True).stdout


class PrywatneRepo(unittest.TestCase):
    def setUp(self):
        self.tymczasowy = tempfile.TemporaryDirectory()
        self.addCleanup(self.tymczasowy.cleanup)
        baza = Path(self.tymczasowy.name)
        self.cel = baza / "cel.git"
        git(baza, "init", "-q", "--bare", str(self.cel))
        self.stan = baza / "stan"
        (self.stan / "historia").mkdir(parents=True)
        (self.stan / ".git").write_text("gitdir: gdzie-indziej\n")  # katalog stanu bywa drzewem roboczym
        (self.stan / "stan.json").write_text("{}\n")
        (self.stan / "historia" / "2026.csv").write_text("data\n")

    def test_jeden_commit_nadpisywany(self):
        for wersja in ("pierwsza", "druga"):
            (self.stan / "dane.json").write_text(wersja + "\n")
            pliki = prywatne_repo.wyslij(self.stan, str(self.cel))
        self.assertEqual(pliki, ["README.md", "dane.json", "historia/2026.csv", "stan.json"])
        self.assertEqual(git(self.cel, "rev-list", "--count", "main").strip(), "1")
        self.assertEqual(git(self.cel, "show", "main:dane.json").replace("\r", ""), "druga\n")

    def test_bez_klucza_nic_nie_robi(self):
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": ""}), redirect_stdout(wyjscie), \
                mock.patch.object(sys, "argv", ["x", str(self.stan), "--adres", str(self.cel)]):
            prywatne_repo.main()
        self.assertIn("::notice title=Prywatne repo::Brak sekretu", wyjscie.getvalue())
        self.assertEqual(git(self.cel, "for-each-ref").strip(), "")

    def test_udany_zapis_potwierdza_adnotacja_bez_liczb(self):
        (self.stan / "dane.json").write_text('{"wartosc":6.05}')
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": "udawany"}), redirect_stdout(wyjscie), \
                mock.patch.object(sys, "argv", ["x", str(self.stan), "--adres", str(self.cel)]):
            prywatne_repo.main()
        self.assertIn("::notice title=Prywatne repo::Zapisane w prywatnym repo: 4 plik", wyjscie.getvalue())
        self.assertNotIn("6.05", wyjscie.getvalue())

    def test_blad_nie_wypisuje_klucza(self):
        (self.stan / "dane.json").write_text("x\n")
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": "TAJNY-KLUCZ-123"}), redirect_stdout(wyjscie), \
                mock.patch.object(sys, "argv", ["x", str(self.stan), "--adres", str(self.cel / "nie-ma")]):
            with self.assertRaises(SystemExit):
                prywatne_repo.main()
        self.assertIn("::warning", wyjscie.getvalue())
        self.assertNotIn("TAJNY-KLUCZ-123", wyjscie.getvalue())

    def test_klucz_serwera_ma_ogloszony_odcisk(self):
        klucz = base64.b64decode(prywatne_repo.KLUCZ_GITHUBA.split()[2])
        odcisk = base64.b64encode(hashlib.sha256(klucz).digest()).decode().rstrip("=")
        self.assertEqual(odcisk, "+DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU")


if __name__ == "__main__":
    unittest.main()
