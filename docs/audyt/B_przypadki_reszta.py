# Przypadki z audytu B (docs/audyt/B_automat.md). Uruchomienie z katalogu repo: python docs/audyt/B_przypadki_pasek.py. Nie zmienia kodu produkcyjnego, pracuje na nagraniach.
import sys, re, json, tempfile, shutil, os
sys.path.insert(0, ".")
for k in ("FRED_API_KEY","ECOS_API_KEY"): os.environ.pop(k, None)
from pipeline.testy.test_automat import Podmiana, TERAZ
from pipeline.__main__ import uruchom
from pipeline.stan import Stan
from pathlib import Path
import requests
from unittest import mock
from pipeline.siec import Siec, BladZrodla

def run(zam, label, stan=None, teraz=TERAZ):
    kat = Path(tempfile.mkdtemp())
    if stan: shutil.copytree(stan, kat/"stan")
    try:
        kod, d, w, p = uruchom(Podmiana(zamiany=zam), teraz, kat/"stan")
    except Exception as e:
        print(f"--- {label}: WYJATEK {type(e).__name__}: {e}"); return kat
    print(f"--- {label}: kod={kod}")
    return kat, d
# 1. ATH: pojedyncza zla swieca w pelnej historii Yahoo (period1=0)
def spike(t):
    d = json.loads(t); q = d["chart"]["result"][0]["indicators"]["quote"][0]["close"]
    q[len(q)//2] = q[len(q)//2]*50; return json.dumps(d)
kat, d = run({"^GSPC?period1": spike}, "ATH SPX: jedna swieca x50 w historii")
e = next(e for e in d["pasek"] if e["nazwa"]=="SPX"); print("  ", e["wartosc"], e["ath"], e["od_szczytu_proc"])
# kolejny przebieg z normalnymi danymi, ten sam stan
kat2, d2 = run({}, "kolejny przebieg z poprawna historia, stary stan", stan=kat/"stan", teraz=TERAZ.replace(day=30))
e = next(e for e in d2["pasek"] if e["nazwa"]=="SPX"); print("  ATH nadal:", e["ath"], e["od_szczytu_proc"])
# 2. stopa/10Y absurd
def bis(f):
    def g(t):
        out=[]
        for l in t.split("\n"):
            c=l.split(",")
            if len(c)>=3 and c[0]=="PL": 
                try: c[2]=str(float(c[2])*f)
                except: pass
            out.append(",".join(c))
        return "\n".join(out)
    return g
for f in (0, 10, 0.1, 100):
    k, d = run({"stats.bis.org": bis(f)}, f"BIS stopa PL x{f}")
    e = next(e for e in d["stopy"] if e["kod"]=="PL"); print("  stopa PL:", {k:e.get(k) for k in("wartosc","zrodlo")})
# 10Y US wartosc ostatniego dnia = 0.45 (zamiast 4.5)
def ust(t):
    l=t.replace("\r","").split("\n"); 
    return t  # nagranie ma format csv, edytujemy ostatni wiersz danych
def ust2(t):
    lines=t.replace("\r","").strip().split("\n"); hdr=lines[0].split(","); i=hdr.index('"10 Yr"') if '"10 Yr"' in hdr else hdr.index("10 Yr")
    last=lines[1].split(","); print("   (US wiersz1)", last[0], last[i]); last[i]=str(float(last[i].strip('"'))/10); lines[1]=",".join(last); return "\n".join(lines)+"\n"
k, d = run({"daily-treasury-rates": ust2}, "US 10Y /10 w najnowszym wierszu")
e = next(e for e in d["rentownosci_10y"] if e["kod"]=="US"); print("  10Y US:", {k:e.get(k) for k in("wartosc","zmiana_1m","data","zrodlo")})
# 3. stan.json uszkodzony
st = Path(tempfile.mkdtemp())/"stan"; st.mkdir(); (st/"stan.json").write_text('{"wersja":1,"zrodla":{', encoding="utf-8")
try:
    uruchom(Podmiana(), TERAZ, st); print("--- stan uszkodzony: OK?!")
except Exception as e: print(f"--- stan.json uszkodzony: WYJATEK {type(e).__name__}: {e}")
# 4. siec: 429, 503, timeout, pusta, html
class R:
    def __init__(s, code, body=b""): s.status_code=code; s.content=body
for label, seq in (("429", [R(429)]), ("503,503", [R(503),R(503)]), ("503 potem 200", [R(503),R(200,b"x")]), ("200 pusta", [R(200,b"")]),
                   ("timeout", [requests.Timeout()]), ("conn reset", [requests.ConnectionError(),requests.ConnectionError()])):
    s = Siec(); calls=[]
    def get(url, headers=None, timeout=None):
        calls.append(url); x=seq[len(calls)-1]
        if isinstance(x, Exception): raise x
        return x
    s.sesja.get = get
    with mock.patch("time.sleep"):
        try: r = s.tekst("http://a.example/x"); res = repr(r)
        except BladZrodla as e: res = "BladZrodla: "+str(e)
    print(f"siec {label}: zapytan={len(calls)} wynik={res}; serwer w milczacych={bool(s.milczace)}")
print("=== BIS JP/NZ")
def bisk(kod,f):
    def g(t):
        L=t.split("\n"); out=[]
        # znajdz ostatni wiersz kraju i zmien
        idx=[i for i,l in enumerate(L) if l.split(",")[0]==kod]
        if idx:
            c=L[idx[-1]].split(","); c[2]=str(float(c[2])*f); L[idx[-1]]=",".join(c)
        return "\n".join(L)
    return g
for kod,f in (("JP",0),("JP",10),("NZ",100),("NZ",-1)):
    k,d=run({"stats.bis.org": bisk(kod,f)}, f"BIS {kod} ostatni punkt x{f}")
    e=next(e for e in d["stopy"] if e["kod"]==kod); print("  ", {a:e.get(a) for a in("wartosc","zmiana_1m","zrodlo")})
