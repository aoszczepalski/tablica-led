"""Audyt E: astronomia i zegary rdzenia kontra zrodla zewnetrzne. Tylko pomiar, rdzenia nie zmienia.

    python tools/audyt/e_astronomia.py          (potrzebne: pakiety requests, sgp4, tzdata; rdzen kompiluje ziglang)

Zrodla: JPL Horizons (https://ssd.jpl.nasa.gov/api/horizons.api, publiczne, bez klucza), CelesTrak (publiczny GET TLE),
wheretheiss.at (publiczne API polozenia ISS), baza stref IANA (pakiet tzdata) i propagacja SGP4 z pakietu sgp4.
Odpowiedzi Horizons sa trzymane w build/e_cache (kazde zapytanie raz). Wynik: build/e_wyniki.json i build/e_tabele.md.
"""
import hashlib
import json
import math
import os
import subprocess
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

import requests
from sgp4.api import Satrec, jday
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build"
CACHE = BUILD / "e_cache"
EXE = BUILD / ("e_astro.exe" if sys.platform == "win32" else "e_astro")
LAT, LON, ALT_KM = 52.23, 21.01, 0.1
MAIN = ["2026-12-21", "2027-03-20", "2027-06-21"]
EXTRA = [f"2027-{m:02d}-15" for m in range(1, 13)]
PLANETS = ["MERKURY", "WENUS", "ZIEMIA", "MARS", "JOWISZ", "SATURN", "URAN", "NEPTUN"]
HZ_ID = [199, 299, 399, 499, 599, 699, 799, 899]
DIODE_MAP_DEG = 2.8125
UA = "tablica-led-audyt-pomiar/1.0 (pomiar rdzenia, bez danych osobowych)"
NOW = datetime.now(timezone.utc)


def dt_ms(d):
    return int(round(d.timestamp() * 1000))


def utc(date, hm="00:00"):
    return datetime.strptime(f"{date} {hm}", "%Y-%m-%d %H:%M").replace(tzinfo=timezone.utc)


# ---------------------------------------------------------------- rdzen
def build():
    BUILD.mkdir(exist_ok=True)
    src = ["tools/audyt/e_astronomia_pomiar.cpp", "core/astro.cpp", "core/civil_time.cpp", "core/sgp4.cpp",
           "core/world_time.cpp", "core/sky_view.cpp"]
    # CXX_PYTHON: interpreter z pakietem ziglang (np. .venv projektu), gdy ten, ktory uruchamia skrypt, go nie ma.
    cmd = [os.environ.get("CXX_PYTHON", sys.executable), "-m", "ziglang", "c++", "-std=c++17", "-O1", "-ffp-contract=off", "-fno-exceptions",
           "-fno-rtti", "-o", str(EXE)] + src
    subprocess.run(cmd, cwd=ROOT, check=True)


def core(*args):
    out = subprocess.run([str(EXE)] + [str(a) for a in args], check=True, capture_output=True, text=True).stdout
    return [l.split() for l in out.splitlines() if l.strip()]


# ---------------------------------------------------------------- Horizons
def horizons(**kw):
    CACHE.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha1(json.dumps(kw, sort_keys=True).encode()).hexdigest()[:16]
    f = CACHE / f"{key}.txt"
    if f.exists():
        return f.read_text(encoding="utf-8")
    p = {"format": "text"}
    p.update({k: f"'{v}'" for k, v in kw.items()})
    r = requests.get("https://ssd.jpl.nasa.gov/api/horizons.api", params=p, timeout=180, headers={"User-Agent": UA})
    r.raise_for_status()
    f.write_text(r.text, encoding="utf-8")
    return r.text


def table(text):
    lines = text.splitlines()
    i0 = next(i for i, l in enumerate(lines) if l.startswith("$$SOE"))
    i1 = next(i for i, l in enumerate(lines) if l.startswith("$$EOE"))
    head = next(lines[i] for i in range(i0 - 1, 0, -1) if "," in lines[i] and "*" not in lines[i])
    names = [h.strip() for h in head.split(",")]
    rows = [[c.strip() for c in l.split(",")] for l in lines[i0 + 1:i1]]
    return names, rows


def col(names, prefix):
    return next(i for i, n in enumerate(names) if n.startswith(prefix))


