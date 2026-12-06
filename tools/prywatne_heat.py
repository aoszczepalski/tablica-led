"""Pamiec i plik heat map w prywatnym repo (gałąź `heatmapy`), tym samym kluczem co reszta danych prywatnych.

    python tools/prywatne_heat.py pobierz build/heatmapy --adres git@github.com:KONTO/tablica-led-dane.git
    python tools/prywatne_heat.py zapisz  build/heatmapy --adres ...

Uklad: gałąź `heatmapy` prywatnego repo ma zwykle commity (bez --force) z plikami `heatmapy_stan.json` (pamiec: cykl i proby
automatu) i `heatmapy.json` (plik dla tablicy). Nie dotyka gałęzi `main`, `stan` ani `kopie` (tools/prywatne_repo.py),
wiec dziala przed i po wdrozeniu N1 etapu 2. Tablica czyta plik przez Contents API:
https://api.github.com/repos/KONTO/tablica-led-dane/contents/heatmapy.json?ref=heatmapy (ten sam token odczytu).

Klucz zapisu (klucz wdrozeniowy SSH tylko do prywatnego repo) w zmiennej DANE_DEPLOY_KEY z GitHub Secrets. Brak klucza,
blad sieci albo klonu to kod 1 (fail closed). Gdy repo odpowiada, ale gałęzi `heatmapy` jeszcze nie ma, `pobierz` zaczyna od
pustego katalogu (pierwszy przebieg zaczyna od zera). Dzienniki sa publiczne: bez liczb i bez klucza.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prywatne_repo import KLUCZ_GITHUBA  # noqa: E402  (przypiety klucz serwera github.com, jedno miejsce)

GALAZ = "heatmapy"
PLIKI = ("heatmapy_stan.json", "heatmapy.json", "heat_sklad.json")
OPIS = ("# Heat mapy\n\nGałąź nadpisywana przez automat z publicznego repo `tablica-led` (zwykle commity). "
        "`heatmapy.json` czyta tablica, `heatmapy_stan.json` to pamiec automatu. Nie edytowac recznie.\n")
TOZSAMOSC = ("-c", "user.name=automat danych", "-c",
             "user.email=41898282+github-actions[bot]@users.noreply.github.com", "-c", "core.autocrlf=false")


class Blad(RuntimeError):
    pass


def git(katalog, *polecenie, srodowisko=None):
    wynik = subprocess.run(["git", *polecenie], cwd=katalog, env=srodowisko, capture_output=True, text=True,
                           errors="replace")
    if wynik.returncode != 0:
        raise Blad(f"git {polecenie[0]}: {wynik.stderr.strip()[-400:]}")
    return wynik.stdout.strip()


def srodowisko_ssh(baza: Path, klucz: str):
    srodowisko = dict(os.environ)
    if klucz:
        plik, znane = baza / "klucz", baza / "known_hosts"
        plik.write_bytes((klucz.replace("\r", "").strip() + "\n").encode("ascii"))
        plik.chmod(0o600)
        znane.write_text(KLUCZ_GITHUBA, encoding="ascii", newline="\n")
        srodowisko["GIT_SSH_COMMAND"] = (f'ssh -i "{plik.as_posix()}" -o IdentitiesOnly=yes -o BatchMode=yes '
                                         f'-o StrictHostKeyChecking=yes -o UserKnownHostsFile="{znane.as_posix()}"')
    return srodowisko


def pobierz(adres, cel: Path, klucz=""):
    """Klon gałęzi heatmapy do `cel` (zostaje repozytorium git). Zwraca True, gdy gałąź istniala, False przy pierwszym
    przebiegu (pusty katalog z repo git). Blad dostepu to wyjątek: pusty stan nie moze udawac braku gałęzi."""
    if cel.exists() and any(cel.iterdir()):
        raise Blad(f"katalog {cel} nie jest pusty")
    with tempfile.TemporaryDirectory() as t:
        srodowisko = srodowisko_ssh(Path(t), klucz)
        wynik = git(".", "ls-remote", "--heads", adres, GALAZ, srodowisko=srodowisko)  # blad sieci/klucza: wyjatek
        istnieje = bool(wynik.strip())
        if istnieje:
            git(".", "clone", "-q", "--depth=1", "--branch", GALAZ, adres, str(cel), srodowisko=srodowisko)
        else:
            cel.mkdir(parents=True, exist_ok=True)
            git(cel, "init", "-q")
            git(cel, "symbolic-ref", "HEAD", f"refs/heads/{GALAZ}")
            git(cel, "remote", "add", "origin", adres)
    return istnieje


def zapisz(katalog: Path, adres, klucz=""):
    """Commit zmienionych plikow i push bez --force. Zwraca liste zapisanych plikow (puste: bez zmian)."""
    if not (katalog / "heatmapy_stan.json").is_file():
        raise Blad("brak heatmapy_stan.json: nie zapisuje")
    if not (katalog / ".git").exists():
        raise Blad("katalog nie pochodzi z `pobierz`")
    with tempfile.TemporaryDirectory() as t:
        srodowisko = srodowisko_ssh(Path(t), klucz)
        (katalog / "README.md").write_text(OPIS, encoding="utf-8", newline="\n")
        git(katalog, "add", "README.md", *[p for p in PLIKI if (katalog / p).is_file()])
        zmienione = git(katalog, "diff", "--cached", "--name-only").splitlines()
        if not zmienione:
            return []
        git(katalog, *TOZSAMOSC, "commit", "-q", "-m", "heatmapy " + datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%MZ"))
        git(katalog, "push", "-q", adres, f"HEAD:refs/heads/{GALAZ}", srodowisko=srodowisko)  # bez --force
        return zmienione


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("komenda", choices=["pobierz", "zapisz"])
    parser.add_argument("katalog", type=Path)
    parser.add_argument("--adres", required=True)
    a = parser.parse_args(argv)
    klucz = os.environ.get("DANE_DEPLOY_KEY", "").strip()
    try:
        if not klucz:
            raise Blad("brak sekretu DANE_DEPLOY_KEY")
        if a.komenda == "pobierz":
            tekst = "Pamiec heat map pobrana." if pobierz(a.adres, a.katalog, klucz) else \
                "Gałęzi heatmapy jeszcze nie ma: pierwszy przebieg."
        else:
            zapisane = zapisz(a.katalog, a.adres, klucz)
            tekst = f"Zapisane w prywatnym repo (gałąź {GALAZ}): {', '.join(zapisane) or 'bez zmian'}."
    except (Blad, OSError, UnicodeEncodeError) as e:
        print("::error title=Prywatne repo (heatmapy)::" + f"{a.komenda}: "
              + str(e).replace("%", "%25").replace("\r", "").replace("\n", "%0A"))
        return 1
    print(f"::notice title=Prywatne repo (heatmapy)::{tekst}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
