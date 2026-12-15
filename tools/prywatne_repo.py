"""Stan automatu w prywatnym repo (docs/10_prywatne_repo.md, N1 etap 2, docs/n1/).

    python tools/prywatne_repo.py pobierz  build/stan --adres git@github.com:KONTO/tablica-led-dane.git
    python tools/prywatne_repo.py zapisz   build/stan --adres ...
    python tools/prywatne_repo.py publikuj build/stan --adres ...
    python tools/prywatne_repo.py kopia    build/stan --adres ...

Układ prywatnego repo:
  stan   pamięć automatu (stan.json, historia/, dane.json, kalendarz.json) jako zwykłe commity. Zapisywana
         BEZ --force (tylko dopisanie na końcu), więc nic jej nie nadpisze ani nie zgubi.
  main   to, co czyta tablica i symulator z tokenem przez Contents API bez ref: dane.json i kalendarz.json
         (PLIKI_TABLICY) i README. Jeden nadpisywany commit (--force). Stanu tam nie ma.
  kopie  raz na dobę zwykły commit z całym stanem (dodatkowa kopia, też bez --force).
Gałęzi spolki i heatmapy (osobne automaty, tablica czyta je z ?ref=) ani archiwum-dane i nagrania ten program
nie dotyka.

Klucz zapisu (klucz wdrożeniowy SSH tylko do prywatnego repo) przychodzi w zmiennej DANE_DEPLOY_KEY
z GitHub Secrets. Brak klucza, błąd klonu, brak albo uszkodzony stan.json i każdy inny błąd to kod 1
(fail closed): pusty stan nie może nadpisać szczytów ani historii. Dzienniki przebiegów są publiczne:
nie wypisujemy tu żadnych liczb z danych ani klucza.
"""
import argparse
import json
import os
import shutil
import stat
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

# Klucz serwera github.com (https://api.github.com/meta, odcisk SHA256 +DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU).
# Przypięty, żeby klient SSH nie zaufał obcemu serwerowi.
KLUCZ_GITHUBA = "github.com ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOMqqnkVzrm0SdG6UOoqKLsabgH5C9okWi0dh2l9GKJl\n"
# Pliki na main prywatnego repo: adresy w firmware/src/tablica/siec.cpp i firmware/logika/pliki_dodatkowe.h
# (pilnuje tego pipeline/testy/test_n1_firmware.py). dane.json jest obowiązkowy.
PLIKI_TABLICY = ("dane.json", "kalendarz.json")
OPIS_MAIN = ("# Dane tablicy LED\n\nTo repo zapisuje automat z publicznego repo `tablica-led`. Gałąź main (jeden "
             "nadpisywany commit): dane.json i kalendarz.json dla tablicy. Stan automatu leży na gałęzi `stan`, "
             "kopie dobowe na `kopie`. Nie edytować ręcznie.\n")
OPIS_STAN = ("# Stan automatu tablicy LED\n\nZwykłe commity automatu z publicznego repo `tablica-led` "
             "(bez nadpisywania). Nie edytować ręcznie.\n")
TOZSAMOSC = ("-c", "user.name=automat danych", "-c",
             "user.email=41898282+github-actions[bot]@users.noreply.github.com", "-c", "core.autocrlf=false")
BEZ_TMP = ("--", ".", ":(exclude)*.tmp")


class Blad(RuntimeError):
    pass


def git(katalog, *polecenie, srodowisko=None, bajty=False):
    wynik = subprocess.run(["git", *polecenie], cwd=katalog, env=srodowisko, capture_output=True)
    if wynik.returncode != 0:
        raise Blad(f"git {polecenie[0]}: {wynik.stderr.decode('utf-8', 'replace').strip()[-600:]}")
    return wynik.stdout if bajty else wynik.stdout.decode("utf-8", "replace").strip()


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


def usun(sciezka: Path):
    """Kasuje plik albo katalog, także z plikami tylko do odczytu (obiekty git na Windowsie)."""
    def zapisywalne(f, s, _):
        os.chmod(s, stat.S_IWRITE)
        f(s)
    if sciezka.is_dir():
        shutil.rmtree(sciezka, onerror=zapisywalne)
    elif sciezka.exists():
        sciezka.unlink()


