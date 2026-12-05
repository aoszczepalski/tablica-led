"""Rentowności 10-letnie: dzienne z oficjalnych źródeł i miesięczne dla reszty (decyzja D3)."""
import csv
import io
import json
import re
from datetime import date, timedelta

from ..serie import data_iso, liczba, miesiac, tabela_csv, uporzadkuj
from ..siec import BladZrodla
from .wspolne import ecb, ecos, fred

ILE_DNI = 60  # tyle historii dziennej wystarcza na zmianę miesięczną


# ---------- Polska: fixing obligacji BondSpot ----------
def bondspot_dzien(siec, dzien):
    """Rentowności z drugiego fixingu danego dnia: {seria: rentowność}. Pusty słownik: brak sesji albo strona
    pokazuje pierwszy (wstępny) fixing, który drugi potrafi poprawić o kilka pb (audyt 12.2026, A3)."""
    strona = siec.tekst("https://www.bondspot.pl/fixing_obligacji",
                        {"date": dzien.strftime("%Y%m%d"), "month": dzien.month, "year": dzien.year})
    tekst = re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", re.sub(r"<(script|style).*?</\1>", " ", strona, flags=re.S)))
    start = tekst.find("BondSpot SA - FIXING")
    if "Fixing obligacji" not in tekst:
        raise BladZrodla("BondSpot: to nie jest strona fixingu")
    if start < 0:
        return {}
    tekst = tekst[start:]
    fixing = re.match(r"BondSpot SA - FIXING (\w+)", tekst)
    if not fixing or fixing.group(1) != "DRUGI":
        return {}
    naglowek = re.search(r"Data:\s*(\d{4}-\d{2}-\d{2})", tekst)
    if not naglowek or naglowek.group(1) != dzien.isoformat():
        return {}
    wiersze = re.findall(r"\b\d+ ((?:DS|PS|WS|OK)\d{4}) PL\d{10} [\d.]+ [\d.]+ (?:[\d.]+|-) (?:[\d.]+|-) [\d.]+ ([\d.]+)",
                         tekst)
    return {seria: float(rent) for seria, rent in wiersze}


def wykup(seria):
    return date(2000 + int(seria[4:6]), int(seria[2:4]), 15)


def benchmark(rentownosci, dzien):
    """Obligacja stałokuponowa (DS, PS, WS) z wykupem najbliżej 10 lat od dnia fixingu."""
    kandydaci = [s for s in rentownosci if s[:2] in ("DS", "PS", "WS") and (wykup(s) - dzien).days > 7 * 365]
    if not kandydaci:
        raise BladZrodla("BondSpot: brak obligacji około 10-letniej")
    cel = dzien + timedelta(days=3652)
    return min(kandydaci, key=lambda s: abs((wykup(s) - cel).days))


def ostatni_fixing(siec, od_dnia, wstecz=10):
    for i in range(wstecz):
        dzien = od_dnia - timedelta(days=i)
        if dzien.weekday() >= 5:
            continue
        rentownosci = bondspot_dzien(siec, dzien)
        if rentownosci:
            return dzien, rentownosci
    raise BladZrodla("BondSpot: brak fixingu w ostatnich dniach")


def polska(siec, dzis):
    """Dwa punkty: ostatni fixing i fixing sprzed co najmniej 30 dni dla tej samej obligacji."""
    dzien, teraz = ostatni_fixing(siec, dzis)
    seria = benchmark(teraz, dzien)
    punkty = [(dzien, teraz[seria])]
    dawny_dzien, dawne = ostatni_fixing(siec, dzien - timedelta(days=30))
    if seria in dawne:
        punkty.append((dawny_dzien, dawne[seria]))
    return uporzadkuj(punkty)


# ---------- pozostałe źródła dzienne ----------
def stany_zjednoczone(siec, dzis):
    punkty = []
    for rok in sorted({(dzis - timedelta(days=ILE_DNI)).year, dzis.year}):
        tekst = siec.tekst(
            "https://home.treasury.gov/resource-center/data-chart-center/interest-rates/daily-treasury-rates.csv/"
            f"{rok}/all", {"type": "daily_treasury_yield_curve", "field_tdr_date_value": rok, "page": "",
                           "_format": "csv"})
        for w in tabela_csv(tekst, ["Date", "10 Yr"]):
            m = re.fullmatch(r"(\d\d)/(\d\d)/(\d{4})", w["Date"].strip())
            v = liczba(w["10 Yr"])
            if m and v is not None:
                punkty.append((date(int(m.group(3)), int(m.group(1)), int(m.group(2))), v))
    return uporzadkuj(punkty)


