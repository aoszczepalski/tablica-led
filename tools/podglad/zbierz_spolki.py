"""Jednorazowy zbiór danych do makiet SPOLKI WIG20 i MAG 7 (docs/14_spolki_makiety.md).

    python tools/podglad/zbierz_spolki.py [tools/podglad/dane_spolki_makieta.json]

Tylko odczyt, bez kluczy i bez obchodzenia blokad (odmowa 4xx kończy próbę dla danego źródła):
  - skład i wagi WIG20: GPW Benchmark, ajaxPortfolio (adres nieudokumentowany, patrz raport F_zrodla_spolki_kalendarz.md),
  - indeks WIG20: GPW Benchmark chart-json (jak pipeline/zrodla/rynki.py),
  - kursy i historia spółek: Yahoo chart v8 (jak pipeline/zrodla/rynki.py), `close` bez korekt o dywidendy,
  - liczba akcji M7: SEC EDGAR companyfacts (bez klucza).
Plik wyjściowy to dane do makiety, nie produkt: jest w .gitignore (licencje danych niejasne), nie trafia do publicznego repo.
"""
import json
import re
import sys
import time
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
from pipeline.siec import BladZrodla, Siec  # noqa: E402
from pipeline.zrodla.rynki import ISIN_GPW, _gpw, najwyzsza  # noqa: E402

# Skrót GPW Benchmark -> (etykieta na ekranie, symbol Yahoo, nazwa pełna na potrzeby makiety)
SPOLKI = {
    "PKOBP": ("PKO", "PKO.WA"), "ALLEGRO": ("ALE", "ALE.WA"), "PKNORLEN": ("PKN", "PKN.WA"), "PEKAO": ("PEO", "PEO.WA"),
    "LPP": ("LPP", "LPP.WA"), "PZU": ("PZU", "PZU.WA"), "KGHM": ("KGH", "KGH.WA"), "ERSTEPL": ("EBP", "EBP.WA"),
    "MBANK": ("MBK", "MBK.WA"), "CDPROJEKT": ("CDR", "CDR.WA"), "DINOPL": ("DNP", "DNP.WA"), "ZABKA": ("ZAB", "ZAB.WA"),
    "PGE": ("PGE", "PGE.WA"), "KETY": ("KTY", "KTY.WA"), "ALIOR": ("ALR", "ALR.WA"), "PEPCO": ("PCO", "PCO.WA"),
    "TAURONPE": ("TPE", "TPE.WA"), "BUDIMEX": ("BDX", "BDX.WA"), "MODIVO": ("MDV", "MDV.WA"), "KRUK": ("KRU", "KRU.WA"),
}
M7 = {"AAPL": 320193, "MSFT": 789019, "GOOGL": 1652044, "AMZN": 1018724, "NVDA": 1045810, "META": 1326801, "TSLA": 1318605}


def minus_miesiecy(d, n):
    m = d.year * 12 + d.month - 1 - n
    rok, mies = divmod(m, 12)
    mies += 1
    for dzien in (d.day, 30, 29, 28):
        try:
            return date(rok, mies, dzien)
        except ValueError:
            continue


MAKS_LUKA_DNI = 5  # baza zmiany starsza od granicy o więcej dni to dziura w danych: zmiana nieustalona (None)


def kurs_z_dnia(szereg, granica):
    """(data, kurs) ostatniego zamknięcia z dnia nie późniejszego niż granica (szereg posortowany) albo None."""
    wynik = None
    for d, v in szereg:
        if d <= granica:
            wynik = (d, v)
        else:
            break
    return wynik


def zmiany(szereg):
    """D = od poprzedniej sesji, W = 7 dni kalendarzowych, M = 1 miesiąc, Y = 12 miesięcy (kroczące), w %.
    Baza starsza od granicy o więcej niż MAKS_LUKA_DNI (dziura w danych źródła) daje None, nie zmyśloną liczbę."""
    d_ost, v = szereg[-1]
    wynik = {"D": None}
    if len(szereg) > 1 and (d_ost - szereg[-2][0]).days <= MAKS_LUKA_DNI:
        wynik["D"] = (v / szereg[-2][1] - 1) * 100
    for klucz, granica in (("W", d_ost - timedelta(days=7)), ("M", minus_miesiecy(d_ost, 1)), ("Y", minus_miesiecy(d_ost, 12))):
        baza = kurs_z_dnia(szereg, granica)
        ok = baza and szereg[0][0] <= granica and (granica - baza[0]).days <= MAKS_LUKA_DNI
        wynik[klucz] = (v / baza[1] - 1) * 100 if ok else None
    return wynik