def obs(command, start, stop, step, quantities, center="coord@399"):
    kw = dict(COMMAND=command, EPHEM_TYPE="OBSERVER", CENTER=center, START_TIME=start, STOP_TIME=stop,
              STEP_SIZE=step, QUANTITIES=quantities, TIME_TYPE="UT", CSV_FORMAT="YES", ANG_FORMAT="DEG",
              APPARENT="AIRLESS")
    if center.startswith("coord"):
        kw.update(COORD_TYPE="GEODETIC", SITE_COORD=f"{LON},{LAT},{ALT_KM}")
    return table(horizons(**kw))


def vec(command, when, center, extra=None):
    t0 = datetime.strptime(when, "%Y-%m-%d %H:%M")
    kw = dict(COMMAND=command, EPHEM_TYPE="VECTORS", CENTER=center, START_TIME=when,
              STOP_TIME=(t0 + timedelta(minutes=1)).strftime("%Y-%m-%d %H:%M"), STEP_SIZE="1m",
              TIME_TYPE="UT", CSV_FORMAT="YES", OUT_UNITS="AU-D", REF_PLANE="ECLIPTIC", REF_SYSTEM="ICRF",
              VEC_TABLE="3")
    if extra:
        kw.update(extra)
    return table(horizons(**kw))


def ref_crossings(body, date):
    """Przejscia srodka tarczy przez -(0,5667 st. refrakcji + promien tarczy) w dobie UTC; interpolacja liniowa z kroku 1 min."""
    cmd = {"SUN": "10", "MOON": "301"}[body]
    d0 = utc(date)
    names, rows = obs(cmd, f"{date} 00:00", (d0 + timedelta(days=1)).strftime("%Y-%m-%d 00:00"), "1m", "4,13")
    iel, idi = col(names, "Elev"), col(names, "Ang-diam")
    out, prev = [], None
    for k, r in enumerate(rows):
        el, ad = float(r[iel]), float(r[idi])
        v = el + 0.5667 + ad / 7200.0
        if prev is not None and (prev < 0) != (v < 0):
            frac = prev / (prev - v)
            out.append(("UP" if prev < 0 else "DOWN", d0 + timedelta(minutes=k - 1 + frac)))
        prev = v
    return out


def sep(ra1, de1, ra2, de2):
    r = math.radians
    c = math.sin(r(de1)) * math.sin(r(de2)) + math.cos(r(de1)) * math.cos(r(de2)) * math.cos(r(ra1 - ra2))
    return math.degrees(math.acos(max(-1, min(1, c))))


def sep_azalt(a1, h1, a2, h2):
    # azymut/wysokosc to te same wzory na luku wielkiego kola z ra=az, dec=alt
    return sep(a1, h1, a2, h2)


def gmst_deg(jd):
    t = (jd - 2451545.0) / 36525.0
    s = 67310.54841 + (876600 * 3600 + 8640184.812866) * t + 0.093104 * t * t - 6.2e-6 * t ** 3
    return (s / 240.0) % 360.0


def geodetic(r, g_deg):
    g = math.radians(g_deg)
    x = math.cos(g) * r[0] + math.sin(g) * r[1]
    y = -math.sin(g) * r[0] + math.cos(g) * r[1]
    a, f = 6378.137, 1 / 298.257223563
    e2 = f * (2 - f)
    p = math.hypot(x, y)
    lat = math.atan2(r[2], p)
    for _ in range(10):
        s = math.sin(lat)
        c = 1 / math.sqrt(1 - e2 * s * s)
        lat = math.atan2(r[2] + a * c * e2 * s, p)
    return math.degrees(lat), math.degrees(math.atan2(y, x))


def gc_km(la1, lo1, la2, lo2):
    r = math.radians
    c = math.sin(r(la1)) * math.sin(r(la2)) + math.cos(r(la1)) * math.cos(r(la2)) * math.cos(r(lo1 - lo2))
    return 6371.0 * math.acos(max(-1, min(1, c)))


def wrap180(x):
    return (x + 180) % 360 - 180


