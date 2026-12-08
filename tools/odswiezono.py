"""Publiczne pliki danych na stronie po N1 etap 2: same przykłady i czas ostatniego odświeżenia.

    python tools/odswiezono.py build/stan build/strona

Kopiuje przykłady z paczki symulatora (build/strona/dane/) na publiczne adresy dane.json i kalendarz.json
(czytają je symulator, strona pilota i podgląd prób) i zapisuje odswiezono.json z samym wygenerowano_utc
prawdziwego pliku (czyta to zadanie "sprawdz" w strona.yml). Zabezpieczenie: przykład musi mieć "mock": true
i różnić się od prawdziwego, inaczej błąd i żadnej publikacji.
"""
import json
import re
import shutil
import sys
from pathlib import Path

# publiczna nazwa -> przykład w paczce symulatora (tools/buduj_symulator.py)
PRZYKLADY = {"dane.json": "dane/mock.json", "kalendarz.json": "dane/kalendarz.json"}


def zrob(stan: Path, strona: Path):
    for publiczny, przyklad in PRZYKLADY.items():
        zrodlo = strona / przyklad
        if not zrodlo.is_file() or json.loads(zrodlo.read_text(encoding="utf-8")).get("mock") is not True:
            raise SystemExit(f"::error::brak przykładu {przyklad} z mock:true, przerywam")
        prawdziwy = stan / publiczny
        if prawdziwy.is_file() and prawdziwy.read_bytes() == zrodlo.read_bytes():
            raise SystemExit(f"::error::przykład {przyklad} jest kopią prawdziwego pliku, przerywam")
    czas = json.loads((stan / "dane.json").read_text(encoding="utf-8")).get("wygenerowano_utc", "")
    if not re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", str(czas)):
        raise SystemExit("::error::prawdziwy dane.json nie ma poprawnego wygenerowano_utc")
    for publiczny, przyklad in PRZYKLADY.items():
        shutil.copyfile(strona / przyklad, strona / publiczny)
    (strona / "odswiezono.json").write_text(json.dumps({"wygenerowano_utc": czas}) + "\n", encoding="utf-8",
                                            newline="\n")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("użycie: odswiezono.py KATALOG_STANU KATALOG_STRONY")
    zrob(Path(sys.argv[1]), Path(sys.argv[2]))
