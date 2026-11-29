"""Skraca długie odpowiedzi przed zapisaniem ich jako nagrania testowe. Zachowuje to, od czego zależy
wynik: najnowsze wiersze i wiersz z najwyższą wartością."""
import csv
import io
import json
import re

OGON = 90


def _linie(tekst, kolumna_wartosci, separator=","):
    linie = tekst.replace("\r", "").strip().split("\n")
    if len(linie) <= OGON + 2:
        return tekst
    naglowek, wiersze = linie[0], linie[1:]

    def wartosc(w):
        try:
            return float(w.split(separator)[kolumna_wartosci])
        except (ValueError, IndexError):
            return float("-inf")

    najwyzszy = max(wiersze, key=wartosc)
    zostaja = wiersze[-OGON:]
    if najwyzszy not in zostaja:
        zostaja = [najwyzszy] + zostaja
    return "\n".join([naglowek] + zostaja) + "\n"


def _kolumny(tekst, potrzebne):
    """CSV z samymi potrzebnymi kolumnami (BIS i EBC dodają długie opisy do każdego wiersza)."""
    wiersze = list(csv.DictReader(io.StringIO(tekst.replace("\r", ""))))
    jest = [k for k in potrzebne if wiersze and k in wiersze[0]]
    if not jest:
        return tekst
    wynik = io.StringIO()
    pisarz = csv.DictWriter(wynik, jest, extrasaction="ignore", lineterminator="\n")
    pisarz.writeheader()
    pisarz.writerows(wiersze)
    return wynik.getvalue()


def przytnij(adres, tekst):
    if "stats.bis.org" in adres or "data-api.ecb.europa.eu" in adres:
        return _kolumny(tekst, ["REF_AREA", "TIME_PERIOD", "OBS_VALUE"])
    if "fredgraph.csv" in adres:
        return _linie(tekst, 1)
    if "jgbcme_all" in adres:
        linie = tekst.replace("\r", "").split("\n")
        poczatek = [l for l in linie[:3] if l.startswith(("Interest", "Date"))]
        return "\n".join(poczatek + [l for l in linie if l[:4].isdigit()][-OGON:]) + "\n"
    if "finance.yahoo.com" in adres and "period1" in adres:
        d = json.loads(tekst)
        wynik = d["chart"]["result"][0]
        zamkniecia = wynik["indicators"]["quote"][0]["close"]
        najwyzszy = max(range(len(zamkniecia)), key=lambda i: zamkniecia[i] or 0)
        wybrane = sorted({najwyzszy, *range(max(0, len(zamkniecia) - 20), len(zamkniecia))})
        maly = {"meta": {k: wynik["meta"].get(k) for k in ("gmtoffset", "regularMarketPrice", "regularMarketTime",
                                                          "regularMarketChangePercent")},
                "timestamp": [wynik["timestamp"][i] for i in wybrane],
                "indicators": {"quote": [{"close": [zamkniecia[i] for i in wybrane]}]}}
        return json.dumps({"chart": {"result": [maly]}}, separators=(",", ":"))
    if "bde.es" in adres:
        linie = tekst.replace("\r", "").strip("\n").split("\n")
        dni = [l for l in linie if re.match(r'"\d\d [A-Z]{3} \d{4}"', l)]
        return "\n".join([linie[0]] + dni[-OGON:]) + "\n"
    if "si3.bcentral.cl" in adres:
        naglowek = re.search(r"<thead.*?</thead>", tekst, re.S).group(0)
        wiersz = re.search(r'data-serie="F022\.BCLP\.TIS\.AN10\.NO\.Z\.D".*?</tr>', tekst, re.S).group(0)
        dni = re.findall(r"<th[^>]*>\s*\d\d\.\w{3}\.\d{4}\s*</th>", naglowek)[-40:]
        komorki = re.findall(r'<td class="ar col[^"]*">.*?</td>', wiersz, re.S)[-40:]
        return ("<table><thead><tr>" + "".join(dni) + '</tr></thead><tr><input data-serie="F022.BCLP.TIS.AN10.NO.Z.D">'
                + "".join(komorki) + "</tr></table>\n")
    if "rba.gov.au" in adres:
        linie = tekst.replace("\r", "").strip("\n").split("\n")
        dni = [l for l in linie if re.match(r"\d\d-\w{3}-\d{4},", l)]
        return "\n".join([l for l in linie if l.startswith("Title,")] + dni[-OGON:]) + "\n"
    if "gpwbenchmark.pl" in adres:
        d = json.loads(tekst.strip())
        dane = d[0]["data"]
        if len(dane) > OGON:
            najwyzszy = max(dane, key=lambda p: p["c"])
            d[0]["data"] = ([najwyzszy] if najwyzszy not in dane[-OGON:] else []) + dane[-OGON:]
        return json.dumps(d, separators=(",", ":"))
    if "bondspot.pl" in adres:
        start = tekst.find("Fixing obligacji")
        koniec = tekst.find("</html>", start)
        # Sama część strony z tabelą fixingu, bez menu i skryptów.
        srodek = tekst.rfind("BondSpot SA - FIXING")
        if srodek > 0:
            return "<p>Fixing obligacji</p>\n" + tekst[srodek:srodek + 16000]
        return tekst[max(0, start - 200): koniec if koniec > 0 else start + 8000]
    return tekst
