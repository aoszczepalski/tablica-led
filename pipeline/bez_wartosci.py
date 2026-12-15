"""Wycina liczby z tekstów idących do publicznych dzienników i podsumowań przebiegów (N1: dane są prywatne).

Zostają daty, godziny, kody HTTP, czasy i liczności z jednostką (h, dni, min, sesji, B) oraz cyfry w nazwach
(10Y, WIG20, us_cpi_11). Każda inna liczba, także ułamek i procent, staje się znakiem #.
"""
import re

_LICZBY = re.compile(
    r"(?P<zostaje>\d{4}-\d\d-\d\d(?:T\d\d:\d\d(?::\d\d)?Z?)?"  # data i czas ISO
    r"|\d{1,2}\.\d{1,2}\.\d{4}"  # dd.mm.rrrr
    r"|(?<!\d)\d{1,2}:\d\d(?!\d)"  # godzina
    r"|HTTP \d{3}"
    r"|(?<![\w.,])\d+(?:\.\d+)? (?:h|dni|min|sesji|B)\b)"
    r"|\d+(?:[.,]\d+)+(?:[eE][-+]?\d+)?"  # ułamek, także przyklejony do liter
    r"|(?<!\w)\d+(?!\w)")  # liczba całkowita poza nazwami


def bez_wartosci(tekst):
    return _LICZBY.sub(lambda m: m.group("zostaje") or "#", str(tekst))