def yahoo(siec, symbol, stan=None):
    """Kurs nominalny (close) do wyświetlenia, zmiany i ATH z kursów korygowanych o dywidendy i splity (adjclose).
    Świece z zerowym wolumenem z ostatnich 400 dni to stare dane źródła (PZU.WA od 5.10.2026): pomijane (starsze świece
    w Yahoo często nie mają wolumenu, zostają). `stan`: dzień, na który liczymy migawkę."""
    tekst = siec.tekst("https://query1.finance.yahoo.com/v8/finance/chart/" + symbol,
                       {"period1": 0, "period2": int(time.time()) + 86400, "interval": "1d", "events": "div,split"})
    wynik = json.loads(tekst)["chart"]["result"][0]
    meta = wynik["meta"]
    przes = meta["gmtoffset"]
    dzien = lambda t: datetime.fromtimestamp(t + przes, timezone.utc).date()
    kw = wynik["indicators"]["quote"][0]
    adj = wynik["indicators"].get("adjclose", [{}])[0].get("adjclose") or kw["close"]
    nom, kor, pominiete = {}, {}, 0
    for t, c, a, w in zip(wynik["timestamp"], kw["close"], adj, kw["volume"]):
        if c is None:
            continue
        if not w and dzien(t) >= date.today() - timedelta(days=400):
            pominiete += 1
            continue
        nom[dzien(t)] = float(c)
        kor[dzien(t)] = float(a if a is not None else c)
    czas = meta["regularMarketTime"]
    czas_kursu = datetime.fromtimestamp(czas, timezone.utc)
    if stan:
        nom = {d: v for d, v in nom.items() if d <= stan}
        kor = {d: v for d, v in kor.items() if d <= stan}
        czas_kursu = datetime.combine(max(nom), datetime.min.time(), timezone.utc) + timedelta(hours=16 if symbol.endswith(".WA") else 21)
    else:
        # Bieżący kurs zastępuje dzisiejszą świecę (też w korygowanym szeregu: kurs bieżący jest najnowszy, współczynnik 1).
        nom[dzien(czas)] = kor[dzien(czas)] = float(meta["regularMarketPrice"])
    sz_nom, sz_kor = sorted(nom.items()), sorted(kor.items())
    ath, ath_data = najwyzsza(sz_kor)
    kurs, dzien_kursu = sz_nom[-1][1], sz_nom[-1][0]
    dywidendy = [{"data": datetime.fromtimestamp(v["date"], timezone.utc).date().isoformat(), "kwota": v["amount"]}
                 for v in (wynik.get("events") or {}).get("dividends", {}).values()]
    return {"kurs": kurs, "dzien_kursu": dzien_kursu.isoformat(), "czas_kursu_utc": czas_kursu.strftime("%Y-%m-%dT%H:%M:%SZ"),
            "waluta": meta.get("currency"), "zmiany": zmiany(sz_kor), "ath_kor": ath, "ath_data": ath_data.isoformat(),
            "od_ath": (sz_kor[-1][1] / ath - 1) * 100 if pominiete <= 5 else None,  # dziura w danych: ATH niewiarygodny "nazwa": meta.get("longName") or meta.get("shortName"),
            "pominiete_swiece_zerowy_wolumen": pominiete, "dywidendy": dywidendy,
            "dywidenda_w_dniu": next((x["kwota"] for x in dywidendy if x["data"] == dzien_kursu.isoformat()), None)}, sz_kor


