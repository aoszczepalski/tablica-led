"""Stan automatu w prywatnym repo (tools/prywatne_repo.py) na lokalnym repo zamiast GitHuba.

Adres podajemy jako file://, żeby klon z --depth był naprawdę płytki, jak z GitHuba.
"""
import base64
import hashlib
import io
import json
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
import kopie_n1  # noqa: E402
import prywatne_repo  # noqa: E402
from pipeline import kopia_znacznik  # noqa: E402
from pipeline.stan import Stan  # noqa: E402

TOZ = ["-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false"]


def git(katalog, *polecenie):
    return subprocess.run(["git", *TOZ, *polecenie], cwd=katalog, check=True, capture_output=True,
                          text=True, encoding="utf-8").stdout.strip()


def zapisz(katalog, sciezka, tekst):
    p = Path(katalog) / sciezka
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(tekst, encoding="utf-8", newline="\n")


class Baza(unittest.TestCase):
    def setUp(self):
        self.tymczasowy = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(self.tymczasowy.cleanup)
        self.baza = Path(self.tymczasowy.name)
        self.cel = self.baza / "cel.git"
        git(self.baza, "init", "-q", "--bare", str(self.cel))
        self.adres = self.cel.as_uri()
        self.stan = self.baza / "build" / "stan"
        self.nr = 0

    def galaz(self, nazwa, pliki, godzina=None):
        """Gałąź prywatnego repo z jednym nowym commitem (nadpisuje poprzednią)."""
        self.nr += 1
        r = self.baza / f"g{self.nr}"
        git(self.baza, "init", "-q", str(r))
        git(r, "symbolic-ref", "HEAD", f"refs/heads/{nazwa}")
        for sciezka, tekst in pliki.items():
            zapisz(r, sciezka, tekst)
        git(r, "add", "-A")
        srodowisko = {}
        if godzina is not None:
            data = f"2026-12-01T{godzina:02d}:00:00Z"  # przeszłość: commity automatu mają czas zegara
            srodowisko = {"GIT_COMMITTER_DATE": data, "GIT_AUTHOR_DATE": data}
        with mock.patch.dict(os.environ, srodowisko):
            git(r, "commit", "-q", "-m", nazwa)
        git(r, "push", "-q", "--force", str(self.cel), f"HEAD:refs/heads/{nazwa}")

    def stary_uklad(self, n=0, godzina=8, **dodatkowe):
        """Przed N1: cały stan na main prywatnego repo (tak pisze obecny automat)."""
        pliki = {"stan.json": f'{{"wersja":1,"n":{n}}}\n', "dane.json": f'{{"n":{n}}}\n',
                 "kalendarz.json": f'{{"k":{n}}}\n', "historia/2026.csv": f"d{n}\n", "README.md": "stary\n"}
        pliki.update(dodatkowe)
        self.galaz("main", pliki, godzina)

    def pobierz(self):
        if self.stan.exists():
            prywatne_repo.usun(self.stan)
        return prywatne_repo.pobierz(self.adres, self.stan, "")

    def obieg(self, n, kalendarz=True):
        """Jeden przebieg automatu jak w strona.yml: pobierz, zmień stan, zapisz, publikuj."""
        zrodlo = self.pobierz()
        zapisz(self.stan, "stan.json", f'{{"wersja":1,"n":{n}}}\n')
        zapisz(self.stan, "dane.json", f'{{"n":{n}}}\n')
        if kalendarz:
            zapisz(self.stan, "kalendarz.json", f'{{"k":{n}}}\n')
        zapisz(self.stan, "historia/2026.csv", f"d{n}\n")
        zapisz(self.stan, "cos.tmp", "x\n")
        prywatne_repo.zapisz(self.stan, self.adres, "")
        prywatne_repo.publikuj(self.stan, self.adres, "")
        return zrodlo

    def pliki(self, galaz):
        return sorted(git(self.cel, "ls-tree", "-r", "--name-only", galaz).split())

    def pokaz(self, galaz, plik):
        return git(self.cel, "show", f"{galaz}:{plik}")


