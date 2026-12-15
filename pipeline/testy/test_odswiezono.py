"""Publiczne pliki po N1 etap 2: tools/odswiezono.py, zadanie "sprawdz" w strona.yml i raport bez wartości."""
import json
import os
import re
import subprocess
import sys
import tempfile
import textwrap
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
import odswiezono  # noqa: E402
from pipeline.bez_wartosci import bez_wartosci  # noqa: E402

STRONA_YML = (KORZEN / ".github" / "workflows" / "strona.yml").read_text(encoding="utf-8")


class Publiczne(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.stan, self.strona = Path(t.name) / "stan", Path(t.name) / "strona"
        self.stan.mkdir()
        (self.strona / "dane").mkdir(parents=True)
        (self.stan / "dane.json").write_text('{"wygenerowano_utc":"2026-12-10T09:30:00Z","stopy":[6.05]}', encoding="utf-8")
        (self.stan / "kalendarz.json").write_text('{"wersja":1,"zdarzenia":[{"wyn":"4.75"}]}', encoding="utf-8")
        (self.strona / "dane" / "mock.json").write_bytes((KORZEN / "mock" / "dane.json").read_bytes())
        (self.strona / "dane" / "kalendarz.json").write_bytes((KORZEN / "mock" / "kalendarz.json").read_bytes())

    def test_publiczne_to_przyklady_i_sam_czas(self):
        odswiezono.zrob(self.stan, self.strona)
        for nazwa, wzor in (("dane.json", "dane.json"), ("kalendarz.json", "kalendarz.json")):
            self.assertEqual((self.strona / nazwa).read_bytes(), (KORZEN / "mock" / wzor).read_bytes())
            self.assertIs(json.loads((self.strona / nazwa).read_text(encoding="utf-8"))["mock"], True)
        self.assertEqual(json.loads((self.strona / "odswiezono.json").read_text()),
                         {"wygenerowano_utc": "2026-12-10T09:30:00Z"})

    def test_przyklad_bez_mock_albo_brak_to_blad_i_nic_nie_powstaje(self):
        for tresc in ('{"wersja":1}', None):
            przyklad = self.strona / "dane" / "kalendarz.json"
            przyklad.unlink(missing_ok=True)
            if tresc:
                przyklad.write_text(tresc, encoding="utf-8")
            with self.assertRaises(SystemExit):
                odswiezono.zrob(self.stan, self.strona)
            self.assertFalse((self.strona / "dane.json").exists())
            self.assertFalse((self.strona / "kalendarz.json").exists())

    def test_zly_czas_to_blad(self):
        (self.stan / "dane.json").write_text('{"wygenerowano_utc":"wczoraj"}', encoding="utf-8")
        with self.assertRaises(SystemExit):
            odswiezono.zrob(self.stan, self.strona)


class StronaYml(unittest.TestCase):
    def test_prawdziwe_pliki_nie_ida_na_strone(self):
        self.assertNotIn("build/stan/dane.json build/strona", STRONA_YML)
        self.assertNotIn("build/strona/kalendarz.json", STRONA_YML)
        self.assertIsNone(re.search(r"cp [^\n]*build/stan/", STRONA_YML))
        self.assertIn("python tools/odswiezono.py build/stan build/strona", STRONA_YML)

    def test_stan_tylko_w_prywatnym_repo(self):
        self.assertNotIn("refs/heads/dane", STRONA_YML)
        self.assertNotIn("origin dane", STRONA_YML)
        self.assertNotIn("contents: write", STRONA_YML)
        kolejnosc = [STRONA_YML.index(f) for f in (
            "tools/prywatne_repo.py pobierz", "python -m pipeline --stan", "tools/prywatne_repo.py zapisz",
            "tools/prywatne_repo.py publikuj", "pipeline.kopia_znacznik", "tools/prywatne_repo.py kopia")]
        self.assertEqual(kolejnosc, sorted(kolejnosc))
        self.assertIn("needs.budowa.outputs.kopia == 'failure'", STRONA_YML)
        self.assertIn("spolki_wyzwalacz:", STRONA_YML)

    def sprawdz(self, wiek_min):
        """Uruchamia skrypt zadania "sprawdz" prosto z pliku workflow na lokalnym odswiezono.json."""
        skrypt = textwrap.dedent(STRONA_YML.split("<<'PY'\n", 1)[1].split("\n          PY\n", 1)[0])
        with tempfile.TemporaryDirectory() as t:
            plik = Path(t) / "odswiezono.json"
            kiedy = datetime.now(timezone.utc) - timedelta(minutes=wiek_min)
            plik.write_text(json.dumps({"wygenerowano_utc": kiedy.strftime("%Y-%m-%dT%H:%M:%SZ")}), encoding="utf-8")
            wynik = subprocess.run([sys.executable, "-W", "ignore", "-c", skrypt], cwd=KORZEN, capture_output=True, text=True,
                                   env=dict(os.environ, ZDARZENIE="workflow_dispatch", WYMUS="false", PRZEBUDUJ="false",
                                            ADRES=plik.as_uri(), PYTHONPATH=str(KORZEN)))
        self.assertEqual(wynik.returncode, 0, wynik.stderr)
        self.assertNotIn("::warning", wynik.stdout)
        return dict(l.split("=", 1) for l in wynik.stdout.split())

    def test_sprawdz_czyta_czas_z_odswiezono(self):
        self.assertIn("/odswiezono.json?przebieg=", STRONA_YML)
        self.assertEqual(self.sprawdz(120)["potrzebne"], "true")
        swieze = self.sprawdz(0)
        self.assertEqual(swieze["potrzebne"], swieze["okno"])  # świeże dane: buduje tylko okno


class BezWartosci(unittest.TestCase):
    def test_wartosci_znikaja(self):
        for tekst, nie_ma in (
                ("stopa_TR: x: kwarantanna: skok 36.0 -> 47 ponad limit typu stopa", ("36", "47")),
                ("10y_PL: y: wartość poza zakresem: 360.0 z 2026-12-09", ("360",)),
                ("pasek_SPX: z: skok dzienny 17.3% poza zakresem", ("17.3",)),
                ("ZLOTO: wykryto rolowanie (zmiana dzienna z szeregu -0.81% a ze źródła 0.05%)", ("0.81", "0.05")),
                ("pozycja nie przechodzi schematu: wartosc: -5 is less than the minimum of 0", ("-5 ",))):
            wynik = bez_wartosci(tekst)
            for kawalek in nie_ma:
                self.assertNotIn(kawalek, wynik, wynik)

    def test_daty_nazwy_i_kody_zostaja(self):
        for tekst in ("10y_PL: bondspot: dane za stare: 2026-11-02", "pasek_WIG20: BŁĄD: HTTP 403: https://x/v8/chart",
                      "z pamięci (1.5 h)", "kalendarz: us_cpi_11: iCal podaje 10.12.2026 08:30",
                      "szczyt STOXX600: M i W ukryte na 7 dni"):
            self.assertEqual(bez_wartosci(tekst), tekst)

    def test_raport_przebiegu_nie_ma_wartosci(self):
        from pipeline.__main__ import raport

        class Pob:
            dziennik = {"zrodlo": "BŁĄD: ValueError: could not convert '1234.56x'"}
            teraz = datetime(2026, 12, 10, tzinfo=timezone.utc)

            class stan:
                dane = {}

        class Wynik:
            uwagi = ["stopa_US: fred: wartość poza zakresem: 99.25 z 2026-12-09"]

        dane = {"wygenerowano_utc": "2026-12-10T09:00:00Z", "stopy": [], "rentownosci_10y": [], "pasek": [],
                "gieldy": [], "pogoda": {"noc": []}, "ostrzezenia": []}
        tekst = raport(dane, Wynik, Pob, 100)
        self.assertNotIn("99.25", tekst)
        self.assertNotIn("1234.56", tekst)
        self.assertIn("2026-12-09", tekst)


if __name__ == "__main__":
    unittest.main()
