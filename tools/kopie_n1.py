"""N1, etap 1: bezpieczne kopie przed przeniesieniem stanu automatu do prywatnego repo (docs/n1/).

    python tools/kopie_n1.py kopie --adres git@github.com:KONTO/tablica-led-dane.git
    python tools/kopie_n1.py przywroc --adres git@github.com:KONTO/tablica-led-dane.git

Uruchamia to tylko workflow "kopie-n1" (i "przywroc-dane-n1"), bo tylko GitHub Actions ma sekret
DANE_DEPLOY_KEY (klucz wdrożeniowy SSH do prywatnego repo). Dzienniki są publiczne: nie wypisujemy
treści stanu ani klucza, tylko liczniki, skróty i numery commitów.

kopie (nic nie nadpisuje, żadnego --force, nie dotyka main prywatnego repo ani gałęzi dane):
  1.1 stan.json na origin/dane i w prywatnym repo ma ten sam sha256 (inaczej błąd i nic się nie zapisuje),
  1.3 gałąź archiwum-dane w prywatnym repo = pełna historia origin/dane,
  1.4 gałąź nagrania w prywatnym repo = pełne nagrania z origin/main (pipeline/testy/nagrania, tests/f8).
Każdy błąd kończy program kodem 1 (fail closed).

przywroc (wycofanie N1): kopiuje stan z prywatnego repo z powrotem na gałąź dane publicznego repo
jednym zwykłym commitem (bez --force). Źródłem jest ta z gałęzi "stan" i "main" prywatnego repo, która
ma stan.json i nowszy commit (po etapie 2 stan.json jest tylko na "stan"; po cofnięciu etapu 2 stary
automat znowu pisze go na "main", a gałąź "stan" zostaje ze starą zawartością). Razem ze stanem wraca
kalendarz.json i pamięć kalendarza (pole "kalendarz" w stan.json).
"""
import argparse
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from prywatne_repo import KLUCZ_GITHUBA  # noqa: E402  (ten sam przypięty klucz serwera github.com)

# Jedyne gałęzie prywatnego repo, które program wolno zapisać (main i dane są poza zasięgiem).
DOZWOLONE = {"refs/heads/archiwum-dane", "refs/heads/nagrania"}
SCIEZKI_NAGRAN = ("pipeline/testy/nagrania", "tests/f8")
TOZSAMOSC = ("-c", "user.name=automat danych", "-c",
             "user.email=41898282+github-actions[bot]@users.noreply.github.com", "-c", "core.autocrlf=false")


class Blad(RuntimeError):
    pass


def git(katalog, *polecenie, srodowisko=None, bajty=False):
    wynik = subprocess.run(["git", *polecenie], cwd=katalog, env=srodowisko, capture_output=True)
    if wynik.returncode != 0:
        raise Blad(f"git {polecenie[0]}: " + wynik.stderr.decode("utf-8", "replace").strip()[-600:])
    return wynik.stdout if bajty else wynik.stdout.decode("utf-8", "replace").strip()


def srodowisko_ssh(baza: Path, klucz: str):
    """Środowisko z kluczem SSH i przypiętym known_hosts. Bez klucza (testy na lokalnych repo) zwykłe."""
    srodowisko = dict(os.environ)
    if klucz:
        plik, znane = baza / "klucz", baza / "known_hosts"
        plik.write_bytes((klucz.replace("\r", "").strip() + "\n").encode("ascii"))
        plik.chmod(0o600)
        znane.write_text(KLUCZ_GITHUBA, encoding="ascii", newline="\n")
        srodowisko["GIT_SSH_COMMAND"] = (f'ssh -i "{plik.as_posix()}" -o IdentitiesOnly=yes -o BatchMode=yes '
                                         f'-o StrictHostKeyChecking=yes -o UserKnownHostsFile="{znane.as_posix()}"')
    return srodowisko


def sha_pliku(bajty: bytes):
    return hashlib.sha256(bajty).hexdigest()


def zdalna_galaz(adres, galaz, srodowisko):
    """Numer commitu gałęzi w prywatnym repo albo None, gdy gałęzi nie ma. Błąd sieci lub klucza to wyjątek."""
    wynik = git(".", "ls-remote", "--heads", adres, f"refs/heads/{galaz}", srodowisko=srodowisko)
    return wynik.split()[0] if wynik else None


def sklonuj(adres, galaz, cel: Path, srodowisko):
    if zdalna_galaz(adres, galaz, srodowisko) is None:
        raise Blad(f"w prywatnym repo nie ma gałęzi {galaz}")
    git(".", "clone", "-q", "--depth=1", "--branch", galaz, adres, str(cel), srodowisko=srodowisko)


def wyslij(repo, zrodlo, cel, adres, srodowisko):
    """git push BEZ --force, tylko na dozwoloną gałąź."""
    if cel not in DOZWOLONE:
        raise Blad(f"zapis na {cel} jest zabroniony")
    if zrodlo.startswith("+") or cel.startswith("+"):
        raise Blad("wymuszony zapis jest zabroniony")
    git(repo, "push", "-q", adres, f"{zrodlo}:{cel}", srodowisko=srodowisko)