class Pobieranie(Baza):
    def test_blad_klonu_to_wyjatek_i_nic_nie_powstaje(self):
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.pobierz((self.baza / "nie-ma.git").as_uri(), self.stan, "")
        self.assertFalse(self.stan.exists())

    def test_puste_repo_i_brak_stan_json_to_blad(self):
        with self.assertRaises(prywatne_repo.Blad) as e:
            self.pobierz()
        self.assertIn("nie zaczynam z pustym stanem", str(e.exception))
        self.galaz("main", {"dane.json": "{}\n"})
        with self.assertRaises(prywatne_repo.Blad):
            self.pobierz()

    def test_uszkodzony_stan_bez_poprzedniej_wersji_to_blad(self):
        self.galaz("main", {"stan.json": "{nie json", "dane.json": "{}\n"})
        with self.assertRaises(prywatne_repo.Blad):
            self.pobierz()
        self.assertFalse(self.stan.exists())

    def test_uszkodzony_najnowszy_stan_bierze_poprzedni_commit(self):
        """Audyt B3 działa dalej: klon ma dwa commity, pipeline/stan.py odzyskuje stan z poprzedniego."""
        self.stary_uklad()
        self.obieg(1)
        self.obieg(2)
        r = self.baza / "psuj"
        git(self.baza, "clone", "-q", "--branch", "stan", str(self.cel), str(r))
        zapisz(r, "stan.json", '{"wersja":1,')
        git(r, "commit", "-qam", "psuj")
        git(r, "push", "-q", str(self.cel), "HEAD:refs/heads/stan")
        self.assertEqual(self.pobierz(), "stan")
        stan = Stan(self.stan)
        self.assertEqual(stan.dane.get("n"), 2)
        self.assertFalse(stan.pusty_po_uszkodzeniu)

    def test_pierwszy_przebieg_czyta_main_potem_stan(self):
        self.stary_uklad()
        self.assertEqual(self.obieg(1), "main")
        self.assertEqual(self.pokaz("stan", "stan.json"), '{"wersja":1,"n":1}')
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "1")
        self.assertEqual(self.obieg(2), "stan")
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "2")

    def test_po_cofnieciu_i_ponownym_wdrozeniu_wygrywa_nowszy_main(self):
        self.galaz("stan", {"stan.json": '{"wersja":1,"n":"stary"}\n', "dane.json": "{}\n",
                            "zbedny.txt": "x\n"}, godzina=9)
        self.stary_uklad(n=7, godzina=12)  # stary automat po cofnięciu
        przed = git(self.cel, "rev-parse", "stan")
        self.assertEqual(self.pobierz(), "main")
        self.assertIn('"n":7', (self.stan / "stan.json").read_text())
        self.assertFalse((self.stan / "zbedny.txt").exists())
        prywatne_repo.zapisz(self.stan, self.adres, "")
        self.assertEqual(git(self.cel, "rev-parse", "stan~1"), przed)  # dopisane na końcu, nic nie zginęło
        self.assertEqual(self.pokaz("stan", "stan.json"), '{"wersja":1,"n":7}')

    def test_nieudana_publikacja_przy_migracji_nie_cofa_stanu(self):
        """Zapis stan się udał, publikacja nie: main ma jeszcze stary stan.json, ale nowszy jest `stan`."""
        self.stary_uklad(n=0, godzina=8)
        self.pobierz()
        zapisz(self.stan, "stan.json", '{"wersja":1,"n":1}\n')
        prywatne_repo.zapisz(self.stan, self.adres, "")
        self.assertEqual(self.pobierz(), "stan")
        self.assertIn('"n":1', (self.stan / "stan.json").read_text())


class PlikiDlaTablicy(Baza):
    def test_main_to_dane_i_kalendarz_a_stan_osobno(self):
        self.stary_uklad()
        self.obieg(1)
        self.assertEqual(self.pliki("main"), ["README.md", "dane.json", "kalendarz.json"])
        self.assertEqual(self.pokaz("main", "kalendarz.json"), '{"k":1}')
        self.assertEqual(self.pokaz("main", "dane.json"), '{"n":1}')
        self.assertEqual(git(self.cel, "rev-list", "--count", "main"), "1")
        self.assertEqual(self.pliki("stan"), ["README.md", "dane.json", "historia/2026.csv", "kalendarz.json",
                                              "stan.json"])

    def test_kalendarz_zostaje_gdy_przebieg_go_nie_zbudowal(self):
        self.stary_uklad()
        self.obieg(1)
        self.obieg(2, kalendarz=False)  # w stanie zostaje poprzedni plik
        self.assertEqual(self.pokaz("main", "kalendarz.json"), '{"k":1}')

    def test_kalendarz_ze_starego_main_gdy_w_stanie_go_brak_albo_jest_uszkodzony(self):
        self.stary_uklad()
        self.obieg(3)
        for tresc in (None, "{urwany"):
            self.pobierz()
            (self.stan / "kalendarz.json").unlink()
            if tresc:
                zapisz(self.stan, "kalendarz.json", tresc)
            self.assertIn("kalendarz.json", prywatne_repo.publikuj(self.stan, self.adres, ""))
            self.assertEqual(self.pokaz("main", "kalendarz.json"), '{"k":3}')

    def test_bez_kalendarza_od_poczatku_publikacja_dane_dziala(self):
        self.galaz("main", {"stan.json": '{"wersja":1}\n', "dane.json": "{}\n"})
        self.pobierz()
        self.assertEqual(prywatne_repo.publikuj(self.stan, self.adres, ""), ["README.md", "dane.json"])

    def test_zepsuty_dane_json_nie_idzie_na_main(self):
        self.stary_uklad()
        self.pobierz()
        zapisz(self.stan, "dane.json", "{urwany")
        przed = git(self.cel, "rev-parse", "main")
        for f in (prywatne_repo.publikuj, prywatne_repo.zapisz):
            with self.assertRaises(prywatne_repo.Blad):
                f(self.stan, self.adres, "")
        self.assertEqual(git(self.cel, "rev-parse", "main"), przed)

    def test_inne_galezie_nietkniete(self):
        self.stary_uklad()
        for nazwa in ("spolki", "heatmapy", "archiwum-dane", "nagrania"):
            self.galaz(nazwa, {f"{nazwa}.json": "{}\n"})
        przed = {n: git(self.cel, "rev-parse", n) for n in ("spolki", "heatmapy", "archiwum-dane", "nagrania")}
        self.obieg(1)
        self.obieg(2)
        prywatne_repo.kopia_dobowa(self.stan, self.adres, "")
        self.assertEqual({n: git(self.cel, "rev-parse", n) for n in przed}, przed)