def gpw_dzien(siec, dzien, cache):
    """Oficjalne archiwum notowań GPW (formularz na gpw.pl/archiwum-notowan, widok HTML tego samego zapytania co plik XLS):
    {nazwa GPW: (zamknięcie, zmiana % od kursu odniesienia)} dla akcji z jednego dnia. Pusty słownik: brak sesji."""
    if dzien not in cache:
        tekst = siec.tekst("https://www.gpw.pl/archiwum-notowan", {"type": 10, "instrument": "", "date": dzien.strftime("%d-%m-%Y"), "show_x": "Pokaż wyniki"})
        tabela = {}
        for w in re.findall(r"<tr[^>]*>(.*?)</tr>", tekst[tekst.find("quotations-archive"):], re.S):
            k = [re.sub(r"&nbsp;|\s", "", re.sub(r"<[^>]+>", "", x)) for x in re.findall(r"<td[^>]*>(.*?)</td>", w, re.S)]
            if len(k) >= 7:
                try:
                    tabela[k[0]] = (float(k[5].replace(",", ".")), float(k[6].replace(",", ".")))
                except ValueError:
                    pass
        cache[dzien] = tabela
        time.sleep(1)
    return cache[dzien]


def uzupelnij_z_gpw(siec, s, cache):
    """Dla spółki z brakującą zmianą D, W albo M (zamrożona seria Yahoo) liczy ją z zamknięć z archiwum GPW (nominalnych: bez korekty
    o dywidendy; w badanym oknie nie było odcięcia). Zwraca listę uzupełnionych kluczy."""
    ost = date.fromisoformat(s["dzien_kursu"])
    nazwa, uzup = s["skrot_gpw"], []
    for klucz in ("D", "W", "M"):
        if s["zmiany"].get(klucz) is not None:
            continue
        if klucz == "D":
            wpis = gpw_dzien(siec, ost, cache).get(nazwa)
            if wpis:
                s["zmiany"]["D"] = wpis[1]
                uzup.append("D")
            continue
        granica = ost - timedelta(days=7) if klucz == "W" else minus_miesiecy(ost, 1)
        for krok in range(5):  # dzień bez sesji: cofamy się do ostatniej sesji
            wpis = gpw_dzien(siec, granica - timedelta(days=krok), cache).get(nazwa)
            if wpis:
                s["zmiany"][klucz] = (s["kurs"] / wpis[0] - 1) * 100
                uzup.append(klucz)
                break
    return uzup


def wig20_sklad(siec):
    tekst = siec.tekst("https://gpwbenchmark.pl/ajaxindex.php", {
        "action": "GPWIndexes", "start": "ajaxPortfolio", "format": "html", "lang": "PL", "isin": ISIN_GPW["WIG20"], "cmng": "off"})
    data = re.search(r"(\d\d-\d\d-\d{4})", tekst).group(1)
    wiersze = re.findall(r"<tr>(.*?)</tr>", tekst, re.S)
    sklad = []
    for w in wiersze:
        komorki = [re.sub(r"<[^>]+>|&nbsp;|\s", "", k) for k in re.findall(r"<td[^>]*>(.*?)</td>", w, re.S)]
        if len(komorki) >= 5:
            sklad.append({"skrot_gpw": komorki[0], "isin": komorki[1], "waga": float(komorki[4].replace(",", "."))})
    return data, sklad


