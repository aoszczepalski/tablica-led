"""Nagrywa ruch lotniczy nad Warszawą dla ekranu F8 (docs/F8_warszawa.md, punkt 9).

    python tools/f8/nagraj.py                 15 minut
    python tools/f8/nagraj.py --minuty 30     dłużej (najwyżej 60)
    python tools/f8/nagraj.py --trasy         także trasy z adsbdb, tylko do pliku lokalnego

Uruchamiać na swoim komputerze (nie w GitHub Actions). Pyta adsb.fi najwyżej co 10 sekund.
Skrócone nagranie trafia do tests/f8/nagranie_RRRR-MM-DD_GGMM.json (symulator pokaże je do wyboru),
surowe odpowiedzi i trasy do build/f8/, którego git nie zapisuje.
Dane: adsb.fi (https://adsb.fi), tylko użytek osobisty i niekomercyjny. Tras z adsbdb nie wolno
kopiować do repo ani nigdzie publikować.
"""
import argparse
import json
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

KORZEN = Path(__file__).resolve().parents[2]
ADRES = "https://opendata.adsb.fi/api/v3/lat/52.215/lon/21.025/dist/12"
TRASA = "https://api.adsbdb.com/v0/callsign/"
KROK_S = 10
LIMIT_TRAS = 40  # jak limit godzinny na tablicy
KLIENT = {"User-Agent": "tablica-led-dane/1.0"}  # bez danych właściciela


def pobierz(adres):
    """(kod HTTP, treść); kod 0, gdy nie było odpowiedzi."""
    try:
        with urllib.request.urlopen(urllib.request.Request(adres, headers=KLIENT), timeout=8) as r:
            return r.status, r.read(1_000_000).decode("utf-8", "replace")
    except urllib.error.HTTPError as e:
        return e.code, ""
    except (urllib.error.URLError, TimeoutError, OSError):
        return 0, ""


def przerob(odpowiedz, znane):
    """Jeden odczyt w skróconym formacie; dopisuje do `znane` opisy samolotów. Pojazdy lotniskowe
    (adsb_icao_nt) są pomijane."""
    wiersze = []
    for a in odpowiedz.get("ac", odpowiedz.get("aircraft", [])):
        if a.get("type") == "adsb_icao_nt" or "hex" not in a or "lat" not in a or "lon" not in a:
            continue
        znak = str(a.get("flight", "")).strip()
        opis = znane.get(a["hex"])
        zrodlo = "a" if a.get("type") == "adsb_icao" else str(a.get("type", ""))
        nowy = [znak, zrodlo, str(a.get("category", "")), str(a.get("t", ""))]
        if opis is None or (znak and not opis[0]):
            znane[a["hex"]] = nowy
        wysokosc = -1 if a.get("alt_baro") == "ground" else a.get("alt_baro")

        def liczba(*nazwy):
            for n in nazwy:
                if isinstance(a.get(n), (int, float)):
                    return round(a[n])
            return None

        wiek = a.get("seen_pos")
        wiersze.append([a["hex"], round(a["lat"] * 1e4), round(a["lon"] * 1e4),
                        round(wysokosc) if isinstance(wysokosc, (int, float)) else None, liczba("gs"),
                        liczba("track", "calc_track"), liczba("baro_rate", "geom_rate"),
                        round(wiek) if isinstance(wiek, (int, float)) else None])
    return wiersze


def pobierz_trasy(znane):
    """Trasy z adsbdb po nagraniu (żeby nie rozjechać odstępów): najwyżej LIMIT_TRAS znaków, co 3 s."""
    trasy = {}
    znaki = sorted({m[0] for m in znane.values() if m[0].isalnum()})
    print(f"trasy: {min(len(znaki), LIMIT_TRAS)} z {len(znaki)} znaków, po jednym co 3 s")
    for znak in znaki[:LIMIT_TRAS]:
        time.sleep(3)
        kod, tresc = pobierz(TRASA + znak)
        if kod in (403, 429):
            print(f"adsbdb: HTTP {kod}, koniec pytań o trasy")
            break
        try:
            trasy[znak] = json.loads(tresc) if kod == 200 else None
        except ValueError:
            trasy[znak] = None
    return trasy