class Bezpieczenstwo(Baza):
    def test_force_push_na_main_nie_gubi_stanu(self):
        self.stary_uklad()
        for n in (1, 2, 3):
            self.obieg(n)
        przed = git(self.cel, "rev-parse", "stan")
        self.galaz("main", {"smiec": "x\n"})
        self.assertEqual(git(self.cel, "rev-parse", "stan"), przed)
        self.assertEqual(self.pobierz(), "stan")
        self.assertIn('"n":3', (self.stan / "stan.json").read_text())
        self.obieg(4)
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "4")

    def test_zapis_stanu_nie_jest_wymuszany(self):
        self.stary_uklad()
        self.obieg(1)
        self.pobierz()
        inny = self.baza / "inny"
        git(self.baza, "clone", "-q", "--branch", "stan", str(self.cel), str(inny))
        zapisz(inny, "stan.json", '{"wersja":1,"n":77}\n')
        git(inny, "commit", "-qam", "rownolegly")
        git(inny, "push", "-q", str(self.cel), "HEAD:refs/heads/stan")
        przed = git(self.cel, "rev-parse", "stan")
        zapisz(self.stan, "stan.json", '{"wersja":1,"n":2}\n')
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.zapisz(self.stan, self.adres, "")
        self.assertEqual(git(self.cel, "rev-parse", "stan"), przed)

    def test_zapis_bez_pobrania_to_blad(self):
        self.stan.mkdir(parents=True)
        zapisz(self.stan, "stan.json", "{}\n")
        zapisz(self.stan, "dane.json", "{}\n")
        with self.assertRaises(prywatne_repo.Blad):
            prywatne_repo.zapisz(self.stan, self.adres, "")
        self.assertEqual(git(self.cel, "for-each-ref"), "")

    def test_znacznik_nieudanej_publikacji_przezywa_do_nastepnego_przebiegu(self):
        """Kroki strona.yml (audyt B11): publikacja nieudana, znacznik, zapisz; udana kasuje go."""
        self.stary_uklad()
        self.obieg(1)
        for wynik, oczekiwane in (("failure", True), ("success", False)):
            self.pobierz()
            kopia_znacznik.zapisz(str(self.stan), wynik)
            self.assertTrue(prywatne_repo.zapisz(self.stan, self.adres, ""))
            self.assertEqual("kopia_prywatna" in json.loads(self.pokaz("stan", "stan.json")), oczekiwane)

    def test_kopia_dobowa_raz_na_dobe(self):
        self.stary_uklad()
        self.obieg(1)
        d1 = datetime(2026, 12, 10, 8, 0, tzinfo=timezone.utc)
        self.assertTrue(prywatne_repo.kopia_dobowa(self.stan, self.adres, "", d1))
        self.assertFalse(prywatne_repo.kopia_dobowa(self.stan, self.adres, "", d1.replace(hour=20)))
        zapisz(self.stan, "stan.json", '{"wersja":1,"n":9}\n')
        self.assertTrue(prywatne_repo.kopia_dobowa(self.stan, self.adres, "", d1.replace(day=11)))
        self.assertEqual(git(self.cel, "rev-list", "--count", "kopie"), "2")
        self.assertEqual(self.pokaz("kopie", "stan.json"), '{"wersja":1,"n":9}')
        self.assertIn("kalendarz.json", self.pliki("kopie"))
        self.assertNotIn("cos.tmp", self.pliki("kopie"))
        self.assertEqual(git(self.cel, "rev-list", "--count", "stan"), "1")


