# Przypadki z audytu B (docs/audyt/B_automat.md). Uruchomienie z katalogu repo: python docs/audyt/B_przypadki_pasek.py. Nie zmienia kodu produkcyjnego, pracuje na nagraniach.
import sys, re, json, tempfile, shutil, os
sys.path.insert(0, ".")
for k in ("FRED_API_KEY","ECOS_API_KEY"): os.environ.pop(k, None)
from pipeline.testy.test_automat import Podmiana, TERAZ
from pipeline.__main__ import uruchom
from pathlib import Path

def run(zam, label, stan=None, pokaz=lambda d: None):
    kat = Path(tempfile.mkdtemp())
    if stan: shutil.copytree(stan, kat/"stan")
    kod, d, w, p = uruchom(Podmiana(zamiany=zam), TERAZ, kat/"stan")
    print(f"--- {label}: kod={kod}")
    pokaz(d); print("  ostrzezenia:", [o["tekst"] for o in d["ostrzezenia"]])
    return kat

P = lambda n: (lambda d: print("  pasek", n, {k:v for k,v in next(e for e in d["pasek"] if e["nazwa"]==n).items() if k in("wartosc","zmiana_proc_1d","zrodlo","ath","od_szczytu_proc")}))
def x(f):  # mnoz "close" i regularMarketPrice
    def g(t):
        d = json.loads(t); r = d["chart"]["result"][0]
        r["meta"]["regularMarketPrice"] *= f
        r["indicators"]["quote"][0]["close"] = [c*f if c else c for c in r["indicators"]["quote"][0]["close"]]
        return json.dumps(d)
    return g
base = run({}, "baza", pokaz=P("ZLOTO"))
run({"GC=F?range": x(100)}, "zloto x100 (Yahoo, kontrakt)", pokaz=P("ZLOTO"))
run({"BZ=F?range": x(0.01)}, "ropa /100", pokaz=P("ROPA"))
# SPX cena x100 ale zmiana% Yahoo normalna
run({"^GSPC?range": x(100)}, "SPX cena x100, pole zmiany normalne", pokaz=P("SPX"))
# bitcoin x100
def btc(t):
    d = json.loads(t); d["bitcoin"]["usd"] *= 100; return json.dumps(d)
run({"simple/price?ids=bitcoin": btc}, "BTC x100", pokaz=P("BTC"))
# kurs EURPLN x10
def nbp(t):
    d = json.loads(t); 
    for r in d["rates"]: r["mid"]*=10
    return json.dumps(d)
run({"rates/A/EUR": nbp}, "NBP EUR x10", pokaz=P("EURPLN"))
# 10Y US zero
def us0(t): return re.sub(r"(\d\.\d\d)(,)(?=[^,\n]*$)", r"\1\2", t)
