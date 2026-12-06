"""Jednorazowy bieg automatu heat map na PRAWDZIWYCH danych do makiet (jedno pobranie, odpowiedzi w prywatnym katalogu).

    python tools/podglad/heat_prywatne.py KATALOG_NAGRAN KATALOG_WYJSCIA (z heat_sklad.json w srodku) [--teraz 2026-12-04T22:40:00Z]

Odpowiedzi ida przez tools/podglad/zbuduj_sklad_heat.Pamietajaca (ponowny bieg nie pyta sieci drugi raz).
KATALOG_NAGRAN i KATALOG_WYJSCIA poza repo albo w .gitignore: prawdziwe kursy nie trafiaja do publicznego repo.
"""
import sys
from datetime import datetime, timezone
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pipeline import heatmapy  # noqa: E402
from zbuduj_sklad_heat import Pamietajaca  # noqa: E402


def main():
    argv = [a for a in sys.argv[1:] if not a.startswith("--") and not a.startswith("20")]
    teraz = (datetime.strptime(sys.argv[sys.argv.index("--teraz") + 1], heatmapy.CZAS).replace(tzinfo=timezone.utc)
             if "--teraz" in sys.argv else datetime.now(timezone.utc).replace(microsecond=0))
    siec = Pamietajaca(argv[0])
    wyjscie = Path(argv[1])
    kod, doc, uwagi, dziennik = heatmapy.uruchom(siec, teraz, wyjscie, wyjscie / "heatmapy.json", odstep_s=0.0)  # odpowiedzi z nagran; nowe zapytania do sieci tylko przez pipeline.heatmapy (odstep 1 s)
    print("kod", kod)
    for l in dziennik + uwagi:
        print("-", l)
    if doc:
        print("rozmiar", (wyjscie / "heatmapy.json").stat().st_size, "B")


if __name__ == "__main__":
    main()