class Cofniecie(Baza):
    def test_przywroc_po_nowym_ukladzie_oddaje_stan_i_kalendarz_na_dane(self):
        """przywroc-dane-n1 po prawdziwym obiegu etapu 2: gałąź dane publicznego repo dostaje najnowszy stan,
        pamięć kalendarza (w stan.json) i kalendarz.json."""
        self.stary_uklad()
        self.obieg(1)
        self.pobierz()
        stan = Stan(self.stan)
        stan.dane["kalendarz"] = {"pop": {"fomc_12": {"pop": 1}}, "komunikat": {}, "dziennik": {}}
        stan.zapisz()
        zapisz(self.stan, "kalendarz.json", '{"k":5}\n')
        prywatne_repo.zapisz(self.stan, self.adres, "")
        prywatne_repo.publikuj(self.stan, self.adres, "")

        pub, repo = self.baza / "pub.git", self.baza / "repo"
        git(self.baza, "init", "-q", "--bare", str(pub))
        git(self.baza, "init", "-q", str(repo))
        git(repo, "symbolic-ref", "HEAD", "refs/heads/dane")
        git(repo, "remote", "add", "origin", str(pub))
        zapisz(repo, "stan.json", '{"wersja":1,"n":0}\n')
        zapisz(repo, "kalendarz.json", '{"k":0}\n')
        git(repo, "add", "-A")
        git(repo, "commit", "-q", "-m", "zamrozone")
        git(repo, "push", "-q", "origin", "dane")
        linie = kopie_n1.przywroc(str(repo), self.adres, "")
        self.assertIn("z kalendarzem", linie[0])
        self.assertEqual(git(pub, "show", "dane:kalendarz.json"), '{"k":5}')
        self.assertIn("fomc_12", json.loads(git(pub, "show", "dane:stan.json"))["kalendarz"]["pop"])
        self.assertEqual(git(pub, "rev-list", "--count", "dane"), "2")


class Dziennik(Baza):
    def uruchom(self, komenda, klucz="udawany", adres=None):
        wyjscie = io.StringIO()
        with mock.patch.dict(os.environ, {"DANE_DEPLOY_KEY": klucz}), redirect_stdout(wyjscie), \
                mock.patch.object(sys, "argv", ["x", komenda, str(self.stan), "--adres", adres or self.adres]):
            try:
                prywatne_repo.main()
                kod = 0
            except SystemExit as e:
                kod = e.code
        return kod, wyjscie.getvalue()

    def test_bez_klucza_czerwono_i_nic_nie_zapisuje(self):
        for komenda in ("pobierz", "zapisz", "publikuj", "kopia"):
            kod, tekst = self.uruchom(komenda, klucz="")
            self.assertEqual(kod, 1)
            self.assertIn(f"::error title=Prywatne repo::{komenda}: brak sekretu", tekst)
        self.assertEqual(git(self.cel, "for-each-ref"), "")

    def test_blad_nie_wypisuje_klucza(self):
        kod, tekst = self.uruchom("pobierz", klucz="TAJNY-KLUCZ-123", adres=(self.baza / "nie-ma").as_uri())
        self.assertEqual(kod, 1)
        self.assertNotIn("TAJNY-KLUCZ-123", tekst)

    def test_udany_obieg_bez_liczb_w_dzienniku(self):
        self.stary_uklad()
        calosc = ""
        for komenda in ("pobierz", "zapisz", "publikuj", "kopia"):
            if komenda == "zapisz":
                zapisz(self.stan, "dane.json", '{"wartosc":6.05}')
                zapisz(self.stan, "kalendarz.json", '{"wyn":"4.75"}')
            kod, tekst = self.uruchom(komenda)
            self.assertEqual(kod, 0, tekst)
            calosc += tekst
        self.assertIn("Dla tablicy na main prywatnego repo: README.md, dane.json, kalendarz.json.", calosc)
        self.assertNotIn("6.05", calosc)
        self.assertNotIn("4.75", calosc)

    def test_klucz_serwera_ma_ogloszony_odcisk(self):
        klucz = base64.b64decode(prywatne_repo.KLUCZ_GITHUBA.split()[2])
        odcisk = base64.b64encode(hashlib.sha256(klucz).digest()).decode().rstrip("=")
        self.assertEqual(odcisk, "+DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU")


if __name__ == "__main__":
    unittest.main()
