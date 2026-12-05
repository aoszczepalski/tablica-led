"""Znacznik w pamięci automatu: czy ostatnia kopia danych w prywatnym repo się udała (audyt 12.2026, B11).

    python -m pipeline.kopia_znacznik build/stan failure|success|skipped

Tablica czyta dane z prywatnego repo, więc nieudana kopia oznacza, że dostaje stary plik. Znacznik trafia do
`stan.json`; następny przebieg dopisuje wtedy ostrzeżenie do `ostrzezenia` w `dane.json`. Udana kopia kasuje znacznik.
"""
import sys
from datetime import datetime, timezone

from .stan import Stan

CZAS = "%Y-%m-%dT%H:%M:%SZ"


def zapisz(katalog, wynik, teraz=None):
    """Ustawia albo kasuje znacznik; zwraca True, gdy stan się zmienił."""
    stan = Stan(katalog)
    znacznik = stan.dane.get("kopia_prywatna")
    if wynik == "failure":
        if znacznik:
            return False  # zostaje czas pierwszej awarii
        stan.dane["kopia_prywatna"] = {"blad_od": (teraz or datetime.now(timezone.utc)).strftime(CZAS)}
    elif wynik == "success" and znacznik:
        del stan.dane["kopia_prywatna"]
    else:
        return False
    stan.zapisz()
    return True


if __name__ == "__main__":
    zapisz(sys.argv[1], sys.argv[2])
