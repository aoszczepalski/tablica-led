"""Wpisuje do programu skrót commitu (widać go w portalu i porównuje przy aktualizacji)."""
import os
import subprocess

Import("env")  # noqa: F821  (obiekt PlatformIO)

wersja = os.environ.get("GITHUB_SHA", "")[:7]
if not wersja:
    try:
        wersja = subprocess.run(["git", "rev-parse", "--short=7", "HEAD"], capture_output=True, text=True,
                                check=True, cwd=env.subst("$PROJECT_DIR")).stdout.strip()  # noqa: F821
    except (OSError, subprocess.CalledProcessError):
        wersja = "nieznana"
env.Append(CPPDEFINES=[("WERSJA", env.StringifyMacro(wersja))])  # noqa: F821
# Numer wydania (rosnący, z GitHub Actions): skrót commitu nie ma kolejności, a aktualizacja ma instalować tylko nowsze.
# Budowa lokalna: 0 = nieznany (wydanie.py wpisuje do wersja.json ten sam numer).
numer = os.environ.get("GITHUB_RUN_NUMBER", "")
numer = numer if numer.isdigit() and 1 <= int(numer) <= 999999999 else "0"
env.Append(CPPDEFINES=[("NUMER_WERSJI", numer)])  # noqa: F821
