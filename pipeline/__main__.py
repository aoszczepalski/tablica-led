"""Uruchomienie automatu danych.

    python -m pipeline --stan build/stan --wyjscie build/dane.json
    python -m pipeline --nagraj KATALOG ...      zapisuje odpowiedzi źródeł (do testów)
    python -m pipeline --odtworz KATALOG --teraz 2026-11-29T19:00:00Z ...   bez sieci, z nagrań
    python -m pipeline --sprawdz-fred      diagnostyka: dla serii FRED z kalendarza linia "SERIA: id, ostatnia data, OK" albo "BLAD" (bez wartosci i bez klucza)
    python -m pipeline --reset-szczytu SPX --stan build/stan   przelicza ATH jednej pozycji od nowa (pipeline/reset_szczytu.py)

Błąd pojedynczego źródła nie przerywa pracy: trafia do ostrzeżeń i raportu. Kod wyjścia różny od zera
oznacza, że plik nie przeszedł sprawdzenia schematem i nie został zapisany.
"""
import argparse
import json
import sys
from datetime import datetime, timezone
from pathlib import Path

import jsonschema

from .bez_wartosci import bez_wartosci
from .plan_zrodel import DZIENNE, PASEK, wszystkie_zrodla
from .pobieracz import CZAS, Pobieracz
from .przycinanie import obetnij_do, przytnij
from .siec import Nagrywanie, Odtwarzanie, Siec
from .skladanie import KATALOG, na_tekst, zloz, zrodla_orbity
from .stan import Stan

# Docelowy rozmiar pliku (docs/02_sprzet.md); przekroczenie to uwaga w raporcie.
CEL_ROZMIARU = 28 * 1024


def sprawdz_schemat(dane):
    schemat = json.loads((KATALOG / "schemat.json").read_text(encoding="utf-8"))
    return [f"{'/'.join(map(str, e.absolute_path))}: {e.message}"[:300]
            for e in jsonschema.Draft202012Validator(schemat).iter_errors(dane)]


def raport(dane, wynik, pob, rozmiar):
    """Raport do publicznego podsumowania i dziennika przebiegu: opisy źródeł i uwagi bez wartości liczbowych."""
    linie = [f"## Dane tablicy {dane['wygenerowano_utc']}", ""]
    ile = lambda lista: sum(e["wartosc"] is not None for e in lista)
    linie.append(f"Stopy {ile(dane['stopy'])}/38, 10Y {ile(dane['rentownosci_10y'])}/38, pasek "
                 f"{ile(dane['pasek'])}/{len(PASEK)}, giełdy {len(dane['gieldy'])}/38, prognoza {len(dane['pogoda']['noc'])} h, "
                 f"ISS {'tak' if 'iss_tle' in dane else 'nie'}, Voyager {'tak' if 'voyager1' in dane else 'nie'}. "
                 f"Rozmiar {rozmiar} B" + ("" if rozmiar <= CEL_ROZMIARU else f" (ponad cel {CEL_ROZMIARU} B)") + ".")
    teksty = [o["tekst"] for o in dane["ostrzezenia"]]
    linie += ["", "### Ostrzeżenia na tablicy", ""] + ([f"- {t}" for t in teksty] or ["brak"])
    linie += ["", "### Źródła", "", "| Źródło | Wynik |", "|---|---|"]
    linie += [f"| {n} | {bez_wartosci(o).replace('|', '/')} |" for n, o in sorted(pob.dziennik.items())]
    pierwsze = pob.stan.dane.get("pierwsze_ceny", {})
    if pierwsze:
        linie += ["", "### Pierwsza cena dnia (czas warszawski, pierwszy przebieg z dzisiejszą ceną)", ""]
        linie += [f"- {n}: {p['godzina']} ({p['dzien']})" for n, p in sorted(pierwsze.items(), key=lambda x: x[1]["godzina"])]
    from .kalendarz_auto import linie_decyzji
    decyzje = linie_decyzji(pob.stan.dane, pob.teraz)
    if decyzje:
        linie += ["", "### Decyzje banków (dziennik, docs/16_zywe_sprawdziany_decyzji.md)", ""] + [f"- {d}" for d in decyzje]
    if wynik.uwagi:
        linie += ["", "### Uwagi", ""] + [f"- {bez_wartosci(u)}" for u in wynik.uwagi]
    return "\n".join(linie) + "\n"