# ---------------------------------------------------------------- pomiary
def part_sun_moon(res):
    lines = core("--daty", ",".join(MAIN + EXTRA))
    rows = []
    for tag in ("SUN", "MOON"):
        for d in MAIN + EXTRA:
            mine = [(l[3], int(l[4])) for l in lines if l[0] == "CROSS" and l[1] == tag and l[2] == d]
            ref = ref_crossings(tag, d)
            for direction, rt in ref:
                cand = [(abs(ms / 1000 - rt.timestamp()), ms) for dr, ms in mine if dr == direction]
                if not cand:
                    rows.append(dict(body=tag, date=d, dir=direction, ref=rt.isoformat(), core=None, diff_min=None))
                    continue
                _, ms = min(cand)
                rows.append(dict(body=tag, date=d, dir=direction, ref=rt.isoformat(),
                                 core=datetime.fromtimestamp(ms / 1000, timezone.utc).isoformat(),
                                 diff_min=(ms / 1000 - rt.timestamp()) / 60))
            # zdarzenia rdzenia bez odpowiednika w referencji
            for dr, ms in mine:
                if not any(r["body"] == tag and r["date"] == d and r["dir"] == dr and r["core"] and
                           abs(datetime.fromisoformat(r["core"]).timestamp() - ms / 1000) < 1 for r in rows):
                    rows.append(dict(body=tag, date=d, dir=dr, ref=None,
                                     core=datetime.fromtimestamp(ms / 1000, timezone.utc).isoformat(), diff_min=None))
    res["crossings"] = rows

    # faza: iluminacja w poludnie UTC (Horizons Illu%)
    ill = []
    for d in MAIN:
        names, r = obs("301", f"{d} 12:00", f"{d} 12:01", "1m", "10")
        ref = float(r[0][col(names, "Illu")])
        l = next(x for x in lines if x[0] == "ILLUM" and x[1] == d)
        ill.append(dict(date=d, ref=ref, screen=float(l[2]), map=float(l[3]), age=float(l[4])))
    res["illum_main"] = ill
    # faza przez caly rok 2027: dzienne 12:00 UTC
    names, r = obs("301", "2027-01-01 12:00", "2027-12-31 12:00", "1d", "10", center="500@399")
    iil = col(names, "Illu")
    refs = [float(x[iil]) for x in r]
    ms = core("--mapa-slonca")
    sc = [float(x[6]) for x in ms]
    mp = [float(x[7]) for x in ms]
    n = min(len(refs), len(sc))
    d_sc = [sc[i] - refs[i] for i in range(n)]
    d_mp = [mp[i] - refs[i] for i in range(n)]
    res["illum_year"] = dict(n=n, screen_max=max(map(abs, d_sc)), screen_mean=sum(map(abs, d_sc)) / n,
                             map_max=max(map(abs, d_mp)), map_mean=sum(map(abs, d_mp)) / n,
                             map_max_day=max(range(n), key=lambda i: abs(d_mp[i])),
                             screen_max_day=max(range(n), key=lambda i: abs(d_sc[i])))

    # Slonce na mapie: wzor z map_screen.cpp kontra pozorna pozycja Slonca (Horizons, geocentrycznie)
    names, r = obs("10", "2027-01-01 12:00", "2027-12-31 12:00", "1d", "2", center="500@399")
    ira, ide = col(names, "R.A."), col(names, "DEC")
    # w tabeli geocentrycznej kolumny to "R.A._(a-app)" i "DEC_(a-app)"
    dl, dla, dsl, dsla = [], [], [], []
    for i in range(n):
        t = utc("2027-01-01", "12:00") + timedelta(days=i)
        jd, fr = jday(t.year, t.month, t.day, t.hour, t.minute, 0)
        gm = gmst_deg(jd + fr)
        ra, de = float(r[i][ira]), float(r[i][ide])
        true_lon = wrap180(ra - gm)
        m = ms[i]
        # MAPSUN: znacznik, ms, szerokosc wzoru, dlugosc wzoru, RA i Dec z astro.cpp, 2 iluminacje
        dl.append(wrap180(float(m[3]) - true_lon))
        dla.append(float(m[2]) - de)
        rr, dd = float(m[4]), float(m[5])
        dsl.append(wrap180((rr - gm) - true_lon))
        dsla.append(dd - de)
    res["sun_map"] = dict(n=n, formula_lon_max=max(map(abs, dl)), formula_lat_max=max(map(abs, dla)),
                          formula_lon_day=max(range(n), key=lambda i: abs(dl[i])),
                          formula_lat_day=max(range(n), key=lambda i: abs(dla[i])),
                          astro_lon_max=max(map(abs, dsl)), astro_lat_max=max(map(abs, dsla)),
                          formula_lon_mean=sum(map(abs, dl)) / n)
    return lines


