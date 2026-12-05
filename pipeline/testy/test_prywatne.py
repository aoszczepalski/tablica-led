"""Stan automatu w prywatnym repo (tools/prywatne_repo.py) na lokalnym repo zamiast GitHuba."""
import base64
import hashlib
import io
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from datetime import datetime, timezone
from pathlib import Path
from unittest import mock

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
import prywatne_repo  # noqa: E402

TOZ = ["-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false"]


def git(katalog, *polecenie):
    return subprocess.run(["git", *TOZ, *polecenie], cwd=katalog, check=True, capture_output=True,
                          text=True).stdout.strip()


def zapisz(katalog, sciezka, tekst):
    p = Path(katalog) / sciezka
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(tekst, encoding="utf-8", newline="\n")


class PrywatneRepo(unittest.TestCase):
    def setUp(self):
        self.tymczasowy = tempfile.TemporaryDirectory()
        self.addCleanup(self.tymczasowy.cleanup)
        self.baza = Path(self.tymczasowy.name)
        self.cel = self.baza / "cel.git"
        git(self.baza, "init", "-q", "--bare", str(self.cel))
        self.stan = self.baza / "build" / "stan"

    def wstaw_main(self, **pliki):
        """Poprzedni układ: stan na main (przed wdrożeniem N1)."""
        r = self.baza / "start"
        git(self.baza, "init", "-q", str(r))
        git(r, "symbolic-ref", "HEAD", "refs/heads/main")
        for nazwa, tekst in pliki.items():
            zapisz(r, nazwa, tekst)
        git(r, "add", "-A")
        git(r, "commit", "-q", "-m", "stary")
        git(r, "push", "-q", "--force", str(self.cel), "HEAD:refs/heads/main")

    def obieg(self, wersja):
        """Jeden przebieg automatu: pobierz, zmień stan, zapisz."""
        if self.stan.exists():
            shutil_rmtree(self.stan)
        galaz = prywatne_repo.pobierz(str(self.cel), self.stan, "udawany")
        zapisz(self.stan, "stan.json", f'{{"wersja":1,"n":{wersja}}}\n')
        zapisz(self.stan, "dane.json", f'{{"n":{wersja}}}\n')
        zapisz(self.stan, "historia/2026.csv", f"d{wersja}\n")
        zapisz(self.stan, "cos.tmp", "x\n")
        prywatne_repo.zapisz(self.stan, str(self.cel), "udawany")
        return galaz

    # (a) pobieranie: fail closed
    def test_blad_klonu_to_wyjatek_i_nic_nie_powstaje(self):
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.pobierz(str(self.baza / "nie-ma.git"), self.stan, "udawany")
        self.assertFalse(self.stan.exists())

    def test_puste_repo_bez_stanu_to_blad(self):
        with self.assertRaises(prywatne_repo.Blad) as e:
            prywatne_repo.pobierz(str(self.cel), self.stan, "udawany")
        self.assertIn("nie zaczynam z pustym stanem", str(e.exception))

    def test_brak_stan_json_to_blad(self):
        self.wstaw_main(**{"dane.json": "{}\n"})
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.pobierz(str(self.cel), self.stan, "udawany")

    def test_uszkodzony_stan_json_to_blad(self):
        self.wstaw_main(**{"stan.json": "{nie json", "dane.json": "{}\n"})
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.pobierz(str(self.cel), self.stan, "udawany")

    def test_zapis_bez_pobrania_i_bez_dane_json_to_blad(self):
        self.stan.mkdir(parents=True)
        zapisz(self.stan, "stan.json", "{}\n")
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.zapisz(self.stan, str(self.cel), "udawany")
        self.assertEqual(git(self.cel, "for-each-ref"), "")

    def test_main_bez_klucza_konczy_czerwono_i_nic_nie_zapisuje(self):
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": ""}), redirect_stdout(wyjscie), \
                mock.patch.object(sys, "argv", ["x", "pobierz", str(self.stan), "--adres", str(self.cel)]):
            with self.assertRaises(SystemExit) as e:
                prywatne_repo.main()
        self.assertEqual(e.exception.code, 1)
        self.assertIn("::error title=Prywatne repo::pobierz: brak sekretu", wyjscie.getvalue())
        self.assertEqual(git(self.cel, "for-each-ref"), "")

    def test_main_blad_klonu_czerwony_bez_klucza_w_dzienniku(self):
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": "TAJNY-KLUCZ-123"}), redirect_stdout(wyjscie), \
                mock.patch.object(sys, "argv", ["x", "pobierz", str(self.stan), "--adres", str(self.cel / "nie-ma")]):
            with self.assertRaises(SystemExit):
                prywatne_repo.main()
        self.assertIn("::error", wyjscie.getvalue())
        self.assertNotIn("TAJNY-KLUCZ-123", wyjscie.getvalue())
        self.assertFalse(self.stan.exists())

    def test_main_udany_zapis_potwierdza_adnotacja_bez_liczb(self):
        self.wstaw_main(**{"stan.json": '{"wersja":1}\n', "dane.json": "{}\n"})
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": "udawany"}), redirect_stdout(wyjscie):
            with mock.patch.object(sys, "argv", ["x", "pobierz", str(self.stan), "--adres", str(self.cel)]):
                prywatne_repo.main()
            zapisz(self.stan, "dane.json", '{"wartosc":6.05}')
            with mock.patch.object(sys, "argv", ["x", "zapisz", str(self.stan), "--adres", str(self.cel)]):
                prywatne_repo.main()
        self.assertIn("::notice title=Prywatne repo::Zapisane w prywatnym repo", wyjscie.getvalue())
        self.assertNotIn("6.05", wyjscie.getvalue())

    # migracja z poprzedniego układu
    def test_pierwszy_przebieg_czyta_main_i_tworzy_gałąź_stan(self):
        self.wstaw_main(**{"stan.json": '{"wersja":1,"n":0}\n', "dane.json": "{}\n", "README.md": "stary\n"})
        self.assertEqual(self.obieg(1), "main")
        self.assertEqual(git(self.cel, "show", "stan:stan.json"), '{"wersja":1,"n":1}')
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "1")
        self.assertEqual(self.obieg(2), "stan")
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "2")

    def test_stan_ma_pierwszenstwo_przed_main(self):
        self.wstaw_main(**{"stan.json": '{"wersja":1,"n":0}\n', "dane.json": "{}\n"})
        self.obieg(5)
        git(self.baza / "start", "push", "-q", "--force", str(self.cel), "HEAD:refs/heads/main")
        zapisz(self.baza / "start", "stan.json", '{"wersja":1,"n":-1}\n')
        git(self.baza / "start", "commit", "-qam", "stary stan na main")
        git(self.baza / "start", "push", "-q", "--force", str(self.cel), "HEAD:refs/heads/main")
        shutil_rmtree(self.stan)
        prywatne_repo.pobierz(str(self.cel), self.stan, "udawany")
        self.assertIn('"n":5', (self.stan / "stan.json").read_text())

    # (c) stan na gałęzi, której nic nie nadpisuje
    def test_main_to_tylko_dane_json_a_stan_jest_na_osobnej_galezi(self):
        self.wstaw_main(**{"stan.json": '{"wersja":1,"n":0}\n', "dane.json": "{}\n"})
        self.obieg(1)
        self.assertEqual(sorted(git(self.cel, "ls-tree", "--name-only", "main").split()), ["README.md", "dane.json"])
        self.assertEqual(git(self.cel, "rev-list", "--count", "main"), "1")
        self.assertNotIn("cos.tmp", git(self.cel, "ls-tree", "-r", "--name-only", "stan"))

    def test_force_push_na_main_nie_gubi_stanu(self):
        self.wstaw_main(**{"stan.json": '{"wersja":1,"n":0}\n', "dane.json": "{}\n"})
        for n in (1, 2, 3):
            self.obieg(n)
        przed = git(self.cel, "rev-parse", "stan")
        # ktoś (albo następny przebieg) nadpisuje main siłą czymkolwiek
        git(self.baza / "start", "push", "-q", "--force", str(self.cel), "HEAD:refs/heads/main")
        obcy = self.baza / "obcy"
        git(self.baza, "init", "-q", str(obcy))
        zapisz(obcy, "smiec", "x\n")
        git(obcy, "add", "-A")
        git(obcy, "commit", "-q", "-m", "obcy")
        git(obcy, "push", "-q", "--force", str(self.cel), "HEAD:refs/heads/main")
        self.assertEqual(git(self.cel, "rev-parse", "stan"), przed)
        shutil_rmtree(self.stan)
        self.assertEqual(prywatne_repo.pobierz(str(self.cel), self.stan, "udawany"), "stan")
        self.assertIn('"n":3', (self.stan / "stan.json").read_text())
        self.assertEqual((self.stan / "historia" / "2026.csv").read_text().strip(), "d3")
        self.obieg(4)  # i dalej działa; historia stanu rośnie, nic nie ginie
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "4")

    def test_zapis_stanu_nie_jest_wymuszany(self):
        """Gdy ktoś dopisał na stan w międzyczasie, zapis jest odrzucony (czerwony), main nietknięte."""
        self.wstaw_main(**{"stan.json": '{"wersja":1,"n":0}\n', "dane.json": "{}\n"})
        self.obieg(1)
        shutil_rmtree(self.stan)
        prywatne_repo.pobierz(str(self.cel), self.stan, "udawany")
        inny = self.baza / "inny"
        git(self.baza, "clone", "-q", "--branch", "stan", str(self.cel), str(inny))
        zapisz(inny, "stan.json", '{"wersja":1,"n":77}\n')
        git(inny, "commit", "-qam", "rownolegly")
        git(inny, "push", "-q", str(self.cel), "HEAD:refs/heads/stan")
        main_przed, stan_przed = git(self.cel, "rev-parse", "main"), git(self.cel, "rev-parse", "stan")
        zapisz(self.stan, "stan.json", '{"wersja":1,"n":2}\n')
        zapisz(self.stan, "dane.json", '{"n":2}\n')
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.zapisz(self.stan, str(self.cel), "udawany")
        self.assertEqual(git(self.cel, "rev-parse", "main"), main_przed)
        self.assertEqual(git(self.cel, "rev-parse", "stan"), stan_przed)

    # (f) dobowa kopia
    def test_kopia_dobowa_raz_na_dobe(self):
        self.wstaw_main(**{"stan.json": '{"wersja":1,"n":0}\n', "dane.json": "{}\n"})
        self.obieg(1)
        d1 = datetime(2026, 12, 6, 8, 0, tzinfo=timezone.utc)
        self.assertTrue(prywatne_repo.kopia_dobowa(self.stan, str(self.cel), "udawany", d1))
        self.assertFalse(prywatne_repo.kopia_dobowa(self.stan, str(self.cel), "udawany", d1.replace(hour=20)))
        self.assertEqual(git(self.cel, "rev-list", "--count", "kopie"), "1")
        zapisz(self.stan, "stan.json", '{"wersja":1,"n":9}\n')
        d2 = datetime(2026, 12, 7, 0, 5, tzinfo=timezone.utc)
        self.assertTrue(prywatne_repo.kopia_dobowa(self.stan, str(self.cel), "udawany", d2))
        self.assertEqual(git(self.cel, "rev-list", "--count", "kopie"), "2")
        self.assertEqual(git(self.cel, "show", "kopie:stan.json"), '{"wersja":1,"n":9}')
        self.assertIn("historia/2026.csv", git(self.cel, "ls-tree", "-r", "--name-only", "kopie"))
        self.assertNotIn("cos.tmp", git(self.cel, "ls-tree", "-r", "--name-only", "kopie"))
        # main i stan nietknięte
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "1")

    def test_klucz_serwera_ma_ogloszony_odcisk(self):
        klucz = base64.b64decode(prywatne_repo.KLUCZ_GITHUBA.split()[2])
        odcisk = base64.b64encode(hashlib.sha256(klucz).digest()).decode().rstrip("=")
        self.assertEqual(odcisk, "+DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU")


def shutil_rmtree(p):
    import shutil
    import stat

    def zapisywalne(f, sciezka, _):
        os.chmod(sciezka, stat.S_IWRITE)
        f(sciezka)
    shutil.rmtree(p, onerror=zapisywalne)


if __name__ == "__main__":
    unittest.main()
