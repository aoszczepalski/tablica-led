"""Martwy kod według cppcheck (CI, workflow testy): nieużywane funkcje, pola i zmienne w core/ i firmware/.

Testy i symulator też są czytane, więc funkcja wołana tylko z nich nie jest zgłaszana. Pliki *_gen.* są pomijane.
Znalezisko kończy się błędem; świadomy wyjątek: komentarz `// cppcheck-suppress <id>` nad wierszem.
"""
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
DEAD = {"unusedFunction", "unusedPrivateFunction", "unusedStructMember", "unusedVariable", "unreadVariable",
        "unusedAllocatedMemory", "unusedLabel"}
DIRS = ["core", "firmware/logika", "firmware/src", "sim", "tests"]
INCLUDES = ["core", "firmware/logika", "firmware/src", "firmware/src/tablica", "sim", "tests"]
# Funkcje wołane przez Arduino, ESP-IDF albo przeglądarkę (symulator), nie przez nasz kod.
ENTRY_POINTS = ("setup", "loop", "verifyRollbackLater", "tl_")


def main():
    sources = sorted(str(p.relative_to(ROOT).as_posix()) for d in DIRS for p in (ROOT / d).rglob("*.cpp")
                     if not p.stem.endswith("_gen"))
    cmd = ["cppcheck", "--enable=warning,style,unusedFunction", "--std=c++17", "--language=c++", "--quiet",
           "--inline-suppr", "--max-configs=1", "--suppress=missingInclude", "--suppress=missingIncludeSystem",
           "--template={file}|{line}|{severity}|{id}|{message}"]
    cmd += ["-I" + i for i in INCLUDES] + sources
    run = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if run.returncode != 0:
        print(run.stdout + run.stderr)
        return run.returncode
    found = []
    for line in run.stderr.splitlines():
        parts = line.split("|", 4)
        if len(parts) != 5:
            continue
        file, number, severity, check, message = parts
        if check not in DEAD and severity != "error":
            continue
        if check == "unusedFunction" and any(("'" + e) in message for e in ENTRY_POINTS):
            continue
        if file.startswith(("tests/", "sim/")) or "_gen." in file:
            continue
        found.append(f"{file}:{number}: [{check}] {message}")
    found = sorted(set(found))
    print("\n".join(found))
    print(f"martwy kod i błędy cppcheck: {len(found)}")
    if found and os.environ.get("GITHUB_ACTIONS"):
        # Adnotacja widoczna na stronie przebiegu bez logowania.
        print("::error title=cppcheck::" + "%0A".join(found)[:60000].replace("\r", ""))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
