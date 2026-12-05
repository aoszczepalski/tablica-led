"""Makieta heat map z prawdziwymi danymi: układ z pipeline/heat.py, rysunek czcionkami makiet (makieta_heat.js), obraz z diodami.

    python tools/podglad/heat_makieta.py build/heat_dane.json docs/img/heat_makieta.png [--probka]

Wejście (plansze): [{nazwa, dominacja, kursy, pozycje:[{ticker, alias, kap, zmiana}]}] (patrz wczytaj). Wymaga node i Pillow.
"""
import json
import subprocess
import sys
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
from pipeline import heat  # noqa: E402

DNI = ["PN", "WT", "SR", "CZ", "PT", "SB", "ND"]
WARSZAWA = ZoneInfo("Europe/Warsaw")
# Krótsze warianty etykiet, gdy alias się nie mieści (reguła właściciela: krótszy alias, mniejsze bez napisu).
KROTSZE = {"ASML": ["ASM"], "NESN": ["NES"], "NOVO": ["NVO"], "LVMH": ["LVM"], "SAP": ["SAP"], "BRK": ["BRK"]}


def hex_kolor(c):
    return "#%02x%02x%02x" % tuple(c)


def aliasy(alias):
    wyniki = [alias]
    for k in KROTSZE.get(alias, []):
        if k != alias:
            wyniki.append(k)
    if len(alias) > 3:
        wyniki.append(alias[:3])
    return wyniki


def linia_kursow(plansza, narysowane):
    """"KURSY Z PT 04.12 22:00": czas najstarszego kursu spośród narysowanych kafelków (czas warszawski)."""
    czasy = [p["czas"] for p in plansza["pozycje"] if p["alias"] in narysowane and p.get("czas")]
    if not czasy:
        return plansza.get("kursy", "KURSY")
    t = datetime.fromisoformat(min(czasy).replace("Z", "+00:00")).astimezone(WARSZAWA)
    return f"KURSY Z {DNI[t.weekday()]} {t:%d.%m %H:%M}"


def buduj(plansza, teraz):
    kafelki = []
    uklad = heat.uloz([{"nazwa": p["alias"], "kap": p["kap"], "zmiana": p["zmiana"]} for p in plansza["pozycje"]])
    plansza = dict(plansza, kursy=linia_kursow(plansza, {t["nazwa"] for t in uklad}))
    for t in uklad:
        kol = heat.kolor_zmiany(t["zmiana"])
        kafelki.append({"x": t["x"], "y": t["y"], "w": t["w"], "h": t["h"], "kolor": hex_kolor(kol),
                        "ciemny": heat.tekst_ciemny(kol), "alias": t["nazwa"], "aliasy": aliasy(t["nazwa"]),
                        "zmiana": t["zmiana"]})
    skala = [hex_kolor(heat.kolor_zmiany(10 - 20 * i / 49)) for i in range(50)]
    return {"nazwa": plansza["nazwa"], "dominacja": plansza.get("dominacja", ""), "zegar": teraz.strftime("%H:%M"),
            "sekundy": ":" + teraz.strftime("%S"), "kursy": plansza["kursy"], "data": f"{DNI[teraz.weekday()]} {teraz:%d.%m}",
            "kafelki": kafelki, "skala": skala}


NAZWY_SPECJALNE = {"RO.SW": "ROG", "MC.PA": "LVMH", "OR.PA": "LOR", "NOVO-B.CO": "NOVO", "BRK.B": "BRK", "GOOGL": "GOOG"}


def alias_z_tickera(ticker):
    if ticker in NAZWY_SPECJALNE:
        return NAZWY_SPECJALNE[ticker]
    return ticker.split(".")[0].split("-")[0].upper()


def wczytaj(sciezka):
    """Dane z build/heat_dane.json (zebrane z Yahoo, Nasdaq, companiesmarketcap, CoinGecko) na plansze makiety."""
    d = json.loads(Path(sciezka).read_text(encoding="utf-8"))

    def poz(lista, filtr=lambda s: True):
        wynik = []
        for s in lista:
            if s.get("kapitalizacja") and s.get("zmiana_proc") is not None and filtr(s):
                wynik.append({"alias": alias_z_tickera(s["ticker"]), "kap": s["kapitalizacja"], "zmiana": round(s["zmiana_proc"], 1),
                              "czas": s["czas_kursu_utc"]})
        return wynik

    return [
        {"nazwa": "S&P500", "dominacja": f"M7 {d['sp500']['m7_udzial_proc']:.0f}%", "pozycje": poz(d["sp500"]["spolki"])},
        {"nazwa": "WIG", "dominacja": f"WIG20 {d['wig']['wig20_udzial_proc']:.0f}%", "pozycje": poz(d["wig"]["spolki"])},
        {"nazwa": "STOXX600", "dominacja": "", "pozycje": poz(d["stoxx600"]["spolki"])},
        {"nazwa": "KRYPTO", "dominacja": f"BTC {d['krypto']['btc_udzial_proc']:.0f}%",
         "pozycje": poz(d["krypto"]["spolki"], lambda s: not s.get("stablecoin") and s["ticker"] != "FIGR_HELOC")},
    ]


def probka():
    import random
    rng = random.Random(7)
    pozycje = [{"alias": f"S{i:02d}", "kap": 1000 / (i + 1) ** 1.1, "zmiana": round(rng.gauss(0, 2.5), 1)} for i in range(120)]
    return [{"nazwa": "PROBKA", "dominacja": "TOP5 30%", "kursy": "KURSY Z PT 04.12 22:00", "pozycje": pozycje}]


def obraz(plansze_px, wyjscie, skala=6):
    n = len(plansze_px)
    szer, wys = 128 * skala, 64 * skala
    img = Image.new("RGB", (szer + 20, (wys + 40) * n), (16, 16, 20))
    d = ImageDraw.Draw(img)
    for i, p in enumerate(plansze_px):
        y0 = i * (wys + 40)
        d.text((10, y0 + 10), f"{i + 1}. {p['nazwa']}  (kafelki {p['kafelkow']}, etykiety: 2 linie {p['etykiety']['2']}, 1 linia {p['etykiety']['1']}, mała czcionka {p['etykiety']['3']}, powyżej 2% bez napisu {p['etykiety']['bez_napisu_powyzej_2proc']})", fill=(230, 230, 230))
        for j, kol in enumerate(p["px"]):
            x, y = j % 128, j // 128
            c = tuple(int(kol[k:k + 2], 16) for k in (1, 3, 5)) if kol else (0, 0, 0)
            d.ellipse([10 + x * skala + 0.5, y0 + 32 + y * skala + 0.5, 10 + x * skala + skala - 1.5, y0 + 32 + y * skala + skala - 1.5], fill=c)
    img.save(wyjscie)


def main():
    argv = [a for a in sys.argv[1:] if not a.startswith("--")]
    plansze = probka() if "--probka" in sys.argv else wczytaj(argv[0])
    teraz = datetime.now(WARSZAWA)
    wejscie = [buduj(p, teraz) for p in plansze]
    tmp = KORZEN / "build" / "heat_uklad.json"
    tmp.parent.mkdir(exist_ok=True)
    tmp.write_text(json.dumps(wejscie), encoding="utf-8")
    wynik = subprocess.run(["node", str(KORZEN / "tools" / "podglad" / "makieta_heat.js"), str(tmp)], capture_output=True, text=True, check=True)
    obraz(json.loads(wynik.stdout), argv[-1] if len(argv) > 1 else str(KORZEN / "build" / "heat_makieta.png"))


if __name__ == "__main__":
    main()
