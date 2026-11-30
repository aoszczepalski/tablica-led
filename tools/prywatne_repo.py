"""Kopia danych w prywatnym repo: jeden nadpisywany commit (docs/10_prywatne_repo.md).

    python tools/prywatne_repo.py build/stan --adres git@github.com:KONTO/tablica-led-dane.git

Klucz zapisu (klucz wdrożeniowy SSH tylko do prywatnego repo) przychodzi w zmiennej DANE_DEPLOY_KEY
z GitHub Secrets. Bez niego program nic nie robi. Dzienniki przebiegów są publiczne: nie wypisujemy
tu żadnych liczb ani klucza.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

# Klucz serwera github.com (https://api.github.com/meta, odcisk SHA256 +DiY3wvvV6TuJJhbpZisF/zLDA0zPMSvHdkr4UvCOqU).
# Przypięty, żeby klient SSH nie zaufał obcemu serwerowi.
KLUCZ_GITHUBA = "github.com ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOMqqnkVzrm0SdG6UOoqKLsabgH5C9okWi0dh2l9GKJl\n"
OPIS = ("# Dane tablicy LED\n\nTo repo nadpisuje automat z publicznego repo `tablica-led` (jeden commit). "
        "Nie edytować ręcznie.\n")


def git(katalog, *polecenie, srodowisko=None):
    wynik = subprocess.run(["git", *polecenie], cwd=katalog, env=srodowisko, capture_output=True, text=True,
                           errors="replace")
    if wynik.returncode != 0:
        raise RuntimeError(f"git {polecenie[0]}: {wynik.stderr.strip()[-600:]}")


def wyslij(stan: Path, adres: str, klucz: str = ""):
    """Wypycha zawartość katalogu stanu (bez .git) jako jedyny commit gałęzi main. Zwraca listę plików."""
    if not (stan / "dane.json").is_file():
        raise RuntimeError(f"brak {stan / 'dane.json'}")
    with tempfile.TemporaryDirectory() as tymczasowy:
        baza = Path(tymczasowy)
        repo = baza / "repo"
        shutil.copytree(stan, repo, ignore=shutil.ignore_patterns(".git", "*.tmp"))
        (repo / "README.md").write_text(OPIS, encoding="utf-8", newline="\n")
        srodowisko = dict(os.environ)
        if klucz:
            plik, znane = baza / "klucz", baza / "known_hosts"
            # OpenSSH wymaga końców linii LF i znaku nowej linii na końcu klucza.
            plik.write_bytes((klucz.replace("\r", "").strip() + "\n").encode("ascii"))
            plik.chmod(0o600)
            znane.write_text(KLUCZ_GITHUBA, encoding="ascii", newline="\n")
            srodowisko["GIT_SSH_COMMAND"] = (f'ssh -i "{plik.as_posix()}" -o IdentitiesOnly=yes -o BatchMode=yes '
                                             f'-o StrictHostKeyChecking=yes -o UserKnownHostsFile="{znane.as_posix()}"')
        git(repo, "init", "-q")
        git(repo, "symbolic-ref", "HEAD", "refs/heads/main")
        git(repo, "add", "-A")
        git(repo, "-c", "user.name=automat danych", "-c",
            "user.email=41898282+github-actions[bot]@users.noreply.github.com", "commit", "-q", "-m", "dane")
        git(repo, "push", "-q", "--force", adres, "HEAD:refs/heads/main", srodowisko=srodowisko)
        return sorted(p.relative_to(repo).as_posix() for p in repo.rglob("*")
                      if p.is_file() and ".git" not in p.relative_to(repo).parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("stan", type=Path, help="katalog z dane.json i pamięcią automatu")
    parser.add_argument("--adres", required=True, help="adres prywatnego repo")
    a = parser.parse_args()
    klucz = os.environ.get("DANE_DEPLOY_KEY", "").strip()
    if not klucz:
        print("::notice title=Prywatne repo::Brak sekretu DANE_DEPLOY_KEY: kopia pominięta (etap 0 niezrobiony).")
        return
    try:
        pliki = wyslij(a.stan, a.adres, klucz)
    except (RuntimeError, OSError, UnicodeEncodeError) as e:
        # Adnotacja widoczna na stronie przebiegu.
        print("::warning title=Prywatne repo::Kopia danych nie została zapisana: "
              + str(e).replace("%", "%25").replace("\r", "").replace("\n", "%0A"))
        sys.exit(1)
    # Adnotacje widać na stronie przebiegu (także bez logowania): potwierdzenie bez żadnych liczb z danych.
    print(f"::notice title=Prywatne repo::Zapisane w prywatnym repo: {len(pliki)} plików ({', '.join(pliki)}).")


if __name__ == "__main__":
    main()
