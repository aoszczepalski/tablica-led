"""Publiczny plik odswiezono.json: sam czas ostatniego odświeżenia danych (zadanie "sprawdz" w strona.yml).

    python tools/odswiezono.py build/stan/dane.json build/strona

Bierze wygenerowano_utc z prawdziwego dane.json (który zostaje prywatny) i zapisuje
build/strona/odswiezono.json. Zabezpieczenie: katalog strony musi już mieć dane.json z "mock": true,
różny od prawdziwego, inaczej błąd (prawdziwe notowania nie mogą trafić na publiczną stronę).
"""
import json
import re
import sys
from pathlib import Path


def zrob(prawdziwe: Path, strona: Path):
    publiczne = strona / "dane.json"
    if json.loads(publiczne.read_text(encoding="utf-8")).get("mock") is not True:
        raise SystemExit("::error::publiczny dane.json nie jest przykładowy (brak mock:true), przerywam")
    if publiczne.read_bytes() == prawdziwe.read_bytes():
        raise SystemExit("::error::publiczny dane.json jest kopią prawdziwego, przerywam")
    czas = json.loads(prawdziwe.read_text(encoding="utf-8")).get("wygenerowano_utc", "")
    if not re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", czas):
        raise SystemExit("::error::prawdziwy dane.json nie ma poprawnego wygenerowano_utc")
    (strona / "odswiezono.json").write_text(json.dumps({"wygenerowano_utc": czas}) + "\n", encoding="utf-8",
                                            newline="\n")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("użycie: odswiezono.py PRAWDZIWY_DANE_JSON KATALOG_STRONY")
    zrob(Path(sys.argv[1]), Path(sys.argv[2]))
