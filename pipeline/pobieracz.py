"""Źródło z odstępem między pobraniami i krótką wyrozumiałością dla chwilowych błędów."""
from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
from typing import Callable

from .siec import BladZrodla

CZAS = "%Y-%m-%dT%H:%M:%SZ"


@dataclass(frozen=True)
class Zrodlo:
    nazwa: str  # klucz w stanie i w polu "zrodlo"
    etykieta: str  # nazwa w komunikacie na tablicy
    pobierz: Callable  # (siec, dzis) -> wynik
    co_ile_h: float = 2  # świeższej odpowiedzi nie pobieramy ponownie
    miesieczne: bool = False


class Pobieracz:
    def __init__(self, siec, stan, teraz, swieze=()):
        self.siec = siec
        self.stan = stan
        self.teraz = teraz
        self.wyniki = {}  # nazwa -> ("ok", wynik) albo ("blad", opis): jedno pobranie na uruchomienie
        self.dziennik = {}  # nazwa -> opis do raportu
        self.swieze = set(swieze)  # źródła, których nie bierzemy z pamięci (okno po otwarciu rynku)

    def wiek_h(self, nazwa):
        wpis = self.stan.dane["zrodla"].get(nazwa)
        if not wpis:
            return None
        kiedy = datetime.strptime(wpis["czas"], CZAS).replace(tzinfo=timezone.utc)
        return (self.teraz - kiedy).total_seconds() / 3600

    def wez(self, z: Zrodlo, wyrozumialosc_h=None):
        """Wynik źródła albo BladZrodla. Po błędzie odpowiedź nie starsza niż `wyrozumialosc_h`
        (domyślnie trzy odstępy, co najmniej 3 h) jest nadal dobra."""
        if z.nazwa not in self.wyniki:
            self.wyniki[z.nazwa] = self._pobierz(z, wyrozumialosc_h)
        stan, wynik = self.wyniki[z.nazwa]
        if stan == "blad":
            raise BladZrodla(wynik)
        return wynik

    def _pobierz(self, z, wyrozumialosc_h):
        zapisane = self.stan.dane["zrodla"].get(z.nazwa)
        wiek = self.wiek_h(z.nazwa)
        if wiek is not None and 0 <= wiek < z.co_ile_h and z.nazwa not in self.swieze:
            self.dziennik[z.nazwa] = f"z pamięci ({wiek:.1f} h)"
            return "ok", zapisane["wynik"]
        wstrzymane = self.stan.dane.setdefault("wstrzymane", {})
        do = wstrzymane.get(z.nazwa)
        try:
            if do and datetime.strptime(do, CZAS).replace(tzinfo=timezone.utc) > self.teraz:
                raise BladZrodla(f"wstrzymane do {do} po odmowie albo timeoucie, nie pytamy")
            wynik = z.pobierz(self.siec, self.teraz.date())
        except Exception as e:  # błąd jednego źródła nigdy nie zatrzymuje automatu
            opis = str(e) if isinstance(e, BladZrodla) else f"{type(e).__name__}: {e}"
            godziny = getattr(e, "wstrzymaj_h", None) or getattr(e.__cause__, "wstrzymaj_h", None)
            if godziny:
                wstrzymane[z.nazwa] = (self.teraz + timedelta(hours=godziny)).strftime(CZAS)
            limit = wyrozumialosc_h if wyrozumialosc_h is not None else max(3, 3 * z.co_ile_h)
            if wiek is not None and 0 <= wiek <= limit:
                self.dziennik[z.nazwa] = f"BŁĄD, użyta odpowiedź sprzed {wiek:.1f} h: {opis[:160]}"
                return "ok", zapisane["wynik"]
            self.dziennik[z.nazwa] = "BŁĄD: " + opis[:160]
            return "blad", opis
        wstrzymane.pop(z.nazwa, None)
        self.stan.dane["zrodla"][z.nazwa] = {"czas": self.teraz.strftime(CZAS), "wynik": wynik}
        self.dziennik[z.nazwa] = "pobrane"
        return "ok", wynik
