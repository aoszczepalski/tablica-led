"""UWAGA: wynik zawiera prawdziwe kursy, NIE zapisywać go jako mock/heatmapy.json (publiczne repo i Pages): tam ma być
zmyślony przykład z tools/mock/heat_mock.py.

Buduje mock/heatmapy.json (podgląd heat map) z jednorazowo zebranych danych build/heat_dane.json.

    python tools/podglad/heat_plik.py build/heat_dane.json mock/heatmapy.json

Dane są prawdziwe (kursy z piątku 4.12.2026, krypto z soboty 5.12), ale zebrane ręcznie, nie przez automat produkcyjny.
Skład WIG i STOXX 600 to przybliżenie (docs/13_heat_mapy.md). Układ liczy pipeline/heat.py.
"""
import json
import sys
from datetime import date, datetime, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pipeline import heat, swiezosc  # noqa: E402
from heat_makieta import wczytaj  # noqa: E402


def czas(tekst):
    return datetime.fromisoformat(tekst.replace("Z", "+00:00"))


def main():
    zrodlo, cel = sys.argv[1], sys.argv[2]
    d = json.loads(Path(zrodlo).read_text(encoding="utf-8"))
    plansze = wczytaj(zrodlo)
    gieldy = [("XNYS", "yahoo_us", ZoneInfo("America/New_York")), ("XWAR", "yahoo", ZoneInfo("Europe/Warsaw")),
              ("XETR", "yahoo", ZoneInfo("Europe/Berlin")), (None, None, None)]
    teraz = datetime.now(timezone.utc)
    wynik = []
    for p, (gielda, zr, strefa) in zip(plansze, gieldy):
        uklad = heat.uloz([{"nazwa": x["alias"], "kap": x["kap"], "zmiana": x["zmiana"]} for x in p["pozycje"]])
        narysowane = {t["nazwa"] for t in uklad}
        czasy = [czas(x["czas"]) for x in p["pozycje"] if x["alias"] in narysowane and x.get("czas")]
        najstarszy = min(czasy)
        szara = None
        if gielda:
            dzien = najstarszy.astimezone(strefa).date()
            s = swiezosc.pasek(gielda, zr, dzien, teraz)
            szara = s if isinstance(s, str) else (s.strftime("%Y-%m-%dT%H:%M:%SZ") if s else None)
        wynik.append(heat.plansza_do_pliku(p["nazwa"], p["dominacja"], p["pozycje_ukl"] if False else
                                           [{"nazwa": x["alias"], "kap": x["kap"], "zmiana": x["zmiana"]} for x in p["pozycje"]],
                                           najstarszy.strftime("%Y-%m-%dT%H:%M:%SZ"), szara))
    plik = {"wersja": 1, "podglad": True, "wygenerowano_utc": teraz.strftime("%Y-%m-%dT%H:%M:%SZ"), "plansze": wynik}
    Path(cel).write_text(json.dumps(plik, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")
    print(cel, Path(cel).stat().st_size, "bajtow;", [(p["nazwa"], len(p["k"])) for p in wynik])


if __name__ == "__main__":
    main()
