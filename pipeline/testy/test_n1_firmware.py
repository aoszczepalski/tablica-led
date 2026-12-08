"""Po N1 etap 2 każdy adres, z którego czyta program tablicy, nadal prowadzi do pliku.

Adresy bierzemy z kodu firmware (siec.cpp, pliki_dodatkowe.h, portal.cpp), prywatne repo udaje lokalne repo
bare po prawdziwym obiegu tools/prywatne_repo.py. Nowy adres w firmware bez wpisu tutaj to błąd testu.
"""
import re
import sys
import unittest
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
from pipeline.testy.test_prywatne import Baza, git  # noqa: E402

API = "https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/"
INSTALATOR = "https://aoszczepalski.github.io/tablica-led/instalator/"
# adres -> (gałąź prywatnego repo albo None dla domyślnej, plik)
OCZEKIWANE = {
    API + "dane.json": (None, "dane.json"),
    API + "kalendarz.json": (None, "kalendarz.json"),
    API + "spolki.json?ref=spolki": ("spolki", "spolki.json"),
    API + "heatmapy.json?ref=heatmapy": ("heatmapy", "heatmapy.json"),
}


def adresy_w(katalog, wzorzec):
    wynik = set()
    for plik in sorted((KORZEN / katalog).rglob("*")):
        if plik.suffix in (".cpp", ".h"):
            wynik |= set(re.findall(r'"(%s[^"]*)"' % wzorzec, plik.read_text(encoding="utf-8")))
    return wynik


class AdresyFirmware(Baza):
    def test_firmware_czyta_tylko_znane_adresy(self):
        self.assertEqual(adresy_w("firmware", r"https://api\.github\.com/"), set(OCZEKIWANE))
        self.assertEqual(adresy_w("firmware", r"https://[a-z0-9-]+\.github\.io/"), {INSTALATOR})

    def test_symulator_czyta_te_same_adresy(self):
        tekst = (KORZEN / "sim" / "web" / "prywatne.js").read_text(encoding="utf-8")
        self.assertIn(f"'{API}'", tekst)
        for nazwa in ("dane.json", "kalendarz.json", "spolki.json?ref=spolki"):
            self.assertIn(f"REPO + '{nazwa}'", tekst)

    def test_po_etapie_2_kazdy_adres_ma_plik(self):
        self.stary_uklad()
        self.galaz("spolki", {"spolki.json": '{"s":1}\n'})
        self.galaz("heatmapy", {"heatmapy.json": '{"h":1}\n'})
        git(self.cel, "symbolic-ref", "HEAD", "refs/heads/main")  # domyślna gałąź, jak na GitHubie
        self.obieg(1)
        self.obieg(2, kalendarz=False)
        for adres, (galaz, plik) in OCZEKIWANE.items():
            czesci = urlsplit(adres)
            self.assertEqual(parse_qs(czesci.query).get("ref", [None])[0], galaz, adres)
            self.assertEqual(czesci.path.rsplit("/", 1)[1], plik)
            self.assertTrue(git(self.cel, "show", f"{galaz or 'HEAD'}:{plik}"), adres)

    def test_instalator_dalej_na_pages(self):
        strona = (KORZEN / ".github" / "workflows" / "strona.yml").read_text(encoding="utf-8")
        for fragment in ("git fetch --depth=1 origin wydanie", "mkdir -p build/strona/instalator",
                         "git archive FETCH_HEAD | tar -x -C build/strona/instalator"):
            self.assertIn(fragment, strona)


if __name__ == "__main__":
    unittest.main()