def main():
    argv = [a for a in sys.argv[1:] if not a.startswith("--stan=")]
    stan = next((date.fromisoformat(a[7:]) for a in sys.argv[1:] if a.startswith("--stan=")), None)
    cel = Path(argv[0]) if argv else KORZEN / "tools" / "podglad" / "dane_spolki_makieta.json"
    siec = Siec()
    cache_gpw = {}
    dzis = date.today()
    wynik = {
        "UWAGA": "Dane do makiet SPOLKI (docs/14_spolki_makiety.md), zebrane jednorazowo, tylko do podgladu. Licencje danych (GPW Benchmark, "
                 "Yahoo) niejasne: plik nie jest sledzony w git i nie jest produktem.",
        "pobrano_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "zrodla": {"archiwum_gpw": "gpw.pl/archiwum-notowan (tylko uzupelnienie braków Yahoo)", "sklad_wig20": "GPW Benchmark ajaxPortfolio", "indeks_wig20": "GPW Benchmark chart-json", "kursy": "Yahoo chart v8 (kurs: close; zmiany i ATH: adjclose, korygowane o dywidendy i splity)",
                   "akcje_m7": "SEC EDGAR companyfacts"},
        "braki": [],
    }
    # ---- WIG20 ----
    data_skladu, sklad = wig20_sklad(siec)
    sklad.sort(key=lambda x: -x["waga"])
    wynik["wig20"] = {"data_skladu": data_skladu, "suma_wag": round(sum(x["waga"] for x in sklad), 3), "spolki": []}
    try:
        idx = _gpw(siec, ISIN_GPW["WIG20"], dzis - timedelta(days=400), dzis)
        idx = [x for x in idx if stan is None or x[0] <= stan]
        wynik["wig20"]["indeks"] = {"kurs": idx[-1][1], "dzien_kursu": idx[-1][0].isoformat(), "zmiany": zmiany(idx)}
    except BladZrodla as e:
        wynik["braki"].append("indeks WIG20: " + str(e))
    for s in sklad:
        etykieta, symbol = SPOLKI[s["skrot_gpw"]]
        try:
            d, _ = yahoo(siec, symbol, stan)
        except (BladZrodla, ValueError, KeyError, IndexError) as e:
            wynik["braki"].append(f"{symbol}: {e}")
            d = {}
        pozycja = {**s, "etykieta": etykieta, "yahoo": symbol, **d}
        if d and not stan and any(d["zmiany"].get(k) is None for k in "DWM"):
            try:
                pozycja["uzupelnione_z_gpw"] = uzupelnij_z_gpw(siec, pozycja, cache_gpw)
            except BladZrodla as e:
                wynik["braki"].append(f"archiwum GPW dla {s['skrot_gpw']}: {e}")
        wynik["wig20"]["spolki"].append(pozycja)
        time.sleep(0.4)
    # ---- M7 ----
    wynik["m7"] = {"akcje": [], "udzial_w_sp500": {"proc": 33.7, "uwaga": "PRZYKLAD: wartosc z raportu F (Motley Fool/Stock Analysis, listopad 2026), nie liczona"}}
    for t, cik in M7.items():
        d, _ = yahoo(siec, t, stan)
        tekst = siec.tekst(f"https://data.sec.gov/api/xbrl/companyfacts/CIK{cik:010d}.json")
        fakty = json.loads(tekst)["facts"]
        akcji = None
        for przestrzen, tag in (("dei", "EntityCommonStockSharesOutstanding"), ("us-gaap", "CommonStockSharesOutstanding"),
                                ("us-gaap", "WeightedAverageNumberOfSharesOutstandingBasic")):
            wpisy = fakty.get(przestrzen, {}).get(tag, {}).get("units", {}).get("shares")
            if wpisy:
                ost = max(wpisy, key=lambda x: (x["end"], x["filed"]))
                # Dla rocznych/półrocznych wag. średnich (META) bierzemy najkrótszy okres z ostatniej daty.
                if "start" in ost:
                    ost = min((x for x in wpisy if x["end"] == ost["end"]), key=lambda x: x["val"] and (date.fromisoformat(x["end"]) - date.fromisoformat(x["start"])))
                akcji = {"liczba": ost["val"], "stan_na": ost["end"], "zgloszono": ost["filed"], "pole": f"{przestrzen}:{tag}"}
                break
        wynik["m7"]["akcje"].append({"ticker": t, "cik": cik, **d, "akcje": akcji})
        time.sleep(0.4)
    # Szeregi do koszyka (kapitalizacja = kurs x liczba akcji z ostatniego raportu, stała w czasie)
    szeregi = {}
    for a in wynik["m7"]["akcje"]:
        _, szeregi[a["ticker"]] = yahoo(siec, a["ticker"], stan)
    wspolne = sorted(set.intersection(*[{d for d, _ in s} for s in szeregi.values()]))
    kosz = [(d, sum(dict(szeregi[a["ticker"]])[d] * a["akcje"]["liczba"] for a in wynik["m7"]["akcje"])) for d in wspolne]
    kap = sum(a["kurs"] * a["akcje"]["liczba"] for a in wynik["m7"]["akcje"])
    for a in wynik["m7"]["akcje"]:
        a["kapitalizacja_usd"] = a["kurs"] * a["akcje"]["liczba"]
        a["waga_koszyka"] = a["kapitalizacja_usd"] / kap * 100
    wynik["m7"]["koszyk"] = {"kapitalizacja_usd": kap, "dzien": kosz[-1][0].isoformat(), "zmiany": zmiany(kosz),
                             "opis": "suma kurs x liczba akcji (stala, z ostatniego raportu), po wspolnych dniach sesji"}
    cel.write_text(json.dumps(wynik, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(cel, "braki:", wynik["braki"])


if __name__ == "__main__":
    main()
