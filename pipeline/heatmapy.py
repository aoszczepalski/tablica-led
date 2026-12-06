"""Automat heat map: heatmapy.json (4 plansze: S&P 500, WIG, STOXX 600, krypto). Format: docs/13_heat_mapy.md.

    python -m pipeline.heatmapy --stan build/heatmapy --wyjscie build/heatmapy/heatmapy.json
    python -m pipeline.heatmapy --stan build/heatmapy --czy-potrzebne     (zapis do GITHUB_OUTPUT: potrzebne=true/false)
    python -m pipeline --heatmapy ...                                      (to samo przez glowny punkt wejscia)

Dwa rytmy w jednym przebiegu (workflow budzony co godzine, `--czy-potrzebne` mowi, czy cos jest do zrobienia):
  - akcje (S&P 500, WIG, STOXX 600): jedno pobranie na dobe po sesji USA (cykl od 22:30 czasu warszawskiego), ponowienia
    co 30 minut, najwyzej 8 prob na cykl; kursy z archiwum notowan GPW (WIG w calosci, po ISIN; Yahoo .WA tylko jako
    zapas) i z Yahoo spark v8 (S&P 500, STOXX 600: paczki do 20 symboli, odstep 1 s miedzy paczkami, bez crumb i cookie;
    wyniki w pamieci stanu; symbol gieldy bez sesji dzis, np. po swiecie lokalnym, nie jest pytany);
  - krypto: co godzine z CoinGecko /coins/markets i /global (publiczne API bez klucza).
Tylko odczyt publicznych stron, nazwa klienta z pipeline/siec.py. Odmowa (403, 429) albo timeout wstrzymuje zrodlo na 6 h
(1 h po timeoucie, N6), niczego nie obchodzimy i nie ponawiamy: plansza zostaje z poprzedniego pliku z jego data.

Sklad i kapitalizacje odniesienia (rozmiar kafelka) leza w heat_sklad.json w PRYWATNEJ pamieci (katalog stanu, galaz `heatmapy`
prywatnego repo; licencja zrodel kapitalizacji niejasna, nie ma go w publicznym repo). Zywa kapitalizacja = kap_ref * kurs /
kurs_ref, a dla MAG 7 liczba akcji z m7_akcje.yaml. Uklad kafelkow jest ZAMROZONY: liczony raz w tygodniu (przebieg po 22:30
w niedziele, czyli przed poniedzialkowa sesja) i po zmianie skladu, trzymany w stanie (prywatnie); w pliku sa tylko prostokaty.
Dzienniki przebiegow sa publiczne: raport i adnotacje bez kursow i zmian.
"""
import argparse
import hashlib
import json
import os
import sys
import time
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

from . import heat, swiezosc
from .siec import BladZrodla, Nagrywanie, Odtwarzanie, Siec
from .spolki import czytaj_m7, oczekiwana_sesja
from .spolki_zrodla import NiePublikowane, pobierz_archiwum

KORZEN = Path(__file__).resolve().parent
CZAS = "%Y-%m-%dT%H:%M:%SZ"
YAML_M7 = KORZEN / "dane_ref" / "m7_akcje.yaml"
NAZWA_SKLADU = "heat_sklad.json"
COINGECKO = "https://api.coingecko.com/api/v3/"
NAZWA_PLIKU = "heatmapy.json"
NAZWA_STANU = "heatmapy_stan.json"

# Kolejnosc plansz w pliku (rotacja na tablicy), nazwy jak na ekranie.
PLANSZE = (("sp500", "S&P500"), ("wig", "WIG"), ("stoxx", "STOXX600"), ("krypto", "KRYPTO"))
CYKL_GODZINA = "22:30"          # czas warszawski: po zamknieciu USA (22:00) plus opoznienie Yahoo
ODSTEP_YAHOO_S = 1.0            # grzecznosc: najwyzej 1 zapytanie na sekunde, sekwencyjnie (decyzja wlasciciela 6.12.2026)
PONOWIENIE_MIN = 30
MAX_PROB_NA_CYKL = 8
KRYPTO_CO_MIN = 55              # krypto odswiezane co godzine (z zapasem na opoznienie budzika)
KRYPTO_PONOWIENIE_MIN = 10      # po bledzie krypto pytamy najwczesniej za tyle
MIN_POKRYCIE = 0.8              # plansza, w ktorej wycenilismy mniej niz tyle pozycji, nie jest zapisywana
MAX_WIEK_POZYCJI_DNI = 4        # pozycja z kursem starszym od najnowszego na planszy o wiecej dni (wycofana, zawieszona)
KRYPTO_SZARA_PO_H = 2           # krypto bez sesji: szare po 2 h bez nowych danych, zolte po 24 h (decyzja wlasciciela)
KRYPTO_ZOLTA_PO_H = 24
LIMIT_ZMIANY_PROC = 60          # dzienna zmiana ponad to to blad danych (split) i pozycja wypada, jak w spolki.py
BUDZET_B = 8 * 1024
KURS_PAMIEC_DNI = 14            # tyle dni trzymamy w stanie ostatni kurs symbolu (swieta lokalne, patrz kursy_yahoo)
UKLAD_PRZESUNIECIE_MIN = 90     # przebieg o 22:30 w niedziele liczy sie jako poniedzialek (uklad na nowy tydzien)
LAG_MIN = {"XNYS": 15, "XWAR": 5, "XETR": 30}
STREFY = {"XNYS": "America/New_York", "XWAR": "Europe/Warsaw", "XETR": "Europe/Berlin"}
ZRODLO_PASKA = {"sp500": "yahoo_us", "wig": "gpw", "stoxx": "yahoo"}  # nazwy dla swiezosc.opoznienie_notowania
WARSZAWA = ZoneInfo("Europe/Warsaw")