def sprawdz_zgodnosc_stanu(repo, adres, srodowisko, baza: Path, proby=3, pauza=20):
    """1.1: stan.json z origin/dane i z main prywatnego repo ma ten sam sha256. Automat może zapisać
    któryś z nich między odczytami, więc kilka prób z odświeżeniem origin/dane."""
    ostatni = ""
    for nr in range(1, proby + 1):
        git(repo, "fetch", "-q", "origin", "+refs/heads/dane:refs/remotes/origin/dane")
        a = sha_pliku(git(repo, "show", "refs/remotes/origin/dane:stan.json", bajty=True))
        klon = baza / f"prywatne-{nr}"
        sklonuj(adres, "main", klon, srodowisko)
        if not (klon / "stan.json").is_file() and zdalna_galaz(adres, "stan", srodowisko):
            raise Blad("etap 2 jest już wdrożony (stan jest na gałęzi stan): kopie etapu 1 robi się tylko przed nim")
        try:  # z obiektu git, nie z pliku: Windows mógłby zamienić końce linii
            b = sha_pliku(git(klon, "show", "HEAD:stan.json", bajty=True))
        except Blad:
            raise Blad("w main prywatnego repo nie ma stan.json")
        if a == b:
            return a
        ostatni = f"{a[:12]} (origin/dane) a {b[:12]} (prywatne)"
        if nr < proby:
            time.sleep(pauza)
    raise Blad(f"stan.json różni się między origin/dane a prywatnym repo: {ostatni}")


def archiwum_dane(repo, adres, srodowisko):
    """1.3: pełna historia origin/dane na gałęzi archiwum-dane."""
    sha = git(repo, "rev-parse", "refs/remotes/origin/dane")
    ile = int(git(repo, "rev-list", "--count", sha))
    wyslij(repo, sha, "refs/heads/archiwum-dane", adres, srodowisko)
    if zdalna_galaz(adres, "archiwum-dane", srodowisko) != sha:
        raise Blad("po zapisie archiwum-dane wskazuje inny commit niż origin/dane")
    return ile, sha


def nagrania(repo, adres, srodowisko, baza: Path):
    """1.4: pełne nagrania z origin/main na gałęzi nagrania, jednym commitem; gdy gałąź już jest,
    zwykły commit na jej końcu (tylko gdy coś się zmieniło), bez --force."""
    zrodlo = git(repo, "rev-parse", "refs/remotes/origin/main")
    tar_bajty = git(repo, "archive", "--format=tar", zrodlo, "--", *SCIEZKI_NAGRAN, bajty=True)
    cel = baza / "nagrania"
    istnieje = zdalna_galaz(adres, "nagrania", srodowisko) is not None
    if istnieje:
        sklonuj(adres, "nagrania", cel, srodowisko)
        for p in cel.iterdir():
            if p.name != ".git":
                shutil.rmtree(p) if p.is_dir() else p.unlink()
    else:
        cel.mkdir()
        git(cel, "init", "-q")
        git(cel, "symbolic-ref", "HEAD", "refs/heads/nagrania")
    with tarfile.open(fileobj=io.BytesIO(tar_bajty)) as tar:
        pliki = [m for m in tar.getmembers() if m.isfile()]
        for sciezka in SCIEZKI_NAGRAN:
            if not any(m.name.startswith(sciezka + "/") for m in pliki):
                raise Blad(f"w origin/main nie ma plików w {sciezka}")
        tar.extractall(cel, filter="data")
    git(cel, "add", "-A")
    zmiany = git(cel, "status", "--porcelain")
    if istnieje and not zmiany:
        return len(pliki), git(cel, "rev-parse", "HEAD"), False
    git(cel, *TOZSAMOSC, "commit", "-q", "-m", f"Nagrania testowe z main {zrodlo[:12]}")
    wyslij(cel, "HEAD", "refs/heads/nagrania", adres, srodowisko)
    sha = git(cel, "rev-parse", "HEAD")
    if zdalna_galaz(adres, "nagrania", srodowisko) != sha:
        raise Blad("po zapisie nagrania wskazuje inny commit")
    return len(pliki), sha, True


def kopie(repo, adres, klucz, proby=3, pauza=20):
    """Zwraca linie podsumowania (bez treści stanu)."""
    with tempfile.TemporaryDirectory() as t:
        baza = Path(t)
        srodowisko = srodowisko_ssh(baza, klucz)
        if git(repo, "rev-parse", "--is-shallow-repository") != "false":
            raise Blad("repo jest płytkie: potrzebna pełna historia (fetch-depth: 0)")
        sha = sprawdz_zgodnosc_stanu(repo, adres, srodowisko, baza, proby, pauza)
        linie = [f"1.1 stan.json zgodny: origin/dane i prywatne repo, sha256 {sha[:16]}..."]
        ile, wierzcholek = archiwum_dane(repo, adres, srodowisko)
        linie.append(f"1.3 gałąź archiwum-dane: {ile} commitów, wierzchołek {wierzcholek[:12]}")
        plikow, sha_n, nowy = nagrania(repo, adres, srodowisko, baza)
        linie.append(f"1.4 gałąź nagrania: {plikow} plików, commit {sha_n[:12]}"
                     + ("" if nowy else " (bez zmian, już aktualna)"))
        linie.append("Pominięte: docs/08_dzienne_10y.md (nie jest w git, dojdzie osobno). "
                     "Nie dotknięto main prywatnego repo ani gałęzi dane.")
        return linie


