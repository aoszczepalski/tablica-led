"""Źródła używane w kilku miejscach: FRED, ECB Data Portal i ECOS Banku Korei."""
import json
import os

from ..serie import data_iso, liczba, tabela_csv, uporzadkuj
from ..siec import BladZrodla

FRED = "https://fred.stlouisfed.org/graph/fredgraph.csv"
FRED_API = "https://api.stlouisfed.org/fred/series/observations"
ECB = "https://data-api.ecb.europa.eu/service/data/"
ECOS = "https://ecos.bok.or.kr/api/StatisticSearch/"


def fred(siec, seria, od=None):
    """Szereg z FRED. Z kluczem (zmienna FRED_API_KEY) przez oficjalne API, bez niego przez CSV
    ze strony, który nie odpowiada serwerom GitHuba. `od` skraca odpowiedź."""
    klucz_api = os.environ.get("FRED_API_KEY", "").strip()
    if klucz_api:
        return _fred_api(siec, seria, od, klucz_api)
    params = {"id": seria}
    if od:
        params["cosd"] = od.isoformat()
    wiersze = tabela_csv(siec.tekst(FRED, params), ["observation_date", seria])
    punkty = [(data_iso(w["observation_date"]), liczba(w[seria])) for w in wiersze]
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def _fred_api(siec, seria, od, klucz_api):
    params = {"series_id": seria, "file_type": "json", "api_key": klucz_api}
    if od:
        params["observation_start"] = od.isoformat()
    try:
        obserwacje = json.loads(siec.tekst(FRED_API, params))["observations"]
        punkty = [(data_iso(o["date"]), liczba(o["value"])) for o in obserwacje]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("FRED API: zła odpowiedź") from e
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)


def ecb(siec, sciezka, params):
    """Wiersze CSV z ECB Data Portal."""
    tekst = siec.tekst(ECB + sciezka, {**params, "format": "csvdata"})
    wiersze = tabela_csv(tekst, ["TIME_PERIOD", "OBS_VALUE"])
    if not wiersze:
        raise BladZrodla("ECB: brak wierszy")
    return wiersze


def ecos(siec, tabela, pozycja, od, do):
    """Szereg dzienny z ECOS Banku Korei. Potrzebny darmowy klucz w zmiennej ECOS_API_KEY."""
    klucz_api = os.environ.get("ECOS_API_KEY", "").strip()
    if not klucz_api:
        raise BladZrodla("ECOS: brak klucza ECOS_API_KEY")
    tekst = siec.tekst(f"{ECOS}{klucz_api}/json/en/1/100/{tabela}/D/{od:%Y%m%d}/{do:%Y%m%d}/{pozycja}")
    try:
        wiersze = json.loads(tekst)["StatisticSearch"]["row"]
        punkty = [(data_iso(f"{w['TIME'][:4]}-{w['TIME'][4:6]}-{w['TIME'][6:]}"), liczba(w["DATA_VALUE"]))
                  for w in wiersze]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("ECOS: zła odpowiedź") from e
    return uporzadkuj((d, v) for d, v in punkty if d and v is not None)
