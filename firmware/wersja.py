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