def fred_dgs10(siec, dzis):
    return fred(siec, "DGS10", dzis - timedelta(days=ILE_DNI))


def niemcy(siec, dzis):
    tekst = siec.tekst(
        "https://api.statistiken.bundesbank.de/rest/data/BBSIS/D.I.ZST.ZI.EUR.S1311.B.A604.R10XX.R.A.A._Z._Z.A",
        {"startPeriod": (dzis - timedelta(days=ILE_DNI)).isoformat(), "format": "sdmx_csv", "detail": "dataonly"})
    punkty = [(data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"]))
              for w in tabela_csv(tekst, ["TIME_PERIOD", "OBS_VALUE"], separator=";")]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def japonia(siec, dzis):
    """Bieżący miesiąc i plik historyczny (potrzebny na zmianę miesięczną na początku miesiąca)."""
    baza = "https://www.mof.go.jp/english/policy/jgbs/reference/interest_rate/"
    punkty = []
    for plik in ("historical/jgbcme_all.csv", "jgbcme.csv"):
        wiersze = list(csv.reader(io.StringIO(siec.tekst(baza + plik))))
        naglowek = next((w for w in wiersze if w and w[0] == "Date"), None)
        if naglowek is None or "10Y" not in naglowek:
            raise BladZrodla("MoF: brak kolumny 10Y")
        k = naglowek.index("10Y")
        for w in wiersze:
            m = re.fullmatch(r"(\d{4})/(\d{1,2})/(\d{1,2})", w[0]) if w else None
            if m and len(w) > k and liczba(w[k]) is not None:
                d = date(*map(int, m.groups()))
                if d >= dzis - timedelta(days=ILE_DNI):
                    punkty.append((d, liczba(w[k])))
    return uporzadkuj(punkty)


def kanada(siec, dzis):
    seria = "BD.CDN.10YR.DQ.YLD"
    tekst = siec.tekst(f"https://www.bankofcanada.ca/valet/observations/{seria}/json",
                       {"start_date": (dzis - timedelta(days=ILE_DNI)).isoformat()})
    try:
        punkty = [(data_iso(o["d"]), liczba(o[seria]["v"])) for o in json.loads(tekst)["observations"]]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("Bank of Canada: zła odpowiedź") from e
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def australia(siec, dzis):
    """RBA, tabela F2 (dzienne rentowności), kolumna obligacji rządowych 10-letnich. Licencja: dane finansowe
    wolno publikować ze wskazaniem źródła (https://www.rba.gov.au/copyright/). Źródło: RBA."""
    miesiace = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
    tekst = siec.tekst("https://www.rba.gov.au/statistics/tables/csv/f2-data.csv").replace("\r", "")
    wiersze = [linia.split(",") for linia in tekst.split("\n")]
    naglowek = next((w for w in wiersze if w and w[0] == "Title"), [])
    if "Australian Government 10 year bond" not in naglowek:
        raise BladZrodla("RBA F2: brak kolumny 10-letniej")
    k = naglowek.index("Australian Government 10 year bond")
    punkty = []
    for w in wiersze:
        m = re.fullmatch(r"(\d\d)-(\w{3})-(\d{4})", w[0]) if w else None
        if m and m.group(2) in miesiace and len(w) > k and liczba(w[k]) is not None:
            d = date(int(m.group(3)), miesiace.index(m.group(2)) + 1, int(m.group(1)))
            if d >= dzis - timedelta(days=ILE_DNI):
                punkty.append((d, liczba(w[k])))
    return uporzadkuj(punkty)


def riksbank(siec, dzis, seria):
    """Riksbank publikuje dzienne 10Y także dla kilku innych krajów (dostawcą liczb jest Refinitiv)."""
    tekst = siec.tekst(f"https://api.riksbank.se/swea/v1/Observations/{seria}/"
                       f"{(dzis - timedelta(days=ILE_DNI)).isoformat()}/{dzis.isoformat()}")
    try:
        punkty = [(data_iso(o["date"]), liczba(o["value"])) for o in json.loads(tekst)]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("Riksbank: zła odpowiedź") from e
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def norwegia(siec, dzis):
    tekst = siec.tekst("https://data.norges-bank.no/api/data/GOVT_GENERIC_RATES/B.10Y.GBON",
                       {"format": "csv", "startPeriod": (dzis - timedelta(days=ILE_DNI)).isoformat()})
    punkty = [(data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"]))
              for w in tabela_csv(tekst, ["TIME_PERIOD", "OBS_VALUE"], separator=";")]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def wielka_brytania(siec, dzis):
    od = dzis - timedelta(days=ILE_DNI)
    miesiace = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
    zapis = lambda d: f"{d.day:02d}/{miesiace[d.month - 1]}/{d.year}"
    tekst = siec.tekst("https://www.bankofengland.co.uk/boeapps/database/_iadb-fromshowcolumns.asp",
                       {"csv.x": "yes", "Datefrom": zapis(od), "Dateto": zapis(dzis), "SeriesCodes": "IUDMNPY",
                        "CSVF": "TN", "UsingCodes": "Y", "VPD": "Y", "VFD": "N"})
    punkty = []
    for w in tabela_csv(tekst, ["DATE", "IUDMNPY"]):
        m = re.fullmatch(r"(\d{1,2}) (\w{3}) (\d{4})", w["DATE"].strip())
        v = liczba(w["IUDMNPY"])
        if m and m.group(2) in miesiace and v is not None:
            punkty.append((date(int(m.group(3)), miesiace.index(m.group(2)) + 1, int(m.group(1))), v))
    return uporzadkuj(punkty)


MIESIACE_ES = "ENE FEB MAR ABR MAY JUN JUL AGO SEP OCT NOV DIC".split()


def hiszpania(siec, dzis):
    """Banco de España, tabela 1.3: obligacje 10-letnie na rynku wtórnym (kolumna D_G0B1F0ZP)."""
    wiersze = list(csv.reader(io.StringIO(siec.tekst(
        "https://www.bde.es/webbe/es/estadisticas/compartido/datos/csv/ti_1_3.csv"))))
    if not wiersze or "D_G0B1F0ZP" not in wiersze[0]:
        raise BladZrodla("Banco de España: brak serii 10-letniej")
    k = wiersze[0].index("D_G0B1F0ZP")
    punkty = []
    for w in wiersze:
        m = re.fullmatch(r"(\d\d) ([A-Z]{3}) (\d{4})", w[0]) if w else None
        if m and m.group(2) in MIESIACE_ES and len(w) > k and liczba(w[k]) is not None:
            d = date(int(m.group(3)), MIESIACE_ES.index(m.group(2)) + 1, int(m.group(1)))
            if d >= dzis - timedelta(days=ILE_DNI):
                punkty.append((d, liczba(w[k])))
    return uporzadkuj(punkty)


def belgia(siec, dzis):
    tekst = siec.tekst("https://nsidisseminate-stat.nbb.be/rest/data/BE2,DF_IROLOBE2,1.0/D.10Y.F",
                       {"startPeriod": (dzis - timedelta(days=ILE_DNI)).isoformat(), "format": "csvfile"})
    punkty = [(data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"]))
              for w in tabela_csv(tekst, ["TIME_PERIOD", "OBS_VALUE"])]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


MIESIACE_CL = "Ene Feb Mar Abr May Jun Jul Ago Sep Oct Nov Dic".split()


def chile(siec, dzis):
    """Bank Centralny Chile: tabela na stronie, obligacje w peso na 10 lat (dni w nagłówku, wartości w wierszu)."""
    strona = siec.tekst("https://si3.bcentral.cl/Siete/ES/Siete/Cuadro/CAP_TASA_INTERES/MN_TASA_INTERES_09/"
                        "TMS_15/T311")
    naglowek = re.search(r"<thead.*?</thead>", strona, re.S)
    wiersz = re.search(r'data-serie="F022\.BCLP\.TIS\.AN10\.NO\.Z\.D".*?</tr>', strona, re.S)
    if not naglowek or not wiersz:
        raise BladZrodla("Bank Chile: brak tabeli z serią 10-letnią")
    dni = re.findall(r">\s*(\d\d)\.(\w{3})\.(\d{4})\s*</th>", naglowek.group(0))
    komorki = re.findall(r'<td class="ar col[^"]*">(.*?)</td>', wiersz.group(0), re.S)
    if not dni or len(dni) != len(komorki):
        raise BladZrodla("Bank Chile: daty nie pasują do wartości")
    punkty = [(date(int(r), MIESIACE_CL.index(m) + 1, int(d)), liczba(v.strip()))
              for (d, m, r), v in zip(dni, komorki) if m in MIESIACE_CL]
    return uporzadkuj((d, v) for d, v in punkty if v is not None and d >= dzis - timedelta(days=ILE_DNI))


def islandia(siec, dzis):
    """Bank Centralny Islandii: szacowana krzywa obligacji nieindeksowanych, 10 lat."""
    tekst = siec.tekst("https://sedlabanki.is/xmltimeseries/Default.aspx",
                       {"DagsFra": (dzis - timedelta(days=ILE_DNI)).isoformat(), "DagsTil": dzis.isoformat(),
                        "TimeSeriesID": 30103, "Type": "xml"})
    wpisy = re.findall(r"<Date>(\d{1,2})/(\d{1,2})/(\d{4})[^<]*</Date>\s*<Value>([^<]*)</Value>", tekst)
    punkty = [(date(int(r), int(m), int(d)), liczba(v)) for m, d, r, v in wpisy]
    return uporzadkuj((d, v) for d, v in punkty if v is not None)


def korea(siec, dzis):
    return ecos(siec, "817Y002", "010210000", dzis - timedelta(days=ILE_DNI), dzis)


# ---------- miesięczne ----------
UE = ["DE", "FR", "IT", "ES", "NL", "SE", "DK", "FI", "AT", "BE", "IE", "PT", "GR", "CZ", "HU", "SK", "SI", "EE",
      "LV", "LT", "LU", "PL"]
OECD_KODY = {"GB": "GBR", "CH": "CHE", "NO": "NOR", "MX": "MEX", "CL": "CHL", "CO": "COL", "CR": "CRI",
             "AU": "AUS", "NZ": "NZL", "KR": "KOR", "IL": "ISR", "CA": "CAN", "JP": "JPN", "US": "USA"}


def ebc_miesieczne(siec, dzis):
    """Długoterminowe stopy konwergencji dla krajów UE: {kod: szereg}."""
    wiersze = ecb(siec, "IRS/M." + "+".join(UE) + ".L.L40.CI.0000..N.Z",
                  {"startPeriod": (dzis - timedelta(days=200)).strftime("%Y-%m")})
    punkty = {}
    for w in wiersze:
        v = liczba(w["OBS_VALUE"])
        if v is not None:
            punkty.setdefault(w["REF_AREA"], []).append((miesiac(w["TIME_PERIOD"]), v))
    return {kod: uporzadkuj(p) for kod, p in punkty.items()}


def oecd_miesieczne(siec, dzis):
    """OECD SDMX, długoterminowe stopy: {kod dwuliterowy: szereg}."""
    tekst = siec.tekst("https://sdmx.oecd.org/public/rest/data/OECD.SDD.STES,DSD_STES@DF_FINMARK,4.0/"
                       + "+".join(OECD_KODY.values()) + ".M.IRLT......",
                       {"startPeriod": (dzis - timedelta(days=200)).strftime("%Y-%m"), "format": "csvfile"})
    odwrotnie = {v: k for k, v in OECD_KODY.items()}
    punkty = {}
    for w in tabela_csv(tekst, ["REF_AREA", "TIME_PERIOD", "OBS_VALUE"]):
        v = liczba(w["OBS_VALUE"])
        if v is not None and w["REF_AREA"] in odwrotnie and re.fullmatch(r"\d{4}-\d\d", w["TIME_PERIOD"]):
            punkty.setdefault(odwrotnie[w["REF_AREA"]], []).append((miesiac(w["TIME_PERIOD"]), v))
    if not punkty:
        raise BladZrodla("OECD: brak wartości")
    return {kod: uporzadkuj(p) for kod, p in punkty.items()}


def fred_miesieczne(siec, dzis, kod):
    szereg = fred(siec, f"IRLTLT01{kod}M156N", dzis - timedelta(days=200))
    return [(miesiac(d.strftime("%Y-%m")), v) for d, v in szereg]
