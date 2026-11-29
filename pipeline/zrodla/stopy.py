"""Stopy banków centralnych: BIS (wszystkie kraje naraz), USA: NY Fed; zapas: FRED, NBP, EBC."""
import json
import re
from datetime import timedelta

from ..serie import data_iso, liczba, tabela_csv, uporzadkuj
from ..siec import BladZrodla
from .wspolne import ecb, fred

# Starsze wartości nie są potrzebne: zmiana miesięczna i opóźnienie BIS mieszczą się w tym oknie.
HISTORIA_DNI = 100

BIS = "https://stats.bis.org/api/v2/data/dataflow/BIS/WS_CBPOL/1.0/D."
# Kody BIS: XM to strefa euro. Kostaryki BIS nie ma.
BIS_KODY = ["PL", "XM", "GB", "JP", "CH", "SE", "NO", "DK", "CZ", "HU", "CA", "MX", "CL", "CO", "AU", "NZ", "KR",
            "IL", "TR", "IS"]


def bis(siec, dzis):
    """Słownik kod BIS -> szereg stopy z ostatnich 100 dni."""
    tekst = siec.tekst(BIS + "+".join(BIS_KODY),
                       {"startPeriod": (dzis - timedelta(days=HISTORIA_DNI)).isoformat(), "format": "csv"})
    punkty = {}
    for w in tabela_csv(tekst, ["REF_AREA", "TIME_PERIOD", "OBS_VALUE"]):
        d, v = data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"])
        if d and v is not None:
            punkty.setdefault(w["REF_AREA"], []).append((d, v))
    if not punkty:
        raise BladZrodla("BIS: brak wartości")
    return {kod: uporzadkuj(p) for kod, p in punkty.items()}


def fed_gorna_granica(siec, dzis):
    """Górna granica przedziału Fed (decyzja D6)."""
    return fred(siec, "DFEDTARU", dzis - timedelta(days=HISTORIA_DNI))


def nyfed_gorna_granica(siec, dzis):
    """Górna granica przedziału Fed z interfejsu Banku Rezerwy Federalnej w Nowym Jorku."""
    tekst = siec.tekst("https://markets.newyorkfed.org/api/rates/unsecured/effr/last/70.json")
    try:
        punkty = [(data_iso(w["effectiveDate"]), liczba(w["targetRateTo"])) for w in json.loads(tekst)["refRates"]]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("NY Fed: zła odpowiedź") from e
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def nbp(siec, dzis):
    """Stopa referencyjna NBP: jeden punkt z dnia dzisiejszego (plik podaje tylko bieżącą)."""
    tekst = siec.tekst("https://static.nbp.pl/dane/stopy/stopy_procentowe.xml")
    pozycja = re.search(r'<pozycja[^>]*?id="ref"[^>]*?oprocentowanie="([\d,]+)"', tekst, re.S)
    if not pozycja or liczba(pozycja.group(1)) is None:
        raise BladZrodla("NBP: brak stopy referencyjnej")
    return [(dzis, liczba(pozycja.group(1)))]


def ebc_depozytowa(siec, dzis):
    wiersze = ecb(siec, "FM/D.U2.EUR.4F.KR.DFR.LEV", {"startPeriod": (dzis - timedelta(days=HISTORIA_DNI)).isoformat()})
    return uporzadkuj((data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"])) for w in wiersze
                      if data_iso(w["TIME_PERIOD"]) and data_iso(w["TIME_PERIOD"]) <= dzis
                      and liczba(w["OBS_VALUE"]) is not None)
