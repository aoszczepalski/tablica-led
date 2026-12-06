"""Zmyslony swiat do testow heat map i do publicznego przykladu: sklad, odpowiedzi Yahoo, CoinGecko i archiwum GPW.

Wszystkie spolki, kursy i kapitalizacje sa wymyslone (skroty S01.., W01.., E01.. nie istnieja). Nic z prawdziwych notowan.
Przyklad: python -m pipeline.testy.swiat_heat PLIK.json  (zapisuje plik i obok sklad_zmyslony.json; w repo: pipeline/testy/heatmapy/)
"""
import json
import math
import sys
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

from pipeline import heatmapy
from pipeline.siec import BladZrodla

TERAZ = datetime(2026, 12, 4, 22, 40, tzinfo=timezone.utc)  # piatek po sesji USA (23:40 w Warszawie)
PREFIKS = {"sp500": ("S", "", "XNYS"), "wig": ("W", ".WA", "XWAR"), "stoxx": ("E", ".DE", "XETR")}
CZAS_KURSU = {"": "21:00", ".WA": "16:00", ".DE": "16:25"}  # UTC, zamkniecie sesji


def zmiana_zmyslona(i, plansza):
    """Rozklad od -9 do +9 procent, deterministyczny (bez generatora losowego)."""
    return round(9.5 * math.sin(i * 2.399 + plansza * 1.7) * (0.35 + 0.65 * abs(math.sin(i * 0.77 + plansza))), 2)


def zmyslony_sklad(ile=(60, 30, 40)):
    sklad = {"sp500": {}, "wig": {}, "stoxx": {}}
    for n, (klucz, (p, sufiks, gielda)) in zip(ile, PREFIKS.items()):
        poz = []
        for i in range(n):
            alias = f"{p}{i + 1:02d}"
            kap = round(3000 / (i + 1) ** 1.15 + 5, 2)
            wpis = [alias, alias + sufiks, kap, 100.0]
            if klucz == "wig":
                wpis.append(f"XX{i:010d}" if i % 2 == 0 else "")
            poz.append(wpis)
        sklad[klucz] = {"gielda": gielda, "waluta": "XXX", "limit": n, "kafelki": n, "poz": poz}
    sklad["sp500"]["dom"] = {"nazwa": "TOP3", "aliasy": ["S01", "S02", "S03"]}
    sklad["wig"]["dom"] = {"nazwa": "TOP5", "aliasy": ["W01", "W02", "W03", "W04", "W05"]}
    sklad["stoxx"]["napisy"] = False  # plansza STOXX 600 bez podpisow (decyzja wlasciciela 6.12.2026)
    sklad["krypto"] = {"limit": 10, "pobierz": 14, "wyklucz": ["stabilna-moneta"]}
    return sklad


def ostatnie_sesje(teraz, ile=5):
    """Ostatnie dni robocze do daty `teraz` wlacznie (zmyslony kalendarz bez swiat)."""
    wynik, d = [], teraz.date()
    while len(wynik) < ile:
        if d.weekday() < 5:
            wynik.append(d)
        d -= timedelta(days=1)
    return sorted(wynik)


def odpowiedz_spark(symbole, teraz=TERAZ, dryf=0.0):
    """Zmyslona odpowiedz Yahoo spark (range=5d, interval=1d) w ksztalcie prawdziwej: slownik symbol -> swiece dzienne.
    Znacznik swiecy to poczatek sesji dnia (tu godzina z CZAS_KURSU), nie zamkniecie; chartPreviousClose i
    fulldayChangePercent celowo NIEZGODNE ze swiecami (jak w prawdziwych odpowiedziach: nie wolno ich uzywac)."""
    SESJE = ostatnie_sesje(teraz)
    wynik = {}
    for symbol in symbole:
        plansza = 1 if symbol.endswith(".WA") else 2 if symbol.endswith(".DE") else 0
        i = int("".join(c for c in symbol.split(".")[0] if c.isdigit()) or 1) - 1
        sufiks = "." + symbol.split(".")[1] if "." in symbol else ""
        skala = 1 + 0.4 * math.sin(i * 1.3 + dryf)  # poziom kursu dryfuje, wiec zywe kapitalizacje zmieniaja kolejnosc
        ostatni = 100.0 * skala * (1 + zmiana_zmyslona(i, plansza) / 100)
        godz, minuta = (int(x) for x in CZAS_KURSU[sufiks].split(":"))
        znaczniki = [int(datetime(d.year, d.month, d.day, godz, minuta, tzinfo=timezone.utc).timestamp()) for d in SESJE]
        zamkniecia = [98.0 * skala, 99.0 * skala, 101.0 * skala, 100.0 * skala, ostatni]
        wynik[symbol] = {"timestamp": znaczniki, "close": zamkniecia, "symbol": symbol, "previousClose": None,
                         "chartPreviousClose": 90.0 * skala, "fulldayChangePercent": 9.99, "fulldayChange": 9.99,
                         "fulldayPrice": ostatni, "start": None, "end": None, "dataGranularity": 300}
    return json.dumps(wynik)