def galezie(adres, srodowisko):
    """Gałęzie prywatnego repo (nazwa: commit). Błąd sieci, klucza albo adresu to wyjątek."""
    wynik = git(".", "ls-remote", "--heads", adres, srodowisko=srodowisko)
    return {l.split()[1].removeprefix("refs/heads/"): l.split()[0] for l in wynik.splitlines() if l.strip()}


def czytelny_obiekt(tekst):
    try:
        return isinstance(json.loads(tekst), dict)
    except (ValueError, TypeError):
        return False


def czytelny_plik(plik: Path):
    try:
        return czytelny_obiekt(plik.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError):
        return False


def poprzedni_stan_czytelny(katalog: Path):
    try:
        return czytelny_obiekt(git(katalog, "show", "HEAD~1:stan.json"))
    except Blad:
        return False


def klonuj(adres, galaz, cel, srodowisko):
    # Dwa commity: pipeline/stan.py bierze poprzedni, gdy najnowszy stan.json jest uszkodzony (audyt 12.2026, B3).
    git(".", "clone", "-q", "--depth=2", "--branch", galaz, "-c", "core.autocrlf=false", adres, str(cel),
        srodowisko=srodowisko)


def pobierz(adres: str, cel: Path, klucz: str = ""):
    """Stan z prywatnego repo do katalogu cel. Źródłem jest ta z gałęzi "stan" i "main", która ma stan.json
    i nowszy commit: po wdrożeniu stan.json jest tylko na "stan"; na "main" jest przy pierwszym wdrożeniu
    i po cofnięciu (stary automat znowu tam pisze, a "stan" zostaje stary). Katalog cel zawsze dopisuje
    do historii "stan", jeśli ta gałąź istnieje. Każdy błąd to wyjątek: automat nie rusza z pustym stanem.
    Zwraca nazwę gałęzi, z której wzięto stan."""
    if cel.exists() and any(cel.iterdir()):
        raise Blad(f"katalog {cel} nie jest pusty")
    with tempfile.TemporaryDirectory() as t:
        baza = Path(t)
        srodowisko = srodowisko_ssh(baza, klucz)
        istniejace = galezie(adres, srodowisko)
        kandydaci = []
        for galaz in ("stan", "main"):
            if galaz not in istniejace:
                continue
            klon = baza / galaz
            klonuj(adres, galaz, klon, srodowisko)
            if (klon / "stan.json").is_file():
                kandydaci.append((int(git(klon, "log", "-1", "--format=%ct")), galaz == "stan", galaz))
        if not kandydaci:
            raise Blad("w prywatnym repo nie ma stan.json ani na gałęzi stan, ani na main: nie zaczynam z pustym stanem")
        zrodlo = max(kandydaci)[2]
        klonuj(adres, "stan" if "stan" in istniejace else "main", cel, srodowisko)
        if zrodlo == "main" and "stan" in istniejace:
            for p in cel.iterdir():
                if p.name != ".git":
                    usun(p)
            for p in (baza / "main").iterdir():
                if p.name != ".git":
                    shutil.copytree(p, cel / p.name) if p.is_dir() else shutil.copy2(p, cel / p.name)
        if not czytelny_plik(cel / "stan.json") and not (zrodlo == "stan" and poprzedni_stan_czytelny(cel)):
            usun(cel)
            raise Blad("stan.json w prywatnym repo jest uszkodzony i nie ma czytelnej poprzedniej wersji")
    return zrodlo