def part_planets(res, lines):
    out = []
    for d in MAIN:
        for i, name in enumerate(PLANETS):
            # heliocentryczne ekliptyczne (ekran Uklad), poludnie UTC
            names, r = vec(str(HZ_ID[i]), f"{d} 12:00", "500@10")
            ix, iy, iz = col(names, "X"), col(names, "Y"), col(names, "Z")
            ref = [float(r[0][ix]), float(r[0][iy]), float(r[0][iz])]
            l = next(x for x in lines if x[0] == "HELIO" and x[1] == d and int(x[2]) == i)
            me = [float(l[3]), float(l[4]), float(l[5])]
            a = float(l[6])
            dist = math.dist(me, ref)
            lon_me, lon_ref = math.degrees(math.atan2(me[1], me[0])), math.degrees(math.atan2(ref[1], ref[0]))
            dlon = wrap180(lon_me - lon_ref)
            # na ekranie: promien diod * r/a
            rad = [8.5, 13, 17.5, 22.5, 31, 40, 49, 57][i]
            s_me = rad * math.hypot(me[0], me[1]) / a
            s_ref = rad * math.hypot(ref[0], ref[1]) / a
            px = lambda p, s: (s * math.cos(math.atan2(p[1], p[0])), -s * 0.46 * math.sin(math.atan2(p[1], p[0])))
            pa, pb = px(me, s_me), px(ref, s_ref)
            diod = math.hypot(pa[0] - pb[0], pa[1] - pb[1])
            out.append(dict(date=d, planet=name, dist_au=dist, dlon_deg=dlon, diodes=diod))
    res["helio"] = out

    # kierunek z Ziemi: J2000 geocentrycznie (Horizons astrometryczne), poludnie UTC; niebo F5 o 20:00 UTC
    radec, sky = [], []
    for d in MAIN:
        for i, name in ((1, "WENUS"), (3, "MARS"), (4, "JOWISZ"), (5, "SATURN")):
            names, r = obs(str(HZ_ID[i]), f"{d} 12:00", f"{d} 12:01", "1m", "1", center="500@399")
            ira, ide = col(names, "R.A."), col(names, "DEC")
            ra, de = float(r[0][ira]), float(r[0][ide])
            l = next(x for x in lines if x[0] == "RADEC" and x[1] == d and int(x[2]) == i)
            radec.append(dict(date=d, planet=name, ref_ra=ra, ref_dec=de, ra=float(l[3]), dec=float(l[4]),
                              sep=sep(ra, de, float(l[3]), float(l[4]))))
            names, r = obs(str(HZ_ID[i]), f"{d} 20:00", f"{d} 20:01", "1m", "4")
            iaz, iel = col(names, "Azi"), col(names, "Elev")
            az, el = float(r[0][iaz]), float(r[0][iel])
            l = next(x for x in lines if x[0] == "SKYPL" and x[1] == d and x[2] == name.replace("WENUS", "VENUS").replace("JOWISZ", "JUPITER"))
            sky.append(dict(date=d, planet=name, ref_az=az, ref_alt=el, az=float(l[3]), alt=float(l[4]),
                            sep=sep_azalt(az, el, float(l[3]), float(l[4]))))
        # Slonce i Ksiezyc: niebo F5 i polozenie geocentryczne (od-daty)
        for cmd, nm in (("10", "SLONCE"), ("301", "KSIEZYC")):
            names, r = obs(cmd, f"{d} 20:00", f"{d} 20:01", "1m", "4")
            iaz, iel = col(names, "Azi"), col(names, "Elev")
            az, el = float(r[0][iaz]), float(r[0][iel])
            if nm == "SLONCE":
                l = next(x for x in lines if x[0] == "SKYSUN" and x[1] == d)
                a2, h2 = float(l[2]), float(l[3])
            else:
                l = next(x for x in lines if x[0] == "SKYMOON" and x[1] == d)
                a2, h2 = float(l[2]), float(l[3])
            sky.append(dict(date=d, planet=nm, ref_az=az, ref_alt=el, az=a2, alt=h2, sep=sep_azalt(az, el, a2, h2)))
        for cmd, nm, tag in (("10", "SLONCE", "SUNEQ"), ("301", "KSIEZYC", "MOONEQ")):
            names, r = obs(cmd, f"{d} 12:00", f"{d} 12:01", "1m", "2", center="500@399")
            ira, ide = col(names, "R.A."), col(names, "DEC")
            ra, de = float(r[0][ira]), float(r[0][ide])
            l = next(x for x in lines if x[0] == tag and x[1] == d)
            radec.append(dict(date=d, planet=nm + " (od daty)", ref_ra=ra, ref_dec=de, ra=float(l[2]), dec=float(l[3]),
                              sep=sep(ra, de, float(l[2]), float(l[3]))))
    res["radec"] = radec
    res["sky"] = sky


