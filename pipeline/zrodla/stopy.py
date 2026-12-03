"""Stopy banków centralnych: BIS (wszystkie kraje naraz), USA: NY Fed; zapas: FRED, NBP, EBC.
NO, AU, HU i KR wprost z banków centralnych (BIS bywa spóźniony o tygodnie), z BIS jako zapasem."""
import io
import json
import re
import zipfile
from datetime import date, timedelta
from xml.etree import ElementTree

from ..serie import data_iso, liczba, tabela_csv, uporzadkuj
from ..siec import BladZrodla
from .wspolne import ecb, ecos, fred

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


def norwegia(siec, dzis):
    tekst = siec.tekst("https://data.norges-bank.no/api/data/IR/B.KPRA.SD.R",
                       {"format": "csv", "startPeriod": (dzis - timedelta(days=HISTORIA_DNI)).isoformat()})
    punkty = [(data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"]))
              for w in tabela_csv(tekst, ["TIME_PERIOD", "OBS_VALUE"], separator=";")]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def kanada(siec, dzis):
    """Bank of Canada, Valet API: docelowa stopa jednodniowa (seria V39079), bez klucza.
    Warunki: https://www.bankofcanada.ca/terms/ (treści wolno kopiować i rozpowszechniać)."""
    tekst = siec.tekst("https://www.bankofcanada.ca/valet/observations/V39079/json",
                       {"start_date": (dzis - timedelta(days=HISTORIA_DNI)).isoformat()})
    try:
        punkty = [(data_iso(o["d"]), liczba(o["V39079"]["v"])) for o in json.loads(tekst)["observations"]]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("Bank of Canada: zła odpowiedź na stopę") from e
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


MIESIACE_EN = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()


def australia(siec, dzis):
    """Reserve Bank of Australia, tabela F1, kolumna "Cash Rate Target" (licencja CC BY 4.0)."""
    wiersze = tekst_na_wiersze(siec.tekst("https://www.rba.gov.au/statistics/tables/csv/f1-data.csv"))
    naglowek = next((w for w in wiersze if w and w[0] == "Title"), [])
    if "Cash Rate Target" not in naglowek:
        raise BladZrodla("RBA: brak kolumny stopy docelowej")
    k = naglowek.index("Cash Rate Target")
    punkty = []
    for w in wiersze:
        m = re.fullmatch(r"(\d\d)-(\w{3})-(\d{4})", w[0]) if w else None
        if m and m.group(2) in MIESIACE_EN and len(w) > k and liczba(w[k]) is not None:
            d = date(int(m.group(3)), MIESIACE_EN.index(m.group(2)) + 1, int(m.group(1)))
            if d >= dzis - timedelta(days=HISTORIA_DNI):
                punkty.append((d, liczba(w[k])))
    return uporzadkuj(punkty)


def tekst_na_wiersze(tekst):
    return [linia.split(",") for linia in tekst.replace("\r", "").split("\n")]


def wegry(siec, dzis):
    """Magyar Nemzeti Bank: arkusz ze wszystkimi zmianami stopy bazowej (data wejścia w życie, wartość).
    Stopa obowiązuje do następnej zmiany, więc ostatni punkt szeregu ma dzisiejszą datę."""
    plik = siec.bajty("https://www.mnb.hu/root/BaseRate/BaseRateExcel/alapkamat.xlsx")
    try:
        zmiany = _arkusz_mnb(plik)
    except (zipfile.BadZipFile, KeyError, ValueError, IndexError, ElementTree.ParseError) as e:
        raise BladZrodla("MNB: nie da się odczytać arkusza") from e
    zmiany = uporzadkuj((d, v) for d, v in zmiany if d <= dzis)
    return uporzadkuj(zmiany + [(dzis, zmiany[-1][1])])


def _arkusz_mnb(plik):
    ns = {"x": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}
    with zipfile.ZipFile(io.BytesIO(plik)) as z:
        napisy = ["".join(t.text or "" for t in si.iter(f"{{{ns['x']}}}t"))
                  for si in ElementTree.fromstring(z.read("xl/sharedStrings.xml")).findall("x:si", ns)]
        arkusz = ElementTree.fromstring(z.read("xl/worksheets/sheet1.xml"))
    punkty = []
    for wiersz in arkusz.iter(f"{{{ns['x']}}}row"):
        komorki = {}
        for c in wiersz.findall("x:c", ns):
            v = c.find("x:v", ns)
            if v is not None:
                komorki[c.get("r")[0]] = napisy[int(v.text)] if c.get("t") == "s" else v.text
        dzien, stopa = liczba(komorki.get("A", "")), liczba(str(komorki.get("B", "")).replace("%", ""))
        if dzien is not None and stopa is not None:
            # Excel liczy dni od 30.12.1899.
            punkty.append((date(1899, 12, 30) + timedelta(days=int(dzien)), stopa))
    return punkty


def korea(siec, dzis):
    return ecos(siec, "722Y001", "0101000", dzis - timedelta(days=HISTORIA_DNI), dzis)
