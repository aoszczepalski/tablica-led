"""Podgląd reguły świeżości (docs/01_ekrany.md, "Świeżość wartości") w momentach z zamówienia właściciela.

    python tools/podglad/swiezosc_podglad.py [dane.json]   (domyślnie build/dane_live.json)

Wymaga zbudowanego symulatora (python tools/buduj_symulator.py). Pisze docs/img/swiezosc_pasek.png i
docs/img/swiezosc_10y.png: ta sama klatka rdzenia C++ co na tablicy, ze znacznikami czasu i kolorami z pliku danych.
"""
import copy
import json
import subprocess
import sys
from datetime import date, datetime, timezone
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
from pipeline import swiezosc  # noqa: E402
from pipeline.plan_zrodel import PASEK  # noqa: E402

CZAS = "%Y-%m-%dT%H:%M:%SZ"
GIELDA = {i.nazwa: i.gielda for i in PASEK}


def utc(tekst):
    return datetime.strptime(tekst, CZAS).replace(tzinfo=timezone.utc)


def ms(t):
    return int(t.timestamp() * 1000)


def scenariusze_paska(baza):
    wynik = []
    # (nazwa pozycji, zrodlo, opis, moment UTC, data wartości)
    lista = [
        ("NASDAQ", "yahoo_^NDX", "NASDAQ pt 22:30 (cena z pt)", "2026-12-04T21:30:00Z", "2026-12-04"),
        ("NASDAQ", "yahoo_^NDX", "NASDAQ sob 12:00 (cena z pt)", "2026-12-05T11:00:00Z", "2026-12-04"),
        ("NASDAQ", "yahoo_^NDX", "NASDAQ pon 15:00 (cena z pt)", "2026-12-07T14:00:00Z", "2026-12-04"),
        ("NASDAQ", "yahoo_^NDX", "NASDAQ pon 15:40, bez nowej ceny", "2026-12-07T14:40:00Z", "2026-12-04"),
        ("NASDAQ", "yahoo_^NDX", "NASDAQ pon 15:40, z cena z pon", "2026-12-07T14:40:00Z", "2026-12-07"),
        ("USDPLN", "nbp_usd", "USDPLN pon 11:30 (kurs z pt)", "2026-12-07T10:30:00Z", "2026-12-04"),
        ("USDPLN", "nbp_usd", "USDPLN pon 12:30, bez nowego kursu", "2026-12-07T11:30:00Z", "2026-12-04"),
        ("USDPLN", "nbp_usd", "USDPLN pon 12:30, z kursem z pon", "2026-12-07T11:30:00Z", "2026-12-07"),
    ]
    for n, (nazwa, zrodlo, opis, moment, data) in enumerate(lista):
        d = copy.deepcopy(baza)
        pozycja = next(p for p in d["pasek"] if p["nazwa"] == nazwa)
        pozycja["data"] = data
        pozycja["zrodlo"] = zrodlo
        pozycja.pop("opozniony", None)
        pozycja["szara_od_utc"] = swiezosc.pasek(GIELDA[nazwa], zrodlo, date.fromisoformat(data), utc(moment))
        d["pasek"] = [pozycja]
        d["wygenerowano_utc"] = moment  # plik "świeży": bez ostrzeżenia o starych danych na początku paska
        d["ostrzezenia"] = []
        wynik.append({"nazwa": f"pasek{n}", "opis": opis, "teraz": ms(utc(moment)), "dane": d})
    return wynik


def scenariusze_10y(baza):
    wynik = []
    lista = [
        ("US 10Y pon 23:00 UTC, wartosc z pt", "2026-12-07T23:00:00Z", "2026-12-04"),
        ("US 10Y wt 00:40 UTC, bez nowej (szara)", "2026-12-08T00:40:00Z", "2026-12-04"),
        ("US 10Y wt 00:40 UTC, z wartoscia z pon", "2026-12-08T00:40:00Z", "2026-12-07"),
        ("US 10Y sr 00:40 UTC, 2 sesje w tyle (zolta)", "2026-12-09T00:40:00Z", "2026-12-04"),
    ]
    for n, (opis, moment, data) in enumerate(lista):
        d = copy.deepcopy(baza)
        us = next(r for r in d["rentownosci_10y"] if r["kod"] == "US")
        us["data"] = data
        d["wygenerowano_utc"] = moment
        d["ostrzezenia"] = []
        us["szara_od_utc"], us["zolta_od_utc"] = swiezosc.rentownosc("US", "ustreasury", date.fromisoformat(data), utc(moment))
        wynik.append({"nazwa": f"zyw{n}", "opis": opis, "teraz": ms(utc(moment)), "dane": d})
    return wynik


def zloz(scenariusze, katalog, plik, kadr, skala=4, kolumny=2):
    czcionka = ImageFont.load_default()
    obrazy = []
    for s in scenariusze:
        rgb = (katalog / (s["nazwa"] + ".rgb")).read_bytes()
        klatka = Image.frombytes("RGB", (128, 64), rgb).crop(kadr)
        klatka = klatka.resize((klatka.width * skala, klatka.height * skala), Image.NEAREST)
        plansza = Image.new("RGB", (klatka.width + 16, klatka.height + 34), (20, 20, 24))
        ImageDraw.Draw(plansza).text((8, 6), s["opis"], fill=(220, 220, 220), font=czcionka)
        plansza.paste(klatka, (8, 24))
        obrazy.append(plansza)
    w, h = obrazy[0].size
    wiersze = (len(obrazy) + kolumny - 1) // kolumny
    wynik = Image.new("RGB", (w * kolumny, h * wiersze), (20, 20, 24))
    for i, o in enumerate(obrazy):
        wynik.paste(o, ((i % kolumny) * w, (i // kolumny) * h))
    wynik.save(plik)


def main():
    zrodlo = Path(sys.argv[1]) if len(sys.argv) > 1 else KORZEN / "build" / "dane_live.json"
    baza = json.loads(zrodlo.read_text(encoding="utf-8"))
    baza["mock"] = False
    katalog = KORZEN / "build" / "swiezosc"
    for nazwa, lista, kadr, plik in (("pasek", scenariusze_paska(baza), (0, 52, 128, 64), "swiezosc_pasek.png"),
                                      ("10y", scenariusze_10y(baza), (0, 10, 128, 40), "swiezosc_10y.png")):
        wejscie = katalog / (nazwa + ".json")
        wejscie.parent.mkdir(parents=True, exist_ok=True)
        wejscie.write_text(json.dumps(lista), encoding="utf-8")
        subprocess.run(["node", str(KORZEN / "tools" / "podglad" / "swiezosc.mjs"), str(wejscie), str(katalog)],
                       cwd=KORZEN, check=True)
        zloz(lista, katalog, KORZEN / "docs" / "img" / plik, kadr)
        print("zapisano docs/img/" + plik)


if __name__ == "__main__":
    main()