class BladSkladu(RuntimeError):
    pass


def czytaj_sklad(katalog):
    """Sklad z prywatnej pamieci (katalog stanu). Brak pliku to blad: skladu nie ma w publicznym repo."""
    plik = Path(katalog) / NAZWA_SKLADU
    try:
        return json.loads(plik.read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        raise BladSkladu(f"brak albo uszkodzony {NAZWA_SKLADU} w pamieci prywatnej ({type(e).__name__})") from e


def t_utc(tekst):
    return datetime.strptime(tekst, CZAS).replace(tzinfo=timezone.utc)


# ---------- kontekst przebiegu: siec, czas, stan, wstrzymania ----------
class Kontekst:
    def __init__(self, siec, teraz, stan, odstep_s, uwagi):
        self.siec, self.teraz, self.stan, self.odstep_s, self.uwagi = siec, teraz, stan, odstep_s, uwagi
        self.ostatnie = 0.0

    def wstrzymane(self, zrodlo):
        do = self.stan["wstrzymaj"].get(zrodlo)
        return bool(do) and t_utc(do) > self.teraz

    def wstrzymaj(self, zrodlo, godziny, opis):
        self.stan["wstrzymaj"][zrodlo] = (self.teraz + timedelta(hours=godziny)).strftime(CZAS)
        self.uwagi.append(f"{opis}: zrodlo {zrodlo} wstrzymane na {godziny} h (bez ponawiania)")

    def odczekaj(self):
        if self.odstep_s:
            pauza = self.ostatnie + self.odstep_s - time.monotonic()
            if pauza > 0:
                time.sleep(pauza)
            self.ostatnie = time.monotonic()


# ---------- Yahoo spark v8 (paczki do 20 symboli, bez crumb i cookie) ----------
SPARK = "https://query1.finance.yahoo.com/v8/finance/spark"
PACZKA_SPARK = 20
LAG_DOMYSLNY_MIN = 30
# Sufiks symbolu Yahoo -> gielda z exchange_calendars (bez sufiksu: gielda planszy). F (Frankfurt) liczy sie jak XETR.
GIELDA_SUFIKSU = {"WA": "XWAR", "DE": "XETR", "F": "XETR", "L": "XLON", "PA": "XPAR", "SW": "XSWX", "MC": "XMAD", "ST": "XSTO",
                  "MI": "XMIL", "AS": "XAMS", "CO": "XCSE", "BR": "XBRU", "OL": "XOSL", "HE": "XHEL"}


def gielda_symbolu(symbol, domyslna):
    return GIELDA_SUFIKSU.get(symbol.rsplit(".", 1)[-1], domyslna) if "." in symbol else domyslna


def parsuj_spark(tekst, symbole):
    """{symbol: {"kurs", "poprzedni", "data" (sesja kursu), "czas" (UTC, znacznik ostatniej swiecy)}} z odpowiedzi spark
    (range=5d, interval=1d). Zmiana jak dla dawnego chart v8: ostatnia swieca dzienna wobec swiecy z poprzedniej sesji
    (close korygowany o splity, bez dywidend). NIE uzywamy chartPreviousClose (zamkniecie sprzed okna, nie z poprzedniej sesji)
    ani fulldayChangePercent (inna baza niz swiece, np. AAPL 4.12.2026: -0,55% przy -0,28% ze swiec i z chart).
    Symbol bez danych (brak w odpowiedzi, mniej niz 2 swiece) po prostu nie wchodzi do wyniku."""
    try:
        doc = json.loads(tekst)
    except ValueError as e:
        raise BladZrodla("Yahoo spark: odpowiedz nie jest JSON") from e
    if not isinstance(doc, dict):
        raise BladZrodla("Yahoo spark: zly ksztalt odpowiedzi")
    wynik = {}
    for sym in symbole:
        w = doc.get(sym)
        try:
            bary = [(datetime.fromtimestamp(t, timezone.utc).date(), int(t), float(c))
                    for t, c in zip(w["timestamp"], w["close"]) if c is not None and c > 0]
        except (KeyError, TypeError, ValueError, AttributeError):
            continue
        if len(bary) < 2:
            continue
        ostatnia = bary[-1]
        poprzednia = next((b for b in reversed(bary[:-1]) if b[0] < ostatnia[0]), None)
        if poprzednia is None:
            continue
        wynik[sym] = {"kurs": ostatnia[2], "poprzedni": poprzednia[2], "data": ostatnia[0],
                      "czas": datetime.fromtimestamp(ostatnia[1], timezone.utc)}
    return wynik


def pobierz_spark(siec, paczka):
    return parsuj_spark(siec.tekst(SPARK, {"symbols": ",".join(paczka), "range": "5d", "interval": "1d"}), paczka)


def _do_stanu(k, cykl_id):
    return {"k": k["kurs"], "p": k["poprzedni"], "d": k["data"].isoformat(), "c": k["czas"].strftime(CZAS), "cykl": cykl_id}


def _ze_stanu(w):
    return {"kurs": w["k"], "poprzedni": w["p"], "data": date.fromisoformat(w["d"]), "czas": t_utc(w["c"])}


class _Sesje:
    """Kalendarze gield symboli (jedno wyliczenie na gielde): ostatnia oczekiwana sesja i czas zamkniecia sesji."""

    def __init__(self, teraz):
        self.teraz, self.dni, self.oczekiwana = teraz, {}, {}

    def _dni(self, g):
        if g not in self.dni:
            self.dni[g] = swiezosc.dni_sesji(g, self.teraz.date())
        return self.dni[g]

    def oczekiwana_data(self, g):
        if g not in self.oczekiwana:
            w = oczekiwana_sesja(g, self.teraz, LAG_MIN.get(g, LAG_DOMYSLNY_MIN))
            self.oczekiwana[g] = w[0] if w else None
        return self.oczekiwana[g]

    def czas_kursu(self, g, dzien, znacznik):
        """Czas, z ktorego jest kurs sesji `dzien`: zamkniecie sesji wg kalendarza (spark daje tylko poczatek swiecy dziennej),
        a gdy sesja jeszcze trwa, znacznik swiecy."""
        for d, _, zamkniecie in self._dni(g):
            if d == dzien:
                return zamkniecie if zamkniecie <= self.teraz else znacznik
        return znacznik


def kursy_yahoo(ctx, symbole, nazwa, cykl_id, gielda):
    """{symbol: kurs}. Zrodlo: Yahoo spark, paczki do PACZKA_SPARK symboli, odstep ODSTEP_YAHOO_S miedzy paczkami.
    Bez zapytania zostaja symbole, ktorych kurs mamy juz z tego cyklu (ponowienie) albo z sesji nie starszej od ostatniej
    oczekiwanej sesji GIELDY SYMBOLU (swieto lokalne: kafel zostaje z ostatnim kursem i data). Odmowa serwera (401, 403, 429)
    i timeout wstrzymuja Yahoo (N6) i przerywaja pobieranie; pozycje bez kursu po prostu nie sa rysowane."""
    cache = ctx.stan["kursy"]
    sesje = _Sesje(ctx.teraz)
    wynik, do_pobrania, z_pamieci = {}, [], 0
    for s in symbole:
        w = cache.get(s)
        if w:
            oczek = sesje.oczekiwana_data(gielda_symbolu(s, gielda))
            if w["cykl"] == cykl_id or (oczek is not None and date.fromisoformat(w["d"]) >= oczek):
                wynik[s] = _ze_stanu(w)
                z_pamieci += w["cykl"] != cykl_id
                continue
        do_pobrania.append(s)
    bledy = []
    for n in range(0, len(do_pobrania), PACZKA_SPARK):
        paczka = do_pobrania[n:n + PACZKA_SPARK]
        if ctx.wstrzymane("yahoo"):
            bledy += do_pobrania[n:]
            ctx.uwagi.append(f"{nazwa}: Yahoo wstrzymane, pominieto {len(do_pobrania) - n} pozycji")
            break
        ctx.odczekaj()
        try:
            pobrane = pobierz_spark(ctx.siec, paczka)
        except BladZrodla as e:
            bledy += paczka
            godziny = e.wstrzymaj_h or (6 if "HTTP 401" in str(e) else None)
            if godziny:
                ctx.wstrzymaj("yahoo", godziny, nazwa)
            continue
        for s in paczka:
            k = pobrane.get(s)
            if k is None:
                bledy.append(s)
                continue
            g = gielda_symbolu(s, gielda)
            k["czas"] = sesje.czas_kursu(g, k["data"], k["czas"]).replace(microsecond=0)
            cache[s] = _do_stanu(k, cykl_id)
            wynik[s] = k
    if bledy:
        ctx.uwagi.append(f"{nazwa}: bez kursu {len(bledy)} z {len(symbole)} (" + " ".join(bledy[:6]) + ("..." if len(bledy) > 6 else "") + ")")
    if z_pamieci:
        ctx.uwagi.append(f"{nazwa}: {z_pamieci} pozycji bez zapytania (kurs z ostatniej sesji gieldy symbolu)")
    return wynik


# ---------- skladanie plansz akcji ----------
def pozycje_akcji(klucz, sklad, kursy, m7, teraz):
    """Lista {'nazwa','kap','zmiana','czas','data'} dla pozycji z kursem. kap w mld waluty planszy (zywa)."""
    wynik = []
    dom = sklad[klucz].get("dom") or {}
    for poz in sklad[klucz]["poz"]:
        alias, symbol, kap_ref, kurs_ref = poz[0], poz[1], poz[2], poz[3]
        k = kursy.get(alias)
        if k is None or kurs_ref <= 0:
            continue
        zmiana = (k["kurs"] / k["poprzedni"] - 1) * 100
        if abs(zmiana) > LIMIT_ZMIANY_PROC:
            continue
        kap = kap_ref * k["kurs"] / kurs_ref
        akcje = m7["akcje_mln"].get(alias) if klucz == "sp500" and alias in dom.get("aliasy", []) else None
        if akcje:
            kap = akcje * k["kurs"] / 1e3  # mln akcji x USD = mln USD, mld = / 1e3
        wynik.append({"nazwa": alias, "kap": kap, "zmiana": round(zmiana, 1), "czas": k["czas"], "data": k["data"]})
    return wynik


def odrzuc_stare(pozycje, uwagi, nazwa):
    """Wycofane i zawieszone spolki (kurs dawno temu) nie ciagna calej planszy do szarosci."""
    if not pozycje:
        return pozycje
    najnowsza = max(p["data"] for p in pozycje)
    swieze = [p for p in pozycje if (najnowsza - p["data"]).days <= MAX_WIEK_POZYCJI_DNI]
    if len(swieze) < len(pozycje):
        uwagi.append(f"{nazwa}: pominieto {len(pozycje) - len(swieze)} pozycji z kursem starszym o ponad {MAX_WIEK_POZYCJI_DNI} dni")
    return swieze


def dominacja(klucz, sklad, pozycje, kapy_poza):
    """"M7 32%" z udzialu grupy w kapitalizacji planszy (pozycje z ceny, reszta listy odniesienia z dnia stan_na)."""
    dom = sklad[klucz].get("dom")
    if not dom:
        return ""
    ma = {p["nazwa"]: p["kap"] for p in pozycje}
    grupa = sum(ma.get(a, 0.0) for a in dom["aliasy"])
    suma = sum(ma.values()) + kapy_poza
    return f"{dom['nazwa']} {round(grupa / suma * 100)}%" if suma > 0 and grupa > 0 else ""


def szara_zolta(klucz, gielda, dzien, teraz):
    """(szara_od_utc, zolta_od_utc) wg reguly paska: kurs o sesje w tyle od otwarcia nastepnej sesji (plus opoznienie
    zrodla i margines), o dwie sesje i wiecej od otwarcia drugiej nastepnej. None, gdy kalendarz nie siega."""
    dni = swiezosc.dni_sesji(gielda, teraz.date())
    i = swiezosc._indeks(dni, dzien)
    if i is None:
        return None, None
    z = lambda k: swiezosc._z_tolerancja(dni[i + k][1], ZRODLO_PASKA[klucz]) if i + k < len(dni) else None
    return z(1), z(2)


def jak_stan_sesji(gielda, teraz):
    """Najnowsza sesja gieldy, ktorej dane powinny juz byc (data) albo None."""
    wynik = oczekiwana_sesja(gielda, teraz, LAG_MIN[gielda])
    return wynik[0] if wynik else None


# ---------- zamrozony uklad kafelkow ----------
def tydzien_ukladu(teraz):
    """Klucz tygodnia ukladu: poniedzialek (data warszawska) tygodnia z przesunieciem 90 min, wiec przebieg po 22:30 w niedziele
    zaczyna nowy tydzien, czyli uklad zmienia sie raz w tygodniu przed poniedzialkowa sesja."""
    d = (teraz.astimezone(WARSZAWA) + timedelta(minutes=UKLAD_PRZESUNIECIE_MIN)).date()
    return (d - timedelta(days=d.weekday())).isoformat()


def klucz_skladu(aliasy):
    return hashlib.sha1(",".join(sorted(aliasy)).encode("utf-8")).hexdigest()[:12]


def uklad_zamrozony(stan, nazwa, pozycje, sklad_id, tydzien, max_pozycji):
    """Uklad kafelkow planszy: ten z pamieci, dopoki ten sam tydzien i ten sam sklad, a kazda pozycja z kursem ma w nim miejsce;
    inaczej liczony od nowa (heat.uloz) i zapamietany. Zwraca [{'nazwa','zmiana','x','y','w','h'}] dla pozycji z kursem."""
    zap = stan["uklad"].get(nazwa)
    po_nazwie = {p["nazwa"]: p for p in pozycje}
    if zap and zap["tydz"] == tydzien and zap["sklad"] == sklad_id:
        miejsca = {k[0]: k[1:] for k in zap["k"]}
        if all(a in miejsca for a in po_nazwie):
            return [{"nazwa": a, "zmiana": po_nazwie[a]["zmiana"], "x": x, "y": y, "w": w, "h": h}
                    for a, (x, y, w, h) in miejsca.items() if a in po_nazwie]
    uklad = heat.uloz(pozycje, max_pozycji=max_pozycji)
    stan["uklad"][nazwa] = {"tydz": tydzien, "sklad": sklad_id,
                            "k": [[t["nazwa"], t["x"], t["y"], t["w"], t["h"]] for t in uklad]}
    return uklad


def plansza_akcji(ctx, klucz, nazwa, sklad, m7, cykl_id, wig_arch=None):
    """Plansza S&P500, WIG albo STOXX600 (dict do pliku) albo None, gdy za malo cen."""
    cfg = sklad[klucz]
    gielda = cfg["gielda"]
    poz = cfg["poz"][:cfg["limit"]]
    kursy = {}
    if klucz == "wig" and wig_arch:
        kursy.update(wig_arch)
    reszta = [p for p in poz if p[0] not in kursy]
    pobrane = kursy_yahoo(ctx, [p[1] for p in reszta], nazwa, cykl_id, gielda)
    for p in reszta:
        if p[1] in pobrane:
            kursy[p[0]] = pobrane[p[1]]
    pelna = dict(cfg, poz=poz)
    pozycje = odrzuc_stare(pozycje_akcji(klucz, {klucz: pelna}, kursy, m7, ctx.teraz), ctx.uwagi, nazwa)
    if len(pozycje) < MIN_POKRYCIE * len(poz):
        ctx.uwagi.append(f"{nazwa}: wyceniono {len(pozycje)} z {len(poz)} pozycji, plansza nie jest zapisana")
        return None
    poza = sum(p[2] for p in cfg["poz"][cfg["limit"]:])
    kafelki = cfg.get("kafelki", 200)
    sklad_id = klucz_skladu([p[0] for p in poz[:kafelki]]) + str(kafelki)
    uklad = uklad_zamrozony(ctx.stan, nazwa, pozycje, sklad_id, tydzien_ukladu(ctx.teraz), kafelki)
    narysowane = {t["nazwa"] for t in uklad}
    rysowane = [p for p in pozycje if p["nazwa"] in narysowane]
    najstarszy = min(p["czas"] for p in rysowane)
    szara, zolta = szara_zolta(klucz, gielda, najstarszy.astimezone(ZoneInfo(STREFY[gielda])).date(), ctx.teraz)
    plansza = heat.plansza_z_ukladu(nazwa, dominacja(klucz, {klucz: cfg}, pozycje, poza), uklad, najstarszy.strftime(CZAS),
                                    szara, zolta, bez_napisu_maly=True, bez_napisow=not cfg.get("napisy", True))
    plansza["_sesja"] = max(p["data"] for p in pozycje).isoformat()
    return plansza


# ---------- WIG z archiwum notowan GPW ----------
def kursy_wig_archiwum(ctx, sklad):
    """{alias: kurs} z archiwum GPW dla pozycji z ISIN w skladzie (jedno zapytanie). Pusty slownik, gdy archiwum
    jeszcze nie ma sesji, nie odpowiada albo jest wstrzymane: wtedy WIG idzie z Yahoo."""
    sesja = oczekiwana_sesja("XWAR", ctx.teraz, LAG_MIN["XWAR"])
    if sesja is None or ctx.wstrzymane("gpw"):
        return {}
    ctx.odczekaj()
    try:
        arch = pobierz_archiwum(ctx.siec, sesja[0])
    except NiePublikowane:
        ctx.uwagi.append("WIG: archiwum GPW jeszcze bez sesji, kursy z Yahoo")
        return {}
    except BladZrodla as e:
        ctx.uwagi.append(f"WIG: archiwum GPW: {str(e)[:60]}, kursy z Yahoo")
        if e.wstrzymaj_h:
            ctx.wstrzymaj("gpw", e.wstrzymaj_h, "WIG")
        return {}
    po_isin = {w["isin"]: w for w in arch["wiersze"] if w["isin"]}
    czas = next((z for d, _, z in swiezosc.dni_sesji("XWAR", arch["data"]) if d == arch["data"]), None)
    wynik = {}
    for poz in sklad["wig"]["poz"][:sklad["wig"]["limit"]]:
        isin = poz[4] if len(poz) > 4 else ""
        w = po_isin.get(isin)
        if not w or w["zmiana"] is None or czas is None or w["zmiana"] <= -100:
            continue
        zm = w["zmiana"]
        wynik[poz[0]] = {"kurs": w["zamkniecie"], "poprzedni": w["zamkniecie"] / (1 + zm / 100), "data": arch["data"],
                         "czas": czas}
    return wynik


# ---------- krypto: CoinGecko ----------
def parsuj_krypto(tekst, wyklucz):
    """([{'nazwa' (symbol), 'kap', 'zmiana', 'czas'}], suma_kap) z /coins/markets bez wykluczonych (stablecoiny, tokenizowany kredyt)."""
    try:
        lista = json.loads(tekst)
        wynik, wszystkie = [], 0.0
        for c in lista:
            kap = c.get("market_cap")
            if not isinstance(kap, (int, float)) or kap <= 0:
                continue
            wszystkie += kap
            zm = c.get("price_change_percentage_24h_in_currency", c.get("price_change_percentage_24h"))
            czas = t_utc(c["last_updated"][:19] + "Z")
            if c["id"] in wyklucz or not isinstance(zm, (int, float)):
                continue
            wynik.append({"nazwa": str(c["symbol"]).upper()[:7], "kap": kap / 1e9, "zmiana": round(zm, 1), "czas": czas,
                          "btc": c["id"] == "bitcoin", "kap_pelna": kap})
    except (ValueError, KeyError, TypeError, AttributeError) as e:
        raise BladZrodla("CoinGecko: zla odpowiedz /coins/markets") from e
    if not wynik:
        raise BladZrodla("CoinGecko: pusta lista")
    return wynik, wszystkie


def parsuj_global(tekst):
    try:
        return float(json.loads(tekst)["data"]["market_cap_percentage"]["btc"])
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("CoinGecko: zla odpowiedz /global") from e


def plansza_krypto(ctx, sklad):
    cfg = sklad["krypto"]
    tekst = ctx.siec.tekst(COINGECKO + "coins/markets", {
        "vs_currency": "usd", "order": "market_cap_desc", "per_page": cfg.get("pobierz", 30), "page": 1,
        "sparkline": "false", "price_change_percentage": "24h"})
    pozycje, suma_top = parsuj_krypto(tekst, set(cfg["wyklucz"]))
    pozycje = pozycje[:cfg["limit"]]
    btc = next((p for p in pozycje if p["btc"]), None)
    udzial = None
    try:
        udzial = parsuj_global(ctx.siec.tekst(COINGECKO + "global"))
    except BladZrodla as e:
        ctx.uwagi.append(f"KRYPTO: /global: {str(e)[:50]}, udzial BTC z listy {len(pozycje)} pozycji (z wykluczonymi)")
        if btc and suma_top > 0:
            udzial = btc["kap_pelna"] / suma_top * 100
    dom = f"BTC {round(udzial)}%" if udzial else ""
    sklad_id = klucz_skladu([p["nazwa"] for p in pozycje])
    uklad = uklad_zamrozony(ctx.stan, "KRYPTO", pozycje, sklad_id, tydzien_ukladu(ctx.teraz), cfg["limit"])
    narysowane = {t["nazwa"] for t in uklad}
    kursy_utc = min(p["czas"] for p in pozycje if p["nazwa"] in narysowane)
    plansza = heat.plansza_z_ukladu("KRYPTO", dom, uklad, kursy_utc.strftime(CZAS),
                                    (kursy_utc + timedelta(hours=KRYPTO_SZARA_PO_H)).strftime(CZAS),
                                    (kursy_utc + timedelta(hours=KRYPTO_ZOLTA_PO_H)).strftime(CZAS), bez_napisu_maly=True)
    plansza["_sesja"] = kursy_utc.date().isoformat()
    return plansza


# ---------- pamiec, cykl, plan ----------
def pusty_stan():
    return {"wersja": 1, "cykl": None, "proby": {}, "plansze_cykl": {}, "kursy": {}, "wstrzymaj": {},
            "krypto": {}, "uklad": {}}


def wczytaj_stan(katalog):
    plik = Path(katalog) / NAZWA_STANU
    if not plik.exists():
        return pusty_stan(), []
    try:
        stan = json.loads(plik.read_text(encoding="utf-8"))
        if stan.get("wersja") != 1:
            raise ValueError("wersja")
        for k, v in pusty_stan().items():
            stan.setdefault(k, v)
        return stan, []
    except (ValueError, OSError, AttributeError) as e:
        return pusty_stan(), [f"uszkodzony {NAZWA_STANU} ({type(e).__name__}): start od pustego stanu"]


def zapisz_stan(katalog, stan):
    katalog = Path(katalog)
    katalog.mkdir(parents=True, exist_ok=True)
    tmp = katalog / (NAZWA_STANU + ".tmp")
    tmp.write_text(json.dumps(stan, ensure_ascii=False, separators=(",", ":"), sort_keys=True) + "\n", encoding="utf-8", newline="\n")
    tmp.replace(katalog / NAZWA_STANU)


def cykl(teraz):
    """Numer cyklu: data warszawska ostatniego momentu CYKL_GODZINA, ktory juz minal. Jeden przebieg akcji na cykl (doba)."""
    lokalny = teraz.astimezone(WARSZAWA)
    godz, min_ = (int(x) for x in CYKL_GODZINA.split(":"))
    prog = lokalny.replace(hour=godz, minute=min_, second=0, microsecond=0)
    return (lokalny.date() if lokalny >= prog else lokalny.date() - timedelta(days=1)).isoformat()


def potrzebne_akcje(teraz, stan, wyjscie_istnieje):
    """Czy trzeba pobrac akcje: nie ma pliku albo cykl niezakonczony, minal odstep ponowien i nie wyczerpano prob."""
    c = cykl(teraz)
    if wyjscie_istnieje and stan["cykl"] == c:
        return False
    pr = stan["proby"]
    if pr.get("cykl") == c:
        if pr["n"] >= MAX_PROB_NA_CYKL or teraz - t_utc(pr["ost"]) < timedelta(minutes=PONOWIENIE_MIN - 1):
            return False
    return True


def potrzebne_krypto(teraz, stan, wyjscie_istnieje):
    """Krypto co godzine: ostatni udany pobor starszy niz KRYPTO_CO_MIN, a po bledzie odstep KRYPTO_PONOWIENIE_MIN."""
    k = stan["krypto"]
    do = stan["wstrzymaj"].get("coingecko")
    if do and t_utc(do) > teraz:
        return False
    if k.get("proba") and teraz - t_utc(k["proba"]) < timedelta(minutes=KRYPTO_PONOWIENIE_MIN) and \
            (not k.get("ok") or t_utc(k["proba"]) > t_utc(k["ok"])):
        return False
    if not wyjscie_istnieje or not k.get("ok"):
        return True
    return teraz - t_utc(k["ok"]) >= timedelta(minutes=KRYPTO_CO_MIN)


def potrzebne(teraz, stan, wyjscie_istnieje):
    return potrzebne_akcje(teraz, stan, wyjscie_istnieje) or potrzebne_krypto(teraz, stan, wyjscie_istnieje)


def wczytaj_poprzedni(sciezka):
    try:
        return {p["nazwa"]: p for p in json.loads(Path(sciezka).read_text(encoding="utf-8")).get("plansze", [])}
    except (OSError, ValueError, AttributeError, KeyError):
        return {}


def na_tekst(doc):
    return json.dumps(doc, ensure_ascii=False, separators=(",", ":")) + "\n"


def plansza_porzadek(plansze):
    """Kolejnosc pol jak w docs/13_heat_mapy.md."""
    kolejnosc = ("nazwa", "dom", "kursy_utc", "szara_od_utc", "zolta_od_utc", "k")
    return [{k: p[k] for k in kolejnosc if k in p} for p in plansze]


def uruchom(siec, teraz, katalog, wyjscie=None, odstep_s=0.0, sklad=None, m7_tekst=None):
    """Jeden przebieg. Zwraca (kod, doc|None, uwagi, dziennik). Kod 0: ok albo nic do zrobienia, 2: nie zlozono pliku."""
    stan, uwagi = wczytaj_stan(katalog)
    wyjscie = Path(wyjscie) if wyjscie else Path(katalog) / NAZWA_PLIKU
    c = cykl(teraz)
    dziennik = []
    akcje_do = potrzebne_akcje(teraz, stan, wyjscie.exists())
    krypto_do = potrzebne_krypto(teraz, stan, wyjscie.exists())
    if not akcje_do and not krypto_do:
        dziennik.append("nic do pobrania")
        return 0, None, uwagi, dziennik
    try:
        sklad = sklad or czytaj_sklad(katalog)
    except BladSkladu as e:
        uwagi.append(str(e))
        return 2, None, uwagi, dziennik
    m7 = czytaj_m7(m7_tekst if m7_tekst is not None else YAML_M7.read_text(encoding="utf-8"))
    poprzednie = wczytaj_poprzedni(wyjscie)
    ctx = Kontekst(siec, teraz, stan, odstep_s, uwagi)
    if akcje_do:
        pr = stan["proby"]
        stan["proby"] = {"cykl": c, "n": (pr["n"] + 1 if pr.get("cykl") == c else 1), "ost": teraz.strftime(CZAS)}
        # Pamiec kursow: ostatnie kursy zostaja (kafel gieldy, ktora dzis nie handlowala, nie wymaga zapytania), starsze niz
        # KURS_PAMIEC_DNI wypadaja (wycofane spolki, zmiany skladu).
        granica = (teraz.date() - timedelta(days=KURS_PAMIEC_DNI)).isoformat()
        stan["kursy"] = {s: w for s, w in stan["kursy"].items() if w["d"] >= granica}
    wig_arch = None
    nowe, bledy = {}, []
    for klucz, nazwa in PLANSZE:
        krypto = klucz == "krypto"
        if (krypto and not krypto_do) or (not krypto and not akcje_do):
            continue  # ta plansza nie ma teraz terminu: zostaje z poprzedniego pliku
        if not krypto and stan["plansze_cykl"].get(nazwa) == c and nazwa in poprzednie:
            nowe[nazwa] = poprzednie[nazwa]
            dziennik.append(f"{nazwa}: z poprzedniej proby tego cyklu")
            continue
        try:
            if krypto:
                stan["krypto"]["proba"] = teraz.strftime(CZAS)
                if ctx.wstrzymane("coingecko"):
                    raise BladZrodla("CoinGecko wstrzymany")
                ctx.odczekaj()
                p = plansza_krypto(ctx, sklad)
            else:
                if klucz == "wig":
                    wig_arch = kursy_wig_archiwum(ctx, sklad)
                p = plansza_akcji(ctx, klucz, nazwa, sklad, m7, c, wig_arch)
        except BladZrodla as e:
            uwagi.append(f"{nazwa}: {str(e)[:70]}")
            if krypto and e.wstrzymaj_h:
                ctx.wstrzymaj("coingecko", e.wstrzymaj_h, nazwa)
            p = None
        if p is None:
            bledy.append(nazwa)
            dziennik.append(f"{nazwa}: brak, zostaje poprzednia" if nazwa in poprzednie else f"{nazwa}: brak")
            continue
        sesja = p.pop("_sesja")
        if krypto:
            stan["krypto"]["ok"] = teraz.strftime(CZAS)
            dziennik.append(f"{nazwa}: ok ({len(p['k'])} kafelkow)")
            nowe[nazwa] = p
            continue
        oczek = jak_stan_sesji(sklad[klucz]["gielda"], teraz)
        if oczek is not None and date.fromisoformat(sesja) < oczek:
            bledy.append(nazwa)  # dane starsze niz oczekiwana sesja: bierzemy, ale cykl niezakonczony (ponowienie)
            dziennik.append(f"{nazwa}: kursy z sesji {sesja}, oczekiwano {oczek.isoformat()}")
        else:
            stan["plansze_cykl"][nazwa] = c
            dziennik.append(f"{nazwa}: ok ({len(p['k'])} kafelkow)")
        nowe[nazwa] = p
    plansze = []
    for _, nazwa in PLANSZE:
        p = nowe.get(nazwa) or poprzednie.get(nazwa)
        if p is not None:
            plansze.append({k: v for k, v in p.items() if k != "_sesja"})
    if not plansze:
        zapisz_stan(katalog, stan)
        return 2, None, uwagi, dziennik
    doc = {"wersja": 1, "wygenerowano_utc": teraz.strftime(CZAS), "plansze": plansza_porzadek(plansze)}
    tekst = na_tekst(doc)
    if len(tekst.encode("utf-8")) > BUDZET_B:
        uwagi.append(f"heatmapy.json ma {len(tekst.encode('utf-8'))} B, ponad budzet {BUDZET_B} B")
    if akcje_do and not [b for b in bledy if b != "KRYPTO"]:
        stan["cykl"] = c
    zapisz_stan(katalog, stan)
    wyjscie.parent.mkdir(parents=True, exist_ok=True)
    wyjscie.write_text(tekst, encoding="utf-8", newline="\n")
    return 0, doc, uwagi, dziennik


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--stan", default="build/heatmapy", help="katalog prywatnej pamieci (heatmapy_stan.json, heat_sklad.json)")
    p.add_argument("--wyjscie", default=None, help="gdzie zapisac heatmapy.json (domyslnie STAN/heatmapy.json)")
    p.add_argument("--teraz", help="udawana chwila UTC, np. 2026-12-04T21:40:00Z")
    p.add_argument("--wymus", action="store_true", help="policz teraz, nawet gdy cykl jest zrobiony")
    p.add_argument("--czy-potrzebne", action="store_true", help="tylko sprawdz (potrzebne=true/false)")
    p.add_argument("--odstep", type=float, default=ODSTEP_YAHOO_S, help="sekundy miedzy zapytaniami do jednego serwera")
    p.add_argument("--raport", help="plik Markdown do dopisania raportu (bez kursow)")
    grupa = p.add_mutually_exclusive_group()
    grupa.add_argument("--nagraj")
    grupa.add_argument("--odtworz")
    a = p.parse_args(argv)
    teraz = (datetime.strptime(a.teraz, CZAS).replace(tzinfo=timezone.utc) if a.teraz
             else datetime.now(timezone.utc).replace(microsecond=0))
    wyjscie = Path(a.wyjscie or Path(a.stan) / NAZWA_PLIKU)
    stan, _ = wczytaj_stan(a.stan)
    if a.czy_potrzebne:
        tak = a.wymus or potrzebne(teraz, stan, wyjscie.exists())
        tekst = "potrzebne=" + ("true" if tak else "false")
        if os.environ.get("GITHUB_OUTPUT"):
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f:
                f.write(tekst + "\n")
        print(tekst)
        return 0
    if a.wymus:
        stan["cykl"], stan["proby"], stan["krypto"] = None, {}, {}
        zapisz_stan(a.stan, stan)
    siec = Odtwarzanie(a.odtworz) if a.odtworz else Nagrywanie(a.nagraj, lambda adres, tekst: tekst) if a.nagraj else Siec()
    kod, doc, uwagi, dziennik = uruchom(siec, teraz, a.stan, wyjscie, a.odstep)
    linie = [f"## Heat mapy {teraz.strftime(CZAS)}", ""] + [f"- {l}" for l in dziennik] + [""]
    linie += ["### Ostrzezenia", ""] + ([f"- {u}" for u in uwagi] or ["brak"])
    opis = "\n".join(linie) + "\n"
    if a.raport:
        with open(a.raport, "a", encoding="utf-8") as f:
            f.write(opis)
    for u in uwagi:
        print("::warning title=Heat mapy::" + u.replace("%", "%25").replace("\n", "%0A"))
    print(opis)
    return kod


if __name__ == "__main__":
    sys.exit(main())
