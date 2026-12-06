"""Kalendarz: lista zdarzen z YAML (mock/kalendarz_2026-12.yaml) na kalendarz.json dla tablicy (docs/03_dane.md, docs/15).

    python -m pipeline.kalendarz mock/kalendarz_2026-12.yaml -o mock/kalendarz.json \
        --wartosci tools/podglad/kalendarz_przyklad_wartosci.json --teraz 2026-12-05T10:00:00Z --mock

Czasy w JSON sa w UTC. Godzine lokalna zrodla (pole `godzina` i `strefa`) zamienia biblioteka zoneinfo, wiec
przesuniecie czasu (DST) liczy baza stref, nie stala roznica: w tygodniach, gdy USA maja juz czas letni, a Europa
jeszcze zimowy, roznica wzgledem Warszawy to 5 h zamiast 6 h. Dzien zdarzenia ("dzien") to data w Warszawie.

Czytnik YAML jest wlasny i celowo waski (PyYAML nie ma w pipeline/requirements.txt; jedno zrodlo prawdy to plik
w repo o stalym ksztalcie): komentarze calych linii, `klucz: wartosc` na gorze i lista `zdarzenia:` z pozycjami
`- {klucz: wartosc, ...}` w jednej linii. Wartosc to null, true, false, liczba, tekst w cudzyslowach ("..." z \\" i \\\\
albo '...') albo tekst bez cudzyslowow do przecinka lub klamry (np. data 2026-12-04). Wszystko inne to blad z numerem linii.
"""
import argparse
import json
import re
import sys
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

WARSZAWA = ZoneInfo("Europe/Warsaw")

# Etykiety w widoku miesiaca: tylko z listy zaakceptowanej przez wlasciciela (docs/15, runda 4).
ETYKIETY_MIESIACA = ("CPI", "PKB", "FED", "NFP", "EBC", "BOE", "BOJ", "BOK", "RPP", "PCE", "PPI", "HCP", "RET", "W20", "WYG")
# Etykieta zdarzenia (pole `etykieta` w YAML) na etykiete miesiaca. Inne etykiety nie maja miejsca w widoku
# miesiaca, chyba ze YAML poda `etykieta_miesiac` z listy.
MIESIAC_Z_ETYKIETY = {
    "NFP": "NFP", "CPI": "CPI", "CPI M/M": "CPI", "CPI FLASH": "CPI", "PKB": "PKB", "FOMC": "FED", "EBC": "EBC",
    "BOE": "BOE", "BOJ": "BOJ", "BOK": "BOK", "RPP": "RPP", "PCE": "PCE", "PPI": "PPI", "HICP": "HCP",
    "HICP FLASH": "HCP", "SPRZ.DET": "RET", "REW.WIG20": "W20", "WYGASANIE": "WYG",
}
GODZINA_STATUS = ("potwierdzona", "zwyczajowa", "brak")
RODZAJE = ("dane", "bank", "gielda", "sesja", "spolka")
# Pola dozwolone w pozycji YAML (nieznane pole to blad: literowka nie moze po cichu znikac).
POLA = {
    "id", "data", "godzina", "strefa", "godzina_status", "waznosc", "kraj", "etykieta", "rodzaj", "zrodlo", "status", "uwaga",
    "pop", "opis", "godzina_tekst", "gwiazdka", "etykieta_tydzien", "etykieta_miesiac",
    # Pola automatu (pipeline/kalendarz_auto.py): zrodlo wartosci POP i WYN, zrodlo terminu (iCal), data orientacyjna
    # pozycji bez daty (do przypomnienia "do uzupelnienia na najblizsze 30 dni").
    "wartosc", "termin", "oczekiwana",
}
WYMAGANE = {"id", "data", "godzina", "strefa", "godzina_status", "waznosc", "kraj", "etykieta", "rodzaj"}
MAX_BEZ_DATY = 12


class BladYaml(ValueError):
    pass


# ---------- czytnik YAML (podzbior) ----------