def najswiezsze_zrodlo(adres, srodowisko, baza: Path):
    """(gałąź, klon) z nowszym stan.json w prywatnym repo: "stan" (układ etapu 2) albo "main" (stary układ).
    Przy równym czasie commitu wygrywa "stan"."""
    kandydaci = []
    for galaz in ("stan", "main"):
        if zdalna_galaz(adres, galaz, srodowisko) is None:
            continue
        klon = baza / f"zrodlo-{galaz}"
        sklonuj(adres, galaz, klon, srodowisko)
        if (klon / "stan.json").is_file():
            kandydaci.append((int(git(klon, "log", "-1", "--format=%ct")), galaz == "stan", galaz, klon))
    if not kandydaci:
        raise Blad("w prywatnym repo nie ma stan.json ani na gałęzi stan, ani na main")
    return max(kandydaci)[2:]


def przywroc(repo, adres, klucz):
    """Wycofanie N1: stan z prywatnego repo (nowsza z gałęzi stan i main) na gałąź dane, zwykły commit."""
    with tempfile.TemporaryDirectory() as t:
        baza = Path(t)
        srodowisko = srodowisko_ssh(baza, klucz)
        galaz, klon = najswiezsze_zrodlo(adres, srodowisko, baza)
        try:
            json.loads((klon / "stan.json").read_text(encoding="utf-8"))
        except (OSError, ValueError) as e:
            raise Blad(f"stan.json z prywatnego repo jest nieczytelny: {type(e).__name__}")
        if git(repo, "rev-parse", "--abbrev-ref", "HEAD") != "dane":
            raise Blad("przywracanie działa tylko na wyciągniętej gałęzi dane")
        ma_kalendarz = (klon / "kalendarz.json").is_file()
        # Gdy w źródle nie ma kalendarz.json, nie kasujemy tego, co jest na dane.
        zostaja = {".git", "README.md"} | (set() if ma_kalendarz else {"kalendarz.json"})
        for p in Path(repo).iterdir():
            if p.name not in zostaja:
                shutil.rmtree(p) if p.is_dir() else p.unlink()
        for p in klon.iterdir():
            if p.name not in (".git", "README.md"):
                shutil.copytree(p, Path(repo) / p.name) if p.is_dir() else shutil.copy2(p, Path(repo) / p.name)
        git(repo, "add", "-A")
        if not git(repo, "status", "--porcelain"):
            return [f"Gałąź dane już zgodna z prywatnym repo (źródło: {galaz}), nic do zapisu."]
        teraz = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%MZ")
        git(repo, *TOZSAMOSC, "commit", "-q", "-m", f"dane przywrocone z prywatnego repo {teraz}")
        git(repo, "push", "-q", "origin", "HEAD:refs/heads/dane")  # zwykły zapis, bez --force
        kalendarz = "z kalendarzem" if ma_kalendarz else "bez kalendarz.json w źródle"
        return [f"Przywrócono stan na gałąź dane z prywatnego repo (gałąź {galaz}, {kalendarz}), commit "
                f"{git(repo, 'rev-parse', 'HEAD')[:12]}."]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("komenda", choices=["kopie", "przywroc"])
    parser.add_argument("--adres", required=True, help="adres prywatnego repo")
    parser.add_argument("--repo", default=".", help="katalog repo (domyślnie bieżący)")
    a = parser.parse_args()
    klucz = os.environ.get("DANE_DEPLOY_KEY", "").strip()
    podsumowanie = os.environ.get("GITHUB_STEP_SUMMARY")

    def zapisz(tytul, linie):
        for l in linie:
            print(l)
        if podsumowanie:
            with open(podsumowanie, "a", encoding="utf-8") as f:
                f.write(f"## {tytul}\n\n" + "\n".join(f"- {l}" for l in linie) + "\n")

    try:
        if not klucz:
            raise Blad("brak sekretu DANE_DEPLOY_KEY")
        linie = kopie(a.repo, a.adres, klucz) if a.komenda == "kopie" else przywroc(a.repo, a.adres, klucz)
    except (Blad, OSError, UnicodeEncodeError, tarfile.TarError) as e:
        tekst = str(e).replace("%", "%25").replace("\r", "").replace("\n", "%0A")
        print(f"::error title=N1 {a.komenda}::{tekst}")
        zapisz(f"N1 {a.komenda}: BŁĄD", [str(e).replace("\n", " ")])
        sys.exit(1)
    zapisz(f"N1 {a.komenda}: gotowe", linie)


if __name__ == "__main__":
    main()
