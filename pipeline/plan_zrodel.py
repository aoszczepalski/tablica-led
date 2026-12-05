"""Które źródła, w jakiej kolejności, dla której liczby. Tu zapisane są decyzje właściciela
(docs/07_rozpoznanie.md: D2 Yahoo dla DAX, STOXX600, złota i srebra; D3 10Y tylko oficjalne;
D5 Turcja bez 10Y; D6 górna granica stopy Fed; od 29.11.2026 także SPX i ropa z Yahoo, FRED jako zapas,
oraz kolejne oficjalne źródła dzienne z docs/08_dzienne_10y.md)."""
from dataclasses import dataclass
from typing import Optional

from .pobieracz import Zrodlo
from .zrodla import komunikaty as k
from .zrodla import rentownosci as r
from .zrodla import rynki as m
from .zrodla import stopy as s
from .zrodla.kalendarze import GIELDY

# Kolejność jak w tablicy: Polska, USA, potem rotacja z ekranu dziennego.
KRAJE = ("PL US DE GB JP FR IT ES NL CH SE NO DK FI AT BE IE PT GR CZ HU SK SI EE LV LT LU CA MX CL CO CR AU NZ "
         "KR IL TR IS").split()
STREFA_EURO = set("DE FR IT ES NL FI AT BE IE PT GR SK SI EE LV LT LU".split())
assert set(KRAJE) - {"CR"} == set(GIELDY)
# Kraje bez rynkowego dziennego benchmarku 10Y: tablica pokazuje wartość miesięczną z napisem MIES.
BEZ_BENCHMARKU = {"EE", "LV", "LT", "LU", "CR"}


@dataclass
class Ogniwo:
    zrodlo: Zrodlo
    kod: Optional[str] = None  # klucz w wyniku źródła obejmującego wiele krajów


def _kraj(zrodlo, kod=None):
    return Ogniwo(zrodlo, kod)


# ---------- stopy ----------
BIS = Zrodlo("bis", "BIS", s.bis, co_ile_h=6)
NYFED = Zrodlo("nyfed", "NY FED", s.nyfed_gorna_granica, co_ile_h=6)
FED = Zrodlo("fed", "FRED", s.fed_gorna_granica, co_ile_h=6)
NBP_STOPA = Zrodlo("nbp_stopa", "NBP", s.nbp, co_ile_h=1)
EBC_STOPA = Zrodlo("ebc_stopa", "EBC", s.ebc_depozytowa, co_ile_h=1)
# Wprost z banków centralnych tam, gdzie BIS się spóźnia. Izraela tu nie ma: Bank Izraela nie pozwala
# publikować swoich danych bez pisemnej zgody (docs/08_dzienne_10y.md).
STOPY_Z_BANKU = {
    "NO": Zrodlo("norges_stopa", "NORGES BANK", s.norwegia, co_ile_h=1),
    "AU": Zrodlo("rba", "RBA", s.australia, co_ile_h=1),
    "CA": Zrodlo("boc_stopa", "BANK OF CANADA", s.kanada, co_ile_h=1),
    "SE": Zrodlo("riksbank_stopa", "RIKSBANK", lambda siec, dzis: r.riksbank(siec, dzis, "SECBREPOEFF"), co_ile_h=1),
    "HU": Zrodlo("mnb", "MNB", s.wegry, co_ile_h=1),
    "KR": Zrodlo("ecos_stopa", "ECOS", s.korea, co_ile_h=1),
    # Decyzje właściciela 3.12.2026: NBP główne dla PL, ČNB, certyfikaty depozytowe Danii, SNB (użytek niekomercyjny).
    "PL": NBP_STOPA,
    "CZ": Zrodlo("cnb_stopa", "CNB", s.czechy, co_ile_h=1),
    "DK": Zrodlo("dk_stopa", "DANMARKS NATIONALBANK", s.dania, co_ile_h=1),
    "CH": Zrodlo("snb_stopa", "SNB", s.szwajcaria, co_ile_h=1),
    "GB": Zrodlo("boe_stopa", "BANK OF ENGLAND", s.wielka_brytania, co_ile_h=1),
}


# Komunikaty prasowe o decyzji (kalendarz: WYN w minucie decyzji, docs/03_dane.md "Komunikaty banków"). Odstęp w pamięci
# krótki, a w oknie decyzji źródło i tak jest brane od nowa (pipeline/kalendarz_auto.py). BoJ (tylko PDF) i RPP (strony
# NBP blokują automaty) bez komunikatu: zostaje mechanizm stop.
KOMUNIKATY = {
    "US": Zrodlo("komunikat_fed", "FED", k.fed, co_ile_h=0.05),
    "DE": Zrodlo("komunikat_ebc", "EBC", k.ebc, co_ile_h=0.05),
    "GB": Zrodlo("komunikat_boe", "BANK OF ENGLAND", k.boe, co_ile_h=0.05),
}