def uruchom(siec, teraz, stan_katalog=None, wyjscie=None, raport_plik=None, wymus_pasek=False, wymus_10y=False,
            kalendarz=False, wymus_kalendarz=False):
    stan = Stan(stan_katalog)
    # Okno po otwarciu rynku: bieżące kursy paska bierzemy od nowa, nie z pamięci sprzed kilkunastu minut.
    swieze = [z.nazwa for i in PASEK for z in i.biezace] if wymus_pasek else []
    if wymus_10y:  # okno po terminie publikacji rentowności: dzienne źródła od nowa
        swieze += [z.nazwa for ogniwa in DZIENNE.values() for z in ogniwa]
    if kalendarz:  # decyzje bankow w 12 h po terminie: zrodla stop od nowa, zanim zlozymy `stopy` (pipeline/kalendarz_auto.py)
        from . import kalendarz_auto
        swieze += kalendarz_auto.zrodla_stop_w_oknie(teraz)
    pob = Pobieracz(siec, stan, teraz, swieze)
    dane, wynik = zloz(pob)
    bledy = sprawdz_schemat(dane)
    if bledy:
        print("dane.json nie przeszedł schematu:\n  " + "\n  ".join(map(bez_wartosci, bledy[:20])), file=sys.stderr)
        return 2, dane, wynik, pob
    if kalendarz:  # osobny plik kalendarz.json obok dane.json; jego błąd nie psuje dane.json (pipeline/kalendarz_auto.py)
        from . import kalendarz_auto
        try:
            kalendarz_auto.uruchom(pob, wynik, Path(wyjscie).parent if wyjscie else None, wymus_kalendarz)
        except Exception as e:
            wynik.uwagi.append(f"kalendarz: nieoczekiwany blad {type(e).__name__}: {e}"[:300])
    tekst = na_tekst(dane)
    if wyjscie:
        Path(wyjscie).parent.mkdir(parents=True, exist_ok=True)
        Path(wyjscie).write_text(tekst, encoding="utf-8", newline="\n")
    stan.zapisz()
    opis = raport(dane, wynik, pob, len(tekst.encode("utf-8")))
    if raport_plik:
        with open(raport_plik, "a", encoding="utf-8") as f:
            f.write(opis)
    return 0, dane, wynik, pob


def main():
    if "--spolki" in sys.argv[1:]:  # ekrany SPOLKI: osobny plik i osobna pamiec (pipeline/spolki.py)
        from .spolki import main as spolki
        sys.exit(spolki([a for a in sys.argv[1:] if a != "--spolki"]))
    if "--heatmapy" in sys.argv[1:]:  # heat mapy: osobny plik i osobna pamiec (pipeline/heatmapy.py)
        from .heatmapy import main as heatmapy
        sys.exit(heatmapy([a for a in sys.argv[1:] if a != "--heatmapy"]))
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--wyjscie", default="build/dane.json")
    p.add_argument("--stan", help="katalog z pamięcią między uruchomieniami")
    p.add_argument("--raport", help="plik Markdown, do którego dopisać raport")
    p.add_argument("--wymus-pasek", action="store_true", help="kursy paska zawsze od nowa (okno po otwarciu rynku albo fixingu)")
    p.add_argument("--wymus-10y", action="store_true", help="dzienne rentowności zawsze od nowa (okno po terminie publikacji)")
    p.add_argument("--wymus-kalendarz", action="store_true", help="wartości kalendarza zawsze od nowa (okno po terminie publikacji)")
    p.add_argument("--sprawdz-fred", action="store_true", help="sprawdź serie FRED z kalendarza (klucz z FRED_API_KEY) i nic więcej nie rób")
    p.add_argument("--teraz", help="udawana chwila UTC, np. 2026-11-29T19:00:00Z")
    p.add_argument("--reset-szczytu", metavar="POZYCJA",
                   help="przelicz szczyt (ATH) pozycji paska od nowa z historii źródła (bez świec odstających) i nic więcej nie rób")
    grupa = p.add_mutually_exclusive_group()
    grupa.add_argument("--nagraj", help="zapisz odpowiedzi źródeł do katalogu")
    grupa.add_argument("--odtworz", help="zamiast sieci użyj nagrań z katalogu")
    a = p.parse_args()
    teraz = (datetime.strptime(a.teraz, CZAS).replace(tzinfo=timezone.utc) if a.teraz
             else datetime.now(timezone.utc).replace(microsecond=0))
    if a.odtworz:
        siec = Odtwarzanie(a.odtworz)
    elif a.nagraj:
        siec = Nagrywanie(a.nagraj, (lambda adres, tekst: przytnij(adres, obetnij_do(adres, tekst, teraz)))
                           if a.teraz else przytnij)
    else:
        siec = Siec()
    if a.sprawdz_fred:
        from . import kalendarz_auto
        linie, bledy = kalendarz_auto.sprawdz_fred(Siec())
        for linia in linie:
            print(linia)
        sys.exit(1 if bledy else 0)
    if a.reset_szczytu:
        from .reset_szczytu import uruchom as reset
        kod, opis = reset(siec, teraz, a.stan, a.reset_szczytu)
        print(opis, file=sys.stderr if kod else sys.stdout)
        sys.exit(kod)
    kod, dane, wynik, pob = uruchom(siec, teraz, a.stan, a.wyjscie, a.raport, a.wymus_pasek, a.wymus_10y,
                                    not a.nagraj, a.wymus_kalendarz)
    if a.nagraj:
        # Także źródła zapasowe, żeby testy mogły udawać awarie głównych.
        for z in wszystkie_zrodla() + zrodla_orbity():
            try:
                z.pobierz(siec, teraz.date())
            except Exception as e:
                print(f"nagranie {z.nazwa}: {e}", file=sys.stderr)
    if kod == 0:
        sys.stdout.reconfigure(encoding="utf-8")
        print(raport(dane, wynik, pob, Path(a.wyjscie).stat().st_size))
        for u in wynik.uwagi:  # ostrzeżenia kalendarza widać na stronie przebiegu (bez liczb z danych)
            if u.startswith("kalendarz:"):
                print("::warning title=Kalendarz::" + bez_wartosci(u).replace("%", "%25").replace("\r", "").replace("\n", "%0A"))
    sys.exit(kod)


if __name__ == "__main__":
    main()
