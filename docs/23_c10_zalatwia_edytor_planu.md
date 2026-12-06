# 23. Pilot 2.0, C10: co zostaje po edytorze planu doby

Stan 6.12.2026. Bez kodu i bez nowej makiety: edytor planu (`docs/19_plan_doby_edytor.md`, makieta `docs/makiety/pilot_plan_doby.html`, zaakceptowana 6.12.2026) pokrywa cały C10. Decyzja zapisana w `docs/decyzje_bez_pytania.md`.

C10 w `docs/pilot2/ocena.md`: "Harmonogram ekranów: włączanie ekranów i godzin, F5 święta włącz/wyłącz" (ok. 50 B w NVS, ryzyko średnie: dotyka `core/scheduler` i testów 14-dobowych).

| Co chciał C10 | Gdzie jest teraz | Zostaje coś do zrobienia? |
|---|---|---|
| Godziny, w których pokazuje się dany ekran | Edytor planu: przedziały co 15 min, osobno dni robocze i weekend, do 12 na rodzaj dnia, oś doby, podgląd skutku | Nie |
| Włączanie i wyłączanie ekranów w planie | Ekran jest w planie, gdy ma przedział; bez przedziału nie występuje (poza wyborem z pilota). Kafle z tej samej tabeli co wybór ekranów, niedostępne w zwiniętym bloku z powodem. F8 i wzornik poza planem z zasady | Nie (osobna lista przełączników "ekran X w planie: tak/nie" byłaby dubletem) |
| Włącznik F5 święta | (1) Przełącznik "Od 1.12 do 6.01 w okienkach mapy pokaż ekran świąteczny F5 zamiast mapy" w edytorze (bit 0 flag bloba `planu`); (2) kafel ŚWIĄTECZNY F5 do wyboru cały rok (decyzja 3 z `docs/17_pilot_uklad.md`), na stałe i na czas; (3) przedział ŚWIĄTECZNY F5 w planie (poza sezonem pokazuje Notowania, decyzja 5 z `docs/19`) | Nie |
| Zapis w NVS ok. 50 B | Blob `planu`: 12 do 78 B | Nie |

**Jedyna wąska luka i dlaczego nie wymaga pracy:** domyślnie tablica pokazuje same Notowania (`onlyQuotes`), więc F5 w ogóle nie występuje. Wbudowany plan z F5 na sztywno w sezonie działa tylko wtedy, gdy ktoś odznaczy w portalu "Pokazuj tylko Notowania" i nie ma planu własnego. W tym wąskim przypadku nie ma wyłącznika F5, ale ten sam efekt daje plan własny (wzór "pełny plan z dokumentacji" w edytorze, z wyłączonym przełącznikiem F5). Nie dodaję osobnego wyłącznika w rdzeniu: byłby drugim miejscem tej samej decyzji. Wniosek: **C10 jest zamknięty przez edytor planu**, osobnej implementacji i makiety nie będzie. Kolejność w `docs/pilot2/ocena.md` (A, C8, C4, C12, B, C1, C11, C9, C7, C3, C5, C6, C10, C2) skraca się o C10 jako osobny punkt: w jego miejscu jest edytor planu (kod na osobne polecenie, po drugiej sieci WiFi i makiecie rysowania, jak w `docs/19`).