def zapisz(stan: Path, adres: str, klucz: str = ""):
    """Stan na gałąź stan (zwykły commit, bez --force). stan musi pochodzić z pobierz(). Zwraca True, gdy
    powstał nowy commit."""
    if not czytelny_plik(stan / "stan.json"):
        raise Blad("stan.json jest nieczytelny albo go brak: nie zapisuję")
    if not czytelny_plik(stan / "dane.json"):
        raise Blad("dane.json jest nieczytelny albo go brak: nie zapisuję")
    if not (stan / ".git").is_dir():
        raise Blad("katalog stanu nie pochodzi z `pobierz`")
    with tempfile.TemporaryDirectory() as t:
        srodowisko = srodowisko_ssh(Path(t), klucz)
        if git(stan, "rev-parse", "--abbrev-ref", "HEAD") != "stan":
            git(stan, "checkout", "-q", "--orphan", "stan")  # pierwsze wdrożenie: z main, pliki zostają
        (stan / "README.md").write_text(OPIS_STAN, encoding="utf-8", newline="\n")
        git(stan, "add", "-A", *BEZ_TMP)
        nowy = bool(git(stan, "diff", "--cached", "--name-only"))
        if nowy:
            git(stan, *TOZSAMOSC, "commit", "-q", "-m", "stan " + datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%MZ"))
        git(stan, "push", "-q", adres, "HEAD:refs/heads/stan", srodowisko=srodowisko)  # bez --force
        return nowy


def publikuj(stan: Path, adres: str, klucz: str = ""):
    """Pliki dla tablicy na main prywatnego repo jednym commitem (--force). Gdy w stanie nie ma czytelnego
    kalendarz.json, zostaje ten, który jest teraz na main: tablica nie może go stracić. Zwraca listę plików."""
    if not czytelny_plik(stan / "dane.json"):
        raise Blad("dane.json jest nieczytelny albo go brak: nie publikuję")
    with tempfile.TemporaryDirectory() as t:
        baza = Path(t)
        srodowisko = srodowisko_ssh(baza, klucz)
        repo = baza / "main"
        repo.mkdir()
        git(repo, "init", "-q")
        git(repo, "symbolic-ref", "HEAD", "refs/heads/main")
        brakuje = []
        for nazwa in PLIKI_TABLICY:
            if czytelny_plik(stan / nazwa):
                shutil.copy2(stan / nazwa, repo / nazwa)
            else:
                brakuje.append(nazwa)
        if brakuje and "main" in galezie(adres, srodowisko):
            git(repo, "fetch", "-q", "--depth=1", adres, "refs/heads/main", srodowisko=srodowisko)
            obecne = git(repo, "ls-tree", "--name-only", "FETCH_HEAD").split()
            for nazwa in brakuje:
                if nazwa in obecne:
                    (repo / nazwa).write_bytes(git(repo, "show", f"FETCH_HEAD:{nazwa}", bajty=True))
        (repo / "README.md").write_text(OPIS_MAIN, encoding="utf-8", newline="\n")
        git(repo, "add", "-A")
        pliki = sorted(git(repo, "ls-files").split())
        git(repo, *TOZSAMOSC, "commit", "-q", "-m", "dane")
        git(repo, "push", "-q", "--force", adres, "HEAD:refs/heads/main", srodowisko=srodowisko)
        return pliki


def kopia_dobowa(stan: Path, adres: str, klucz: str = "", teraz=None):
    """Raz na dobę (data UTC) zwykły commit z całym stanem na gałęzi kopie, bez --force.
    Zwraca True, gdy dopisano commit, False gdy dzisiejszy już jest."""
    teraz = teraz or datetime.now(timezone.utc)
    if not czytelny_plik(stan / "stan.json"):
        raise Blad("stan.json jest nieczytelny albo go brak: nie robię kopii")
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
    parser.add_argument("komenda", choices=["pobierz", "zapisz", "publikuj", "kopia"])
    parser.add_argument("stan", type=Path, help="katalog stanu (dla pobierz: nieistniejący albo pusty)")
    parser.add_argument("--adres", required=True, help="adres prywatnego repo")
    a = parser.parse_args()
    klucz = os.environ.get("DANE_DEPLOY_KEY", "").strip()
    try:
        if not klucz:
            raise Blad("brak sekretu DANE_DEPLOY_KEY")
        if a.komenda == "pobierz":
            zrodlo = pobierz(a.adres, a.stan, klucz)
            tekst = f"Stan pobrany z prywatnego repo (gałąź {zrodlo})."
            if zrodlo != "stan":
                tekst += " Pierwszy przebieg po wdrożeniu: stan trafi na gałąź stan przy zapisie."
            if not czytelny_plik(a.stan / "stan.json"):
                print("::warning title=Prywatne repo::Najnowszy stan.json jest uszkodzony, automat weźmie poprzednią wersję.")
        elif a.komenda == "zapisz":
            tekst = ("Zapisane w prywatnym repo (gałąź stan)." if zapisz(a.stan, a.adres, klucz)
                     else "Gałąź stan bez zmian.")
        elif a.komenda == "publikuj":
            pliki = publikuj(a.stan, a.adres, klucz)
            tekst = f"Dla tablicy na main prywatnego repo: {', '.join(pliki)}."
            for nazwa in PLIKI_TABLICY:
                if nazwa not in pliki:
                    print(f"::warning title=Prywatne repo::Na main nie ma pliku {nazwa}: tablica dostanie 404.")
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
