"""Pogoda (Open-Meteo), orbita ISS (CelesTrak) i Voyager 1 (JPL Horizons)."""
import json
import re
from datetime import datetime, timedelta, timezone

from ..serie import liczba
from ..siec import BladZrodla

POLA = {"temperature_2m": "T", "dew_point_2m": "Td", "relative_humidity_2m": "rh", "cloud_cover_low": "chm_n",
        "cloud_cover_mid": "chm_s", "cloud_cover_high": "chm_w", "wind_speed_10m": "wiatr",
        "wind_gusts_10m": "porywy", "wind_speed_250hPa": "wiatr_250", "precipitation": "opad",
        "weather_code": "kod"}


def ikona(kod, dzien):
    """Kod pogody WMO na nazwę ikony tablicy."""
    if kod == 0:
        return "sun" if dzien else "moon"
    if kod in (1, 2):
        return "part"
    if kod in (45, 48):
        return "fog"
    if kod == 3:
        return "cloud"
    if kod in (71, 73, 75, 77, 85, 86):
        return "snow"
    return "rain"


def pogoda(siec, szerokosc, dlugosc):
    """{"teraz": {...}, "godziny": [ ... ]} dla trzech dób, czasy w UTC."""
    wspolne = {"latitude": szerokosc, "longitude": dlugosc, "timezone": "UTC", "forecast_days": 3, "past_days": 1}
    glowne = siec.tekst("https://api.open-meteo.com/v1/forecast",
                        {**wspolne, "hourly": ",".join(POLA), "current": "temperature_2m,weather_code,is_day",
                         "wind_speed_unit": "ms"})
    try:
        aerozole_tekst = siec.tekst("https://air-quality-api.open-meteo.com/v1/air-quality",
                                    {**wspolne, "hourly": "aerosol_optical_depth"})
        a = json.loads(aerozole_tekst)["hourly"]
        aerozole = dict(zip(a["time"], a["aerosol_optical_depth"]))
    except (BladZrodla, ValueError, KeyError, TypeError):
        aerozole = {}  # bez aerozoli ocena nieba nadal ma sens
    try:
        d = json.loads(glowne)
        if d["hourly_units"]["wind_speed_10m"] != "m/s":
            raise BladZrodla("Open-Meteo: wiatr nie w m/s")
        teraz = d["current"]
        godziny = []
        for i, czas in enumerate(d["hourly"]["time"]):
            punkt = {"czas_utc": czas + ":00Z"}
            for zrodlo, nazwa in POLA.items():
                punkt[nazwa] = d["hourly"][zrodlo][i]
            if aerozole.get(czas) is not None:
                punkt["aod"] = round(float(aerozole[czas]), 2)
            godziny.append({k: v for k, v in punkt.items() if v is not None})
        temp = liczba(teraz["temperature_2m"])
        if temp is None:
            raise BladZrodla("Open-Meteo: brak temperatury")
        wynik = {"temp": temp, "ikona": ikona(teraz["weather_code"], teraz.get("is_day", 1))}
        # Chmury i opad bieżącej godziny: ekran świąteczny rysuje według nich niebo.
        godzina = str(teraz.get("time", ""))[:13]
        for punkt in godziny:
            if godzina and punkt["czas_utc"].startswith(godzina):
                wynik.update({k: punkt[k] for k in ("chm_n", "chm_s", "chm_w", "opad") if k in punkt})
        return {"teraz": wynik, "godziny": godziny}
    except (ValueError, KeyError, TypeError, IndexError) as e:
        raise BladZrodla("Open-Meteo: zła odpowiedź") from e


def suma_kontrolna_ok(linia):
    suma = sum(int(c) if c.isdigit() else 1 if c == "-" else 0 for c in linia[:68])
    return len(linia) == 69 and linia[68].isdigit() and suma % 10 == int(linia[68])


def tle_iss(siec):
    """Dwie linie TLE stacji ISS."""
    tekst = siec.tekst("https://celestrak.org/NORAD/elements/gp.php", {"CATNR": 25544, "FORMAT": "TLE"})
    linie = [l.rstrip() for l in tekst.splitlines() if l.startswith(("1 25544", "2 25544"))]
    if len(linie) != 2 or not all(suma_kontrolna_ok(l) for l in linie):
        raise BladZrodla("CelesTrak: zła odpowiedź")
    return linie


def tle_iss_zapas(siec):
    """Te same elementy orbity z wheretheiss.at (CelesTrak nie odpowiada serwerom GitHuba)."""
    tekst = siec.tekst("https://api.wheretheiss.at/v1/satellites/25544/tles")
    try:
        d = json.loads(tekst)
        linie = [d["line1"].rstrip(), d["line2"].rstrip()]
    except (ValueError, KeyError, TypeError, AttributeError) as e:
        raise BladZrodla("wheretheiss.at: zła odpowiedź") from e
    if not (linie[0].startswith("1 25544") and linie[1].startswith("2 25544")
            and all(suma_kontrolna_ok(l) for l in linie)):
        raise BladZrodla("wheretheiss.at: zła orbita")
    return linie


def voyager(siec, teraz):
    """Odległość Voyagera 1 od środka Ziemi i prędkość radialna z JPL Horizons, dla pełnej godziny."""
    od = teraz.replace(minute=0, second=0, microsecond=0)
    zapis = lambda t: "'" + t.strftime("%Y-%m-%d %H:%M") + "'"
    tekst = siec.tekst("https://ssd.jpl.nasa.gov/api/horizons.api", {
        "format": "text", "COMMAND": "'-31'", "OBJ_DATA": "'NO'", "MAKE_EPHEM": "'YES'", "EPHEM_TYPE": "'OBSERVER'",
        "CENTER": "'500@399'", "START_TIME": zapis(od), "STOP_TIME": zapis(od + timedelta(hours=1)),
        "STEP_SIZE": "'1h'", "QUANTITIES": "'20'", "RANGE_UNITS": "'KM'", "CSV_FORMAT": "'YES'"})
    blok = re.search(r"\$\$SOE\s*\n(.*?)\n", tekst)
    pola = [p.strip() for p in blok.group(1).split(",")] if blok else []
    if len(pola) < 5 or liczba(pola[3]) is None or liczba(pola[4]) is None:
        raise BladZrodla("Horizons: zła odpowiedź")
    czas = datetime.strptime(pola[0], "%Y-%b-%d %H:%M").replace(tzinfo=timezone.utc)
    return {"czas_utc": czas.strftime("%Y-%m-%dT%H:%M:%SZ"), "km": round(liczba(pola[3])),
            "kms": round(liczba(pola[4]), 4)}
