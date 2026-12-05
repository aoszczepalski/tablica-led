"""Pobieranie z sieci oraz nagrywanie i odtwarzanie odpowiedzi (testy bez sieci)."""
import base64
import hashlib
import json
import re
import time
from pathlib import Path
from urllib.parse import urlencode, urlsplit

import requests

# Nazwa klienta bez żadnych danych właściciela.
KLIENT = "tablica-led-dane/1.0"
# Najmniejszy odstęp między zapytaniami do serwera (sekundy). Riksbank bez klucza przyjmuje 5 zapytań
# na minutę (https://www.riksbank.se, "FAQ - The API for interest rates and exchange rates").
ODSTEPY_S = {"api.riksbank.se": 13, "www.gpw.pl": 1}  # gpw.pl: 1 zapytanie na sekunde (docs/14_spolki_makiety.md)


# Po odmowie (403, 429) źródło odpoczywa 6 godzin, po przekroczeniu czasu 1 godzinę (audyt 12.2026, B8):
# nie pytamy ponownie przy każdym przebiegu i niczego nie obchodzimy.
WSTRZYMANIE_ODMOWA_H = 6
WSTRZYMANIE_TIMEOUT_H = 1


class BladZrodla(Exception):
    """Źródło nie odpowiada albo odpowiada czymś innym, niż oczekujemy.
    `wstrzymaj_h`: na ile godzin wstrzymać pytania do tego źródła (odmowa, timeout) albo None."""

    def __init__(self, opis="", wstrzymaj_h=None):
        super().__init__(opis)
        self.wstrzymaj_h = wstrzymaj_h


def pelny_adres(url, params=None):
    return url if not params else url + ("&" if "?" in url else "?") + urlencode(params)


def bez_klucza(adres):
    """Adres bez klucza API: nie może trafić do nagrań, dzienników ani komunikatów.
    FRED ma klucz w parametrze, Bank Korei (ECOS) w ścieżce."""
    adres = re.sub(r"(api_key=)[^&]+", r"\1X", adres)
    return re.sub(r"(ecos\.bok\.or\.kr/api/\w+/)[^/]+", r"\1X", adres)


def klucz(adres):
    return hashlib.sha1(adres.encode("utf-8")).hexdigest()[:16]


class Siec:
    def __init__(self, proby=2, limit_s=30):
        self.sesja = requests.Session()
        self.sesja.headers["User-Agent"] = KLIENT
        self.proby = proby
        self.limit_s = limit_s
        self.milczace = set()  # serwery, które w tym uruchomieniu nie odpowiadają
        self.ostatnie = {}  # serwer -> chwila ostatniego zapytania (dla ODSTEPY_S)

    def tekst(self, url, params=None, naglowki=None):
        # Część serwerów nie podaje kodowania, a tekst jest w UTF-8.
        return self._tresc(url, params, naglowki).decode("utf-8-sig", errors="replace")

    def bajty(self, url, params=None):
        """Plik binarny (arkusz banku centralnego)."""
        return self._tresc(url, params, None)

    def _tresc(self, url, params, naglowki):
        adres = pelny_adres(url, params)
        serwer = urlsplit(adres).netloc
        if serwer in self.milczace:
            raise BladZrodla(f"pominięty, serwer {serwer} wcześniej nie odpowiedział")
        ostatni = "?"
        wstrzymaj_h = None
        for proba in range(self.proby):
            odstep = ODSTEPY_S.get(serwer)
            if odstep:
                if serwer in self.ostatnie:
                    time.sleep(max(0.0, self.ostatnie[serwer] + odstep - time.monotonic()))
                self.ostatnie[serwer] = time.monotonic()
            try:
                odpowiedz = self.sesja.get(adres, headers=naglowki, timeout=self.limit_s)
            except requests.Timeout as e:
                # Kolejne zapytania do milczącego serwera tylko wydłużałyby przebieg o minuty.
                self.milczace.add(serwer)
                ostatni = type(e).__name__
                wstrzymaj_h = WSTRZYMANIE_TIMEOUT_H
                break
            except requests.RequestException as e:
                ostatni = type(e).__name__
            else:
                if odpowiedz.status_code == 200:
                    return odpowiedz.content
                ostatni = f"HTTP {odpowiedz.status_code}"
                # 4xx to odmowa: nie ponawiamy i niczego nie obchodzimy.
                if odpowiedz.status_code < 500:
                    if odpowiedz.status_code in (403, 429):
                        wstrzymaj_h = WSTRZYMANIE_ODMOWA_H
                    break
            if proba + 1 < self.proby:
                time.sleep(2)
        raise BladZrodla(f"{ostatni}: {bez_klucza(adres).split('?')[0]}", wstrzymaj_h)


class Nagrywanie(Siec):
    """Jak Siec, ale zapisuje odpowiedzi (przycięte) do katalogu z nagraniami."""

    def __init__(self, katalog, przytnij, **kw):
        super().__init__(**kw)
        self.katalog = Path(katalog)
        self.katalog.mkdir(parents=True, exist_ok=True)
        self.przytnij = przytnij
        self.spis = {}

    def tekst(self, url, params=None, naglowki=None):
        adres = pelny_adres(url, params)
        try:
            tresc = super().tekst(url, params, naglowki)
        except BladZrodla as e:
            self._zapisz(adres, None, str(e))
            raise
        tresc = self.przytnij(adres, tresc)
        self._zapisz(adres, tresc, None)
        return tresc

    def bajty(self, url, params=None):
        adres = pelny_adres(url, params)
        try:
            tresc = super().bajty(url, params)
        except BladZrodla as e:
            self._zapisz(adres, None, str(e))
            raise
        # W nagraniu plik binarny leży jako tekst base64, żeby git nie zmieniał mu końców linii.
        self._zapisz(adres, base64.b64encode(tresc).decode("ascii"), None)
        return tresc

    def _zapisz(self, adres, tresc, blad):
        adres = bez_klucza(adres)
        plik = klucz(adres) + ".txt"
        if tresc is not None:
            (self.katalog / plik).write_text(tresc, encoding="utf-8", newline="\n")
        self.spis[adres] = {"plik": plik} if blad is None else {"blad": blad}
        (self.katalog / "spis.json").write_text(
            json.dumps(self.spis, ensure_ascii=False, indent=1, sort_keys=True) + "\n", encoding="utf-8", newline="\n")


class Odtwarzanie:
    """Odpowiada z nagrań. Adres spoza nagrań to błąd źródła. `awarie` to fragmenty adresów udających awarię."""

    def __init__(self, katalog, awarie=()):
        self.katalog = Path(katalog)
        self.spis = json.loads((self.katalog / "spis.json").read_text(encoding="utf-8"))
        self.awarie = tuple(awarie)
        self.zapytania = []

    def bajty(self, url, params=None):
        return base64.b64decode(self.tekst(url, params))

    def tekst(self, url, params=None, naglowki=None):
        adres = bez_klucza(pelny_adres(url, params))
        self.zapytania.append(adres)
        if any(a in adres for a in self.awarie):
            raise BladZrodla("udawana awaria: " + adres.split("?")[0])
        wpis = self.spis.get(adres)
        if wpis is None:
            raise BladZrodla("brak nagrania: " + adres)
        if "blad" in wpis:
            raise BladZrodla(wpis["blad"])
        return (self.katalog / wpis["plik"]).read_text(encoding="utf-8")