def lancuch_stopy(kod):
    if kod == "US":
        return [_kraj(NYFED), _kraj(FED)]
    if kod == "CR":
        return []  # BIS nie ma Kostaryki; wartość tylko z pliku stopy_override.json
    if kod in STREFA_EURO:
        # Stopa depozytowa wprost z EBC (jasna licencja, seria dzienna do bieżącego dnia); BIS zapasem.
        return [_kraj(EBC_STOPA), _kraj(BIS, "XM")]
    lancuch = [_kraj(BIS, kod)]
    if kod in STOPY_Z_BANKU:
        lancuch.insert(0, _kraj(STOPY_Z_BANKU[kod]))
    return lancuch


# ---------- rentowności 10Y ----------
EBC_10Y = Zrodlo("ebc_10y", "EBC", r.ebc_miesieczne, co_ile_h=24, miesieczne=True)
OECD_10Y = Zrodlo("oecd_10y", "OECD", r.oecd_miesieczne, co_ile_h=24, miesieczne=True)
DZIENNE = {
    "PL": [Zrodlo("bondspot", "BONDSPOT", r.polska)],
    "US": [Zrodlo("ustreasury", "US TREASURY", r.stany_zjednoczone), Zrodlo("fred_dgs10", "FRED", r.fred_dgs10)],
    "DE": [Zrodlo("bundesbank", "BUNDESBANK", r.niemcy)],
    "JP": [Zrodlo("mof", "MOF", r.japonia, co_ile_h=6)],
    "CA": [Zrodlo("boc", "BANK OF CANADA", r.kanada)],
    "SE": [Zrodlo("riksbank", "RIKSBANK", lambda siec, dzis: r.riksbank(siec, dzis, "SEGVB10YC"), co_ile_h=6)],
    "NO": [Zrodlo("norges", "NORGES BANK", r.norwegia)],
    # Riksbank ma brytyjskie 10Y z tego samego dnia, Bank Anglii spóźnia się o 1-2 sesje.
    "GB": [Zrodlo("riksbank_GB", "RIKSBANK", lambda siec, dzis: r.riksbank(siec, dzis, "GBGVB10Y"), co_ile_h=6),
           Zrodlo("boe", "BOE", r.wielka_brytania)],
    "ES": [Zrodlo("bde", "BANCO DE ESPANA", r.hiszpania, co_ile_h=6)],
    "BE": [Zrodlo("nbb", "NBB", r.belgia)],
    "CL": [Zrodlo("bcch", "BANCO CENTRAL CHILE", r.chile, co_ile_h=6)],
    "KR": [Zrodlo("ecos_10y", "ECOS", r.korea)],
    # F2 bywa niedostępna dla automatów (serwer odmawia): wtedy zostaje wartość miesięczna OECD.
    "AU": [Zrodlo("rba_f2", "RBA", r.australia, co_ile_h=6)],
    "IS": [Zrodlo("sedlabanki", "SEDLABANKI", r.islandia, co_ile_h=6)],
}
for _kod in ("FR", "NL", "DK", "FI"):
    DZIENNE[_kod] = [Zrodlo("riksbank_" + _kod, "RIKSBANK",
                            lambda siec, dzis, k=_kod: r.riksbank(siec, dzis, k + "GVB10Y"), co_ile_h=6)]


def _fred_10y(kod):
    return Zrodlo(f"fred_10y_{kod}", "FRED", lambda siec, dzis, k=kod: r.fred_miesieczne(siec, dzis, k),
                  co_ile_h=24, miesieczne=True)


def lancuch_10y(kod):
    if kod == "TR":
        return []
    lancuch = [_kraj(z) for z in DZIENNE.get(kod, [])]
    if kod in ("US", "IS"):  # bez zapasu miesięcznego
        return lancuch
    if kod in r.UE:
        lancuch.append(_kraj(EBC_10Y, kod))
    else:
        lancuch.append(_kraj(OECD_10Y, kod))
    if kod not in ("EE", "LV", "LT", "CO", "CR"):  # tych serii FRED nie ma
        lancuch.append(_kraj(_fred_10y(kod)))
    return lancuch


# ---------- pasek ----------
@dataclass
class Instrument:
    nazwa: str
    biezace: list
    szczyt: Optional[Zrodlo] = None
    indeks: bool = False  # dzienny skok ponad 15% uznajemy za błąd źródła
    # Giełda, według której oceniamy, czy notowanie jest opóźnione; None = rynek całą dobę (bitcoin).
    gielda: Optional[str] = None
    # Rodzaj pozycji dla limitów skoku względem poprzedniej wartości (pipeline/skladanie.py, LIMITY_SKOKU):
    # indeks, krypto, waluta, kontrakt.
    typ: str = "indeks"


def _fred(nazwa, seria, gielda, indeks=True):
    return Instrument(nazwa, [Zrodlo("fred_" + seria, "FRED", m.fred_biezace(seria), co_ile_h=2)],
                      Zrodlo("szczyt_" + seria, "FRED", m.fred_szczyt(seria), co_ile_h=20), indeks, gielda)


