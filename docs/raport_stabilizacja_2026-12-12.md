# Stabilizacja, raport zbiorczy (12.12.2026)

Gałąź `firmware` (5302fbb), wypchnięta. CI: testy, firmware i próby zielone. Na `main` nic. Na sprzęcie nieuruchomione.

## Zrobione
- 1. `docs/00_stan.md` ma stan na dziś. Domknąć po N1.
- 2. Napis użytkownika korzysta ze wspólnego ruchu paska. Test 60 s: 1680 klatek, 0 skoków.
- 5. Podzielone: serwer pilota (stan, trasy, serwer), ekran świąteczny (niebo, krajobraz, ekran), `main.cpp` (start, pobieranie, klatka, stan dla pilota).
- 6. Statystyki ekranów i Diagnostyka to obiekty. Zapas odpowiedzi stanu w teście największego stanu: 12 958 B (cel 4 KB).
- 8. W CI: `-Wunused` dla naszych plików firmware i cppcheck. Usunięty martwy kod, który wskazały.
- 9. Zasada nazw w `CLAUDE.md`.
- 10. Lista wierszy Diagnostyki w INSTRUKCJI generuje się ze strony, test pilnuje zgodności.

Wzorce golden bez zmian.

## Jedna widoczna różnica (strona pilota, nie panele)
Listy w Diagnostyce są pobierane dopiero, gdy sekcja jest rozwinięta. Po rozwinięciu pojawiają się przy następnym odświeżeniu, nie od razu.

## Do sprawdzenia po wgraniu
- Sekcja Diagnostyka na stronie pilota: czy wszystkie listy się wypełniają.
- Pilot, ekran świąteczny, F8 i pobieranie danych po podziale plików (kompiluje się, na tablicy nie sprawdzone).

## Odłożone
Punkty 3, 4, 7: po pomiarze na tablicy.