def odpowiedz_krypto():
    lista = [{"id": "stabilna-moneta", "symbol": "stb", "market_cap": 9e10, "price_change_percentage_24h": 0.01,
              "last_updated": "2026-12-04T22:39:10.000Z"}]
    for i in range(13):
        lista.append({"id": f"moneta{i}", "symbol": f"k{i + 1:02d}", "market_cap": 5e11 / (i + 1) ** 1.3 + 1e9,
                      "price_change_percentage_24h": zmiana_zmyslona(i, 3),
                      "last_updated": f"2026-12-04T22:{30 + i:02d}:00.000Z"})
    lista[1]["id"] = "bitcoin"
    return json.dumps(sorted(lista, key=lambda c: -c["market_cap"]))


class Swiat:
    """Udaje Siec: Yahoo, CoinGecko. `awarie`: fragmenty adresow, ktore rzucaja BladZrodla (np. 429 z wstrzymaniem)."""

    def __init__(self, awarie=(), wstrzymaj_h=None, teraz=TERAZ, dryf=0.0, awaria_paczki=None, kod_odmowy=429):
        self.awarie, self.wstrzymaj_h, self.zapytania, self.paczki = tuple(awarie), wstrzymaj_h, [], []
        self.teraz, self.dryf, self.awaria_paczki, self.kod_odmowy = teraz, dryf, awaria_paczki, kod_odmowy

    def tekst(self, url, params=None, naglowki=None):
        self.zapytania.append(url)
        if any(a in url for a in self.awarie):
            raise BladZrodla(f"HTTP {self.kod_odmowy}: " + url.split("?")[0], self.wstrzymaj_h)
        if url.startswith(heatmapy.SPARK):
            symbole = params["symbols"].split(",")
            assert len(symbole) <= heatmapy.PACZKA_SPARK
            self.paczki.append(symbole)
            if self.awaria_paczki and self.awaria_paczki(symbole):
                raise BladZrodla(f"HTTP {self.kod_odmowy}: " + url, self.wstrzymaj_h)
            return odpowiedz_spark(symbole, self.teraz, self.dryf)
        if url.endswith("coins/markets"):
            return odpowiedz_krypto()
        if url.endswith("global"):
            return json.dumps({"data": {"market_cap_percentage": {"btc": 57.4}}})
        raise BladZrodla("brak udawanej odpowiedzi: " + url)

    def archiwum(self, dzien):
        wiersze = []
        for i in range(30):
            if i % 2 == 0:
                zm = zmiana_zmyslona(i, 1)
                wiersze.append({"nazwa": f"SPOLKA{i}", "isin": f"XX{i:010d}", "zamkniecie": 100 * (1 + zm / 100), "zmiana": zm,
                                "wolumen": 1000.0, "obrot": 1e5})
        return {"data": dzien, "wiersze": wiersze, "ma_aktywnosc": True, "ma_zmiane": True}


M7_PUSTY = "data_aktualizacji: 2026-12-04\nakcje_mln:\n  NVDA: 1\nstan_na:\n  NVDA: 2026-11-01\n"


def uruchom_zmyslony(katalog, swiat=None, teraz=TERAZ, sklad=None):
    from unittest import mock
    swiat = swiat or Swiat(teraz=teraz)
    katalog = Path(katalog)
    if not (katalog / heatmapy.NAZWA_SKLADU).exists() and sklad is None:
        katalog.mkdir(parents=True, exist_ok=True)
        (katalog / heatmapy.NAZWA_SKLADU).write_text(json.dumps(zmyslony_sklad()), encoding="utf-8")
    with mock.patch.object(heatmapy, "pobierz_archiwum", lambda siec, d: siec.archiwum(d)):
        return heatmapy.uruchom(swiat, teraz, katalog, odstep_s=0.0, sklad=sklad, m7_tekst=M7_PUSTY)


if __name__ == "__main__":
    import tempfile
    cel = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as t:
        kod, doc, uwagi, dziennik = uruchom_zmyslony(Path(t))
    doc = dict(doc, mock=True, zrodlo="PRZYKLAD: dane zmyslone (pipeline/testy/swiat_heat.py), nie notowania")
    cel.write_text(json.dumps(doc, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
    with tempfile.TemporaryDirectory() as t:  # plik rozmiaru produkcyjnego (7-8 KB) do testu pamieci rdzenia
        duzy = zmyslony_sklad(ile=(170, 80, 131))
        duzy["krypto"]["limit"] = 14
        kod2, doc2, _, _ = uruchom_zmyslony(Path(t), sklad=duzy)
    cel.with_name("pelny_zmyslony.json").write_text(
        json.dumps(dict(doc2, mock=True), ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
    sklad = cel.with_name("sklad_zmyslony.json")
    sklad.write_text(json.dumps(zmyslony_sklad(), ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
    print(cel, cel.stat().st_size, "B", kod, uwagi, sklad)