def _yahoo(nazwa, symbol, gielda, indeks, zapas_fred=None):
    kontrakt = not indeks  # złoto, srebro, ropa: kontrakty terminowe (rolowanie, docs/03_dane.md)
    biezace = [Zrodlo("yahoo_" + symbol, "YAHOO", m.yahoo_biezace(symbol, kontrakt), co_ile_h=0.4)]
    if zapas_fred:
        biezace.append(Zrodlo("fred_" + zapas_fred, "FRED", m.fred_biezace(zapas_fred), co_ile_h=2))
    return Instrument(nazwa, biezace, Zrodlo("szczyt_" + symbol, "YAHOO", m.yahoo_szczyt(symbol), co_ile_h=20),
                      indeks, gielda, "indeks" if indeks else "kontrakt")


def _gpw(nazwa, isin_klucz, indeks=True):
    isin = m.ISIN_GPW[isin_klucz]
    wielkosc = isin_klucz.lower()
    return Instrument(nazwa, [Zrodlo("gpw" if isin_klucz == "WIG" else "gpw_" + wielkosc, "GPW BENCHMARK",
                                     m.gpw_biezace(isin), co_ile_h=0.4)],
                      Zrodlo("szczyt_" + wielkosc, "GPW BENCHMARK", m.gpw_szczyt(isin), co_ile_h=20), indeks, "XWAR")


# Kolejność na pasku (decyzja właściciela 3.12.2026). Waluty bez rekordu ATH (brak `szczyt`).
PASEK = [
    _yahoo("SPX", "^GSPC", "XNYS", True, "SP500"),
    _yahoo("NASDAQ", "^NDX", "XNYS", True, "NASDAQ100"),
    _yahoo("STOXX600", "^STOXX", "XETR", True),
    _yahoo("NIKKEI", "^N225", "XTKS", True, "NIKKEI225"),
    _yahoo("KOSPI", "^KS11", "XKRX", True),
    _gpw("WIG", "WIG"),
    _gpw("WIG20", "WIG20"),
    _gpw("MWIG40", "MWIG40"),
    _gpw("SWIG80", "SWIG80"),
    _yahoo("DAX", "^GDAXI", "XETR", True),
    _yahoo("MDAX", "^MDAXI", "XETR", True),
    Instrument("BTC", [Zrodlo("coingecko", "COINGECKO", m.coingecko, co_ile_h=0.4),
                       Zrodlo("fred_CBBTCUSD", "FRED", m.fred_biezace("CBBTCUSD"))],
               Zrodlo("szczyt_CBBTCUSD", "FRED", m.fred_szczyt("CBBTCUSD"), co_ile_h=20), typ="krypto"),
    Instrument("ETH", [Zrodlo("coingecko_eth", "COINGECKO", m.coingecko_moneta("ethereum"), co_ile_h=0.4),
                       Zrodlo("fred_CBETHUSD", "FRED", m.fred_biezace("CBETHUSD"))],
               Zrodlo("szczyt_CBETHUSD", "FRED", m.fred_szczyt("CBETHUSD"), co_ile_h=20), typ="krypto"),
    Instrument("EURUSD", [Zrodlo("ebc_eurusd", "EBC", m.ebc_eurusd), Zrodlo("nbp_eurusd", "NBP", m.nbp_eurusd)],
               gielda="XETR", typ="waluta"),
    Instrument("EURPLN", [Zrodlo("nbp_eur", "NBP", m.nbp_waluta("EUR")), Zrodlo("ebc_eurpln", "EBC", m.ebc_eurpln)],
               gielda="XWAR", typ="waluta"),
    Instrument("USDPLN", [Zrodlo("nbp_usd", "NBP", m.nbp_waluta("USD")), Zrodlo("ebc_usdpln", "EBC", m.ebc_usdpln)],
               gielda="XWAR", typ="waluta"),
    Instrument("GBPPLN", [Zrodlo("nbp_gbp", "NBP", m.nbp_gbppln), Zrodlo("ebc_gbppln", "EBC", m.ebc_gbppln)],
               gielda="XWAR", typ="waluta"),
    _yahoo("ZLOTO", "GC=F", "XNYS", False),
    _yahoo("SREBRO", "SI=F", "XNYS", False),
    _yahoo("ROPA", "BZ=F", "XLON", False, "DCOILBRENTEU"),
]


def wszystkie_zrodla():
    """Każde źródło z planu, także zapasowe (do nagrywania odpowiedzi na potrzeby testów)."""
    zrodla = {}
    for kod in KRAJE:
        for ogniwo in lancuch_stopy(kod) + lancuch_10y(kod):
            zrodla[ogniwo.zrodlo.nazwa] = ogniwo.zrodlo
    for instrument in PASEK:
        for z in instrument.biezace + ([instrument.szczyt] if instrument.szczyt else []):
            zrodla[z.nazwa] = z
    return list(zrodla.values())
