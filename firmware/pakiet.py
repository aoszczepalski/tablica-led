"""Po kompilacji skleja jeden plik do wgrania z przeglądarki (*.factory.bin, od adresu 0)
i kopiuje sam program do aktualizacji przez WiFi (*.ota.bin). Adresy bierze z PlatformIO."""
import os
import shutil
import subprocess
import sys

Import("env")  # noqa: F821


def paczka(source, target, env):
    kompilacja, nazwa = env.subst("$BUILD_DIR"), env.subst("$PIOENV")
    wyjscie = os.path.join(env.subst("$PROJECT_DIR"), "dist")
    os.makedirs(wyjscie, exist_ok=True)
    program = os.path.join(kompilacja, env.subst("${PROGNAME}.bin"))
    czesci = []
    for adres, plik in env.get("FLASH_EXTRA_IMAGES", []):
        czesci += [env.subst(adres), env.subst(plik)]
    czesci += [env.subst("$ESP32_APP_OFFSET") or "0x10000", program]
    print("części obrazu:", czesci)
    calosc = os.path.join(wyjscie, nazwa + ".factory.bin")
    subprocess.check_call([sys.executable, "-m", "esptool", "--chip", "esp32s3", "merge-bin", "-o", calosc, *czesci])
    shutil.copyfile(program, os.path.join(wyjscie, nazwa + ".ota.bin"))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", paczka)  # noqa: F821