def _wartosc(tekst, i, nr):
    """Czyta jedna wartosc od pozycji i. Zwraca (wartosc, nowa pozycja)."""
    n = len(tekst)
    while i < n and tekst[i] == " ":
        i += 1
    if i >= n:
        raise BladYaml(f"linia {nr}: brak wartosci")
    if tekst[i] == '"':
        j, out = i + 1, []
        while j < n and tekst[j] != '"':
            if tekst[j] == "\\":
                j += 1
                if j >= n or tekst[j] not in '"\\':
                    raise BladYaml(f"linia {nr}: dozwolone tylko \\\" i \\\\ w tekscie w cudzyslowach")
            out.append(tekst[j])
            j += 1
        if j >= n:
            raise BladYaml(f"linia {nr}: brak zamykajacego cudzyslowu")
        return "".join(out), j + 1
    if tekst[i] == "'":
        j, out = i + 1, []
        while j < n:
            if tekst[j] == "'":
                if j + 1 < n and tekst[j + 1] == "'":
                    out.append("'")
                    j += 2
                    continue
                break
            out.append(tekst[j])
            j += 1
        if j >= n:
            raise BladYaml(f"linia {nr}: brak zamykajacego apostrofu")
        return "".join(out), j + 1
    j = i
    while j < n and tekst[j] not in ",}":
        if tekst[j] in "{[]\"'#&*!|>%@`":
            raise BladYaml(f"linia {nr}: niedozwolony znak {tekst[j]!r} w wartosci bez cudzyslowow (uzyj cudzyslowow)")
        j += 1
    surowa = tekst[i:j].strip()
    if surowa == "":
        raise BladYaml(f"linia {nr}: pusta wartosc")
    if surowa in ("null", "~"):
        return None, j
    if surowa == "true":
        return True, j
    if surowa == "false":
        return False, j
    if re.fullmatch(r"-?\d+", surowa):
        return int(surowa), j
    if re.fullmatch(r"-?\d+\.\d+", surowa):
        return float(surowa), j
    if ": " in surowa:
        raise BladYaml(f"linia {nr}: dwukropek w wartosci bez cudzyslowow")
    return surowa, j


def _mapa(tekst, nr):
    """Mapa w jednej linii: {klucz: wartosc, klucz: wartosc}."""
    tekst = tekst.strip()
    if not (tekst.startswith("{") and tekst.endswith("}")):
        raise BladYaml(f"linia {nr}: oczekiwano {{...}} w jednej linii")
    i, n, wynik = 1, len(tekst) - 1, {}
    while True:
        while i < n and tekst[i] == " ":
            i += 1
        if i >= n:
            break
        m = re.compile(r"[A-Za-z_][A-Za-z0-9_]*").match(tekst, i)
        if not m:
            raise BladYaml(f"linia {nr}: oczekiwano klucza")
        klucz = m.group(0)
        i = m.end()
        if tekst[i:i + 1] != ":":
            raise BladYaml(f"linia {nr}: po kluczu {klucz!r} brak dwukropka")
        if klucz in wynik:
            raise BladYaml(f"linia {nr}: powtorzony klucz {klucz!r}")
        wynik[klucz], i = _wartosc(tekst[:n], i + 1, nr)
        while i < n and tekst[i] == " ":
            i += 1
        if i < n:
            if tekst[i] != ",":
                raise BladYaml(f"linia {nr}: po wartosci klucza {klucz!r} oczekiwano przecinka")
            i += 1
    return wynik


def czytaj_yaml(tekst):
    """Zwraca {"wersja": 1, "zdarzenia": [...]} (klucze gorne dowolne skalarne, jedna lista zdarzenia)."""
    wynik, lista = {}, None
    for nr, linia in enumerate(tekst.splitlines(), 1):
        goly = linia.strip()
        if not goly or goly.startswith("#"):
            continue
        if linia.startswith("  - "):
            if lista is None:
                raise BladYaml(f"linia {nr}: pozycja listy poza kluczem z lista")
            lista.append(_mapa(linia[4:], nr))
            continue
        if linia[0] == " ":
            raise BladYaml(f"linia {nr}: nieobslugiwane wciecie (pozycje maja zaczynac sie od dwoch spacji i myslnika)")
        m = re.fullmatch(r"([A-Za-z_][A-Za-z0-9_]*):\s*(.*)", linia)
        if not m:
            raise BladYaml(f"linia {nr}: oczekiwano 'klucz: wartosc'")
        klucz, reszta = m.groups()
        if klucz in wynik:
            raise BladYaml(f"linia {nr}: powtorzony klucz {klucz!r}")
        if reszta == "":
            lista = wynik[klucz] = []
        else:
            lista = None
            wynik[klucz], koniec = _wartosc(reszta, 0, nr)
            if reszta[koniec:].strip():
                raise BladYaml(f"linia {nr}: nadmiarowy tekst po wartosci")
    return wynik


