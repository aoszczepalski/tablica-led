"""Pamięć automatu między uruchomieniami: ostatnie dobre wartości, odpowiedzi źródeł, szczyty i historia.

W GitHub Actions katalog stanu to osobna gałąź `dane`, więc main nie puchnie od commitów automatu.
"""
import csv
import json
from datetime import date
from pathlib import Path

from .siec import BladZrodla

HISTORIA_DNI = 45


def koduj(x):
    """Daty na JSON i z powrotem (pozostałe typy bez zmian)."""
    if isinstance(x, date):
        return {"$d": x.isoformat()}
    if isinstance(x, dict):
        return {k: koduj(v) for k, v in x.items()}
    if isinstance(x, (list, tuple)):
        return [koduj(v) for v in x]
    return x


def dekoduj(x):
    if isinstance(x, dict):
        if set(x) == {"$d"}:
            return date.fromisoformat(x["$d"])
        return {k: dekoduj(v) for k, v in x.items()}
    if isinstance(x, list):
        return [dekoduj(v) for v in x]
    return x


class Stan:
    def __init__(self, katalog=None):
        self.katalog = Path(katalog) if katalog else None
        self.dane = {"wersja": 1, "zrodla": {}, "ostatnie": {}, "historia": {}, "szczyty": {}, "wstrzymane": {}}
        self.nowe_wiersze = []
        if self.katalog and (self.katalog / "stan.json").exists():
            try:
                wczytane = json.loads((self.katalog / "stan.json").read_text(encoding="utf-8"))
                if wczytane.get("wersja") == 1:
                    self.dane.update(dekoduj(wczytane))
                    # Stare pliki nie mają pamięci odmów (pole dodane 12.2026): schemat wersji 1 bez zmian.
                    self.dane.setdefault("wstrzymane", {})
            except ValueError as e:
                raise BladZrodla(f"uszkodzony stan.json: {e}") from e

    def zapamietaj(self, klucz, wpis):
        """Ostatnia dobra wartość i krótka historia (na zmianę miesięczną, gdy źródło jej nie daje)."""
        self.dane["ostatnie"][klucz] = wpis
        historia = self.dane["historia"].setdefault(klucz, [])
        d = wpis["data"]
        if not historia or d > historia[-1][0]:
            historia.append([d, wpis["wartosc"]])
            self.nowe_wiersze.append([d.isoformat(), klucz, wpis["wartosc"], wpis["zrodlo"]])
        elif d == historia[-1][0]:
            historia[-1][1] = wpis["wartosc"]
        while len(historia) > 2 and (d - historia[1][0]).days > HISTORIA_DNI:
            historia.pop(0)

    def zapisz(self):
        if not self.katalog:
            return
        self.katalog.mkdir(parents=True, exist_ok=True)
        tymczasowy = self.katalog / "stan.json.tmp"
        tymczasowy.write_text(json.dumps(koduj(self.dane), ensure_ascii=False, sort_keys=True,
                                         separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
        tymczasowy.replace(self.katalog / "stan.json")
        po_latach = {}
        for wiersz in self.nowe_wiersze:
            po_latach.setdefault(wiersz[0][:4], []).append(wiersz)
        for rok, wiersze in po_latach.items():
            plik = self.katalog / "historia" / f"{rok}.csv"
            plik.parent.mkdir(exist_ok=True)
            nowy = not plik.exists()
            with plik.open("a", encoding="utf-8", newline="") as f:
                pisarz = csv.writer(f, lineterminator="\n")
                if nowy:
                    pisarz.writerow(["data", "klucz", "wartosc", "zrodlo"])
                pisarz.writerows(wiersze)
        self.nowe_wiersze = []
