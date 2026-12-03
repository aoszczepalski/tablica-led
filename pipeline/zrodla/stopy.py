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


def szereg_ze_zmian(zmiany, dzis):
    """Lista zmian (data wejścia w życie, stopa) na szereg ostatnich 100 dni: wartość obowiązująca na początku
    okna, zmiany w oknie i punkt z dzisiejszą datą (stopa obowiązuje do następnej zmiany)."""
    zmiany = uporzadkuj((d, v) for d, v in zmiany if d <= dzis)
    poczatek = dzis - timedelta(days=HISTORIA_DNI)
    punkty = [(d, v) for d, v in zmiany if d >= poczatek]
    przed = [(d, v) for d, v in zmiany if d < poczatek]
    if przed:
        punkty.append((poczatek, przed[-1][1]))
    punkty.append((dzis, zmiany[-1][1]))
    return uporzadkuj(punkty)


def czechy(siec, dzis):
    """Česká národní banka: dwutygodniowa stopa repo, pełna historia zmian (data wejścia w życie|stopa).
    Źródło: https://www.cnb.cz/cs/casto-kladene-dotazy/.galleries/vyvoj_repo_historie.txt"""
    zmiany = []
    for w in tabela_csv(siec.tekst("https://www.cnb.cz/cs/casto-kladene-dotazy/.galleries/vyvoj_repo_historie.txt"),
                        ["PLATNA_OD", "CNB_REPO_SAZBA_V_%"], separator="|"):
        tekst = w["PLATNA_OD"].strip()
        v = liczba(w["CNB_REPO_SAZBA_V_%"])
        if re.fullmatch(r"\d{8}", tekst) and v is not None:
            zmiany.append((date(int(tekst[:4]), int(tekst[4:6]), int(tekst[6:])), v))
    return szereg_ze_zmian(zmiany, dzis)


def dania(siec, dzis):
    """Danmarks Nationalbank (StatBank, tabela DNRENTD): stopa certyfikatów depozytowych, dziennie.
    Decyzja właściciela 3.12.2026: to jest stopa polityki Danii."""
    lata = sorted({(dzis - timedelta(days=HISTORIA_DNI)).year, dzis.year})
    tekst = siec.tekst("https://api.statbank.dk/v1/data/DNRENTD/CSV",
                       {"lang": "en", "delimiter": "Semicolon", "INSTRUMENT": "OIBNAA", "LAND": "DK", "OPGOER": "E",
                        "Tid": ",".join(f"{rok}M*" for rok in lata)})
    punkty = []
    for w in tabela_csv(tekst, ["TID", "INDHOLD"], separator=";"):
        m = re.fullmatch(r"(\d{4})M(\d\d)D(\d\d)", w["TID"].strip())
        v = liczba(w["INDHOLD"])
        if m and v is not None:
            punkty.append((date(int(m.group(1)), int(m.group(2)), int(m.group(3))), v))
    return uporzadkuj((d, v) for d, v in punkty if d <= dzis and d >= dzis - timedelta(days=HISTORIA_DNI))


def szwajcaria(siec, dzis):
    """Szwajcarski Bank Narodowy (portal danych, kostka snbgwdzid, wiersz LZ = stopa polityki SNB).
    Warunki: użytek niekomercyjny, zgoda właściciela dla projektu domowego (3.12.2026)."""
    tekst = siec.tekst("https://data.snb.ch/api/cube/snbgwdzid/data/csv/en",
                       {"fromDate": (dzis - timedelta(days=HISTORIA_DNI)).isoformat()})
    # Trzy pierwsze wiersze to opis kostki, nagłówek zaczyna się od "Date".
    tekst = tekst[tekst.index('"Date"'):] if '"Date"' in tekst else tekst
    punkty = [(data_iso(w["Date"]), liczba(w["Value"])) for w in tabela_csv(tekst, ["Date", "D0", "Value"], separator=";")
              if w["D0"] == "LZ"]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None and d <= dzis)


def wielka_brytania(siec, dzis):
    """Bank of England, baza IADB, seria IUDBEDR (Bank Rate, dziennie). OGL v3.0, ze źródłem."""
    miesiace = MIESIACE_EN
    zapis = lambda d: f"{d.day:02d}/{miesiace[d.month - 1]}/{d.year}"
    tekst = siec.tekst("https://www.bankofengland.co.uk/boeapps/database/_iadb-fromshowcolumns.asp",
                       {"csv.x": "yes", "Datefrom": zapis(dzis - timedelta(days=HISTORIA_DNI)), "Dateto": zapis(dzis),
                        "SeriesCodes": "IUDBEDR", "CSVF": "TN", "UsingCodes": "Y", "VPD": "Y", "VFD": "N"})
    punkty = []
    for w in tabela_csv(tekst, ["DATE", "IUDBEDR"]):
        m = re.fullmatch(r"(\d{1,2}) (\w{3}) (\d{4})", w["DATE"].strip())
        v = liczba(w["IUDBEDR"])
        if m and m.group(2) in miesiace and v is not None:
            punkty.append((date(int(m.group(3)), miesiace.index(m.group(2)) + 1, int(m.group(1))), v))
    return uporzadkuj(punkty)
