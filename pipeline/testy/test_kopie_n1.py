"""N1, etap 1 (tools/kopie_n1.py) na lokalnych repo zamiast GitHuba: publiczne (origin) i prywatne (bare)."""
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
import kopie_n1  # noqa: E402

TOZ = ["-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false"]


def git(katalog, *p):
    return subprocess.run(["git", *TOZ, *p], cwd=katalog, check=True, capture_output=True, text=True).stdout.strip()


def zapisz(katalog, sciezka, tekst):
    p = Path(katalog) / sciezka
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(tekst, encoding="utf-8", newline="\n")


class KopieN1(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        b = Path(t.name)
        self.baza = b
        self.pub, self.priv, self.repo = b / "pub.git", b / "priv.git", b / "repo"
        git(b, "init", "-q", "--bare", str(self.pub))
        git(b, "init", "-q", "--bare", str(self.priv))
        git(b, "init", "-q", str(self.repo))
        git(self.repo, "remote", "add", "origin", str(self.pub))
        git(self.repo, "switch", "-q", "-c", "main")
        zapisz(self.repo, "pipeline/testy/nagrania/a.json", '{"a":1}\n')
        zapisz(self.repo, "tests/f8/b.json", '{"b":2}\n')
        zapisz(self.repo, "inny.txt", "x\n")
        git(self.repo, "add", "-A")
        git(self.repo, "commit", "-q", "-m", "main")
        git(self.repo, "switch", "-q", "--orphan", "dane")
        for i in range(3):
            zapisz(self.repo, "stan.json", f'{{"v":{i}}}\n')
            git(self.repo, "add", "-A")
            git(self.repo, "commit", "-q", "-m", f"dane {i}")
        git(self.repo, "push", "-q", "origin", "main", "dane")
        git(self.repo, "fetch", "-q", "origin", "+refs/heads/*:refs/remotes/origin/*")
        # prywatne repo: main z tym samym stan.json co dane
        pr = b / "pr"
        git(b, "init", "-q", str(pr))
        git(pr, "switch", "-q", "-c", "main")
        zapisz(pr, "stan.json", '{"v":2}\n')
        zapisz(pr, "dane.json", "{}\n")
        git(pr, "add", "-A")
        git(pr, "commit", "-q", "-m", "p")
        git(pr, "push", "-q", str(self.priv), "main")
        self.pr = pr

    def refy(self):
        return set(git(self.priv, "for-each-ref", "--format=%(refname)").split())

    def uruchom(self, **kw):
        return kopie_n1.kopie(str(self.repo), str(self.priv), "", pauza=0, **kw)

    def test_pelny_przebieg(self):
        linie = self.uruchom()
        self.assertEqual(self.refy(), {"refs/heads/main", "refs/heads/archiwum-dane", "refs/heads/nagrania"})
        self.assertEqual(git(self.priv, "rev-list", "--count", "archiwum-dane"), "3")
        self.assertEqual(git(self.priv, "rev-parse", "archiwum-dane"), git(self.repo, "rev-parse", "origin/dane"))
        self.assertEqual(git(self.priv, "show", "nagrania:tests/f8/b.json"), '{"b":2}')
        self.assertEqual(git(self.priv, "show", "nagrania:pipeline/testy/nagrania/a.json"), '{"a":1}')
        self.assertNotIn("inny.txt", git(self.priv, "ls-tree", "-r", "--name-only", "nagrania"))
        self.assertEqual(git(self.priv, "rev-parse", "main"), git(self.pr, "rev-parse", "HEAD"))  # main nietknięte
        self.assertIn("1.1 stan.json zgodny", linie[0])
        self.assertIn("3 commitów", linie[1])
        self.assertIn("docs/08_dzienne_10y.md", linie[3])

    def test_powtorka_bez_zmian_jest_ok(self):
        self.uruchom()
        pierwszy = git(self.priv, "rev-parse", "nagrania")
        linie = self.uruchom()
        self.assertEqual(git(self.priv, "rev-parse", "nagrania"), pierwszy)
        self.assertIn("bez zmian", linie[2])

    def test_nowy_commit_dane_przesuwa_archiwum_bez_force(self):
        self.uruchom()
        git(self.repo, "switch", "-q", "dane")
        zapisz(self.repo, "nowy.txt", "n\n")
        git(self.repo, "add", "-A")
        git(self.repo, "commit", "-q", "-m", "dane 3")
        git(self.repo, "push", "-q", "origin", "dane")
        git(self.repo, "fetch", "-q", "origin", "+refs/heads/*:refs/remotes/origin/*")
        self.uruchom()
        self.assertEqual(git(self.priv, "rev-list", "--count", "archiwum-dane"), "4")

    def test_nagrania_zmiana_to_nowy_commit_na_koncu(self):
        self.uruchom()
        git(self.repo, "switch", "-q", "main")
        zapisz(self.repo, "tests/f8/c.json", "{}\n")
        git(self.repo, "add", "-A")
        git(self.repo, "commit", "-q", "-m", "c")
        git(self.repo, "push", "-q", "origin", "main")
        git(self.repo, "fetch", "-q", "origin", "+refs/heads/*:refs/remotes/origin/*")
        self.uruchom()
        self.assertEqual(git(self.priv, "rev-list", "--count", "nagrania"), "2")
        self.assertIn("tests/f8/c.json", git(self.priv, "ls-tree", "-r", "--name-only", "nagrania"))

    def test_rozny_stan_to_blad_i_nic_nie_zapisano(self):
        zapisz(self.pr, "stan.json", '{"v":999}\n')
        git(self.pr, "add", "-A")
        git(self.pr, "commit", "-q", "-m", "inny")
        git(self.pr, "push", "-q", "--force", str(self.priv), "main")
        with self.assertRaises(kopie_n1.Blad) as e:
            self.uruchom(proby=2)
        self.assertIn("różni się", str(e.exception))
        self.assertEqual(self.refy(), {"refs/heads/main"})

    def test_brak_stanu_w_prywatnym_to_blad(self):
        git(self.pr, "rm", "-q", "stan.json")
        git(self.pr, "commit", "-q", "-m", "bez")
        git(self.pr, "push", "-q", "--force", str(self.priv), "main")
        with self.assertRaises(kopie_n1.Blad):
            self.uruchom(proby=1)
        self.assertEqual(self.refy(), {"refs/heads/main"})

    def test_niedostepne_prywatne_repo_to_blad(self):
        with self.assertRaises(kopie_n1.Blad):
            kopie_n1.kopie(str(self.repo), str(self.baza / "nie-ma.git"), "", proby=1, pauza=0)

    def test_rozbiezne_archiwum_nie_jest_nadpisane(self):
        obce = self.baza / "obce"
        git(self.baza, "init", "-q", str(obce))
        zapisz(obce, "x", "x\n")
        git(obce, "add", "-A")
        git(obce, "commit", "-q", "-m", "obcy")
        git(obce, "push", "-q", str(self.priv), "HEAD:refs/heads/archiwum-dane")
        obcy = git(self.priv, "rev-parse", "archiwum-dane")
        with self.assertRaises(kopie_n1.Blad):
            self.uruchom()
        self.assertEqual(git(self.priv, "rev-parse", "archiwum-dane"), obcy)
        self.assertNotIn("refs/heads/nagrania", self.refy())

    def test_plytkie_repo_to_blad(self):
        plytkie = self.baza / "plytkie"
        git(self.baza, "clone", "-q", "--depth=1", "--branch", "dane", self.pub.as_uri(), str(plytkie))
        git(plytkie, "fetch", "-q", "--depth=1", "origin", "+refs/heads/main:refs/remotes/origin/main")
        with self.assertRaises(kopie_n1.Blad) as e:
            kopie_n1.kopie(str(plytkie), str(self.priv), "", proby=1, pauza=0)
        self.assertIn("płytkie", str(e.exception))

    def test_zapis_tylko_na_dozwolone_galezie(self):
        for cel in ("refs/heads/main", "refs/heads/dane", "refs/heads/stan", "+refs/heads/nagrania"):
            with self.assertRaises(kopie_n1.Blad):
                kopie_n1.wyslij(str(self.repo), "HEAD", cel, str(self.priv), None)
        self.assertEqual(self.refy(), {"refs/heads/main"})

    def test_brak_plikow_nagran_w_main_to_blad(self):
        git(self.repo, "switch", "-q", "main")
        git(self.repo, "rm", "-rq", "tests/f8")
        git(self.repo, "commit", "-q", "-m", "bez f8")
        git(self.repo, "push", "-q", "origin", "main")
        git(self.repo, "fetch", "-q", "origin", "+refs/heads/*:refs/remotes/origin/*")
        with self.assertRaises(kopie_n1.Blad):
            self.uruchom()

    def test_main_bez_klucza_konczy_czerwono(self):
        wyj = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": ""}), redirect_stdout(wyj), \
                mock.patch.object(sys, "argv", ["x", "kopie", "--adres", str(self.priv), "--repo", str(self.repo)]):
            with self.assertRaises(SystemExit) as e:
                kopie_n1.main()
        self.assertEqual(e.exception.code, 1)
        self.assertIn("::error", wyj.getvalue())

    def test_main_blad_nie_wypisuje_klucza(self):
        wyj = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": "TAJNY-KLUCZ-123"}), redirect_stdout(wyj), \
                mock.patch.object(sys, "argv", ["x", "kopie", "--adres", str(self.baza / "nie-ma.git"),
                                                 "--repo", str(self.repo)]):
            with self.assertRaises(SystemExit):
                kopie_n1.main()
        self.assertIn("::error", wyj.getvalue())
        self.assertNotIn("TAJNY-KLUCZ-123", wyj.getvalue())

    def test_przywroc_kopiuje_prywatny_stan_na_dane_bez_force(self):
        git(self.repo, "switch", "-q", "dane")
        zapisz(self.pr, "stan.json", '{"v":50}\n')
        zapisz(self.pr, "historia/2026.csv", "d\n")
        git(self.pr, "add", "-A")
        git(self.pr, "commit", "-q", "-m", "nowszy")
        git(self.pr, "push", "-q", "--force", str(self.priv), "main")
        linie = kopie_n1.przywroc(str(self.repo), str(self.priv), "")
        self.assertIn("Przywrócono", linie[0])
        self.assertEqual(git(self.pub, "show", "dane:stan.json"), '{"v":50}')
        self.assertEqual(git(self.pub, "rev-list", "--count", "dane"), "4")

    def galaz_prywatna(self, galaz, godzina, pliki):
        """Gałąź prywatnego repo z jednym commitem o zadanym czasie (nadpisuje poprzednią)."""
        r = self.baza / f"g-{galaz}-{godzina}"
        git(self.baza, "init", "-q", str(r))
        git(r, "switch", "-q", "-c", galaz)
        for nazwa, tekst in pliki.items():
            zapisz(r, nazwa, tekst)
        git(r, "add", "-A")
        data = f"2026-12-10T{godzina:02d}:00:00Z"
        with mock.patch.dict(os.environ, {"GIT_COMMITTER_DATE": data, "GIT_AUTHOR_DATE": data}):
            git(r, "commit", "-q", "-m", galaz)
        git(r, "push", "-q", "--force", str(self.priv), f"HEAD:refs/heads/{galaz}")

    def test_przywroc_po_etapie_2_bierze_stan_z_kalendarzem(self):
        stan = '{"v":70,"kalendarz":{"pop":{"fomc_12":{"pop":1}},"komunikat":{},"dziennik":{}}}\n'
        self.galaz_prywatna("stan", 9, {"stan.json": stan, "dane.json": '{"d":1}\n', "kalendarz.json": '{"k":1}\n',
                                        "historia/2026.csv": "h\n", "README.md": "opis stanu\n"})
        self.galaz_prywatna("main", 10, {"dane.json": '{"d":1}\n', "kalendarz.json": '{"k":1}\n'})  # bez stan.json
        git(self.repo, "switch", "-q", "dane")
        linie = kopie_n1.przywroc(str(self.repo), str(self.priv), "")
        self.assertIn("gałąź stan, z kalendarzem", linie[0])
        self.assertEqual(git(self.pub, "show", "dane:stan.json"), stan.strip())
        self.assertEqual(git(self.pub, "show", "dane:kalendarz.json"), '{"k":1}')
        self.assertEqual(git(self.pub, "show", "dane:dane.json"), '{"d":1}')
        self.assertNotIn("README.md", git(self.pub, "ls-tree", "--name-only", "dane"))

    def test_przywroc_po_cofnieciu_bierze_nowszy_main_a_nie_stara_galaz_stan(self):
        self.galaz_prywatna("stan", 9, {"stan.json": '{"v":"stary"}\n'})
        self.galaz_prywatna("main", 12, {"stan.json": '{"v":"nowy"}\n', "dane.json": "{}\n"})
        git(self.repo, "switch", "-q", "dane")
        self.assertIn("gałąź main", kopie_n1.przywroc(str(self.repo), str(self.priv), "")[0])
        self.assertEqual(git(self.pub, "show", "dane:stan.json"), '{"v":"nowy"}')

    def test_przywroc_nie_kasuje_kalendarza_gdy_zrodlo_go_nie_ma(self):
        git(self.repo, "switch", "-q", "dane")
        zapisz(self.repo, "kalendarz.json", '{"k":"z dane"}\n')
        git(self.repo, "add", "-A")
        git(self.repo, "commit", "-q", "-m", "kal")
        git(self.repo, "push", "-q", "origin", "dane")
        self.galaz_prywatna("stan", 9, {"stan.json": '{"v":71}\n'})
        self.galaz_prywatna("main", 8, {"dane.json": "{}\n"})
        kopie_n1.przywroc(str(self.repo), str(self.priv), "")
        self.assertEqual(git(self.pub, "show", "dane:kalendarz.json"), '{"k":"z dane"}')

    def test_przywroc_bez_stanu_w_prywatnym_to_blad(self):
        self.galaz_prywatna("main", 8, {"dane.json": "{}\n"})
        git(self.repo, "switch", "-q", "dane")
        przed = git(self.pub, "rev-parse", "dane")
        with self.assertRaises(kopie_n1.Blad):
            kopie_n1.przywroc(str(self.repo), str(self.priv), "")
        self.assertEqual(git(self.pub, "rev-parse", "dane"), przed)

    def test_kopie_po_etapie_2_mowia_wprost(self):
        self.galaz_prywatna("stan", 9, {"stan.json": '{"v":2}\n'})
        self.galaz_prywatna("main", 9, {"dane.json": "{}\n"})
        with self.assertRaises(kopie_n1.Blad) as e:
            self.uruchom(proby=1)
        self.assertIn("etap 2 jest już wdrożony", str(e.exception))
        self.assertNotIn("refs/heads/archiwum-dane", self.refy())

    def test_przywroc_nie_dziala_poza_galezia_dane(self):
        git(self.repo, "switch", "-q", "main")
        with self.assertRaises(kopie_n1.Blad):
            kopie_n1.przywroc(str(self.repo), str(self.priv), "")


if __name__ == "__main__":
    unittest.main()