# ---------- zamiana na kalendarz.json ----------

def _czas_utc(dzien, godzina, strefa):
    """Data (YYYY-MM-DD) i godzina (HH:MM) lokalne w strefie zoneinfo na datetime UTC."""
    d = date.fromisoformat(str(dzien))
    h, m = map(int, str(godzina).split(":"))
    lokalny = datetime(d.year, d.month, d.day, h, m, tzinfo=ZoneInfo(strefa))
    return lokalny.astimezone(timezone.utc)


def _iso(dt):
    return dt.astimezone(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def _sprawdz_pozycje(p):
    brak = WYMAGANE - set(p)
    if brak:
        raise BladYaml(f"pozycja {p.get('id', '?')}: brak pol {sorted(brak)}")
    obce = set(p) - POLA
    if obce:
        raise BladYaml(f"pozycja {p['id']}: nieznane pola {sorted(obce)}")
    if p["godzina_status"] not in GODZINA_STATUS:
        raise BladYaml(f"pozycja {p['id']}: godzina_status musi byc jednym z {GODZINA_STATUS}")
    if p["rodzaj"] not in RODZAJE:
        raise BladYaml(f"pozycja {p['id']}: rodzaj musi byc jednym z {RODZAJE}")
    if p["waznosc"] not in (0, 1, 2, 3):
        raise BladYaml(f"pozycja {p['id']}: waznosc 0-3")
    if p["godzina"] is not None and not re.fullmatch(r"([01]\d|2[0-3]):[0-5]\d", str(p["godzina"])):
        raise BladYaml(f"pozycja {p['id']}: godzina w formie GG:MM albo null")
    ZoneInfo(p["strefa"])  # nieznana strefa to blad
    if p["data"] is not None:
        date.fromisoformat(str(p["data"]))
    if p.get("oczekiwana") is not None:
        date.fromisoformat(str(p["oczekiwana"]))


def czas_utc_pozycji(p):
    """Chwila publikacji pozycji YAML (UTC) albo None, gdy brak daty albo godziny."""
    if p.get("data") is None or p.get("godzina") is None:
        return None
    return _czas_utc(p["data"], p["godzina"], p["strefa"])


def wartosc_dla(wartosci, pozycja, dzien_warszawa):
    """Wartosci POP i WYN: klucz to id pozycji albo "<dzien miesiaca>_<kraj>_<etykieta>" (jak w kalendarz_przyklad_wartosci.json)."""
    for klucz in (pozycja["id"], f"{dzien_warszawa.day}_{pozycja['kraj']}_{pozycja['etykieta']}"):
        if klucz in wartosci and isinstance(wartosci[klucz], dict):
            return wartosci[klucz]
    return {}


def zbuduj(yaml_dane, wartosci=None, teraz=None, mock=False, uwaga=None):
    """Sklada slownik kalendarz.json (wersja 1). Zdarzenia zostaja w kolejnosci z YAML (rdzen sortuje w obrebie dnia)."""
    if yaml_dane.get("wersja") != 1:
        raise BladYaml("wersja YAML musi byc 1")
    wartosci = wartosci or {}
    teraz = teraz or datetime.now(timezone.utc)
    zdarzenia, sesje, bez_daty, ids = [], [], [], set()
    for p in yaml_dane.get("zdarzenia", []):
        _sprawdz_pozycje(p)
        if p["id"] in ids:
            raise BladYaml(f"powtorzone id {p['id']}")
        ids.add(p["id"])
        if p["data"] is None:
            bez_daty.append([p["kraj"], p["etykieta"]])
            continue
        if p["godzina"] is not None:
            utc = _czas_utc(p["data"], p["godzina"], p["strefa"])
            dzien = utc.astimezone(WARSZAWA).date()
        else:
            utc = None
            dzien = date.fromisoformat(str(p["data"]))
        if p["rodzaj"] == "sesja":
            gielda = p["etykieta"].split(" ")[0]
            s = {"dzien": dzien.isoformat(), "gielda": gielda, "stan": "skrocona" if utc else "zamknieta"}
            if utc:
                s["zamkniecie_utc"] = _iso(utc)
            sesje.append(s)
            continue
        z = {"id": p["id"], "kraj": p["kraj"], "etykieta": p["etykieta"]}
        tydzien = p.get("etykieta_tydzien") or p["etykieta"].split(" ")[0][:5]
        miesiac = p.get("etykieta_miesiac") or MIESIAC_Z_ETYKIETY.get(p["etykieta"], "")
        if miesiac and miesiac not in ETYKIETY_MIESIACA:
            raise BladYaml(f"pozycja {p['id']}: etykieta miesiaca {miesiac!r} spoza listy {ETYKIETY_MIESIACA}")
        z["tydzien"], z["miesiac"] = tydzien, miesiac
        z["waznosc"], z["rodzaj"], z["dzien"] = p["waznosc"], p["rodzaj"], dzien.isoformat()
        if utc:
            z["utc"] = _iso(utc)
        z["godzina_status"] = p["godzina_status"]
        w = wartosc_dla(wartosci, p, dzien)
        pop = w.get("pop", p.get("pop"))
        if pop:
            z["pop"] = str(pop)
        if w.get("wyn"):
            z["wyn"] = str(w["wyn"])
        for pole in ("opis", "godzina_tekst"):
            if p.get(pole):
                z[pole] = p[pole]
        if p.get("gwiazdka"):
            z["gwiazdka"] = 1
        if p["rodzaj"] == "bank" and utc and not p.get("wartosc") and not mock:
            z["bez_zrodla"] = 1  # bank z godziną, ale bez zrodla WYN (np. konferencja NBP): Diagnostyka pilota nie ostrzega
        zdarzenia.append(z)
    wynik = {"wersja": 1, "wygenerowano_utc": _iso(teraz)}
    if mock:
        wynik["mock"] = True
        wynik["uwaga"] = uwaga or "MOCK: wartosci POP i WYN wymyslone, daty i godziny z mock/kalendarz_2026-12.yaml"
    wynik["zdarzenia"], wynik["sesje"] = zdarzenia, sesje
    wynik["bez_daty"] = bez_daty[:MAX_BEZ_DATY]
    return wynik


def na_tekst(dane):
    return json.dumps(dane, ensure_ascii=False, separators=(",", ":")) + "\n"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("yaml")
    ap.add_argument("-o", "--wyjscie", required=True)
    ap.add_argument("--wartosci", help="JSON z wartosciami POP i WYN (klucz: id albo dzien_kraj_etykieta)")
    ap.add_argument("--teraz", help="znacznik wygenerowano_utc (domyslnie biezacy czas)")
    ap.add_argument("--mock", action="store_true", help="oznacz plik jako mock (wartosci przykladowe)")
    ap.add_argument("--pomin", default="", help="id pozycji do pominiecia, po przecinku (np. do wzorcow golden)")
    args = ap.parse_args(argv)
    dane = czytaj_yaml(Path(args.yaml).read_text(encoding="utf-8"))
    pomin = {x for x in args.pomin.split(",") if x}
    if pomin:
        dane["zdarzenia"] = [p for p in dane["zdarzenia"] if p.get("id") not in pomin]
    wartosci = json.loads(Path(args.wartosci).read_text(encoding="utf-8")) if args.wartosci else None
    teraz = datetime.fromisoformat(args.teraz.replace("Z", "+00:00")) if args.teraz else None
    wynik = zbuduj(dane, wartosci, teraz, mock=args.mock)
    Path(args.wyjscie).write_text(na_tekst(wynik), encoding="utf-8", newline="\n")
    print(f"{args.wyjscie}: {len(wynik['zdarzenia'])} zdarzen, {len(wynik['sesje'])} sesji, {len(wynik['bez_daty'])} bez daty, "
          f"{len(na_tekst(wynik).encode('utf-8'))} B")
    return 0


if __name__ == "__main__":
    sys.exit(main())
