"""Stan automatu w prywatnym repo (docs/10_prywatne_repo.md, N1 etap 2, docs/n1/).

    python tools/prywatne_repo.py pobierz build/stan --adres git@github.com:KONTO/tablica-led-dane.git
    python tools/prywatne_repo.py zapisz  build/stan --adres ...
    python tools/prywatne_repo.py kopia   build/stan --adres ...

Układ prywatnego repo:
  stan   pamięć automatu (stan.json, historia/, dane.json) jako zwykłe commity. Zapisywana BEZ --force
         (tylko dopisanie na końcu), więc nic jej nie nadpisze ani nie zgubi.
  main   tylko dane.json i README, jeden nadpisywany commit (--force). Stąd czyta tablica. To kopia
         publikowanego pliku: stan na niej nie leży, więc nadpisanie main niczego nie gubi.
  kopie  raz na dobę zwykły commit z całym stanem (dodatkowa kopia, też bez --force).

Klucz zapisu (klucz wdrożeniowy SSH tylko do prywatnego repo) przychodzi w zmiennej DANE_DEPLOY_KEY
z GitHub Secrets. Brak klucza, błąd klonu, brak albo uszkodzony stan.json i każdy inny błąd to kod 1
(fail closed): przebieg robi się czerwony i niczego nie zapisuje, więc pusty stan nie nadpisze szczytów
ani historii. Dzienniki przebiegów są publiczne: nie wypisujemy tu żadnych liczb ani klucza.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

# Klucz serwera github.com (https://api.github.com/meta, odcisk SHA256 +DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU).
# Przypięty, żeby klient SSH nie zaufał obcemu serwerowi.
KLUCZ_GITHUBA = "github.com ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOMqqnkVzrm0SdG6UOoqKLsabgH5C9okWi0dh2l9GKJl\n"
OPIS_MAIN = ("# Dane tablicy LED\n\nTo repo nadpisuje automat z publicznego repo `tablica-led` (gałąź main: jeden commit "
             "z dane.json). Stan automatu leży na gałęzi `stan`, kopie dobowe na `kopie`. Nie edytować ręcznie.\n")
OPIS_STAN = ("# Stan automatu tablicy LED\n\nZwykłe commity automatu z publicznego repo `tablica-led` "
             "(bez --force). Nie edytować ręcznie.\n")
TOZSAMOSC = ("-c", "user.name=automat danych", "-c",
             "user.email=41898282+github-actions[bot]@users.noreply.github.com", "-c", "core.autocrlf=false")
BEZ_TMP = ("--", ".", ":(exclude)*.tmp")


class Blad(RuntimeError):
    pass


def git(katalog, *polecenie, srodowisko=None):
    wynik = subprocess.run(["git", *polecenie], cwd=katalog, env=srodowisko, capture_output=True, text=True,
                           errors="replace")
    if wynik.returncode != 0:
        raise Blad(f"git {polecenie[0]}: {wynik.stderr.strip()[-600:]}")
    return wynik.stdout.strip()


def srodowisko_ssh(baza: Path, klucz: str):
    srodowisko = dict(os.environ)
    if klucz:
        plik, znane = baza / "klucz", baza / "known_hosts"
        # OpenSSH wymaga końców linii LF i znaku nowej linii na końcu klucza.
        plik.write_bytes((klucz.replace("\r", "").strip() + "\n").encode("ascii"))
        plik.chmod(0o600)
        znane.write_text(KLUCZ_GITHUBA, encoding="ascii", newline="\n")
        srodowisko["GIT_SSH_COMMAND"] = (f'ssh -i "{plik.as_posix()}" -o IdentitiesOnly=yes -o BatchMode=yes '
                                         f'-o StrictHostKeyChecking=yes -o UserKnownHostsFile="{znane.as_posix()}"')
    return srodowisko


def galezie(adres, srodowisko):
    """Gałęzie prywatnego repo (nazwa: commit). Błąd sieci, klucza albo adresu to wyjątek."""
    wynik = git(".", "ls-remote", "--heads", adres, srodowisko=srodowisko)
    return {l.split()[1].removeprefix("refs/heads/"): l.split()[0] for l in wynik.splitlines() if l.strip()}


def wczytaj_stan(katalog: Path):
    plik = katalog / "stan.json"
    try:
        dane = json.loads(plik.read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        raise Blad(f"stan.json w prywatnym repo jest nieczytelny albo go brak ({type(e).__name__})")
    if not isinstance(dane, dict):
        raise Blad("stan.json w prywatnym repo ma zły układ")


def pobierz(adres: str, cel: Path, klucz: str = ""):
    """Klon stanu z prywatnego repo do katalogu cel (gałąź stan; gdy jej jeszcze nie ma, jednorazowo main
    z poprzedniego układu). Każdy błąd to wyjątek: automat nie może ruszyć z pustym stanem. Zwraca nazwę gałęzi."""
    if cel.exists() and any(cel.iterdir()):
        raise Blad(f"katalog {cel} nie jest pusty")
    with tempfile.TemporaryDirectory() as t:
        srodowisko = srodowisko_ssh(Path(t), klucz)
        istniejace = galezie(adres, srodowisko)
        galaz = "stan" if "stan" in istniejace else "main" if "main" in istniejace else None
        if galaz is None:
            raise Blad("w prywatnym repo nie ma ani gałęzi stan, ani main: nie zaczynam z pustym stanem")
        git(".", "clone", "-q", "--depth=1", "--branch", galaz, "-c", "core.autocrlf=false", adres, str(cel),
            srodowisko=srodowisko)
    wczytaj_stan(cel)
    return galaz


def zapisz(stan: Path, adres: str, klucz: str = ""):
    """Stan na gałąź stan (zwykły commit, bez --force), potem dane.json na main (jeden commit, --force).
    stan musi pochodzić z pobierz(). Zwraca listę plików opublikowanych na main."""
    if not (stan / "dane.json").is_file():
        raise Blad(f"brak {stan / 'dane.json'}")
    wczytaj_stan(stan)
    json.loads((stan / "dane.json").read_text(encoding="utf-8"))
    with tempfile.TemporaryDirectory() as t:
        baza = Path(t)
        srodowisko = srodowisko_ssh(baza, klucz)
        if git(stan, "rev-parse", "--abbrev-ref", "HEAD") != "stan":
            git(stan, "checkout", "-q", "--orphan", "stan")  # jednorazowa migracja z main, pliki zostają
        (stan / "README.md").write_text(OPIS_STAN, encoding="utf-8", newline="\n")
        git(stan, "add", "-A", *BEZ_TMP)
        if git(stan, "diff", "--cached", "--name-only"):
            git(stan, *TOZSAMOSC, "commit", "-q", "-m", "stan " + datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%MZ"))
        git(stan, "push", "-q", adres, "HEAD:refs/heads/stan", srodowisko=srodowisko)  # bez --force
        repo = baza / "main"
        repo.mkdir()
        shutil.copy2(stan / "dane.json", repo / "dane.json")
        (repo / "README.md").write_text(OPIS_MAIN, encoding="utf-8", newline="\n")
        git(repo, "init", "-q")
        git(repo, "symbolic-ref", "HEAD", "refs/heads/main")
        git(repo, "add", "-A")
        git(repo, *TOZSAMOSC, "commit", "-q", "-m", "dane")
        git(repo, "push", "-q", "--force", adres, "HEAD:refs/heads/main", srodowisko=srodowisko)
        return ["README.md", "dane.json"]


def kopia_dobowa(stan: Path, adres: str, klucz: str = "", teraz=None):
    """Raz na dobę (data UTC) zwykły commit z całym stanem na gałęzi kopie, bez --force.
    Zwraca True, gdy dopisano commit, False gdy dzisiejszy już jest."""
    teraz = teraz or datetime.now(timezone.utc)
    with tempfile.TemporaryDirectory() as t:
        baza = Path(t)
        srodowisko = srodowisko_ssh(baza, klucz)
        repo = baza / "kopie"
        repo.mkdir()
        git(repo, "init", "-q")
        git(repo, "symbolic-ref", "HEAD", "refs/heads/kopie")
        if "kopie" in galezie(adres, srodowisko):
            git(repo, "fetch", "-q", "--depth=1", adres, "refs/heads/kopie", srodowisko=srodowisko)
            ostatnia = datetime.fromisoformat(git(repo, "log", "-1", "--format=%cI", "FETCH_HEAD")).astimezone(timezone.utc)
            if ostatnia.date() == teraz.date():
                return False
            git(repo, "reset", "-q", "--soft", "FETCH_HEAD")
        for p in Path(stan).iterdir():
            if p.name == ".git" or p.name.endswith(".tmp"):
                continue
            shutil.copytree(p, repo / p.name) if p.is_dir() else shutil.copy2(p, repo / p.name)
        git(repo, "add", "-A")
        srodowisko_commit = dict(srodowisko, GIT_COMMITTER_DATE=teraz.isoformat(), GIT_AUTHOR_DATE=teraz.isoformat())
        git(repo, *TOZSAMOSC, "commit", "-q", "--allow-empty", "-m", "kopia " + teraz.strftime("%Y-%m-%d"),
            srodowisko=srodowisko_commit)
        git(repo, "push", "-q", adres, "HEAD:refs/heads/kopie", srodowisko=srodowisko)  # bez --force
        return True


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("komenda", choices=["pobierz", "zapisz", "kopia"])
    parser.add_argument("stan", type=Path, help="katalog stanu (dla pobierz: nieistniejący albo pusty)")
    parser.add_argument("--adres", required=True, help="adres prywatnego repo")
    a = parser.parse_args()
    klucz = os.environ.get("DANE_DEPLOY_KEY", "").strip()
    try:
        if not klucz:
            raise Blad("brak sekretu DANE_DEPLOY_KEY")
        if a.komenda == "pobierz":
            galaz = pobierz(a.adres, a.stan, klucz)
            tekst = f"Stan pobrany z prywatnego repo (gałąź {galaz})."
            if galaz != "stan":
                tekst += " Pierwszy przebieg po wdrożeniu: gałąź stan powstanie przy zapisie."
        elif a.komenda == "zapisz":
            pliki = zapisz(a.stan, a.adres, klucz)
            tekst = f"Zapisane w prywatnym repo: stan (gałąź stan) i {len(pliki)} pliki na main ({', '.join(pliki)})."
        else:
            tekst = ("Dopisano dobową kopię (gałąź kopie)." if kopia_dobowa(a.stan, a.adres, klucz)
                     else "Dobowa kopia (gałąź kopie) z dzisiaj już jest.")
    except (Blad, OSError, UnicodeEncodeError) as e:
        # Adnotacja widoczna na stronie przebiegu.
        print("::error title=Prywatne repo::" + f"{a.komenda}: "
              + str(e).replace("%", "%25").replace("\r", "").replace("\n", "%0A"))
        sys.exit(1)
    # Adnotacje widać na stronie przebiegu (także bez logowania): potwierdzenie bez żadnych liczb z danych.
    print(f"::notice title=Prywatne repo::{tekst}")


if __name__ == "__main__":
    main()
