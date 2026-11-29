"""Źródła używane w kilku miejscach: FRED i ECB Data Portal."""
from ..serie import data_iso, liczba, tabela_csv, uporzadkuj
from ..siec import BladZrodla

FRED = "https://fred.stlouisfed.org/graph/fredgraph.csv"
ECB = "https://data-api.ecb.europa.eu/service/data/"


def fred(siec, seria, od=None):
    """Szereg z FRED (CSV bez klucza). `od` skraca odpowiedź."""
    params = {"id": seria}
    if od:
        params["cosd"] = od.isoformat()
    wiersze = tabela_csv(siec.tekst(FRED, params), ["observation_date", seria])
    punkty = [(data_iso(w["observation_date"]), liczba(w[seria])) for w in wiersze]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def ecb(siec, sciezka, params):
    """Wiersze CSV z ECB Data Portal."""
    tekst = siec.tekst(ECB + sciezka, {**params, "format": "csvdata"})
    wiersze = tabela_csv(tekst, ["TIME_PERIOD", "OBS_VALUE"])
    if not wiersze:
        raise BladZrodla("ECB: brak wierszy")
    return wiersze