def part_voyager(res):
    times = [NOW.replace(minute=0, second=0, microsecond=0)] + [utc(d, "12:00") for d in MAIN]
    rows = []
    dane = requests.get("https://aoszczepalski.github.io/tablica-led/dane.json", timeout=60, headers={"User-Agent": UA}).json()
    res["dane_generated"] = dane.get("wygenerowano_utc")
    fix = dane.get("voyager1")
    mine = {int(l[1]): float(l[2]) for l in core("--voy", ",".join(str(dt_ms(t)) for t in times)) if l[0] == "VOY"}
    for t in times:
        names, r = vec("-31", t.strftime("%Y-%m-%d %H:%M"), "500@399", extra=dict(OUT_UNITS="KM-S"))
        irg = col(names, "RG")
        ref = float(r[0][irg])
        model = mine[dt_ms(t)]
        # druga definicja odleglosci: tabela obserwatora (kolumna delta, z uwzglednieniem czasu swiatla), jak w pipeline/zrodla/niebo.py
        tx = t.strftime("%Y-%m-%d %H:%M")
        kw = dict(COMMAND="-31", EPHEM_TYPE="OBSERVER", CENTER="500@399", START_TIME=tx,
                  STOP_TIME=(t + timedelta(minutes=1)).strftime("%Y-%m-%d %H:%M"), STEP_SIZE="1m", QUANTITIES="20",
                  RANGE_UNITS="KM", TIME_TYPE="UT", CSV_FORMAT="YES")
        n2, r2 = table(horizons(**kw))
        delta = float(r2[0][col(n2, "delta")])
        entry = dict(t=t.isoformat(), ref_km=ref, model_km=model, model_diff_km=model - ref, delta_km=delta,
                     model_diff_delta_km=model - delta)
        if fix:
            ft = datetime.strptime(fix["czas_utc"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
            age = (t - ft).total_seconds()
            if abs(age) < 7 * 86400:
                v = fix["km"] + fix["kms"] * age
                entry.update(fix_km=v, fix_diff_km=v - ref, fix_diff_delta_km=v - delta)
        rows.append(entry)
    res["voyager"] = rows
    res["voyager_fix"] = fix


def part_iss(res):
    cel = requests.get("https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=tle", timeout=60,
                       headers={"User-Agent": UA})
    cel_lines = [l.rstrip() for l in cel.text.splitlines() if l.strip()]
    dane = requests.get("https://aoszczepalski.github.io/tablica-led/dane.json", timeout=60, headers={"User-Agent": UA}).json()
    res["iss_celestrak"] = cel_lines
    res["iss_dane"] = dane["iss_tle"]
    where = requests.get("https://api.wheretheiss.at/v1/satellites/25544", timeout=60, headers={"User-Agent": UA}).json()
    ts = int(where["timestamp"])
    res["iss_where"] = where
    offs = [-90, -45, 0, 45, 90, 360, 1440]  # minuty od chwili odczytu
    times = [ts * 1000 + o * 60000 for o in offs]
    res["iss"] = {}
    for name, (l1, l2) in (("celestrak", (cel_lines[1], cel_lines[2])), ("dane.json", tuple(dane["iss_tle"]))):
        sat = Satrec.twoline2rv(l1, l2)
        rows = []
        mine = {int(l[1]): (float(l[2]), float(l[3])) for l in core("--tle", l1, l2, "--iss", ",".join(map(str, times)))
                if l[0] == "ISS"}
        for o, ms in zip(offs, times):
            t = datetime.fromtimestamp(ms / 1000, timezone.utc)
            jd, fr = jday(t.year, t.month, t.day, t.hour, t.minute, t.second + t.microsecond / 1e6)
            e, rv, _ = sat.sgp4(jd, fr)
            la, lo = geodetic(rv, gmst_deg(jd + fr))
            ml, mo = mine[ms]
            rows.append(dict(offset_min=o, core=(ml, mo), ref=(la, lo), dlat=ml - la, dlon=wrap180(mo - lo),
                             km=gc_km(ml, mo, la, lo), diodes=max(abs(ml - la), abs(wrap180(mo - lo))) / DIODE_MAP_DEG))
        res["iss"][name] = rows
        if name == "celestrak":
            ml, mo = mine[ts * 1000]
            wl, wo = float(where["latitude"]), float(where["longitude"])
            res["iss_vs_where"] = dict(core=(ml, mo), where=(wl, wo), dlat=ml - wl, dlon=wrap180(mo - wo),
                                       km=gc_km(ml, mo, wl, wo), ts=ts,
                                       diodes=max(abs(ml - wl), abs(wrap180(mo - wo))) / DIODE_MAP_DEG)


IANA = {"HON": "Pacific/Honolulu", "LA": "America/Los_Angeles", "NY": "America/New_York", "RIO": "America/Sao_Paulo",
        "LON": "Europe/London", "DUB": "Asia/Dubai", "MALE": "Indian/Maldives", "BANG": "Asia/Bangkok",
        "HONG": "Asia/Hong_Kong", "SEUL": "Asia/Seoul", "TOK": "Asia/Tokyo", "MELB": "Australia/Melbourne",
        "KAP": "Africa/Johannesburg", "M.AL": "Africa/Cairo", "AUCK": "Pacific/Auckland",
        "B.AIR": "America/Argentina/Buenos_Aires", "MOSK": "Europe/Moscow", "DELH": "Asia/Kolkata",
        "WAW": "Europe/Warsaw"}


def iana_changes(zone):
    z = ZoneInfo(zone)
    start, end = datetime(2026, 12, 5, tzinfo=timezone.utc), datetime(2028, 1, 1, tzinfo=timezone.utc)
    off = lambda t: int(t.astimezone(z).utcoffset().total_seconds() // 60)
    out, t, prev = [], start, off(start)
    while t < end:
        n = t + timedelta(minutes=30)
        cur = off(n)
        if cur != prev:
            lo, hi = t, n
            while (hi - lo).total_seconds() > 1:
                mid = lo + (hi - lo) / 2
                if off(mid) == prev:
                    lo = mid
                else:
                    hi = mid
            out.append((prev, cur, hi.replace(microsecond=0)))
            prev = cur
        t = n
    return off(start), out


def part_zones(res):
    lines = core("--strefy")
    mine = {}
    start_off = {}
    for l in lines:
        if l[0] == "ZONE":
            mine.setdefault(l[1], []).append((int(l[2]), int(l[3]), datetime.fromtimestamp(int(l[4]) / 1000, timezone.utc)))
        elif l[0] == "ZONEOFF":
            start_off[l[1]] = int(l[2])
    rows = []
    for city, zone in IANA.items():
        ioff, ich = iana_changes(zone)
        cm = mine.get(city, [])
        row = dict(city=city, zone=zone, core_off_now=start_off[city], iana_off_now=ioff, events=[])
        used = set()
        for (b, a, t) in ich:
            j = next((k for k, (cb, ca, ct) in enumerate(cm) if k not in used and cb == b and ca == a
                      and abs((ct - t).total_seconds()) < 3 * 86400), None)
            if j is None:
                row["events"].append(dict(iana=t.isoformat(), iana_chg=f"{b}->{a}", core=None, core_chg=None, diff_min=None))
            else:
                used.add(j)
                row["events"].append(dict(iana=t.isoformat(), iana_chg=f"{b}->{a}", core=cm[j][2].isoformat(),
                                          core_chg=f"{cm[j][0]}->{cm[j][1]}", diff_min=(cm[j][2] - t).total_seconds() / 60))
        for k, (cb, ca, ct) in enumerate(cm):
            if k not in used:
                row["events"].append(dict(iana=None, iana_chg=None, core=ct.isoformat(), core_chg=f"{cb}->{ca}", diff_min=None))
        rows.append(row)
    res["zones"] = rows


def hms(iso, zone=None):
    t = datetime.fromisoformat(iso)
    if zone:
        t = t.astimezone(ZoneInfo(zone))
    return t.strftime("%H:%M:%S")


def tables(res):
    """Tabele markdown do raportu (liczby wprost z pomiaru)."""
    o = []
    w = o.append
    cr = res["crossings"]

    def cross_table(body):
        w("| data (UTC) | zdarzenie | rdzen UTC | referencja UTC | roznica min | rdzen Warszawa | referencja Warszawa |")
        w("|---|---|---|---|---|---|---|")
        for c in cr:
            if c["body"] != body or c["date"] not in MAIN:
                continue
            ev = ("wschod" if c["dir"] == "UP" else "zachod")
            d = "-" if c["diff_min"] is None else f"{c['diff_min']:+.2f}"
            w(f"| {c['date']} | {ev} | {hms(c['core']) if c['core'] else '-'} | {hms(c['ref']) if c['ref'] else '-'} | {d} |"
              f" {hms(c['core'], 'Europe/Warsaw') if c['core'] else '-'} | {hms(c['ref'], 'Europe/Warsaw') if c['ref'] else '-'} |")

    def stats(body, label):
        rows = [c for c in cr if c["body"] == body and c["diff_min"] is not None]
        dd = [abs(c["diff_min"]) for c in rows]
        unmatched = [c for c in cr if c["body"] == body and c["diff_min"] is None]
        w(f"| {label} | {len(rows)} | {max(dd):.2f} | {sum(dd) / len(dd):.2f} | {sum(1 for x in dd if x > 1)} | "
          f"{sum(1 for x in dd if x > 2)} | {sum(1 for x in dd if x > 3)} | {len(unmatched)} |")

    w("### Slonce, wschod i zachod (3 daty)\n")
    cross_table("SUN")
    w("\n### Ksiezyc, wschod i zachod (3 daty)\n")
    cross_table("MOON")
    w("\n### Podsumowanie 15 dat (3 glowne + 15 dzien kazdego miesiaca 2027)\n")
    w("| cialo | zdarzen sparowanych | max abs min | srednia abs min | ponad 1 min | ponad 2 min | ponad 3 min | bez pary |")
    w("|---|---|---|---|---|---|---|---|")
    stats("SUN", "Slonce")
    stats("MOON", "Ksiezyc")
    w("\n### Faza Ksiezyca (iluminacja, 12:00 UTC)\n")
    w("| data | referencja Horizons % | rdzen ekran nieba % | roznica pp | rdzen mapa % | roznica pp | wiek (ulamek miesiaca) |")
    w("|---|---|---|---|---|---|---|")
    for i in res["illum_main"]:
        w(f"| {i['date']} | {i['ref']:.2f} | {i['screen']:.2f} | {i['screen'] - i['ref']:+.2f} | {i['map']:.2f} | "
          f"{i['map'] - i['ref']:+.2f} | {i['age']:.4f} |")
    y = res["illum_year"]
    w(f"\nCaly 2027, 365 dni o 12:00 UTC: wzor ekranu nieba max {y['screen_max']:.2f} pp (srednio {y['screen_mean']:.2f}), "
      f"wzor mapy max {y['map_max']:.2f} pp (srednio {y['map_mean']:.2f}).")
    w("\n### Polozenie planet, Slonca i Ksiezyca (kierunek, stopnie)\n")
    w("| data | cialo | geocentrycznie (12:00 UTC) odleglosc katowa st. | niebo F5 (20:00 UTC) odleglosc katowa st. |")
    w("|---|---|---|---|")
    for d in MAIN:
        for nm in ("WENUS", "MARS", "JOWISZ", "SATURN", "SLONCE", "KSIEZYC"):
            rd = next(x for x in res["radec"] if x["date"] == d and x["planet"].startswith(nm))
            sk = next(x for x in res["sky"] if x["date"] == d and x["planet"] == nm)
            w(f"| {d} | {nm} | {rd['sep']:.4f} | {sk['sep']:.4f} |")
    w("\n### Polozenie planet na ekranie Uklad (heliocentrycznie, 12:00 UTC)\n")
    w("| data | planeta | blad polozenia AU | blad dlugosci st. | blad na ekranie w diodach |")
    w("|---|---|---|---|---|")
    for x in res["helio"]:
        w(f"| {x['date']} | {x['planet']} | {x['dist_au']:.5f} | {x['dlon_deg']:+.4f} | {x['diodes']:.4f} |")
    s = res["sun_map"]
    w("\n### Slonce na mapie (wzor z map_screen.cpp, caly 2027, 12:00 UTC)\n")
    w(f"Blad dlugosci: max {s['formula_lon_max']:.2f} st. (dzien roku {s['formula_lon_day'] + 1}), srednio {s['formula_lon_mean']:.2f} st.; "
      f"blad szerokosci max {s['formula_lat_max']:.2f} st. (dzien {s['formula_lat_day'] + 1}). Jedna dioda to {DIODE_MAP_DEG} st. "
      f"Slonce z astro.cpp (uzywane przez ekran nieba i jasnosc): dlugosc max {s['astro_lon_max']:.4f} st., szerokosc max {s['astro_lat_max']:.4f} st.")
    w("\n### ISS (SGP4), rdzen kontra biblioteka sgp4 w Pythonie (ta sama TLE)\n")
    w("| TLE | odstep od odczytu min | rdzen szer., dl. | sgp4 (Python) szer., dl. | roznica km | roznica diod |")
    w("|---|---|---|---|---|---|")
    for name, rows in res["iss"].items():
        for x in rows:
            w(f"| {name} | {x['offset_min']:+d} | {x['core'][0]:.4f}, {x['core'][1]:.4f} | {x['ref'][0]:.4f}, {x['ref'][1]:.4f} | "
              f"{x['km']:.4f} | {x['diodes']:.6f} |")
    v = res["iss_vs_where"]
    w(f"\nRdzen z TLE CelesTrak kontra wheretheiss.at w chwili {datetime.fromtimestamp(v['ts'], timezone.utc).isoformat()}: "
      f"rdzen {v['core'][0]:.4f}, {v['core'][1]:.4f}; wheretheiss.at {v['where'][0]:.4f}, {v['where'][1]:.4f}; roznica {v['km']:.3f} km "
      f"({v['diodes']:.5f} diody).")
    w("\n### Voyager 1, odleglosc od Ziemi (km)\n")
    w("| chwila UTC | Horizons geometryczna (wektor, RG) | Horizons z czasem swiatla (delta) | rdzen model | model minus RG | model minus delta | fix z dane.json | fix minus delta |")
    w("|---|---|---|---|---|---|---|---|")
    for x in res["voyager"]:
        fx = f"{x['fix_km']:.0f}" if "fix_km" in x else "poza 7 dni"
        fd = f"{x['fix_diff_delta_km']:+.0f}" if "fix_km" in x else "-"
        w(f"| {x['t'][:16]} | {x['ref_km']:.0f} | {x['delta_km']:.0f} | {x['model_km']:.0f} | {x['model_diff_km']:+.0f} | "
          f"{x['model_diff_delta_km']:+.0f} | {fx} | {fd} |")
    w("\n### Zegary 18 miast (plus Warszawa), zmiany czasu od 5.12.2026 do konca 2027\n")
    w("| miasto | strefa IANA | zmiana | moment wg IANA UTC | moment wg rdzenia UTC | roznica min |")
    w("|---|---|---|---|---|---|")
    for z in res["zones"]:
        if not z["events"]:
            ok = "zgodne" if z["core_off_now"] == z["iana_off_now"] else "ROZNE"
            w(f"| {z['city']} | {z['zone']} | brak zmian (stale UTC{z['iana_off_now'] / 60:+.2f} h) | - | - | {ok} |")
        for e in z["events"]:
            w(f"| {z['city']} | {z['zone']} | {e['iana_chg'] or e['core_chg']} min | {e['iana'] or '-'} | {e['core'] or '-'} | "
              f"{'-' if e['diff_min'] is None else format(e['diff_min'], '+.0f')} |")
    return "\n".join(o) + "\n"


def main():
    build()
    res = dict(retrieved_utc=NOW.isoformat(timespec="seconds"), sgp4_lib=__import__("sgp4").__version__)
    import tzdata
    res["tzdata"] = tzdata.IANA_VERSION
    lines = part_sun_moon(res)
    part_planets(res, lines)
    part_voyager(res)
    part_iss(res)
    part_zones(res)
    (BUILD / "e_wyniki.json").write_text(json.dumps(res, indent=1, ensure_ascii=False), encoding="utf-8")
    (BUILD / "e_tabele.md").write_text(tables(res), encoding="utf-8")
    print(f"zapisano {BUILD / 'e_wyniki.json'} i {BUILD / 'e_tabele.md'}")


if __name__ == "__main__":
    main()