def nagraj(minuty, z_trasami, katalog_nagran, katalog_lokalny):
    start = datetime.now(ZoneInfo("Europe/Warsaw"))
    nazwa = f"{start:%Y-%m-%d_%H%M}"
    katalog_nagran.mkdir(parents=True, exist_ok=True)
    katalog_lokalny.mkdir(parents=True, exist_ok=True)
    odczyty, znane, trasy, t0 = [], {}, {}, None
    nastepny = time.monotonic()
    przerwa = 0
    with open(katalog_lokalny / f"surowe_{nazwa}.jsonl", "w", encoding="utf-8") as surowe:
        for numer in range(int(minuty * 60 / KROK_S)):
            time.sleep(max(0.0, nastepny - time.monotonic()))
            wyslane = time.monotonic()
            nastepny = wyslane + KROK_S  # nigdy częściej niż co 10 s
            wiersze = None  # None: nieudany odczyt, to nie to samo co puste niebo
            if przerwa > 0:
                przerwa -= 1
            else:
                kod, tresc = pobierz(ADRES)
                if kod == 403:
                    print("adsb.fi odmówiło (403): koniec, nie próbować ponownie od razu.")
                    break
                if kod == 200:
                    try:
                        odpowiedz = json.loads(tresc)
                        wiersze = przerob(odpowiedz, znane)
                        surowe.write(tresc.strip().replace("\n", "") + "\n")
                        if t0 is None:
                            t0 = int(odpowiedz.get("now") or time.time() * 1000)
                    except (ValueError, TypeError, KeyError):
                        print(f"odczyt {numer + 1}: zła odpowiedź")
                else:
                    przerwa = 3 if kod == 0 else 6  # 30 albo 60 sekund przerwy
                    print(f"odczyt {numer + 1}: HTTP {kod}, przerwa {przerwa * KROK_S} s")
            if t0 is not None:
                odczyty.append(wiersze)
            print(f"{numer + 1:4d}  samolotów: {'-' if wiersze is None else len(wiersze)}", flush=True)
    if not odczyty:
        sys.exit("Nic nie nagrano.")
    wynik = {
        "zrodlo": f"adsb.fi (https://adsb.fi), opendata v3 lat/lon/dist 12 NM od 52.215 N 21.025 E, odczyt co "
                  f"{KROK_S} s, od {start:%d.%m.%Y %H:%M} czasu warszawskiego. Użytek osobisty, niekomercyjny.",
        "format": {"t0": "ms UTC pierwszego odczytu", "krok_s": KROK_S,
                   "ac": "hex -> [znak, zrodlo (a = adsb_icao, mlat), kategoria, typ samolotu]",
                   "s": "odczyty (null = nieudany); wiersz = [hex, lat*1e4, lon*1e4, alt_baro ft (-1 = ground), gs kt, track st, "
                        "baro_rate ft/min, seen_pos s]"},
        "t0": t0, "krok_s": KROK_S, "ac": znane, "s": odczyty,
    }
    cel = katalog_nagran / f"nagranie_{nazwa}.json"
    cel.write_text(json.dumps(wynik, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")
    print(f"nagranie: {cel} ({len(odczyty)} odczytów)")
    if z_trasami:
        trasy = pobierz_trasy(znane)
    if trasy:
        lokalne = katalog_lokalny / f"trasy_{nazwa}.json"
        lokalne.write_text(json.dumps(trasy, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
        print(f"trasy (tylko lokalnie, nie do repo): {lokalne}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--minuty", type=float, default=15)
    parser.add_argument("--trasy", action="store_true", help="także trasy z adsbdb (tylko do pliku lokalnego)")
    parser.add_argument("--katalog", type=Path, default=KORZEN / "tests" / "f8", help="gdzie zapisać nagranie")
    args = parser.parse_args()
    if not 0 < args.minuty <= 60:
        parser.error("--minuty od 0 do 60")
    nagraj(args.minuty, args.trasy, args.katalog, KORZEN / "build" / "f8")


if __name__ == "__main__":
    main()
