// WYGENEROWANE przez tools/zasoby/pilot.py z firmware/pilot/. Nie edytować ręcznie.
#include "pilot_strona.h"

const char kPilotIndex[] = R"PILOT(<!doctype html>
<html lang="pl">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#0b0f14">
  <meta name="apple-mobile-web-app-capable" content="yes">
  <meta name="apple-mobile-web-app-title" content="Tablica">
  <link rel="manifest" href="/manifest.webmanifest">
  <link rel="icon" href="/ikona.png">
  <link rel="apple-touch-icon" href="/ikona.png">
  <link rel="stylesheet" href="/pilot.css">
  <title>Tablica LED: pilot</title>
</head>
<body>
  <h1>Tablica LED <span>pilot</span></h1>

  <section id="parowanie" hidden>
    <p>Ten telefon nie jest jeszcze sparowany z tablicą. Naciśnij przycisk: na tablicy pojawi się sześciocyfrowy kod PIN (ważny 2 minuty). Wpisz go tutaj.</p>
    <button type="button" id="pokaz-pin">Pokaż PIN na tablicy</button>
    <label>PIN z tablicy
      <input id="pin" inputmode="numeric" autocomplete="off" maxlength="6" pattern="[0-9]*" placeholder="000000">
    </label>
    <button type="button" id="polacz">Połącz</button>
    <p id="parowanie-opis" class="opis" role="status"></p>
  </section>

  <section id="pilot" hidden>
    <canvas id="podglad" width="128" height="64" role="img" aria-label="Podgląd tablicy"></canvas>
    <p id="laczenie" class="opis" role="status" hidden>Łączenie z tablicą...</p>
    <p id="alarm" class="komunikat" role="alert" hidden></p>
    <dl class="stan">
      <div><dt>Ekran</dt><dd id="s-ekran">-</dd></div>
      <div><dt>Jasność</dt><dd id="s-jasnosc">-</dd></div>
      <div><dt>Prąd (szacunek)</dt><dd id="s-prad">-</dd></div>
      <div><dt>Dane z godziny</dt><dd id="s-dane">-</dd></div>
    </dl>
    <div id="baner" class="baner" role="status" hidden></div>
    <div id="wybor-baner" class="baner" role="status" hidden></div>

    <h2>Ekrany</h2>
    <div class="tryb" role="group" aria-label="Jak długo pokazywać">
      <button type="button" data-t="0" aria-pressed="true">Na stałe</button>
      <button type="button" data-t="15" aria-pressed="false">15 min</button>
      <button type="button" data-t="60" aria-pressed="false">1 h</button>
      <button type="button" data-t="180" aria-pressed="false">3 h</button>
    </div>
    <p id="tryb-opis" class="opis" role="status"></p>
    <p id="wybor-podpowiedz" class="opis" role="status" hidden></p>
    <div id="wybor-sekcje"></div>
    <button type="button" id="plan" class="plan" data-pilot="plan">Wróć do planu doby</button>
    <p id="reczny-stan" class="opis"></p>
    <p id="reczny" class="opis"></p>
    <p id="wybor-utrata" class="komunikat" role="status" hidden></p>
    <details id="nied" class="nied" hidden>
      <summary id="nied-sum">Niedostępne (0)</summary>
      <ul id="nied-lista" class="nied"></ul>
    </details>
    <button type="button" id="pokaz-wszystkie" aria-pressed="false">Pokaz wszystkich ekranów (po 20 s)</button>

    <details class="sekcja" id="rys-sek">
      <summary>Rysowanie</summary>
      <div>
        <div id="rys-baner" class="baner szary" role="status"></div>
        <p id="rys-tryb-opis" class="opis" role="status"></p>
        <button type="button" id="rys-pokaz" class="glowny">Pokaż rysunek na tablicy</button>
        <button type="button" id="rys-plan" class="plan" hidden>Zdejmij rysunek z tablicy (plan)</button>
        <p class="opis">Czas pokazywania wybierasz nad listą ekranów (Na stałe, 15 min, 1 h, 3 h).</p>
        <div id="rys-info" class="opis" role="status" hidden></div>
        <p id="rys-zajete" class="komunikat" role="status" hidden></p>

        <h3>Płótno 128 x 64</h3>
        <div id="rys-studio">
          <div id="rys-fs-bar">
            <span class="t" id="rys-fs-t">Rysowanie</span>
            <button type="button" id="rys-fs-obroc" aria-pressed="true">Obróć</button>
            <button type="button" id="rys-fs-siatka" aria-pressed="true">Siatka</button>
            <button type="button" id="rys-fs-zamknij">Zamknij</button>
          </div>
          <div id="rys-box">
            <div class="stage" id="rys-stage" role="img" aria-label="Płótno do rysowania, 128 na 64 diody">
              <canvas id="rys-c" width="128" height="64"></canvas>
              <canvas id="rys-siatka" width="1024" height="512"></canvas>
            </div>
          </div>
          <div class="odczyt"><span id="rys-odczyt-poz">dioda x ?, y ?</span><span id="rys-odczyt-zmiany">nie rysujesz</span></div>
          <div id="rys-tools">
            <div class="pal" id="rys-pal" role="group" aria-label="Kolory"></div>
            <div class="narz" id="rys-narz">
              <button type="button" data-g="1" aria-pressed="false" aria-label="Grubość 1 dioda"><span class="kropka k1"></span>1</button>
              <button type="button" data-g="2" aria-pressed="false" aria-label="Grubość 2 diody"><span class="kropka k2"></span>2</button>
              <button type="button" data-g="3" aria-pressed="true" aria-label="Grubość 3 diody"><span class="kropka k3"></span>3</button>
              <button type="button" id="rys-gumka" aria-pressed="false">Gumka</button>
              <button type="button" id="rys-cofnij" disabled>Cofnij</button>
              <button type="button" id="rys-ponow" disabled>Ponów</button>
              <button type="button" id="rys-wyczysc" class="ostrozny tylko-normalnie">Wyczyść</button>
              <button type="button" id="rys-fs-otworz" class="tylko-normalnie">Pełny ekran</button>
            </div>
            <div class="odczyt normalnie"><span id="rys-kroki"></span><label class="cb"><input type="checkbox" id="rys-siatka-chk" checked> siatka</label></div>
          </div>
        </div>
        <p class="opis">Gumka przywraca czarne tło. Cofnij i Ponów działają na całe pociągnięcie (od dotknięcia do uniesienia palca). Biały zużywa najwięcej prądu (niżej). Pierwsze dotknięcie płótna zaczyna sesję rysowania, tylko jeden telefon rysuje naraz.</p>
        <button type="button" id="rys-zakoncz" hidden>Zakończ rysowanie (zwolnij płótno)</button>

        <h3>Prąd i jasność</h3>
        <div class="miernik" aria-hidden="true"><i id="rys-m-pasek"></i><s id="rys-m-limit"></s></div>
        <div class="skala" aria-hidden="true"><span>0 A</span><span>kreska: limit prądu</span><span>4 A</span></div>
        <dl class="stan">
          <div><dt>Szacunek prądu</dt><dd id="rys-p-prad">0,8 A</dd></div>
          <div><dt>Jasność na tablicy</dt><dd id="rys-p-jasn">-</dd></div>
        </dl>
        <div id="rys-p-ostrz" class="ostrzezenie" role="status" hidden></div>
        <p class="opis" id="rys-p-info"></p>

        <h3>Moje rysunki (zapis w pamięci tablicy)</h3>
        <p class="opis">Zapis idzie do pamięci plików tablicy, tylko po dotknięciu "Zapisz". Do 16 rysunków, zostają po restarcie i po wyłączeniu zasilania. Pozycja "Szkic" zapisuje się sama, gdy przez 10 minut nikt nie rysuje (jedna kopia, nadpisywana).</p>
        <div class="wiersz"><input type="text" id="rys-nazwa" maxlength="16" placeholder="nazwa rysunku (do 16 znaków)" aria-label="Nazwa rysunku"></div>
        <div class="wiersz"><select id="rys-gdzie" aria-label="Gdzie zapisać"></select><button type="button" id="rys-zapisz">Zapisz</button></div>
        <div id="rys-lista"></div>
        <p class="opis" id="rys-lista-suma"></p>

        <details class="nied">
          <summary>Jak to działa (skrót)</summary>
          <div class="opis">
            <p><b>Na tablicy jest jedno płótno</b> (24 576 bajtów w pamięci PSRAM). Telefon wysyła tylko małe paczki z pociągnięciami co ok. 80 ms, nie obrazy.</p>
            <p><b>Na czas:</b> rysunek jest na tablicy do końca czasu (nawet gdy zamkniesz stronę), potem tablica wraca do tego, co było. Płótno zostaje jeszcze 10 minut w pamięci, potem zapisuje się jako "Szkic".</p>
            <p><b>Na stałe:</b> tablica pokazuje <b>zapisany</b> rysunek i po restarcie sama go wczytuje. Niezapisanego nie da się pokazać na stałe.</p>
            <p><b>Jasność i prąd:</b> rysunek podlega jasności z planu, suwakowi i ogranicznikowi prądu jak każdy ekran. Zbyt jasny rysunek tablica przyciemnia w całości.</p>
          </div>
        </details>
      </div>
    </details>

    <ul id="alarmy-wywolane" class="karty" aria-label="Wywołane alarmy cen"></ul>

    <details class="sekcja" id="alarmy-sek">
      <summary>Alarmy cen</summary>
      <div>
        <p class="opis">Dla pozycji paska notowań: próg górny (alarm, gdy cena dojdzie do niego od dołu) i dolny (gdy spadnie do niego od góry). Można ustawić jeden albo oba. Alarmy sprawdza tablica przy każdym nowym pliku z danymi.</p>
        <ul id="alarmy-progi" class="karty"></ul>
        <h3>Dodaj pozycję</h3>
        <div class="wiersz">
          <select id="alarmy-nowa" aria-label="Pozycja paska"></select>
          <button type="button" id="alarmy-dodaj">Dodaj</button>
        </div>
        <button type="button" id="alarmy-zapisz" class="glowny">Zapisz progi na tablicy</button>
        <p id="alarmy-miejsce" class="opis"></p>
        <p class="opis">Alarm zapala się raz i znowu dopiero, gdy cena cofnie się o 0,5% progu i ponownie go przekroczy. Baner jest na ekranie Notowania zamiast paska; znika po cofnięciu ceny, po 6 godzinach albo przyciskiem Skasuj alarm. Przy starych danych alarm stoi.</p>
      </div>
    </details>
    <p id="alarmy-wynik" role="status" hidden></p>

    <details class="sekcja" id="napis-sek">
      <summary>Napis i odliczanie</summary>
      <div>
        <p id="napis-stan" class="opis" role="status"></p>
        <label>Napis (do 40 znaków)
          <input id="napis-tekst" maxlength="120" autocomplete="off" autocapitalize="characters" spellcheck="false" placeholder="np. Obiad o 18:00">
        </label>
        <p id="napis-podglad" class="opis" role="status"></p>
        <div class="wiersz kolory-napisu" role="group" aria-label="Kolor napisu">
          <button type="button" data-nk="0" class="nk0" aria-pressed="true">Bursztyn</button>
          <button type="button" data-nk="1" class="nk1" aria-pressed="false">Biały</button>
          <button type="button" data-nk="2" class="nk2" aria-pressed="false">Błękit</button>
          <button type="button" data-nk="3" class="nk3" aria-pressed="false">Żółty</button>
        </div>
        <div class="wiersz">
          <button type="button" id="napis-zapisz" class="glowny">Zapisz napis</button>
          <button type="button" id="napis-usun" class="ostrozny">Usuń napis</button>
        </div>
        <h3>Na pasku Notowań (zamiast cen)</h3>
        <div class="wiersz">
          <button type="button" data-npas="15">15 min</button>
          <button type="button" data-npas="60">1 h</button>
          <button type="button" data-npas="180">3 h</button>
          <button type="button" data-npas="1440">24 h</button>
        </div>
        <button type="button" id="napis-zdejmij" hidden>Zdejmij napis z paska</button>
        <h3>Pełny ekran (napis i odliczania na zmianę co 8 s)</h3>
        <div class="wiersz">
          <button type="button" data-nekran="0">Na stałe</button>
          <button type="button" data-nekran="15">15 min</button>
          <button type="button" data-nekran="60">1 h</button>
          <button type="button" data-nekran="180">3 h</button>
        </div>
        <h3>Odliczanie do daty (do trzech)</h3>
        <ul id="odl-lista" class="karty"></ul>
        <p id="odl-opis" class="opis"></p>
        <label>Nazwa (do 16 znaków)
          <input id="odl-nazwa" maxlength="48" autocomplete="off" autocapitalize="characters" placeholder="np. Urlop">
        </label>
        <p id="odl-podglad" class="opis"></p>
        <label>Data <input type="date" id="odl-data" min="2026-01-01" max="2053-12-31"></label>
        <label>Kolor
          <select id="odl-kolor">
            <option value="0">bursztyn</option>
            <option value="1">biały</option>
            <option value="2">błękit</option>
            <option value="3">żółty</option>
          </select>
        </label>
        <label class="cb"><input type="checkbox" id="odl-pasek" checked> Pokazuj także w pasku Notowań</label>
        <button type="button" id="odl-dodaj" class="glowny">Dodaj odliczanie</button>
        <div id="napis-wynik" class="dobry" role="status" hidden></div>
        <p class="opis">W dniu docelowym tablica pokazuje DZIS, dzień później odliczanie znika samo. Polskie litery tablica pokazuje bez ogonków. Pasek i wybór na czas znikają po restarcie, napis i odliczania zostają.</p>
      </div>
    </details>

    <details class="sekcja" id="plan-sek">
      <summary>Plan doby</summary>
      <div>
        <div class="status">
          <span id="plan-pig-rodzaj" class="pig">Plan domyślny</span>
          <span id="plan-pig-nowy" class="pig nowy" hidden>Niezapisane zmiany</span>
        </div>
        <p id="plan-rodzaj-opis" class="opis"></p>
        <dl class="teraz" id="plan-teraz" aria-live="polite"></dl>

        <div class="zakladki" role="tablist" aria-label="Rodzaj dnia">
          <button type="button" role="tab" id="plan-z-rob" data-tab="rob" aria-selected="true">Dni robocze<small>pon - pt</small></button>
          <button type="button" role="tab" id="plan-z-wek" data-tab="wek" aria-selected="false">Weekend<small>sob - nd</small></button>
        </div>
        <p id="plan-dzis" class="opis"></p>

        <div class="os">
          <div class="os-pas" id="plan-os-pas" role="img" aria-label="Oś doby"></div>
          <div class="os-okna" id="plan-os-okna"></div>
          <div class="os-godz"><span class="g0">0</span><span class="g25">6</span><span class="g50">12</span><span class="g75">18</span><span class="g100">24</span></div>
        </div>
        <p class="legenda">Kreski pod osią: okienka mapy (:00 i :30, 2 min).</p>

        <ul class="przedzialy" id="plan-lista"></ul>
        <p id="plan-lista-uw" class="opis"></p>

        <div class="wiersz">
          <button type="button" id="plan-dodaj">Dodaj przedział</button>
          <button type="button" id="plan-kopiuj">Skopiuj do weekendu</button>
        </div>

        <div id="plan-forma" class="forma" hidden>
          <h3 id="plan-f-tyt">Nowy przedział</h3>
          <label class="cb"><input type="checkbox" id="plan-f-cala"> Cała doba (24 h)</label>
          <div class="czas" id="plan-f-czas">
            <div><span class="et">Od</span><div class="para"><select id="plan-od-g" aria-label="Od, godzina"></select><select id="plan-od-m" aria-label="Od, minuta"></select></div></div>
            <div><span class="et">Do</span><div class="para"><select id="plan-do-g" aria-label="Do, godzina"></select><select id="plan-do-m" aria-label="Do, minuta"></select></div></div>
          </div>
          <p id="plan-f-przez" class="opis"></p>
          <h3>Ekran</h3>
          <div id="plan-f-kafle" class="kafle"></div>
          <details class="nied" id="plan-f-nied"><summary id="plan-f-nied-sum">Niedostępne (0)</summary><ul class="nied" id="plan-f-nied-lista"></ul></details>
          <label class="cb" id="plan-f-okno-w"><input type="checkbox" id="plan-f-okno"> Mapa w okienkach: o :00 i :30 na 2 minuty</label>
          <div class="skutek" id="plan-f-skutek" aria-live="polite"></div>
          <div id="plan-f-blad" class="komunikat" role="alert" hidden></div>
          <div class="wiersz"><button type="button" id="plan-f-ok" class="glowny">Wstaw przedział</button><button type="button" id="plan-f-anuluj">Anuluj</button></div>
        </div>

        <h3>Święta</h3>
        <label class="cb"><input type="checkbox" id="plan-swieta" checked> Od 1.12 do 6.01 w okienkach mapy pokaż ekran świąteczny F5 zamiast mapy</label>
        <p class="opis" id="plan-swieta-opis"></p>

        <div id="plan-wynik" class="dobry" role="status" hidden></div>
        <div class="wiersz">
          <button type="button" id="plan-zapisz" class="glowny">Zapisz na tablicy</button>
          <button type="button" id="plan-cofnij">Cofnij zmiany</button>
        </div>
        <p class="opis" id="plan-rozmiar"></p>
        <div class="wiersz"><button type="button" id="plan-domyslny" class="ostrozny">Przywróć domyślny</button></div>

        <details class="nied" id="plan-wzory">
          <summary>Gotowe wzory</summary>
          <div class="wiersz kolumna">
            <button type="button" data-wzor="dom">Jak dziś: same NOTOWANIA całą dobę</button>
            <button type="button" data-wzor="przyklad">Przykład: 7-17 NOTOWANIA, 17-22 mapa, 22-7 niebo</button>
            <button type="button" data-wzor="pelny">Pełny plan: dzień z mapą co 30 min, noc cyklem</button>
          </div>
          <p class="opis">Wzór wypełnia obie zakładki. Nic nie jest zapisane na tablicy, dopóki nie dotkniesz "Zapisz na tablicy".</p>
        </details>

        <details class="nied">
          <summary>Co ma pierwszeństwo na tablicy</summary>
          <ol class="zasady">
            <li>Tylko Mandelbrot z ustawień tablicy (jeśli włączony).</li>
            <li>Ekran z listy "na czas" (kafel z czasem 15 min, 1 h, 3 h) i pokaz wszystkich ekranów.</li>
            <li>Ekran wybrany na stałe.</li>
            <li>Plan własny z tej sekcji (jeśli zapisany).</li>
            <li>Bez planu własnego: "tylko Notowania" z ustawień tablicy.</li>
          </ol>
          <p class="opis">Przycisk powrotu do planu, nad tą sekcją, kasuje pozycje 2 i 3. Plan własny nigdy nie kasuje i nie zmienia wyboru z pilota, tylko czeka pod nim. Jasność ekranu nie zależy od planu własnego: zmienia się o godzinach dnia i nocy z ustawień.</p>
        </details>
      </div>
    </details>

    <h2>Jasność</h2>
    <div class="wiersz">
      <button type="button" data-pilot="ciemniej">Ciemniej</button>
      <button type="button" data-pilot="jasniej">Jaśniej</button>
      <button type="button" id="wygas" data-pilot="wygas" aria-pressed="false">Wygaś</button>
    </div>
    <label>Jasność z suwaka: <output id="suwak-wartosc">-</output>
      <input type="range" id="suwak" min="0" max="70" step="1" value="50" aria-describedby="suwak-opis">
    </label>
    <p id="suwak-opis" class="opis" role="status"></p>
    <button type="button" id="odblokuj" aria-pressed="false">Odblokuj wyższą jasność</button>
    <button type="button" id="slonce" aria-pressed="false">Jasność według Słońca</button>
    <p id="slonce-opis" class="opis"></p>
    <div class="wiersz">
      <button type="button" data-wygas="15">Wyłącz na 15 min</button>
      <button type="button" data-wygas="30">30 min</button>
      <button type="button" data-wygas="60">60 min</button>
    </div>
    <button type="button" id="kino" aria-pressed="false">Tryb kino</button>
    <p id="kino-opis" class="opis"></p>

    <details class="sekcja">
      <summary>Maszyna czasu</summary>
      <div>
        <p class="opis">Działa na ekranach: Mapa, Księżyc i niebo, Układ Słoneczny i świąteczny. Ekran Notowania pokazuje zawsze to, co jest teraz.</p>
        <div class="wiersz">
          <label>Data <input type="date" id="czas-data" min="2000-01-01" max="2101-12-31"></label>
          <label>Godzina <input type="time" id="czas-godz" value="12:00"></label>
        </div>
        <div class="wiersz">
          <button type="button" id="czas-ustaw">Ustaw</button>
          <button type="button" id="czas-teraz">Teraz</button>
        </div>
        <div class="wiersz">
          <button type="button" data-skok="-12">-1 rok</button>
          <button type="button" data-skok="-1">-1 mies.</button>
          <button type="button" data-skok="1">+1 mies.</button>
          <button type="button" data-skok="12">+1 rok</button>
          <button type="button" data-skok="60">+5 lat</button>
        </div>
        <div class="wiersz">
          <button type="button" data-bieg="-1">&laquo; wstecz</button>
          <button type="button" data-bieg="0">pauza</button>
          <button type="button" data-bieg="1">naprzód &raquo;</button>
        </div>
        <label>Tempo
          <select id="czas-tempo">
            <option value="0">minuta na sekundę</option>
            <option value="1">godzina na sekundę</option>
            <option value="2" selected>dzień na sekundę</option>
            <option value="3">tydzień na sekundę</option>
            <option value="4">miesiąc na sekundę</option>
            <option value="5">rok na sekundę</option>
          </select>
        </label>
        <p id="czas-opis" class="opis" role="status"></p>
        <h3>Widoki zapisane (do 10, w tym telefonie)</h3>
        <div class="wiersz">
          <input id="widok-nazwa" maxlength="24" placeholder="nazwa widoku">
          <button type="button" id="widok-zapisz">Zapisz bieżący widok</button>
        </div>
        <ul id="widoki" class="opis"></ul>
      </div>
    </details>

    <details class="sekcja">
      <summary>Notowania: kraj i pasek</summary>
      <div>
        <label>Kraj w pierwszym wierszu rotacji
          <select id="kraj"></select>
        </label>
        <button type="button" id="tasma-pauza" aria-pressed="false">Zatrzymaj pasek</button>
        <div class="wiersz">
          <button type="button" data-tasma="0">Pasek 0,5x</button>
          <button type="button" data-tasma="1">1x</button>
          <button type="button" data-tasma="2">2x</button>
        </div>
        <p id="tasma-opis" class="opis"></p>
        <h3>Kolory zmian</h3>
        <div class="wiersz">
          <button type="button" id="kolory0" data-kolory="0" aria-pressed="false">zielony i czerwony</button>
          <button type="button" id="kolory1" data-kolory="1" aria-pressed="false">cyjan i pomarańcz</button>
        </div>
      </div>
    </details>

    <details class="sekcja">
      <summary>Pobór prądu i koszt</summary>
      <div>
        <label>Cena prądu (zł za kWh)
          <input type="text" inputmode="decimal" id="cena-kwh" placeholder="np. 1,10" aria-describedby="prad-opis">
        </label>
        <p id="prad-opis" class="opis" role="status"></p>
      </div>
    </details>

    <details class="sekcja">
      <summary>Ustawienia ekranów</summary>
      <div>
        <label>Heat mapy: plansza w pokazie ekranów
          <select id="heat">
            <option value="-1">rotacja co 15 s</option>
            <option value="0">S&amp;P500</option>
            <option value="1">WIG</option>
            <option value="2">STOXX600</option>
            <option value="3">KRYPTO</option>
          </select>
        </label>
        <label>Mandelbrot: paleta
          <select id="paleta">
            <option value="0">złoto i błękit</option>
            <option value="1">lód</option>
            <option value="2">szarości</option>
          </select>
        </label>
      </div>
    </details>

    <details class="sekcja">
      <summary>Dane</summary>
      <div>
        <button type="button" id="odswiez">Odśwież dane teraz</button>
        <p id="dane-opis" class="opis" role="status"></p>
      </div>
    </details>

    <details class="sekcja" id="akt-sek">
      <summary>Aktualizacja programu</summary>
      <div>
        <p id="akt-sym" class="komunikat" hidden>SYMULACJA: to udawana aktualizacja w przeglądarce. Nic nie jest pobierane ani instalowane, wersja, rozmiar i suma są przykładowe.</p>
        <dl class="stan">
          <div><dt>Wersja obecna</dt><dd id="akt-obecna">-</dd></div>
          <div><dt>Wersja dostępna</dt><dd id="akt-dost">(nie sprawdzono)</dd></div>
          <div><dt>Stan wersji</dt><dd id="akt-stan">-</dd></div>
        </dl>
        <p id="akt-opis-obecna" class="opis" hidden></p>
        <button type="button" id="akt-sprawdz" class="glowny">Sprawdź aktualizacje</button>
        <p id="akt-komunikat" class="dobry" role="status" hidden></p>
        <p id="akt-blad" class="komunikat" role="alert" hidden></p>
        <p id="akt-ostrz" class="komunikat" role="status" hidden></p>

        <div id="akt-nowa" hidden>
          <h3>Dostępna nowa wersja</h3>
          <dl class="stan">
            <div><dt>Wersja</dt><dd id="akt-d-wersja"></dd></div>
            <div><dt>Z dnia</dt><dd id="akt-d-data"></dd></div>
            <div><dt>Rozmiar</dt><dd id="akt-d-rozmiar"></dd></div>
            <div><dt>Suma SHA-256</dt><dd id="akt-d-suma"></dd></div>
          </dl>
          <p id="akt-d-opis" class="opis"></p>
          <button type="button" id="akt-instaluj" class="glowny">Zainstaluj</button>
          <p class="opis">Panele zgasną na czas zapisu. Tablica uruchomi się ponownie sama.</p>
        </div>

        <div id="akt-kod-blok" hidden>
          <h3>Potwierdź na tablicy</h3>
          <p class="opis">Na tablicy świeci czterocyfrowy kod (ważny 60 s). Przepisz go tutaj: aktualizację uruchomi tylko ktoś, kto widzi tablicę.</p>
          <label>Kod z tablicy
            <input id="akt-kod" class="akt-kod" type="text" inputmode="numeric" maxlength="4" autocomplete="off" pattern="[0-9]*" placeholder="0000">
          </label>
          <div class="wiersz">
            <button type="button" id="akt-kod-ok" class="glowny">Rozpocznij instalację</button>
            <button type="button" id="akt-kod-anuluj">Anuluj</button>
          </div>
          <p id="akt-kod-czas" class="opis"></p>
        </div>

        <div id="akt-postep" hidden>
          <h3>Instalacja <span id="akt-procent"></span></h3>
          <progress id="akt-pasek" max="100" value="0" aria-label="Postęp instalacji"></progress>
          <ul id="akt-kroki" class="akt-kroki"></ul>
          <p id="akt-postep-opis" class="opis" role="status"></p>
          <button type="button" id="akt-przerwij">Przerwij</button>
        </div>
        <p class="opis">Tablica pobiera program sama, tylko z naszych wydań, i sprawdza rozmiar oraz sumę kontrolną. Starszej wersji stąd nie zainstalujesz. Nowa wersja potwierdza się po kilku minutach pracy: restart wcześniej przywraca poprzednią.</p>
      </div>
    </details>

    <details class="sekcja" id="sekcja-diagnostyki">
      <summary>Diagnostyka</summary>
      <div>
        <p id="s-tablica" class="opis"></p>
        <h3>Test po wgraniu</h3>
        <p class="opis">Sprawdza, czy tablica nie gubi pamięci przy zwykłym używaniu pilota: cisza 130 s, pomiar, 500 zapytań o stan w tempie normalnego odświeżania, cisza 130 s, pomiar. Zaliczony, gdy wolna pamięć wewnętrzna zmieniła się najwyżej o 1 KB (1024 B), a największy wolny blok nie zmalał.</p>
        <p id="st-czas" class="opis"></p>
        <p class="opis"><b>Telefon musi przez cały test mieć włączony ekran i tę stronę na wierzchu.</b> Safari usypia kartę po zgaszeniu ekranu, a przerwany test nie może być zaliczony. W iPhonie: Ustawienia, Ekran i jasność, Autoblokada, Nigdy (po teście przywróć) i wyłączony tryb niskiego zużycia energii. W trakcie nie używaj pilota na żadnym telefonie; pozostałe przyciski na tej stronie nic wtedy nie wysyłają.</p>
        <button type="button" id="st-start" class="glowny">Uruchom test po wgraniu</button>
        <button type="button" id="st-anuluj" hidden>Anuluj test</button>
        <p id="st-sym" class="komunikat" hidden>SYMULACJA: to nie jest pomiar tablicy. Liczby o pamięci i połączeniach są udawane, a czasy skrócone.</p>
        <p id="st-postep" class="opis" role="status" hidden></p>
        <div id="st-wynik" hidden>
          <p id="st-ocena" role="status"></p>
          <textarea id="st-tekst" class="st-tekst" rows="18" readonly aria-label="Wynik testu po wgraniu"></textarea>
          <button type="button" id="st-kopiuj">Kopiuj wynik</button>
          <p id="st-kopia" class="opis" role="status"></p>
        </div>
        <h3>Odczyty</h3>
        <button type="button" id="test-paneli">Test paneli 1 min</button>
        <p class="opis">Wzornik diod na minutę, potem tablica wraca do poprzedniego ekranu.</p>
        <ul id="diagnostyka" class="opis" role="status"></ul>
        <p id="alarmy-diag" class="opis"></p>
        <button type="button" id="wyloguj" class="ostrozny">Wyloguj wszystkie telefony</button>
      </div>
    </details>
  </section>

  <script src="/pilot.js"></script>
  <script src="/plan.js"></script>
  <script src="/rysuj.js"></script>
  <script src="/napis.js"></script>
  <script src="/alarmy.js"></script>
  <script src="/akt.js"></script>
  <script src="/samotest.js"></script>
</body>
</html>
)PILOT";

const char kPilotCss[] = R"PILOT(:root { color-scheme: dark; --tlo: #0b0f14; --panel: #151b23; --tekst: #e8edf2; --przygaszony: #93a1b1; --akcent: #5ab4ff; --zly: #ff8a7a; --linia: #2b3744; }
* { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }
html { -webkit-text-size-adjust: 100%; }
body { margin: 0 auto; max-width: 30rem; padding: 16px; background: var(--tlo); color: var(--tekst); font: 16px/1.4 system-ui, sans-serif; overflow-x: hidden; }
h1 { font-size: 1.3rem; margin: 0 0 12px; }
h1 span { color: var(--akcent); font-weight: 400; }
h2 { font-size: 1rem; margin: 24px 0 8px; color: var(--akcent); }
h3 { font-size: .8rem; margin: 16px 0 6px; color: #9fb3c8; letter-spacing: .06em; text-transform: uppercase; }
canvas { width: 100%; image-rendering: pixelated; background: #000; border: 1px solid var(--linia); border-radius: 6px; display: block; aspect-ratio: 2 / 1; }
label { display: block; margin: 10px 0; color: var(--przygaszony); font-size: .9rem; }
input, select, button { font: inherit; color: var(--tekst); background: var(--panel); border: 1px solid var(--linia); border-radius: 8px; padding: 10px 12px; min-height: 44px; width: 100%; max-width: 100%; margin-top: 4px; }
#pin { letter-spacing: .3em; text-align: center; font-size: 1.4rem; }
input[type=range] { padding: 0; }
button { cursor: pointer; margin-top: 8px; touch-action: manipulation; }
button:active { background: #223041; }
button:focus { outline: none; }
:focus-visible { outline: 2px solid #fff; outline-offset: 2px; }
button[aria-pressed="true"]:not(.kafel) { background: var(--akcent); color: #06121f; border-color: var(--akcent); }
button.ostrozny { color: var(--zly); }
.wiersz { display: flex; gap: 8px; }
.wiersz > * { flex: 1; min-width: 0; }
.stan { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin: 12px 0; }
.stan div { background: var(--panel); border-radius: 8px; padding: 8px 10px; min-width: 0; }
.stan dt { font-size: .75rem; color: var(--przygaszony); }
.stan dd { margin: 2px 0 0; font-weight: 600; }
.opis { color: var(--przygaszony); font-size: .85rem; margin: 6px 0; }
ul.opis { padding-left: 1.1rem; margin: .3rem 0 1rem; overflow-wrap: anywhere; }
.komunikat { background: #3a1f1a; color: var(--zly); padding: 10px; border-radius: 8px; margin-top: 8px; }
.baner { background: #10243a; border: 1px solid var(--akcent); border-radius: 8px; padding: 8px 10px; margin: 10px 0; font-size: .9rem; }
[hidden] { display: none !important; }
/* przełącznik trybu: Na stałe, 15 min, 1 h, 3 h */
.tryb { display: grid; grid-template-columns: 1.2fr 1fr 1fr 1fr; border: 1px solid var(--linia); border-radius: 10px; overflow: hidden; margin-top: 6px; }
.tryb button { border: 0; border-left: 1px solid var(--linia); border-radius: 0; min-height: 48px; margin: 0; padding: 8px 4px; font-size: .95rem; }
.tryb button:first-child { border-left: 0; }
.tryb button[aria-pressed="true"] { background: var(--akcent); color: #06121f; font-weight: 700; }
/* kafle ekranów */
.kafle { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
.kafel { display: flex; flex-direction: column; justify-content: center; align-items: flex-start; gap: 2px; min-height: 56px; margin: 0; text-align: left; padding: 8px 10px; min-width: 0; }
.kafel .n { font-weight: 600; font-size: .95rem; line-height: 1.2; overflow-wrap: anywhere; }
.kafel .p { font-size: .72rem; color: var(--przygaszony); line-height: 1.2; overflow-wrap: anywhere; }
.kafel .z { font-size: .68rem; letter-spacing: .08em; font-weight: 700; }
.kafel.aktywny { background: var(--akcent); border-color: var(--akcent); color: #06121f; }
.kafel.aktywny .p { color: #0b2a44; }
.kafel.wroci { border-color: #7a8ea3; }
.kafel.wroci .z { color: #b9c7d6; }
.kafel.tylko-czas { border-style: dashed; color: var(--przygaszony); }
.plan { margin-top: 12px; border-color: #7a8ea3; }
.plan.wazny { background: #3a2a0a; border-color: #ff8a1a; color: #ffd9a8; font-weight: 700; }
/* zwijane sekcje */
details { margin-top: 12px; }
details.sekcja { border: 1px solid var(--linia); border-radius: 10px; margin-top: 8px; background: #10161d; padding: 0 12px; }
summary { min-height: 48px; display: flex; align-items: center; justify-content: space-between; cursor: pointer; list-style: none; font-weight: 600; }
summary::-webkit-details-marker { display: none; }
summary::after { content: "+"; color: var(--akcent); font-size: 1.3rem; }
details[open] > summary::after { content: "\2212"; }
details.sekcja > summary { color: var(--akcent); }
details.sekcja > div { padding-bottom: 12px; }
details.nied { border: 1px dashed #3a4654; border-radius: 10px; padding: 0 12px; }
details.nied > summary { color: var(--przygaszony); }
ul.nied { list-style: none; margin: 0; padding: 0 0 4px; }
ul.nied li { display: flex; justify-content: space-between; gap: 10px; padding: 10px 0; border-top: 1px solid #1e2833; font-size: .9rem; }
ul.nied .pow { color: var(--przygaszony); text-align: right; font-size: .8rem; }
/* plan doby (docs/makiety/pilot_plan_doby.html) */
.status { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; margin: 4px 0 8px; }
.pig { display: inline-block; border-radius: 999px; padding: 2px 10px; font-size: .78rem; font-weight: 600; border: 1px solid var(--linia); background: var(--panel); }
.pig.nowy { background: #3a2a0a; border-color: #ff8a1a; color: #ffd9a8; }
.pig.wlasny { background: #10243a; border-color: var(--akcent); color: #bfe1ff; }
.dobry { background: #12301f; color: #7fe0a0; padding: 10px; border-radius: 8px; margin-top: 8px; font-size: .9rem; }
.teraz { display: grid; grid-template-columns: auto 1fr; gap: 2px 10px; background: var(--panel); border-radius: 8px; padding: 8px 10px; margin: 8px 0; font-size: .92rem; }
.teraz dt { color: var(--przygaszony); font-size: .8rem; align-self: center; }
.teraz dd { margin: 0; font-weight: 600; min-width: 0; overflow-wrap: anywhere; }
.teraz dd small { font-weight: 400; color: var(--przygaszony); }
.teraz .po { color: #ffd9a8; }
.zakladki { display: grid; grid-template-columns: 1fr 1fr; border: 1px solid var(--linia); border-radius: 10px; overflow: hidden; margin-top: 10px; }
.zakladki button { border: 0; border-left: 1px solid var(--linia); border-radius: 0; min-height: 48px; margin: 0; padding: 6px 4px; font-size: .95rem; line-height: 1.2; }
.zakladki button:first-child { border-left: 0; }
.zakladki button[aria-selected="true"] { background: var(--akcent); color: #06121f; font-weight: 700; }
.zakladki small { display: block; font-weight: 400; font-size: .7rem; }
.os { position: relative; margin: 12px 0 4px; }
.os-pas { position: relative; height: 34px; border-radius: 6px; overflow: hidden; background: #000; border: 1px solid var(--linia); }
.os-seg { position: absolute; top: 0; bottom: 0; display: flex; align-items: center; justify-content: center; font-size: .62rem; font-weight: 700; color: #06121f; overflow: hidden; white-space: nowrap; border-right: 1px solid #0b0f14; }
.os-okna { position: relative; height: 9px; margin-top: 3px; }
.os-okno { position: absolute; top: 0; height: 9px; width: 3px; margin-left: -1px; border-radius: 1px; }
.os-godz { position: relative; height: 16px; font-size: .68rem; color: var(--przygaszony); }
.os-godz span { position: absolute; transform: translateX(-50%); }
.os-godz span:first-child { transform: none; }
.os-godz span:last-child { transform: translateX(-100%); }
.os-godz .g0 { left: 0; } .os-godz .g25 { left: 25%; } .os-godz .g50 { left: 50%; } .os-godz .g75 { left: 75%; } .os-godz .g100 { left: 100%; }
.wiersz.kolumna { flex-direction: column; }
.legenda { font-size: .72rem; color: var(--przygaszony); margin: 2px 0 0; }
ul.przedzialy { list-style: none; margin: 8px 0 0; padding: 0; }
.przedzial { display: grid; grid-template-columns: 10px 1fr; gap: 4px 10px; padding: 10px 0; border-top: 1px solid #1e2833; }
.przedzial .chip { width: 10px; border-radius: 3px; }
.przedzial .tx { min-width: 0; }
.przedzial .godz { font-weight: 700; }
.przedzial .godz small { font-weight: 400; color: var(--przygaszony); margin-left: 6px; }
.przedzial .ekr { font-size: .9rem; overflow-wrap: anywhere; }
.przedzial .uw { font-size: .78rem; color: #ffd9a8; margin-top: 2px; }
.przedzial .pr { grid-column: 2; display: flex; gap: 8px; }
.przedzial .pr button { flex: 1; min-height: 44px; padding: 6px 10px; margin: 0; }
.forma { border: 1px solid var(--akcent); border-radius: 10px; padding: 10px 12px 12px; margin-top: 12px; background: #0e1a27; }
.forma h3 { margin-top: 4px; }
.czas { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin: 6px 0; }
.czas > div { min-width: 0; }
.czas span.et { display: block; font-size: .8rem; color: var(--przygaszony); margin-bottom: 2px; }
.czas .para { display: flex; gap: 4px; }
.czas select { flex: 1; min-width: 0; padding: 10px 6px; margin: 0; }
.czas.wyl { opacity: .4; }
label.cb { display: flex; align-items: center; gap: 10px; min-height: 44px; margin: 2px 0; color: var(--tekst); font-size: .92rem; }
label.cb input { width: 24px; height: 24px; min-height: 0; margin: 0; flex: none; accent-color: #5ab4ff; padding: 0; }
.skutek { font-size: .85rem; background: #10161d; border: 1px solid var(--linia); border-radius: 8px; padding: 8px 10px; margin: 10px 0 0; }
.skutek b { color: var(--akcent); }
.zasady { font-size: .85rem; color: var(--przygaszony); padding-left: 20px; margin: 6px 0; }
.zasady li { margin: 3px 0; }
.glowny { background: var(--akcent); color: #06121f; border-color: var(--akcent); font-weight: 700; }
.st-tekst { width: 100%; max-width: 100%; margin-top: 8px; padding: 8px; background: var(--panel); color: var(--tekst); border: 1px solid var(--linia); border-radius: 8px; font: 16px/1.35 ui-monospace, monospace; -webkit-user-select: text; user-select: text; }
.glowny[disabled] { background: var(--panel); color: var(--przygaszony); border-color: var(--linia); font-weight: 400; }
button[disabled] { opacity: .45; cursor: default; }
/* Rysowanie z telefonu (rysuj.js, makieta docs/makiety/pilot_rysowanie.html). Uwaga: w pełnym ekranie strona jest zablokowana (body.blok). */
body.blok { position: fixed; left: 0; right: 0; top: 0; bottom: 0; overflow: hidden; overscroll-behavior: none; max-width: none; padding: 0; }
.ostrzezenie { background: #3a2a0a; border: 1px solid #ff8a1a; color: #ffd9a8; border-radius: 8px; padding: 8px 10px; margin: 10px 0; font-size: .88rem; }
.ostrzezenie[hidden], .komunikat[hidden], .baner[hidden], #rys-sek button[hidden], #rys-sek .opis[hidden] { display: none; }
#rys-sek .baner.szary { background: #10161d; border-color: var(--linia); color: var(--przygaszony); }
#rys-sek .glowny { width: 100%; min-height: 48px; }
.stage { position: relative; touch-action: none; -webkit-user-select: none; user-select: none; -webkit-touch-callout: none; border: 1px solid var(--linia); border-radius: 6px; overflow: hidden; background: #000; cursor: crosshair; margin: 0 auto; }
.stage canvas { position: absolute; left: 0; top: 0; width: auto; border: 0; border-radius: 0; transform-origin: 0 0; image-rendering: pixelated; display: block; pointer-events: none; }
#rys-siatka.wyl { display: none; }
#rys-box { display: block; }
#rys-fs-bar { display: none; align-items: center; gap: 8px; padding: calc(6px + env(safe-area-inset-top)) 8px 6px; border-bottom: 1px solid var(--linia); background: #0e141b; }
#rys-fs-bar .t { flex: 1; min-width: 0; font-size: .8rem; color: var(--przygaszony); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
#rys-fs-bar button { margin: 0; min-height: 44px; padding: 6px 10px; font-size: .9rem; }
.odczyt { display: flex; justify-content: space-between; align-items: center; gap: 8px; color: var(--przygaszony); font-size: .78rem; margin-top: 6px; }
.odczyt label.cb { margin: 0; min-height: 0; color: var(--przygaszony); }
.odczyt label.cb input { width: 18px; height: 18px; }
#rys-tools { margin-top: 8px; }
.pal { display: flex; flex-wrap: wrap; gap: 6px; }
.sw { width: 44px; height: 44px; min-height: 44px; padding: 0; margin: 0; border-radius: 10px; border: 2px solid #0b0f14; box-shadow: 0 0 0 1px var(--linia); flex: 0 0 auto; position: relative; }
button.sw[aria-pressed="true"] { box-shadow: 0 0 0 3px #fff; }
.sw.wlasny { overflow: hidden; display: block; background: conic-gradient(red, yellow, lime, cyan, blue, magenta, red); }
.sw.wlasny input { position: absolute; left: 0; top: 0; width: 100%; height: 100%; opacity: 0; padding: 0; border: 0; min-height: 0; }
.narz { display: grid; grid-template-columns: repeat(4, 1fr); gap: 8px; margin-top: 8px; }
.narz button { margin: 0; padding: 6px 4px; font-size: .9rem; line-height: 1.15; }
.kropka { display: inline-block; background: currentColor; vertical-align: middle; margin-right: 4px; }
.kropka.k1 { width: 5px; height: 5px; } .kropka.k2 { width: 9px; height: 9px; } .kropka.k3 { width: 13px; height: 13px; }
/* Napis i odliczanie (C5): kolor przycisku jest też podpisany słowem. */
.kolory-napisu button.nk0 { color: #ffb000; }
.kolory-napisu button.nk1 { color: #e6e6e6; }
.kolory-napisu button.nk2 { color: #5ab4ff; }
.kolory-napisu button.nk3 { color: #ffc400; }
.kolory-napisu button[aria-pressed="true"] { border-color: var(--akcent); border-width: 2px; font-weight: 700; }
ul.karty { list-style: none; padding: 0; margin: 6px 0; }
/* Alarmy cen: kierunek podany trójkątem i słowem, ramka bursztynowa (bez pary czerwony i zielony). */
ul.karty li.karta.alarm { border-color: #ffc400; background: #241800; }
.cena.stara { color: #ffc400; }
.znacznik-alarmu { font-size: .8rem; font-weight: 700; margin: 4px 0; }
ul.karty li.karta { border: 1px solid var(--linia); border-radius: 10px; padding: 8px 12px 10px; margin-top: 8px; overflow-wrap: anywhere; }
#napis-sek button[hidden], #napis-sek .dobry[hidden] { display: none; }
button.ostrozny.potw { background: #3a1f1a; border-color: var(--zly); font-weight: 700; }
#rys-studio.fs { position: fixed; left: 0; right: 0; top: 0; bottom: 0; width: 100%; height: 100vh; height: 100dvh; z-index: 100; background: var(--tlo); display: flex; flex-direction: column; margin: 0; }
#rys-studio.fs #rys-fs-bar { display: flex; }
#rys-studio.fs #rys-box { flex: 1 1 auto; min-height: 0; display: flex; align-items: center; justify-content: center; overflow: hidden; }
#rys-studio.fs .stage { margin: 0; }
#rys-studio.fs #rys-tools { flex: 0 0 auto; margin: 0; padding: 6px 8px calc(8px + env(safe-area-inset-bottom)); background: #0e141b; border-top: 1px solid var(--linia); }
#rys-studio.fs .pal { flex-wrap: nowrap; overflow-x: auto; touch-action: pan-x; -webkit-overflow-scrolling: touch; padding: 2px 2px 6px; }
#rys-studio.fs .odczyt, #rys-studio.fs .normalnie, #rys-studio.fs .tylko-normalnie { display: none; }
#rys-studio.fs .narz { grid-template-columns: repeat(6, 1fr); margin-top: 2px; gap: 6px; }
.miernik { position: relative; height: 14px; background: #10161d; border: 1px solid var(--linia); border-radius: 7px; overflow: hidden; margin: 8px 0 4px; }
.miernik i { position: absolute; left: 0; top: 0; bottom: 0; background: var(--akcent); }
.miernik i.duzo { background: #ff8a1a; }
.miernik s { position: absolute; top: -1px; bottom: -1px; width: 2px; background: #fff; }
.skala { display: flex; justify-content: space-between; color: var(--przygaszony); font-size: .7rem; }
.rys { padding: 10px 0; border-top: 1px solid #1e2833; }
.rys .nazwa { font-weight: 600; overflow-wrap: anywhere; }
.rys .meta { font-size: .74rem; color: var(--przygaszony); margin-bottom: 6px; }
.rys .akcje { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 6px; }
.rys .akcje button { margin: 0; padding: 6px 4px; font-size: .85rem; min-height: 44px; }

/* Aktualizacja programu (C2) */
progress { width: 100%; height: 18px; accent-color: #5ab4ff; }
.akt-kod { width: 100%; font-size: 1.4rem; text-align: center; letter-spacing: .3em; }
.akt-kroki { list-style: none; padding: 0; font-size: .9rem; }
.akt-kroki .teraz { color: #ffc400; font-weight: 700; }
)PILOT";

const char kPilotJs[] = R"PILOT(// Pilot tablicy. Strona nie liczy niczego sama: wysyła polecenia i pokazuje stan oraz klatkę z tablicy.
'use strict';
const $ = (id) => document.getElementById(id);
const EKRANY = ['Notowania', 'Mapa świata', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik diod', 'Świąteczny', 'Mandelbrot', 'Warszawa z samolotami', 'Heat mapy', 'WIG20', 'MAG 7', 'Kalendarz', 'Rysunek', 'Napis i odliczanie'];
const STANY_POBRANIA = ['błąd pobierania', 'nowe dane', 'bez zmian (dane aktualne)', 'token odrzucony: dane mogą być stare'];
const godzina = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', hour: '2-digit', minute: '2-digit' });
const dzien = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', day: '2-digit', month: '2-digit' });
let stan = null;
let sparowany = false;
let czasKlatki = 0;
let ostatniaPaleta = null;
let ostatniaHeat = null;
let suwakAktywny = false;
const TEMPA = ['minuta/s', 'godzina/s', 'dzień/s', 'tydzień/s', 'miesiąc/s', 'rok/s'];
const MAX_WIDOKOW = 10;
// Kraje rotacji w kolejności rdzenia (core/screens/day_screen.cpp, kRotation); test_pilot2 sprawdza zgodność.
const KRAJE = ['DE', 'GB', 'JP', 'FR', 'IT', 'ES', 'NL', 'CH', 'SE', 'NO', 'DK', 'FI', 'AT', 'BE', 'IE', 'PT', 'GR', 'CZ', 'HU', 'SK', 'SI', 'EE', 'LV', 'LT', 'LU', 'CA', 'MX', 'CL', 'CO', 'CR', 'AU', 'NZ', 'KR', 'IL', 'TR', 'IS'];
const TEMPA_PASKA = ['0,5x', '1x', '2x'];

// Wybór ekranów: jedna lista kafli w trzech sekcjach (Rynki, Świat i niebo, Inne). Wiersze (identyfikator, numer grupy
// rdzenia, napis, podpis) są w tej samej kolejności co tabela w rdzeniu (core/screen_choice.cpp); tests/test_wybor.cpp
// sprawdza zgodność. Dostępność każdego kafla przychodzi z tablicy (stan.wyborDost, kody ChoiceStatus), strona niczego
// sama nie ocenia. Tryb "Na stałe | 15 min | 1 h | 3 h" to minuty w poleceniu wybor (0: na stałe).
const WYBOR = [
  ['notowania', 0, 'NOTOWANIA', 'plan doby'],
  ['heat.sp500', 1, 'HEAT S&P 500', 'mapa cieplna'],
  ['heat.wig', 1, 'HEAT WIG', 'mapa cieplna'],
  ['heat.stoxx600', 1, 'HEAT STOXX 600', 'mapa cieplna'],
  ['heat.krypto', 1, 'HEAT KRYPTO', 'mapa cieplna'],
  ['omowienia.wig20', 2, 'WIG20', '20 spółek'],
  ['omowienia.mag7', 2, 'MAG 7', '7 spółek USA'],
  ['kalendarz.dzien', 3, 'KALENDARZ DZIEŃ', 'dziś'],
  ['kalendarz.tydzien', 3, 'KALENDARZ TYDZIEŃ', '7 dni'],
  ['kalendarz.miesiac', 3, 'KALENDARZ MIESIĄC', 'miesiąc'],
  ['swiat.mapa', 4, 'MAPA ŚWIATA', 'dzień i noc, zegary, ISS'],
  ['swiat.niebo', 4, 'KSIĘŻYC I NIEBO', 'faza, planety'],
  ['swiat.uklad', 4, 'UKŁAD SŁONECZNY', 'z Voyagerem 1'],
  ['swiat.swieta', 4, 'ŚWIĄTECZNY F5', 'Mikołaj, w planie 1.12-6.01'],
  ['inne.f8', 5, 'WARSZAWA, SAMOLOTY', 'F8, na żywo'],
  ['inne.mandelbrot', 5, 'MANDELBROT', 'F7, wzory'],
  ['inne.rysowanie', 5, 'RYSOWANIE', 'z telefonu'],
  ['inne.napis', 5, 'NAPIS I ODLICZANIE', 'własny tekst i daty'],
];
const SEKCJE = ['Rynki', 'Świat i niebo', 'Inne'];
const SEKCJA_GRUPY = [0, 0, 0, 0, 1, 2];  // grupa rdzenia (ChoiceGroup) -> sekcja strony
const KOLEJNOSC = [[0, 5, 6, 1, 2, 3, 4, 7, 8, 9], [10, 11, 12, 13], [14, 15, 16, 17]];  // numery wierszy w kolejności kafli
const TYLKO_NA_CZAS = ['inne.f8'];  // rdzeń odrzuca je "na stałe" (F8: stałe odpytywanie adsb.fi)
const POWODY_WYBORU = ['', 'w budowie', 'wyłączone w ustawieniach', 'brak danych', 'czekam na dane z sieci'];
const NAZWY_TRYBU = { 15: '15 minut', 60: '1 godzinę', 180: '3 godziny' };
let tryb = 0;  // minuty wyboru z przełącznika, 0: na stałe
let podpowiedz = '';
let ostatniOpisWyboru = '';

// Zapytania do tablicy. Nagłówek X-Pilot zabezpiecza polecenia przed wysłaniem z cudzej strony.
// Transport: polecenia (POST) idą jedno po drugim w kolejce (tablica obsługuje kilka połączeń, ale nie ma po co ich
// mnożyć), błąd sieci ponawiamy po cichu (do 4 prób), a zapytania stanu i klatki pomijamy, gdy kolejka jest zajęta.
let wKolejce = 0;
let lancuch = Promise.resolve();
let bledyZRzedu = 0;
const CZEKANIA_PONOWIEN = [250, 600, 1200];
// Tempo normalnego odświeżania stanu; "Test po wgraniu" (samotest.js) pyta w tym samym tempie.
const ODSTEP_STANU_MS = 3000;
// "Test po wgraniu" włącza wstrzymanie: tablica ma dostawać tylko zapytania testu, także w ciszy żadnych innych.
let pilotWstrzymany = false;

async function wyslijRaz(adres, metoda, tresc) {
  const opcje = {
    method: metoda,
    credentials: 'same-origin',
    cache: 'no-store',
    headers: metoda === 'POST' ? { 'X-Pilot': '1' } : {},
  };
  if (tresc !== undefined) {  // plan doby: ładunek szesnastkowy w treści (polecenia z ?c= treści nie mają)
    opcje.body = tresc;
    opcje.headers['Content-Type'] = 'text/plain';
  }
  const odpowiedz = await fetch(adres, opcje);
  if (odpowiedz.status === 401) {
    pokazParowanie();
    throw new Error('brak parowania');
  }
  return odpowiedz;
}

function polaczono(ok) {
  if (ok) {
    bledyZRzedu = 0;
    if ($('laczenie')) $('laczenie').hidden = true;
  } else {
    bledyZRzedu++;
    if ($('laczenie')) $('laczenie').hidden = false;  // stan "łączenie..." zamiast błędu
  }
}

async function zPonowieniami(adres, metoda, tresc) {
  for (let proba = 0; ; proba++) {
    try {
      const odpowiedz = await wyslijRaz(adres, metoda, tresc);
      if (odpowiedz.status >= 500 && proba < CZEKANIA_PONOWIEN.length) throw new TypeError('tablica zajęta');
      polaczono(true);
      return odpowiedz;
    } catch (blad) {
      if (blad.message === 'brak parowania') throw blad;
      polaczono(false);
      if (proba >= CZEKANIA_PONOWIEN.length) throw blad;
      await new Promise((r) => setTimeout(r, CZEKANIA_PONOWIEN[proba]));
    }
  }
}

function wyslij(adres, metoda = 'GET', tresc) {
  if (pilotWstrzymany) return Promise.reject(new Error('trwa test po wgraniu'));
  if (metoda !== 'POST') return zPonowieniami(adres, metoda);
  wKolejce++;
  const wynik = lancuch.then(() => zPonowieniami(adres, metoda, tresc));
  lancuch = wynik.then(() => {}, () => {}).then(() => { wKolejce--; });
  return wynik;
}

// Co pokazać w sekcji Ekrany (czyste funkcje, testowane w tests/pilot_js/wybor.test.js).
function kodWyboru(s, indeks) {
  return indeks === 0 ? 0 : (s && s.wyborDost && s.wyborDost[indeks] !== undefined ? s.wyborDost[indeks] : 4);
}

function tylkoNaCzas(indeks) {
  return TYLKO_NA_CZAS.includes(WYBOR[indeks][0]);
}

function powodWyboru(s, indeks) {
  const kod = kodWyboru(s, indeks);
  if (kod === 2 && tylkoNaCzas(indeks)) return 'próby F8 wyłączone w ustawieniach';
  if (kod === 3 && WYBOR[indeks][0] === 'inne.napis') return 'brak napisu i odliczania';
  return POWODY_WYBORU[kod] ?? 'niedostępny';
}

function wyborStaly(s) {
  return s && s.wybor > 0 && WYBOR[s.wybor] ? s.wybor : 0;
}

// Wiersz wyboru na czas, który jeszcze trwa (wg zegara tablicy), albo -1.
function wyborCzasowy(s) {
  return s && s.wyborCzas >= 0 && WYBOR[s.wyborCzas] && s.wyborCzasDo > s.teraz ? s.wyborCzas : -1;
}

// Jedno źródło prawdy o tym, co jest na tablicy: kafel "Ekran", aktywny kafel, baner i napis pod "Wróć do planu doby"
// biorą wszystko stąd (wyborCzas, wybor, ekran ze stanu tablicy). Numer wiersza kafla dla ekranu pokazywanego z planu doby.
const WIERSZ_EKRANU = { 0: 0, 1: 10, 2: 11, 3: 12, 5: 13, 6: 15, 7: 14, 13: 17 };  // EKRANY -> wiersz WYBOR (wzornik i heat bez kafla)
function naTablicy(s) {
  const czasowy = wyborCzasowy(s);
  const staly = wyborStaly(s);
  if (czasowy >= 0) return { wiersz: czasowy, nazwa: WYBOR[czasowy][2], rodzaj: 'czas', opis: `${WYBOR[czasowy][2]} do ${godzina.format(s.wyborCzasDo)}` };
  if (staly > 0) return { wiersz: staly, nazwa: WYBOR[staly][2], rodzaj: 'stale', opis: `${WYBOR[staly][2]} na stałe` };
  const wiersz = s && s.ekran !== undefined ? (WIERSZ_EKRANU[s.ekran] ?? -1) : 0;
  const nazwa = wiersz >= 0 ? WYBOR[wiersz][2] : String(EKRANY[s && s.ekran] ?? '?').toLocaleUpperCase('pl');
  return { wiersz, nazwa, rodzaj: s && s.reczny ? 'reczny' : 'plan', opis: s && s.reczny ? `${nazwa} ręcznie${s.recznyDo > 0 ? ' do ' + godzina.format(s.recznyDo) : ''}` : `plan doby (${nazwa})` };
}

function opisUtratyWyboru(s) {
  if (!s || !(s.wyborBrak > 0) || !WYBOR[s.wyborBrakWiersz]) return '';
  return `Ekran ${WYBOR[s.wyborBrakWiersz][2]} przestał być dostępny (${POWODY_WYBORU[s.wyborBrak] ?? 'niedostępny'}). Tablica wróciła do NOTOWAŃ.`;
}

function opisWyboru(s, minuty) {
  const staly = wyborStaly(s);
  const czasowy = wyborCzasowy(s);
  const aktywny = naTablicy(s).wiersz;
  const dostepny = (i) => kodWyboru(s, i) === 0;
  return {
    sekcje: KOLEJNOSC.map((lista, nr) => ({
      nazwa: SEKCJE[nr],
      kafle: lista.filter(dostepny).map((i) => ({
        indeks: i, napis: WYBOR[i][2], podpis: WYBOR[i][3],
        aktywny: i === aktywny,
        wroci: czasowy >= 0 && i === staly && i !== aktywny,
        tylkoNaCzas: tylkoNaCzas(i) && minuty === 0,
      })),
    })),
    niedostepne: WYBOR.map((w, i) => ({ indeks: i, napis: w[2], powod: powodWyboru(s, i) })).filter((w) => !dostepny(w.indeks)),
    baner: czasowy >= 0
      ? `Na tablicy: ${naTablicy(s).opis}, potem wraca: ${staly > 0 ? WYBOR[staly][2] : 'plan doby (NOTOWANIA)'}.`
      : '',
    planWazny: czasowy >= 0 || staly > 0,
    utrata: opisUtratyWyboru(s),
    opis: minuty === 0
      ? 'Dotknięty ekran zostaje na tablicy do zmiany, także po restarcie.'
      : `Dotknięty ekran pokaże się na ${NAZWY_TRYBU[minuty] ?? minuty + ' min'}, potem tablica wróci do poprzedniego.`,
  };
}

// Nieaktywny kafel niczego nie wysyła (tablica też by odrzuciła, ale telefon nawet nie pyta). Kafel "tylko na czas"
// (F8) bez wybranego czasu podpowiada, jak go użyć.
function wybierz(indeks) {
  if (kodWyboru(stan, indeks) !== 0) return Promise.resolve(false);
  if (tylkoNaCzas(indeks) && tryb === 0) {
    podpowiedz = `${WYBOR[indeks][2]} działa tylko na czas: wybierz 15 min, 1 h albo 3 h nad listą.`;
    pokazWybor();
    return Promise.resolve(false);
  }
  podpowiedz = '';
  // Kafel RYSOWANIE otwiera sekcję rysowania (rysuj.js) i pokazuje rysunek w wybranym czasie.
  if (WYBOR[indeks][0] === 'inne.rysowanie' && typeof RYS_KAFEL === 'function') return RYS_KAFEL();
  return polecenie('wybor', indeks, tryb).then(() => true);
}

function znak(klasa, tekst) {
  const e = document.createElement('span');
  e.className = klasa;
  e.textContent = tekst;
  return e;
}

function kafel(k) {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = 'kafel' + (k.aktywny ? ' aktywny' : k.wroci ? ' wroci' : '') + (k.tylkoNaCzas ? ' tylko-czas' : '');
  b.setAttribute('aria-pressed', String(k.aktywny));
  b.append(znak('n', k.napis), znak('p', k.podpis));
  if (k.aktywny) b.append(znak('z', 'AKTYWNY'));
  else if (k.wroci) b.append(znak('z', 'WRÓCI TU'));
  else if (k.tylkoNaCzas) b.append(znak('z', 'tylko na czas'));
  if (k.tylkoNaCzas) b.setAttribute('aria-disabled', 'true');
  b.addEventListener('click', () => { wybierz(k.indeks).catch(() => {}); });
  return b;
}

function pokazWybor() {
  const o = opisWyboru(stan, tryb);
  const slad = JSON.stringify(o);
  if (slad !== ostatniOpisWyboru) {  // bez przebudowy kafli, gdy nic się nie zmieniło (klik w trakcie odświeżenia)
    ostatniOpisWyboru = slad;
    $('wybor-sekcje').replaceChildren(...o.sekcje.map((sekcja) => {
      const blok = document.createElement('div');
      const naglowek = document.createElement('h3');
      naglowek.textContent = sekcja.nazwa;
      const siatka = document.createElement('div');
      siatka.className = 'kafle';
      siatka.append(...sekcja.kafle.map(kafel));
      blok.append(naglowek, siatka);
      return blok;
    }));
    $('nied-sum').textContent = `Niedostępne (${o.niedostepne.length})`;
    $('nied-lista').replaceChildren(...o.niedostepne.map((w) => {
      const li = document.createElement('li');
      li.append(znak('', w.napis), znak('pow', w.powod));
      return li;
    }));
  }
  $('nied').hidden = o.niedostepne.length === 0;
  $('tryb-opis').textContent = o.opis;
  $('wybor-podpowiedz').textContent = podpowiedz;
  $('wybor-podpowiedz').hidden = !podpowiedz;
  $('wybor-baner').textContent = o.baner;
  $('wybor-baner').hidden = !o.baner;
  $('plan').className = 'plan' + (o.planWazny ? ' wazny' : '');
  $('s-ekran').textContent = naTablicy(stan).nazwa;
  $('reczny-stan').textContent = 'Na tablicy: ' + naTablicy(stan).opis + '.';
  $('wybor-utrata').textContent = o.utrata;
  $('wybor-utrata').hidden = !o.utrata;
}

function ustawTryb(minuty) {
  tryb = minuty;
  podpowiedz = '';
  for (const b of document.querySelectorAll('[data-t]')) b.setAttribute('aria-pressed', String(Number(b.dataset.t) === minuty));
  pokazWybor();
}

function pokazParowanie() {
  sparowany = false;
  $('parowanie').hidden = false;
  $('pilot').hidden = true;
}

function pokazPilota() {
  sparowany = true;
  $('parowanie').hidden = true;
  $('pilot').hidden = false;
}

async function polecenie(nazwa, wartosc = 0, minuty = 0) {
  const odpowiedz = await wyslij(`/api/polecenie?c=${nazwa}&v=${wartosc}&min=${minuty}`, 'POST');
  if (!odpowiedz.ok) komunikat('Tablica odrzuciła polecenie.');
  zaplanujStan();
}

// Po serii kliknięć jeden odczyt stanu, nie po jednym na każde.
let stanZaplanowany = null;
function zaplanujStan() {
  clearTimeout(stanZaplanowany);
  stanZaplanowany = setTimeout(odswiezStan, 300);
}

function komunikat(tekst) {
  const e = $('alarm');
  e.textContent = tekst;
  e.hidden = !tekst;
}

function opisGodziny(ms) {
  return ms > 0 ? `${godzina.format(ms)} (${dzien.format(ms)})` : 'brak';
}

let ostatniaDiagnostyka = {};
let diagnostykaWDrodze = null;

// Jedno zapytanie o Diagnostykę naraz: szybkie klikanie i zwykły cykl czekają na to samo.
function pobierzDiagnostyke() {
  diagnostykaWDrodze ||= wyslij('/api/diagnostyka')
    .then((odpowiedz) => odpowiedz.json())
    .then((dane) => { ostatniaDiagnostyka = dane; })
    .finally(() => { diagnostykaWDrodze = null; });
  return diagnostykaWDrodze;
}

// Po rozwinięciu sekcji listy są od razu, bez czekania na następne odświeżenie.
async function poRozwinieciuDiagnostyki() {
  if (!$('sekcja-diagnostyki').open || !sparowany || pilotWstrzymany || !stan) return;
  try {
    await pobierzDiagnostyke();
  } catch {
    return;  // następny cykl odświeżania spróbuje ponownie
  }
  stan = { ...stan, ...ostatniaDiagnostyka };
  pokazDiagnostyke();
}

async function odswiezStan() {
  if (!sparowany || pilotWstrzymany || document.hidden || wKolejce > 0) return;  // ukryta karta i kolejka poleceń nie męczą tablicy
  try {
    const odpowiedz = await wyslij('/api/stan');
    stan = await odpowiedz.json();
    // Rzadko czytane wiersze Diagnostyki są pod osobnym adresem i tylko przy rozwiniętej sekcji.
    if ($('sekcja-diagnostyki').open) await pobierzDiagnostyke();
    stan = { ...ostatniaDiagnostyka, ...stan };
  } catch {
    if (sparowany && bledyZRzedu >= 6) komunikat('Brak połączenia z tablicą. Czy telefon jest w sieci domowej?');
    return;
  }
  if (bledyZRzedu === 0 && $('alarm').textContent.startsWith('Brak połączenia')) komunikat('');
  komunikat(stan.brakDostepu ? 'Tablica nie ma dostępu do danych (token). Pokazuje ostatnie dane.' : '');
  $('s-jasnosc').textContent = stan.wygaszona ? 'wygaszona' : `${Math.round(stan.jasnosc)}%`;
  $('s-prad').textContent = `${stan.prad.toLocaleString('pl-PL')} A`;
  $('s-dane').textContent = opisGodziny(stan.daneZ);
  $('wygas').textContent = stan.wygaszona ? 'Włącz' : 'Wygaś';
  $('wygas').setAttribute('aria-pressed', String(stan.wygaszona));
  $('slonce').setAttribute('aria-pressed', String(stan.slonce));
  $('slonce').textContent = `Jasność według Słońca: ${stan.slonce ? 'włączona' : 'wyłączona'}`;
  $('slonce-opis').textContent = stan.slonce
    ? 'Płynnie w zmierzchu cywilnym, według wysokości Słońca dla lokalizacji z ustawień.' + (stan.slonceTryb >= 0 ? ' Przełączone w pilocie do polecenia "Wróć do planu".' : '')
    : 'Obowiązuje plan godzinowy.' + (stan.slonceTryb >= 0 ? ' Przełączone w pilocie do polecenia "Wróć do planu".' : '');
  pokazWybor();
  pokazJasnosc();
  pokazPrad();
  pokazKrajIPasek();
  pokazWygaszanieIKolory();
  pokazCzas();
  pokazBaner();
  const czesci = [];
  if (stan.jasnoscReczna) czesci.push(`Jasność ręcznie ${stan.jasnoscReczna > 0 ? '+' : ''}${stan.jasnoscReczna} punktów.`);
  $('reczny').textContent = czesci.join(' ');
  // Listy pokazują faktyczny stan tablicy po każdej zmianie, także gdy zostały zaznaczone w telefonie.
  if (stan.paleta !== ostatniaPaleta) {
    ostatniaPaleta = stan.paleta;
    $('paleta').value = String(stan.paleta);
  }
  if (stan.heat !== undefined && stan.heat !== ostatniaHeat) {
    ostatniaHeat = stan.heat;
    $('heat').value = String(stan.heat);
  }
  $('dane-opis').textContent = `Dane z godziny ${opisGodziny(stan.daneZ)}. Ostatnie sprawdzenie ${opisGodziny(stan.pobranie)}` +
    (stan.pobranieStan >= 0 ? `: ${STANY_POBRANIA[stan.pobranieStan]}` : '') + '.';
  pokazDiagnostyke();
  $('s-tablica').textContent = `Wersja ${stan.wersja}. Wolna pamięć ${Math.round(stan.pamiec / 1024)} KB ` +
    `(wewnętrzna najmniej ${Math.round(stan.pamiecWewMin / 1024)} KB). WiFi ${stan.rssi} dBm.`;
}

// Prąd dla jasności p (model tablicy jest liniowy w jasności: spoczynek plus część zależna od klatki).
function pradDla(p) {
  return stan.pradSpoczynek + (stan.pradPrzy100 - stan.pradSpoczynek) * p / 100;
}

// Jasność, przy której prąd dochodzi do limitu (twardy sufit 4,0 A i limit z ustawień), dla bieżącej klatki.
function limitJasnosci() {
  const zakres = stan.pradPrzy100 - stan.pradSpoczynek;
  if (!(zakres > 0)) return 100;
  return Math.max(0, Math.min(100, (stan.limitPradu - stan.pradSpoczynek) / zakres * 100));
}

// Pobór prądu: dane z modelu tablicy (nie pomiar z watomierza). Cenę kWh wpisuje właściciel, zapis tylko w telefonie.
function pokazPrad() {
  const el = $('prad-opis');
  if (!(stan.pradSekund > 0)) { el.textContent = 'Brak danych o poborze.'; return; }
  const fmt = (x, d) => x.toLocaleString('pl-PL', { maximumFractionDigits: d });
  const wat = stan.pradTeraz * 5 / 0.9;
  const sred = stan.pradSredni * 5 / 0.9;
  const kwhDoba = sred * 24 / 1000;
  const tekst = [`Teraz ok. ${fmt(stan.pradTeraz, 2)} A (${fmt(wat, 1)} W z gniazdka).`,
    `Średnio od uruchomienia (${fmt(stan.pradSekund / 3600, 1)} h): ${fmt(stan.pradSredni, 2)} A, ${fmt(kwhDoba, 2)} kWh na dobę.`];
  const cena = parseFloat(String($('cena-kwh').value).replace(',', '.'));
  if (cena > 0) tekst.push(`Przy ${fmt(cena, 2)} zł/kWh: ${fmt(kwhDoba * cena * 365, 0)} zł rocznie.`);
  else tekst.push('Wpisz cenę kWh, żeby zobaczyć koszt roczny.');
  tekst.push('Szacunek z modelu (sprawność zasilacza 90%), do potwierdzenia watomierzem.');
  el.textContent = tekst.join(' ');
}

function pokazJasnosc() {
  const odblokowane = stan.odblokowaneDo > stan.teraz;
  const suwak = $('suwak');
  suwak.max = odblokowane ? '100' : '70';
  if (!suwakAktywny) suwak.value = String(stan.suwak >= 0 ? stan.suwak : Math.min(Math.round(stan.jasnoscZadana), Number(suwak.max)));
  const p = Number(suwak.value);
  $('suwak-wartosc').textContent = `${p}%`;
  const prad = pradDla(Math.min(p, limitJasnosci()));
  const limit = limitJasnosci();
  const opis = [`Szacunek dla bieżącego ekranu: ${prad.toLocaleString('pl-PL', { maximumFractionDigits: 2 })} A, ${(prad * 5).toLocaleString('pl-PL', { maximumFractionDigits: 1 })} W (model, nie pomiar).`];
  if (p > limit + 0.05) opis.push(`Ograniczone do ${Math.floor(limit)}% (limit prądu ${stan.limitPradu.toLocaleString('pl-PL')} A).`);
  else if (stan.jasnoscZadana - stan.jasnosc > 0.5) opis.push(`Ograniczone do ${Math.round(stan.jasnosc)}% (limit prądu).`);
  opis.push(stan.suwak >= 0 ? 'Suwak zastępuje plan do "Wróć do planu" albo przez godzinę.' : 'Teraz jasność wg planu albo Słońca.');
  $('suwak-opis').textContent = opis.join(' ');
  $('odblokuj').setAttribute('aria-pressed', String(odblokowane));
  $('odblokuj').textContent = odblokowane ? `Wyższa jasność odblokowana do ${godzina.format(stan.odblokowaneDo)}: zablokuj` : 'Odblokuj wyższą jasność (powyżej 70%)';
}

// Dni od 1.01.1970 z daty RRRR-MM-DD (polecenie "czas" dostaje dzień cywilny i minutę doby, czas warszawski).
function dniOdEpoki(tekst) {
  const [r, m, d] = tekst.split('-').map(Number);
  return Math.round(Date.UTC(r, m - 1, d) / 86400000);
}

function pokazCzas() {
  const opis = $('czas-opis');
  if (!stan.czasPrzesuniety) {
    opis.textContent = 'Czas rzeczywisty. Ustaw datę albo przesuń o miesiąc lub rok.';
    return;
  }
  const dataPelna = new Intl.DateTimeFormat('pl-PL', { timeZone: 'Europe/Warsaw', year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit' });
  const bieg = stan.czasBieg === 0 ? 'stoi' : (stan.czasBieg > 0 ? 'naprzód' : 'wstecz') + ', ' + TEMPA[stan.czasTempo];
  opis.textContent = `Czas widoczny na tablicy: ${dataPelna.format(stan.czasWidok)} (${bieg}). Wraca sam do "teraz" ${godzina.format(stan.czasDo)} albo po "Wróć do planu".`;
  if (document.activeElement !== $('czas-tempo')) $('czas-tempo').value = String(stan.czasTempo);
}

// Widoki zapisane w tym telefonie (nie na tablicy): ekran, data i godzina, tempo i bieg.
function widoki() {
  try { return JSON.parse(localStorage.getItem('widoki') || '[]'); } catch { return []; }
}

function zapiszWidoki(lista) {
  try { localStorage.setItem('widoki', JSON.stringify(lista)); } catch { /* pamięć przeglądarki niedostępna */ }
  pokazWidoki();
}

function pokazWidoki() {
  const ul = $('widoki');
  ul.replaceChildren(...widoki().map((w, i) => {
    const li = document.createElement('li');
    const otworz = Object.assign(document.createElement('button'), { type: 'button', textContent: `${w.nazwa} (${EKRANY[w.ekran] ?? '?'}, ${w.data} ${w.godz})` });
    otworz.addEventListener('click', () => zastosujWidok(w).catch(() => {}));
    const usun = Object.assign(document.createElement('button'), { type: 'button', textContent: 'Usuń' });
    usun.addEventListener('click', () => zapiszWidoki(widoki().filter((_, j) => j !== i)));
    li.append(otworz, usun);
    return li;
  }));
}

async function zastosujWidok(w) {
  await polecenie('ekran', w.ekran, 60);
  await polecenie('czas', dniOdEpoki(w.data), Number(w.godz.slice(0, 2)) * 60 + Number(w.godz.slice(3, 5)));
  await polecenie('tempo', w.tempo);
  await polecenie('bieg', w.bieg);
}

// Baner: co jest teraz nadpisane w stosunku do planu i kiedy wróci samo (najbliższy koniec).
function pokazBaner() {
  const teraz = stan.teraz;
  const nadpisania = [];
  const konce = [];
  if (stan.reczny) { nadpisania.push('ekran'); if (stan.recznyDo > 0) konce.push(stan.recznyDo); }
  if (stan.suwak >= 0) { nadpisania.push('jasność z suwaka'); konce.push(stan.suwakDo); }
  if (stan.czasPrzesuniety) { nadpisania.push('maszyna czasu'); konce.push(stan.czasDo); }
  if (stan.pokazDo > teraz) { nadpisania.push('pokaz ekranów'); konce.push(stan.pokazDo); }
  if (stan.krajDo > teraz) { nadpisania.push('kraj przypięty'); konce.push(stan.krajDo); }
  if (stan.tasmaDo > teraz) { nadpisania.push('pasek notowań'); konce.push(stan.tasmaDo); }
  if (stan.kinoDo > teraz) { nadpisania.push('tryb kino'); konce.push(stan.kinoDo); }
  if (stan.wygaszona) { nadpisania.push('wygaszona'); if (stan.wygaszoneDo > 0) konce.push(stan.wygaszoneDo); }
  $('baner').hidden = nadpisania.length === 0;
  if (nadpisania.length === 0) return;
  const najblizszy = konce.length ? Math.min(...konce) : 0;
  $('baner').textContent = `Ręczne sterowanie: ${nadpisania.join(', ')}.` +
    (najblizszy > teraz ? ` Najbliższy powrót samoczynny za ${Math.max(1, Math.round((najblizszy - teraz) / 60000))} min.` : ' Bez samoczynnego powrotu.');
}

function pokazKrajIPasek() {
  const lista = $('kraj');
  if (lista.options.length === 0) {
    const brak = document.createElement('option');
    brak.value = '-1';
    brak.textContent = 'rotacja (bez przypinania)';
    lista.appendChild(brak);
    KRAJE.forEach((kod, i) => {
      const o = document.createElement('option');
      o.value = String(i);
      o.textContent = kod;
      lista.appendChild(o);
    });
  }
  const przypiety = stan.krajDo > stan.teraz ? stan.krajPrzypiety : -1;
  if (document.activeElement !== lista) lista.value = String(przypiety);
  const pauza = stan.tasmaDo > stan.teraz && stan.tasmaPauza;
  $('tasma-pauza').setAttribute('aria-pressed', String(pauza));
  $('tasma-pauza').textContent = pauza ? 'Pasek stoi: ruszaj' : 'Zatrzymaj pasek';
  const tempo = stan.tasmaDo > stan.teraz ? stan.tasmaTempo : 1;
  for (const b of document.querySelectorAll('[data-tasma]')) b.setAttribute('aria-pressed', String(Number(b.dataset.tasma) === tempo));
  const opis = [];
  if (przypiety >= 0) opis.push(`Kraj ${KRAJE[przypiety]} przypięty do ${godzina.format(stan.krajDo)}.`);
  if (pauza) opis.push(`Pasek zatrzymany do ${godzina.format(stan.tasmaDo)}.`);
  else if (tempo !== 1) opis.push(`Pasek ${TEMPA_PASKA[tempo]} do ${godzina.format(stan.tasmaDo)}.`);
  $('tasma-opis').textContent = opis.join(' ');
}

function pokazWygaszanieIKolory() {
  const pokaz = stan.pokazDo > stan.teraz;
  $('pokaz-wszystkie').setAttribute('aria-pressed', String(pokaz));
  $('pokaz-wszystkie').textContent = pokaz ? `Pokaz trwa do ${godzina.format(stan.pokazDo)}: zakończ` : 'Pokaz wszystkich ekranów (po 20 s)';
  const kino = stan.kinoDo > stan.teraz;
  $('kino').setAttribute('aria-pressed', String(kino));
  $('kino').textContent = kino ? 'Tryb kino włączony: wyłącz' : 'Tryb kino (5% przez 2 godziny)';
  $('kino-opis').textContent = kino ? `Kino do ${godzina.format(stan.kinoDo)}.` : '';
  if (stan.wygaszona && stan.wygaszoneDo > 0) $('wygas').textContent = `Włącz (samo za ${Math.max(1, Math.round((stan.wygaszoneDo - stan.teraz) / 60000))} min)`;
  for (const k of [0, 1]) $('kolory' + k).setAttribute('aria-pressed', String(stan.kolory === k));
}

// Sekcja Diagnostyka: same liczby z tablicy, bez wyliczania niczego po stronie telefonu.
function czasTrwania(sekundy) {
  const d = Math.floor(sekundy / 86400), g = Math.floor((sekundy % 86400) / 3600), m = Math.floor((sekundy % 3600) / 60);
  return d > 0 ? `${d} d ${g} h ${m} min` : g > 0 ? `${g} h ${m} min` : `${m} min ${sekundy % 60} s`;
}

function opisKodu(kod) {
  return kod === -1 ? 'brak połączenia' : `HTTP ${kod}`;
}

const NAZWY_EKRANOW = ['Notowania', 'Mapa', 'Księżyc i niebo', 'Układ Słoneczny', 'Wzornik', 'F5 święta', 'F7 Mandelbrot', 'F8 Warszawa', 'Heat mapy', 'WIG20', 'MAG 7', 'Kalendarz', 'Rysowanie'];

// Który ekran zjada stos rysowania: najmniejszy zapas spada tylko w klatce, która poszła głębiej niż dotąd. Poniżej 4 KB zapasu to usterka.
function stosyEkranow() {
  const lista = (stan.klatkiEkranow || []).filter((w) => w.stackFree > 0);
  if (lista.length === 0) return 'jeszcze brak spadku zapasu.';
  const kb = (b) => (b / 1024).toFixed(1).replace('.', ',');
  const najmniej = Math.min(...lista.map((w) => w.stackFree));
  const wiersze = lista.slice().sort((a, b) => a.stackFree - b.stackFree).map((w) => `${NAZWY_EKRANOW[w.screen] || w.screen}: ${kb(w.stackFree)} KB`);
  return `${wiersze.join('; ')}. Najmniej ma ${NAZWY_EKRANOW[lista.find((w) => w.stackFree === najmniej).screen] || '?'}: ${kb(najmniej)} KB${najmniej < 4096 ? ' (PONIŻEJ 4 KB: poprawka)' : ''}.`;
}

function czasyEkranow() {
  const lista = stan.klatkiEkranow || [];
  if (lista.length === 0) return 'jeszcze brak.';
  const ms = (us) => (us / 1000).toFixed(1);
  return lista.map((w) => `${NAZWY_EKRANOW[w.screen] || w.screen}: ${ms(w.avgUs)} / ${ms(w.maxUs)} ms (panele ${ms(w.showUs)} ms, ${w.frames} klatek)`).join('; ') + '.';
}

// Kwarantanna automatu: pozycje, których nowa wartość wyglądała na błąd źródła i nie trafiła na tablicę.
function opisKwarantanny() {
  const lista = stan.kwarantanna || [];
  if (lista.length === 0) return 'brak (żadna wartość nie jest wstrzymana).';
  return lista.map((q) => `${q.poz}: odrzucona wartość ${q.wartosc === null ? 'nieznana' : q.wartosc.toLocaleString('pl-PL')}, od ${opisGodziny(q.od)}`).join('; ') + '.';
}

// Kontrola serii automatu: wartość zamrożona (ta sama przez kilka sesji) albo źródło z datą starszą niż pokazywana.
function opisKontroliSerii() {
  const lista = stan.kontrolaSerii || [];
  if (lista.length === 0) return 'brak (żadna seria nie jest zamrożona, żadne źródło nie cofnęło daty).';
  return lista.map((k) => k.powod === 'ZAMROZONA'
    ? `${k.poz}: seria zamrożona, ostatnia prawdziwa zmiana ${k.data} (na tablicy wartość stara)`
    : `${k.poz}: źródło oddało datę ${k.data}, starszą niż pokazywana (zostaje nowsza wartość)`).join('; ') + '.';
}

// Przypomnienie z kalendarza: pozycje listy YAML bez daty, do uzupełnienia na najbliższe 30 dni.
function opisKalendarza() {
  if (!stan.kalendarzWczytany) return 'tablica nie ma pliku kalendarz.json (jeszcze nie pobrany albo go nie ma w repo, powód w wierszu pobierania), więc nie wiadomo, których dat brakuje.';
  const lista = stan.kalendarzBezDaty || [];
  if (lista.length === 0) return 'wszystkie pozycje mają datę.';
  return `${lista.length} pozycji bez daty, do uzupełnienia na najbliższe 30 dni: ${lista.join(', ')}.`;
}

// Pobieranie plików dodatkowych (spolki.json, kalendarz.json): osobne połączenie, zgoda wg pamięci wewnętrznej.
const WYNIKI_PLIKU = ['jeszcze nie było próby', 'nowy plik (200)', 'bez zmian (304)', 'błąd pobierania', 'odłożone: za mało pamięci wewnętrznej, bez połączenia',
  'pliku nie ma w repo (404)', 'brak dostępu (token)', 'plik uszkodzony, zostaje poprzedni', 'plik starszy od posiadanego, zostaje obecny'];

function opisPobraniaPliku(nazwa, p) {
  if (!p) return `${nazwa}: brak danych z tablicy.`;
  const kb = (b) => (b / 1024).toFixed(1);
  let tekst = `${nazwa}: ostatnia próba ${opisGodziny(p.czas)}, wynik: ${WYNIKI_PLIKU[p.wynik] || p.wynik}`;
  if (p.wynik === 3 || p.wynik === 5 || p.wynik === 6) tekst += ` (${opisKodu(p.kod)})`;
  if (p.wynik === 4) tekst += ` (wolne ${Math.round(p.odlozWolne / 1024)} KB, największy blok ${Math.round(p.odlozBlok / 1024)} KB; wymagane 26 KB i 16 KB)`;
  tekst += `. Rozmiar ostatniego pliku: ${p.rozmiar > 0 ? kb(p.rozmiar) + ' KB' : 'brak'}. Plik na tablicy: ${p.wczytany ? 'wygenerowany ' + opisGodziny(p.wygenerowano) : 'brak'}.`;
  tekst += ` Od startu: 200 ${(p.licz || [])[0] || 0}, 304 ${(p.licz || [])[1] || 0}, błąd ${(p.licz || [])[2] || 0}, odłożone ${p.odlozenia}. Następna próba: ${opisGodziny(p.nastepne)}.`;
  return tekst;
}

function opisSpolek() {
  if (!stan.spolkiWczytane) return 'tablica nie ma pliku spolki.json (jeszcze nie pobrany albo go nie ma w repo).';
  const lista = stan.spolkiDiag || [];
  return lista.length === 0 ? 'wszystkie pozycje mają dane.' : `${lista.length} pozycji z kłopotem: ${lista.join('; ')}.`;
}

// Wynik ostatniej próby połączenia z siecią (od startu tablicy, bez haseł); numery jak WifiResult w firmware/logika/wifi_wynik.h.
function opisWynikuWifi(wynik, kod) {
  switch (wynik) {
    case 0: return 'jeszcze nie próbowano';
    case 1: return 'połączono';
    case 2: return 'złe hasło';
    case 3: return 'złe hasło albo słaby sygnał';
    case 4: return 'sieci nie widać';
    default: return kod > 0 ? `inny błąd (kod ${kod})` : 'inny błąd (brak kodu, upłynął czas)';
  }
}

// Dwie znane sieci WiFi: która działa teraz i kiedy ostatnio tablica przełączyła się na inną. Tylko nazwy sieci, bez haseł.
function opisSieciWifi() {
  const ile = stan.wifiSieci || 0;
  if (ile === 0) return 'WiFi: brak zapisanej sieci.';
  const wyniki = ` Ostatnia próba od startu: sieć 1: ${opisWynikuWifi(stan.wifiSiec1Wynik, stan.wifiSiec1Kod)}` +
    (ile > 1 ? `, sieć 2: ${opisWynikuWifi(stan.wifiSiec2Wynik, stan.wifiSiec2Kod)}` : '') + '.';
  const zapisane = (ile > 1 ? ` Zapisane sieci: 1 (${stan.wifiSiec1}), 2 (${stan.wifiSiec2}).` : ` Zapisana sieć: ${stan.wifiSiec1}.`) + wyniki;
  if (!stan.wifiSiecNr) return `WiFi: brak połączenia.${zapisane}`;
  const przelaczenie = stan.wifiPrzelaczenieMs > 0 ? `ostatnie przełączenie ${godzina.format(stan.wifiPrzelaczenieMs)}` :
    'bez przełączeń od startu';
  return `WiFi: sieć ${stan.wifiSiecNr} z ${ile} (${stan.wifiSiecNazwa}), ${przelaczenie}.${zapisane}`;
}

function pokazDiagnostyke() {
  const wiersze = [
    `Czas klatki (najdłuższa z ostatnich sekund): ${stan.klatkaMs} ms.`,
    `Czas klatki per ekran od startu (średnia, najdłuższa, w tym wysłanie na panele): ${czasyEkranow()}`,
    `Stos rysowania (loopTask) per ekran: ${stosyEkranow()}`,
    `Najmniejsza wolna pamięć wewnętrzna od startu: ${Math.round(stan.pamiecWewMin / 1024)} KB.`,
    `Największy wolny blok pamięci wewnętrznej: ${Math.round(stan.pamiecWewBlok / 1024)} KB. Bufory TLS w PSRAM: ${stan.tlsPsram ? 'tak' : 'nie'}. Wolny stos zadania pobierania: ${stan.stosPobierania > 0 ? Math.round(stan.stosPobierania / 1024) + ' KB' : 'jeszcze nie znany'}.`,
    `Pobrania danych od północy (czas Warszawy): ${(stan.pobraniaDzis || [0, 0, 0]).reduce((a, b) => a + b, 0)} (200 nowy plik: ${(stan.pobraniaDzis || [])[0] || 0}, 304 bez zmian: ${(stan.pobraniaDzis || [])[1] || 0}, błąd: ${(stan.pobraniaDzis || [])[2] || 0}). Wczoraj: ${(stan.pobraniaWczoraj || [0, 0, 0]).reduce((a, b) => a + b, 0)} (200: ${(stan.pobraniaWczoraj || [])[0] || 0}, 304: ${(stan.pobraniaWczoraj || [])[1] || 0}, błąd: ${(stan.pobraniaWczoraj || [])[2] || 0}). Liczone od uruchomienia tablicy, bez zapisu do pamięci.`,
    `Pamięć wewnętrzna przy ostatnim pobraniu: ${stan.pobranieSlad || 'brak'}. Alokacje bufory mbedTLS: ${stan.tlsAlokacje || 'brak danych'}.`,
    `Kwarantanna automatu danych (wartość odrzucona jako podejrzany skok, tablica pokazuje ostatnią dobrą): ${opisKwarantanny()}`,
    `Kontrola serii automatu danych: ${opisKontroliSerii()}`,
    `Kalendarz: ${opisKalendarza()}`,
    `Decyzje banków bez WYN po terminie: ${(stan.kalendarzBezWyn || []).length === 0 ? 'brak.' : 'UWAGA, ' + stan.kalendarzBezWyn.join('; ') + '.'}`,
    opisPobraniaPliku('Pobieranie spolki.json', stan.spolkiPobranie),
    opisPobraniaPliku('Pobieranie kalendarz.json', stan.kalendarzPobranie),
    stan.heatWlaczone ? opisPobraniaPliku('Pobieranie heatmapy.json', stan.heatPobranie) : 'Heat mapy: wyłączone w ustawieniach, heatmapy.json nie jest pobierany (włączenie: portal albo ustawienia).',
    `Spółki WIG20 i MAG 7 (serie zamrożone, brak danych): ${opisSpolek()}`,
    `Przyczyna ostatniego nieudanego pobrania danych (zostaje po udanych, godzina w wierszu niżej): ${stan.pobranieBladOpis || 'brak od startu'}.`,
    `Adres tablicy: ${stan.ip ? 'http://' + stan.ip : 'brak (WiFi nie działa)'}. Siła WiFi: ${stan.rssi} dBm. WiFi nie działa od: ${stan.wifiBrakS > 0 ? czasTrwania(stan.wifiBrakS) : 'działa'}.`,
    opisSieciWifi(),
    `Rozłączenia WiFi od startu: ${stan.wifiRozlaczenia}` +
      (stan.wifiRozlaczenia > 0 ? ` (ostatnie ${czasTrwania(stan.wifiRozlaczenieTemuS)} temu, kod ${stan.wifiRozlaczenieKod}; najdłuższa przerwa ${czasTrwania(stan.wifiNajdluzszaPrzerwaS)})` : '') +
      `. Próby przywrócenia WiFi przez nadzór: ${stan.wifiProby}.`,
    `Serwer pilota: ponowne uruchomienia przez nadzór ${stan.serwerRestarty}, nieudane sprawdzenia (zadanie serwera stoi) ${stan.serwerBledySprawdzenia}, obsłużone zapytania ${stan.serwerZapytania}. mDNS (tablica.local): ${stan.mdnsDziala ? 'działa' : 'NIE DZIAŁA'}, ponowne uruchomienia ${stan.mdnsRestarty}.`,
    `Wersja ${stan.wersja}, partycja ${stan.slot}: ${stan.aktualizacjaCzeka ?
      `nowa po aktualizacji, czeka na potwierdzenie (najwcześniej za ${Math.ceil(stan.doPotwierdzeniaS / 60)} min stabilnej pracy z WiFi; restart przed tym przywróci poprzednią wersję)` :
      'potwierdzona'}.`,
    `Powrót do poprzedniej wersji po nieudanej aktualizacji: ${stan.powrot ? 'był (ostatnia aktualizacja została odrzucona)' : 'nie było'}.`,
    `Światło w pokoju: ${stan.lux >= 0 ? `${Math.round(stan.lux)} lx` : 'brak odczytu (czujnik wyłączony albo niepodłączony)'}; jasność automatyczna: ${stan.autoProcent >= 0 ? `${Math.round(stan.autoProcent)}%` : 'nieaktywna (plan doby)'}.`,
    `Od uruchomienia: ${czasTrwania(stan.odStartuS)}.`,
    `Powód ostatniego restartu: ${stan.restart}.`,
    `Ostatni błąd pobierania danych: ${stan.pobranieBlad > 0 ? opisGodziny(stan.pobranieBlad) : 'brak od startu'}.`,
    `Samoloty, ostatnie zapytanie: ${stan.samolotyCzas > 0 ? `${opisGodziny(stan.samolotyCzas)}, ${opisKodu(stan.samolotyKod)}` : 'jeszcze nie było'}.`,
    `Samoloty, ostatni błąd: ${stan.samolotyBladCzas > 0 ? `${opisGodziny(stan.samolotyBladCzas)}, ${opisKodu(stan.samolotyBladKod)}` : 'brak od startu'}.`,
    `Tryb pamięci paneli: ${stan.panelTryb}.`,
    `Pamięć wewnętrzna w punktach startu (wolne / największy blok / bloki zajęte / bloki wolne):`,
    ...(stan.pamiecStart || []),
    `Pamięć wewnętrzna co 10 minut (najnowsza pierwsza; rosnące "bloki zajęte" to narastanie, rosnące "bloki wolne" to fragmentacja):`,
    ...(stan.pamiecCo10min || []).slice().reverse(),
    `Zadania (rozmiar stosu, najmniejszy wolny zapas od startu; httpd to serwer pilota):`,
    ...(stan.stosy || []),
    `Pilot: pamięć wewnętrzna przy starcie i przy obsłudze zapytań (suma zmian powinna zostać bliska zera):`,
    ...(stan.pilotPamiec || []),
    `Panele: ostatnie rysowanie ${stan.panelRysUs} µs (zmienione diody: ${stan.panelZmienione}), zamiana buforów ${stan.panelZamianaUs} µs.`,
    `Zacięcia klatki powyżej 1 s od startu: ${stan.zaciecLacznie || 0}${(stan.zaciecia || []).length ? ' (5 ostatnich, najnowsze pierwsze):' : ''}`,
    ...(stan.zaciecia || []).slice().reverse(),
    `Pamięć po ostatnich pobraniach (5, najnowsze pierwsze; przy wycieku "wolne" maleje z każdym):`,
    ...(stan.pobraniaPamiec || []).slice().reverse(),
    `Dziennik awarii (10 ostatnich, najnowszy pierwszy)${(stan.dziennik || []).length ? ':' : ': pusty'}`,
    ...(stan.dziennik || []).slice().reverse(),
  ];
  const lista = $('diagnostyka');
  lista.replaceChildren(...wiersze.map((tekst) => Object.assign(document.createElement('li'), { textContent: tekst })));
}

async function odswiezKlatke() {
  if (!sparowany || pilotWstrzymany || document.hidden || wKolejce > 0 || performance.now() - czasKlatki < 900) return;
  czasKlatki = performance.now();
  try {
    const bajty = new Uint8Array(await (await wyslij('/api/klatka')).arrayBuffer());
    if (bajty.length !== 128 * 64 * 3) return;
    const obraz = new ImageData(128, 64);
    for (let i = 0; i < 128 * 64; i++) {
      obraz.data[i * 4] = bajty[i * 3];
      obraz.data[i * 4 + 1] = bajty[i * 3 + 1];
      obraz.data[i * 4 + 2] = bajty[i * 3 + 2];
      obraz.data[i * 4 + 3] = 255;
    }
    const ctx = $('podglad').getContext('2d');
    ctx.putImageData(obraz, 0, 0);
    // Klatka jest przed jasnością panelu: przyciemniamy podgląd tak, jak świeci tablica.
    const jasnosc = stan ? (stan.wygaszona ? 0 : stan.jasnosc) : 100;
    ctx.fillStyle = `rgba(0,0,0,${Math.max(0, 1 - Math.max(jasnosc, 15) / 100)})`;
    ctx.fillRect(0, 0, 128, 64);
  } catch { /* następna próba za sekundę */ }
}

async function parowanie(akcja) {
  const opis = $('parowanie-opis');
  try {
    if (akcja === 'pin') {
      const odpowiedz = await fetch('/api/pin', { method: 'POST', headers: { 'X-Pilot': '1' } });
      opis.textContent = odpowiedz.ok ? 'PIN jest na tablicy. Wpisz go poniżej.' :
        'Za dużo błędnych prób. Poczekaj minutę i spróbuj jeszcze raz.';
    } else {
      const pin = $('pin').value.trim();
      const odpowiedz = await fetch('/api/paruj?pin=' + encodeURIComponent(pin), {
        method: 'POST', credentials: 'same-origin', headers: { 'X-Pilot': '1' },
      });
      if (odpowiedz.ok) {
        $('pin').value = '';
        pokazPilota();
        await odswiezStan();
      } else {
        opis.textContent = odpowiedz.status === 429 ? 'Za dużo błędnych prób. Poczekaj minutę.' :
          odpowiedz.status === 410 ? 'Najpierw naciśnij "Pokaż PIN na tablicy" (PIN ważny 2 minuty).' : 'Zły PIN.';
      }
    }
  } catch {
    opis.textContent = 'Brak połączenia z tablicą.';
  }
}

function start() {
  $('pokaz-pin').addEventListener('click', () => parowanie('pin'));
  $('polacz').addEventListener('click', () => parowanie('paruj'));
  for (const b of document.querySelectorAll('[data-pilot]')) {
    b.addEventListener('click', () => {
      let nazwa = b.dataset.pilot;
      if (nazwa === 'wygas' && stan?.wygaszona) nazwa = 'wlacz';
      polecenie(nazwa).catch(() => {});
    });
  }
  $('czas-ustaw').addEventListener('click', () => {
    const data = $('czas-data').value, godz = $('czas-godz').value;
    if (!data || !godz) { komunikat('Wpisz datę i godzinę.'); return; }
    polecenie('czas', dniOdEpoki(data), Number(godz.slice(0, 2)) * 60 + Number(godz.slice(3, 5))).catch(() => {});
  });
  $('czas-teraz').addEventListener('click', () => polecenie('teraz').catch(() => {}));
  for (const b of document.querySelectorAll('[data-skok]')) b.addEventListener('click', () => polecenie('skok', Number(b.dataset.skok)).catch(() => {}));
  for (const b of document.querySelectorAll('[data-bieg]')) b.addEventListener('click', () => polecenie('bieg', Number(b.dataset.bieg)).catch(() => {}));
  $('czas-tempo').addEventListener('change', () => polecenie('tempo', Number($('czas-tempo').value)).catch(() => {}));
  $('widok-zapisz').addEventListener('click', () => {
    const lista = widoki();
    if (lista.length >= MAX_WIDOKOW) { komunikat('Zapisanych widoków może być najwyżej 10. Usuń któryś.'); return; }
    const widok = stan?.czasPrzesuniety ? new Date(stan.czasWidok) : new Date(stan?.teraz ?? Date.now());
    const czesci = Object.fromEntries(new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Warsaw', year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit', hourCycle: 'h23' }).formatToParts(widok).map((p) => [p.type, p.value]));
    lista.push({ nazwa: $('widok-nazwa').value.trim() || 'widok', ekran: stan?.ekran ?? 1, data: `${czesci.year}-${czesci.month}-${czesci.day}`, godz: `${czesci.hour}:${czesci.minute}`, tempo: stan?.czasTempo ?? 2, bieg: stan?.czasBieg ?? 0 });
    zapiszWidoki(lista);
    $('widok-nazwa').value = '';
  });
  pokazWidoki();
  try { $('cena-kwh').value = localStorage.getItem('cenaKwh') || ''; } catch { /* brak pamięci przeglądarki */ }
  $('cena-kwh').addEventListener('input', () => {
    try { localStorage.setItem('cenaKwh', $('cena-kwh').value); } catch { /* jw. */ }
    if (stan) pokazPrad();
  });
  $('suwak').addEventListener('input', () => { suwakAktywny = true; if (stan) pokazJasnosc(); });
  $('suwak').addEventListener('change', () => {
    suwakAktywny = false;
    polecenie('jasnosc', Number($('suwak').value)).catch(() => {});
  });
  $('odblokuj').addEventListener('click', () => {
    const odblokowane = stan && stan.odblokowaneDo > stan.teraz;
    if (!odblokowane && !confirm('Odblokować jasność powyżej 70%? Tablica i tak nie przekroczy limitu prądu. Blokada wraca po godzinie albo po restarcie.')) return;
    polecenie('odblokuj', odblokowane ? 0 : 1).catch(() => {});
  });
  for (const b of document.querySelectorAll('[data-wygas]')) b.addEventListener('click', () => polecenie('wygas', 0, Number(b.dataset.wygas)).catch(() => {}));
  $('kraj').addEventListener('change', () => polecenie('kraj', Number($('kraj').value)).catch(() => {}));
  $('tasma-pauza').addEventListener('click', () => polecenie('tasma', stan && stan.tasmaDo > stan.teraz && stan.tasmaPauza ? 0 : 1).catch(() => {}));
  for (const b of document.querySelectorAll('[data-tasma]')) b.addEventListener('click', () => polecenie('tasmatempo', Number(b.dataset.tasma)).catch(() => {}));
  $('pokaz-wszystkie').addEventListener('click', () => polecenie('pokaz', stan && stan.pokazDo > stan.teraz ? 0 : 1).catch(() => {}));
  $('kino').addEventListener('click', () => polecenie('kino', stan && stan.kinoDo > stan.teraz ? 0 : 1).catch(() => {}));
  for (const b of document.querySelectorAll('[data-kolory]')) b.addEventListener('click', () => polecenie('kolory', Number(b.dataset.kolory)).catch(() => {}));
  $('slonce').addEventListener('click', () => polecenie('slonce', stan?.slonce ? 0 : 1).catch(() => {}));
  for (const b of document.querySelectorAll('[data-t]')) b.addEventListener('click', () => ustawTryb(Number(b.dataset.t)));
  // Test paneli: istniejące polecenie "ekran" z wzornikiem diod (ekran 4) na 1 minutę, potem tablica wraca do poprzedniego.
  $('test-paneli').addEventListener('click', () => polecenie('ekran', 4, 1).catch(() => {}));
  // Ujemny czas: tylko ustawia planszę dla pokazu ekranów, bez pokazywania heat map teraz.
  $('heat').addEventListener('change', () => polecenie('heat', Number($('heat').value), -1).catch(() => {}));
  $('paleta').addEventListener('change', () => polecenie('paleta', Number($('paleta').value)).catch(() => {}));
  $('odswiez').addEventListener('click', async () => {
    $('dane-opis').textContent = 'Pobieram dane...';
    try {
      const odpowiedz = await wyslij('/api/odswiez', 'POST');
      if (odpowiedz.status === 429) $('dane-opis').textContent = 'Dane odświeżano przed chwilą. Spróbuj za pół minuty.';
      else setTimeout(odswiezStan, 6000);
    } catch { /* komunikat pokazuje wyslij() */ }
  });
  $('wyloguj').addEventListener('click', async () => {
    if (pilotWstrzymany) { komunikat('Trwa test po wgraniu. Najpierw go anuluj.'); return; }
    if (!confirm('Wylogować wszystkie telefony? Każdy będzie musiał się sparować ponownie.')) return;
    try { await wyslij('/api/wyloguj', 'POST'); } catch { /* i tak wracamy do parowania */ }
    pokazParowanie();
  });
  // Pierwsze zapytanie rozstrzyga, czy ten telefon jest już sparowany.
  fetch('/api/stan', { credentials: 'same-origin', cache: 'no-store' }).then((o) => {
    if (o.ok) { pokazPilota(); return odswiezStan(); }
    pokazParowanie();
  }).catch(() => { $('parowanie').hidden = false; $('parowanie-opis').textContent = 'Brak połączenia z tablicą.'; });
  $('sekcja-diagnostyki').addEventListener('toggle', poRozwinieciuDiagnostyki);
setInterval(odswiezStan, ODSTEP_STANU_MS);
  setInterval(odswiezKlatke, 1000);
}

start();
)PILOT";

const char kPilotPlanJs[] = R"PILOT('use strict';
// Edytor planu doby (sekcja "Plan doby" strony pilota). Układ i zachowanie: docs/makiety/pilot_plan_doby.html i
// docs/19_plan_doby_edytor.md. Strona NIE liczy planu: to, co plan pokazuje teraz, za godzinę i po zapisie, przychodzi
// z tablicy (GET /api/plan i podgląd POST /api/plan/podglad, liczy rdzeń). Tu jest tylko model do edycji: doba w 96
// kwadransach (ekran i flaga okienek mapy na kwadrans), z którego powstają przedziały, i zapis ładunku szesnastkowego
// (te same bajty co blob w pamięci tablicy bez sumy kontrolnej, firmware/logika/plan_zapis.h).
// Wymaga pilot.js (globalne: $, wyslij, stan, WYBOR, KOLEJNOSC, SEKCJE, powodWyboru, tylkoNaCzas, NAZWY_EKRANOW,
// naTablicy, godzina, dzien, sparowany).
const PLAN = (() => {
  const N = 96;       // doba w kwadransach
  const MAX = 12;     // najwyżej przedziałów na rodzaj dnia
  const NOC = 200;    // kod wzoru CYKL NOCNY
  const OKNO = 1;     // flaga okienek mapy (tylko przy NOTOWANIACH)
  const WERSJA = 1;   // wersja formatu ładunku
  const dwie = (n) => String(n).padStart(2, '0');
  const hm = (min) => dwie(Math.floor(min / 60) % 24) + ':' + dwie(min % 60);
  const slotHm = (s) => hm((s % N) * 15);
  const czasTr = (min) => { const g = Math.floor(min / 60), m = min % 60; return (g ? g + ' h' : '') + (g && m ? ' ' : '') + (m ? m + ' min' : '') || '0 min'; };

  // Wiersze tabeli wyboru (numery jak w core/screen_choice.cpp) i ich wygląd na osi doby.
  const KROTKO = ['NOTOWANIA', 'HEAT', 'HEAT', 'HEAT', 'HEAT', 'WIG20', 'MAG7', 'KAL', 'KAL', 'KAL', 'MAPA', 'NIEBO', 'UKŁAD', 'F5', 'F8', 'MAND', 'RYS', 'NAPIS'];
  const KOLORY = ['#5ab4ff', '#d98e4a', '#d98e4a', '#d98e4a', '#d98e4a', '#8fa0b3', '#8fa0b3', '#6cc6c6', '#6cc6c6', '#6cc6c6', '#3fb97a', '#9b7bff', '#ffb000', '#ff6b6b', '#c7d46a', '#e05cc0', '#aaaaaa', '#ffd27a'];
  const KOLOR_NOCY = '#5563d6';
  const WIERSZ_F8 = 14;
  const nazwa = (kod) => (kod === NOC ? 'CYKL NOCNY' : (WYBOR[kod] ? WYBOR[kod][2] : 'NIEZNANY EKRAN'));
  const krotko = (kod) => (kod === NOC ? 'CYKL NOCNY' : (KROTKO[kod] || '?'));
  const kolor = (kod) => (kod === NOC ? KOLOR_NOCY : (KOLORY[kod] || '#aaaaaa'));
  // Dlaczego ekranu nie ma na liście do wyboru ("" gdy jest). F8 tylko na czas z pilota, reszta z tablicy (stan).
  function powod(kod, s) {
    if (kod === NOC || kod === 0) return '';
    if (kod === WIERSZ_F8) return 'tylko na czas z pilota (stałe odpytywanie adsb.fi)';
    return powodWyboru(s, kod);
  }

  // ---- model: 96 komórek {s: kod ekranu, m: flaga okienek} ----
  const komorka = (s, m) => ({ s, m: m ? 1 : 0 });
  const rowne = (a, b) => a.s === b.s && a.m === b.m;
  const wszystkie = (s, m) => Array.from({ length: N }, () => komorka(s, m));
  // Maluje od kwadransa a do b (b = 0: północ; przedział może przejść przez północ). a === b nie wolno.
  function maluj(cells, a, b, c) {
    const out = cells.map((x) => ({ ...x }));
    const bb = b === 0 ? N : b;
    const dl = bb > a ? bb - a : N - a + bb;
    for (let i = 0; i < dl; i++) out[(a + i) % N] = { ...c };
    return out;
  }
  // Przebiegi cykliczne tych samych komórek, posortowane po początku. To są przedziały planu na tablicy.
  function przedzialy(cells) {
    const gr = [];
    for (let i = 0; i < N; i++) if (!rowne(cells[i], cells[(i + N - 1) % N])) gr.push(i);
    if (!gr.length) return [{ a: 0, dl: N, s: cells[0].s, m: cells[0].m }];
    return gr.map((a, k) => { const nx = gr[(k + 1) % gr.length]; return { a, dl: (nx - a + N) % N, s: cells[a].s, m: cells[a].m }; });
  }
  const koniec = (r) => (r.a + r.dl) % N;
  const zakres = (r) => slotHm(r.a) + ' - ' + slotHm(koniec(r));
  const przezPolnoc = (r) => r.a + r.dl > N;

  // Wpisy planu z tablicy ([początek, kod, flagi] po kolei) -> komórki. Przedział trwa do początku następnego, ostatni
  // przechodzi przez północ do początku pierwszego.
  function komorkiZWpisow(wpisy) {
    const out = wszystkie(0, 0);
    const n = wpisy.length;
    for (let i = 0; i < n; i++) {
      const [a, kod, flagi] = wpisy[i];
      const nastepny = wpisy[(i + 1) % n][0];
      const dl = n === 1 ? N : ((nastepny - a + N) % N || N);
      for (let k = 0; k < dl; k++) out[(a + k) % N] = komorka(kod, flagi & OKNO);
    }
    return out;
  }
  const wpisyZKomorek = (cells) => przedzialy(cells).map((r) => [r.a, r.s, r.m ? OKNO : 0]);

  const kopia = (p) => ({ rob: p.rob.map((x) => ({ ...x })), wek: p.wek.map((x) => ({ ...x })), f5: p.f5 });
  const klucz = (p) => JSON.stringify([p.rob, p.wek, p.f5]);
  const planDomyslny = () => ({ rob: wszystkie(0, 0), wek: wszystkie(0, 0), f5: true });

  // Ładunek szesnastkowy: [wersja, flagi (bit 0: F5), liczba rob, liczba wek] i 3 bajty na przedział.
  function ladunek(p) {
    const rob = wpisyZKomorek(p.rob), wek = wpisyZKomorek(p.wek);
    const bajty = [WERSJA, p.f5 ? 1 : 0, rob.length, wek.length];
    for (const w of [...rob, ...wek]) bajty.push(w[0], w[1], w[2]);
    return bajty.map((b) => dwie(b.toString(16))).join('');
  }
  const rozmiarBloba = (p) => 6 + 3 * (przedzialy(p.rob).length + przedzialy(p.wek).length);

  // Plan z odpowiedzi tablicy (pola rob, wek, swieta); null, gdy odpowiedź jest zepsuta.
  function planZOdpowiedzi(o) {
    const wpisy = (l) => Array.isArray(l) && l.length >= 1 && l.length <= MAX && l.every((w) => Array.isArray(w) && w.length === 3);
    if (!o || !wpisy(o.rob) || !wpisy(o.wek)) return null;
    return { rob: komorkiZWpisow(o.rob), wek: komorkiZWpisow(o.wek), f5: o.swieta !== false };
  }

  // Gotowe wzory (kody: 0 NOTOWANIA, 10 mapa, 11 niebo).
  function wzor(id) {
    if (id === 'przyklad') {
      let r = wszystkie(11, 0);
      r = maluj(r, 28, 68, komorka(0, 0));
      r = maluj(r, 68, 88, komorka(10, 0));
      let w = wszystkie(NOC, 0);
      w = maluj(w, 32, 92, komorka(0, 1));
      return { rob: r, wek: w, f5: true };
    }
    if (id === 'pelny') {
      let r = wszystkie(NOC, 0);
      r = maluj(r, 28, 88, komorka(0, 1));
      return { rob: r, wek: r.map((x) => ({ ...x })), f5: true };
    }
    return planDomyslny();
  }

  // Czysta część formularza: co powstanie po wstawieniu przedziału i czy wolno.
  function wstaw(cells, f) {
    const blad = [];
    if (!f.cala && f.a === f.b) blad.push('Początek i koniec są takie same (' + slotHm(f.a) + '). Podaj inny koniec albo zaznacz "Cała doba".');
    if (blad.length) return { blad, nowe: cells };
    const c = komorka(f.s, f.okno && f.s === 0);
    const nowe = f.cala ? wszystkie(c.s, c.m) : maluj(cells, f.a, f.b, c);
    const ile = przedzialy(nowe).length;
    if (ile > MAX) blad.push('Wyszłoby ' + ile + ' przedziałów, a najwyżej ' + MAX + '. Usuń któryś przedział albo połącz sąsiednie o tym samym ekranie.');
    return { blad, nowe };
  }
  // Usunięcie przedziału: poprzedni sięga do końca usuniętego.
  function usunPrzedzial(cells, i) {
    const rs = przedzialy(cells);
    if (rs.length === 1) return cells;
    const r = rs[i], poprz = rs[(i + rs.length - 1) % rs.length];
    return maluj(cells, r.a, koniec(r), komorka(poprz.s, poprz.m));
  }

  return { N, MAX, NOC, OKNO, dwie, hm, slotHm, czasTr, nazwa, krotko, kolor, powod, komorka, rowne, wszystkie, maluj, przedzialy, koniec, zakres, przezPolnoc,
    komorkiZWpisow, wpisyZKomorek, kopia, klucz, planDomyslny, ladunek, rozmiarBloba, planZOdpowiedzi, wzor, wstaw, usunPrzedzial };
})();

// ---- widok (tylko w przeglądarce, gdy strona ma sekcję planu) ----
(() => {
  const P = PLAN;
  if (typeof document === 'undefined' || !document.getElementById('plan-sek')) return;
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

  let zapisany = null;         // plan zapisany na tablicy (model) albo null: domyślny
  let wersja = -1;             // numer zapisu planu z tablicy
  let szkic = P.planDomyslny();
  let odpowiedz = null;        // ostatnia odpowiedź tablicy dla zapisanego planu (teraz, za godzinę, następna)
  let podglad = null;          // odpowiedź tablicy dla szkicu (po zapisie)
  let zakl = 'rob';
  let forma = null;
  let numerPodgladu = 0;
  let czekaPodglad = null;
  let czekaDomyslny = false;
  let pobieranie = false;

  const brudny = () => P.klucz(szkic) !== P.klucz(zapisany || P.planDomyslny());
  const jestDomyslny = (p) => P.klucz(p) === P.klucz(P.planDomyslny());

  function komunikatPlanu(t, zly) {
    const w = $('plan-wynik');
    w.textContent = t || '';
    w.className = zly ? 'komunikat' : 'dobry';
    w.hidden = !t;
  }

  // Napis o ekranie z odpowiedzi tablicy: wiersz tabeli wyboru, a bez niego nazwa ekranu rdzenia.
  function nazwaChwili(m) {
    if (!m) return 'brak danych';
    if (m.wiersz >= 0 && WYBOR[m.wiersz]) return WYBOR[m.wiersz][2];
    return NAZWY_EKRANOW[m.ekran] || 'ekran ' + m.ekran;
  }
  const godz = (ms) => godzina.format(ms);

  function rysujOs() {
    const cells = szkic[zakl];
    const pas = $('plan-os-pas'), okna = $('plan-os-okna');
    pas.replaceChildren();
    okna.replaceChildren();
    for (const r of P.przedzialy(cells)) {
      const kawalki = P.przezPolnoc(r) ? [[r.a, P.N - r.a], [0, r.dl - (P.N - r.a)]] : [[r.a, r.dl]];
      for (const [a, dl] of kawalki) {
        const s = el('div', 'os-seg');
        s.style.left = (a / P.N * 100) + '%';
        s.style.width = (dl / P.N * 100) + '%';
        s.style.background = P.kolor(r.s);
        if (dl >= 14) s.textContent = P.krotko(r.s);
        else if (dl >= 10) s.textContent = P.krotko(r.s).length > 5 ? P.krotko(r.s).slice(0, 4) : P.krotko(r.s);
        pas.append(s);
      }
    }
    for (let i = 0; i < P.N; i += 2) {
      if (cells[i].s === 0 && cells[i].m) {
        const o = el('div', 'os-okno');
        o.style.left = (i / P.N * 100) + '%';
        o.style.background = szkic.f5 ? '#ff6b6b' : '#3fb97a';
        okna.append(o);
      }
    }
  }

  function rysujTeraz() {
    const dl = $('plan-teraz');
    dl.replaceChildren();
    const wiersz = (et, tekst, klasa) => { const dt = el('dt', null, et), dd = el('dd', klasa || null); dd.append(...(Array.isArray(tekst) ? tekst : [tekst])); dl.append(dt, dd); };
    if (stan && stan.ekran !== undefined) wiersz('Na tablicy', naTablicy(stan).nazwa);
    if (odpowiedz) {
      wiersz('Plan: teraz', nazwaChwili(odpowiedz.teraz));
      wiersz('Plan: za godzinę', nazwaChwili(odpowiedz.zaGodzine));
      if (odpowiedz.nastepna) {
        const kiedy = dzien.format(odpowiedz.nastepna.od) === dzien.format(stan && stan.teraz ? stan.teraz : Date.now()) ? '' : ' (' + dzien.format(odpowiedz.nastepna.od) + ')';
        wiersz('Następna zmiana', [nazwaChwili(odpowiedz.nastepna), el('small', null, ' o ' + godz(odpowiedz.nastepna.od) + kiedy)]);
      }
    }
    if (brudny() && podglad) {
      wiersz('Po zapisie: teraz', nazwaChwili(podglad.teraz), 'po');
      wiersz('Po zapisie: za godz.', nazwaChwili(podglad.zaGodzine), 'po');
    }
  }

  function rysujLista() {
    const rs = P.przedzialy(szkic[zakl]);
    const ul = $('plan-lista');
    ul.replaceChildren();
    rs.forEach((r, i) => {
      const li = el('li', 'przedzial');
      const chip = el('div', 'chip');
      chip.style.background = P.kolor(r.s);
      const tx = el('div', 'tx');
      const g = el('div', 'godz', P.zakres(r));
      g.append(el('small', null, P.czasTr(r.dl * 15) + (P.przezPolnoc(r) ? ', przez północ' : '')));
      tx.append(g, el('div', 'ekr', P.nazwa(r.s) + (r.m ? ', mapa :00 i :30 (2 min)' : '')));
      const uw = [];
      if (P.powod(r.s, stan)) uw.push('Dziś niedostępne (' + P.powod(r.s, stan) + '): tablica pokaże NOTOWANIA.');
      if (r.s === 13) uw.push('Poza 1.12-6.01 ten przedział pokaże NOTOWANIA.');
      if (r.s === P.NOC && P.przezPolnoc(r)) uw.push('Cykl liczy się od początku przedziału (' + P.slotHm(r.a) + ').');
      if (r.m && r.s === 0 && szkic.f5) uw.push('Od 1.12 do 6.01 w okienkach jest F5 zamiast mapy.');
      for (const u of uw) tx.append(el('div', 'uw', u));
      const pr = el('div', 'pr');
      const z = el('button', null, 'Zmień');
      z.type = 'button';
      z.addEventListener('click', () => otworzForme(i));
      const u = el('button', 'ostrozny', 'Usuń');
      u.type = 'button';
      u.disabled = rs.length === 1;
      u.addEventListener('click', () => usun(i));
      pr.append(z, u);
      li.append(chip, tx, pr);
      ul.append(li);
    });
    $('plan-lista-uw').textContent = rs.length === 1
      ? 'Jeden przedział obejmuje całą dobę. Usunąć go nie można, bo doba musi być pokryta: zmień jego ekran albo dodaj drugi przedział.'
      : rs.length + ' z ' + P.MAX + ' przedziałów. Doba jest zawsze pokryta bez luk i nakładek: każdy przedział kończy się tam, gdzie zaczyna następny.';
  }

  const DZIEN_TYGODNIA = new Intl.DateTimeFormat('en-US', { timeZone: 'Europe/Warsaw', weekday: 'short' });
  function rysujStatus() {
    const b = brudny();
    $('plan-pig-nowy').hidden = !b;
    const pig = $('plan-pig-rodzaj');
    pig.textContent = zapisany ? 'Plan własny' : 'Plan domyślny';
    pig.className = 'pig' + (zapisany ? ' wlasny' : '');
    $('plan-rodzaj-opis').textContent = zapisany
      ? 'Zapisany na tablicy. Tablica trzyma go w pamięci nieulotnej i po restarcie dalej go stosuje.'
      : 'Jak dziś: tablica pokazuje same NOTOWANIA przez całą dobę (w nocy przyciemnione). Mapa, niebo i Układ są tylko na żądanie z pilota.';
    $('plan-zapisz').disabled = !b;
    $('plan-cofnij').disabled = !b;
    $('plan-domyslny').disabled = !zapisany && jestDomyslny(szkic);
    const nr = P.przedzialy(szkic.rob).length, nw = P.przedzialy(szkic.wek).length;
    $('plan-rozmiar').textContent = jestDomyslny(szkic) && !zapisany
      ? 'Plan domyślny nie zajmuje pamięci tablicy (0 B).'
      : 'Zapis w pamięci tablicy: ' + P.rozmiarBloba(szkic) + ' B (' + nr + ' + ' + nw + ' przedziałów, najwyżej 78 B).';
    const dzis = stan && stan.teraz ? DZIEN_TYGODNIA.format(stan.teraz) : '';
    const weekend = dzis === 'Sat' || dzis === 'Sun';
    $('plan-dzis').textContent = dzis
      ? 'Dziś obowiązuje zakładka: ' + (weekend ? 'weekend' : 'dni robocze') + '. O północy tablica przechodzi na plan następnego dnia. Święta liczą się jak dni robocze.'
      : 'O północy tablica przechodzi na plan następnego dnia. Święta liczą się jak dni robocze.';
    const maOkna = [...P.przedzialy(szkic.rob), ...P.przedzialy(szkic.wek)].some((r) => r.m && r.s === 0);
    $('plan-swieta-opis').textContent = maOkna ? '' : 'Bez okienek mapy w planie to ustawienie niczego nie zmienia.';
    $('plan-swieta').checked = szkic.f5;
    $('plan-kopiuj').textContent = zakl === 'rob' ? 'Skopiuj do weekendu' : 'Skopiuj z dni roboczych';
    for (const t of ['rob', 'wek']) $('plan-z-' + t).setAttribute('aria-selected', String(t === zakl));
  }

  function rysujWszystko() {
    rysujStatus();
    rysujOs();
    rysujLista();
    rysujTeraz();
  }

  // ---- formularz przedziału ----
  function wypelnijSelecty() {
    for (const id of ['plan-od-g', 'plan-do-g']) {
      $(id).replaceChildren(...Array.from({ length: 24 }, (_, i) => { const o = el('option', null, P.dwie(i)); o.value = String(i); return o; }));
    }
    for (const id of ['plan-od-m', 'plan-do-m']) {
      $(id).replaceChildren(...[0, 15, 30, 45].map((m) => { const o = el('option', null, P.dwie(m)); o.value = String(m); return o; }));
    }
  }
  function otworzForme(idx) {
    const rs = P.przedzialy(szkic[zakl]);
    if (idx != null) {
      const r = rs[idx];
      forma = { edit: idx, a: r.a, b: P.koniec(r), cala: rs.length === 1, s: r.s, okno: !!r.m };
    } else {
      forma = { edit: null, a: 68, b: 88, cala: false, s: 10, okno: false };
    }
    $('plan-forma').hidden = false;
    komunikatPlanu('');
    rysujForme();
  }
  function zamknijForme() { forma = null; $('plan-forma').hidden = true; }
  function rysujForme() {
    const f = forma;
    const rs = P.przedzialy(szkic[zakl]);
    $('plan-f-tyt').textContent = f.edit == null ? 'Nowy przedział (' + (zakl === 'rob' ? 'dni robocze' : 'weekend') + ')' : 'Zmieniasz przedział: ' + P.zakres(rs[f.edit]);
    $('plan-f-cala').checked = f.cala;
    $('plan-f-czas').className = 'czas' + (f.cala ? ' wyl' : '');
    for (const id of ['plan-od-g', 'plan-od-m', 'plan-do-g', 'plan-do-m']) $(id).disabled = f.cala;
    $('plan-od-g').value = String(Math.floor(f.a / 4));
    $('plan-od-m').value = String((f.a % 4) * 15);
    $('plan-do-g').value = String(Math.floor(f.b / 4) % 24);
    $('plan-do-m').value = String((f.b % 4) * 15);
    // kafle: tylko ekrany dostępne dziś; reszta w "Niedostępne" z powodem
    const kafle = $('plan-f-kafle');
    kafle.replaceChildren();
    const wiersze = [];
    for (let s = 0; s < SEKCJE.length; s++) wiersze.push([SEKCJE[s], KOLEJNOSC[s].filter((k) => !P.powod(k, stan)).concat([])]);
    wiersze.push(['Wzory planu', [P.NOC]]);
    for (const [grupa, lista] of wiersze) {
      if (!lista.length) continue;
      const h = el('h3', null, grupa);
      h.style.gridColumn = '1 / -1';
      kafle.append(h);
      for (const kod of lista) {
        const b = el('button', 'kafel' + (kod === f.s ? ' aktywny' : ''));
        b.type = 'button';
        b.setAttribute('aria-pressed', String(kod === f.s));
        const podpis = kod === P.NOC ? 'niebo 30 min, potem Układ 5, mapa 15, niebo 5, mapa 15' : kod === 13 ? '1.12-6.01, poza sezonem NOTOWANIA' : WYBOR[kod][3];
        b.append(el('span', 'n', P.nazwa(kod)), el('span', 'p', podpis));
        if (kod === f.s) b.append(el('span', 'z', 'WYBRANY'));
        b.addEventListener('click', () => { f.s = kod; if (kod !== 0) f.okno = false; rysujForme(); });
        kafle.append(b);
      }
    }
    const nied = [];
    for (let s = 0; s < SEKCJE.length; s++) for (const k of KOLEJNOSC[s]) if (P.powod(k, stan)) nied.push(k);
    $('plan-f-nied-sum').textContent = 'Niedostępne (' + nied.length + ')';
    $('plan-f-nied').hidden = nied.length === 0;
    $('plan-f-nied-lista').replaceChildren(...nied.map((k) => { const li = el('li'); li.append(el('span', null, P.nazwa(k)), el('span', 'pow', P.powod(k, stan))); return li; }));
    $('plan-f-okno-w').hidden = f.s !== 0;
    $('plan-f-okno').checked = f.okno && f.s === 0;
    // skutek i błędy
    const wynik = P.wstaw(szkic[zakl], f);
    $('plan-f-przez').textContent = !f.cala && f.a !== f.b && f.b !== 0 && f.b < f.a
      ? 'Przedział przez północ: od ' + P.slotHm(f.a) + ' do ' + P.slotHm(f.b) + ' następnego dnia. Część po północy należy do planu tamtego dnia.'
      : (f.cala ? 'Ekran na całą dobę, od 00:00 do 24:00.' : '');
    const sk = $('plan-f-skutek');
    sk.replaceChildren();
    if (!wynik.blad.length) {
      const t = el('div');
      t.append(el('b', null, 'Po wstawieniu: '));
      t.append(P.przedzialy(wynik.nowe).map((r) => P.zakres(r) + ' ' + P.krotko(r.s)).join(', '));
      sk.append(t);
    } else {
      sk.textContent = 'Nie wstawię przedziału, dopóki są błędy.';
    }
    $('plan-f-blad').hidden = !wynik.blad.length;
    $('plan-f-blad').textContent = wynik.blad.join(' ');
    $('plan-f-ok').disabled = wynik.blad.length > 0;
    $('plan-f-ok').textContent = f.edit == null ? 'Wstaw przedział' : 'Zastosuj zmianę';
    f.nowe = wynik.nowe;
  }
  function usun(i) {
    const rs = P.przedzialy(szkic[zakl]);
    if (rs.length === 1) return;
    const r = rs[i];
    szkic[zakl] = P.usunPrzedzial(szkic[zakl], i);
    zamknijForme();
    komunikatPlanu('Usunięto ' + P.zakres(r) + ' ' + P.nazwa(r.s) + '. Niezapisane na tablicy.');
    zmiana();
  }

  // ---- rozmowa z tablicą ----
  function przyjmij(o) {
    odpowiedz = o;
    wersja = o.wersja;
    const plan = P.planZOdpowiedzi(o);
    if (plan) {
      const bylBrudny = brudny();
      zapisany = o.wlasny ? plan : null;
      if (!bylBrudny) szkic = P.kopia(zapisany || P.planDomyslny());
    }
  }
  async function pobierz() {
    if (pobieranie || !sparowany) return;
    pobieranie = true;
    try {
      const r = await wyslij('/api/plan');
      if (r.ok) przyjmij(await r.json());
    } catch { /* brak połączenia pokazuje transport pilota */ }
    pobieranie = false;
    rysujWszystko();
  }
  function zmiana() {
    rysujWszystko();
    podglad = null;
    clearTimeout(czekaPodglad);
    if (!brudny()) return;
    czekaPodglad = setTimeout(pobierzPodglad, 400);
  }
  async function pobierzPodglad() {
    const numer = ++numerPodgladu;
    try {
      const r = await wyslij('/api/plan/podglad', 'POST', P.ladunek(szkic));
      if (!r.ok) return;
      const o = await r.json();
      if (numer === numerPodgladu && brudny()) { podglad = o; rysujTeraz(); }
    } catch { /* jw. */ }
  }
  async function zapisz() {
    if (!brudny()) return;
    const domyslny = jestDomyslny(szkic);
    try {
      const r = domyslny ? await wyslij('/api/plan/domyslny', 'POST') : await wyslij('/api/plan', 'POST', P.ladunek(szkic));
      if (r.ok) {
        const o = await r.json();
        zapisany = null;
        przyjmij(o);
        szkic = P.kopia(zapisany || P.planDomyslny());
        zamknijForme();
        komunikatPlanu(domyslny ? 'Przywrócono plan domyślny: same NOTOWANIA całą dobę.' : 'Zapisano na tablicy. Plan działa od następnej minuty.');
      } else if (r.status === 429) {
        komunikatPlanu('Plan zapisano przed chwilą. Spróbuj za 2 sekundy.', true);
      } else {
        let powodu = '';
        try { powodu = (await r.json()).powod || ''; } catch { /* brak treści */ }
        komunikatPlanu('Tablica nie przyjęła planu' + (powodu ? ': ' + powodu : '') + '.', true);
      }
    } catch { komunikatPlanu('Nie udało się połączyć z tablicą. Plan nie jest zapisany.', true); }
    zmiana();
  }
  async function domyslny() {
    if (!czekaDomyslny) {
      czekaDomyslny = true;
      $('plan-domyslny').textContent = 'Na pewno? Skasuje plan własny. Dotknij jeszcze raz';
      setTimeout(() => { czekaDomyslny = false; $('plan-domyslny').textContent = 'Przywróć domyślny'; }, 4000);
      return;
    }
    czekaDomyslny = false;
    $('plan-domyslny').textContent = 'Przywróć domyślny';
    try {
      const r = await wyslij('/api/plan/domyslny', 'POST');
      if (r.ok) {
        zapisany = null;
        przyjmij(await r.json());
        szkic = P.planDomyslny();
        zamknijForme();
        komunikatPlanu('Przywrócono domyślny: same NOTOWANIA całą dobę. Plan własny usunięty z pamięci tablicy.');
      } else {
        komunikatPlanu('Tablica odrzuciła polecenie.', true);
      }
    } catch { komunikatPlanu('Nie udało się połączyć z tablicą.', true); }
    zmiana();
  }

  function start() {
    wypelnijSelecty();
    for (const b of document.querySelectorAll('.zakladki button')) {
      b.addEventListener('click', () => { zakl = b.dataset.tab; zamknijForme(); komunikatPlanu(''); rysujWszystko(); });
    }
    $('plan-dodaj').addEventListener('click', () => otworzForme(null));
    $('plan-f-anuluj').addEventListener('click', zamknijForme);
    $('plan-f-ok').addEventListener('click', () => {
      if (!forma || $('plan-f-ok').disabled) return;
      szkic[zakl] = forma.nowe;
      const n = P.przedzialy(szkic[zakl]).length;
      zamknijForme();
      komunikatPlanu('Plan ma teraz ' + n + ' z ' + P.MAX + ' przedziałów w tej zakładce. Niezapisane na tablicy.');
      zmiana();
    });
    const odczyt = () => {
      forma.a = Number($('plan-od-g').value) * 4 + Number($('plan-od-m').value) / 15;
      forma.b = Number($('plan-do-g').value) * 4 + Number($('plan-do-m').value) / 15;
    };
    for (const id of ['plan-od-g', 'plan-od-m', 'plan-do-g', 'plan-do-m']) $(id).addEventListener('change', () => { odczyt(); rysujForme(); });
    $('plan-f-cala').addEventListener('change', () => { forma.cala = $('plan-f-cala').checked; rysujForme(); });
    $('plan-f-okno').addEventListener('change', () => { forma.okno = $('plan-f-okno').checked; rysujForme(); });
    $('plan-swieta').addEventListener('change', () => { szkic.f5 = $('plan-swieta').checked; zmiana(); });
    $('plan-zapisz').addEventListener('click', zapisz);
    $('plan-cofnij').addEventListener('click', () => { szkic = P.kopia(zapisany || P.planDomyslny()); zamknijForme(); komunikatPlanu('Cofnięto niezapisane zmiany.'); zmiana(); });
    $('plan-domyslny').addEventListener('click', domyslny);
    $('plan-kopiuj').addEventListener('click', () => {
      const z = zakl, do_ = zakl === 'rob' ? 'wek' : 'rob';
      szkic[do_] = szkic[z].map((x) => ({ ...x }));
      komunikatPlanu('Skopiowano plan ' + (z === 'rob' ? 'dni roboczych do weekendu' : 'weekendu do dni roboczych') + '. Niezapisane na tablicy.');
      zmiana();
    });
    for (const b of document.querySelectorAll('[data-wzor]')) {
      b.addEventListener('click', () => { szkic = P.kopia(P.wzor(b.dataset.wzor)); zamknijForme(); komunikatPlanu('Wstawiono wzór do obu zakładek. Niezapisane na tablicy.'); zmiana(); });
    }
    $('plan-sek').addEventListener('toggle', () => { if ($('plan-sek').open) pobierz(); });
    // Co kilka sekund odświeżamy "teraz" i zmiany zrobione z innego telefonu, ale tylko przy otwartej sekcji.
    setInterval(() => {
      if (!$('plan-sek').open || document.hidden || forma) return;
      if (stan && stan.planZmiana !== undefined && stan.planZmiana !== wersja) pobierz();
      else if (!brudny()) pobierz();
    }, 5000);
    rysujWszystko();
  }
  start();
})();
)PILOT";

const char kPilotDrawJs[] = R"PILOT('use strict';
// Rysowanie z telefonu (sekcja "Rysowanie" strony pilota, C11). Układ i zachowanie: docs/makiety/pilot_rysowanie.html i
// docs/18_rysowanie.md. Telefon trzyma własną kopię płótna (do rysowania bez opóźnienia) i wysyła na tablicę małe paczki
// (POST /api/rysuj, do 256 B, co ok. 80 ms), nie obrazy. Prawdą jest płótno w tablicy: po błędzie numeru paczki (409 "seq")
// i po otwarciu rysunku strona pobiera je na nowo (GET /api/plotno). Jasność i limit prądu liczy tablica; tu jest tylko
// ostrzeżenie z miernikiem (bez blokowania kolorów), liczone tym samym modelem co core/power_estimate (przybliżenie).
// Format paczki: core/drawing.h. Wymaga pilot.js (globalne: $, stan, polecenie, tryb, godzina, dzien, WYBOR).

// model (czyste funkcje i kolejka paczek, testowane w tests/pilot_js/rysuj.test.js)
const RYS_MODEL = (() => {
  const W = 128, H = 64;
  const MAX_PUNKTOW = 120;      // kDrawMaxPoints
  const MAX_PACZKA = 256;       // kDrawPacketMax
  const KROKI = 50;             // kDrawUndoSteps
  const OP_LINIA = 1, OP_COFNIJ = 2, OP_PONOW = 3, OP_WYCZYSC = 4;
  const MODEL_PRADU = { spoczynek: 0.8, pelnaBiel: 16 };  // jak core/power_estimate (domyślny model), przybliżenie
  const hex = (s) => [1, 3, 5].map((i) => parseInt(s.slice(i, i + 2), 16));

  // Bity pierwszego bajtu po numerze: 0 koniec pociągnięcia, 1 gumka, 2-3 grubość minus 1.
  const flagi = (gumka, grubosc, koniec) => (koniec ? 1 : 0) | (gumka ? 2 : 0) | ((grubosc - 1) << 2);

  function paczkaLinii(seq, fl, rgb, punkty) {
    const n = punkty.length;
    const b = new Uint8Array(8 + 2 * n);
    b[0] = OP_LINIA; b[1] = seq & 255; b[2] = (seq >> 8) & 255; b[3] = fl;
    b[4] = rgb[0]; b[5] = rgb[1]; b[6] = rgb[2]; b[7] = n;
    for (let i = 0; i < n; i++) { b[8 + 2 * i] = punkty[i][0]; b[9 + 2 * i] = punkty[i][1]; }
    return b;
  }
  const paczkaProsta = (op, seq) => Uint8Array.of(op, seq & 255, (seq >> 8) & 255);

  // Kolejka paczek do wysłania po kolei. Pociągnięcie to jedna pozycja, do której dochodzą punkty (jedna paczka może nieść
  // ich do 120, dłuższe dzielimy, a każda następna zaczyna od ostatniego punktu poprzedniej, więc linia jest ciągła).
  // Numer paczki nadajemy dopiero przy wysyłaniu i zatwierdzamy po odpowiedzi; ponowienie tej samej paczki jest bezpieczne
  // (tablica rozpoznaje powtórzony numer).
  class Kolejka {
    constructor() { this.zeruj(0); }
    // zachowaj: pociągnięcia jeszcze niewysłane zostają w kolejce (po pobraniu płótna z tablicy rysuje się je na nim
    // ponownie, a potem lecą na tablicę), żeby sieć nigdy nie zabierała kresek z ekranu telefonu. Operacje (cofnij, wyczyść) giną.
    zeruj(seq, zachowaj) {
      this.pozycje = zachowaj && this.pozycje ? this.pozycje.filter((p) => p.linia) : [];
      this.seq = seq & 65535;
      this.wLocie = null;
    }
    // Rysuje na `piksele` pociągnięcia czekające w kolejce (kreska: M.kreska).
    odtworz(piksele) {
      for (const p of this.pozycje) {
        if (!p.linia) continue;
        const rgb = p.gumka ? [0, 0, 0] : p.rgb;
        for (let i = 0; i < p.pkt.length; i++) {
          const a = i === 0 ? p.pkt[0] : p.pkt[i - 1];
          kreska(piksele, a[0], a[1], p.pkt[i][0], p.pkt[i][1], p.grubosc, rgb);
        }
      }
    }
    poczatek(gumka, grubosc, rgb) {
      this.pozycje.push({ linia: true, gumka, grubosc, rgb, pkt: [], przeniesiony: false, koniec: false });
    }
    otwarta() { const o = this.pozycje[this.pozycje.length - 1]; return o && o.linia && !o.koniec ? o : null; }
    punkt(x, y) {
      const o = this.otwarta();
      if (!o) return;
      const ost = o.pkt[o.pkt.length - 1];
      if (ost && ost[0] === x && ost[1] === y) return;
      o.pkt.push([x, y]);
    }
    zakoncz() { const o = this.otwarta(); if (o) o.koniec = true; }
    operacja(op) { this.pozycje.push({ linia: false, op }); }
    nowych(o) { return o.pkt.length - (o.przeniesiony ? 1 : 0); }
    gotowa() {
      const p = this.pozycje[0];
      if (!p) return false;
      return !p.linia || this.nowych(p) > 0 || p.koniec;
    }
    // Następna paczka {bajty, seq} albo null. Do czasu potwierdz() ta sama paczka jest zwracana ponownie.
    wez() {
      if (this.wLocie) return this.wLocie;
      if (!this.gotowa()) return null;
      const p = this.pozycje[0];
      const seq = (this.seq + 1) & 65535;
      if (!p.linia) { this.wLocie = { bajty: paczkaProsta(p.op, seq), seq, wziete: 0, koniec: true }; return this.wLocie; }
      const wziete = Math.min(MAX_PUNKTOW, p.pkt.length);
      const koniec = p.koniec && p.pkt.length <= MAX_PUNKTOW;
      const bajty = paczkaLinii(seq, flagi(p.gumka, p.grubosc, koniec), p.rgb, p.pkt.slice(0, wziete));
      this.wLocie = { bajty, seq, wziete, koniec };
      return this.wLocie;
    }
    potwierdz() {
      const w = this.wLocie;
      if (!w) return;
      this.wLocie = null;
      this.seq = w.seq;
      const p = this.pozycje[0];
      if (w.koniec) { this.pozycje.shift(); return; }
      p.pkt = p.pkt.slice(w.wziete - 1);  // ostatni wysłany punkt zostaje jako początek następnej paczki
      p.przeniesiony = true;
    }
    pusta() { return !this.pozycje.length; }
  }

  // Wartość kanału po gamma CIE (jak core/panel_model) i średnia moc obrazu 0-1 (8 bitów).
  const lin = (v) => { const L = v * 100 / 255; return L <= 8 ? L / 903.3 : Math.pow((L + 16) / 116, 3); };
  const TAB = Array.from({ length: 256 }, (_, i) => Math.floor(lin(i) * 255 + 0.5) / 255);
  function sredniaMoc(piksele) {
    let s = 0;
    for (let i = 0; i < piksele.length; i++) s += TAB[piksele[i]];
    return piksele.length ? s / piksele.length : 0;
  }
  const prad = (moc, jasnosc, m = MODEL_PRADU) => m.spoczynek + moc * m.pelnaBiel * jasnosc / 100;
  // Jasność po ograniczniku (w procentach, jedno miejsce po przecinku w dół), jak limitedBrightness w rdzeniu.
  function jasnoscPoLimicie(moc, jasnosc, limit, m = MODEL_PRADU) {
    if (prad(moc, jasnosc, m) <= limit) return jasnosc;
    return Math.max(0, Math.floor((limit - m.spoczynek) / (moc * m.pelnaBiel / 100) * 10) / 10);
  }

  // Pozycja palca na płótnie. Obrót: płótno obrócone o 90 stopni w prawo w pionowym telefonie.
  function punktNaPlotnie(x, y, skala, obrot) {
    const lx = obrot ? y / skala : x / skala;
    const ly = obrot ? (H * skala - x) / skala : y / skala;
    return [Math.max(0, Math.min(W - 1, Math.floor(lx))), Math.max(0, Math.min(H - 1, Math.floor(ly)))];
  }

  // Ta sama kreska co w rdzeniu (Bresenham, kwadratowy pędzel), do rysowania na kopii w telefonie.
  function kreska(piksele, x0, y0, x1, y1, rozmiar, rgb) {
    const stempel = (x, y) => {
      const a = -((rozmiar - 1) >> 1);
      for (let dy = 0; dy < rozmiar; dy++) for (let dx = 0; dx < rozmiar; dx++) {
        const px = x + a + dx, py = y + a + dy;
        if (px < 0 || py < 0 || px >= W || py >= H) continue;
        const i = (py * W + px) * 3;
        piksele[i] = rgb[0]; piksele[i + 1] = rgb[1]; piksele[i + 2] = rgb[2];
      }
    };
    const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    let e = dx + dy;
    for (;;) {
      stempel(x0, y0);
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }

  // Ruch palca na płótnie telefonu. Nic tu nie czeka na sieć: każdy punkt od razu rysuje się lokalnie (`maluj`, synchronicznie
  // w zdarzeniu dotyku) i trafia do kolejki paczek, którą w tle wysyła pompa. `opcje`: pix, kolejka, parametry() ->
  // {gumka, grubosc, rgb}, maluj(x0, y0, x1, y1, grubosc), zmiana(), odswiez().
  class Pedzel {
    constructor(opcje) { this.o = opcje; this.rysuje = false; this.ost = null; }
    poczatek(p) {
      const par = this.o.parametry();
      this.rysuje = true;
      this.ost = null;
      this.o.kolejka.poczatek(par.gumka, par.grubosc, par.rgb);
      this.ruch(p);
    }
    ruch(p) {
      if (!this.rysuje) return;
      if (this.ost && this.ost[0] === p[0] && this.ost[1] === p[1]) return;
      const par = this.o.parametry();
      const a = this.ost || p;
      kreska(this.o.pix, a[0], a[1], p[0], p[1], par.grubosc, par.gumka ? [0, 0, 0] : par.rgb);
      if (this.o.maluj) this.o.maluj(a[0], a[1], p[0], p[1], par.grubosc);
      this.ost = p;
      this.o.kolejka.punkt(p[0], p[1]);
      this.o.zmiana();
      this.o.odswiez();
    }
    koniec() {
      if (!this.rysuje) return;
      this.rysuje = false;
      this.ost = null;
      this.o.kolejka.zakoncz();
      this.o.odswiez();
    }
  }

  // Tekst błędu (pole "kod" z odpowiedzi tablicy).
  const KODY = {
    zajete: 'Rysuje inny telefon.',
    brak_sesji: 'Sesja rysowania wygasła (10 minut bez rysowania). Rysunek zapisał się jako Szkic.',
    seq: 'Paczki rozjechały się z tablicą, pobieram płótno z tablicy.',
    za_czesto: 'Za dużo paczek naraz, spróbuj za chwilę.',
    pamiec: 'Tablica nie ma pamięci na płótno.',
    nazwa: 'Nazwa rysunku jest niepoprawna (do 16 znaków, bez cudzysłowu i ukośnika).',
    numer: 'Zły numer rysunku.',
    pelne: 'Pamięć rysunków pełna (16 z 16): nadpisz jeden albo usuń.',
    miejsce: 'Za mało miejsca w pamięci plików tablicy.',
    zapis: 'Zapis w pamięci tablicy się nie udał.',
    brak: 'Nie ma takiego rysunku.',
    uszkodzony: 'Plik rysunku jest uszkodzony.',
    paczka: 'Tablica odrzuciła paczkę.',
    za_duze: 'Paczka za duża.',
  };
  const tekstBledu = (kod) => KODY[kod] || 'Tablica odrzuciła polecenie.';

  return { W, H, MAX_PUNKTOW, MAX_PACZKA, KROKI, OP_COFNIJ, OP_PONOW, OP_WYCZYSC, MODEL_PRADU, hex, flagi, paczkaLinii, paczkaProsta, Kolejka,
    sredniaMoc, prad, jasnoscPoLimicie, punktNaPlotnie, kreska, tekstBledu, Pedzel };
})();

// strona
(() => {
  if (typeof document === 'undefined' || !document.getElementById('rys-sek')) return;
  const M = RYS_MODEL;
  const { W, H } = M;
  const IND_RYS = WYBOR.findIndex((w) => w[0] === 'inne.rysowanie');
  const przecinek = (x, d) => x.toFixed(d).replace('.', ',');

  // Numer tej strony (losowy, w telefonie): tablica wpuszcza do rysowania jedną stronę naraz.
  let wlasciciel = 0;
  try { wlasciciel = Number(localStorage.getItem('rysId')) || 0; } catch { /* tryb prywatny bez zapisu */ }
  if (!wlasciciel) {
    const los = new Uint32Array(1);
    crypto.getRandomValues(los);
    wlasciciel = (los[0] % 4294967294) + 1;
    try { localStorage.setItem('rysId', String(wlasciciel)); } catch { /* bez zapisu też działa, numer do końca karty */ }
  }

  const pix = new Uint8Array(W * H * 3);
  const kolejka = new M.Kolejka();
  let sesja = false;          // ta strona rysuje (tablica zaakceptowała start)
  let zajete = false;         // rysuje inny telefon
  let zmiany = false;         // niezapisane zmiany na płótnie
  let wysylanie = false;
  let blad = 0;
  let nazwaPlotna = '';
  let lista = [];             // rysunki z tablicy [{n, nazwa, b, k, m, t}]
  let limitInfo = null;

  // sieć
  async function zapytanie(adres, metoda, tresc) {
    if (typeof pilotWstrzymany !== 'undefined' && pilotWstrzymany) throw new Error('trwa test po wgraniu');
    const opcje = { method: metoda, credentials: 'same-origin', cache: 'no-store', headers: metoda === 'POST' ? { 'X-Pilot': '1' } : {} };
    if (tresc !== undefined) { opcje.body = tresc; opcje.headers['Content-Type'] = typeof tresc === 'string' ? 'text/plain; charset=utf-8' : 'application/octet-stream'; }
    return fetch(adres, opcje);
  }
  const adres = (sciezka, n) => `${sciezka}?o=${wlasciciel}` + (n !== undefined ? `&n=${n}` : '');
  async function json(odp) { try { return await odp.json(); } catch { return { ok: false, kod: 'blad' }; } }

  function komunikat(tekst, zly = true) {
    const e = $('rys-info');
    e.textContent = tekst;
    e.className = zly ? 'komunikat' : 'opis';
    e.hidden = !tekst;
  }

  async function pobierzPlotno() {
    const odp = await zapytanie(adres('/api/plotno'), 'GET');
    if (!odp.ok) { const j = await json(odp); return j; }
    const bajty = new Uint8Array(await odp.arrayBuffer());
    if (bajty.length !== W * H * 3) return { ok: false, kod: 'blad' };
    pix.set(bajty);
    // Kreski narysowane, zanim płótno z tablicy doszło, zostają: rysujemy je na nim ponownie, a potem lecą na tablicę.
    kolejka.zeruj(Number(odp.headers.get('X-Seq')) || 0, true);
    kolejka.odtworz(pix);
    odmaluj();
    return { ok: true };
  }

  // Jedna próba otwarcia sesji naraz; po nieudanej następna najwcześniej po sekundzie (dotyk nie zalewa tablicy zapytaniami).
  let startuje = null, ostatniStart = 0;
  function start() {
    if (sesja) return Promise.resolve(true);
    if (!startuje) {
      ostatniStart = Date.now();
      startuje = otworzSesje().finally(() => { startuje = null; });
    }
    return startuje;
  }
  const mozeStartowac = () => !sesja && !startuje && Date.now() - ostatniStart > 1000;

  async function otworzSesje() {
    if (sesja) return true;
    let odp;
    try { odp = await zapytanie(adres('/api/rysuj/sesja') + '&k=start', 'POST'); } catch { komunikat('Brak połączenia z tablicą.'); return false; }
    const j = await json(odp);
    if (!j.ok) {
      zajete = j.kod === 'zajete';
      komunikat(M.tekstBledu(j.kod));
      pokazStan();
      return false;
    }
    zajete = false;
    sesja = true;
    komunikat('');
    const p = await pobierzPlotno().catch(() => ({ ok: false }));
    if (!p.ok) { sesja = false; komunikat(M.tekstBledu(p.kod)); return false; }
    pokazStan();
    return true;
  }

  async function zakonczSesje() {
    if (!sesja) return;
    await wyslijWszystko();
    try { await zapytanie(adres('/api/rysuj/sesja') + '&k=stop', 'POST'); } catch { /* sesja i tak wygaśnie */ }
    sesja = false;
    komunikat('Zakończono rysowanie. Płótno zostało w tablicy, niezapisany rysunek jest w Szkicu.', false);
    pokazStan();
    odswiezListe();
  }

  // Wysyła paczki po jednej (następna dopiero po odpowiedzi). Zdalne odrzucenia: seq (pobranie płótna), brak sesji.
  async function pompa() {
    if (wysylanie) return;
    if (!sesja) {  // sesja otwiera się w tle; do tego czasu kreski czekają w kolejce, a na ekranie telefonu już są
      if (!kolejka.pusta() && mozeStartowac()) start().then((ok) => { if (ok) pompa(); });
      return;
    }
    wysylanie = true;
    try {
      for (;;) {
        const paczka = kolejka.wez();
        if (!paczka) break;
        let odp;
        try { odp = await zapytanie(adres('/api/rysuj'), 'POST', paczka.bajty); } catch {
          blad++;
          if (blad > 4) { komunikat('Brak połączenia z tablicą. Rysunek na telefonie jest, na tablicy mogą brakować ostatnich kresek.'); break; }
          await new Promise((r) => setTimeout(r, 400 * blad));
          continue;
        }
        blad = 0;
        const j = await json(odp);
        if (j.ok) { kolejka.potwierdz(); continue; }
        if (j.kod === 'za_czesto') { await new Promise((r) => setTimeout(r, 200)); continue; }
        if (j.kod === 'seq' || j.kod === 'brak_sesji') {
          komunikat(M.tekstBledu(j.kod), j.kod !== 'seq');
          kolejka.zeruj(0, true);
          sesja = false;
          if (await start()) komunikat(M.tekstBledu(j.kod), j.kod !== 'seq');
          break;
        }
        if (j.kod === 'zajete') { sesja = false; zajete = true; kolejka.zeruj(0); komunikat(M.tekstBledu(j.kod)); pokazStan(); break; }
        kolejka.zeruj(j.seq || 0);
        komunikat(M.tekstBledu(j.kod));
        break;
      }
    } finally { wysylanie = false; }
  }
  async function wyslijWszystko() {
    for (let i = 0; i < 20 && (!kolejka.pusta() || wysylanie); i++) {
      if (!wysylanie) await pompa();
      else await new Promise((r) => setTimeout(r, 50));
      if (blad > 4) break;
    }
  }

  // płótno
  const cv = $('rys-c'), cx = cv.getContext('2d');
  let rafWisi = false;
  function narysuj() {
    const img = cx.createImageData(W, H), d = img.data;
    for (let i = 0, o = 0; i < pix.length; i += 3, o += 4) { d[o] = pix[i]; d[o + 1] = pix[i + 1]; d[o + 2] = pix[i + 2]; d[o + 3] = 255; }
    cx.putImageData(img, 0, 0);
  }
  function odswiez() {
    if (rafWisi) return;
    rafWisi = true;
    requestAnimationFrame(() => { rafWisi = false; narysuj(); pokazPrad(); pokazStan(); });
  }
  // Kreska od razu, synchronicznie w zdarzeniu dotyku, bez czekania na klatkę ani na sieć: przemalowuje tylko prostokąt
  // odcinka (bez argumentów całe płótno). Pełne odświeżenie z odswiez() robi resztę (miernik prądu, stan).
  function odmaluj(x0, y0, x1, y1, rozm) {
    if (x0 === undefined) { narysuj(); odswiez(); return; }
    const r = rozm + 1;
    const xa = Math.max(0, Math.min(x0, x1) - r), ya = Math.max(0, Math.min(y0, y1) - r);
    const xb = Math.min(W, Math.max(x0, x1) + r + 1), yb = Math.min(H, Math.max(y0, y1) + r + 1);
    const w = xb - xa, h = yb - ya;
    if (w <= 0 || h <= 0) return;
    const img = cx.createImageData(w, h), d = img.data;
    for (let y = 0, o = 0; y < h; y++) {
      for (let x = 0, i = ((ya + y) * W + xa) * 3; x < w; x++, i += 3, o += 4) { d[o] = pix[i]; d[o + 1] = pix[i + 1]; d[o + 2] = pix[i + 2]; d[o + 3] = 255; }
    }
    cx.putImageData(img, xa, ya);
  }

  // prąd: tylko ostrzeżenie i miernik
  function pokazPrad() {
    const s = stan || {};
    const limit = s.limitPradu > 0 ? s.limitPradu : 3.5;
    const jasn = s.jasnoscZadana > 0 ? s.jasnoscZadana : 60;
    const moc = M.sredniaMoc(pix);
    const a = M.prad(moc, jasn);
    const jOgr = M.jasnoscPoLimicie(moc, jasn, limit);
    const ogr = jOgr < jasn;
    $('rys-p-prad').textContent = przecinek(a, 1) + ' A' + (ogr ? ' (po limicie ' + przecinek(M.prad(moc, jOgr), 1) + ' A)' : '');
    $('rys-p-jasn').textContent = Math.round(jasn) + '%' + (ogr ? ' (limit: ' + przecinek(jOgr, 1) + '%)' : '');
    const pasek = $('rys-m-pasek');
    pasek.style.width = Math.min(100, a / 4 * 100) + '%';
    pasek.className = ogr ? 'duzo' : '';
    $('rys-m-limit').style.left = Math.min(100, limit / 4 * 100) + '%';
    const o = $('rys-p-ostrz');
    o.hidden = !ogr;
    if (ogr) {
      o.textContent = 'Za dużo jasnych diod: przy jasności ' + Math.round(jasn) + '% rysunek brałby ok. ' + przecinek(a, 1) + ' A. Limit prądu to ' + przecinek(limit, 1) +
        ' A, więc tablica przyciemni CAŁY rysunek do ' + przecinek(jOgr, 1) + '% (nie tylko białe miejsca). Ciemniejsze kolory albo mniej wypełnienia: obraz zostanie jaśniejszy.';
    }
    const bialy = Math.floor((limit - M.MODEL_PRADU.spoczynek) / M.MODEL_PRADU.pelnaBiel * 1000) / 10;
    $('rys-p-info').textContent = 'Cały ekran biały tablica pokaże najwyżej z jasnością ' + przecinek(bialy, 1) + '% (limit ' + przecinek(limit, 1) +
      ' A). Szacunek z modelu, nie pomiar: ' + przecinek(M.MODEL_PRADU.spoczynek, 1) + ' A pusty, ' + M.MODEL_PRADU.pelnaBiel + ' A pełna biel.';
    $('rys-fs-t').textContent = przecinek(a, 1) + ' A' + (ogr ? ', przyciemni do ' + Math.round(jOgr) + '%' : ', bez limitu');
  }

  // stan sesji i tablicy
  function pokazStan() {
    const s = stan || {};
    const inny = zajete || (s.rysS === 1 && !sesja);
    const cofniec = sesja && s.rysK >= 0 ? s.rysK : 0;
    $('rys-cofnij').disabled = !sesja;
    $('rys-ponow').disabled = !sesja;
    $('rys-kroki').textContent = sesja ? 'Do cofnięcia: ' + cofniec + ' z ' + M.KROKI : '';
    $('rys-zajete').hidden = !inny;
    $('rys-zajete').textContent = 'Rysuje inny telefon. Możesz obejrzeć rysunki z listy, ale rysować będzie można, gdy tamten skończy (najpóźniej po 10 minutach bez rysowania).';
    $('rys-stage').style.opacity = inny ? '.45' : '1';
    $('rys-zakoncz').hidden = !sesja;
    $('rys-odczyt-zmiany').textContent = !sesja ? 'nie rysujesz' : zmiany ? 'niezapisane zmiany' : 'bez zmian';
    const na = s.ekran === 12;
    $('rys-baner').className = na ? 'baner' : 'baner szary';
    $('rys-baner').textContent = na
      ? 'Na tablicy jest RYSOWANIE.' + (s.wyborCzas === IND_RYS && s.wyborCzasDo > s.teraz ? ' Do ' + godzina.format(s.wyborCzasDo) + ', potem wraca do poprzedniego ekranu.' : ' Na stałe (po restarcie wraca).')
      : 'Rysunek jest na płótnie tablicy tylko wtedy, gdy ktoś rysuje. Tablica go nie pokazuje: wybierz czas nad listą ekranów i dotknij "Pokaż rysunek na tablicy".';
    $('rys-plan').hidden = !na;
    $('rys-tryb-opis').textContent = tryb === 0
      ? 'Na stałe: tablica pokazuje ZAPISANY rysunek (z listy niżej) i po restarcie sama go wczytuje.'
      : 'Rysunek pokaże się na ' + (tryb === 15 ? '15 minut' : tryb === 60 ? '1 godzinę' : '3 godziny') + ' (także niezapisany), potem tablica wróci do poprzedniego ekranu.';
  }

  // układ: zwykły i pełny ekran z obrotem
  let pelny = false, obrot = true, siatka = true, skala = 3, rotAkt = false, rect = null;
  const stage = $('rys-stage'), box = $('rys-box'), sg = $('rys-siatka');
  function rysujSiatke() {
    const g = sg.getContext('2d');
    g.clearRect(0, 0, 1024, 512);
    g.lineWidth = 2;
    for (let x = 0; x <= W; x++) { g.strokeStyle = x % 8 === 0 ? 'rgba(255,255,255,.34)' : 'rgba(255,255,255,.13)'; g.beginPath(); g.moveTo(x * 8, 0); g.lineTo(x * 8, 512); g.stroke(); }
    for (let y = 0; y <= H; y++) { g.strokeStyle = y % 8 === 0 ? 'rgba(255,255,255,.34)' : 'rgba(255,255,255,.13)'; g.beginPath(); g.moveTo(0, y * 8); g.lineTo(1024, y * 8); g.stroke(); }
  }
  function uklad() {
    rect = null;
    const wys = window.innerHeight > window.innerWidth;
    rotAkt = pelny && obrot && wys;
    const bw = box.clientWidth || 300, bh = pelny ? box.clientHeight : 1e9;
    const lw = rotAkt ? H : W, lh = rotAkt ? W : H;
    skala = Math.max(1, Math.min((bw - 2) / lw, (bh - 2) / lh));
    stage.style.width = (lw * skala + 2) + 'px';
    stage.style.height = (lh * skala + 2) + 'px';
    for (const el of [cv, sg]) {
      el.style.width = (W * skala) + 'px';
      el.style.height = (H * skala) + 'px';
      el.style.transform = rotAkt ? 'translate(' + (H * skala) + 'px,0) rotate(90deg)' : 'none';
      el.style.left = '1px';
      el.style.top = '1px';
    }
    sg.classList.toggle('wyl', !siatka);
    $('rys-fs-siatka').setAttribute('aria-pressed', String(siatka));
    $('rys-fs-obroc').setAttribute('aria-pressed', String(obrot));
    $('rys-fs-obroc').hidden = !wys;
  }
  function pelnyEkran(on) {
    pelny = on;
    $('rys-studio').classList.toggle('fs', on);
    document.body.classList.toggle('blok', on);
    if (on) window.scrollTo(0, 0);
    uklad();
    odswiez();
  }
  $('rys-fs-otworz').addEventListener('click', async () => { if (await start()) pelnyEkran(true); });
  $('rys-fs-zamknij').addEventListener('click', () => pelnyEkran(false));
  $('rys-fs-obroc').addEventListener('click', () => { obrot = !obrot; uklad(); });
  $('rys-fs-siatka').addEventListener('click', () => { siatka = !siatka; $('rys-siatka-chk').checked = siatka; uklad(); });
  $('rys-siatka-chk').addEventListener('change', (e) => { siatka = e.target.checked; uklad(); });
  window.addEventListener('resize', uklad);
  window.addEventListener('orientationchange', () => setTimeout(uklad, 150));

  // narzędzia
  const KOLORY = [['czerwony', '#ff2a2a'], ['pomarańczowy', '#ff8a1a'], ['żółty', '#ffd400'], ['limonkowy', '#a6ff2a'], ['zielony', '#39ff6a'], ['turkusowy', '#19e6c8'],
    ['błękitny', '#8ff0ff'], ['niebieski', '#3a6bff'], ['fioletowy', '#9a4bff'], ['magenta', '#ff3df0'], ['różowy', '#ff8fb8'], ['biały', '#ffffff'], ['szary', '#808080'], ['brązowy', '#8a4b1a']];
  let kolor = KOLORY[0][1], grub = 3, gumka = false;
  const pal = $('rys-pal');
  for (const [nazwa, h] of KOLORY) {
    const b = document.createElement('button');
    b.type = 'button'; b.className = 'sw'; b.style.background = h; b.dataset.h = h;
    b.setAttribute('aria-label', nazwa);
    b.setAttribute('aria-pressed', String(h === kolor));
    b.addEventListener('click', () => { kolor = h; gumka = false; zaznacz(); });
    pal.append(b);
  }
  const wl = document.createElement('label');
  wl.className = 'sw wlasny';
  wl.setAttribute('aria-label', 'własny kolor');
  const wi = document.createElement('input');
  wi.type = 'color'; wi.value = '#ff7a00';
  wi.addEventListener('input', () => { kolor = wi.value; gumka = false; zaznacz(); });
  wl.append(wi);
  pal.append(wl);
  function zaznacz() {
    for (const b of pal.querySelectorAll('button.sw')) b.setAttribute('aria-pressed', String(!gumka && b.dataset.h === kolor));
    for (const b of $('rys-narz').querySelectorAll('[data-g]')) b.setAttribute('aria-pressed', String(Number(b.dataset.g) === grub));
    $('rys-gumka').setAttribute('aria-pressed', String(gumka));
  }
  for (const b of $('rys-narz').querySelectorAll('[data-g]')) b.addEventListener('click', () => { grub = Number(b.dataset.g); zaznacz(); });
  $('rys-gumka').addEventListener('click', () => { gumka = !gumka; zaznacz(); });
  zaznacz();

  async function operacja(op) {
    if (!(await start())) return;
    kolejka.operacja(op);
    zmiany = true;
    if (op === M.OP_WYCZYSC) { pix.fill(0); odswiez(); }
    await wyslijWszystko();
    if (op !== M.OP_WYCZYSC) await pobierzPlotno().catch(() => {});
  }
  // Cofnięcie i ponowienie liczy tablica (kolejka kroków jest u niej), więc po paczce pobieramy płótno.
  $('rys-cofnij').addEventListener('click', () => operacja(M.OP_COFNIJ));
  $('rys-ponow').addEventListener('click', () => operacja(M.OP_PONOW));
  let wyczyscTimer = 0;
  $('rys-wyczysc').addEventListener('click', () => {
    const b = $('rys-wyczysc');
    if (!b.classList.contains('potw')) {
      b.classList.add('potw'); b.textContent = 'Na pewno?';
      wyczyscTimer = setTimeout(() => { b.classList.remove('potw'); b.textContent = 'Wyczyść'; }, 3000);
      return;
    }
    clearTimeout(wyczyscTimer);
    b.classList.remove('potw'); b.textContent = 'Wyczyść';
    operacja(M.OP_WYCZYSC);
  });

  // pociągnięcia: Pointer Events (iOS Safari 13+), a bez nich zdarzenia dotyku. Kreska rysuje się lokalnie od razu
  // w zdarzeniu, niezależnie od sieci; paczki idą w tle co 60 ms (limit tablicy: 20 na sekundę), pierwsza od razu.
  let flushT = 0;
  const pedzel = new M.Pedzel({
    pix, kolejka,
    parametry: () => ({ gumka, grubosc: grub, rgb: M.hex(kolor) }),
    maluj: odmaluj,
    zmiana: () => { zmiany = true; },
    odswiez,
  });
  // Prostokąt sceny liczymy raz na dotknięcie (nie przy każdym punkcie: getBoundingClientRect wymusza układ strony).
  function punktZ(x, y) {
    const r = rect || (rect = stage.getBoundingClientRect());
    return M.punktNaPlotnie(x - r.left - 1, y - r.top - 1, skala, rotAkt);
  }
  function dotkniecie(x, y) {
    rect = null;
    if (zajete && !sesja) { start(); return false; }  // ktoś inny rysuje: tylko próba otwarcia sesji
    pedzel.poczatek(punktZ(x, y));
    if (!sesja) start().then((ok) => { if (ok) pompa(); });
    clearInterval(flushT);
    flushT = setInterval(pompa, 60);
    pompa();
    return true;
  }
  function przesuniecie(x, y) {
    const p = punktZ(x, y);
    $('rys-odczyt-poz').textContent = 'dioda x ' + p[0] + ', y ' + p[1];
    if (pedzel.rysuje) pedzel.ruch(p);
  }
  function koniecRysowania() {
    if (!pedzel.rysuje) return;
    pedzel.koniec();
    clearInterval(flushT);
    pompa();
  }
  if (window.PointerEvent) {
    stage.addEventListener('pointerdown', (ev) => {
      if (ev.pointerType === 'mouse' && ev.button !== 0) return;
      ev.preventDefault();
      if (dotkniecie(ev.clientX, ev.clientY)) {
        try { stage.setPointerCapture(ev.pointerId); } catch { /* Safari bez przechwycenia też działa */ }
      }
    });
    stage.addEventListener('pointermove', (ev) => {
      if (pedzel.rysuje) ev.preventDefault();
      const lista2 = pedzel.rysuje && ev.getCoalescedEvents ? ev.getCoalescedEvents() : [];
      for (const e of (lista2.length ? lista2 : [ev])) przesuniecie(e.clientX, e.clientY);
    });
    stage.addEventListener('pointerup', koniecRysowania);
    stage.addEventListener('pointercancel', koniecRysowania);
  } else {
    stage.addEventListener('touchstart', (ev) => { const t = ev.changedTouches[0]; if (t) dotkniecie(t.clientX, t.clientY); });
    stage.addEventListener('touchmove', (ev) => { for (const t of ev.changedTouches) przesuniecie(t.clientX, t.clientY); });
    stage.addEventListener('touchend', koniecRysowania);
    stage.addEventListener('touchcancel', koniecRysowania);
  }
  // Safari: bez tego strona potrafi się przewijać albo powiększać mimo touch-action: none.
  for (const t of ['touchstart', 'touchmove']) stage.addEventListener(t, (e) => e.preventDefault(), { passive: false });
  for (const t of ['gesturestart', 'gesturechange', 'contextmenu', 'dblclick']) stage.addEventListener(t, (e) => e.preventDefault());
  document.addEventListener('touchmove', (e) => { if (pelny && !e.target.closest('.pal')) e.preventDefault(); }, { passive: false });
  // Pasek adresu Safari chowa się i wraca: układ liczymy od nowa także przy zmianie widocznego obszaru.
  if (window.visualViewport) window.visualViewport.addEventListener('resize', () => { rect = null; uklad(); });
  // galeria: lista z tablicy, zapis, otwarcie, usunięcie
  async function odswiezListe() {
    try {
      const odp = await zapytanie('/api/rysunki', 'GET');
      if (!odp.ok) return;
      const j = await odp.json();
      lista = j.r || [];
      limitInfo = j;
      pokazListe();
    } catch { /* lista odświeży się przy następnej okazji */ }
  }
  const blokKB = (b) => Math.ceil(b / 4096) * 4;
  let usunPotw = -1;
  function przycisk(tekst, fn, klasa) {
    const b = document.createElement('button');
    b.type = 'button'; b.textContent = tekst;
    if (klasa) b.className = klasa;
    b.addEventListener('click', fn);
    return b;
  }
  function pokazListe() {
    const L = $('rys-lista');
    L.replaceChildren();
    for (const r of lista) {
      const d = document.createElement('div');
      d.className = 'rys';
      const n = document.createElement('div');
      n.className = 'nazwa';
      n.textContent = (r.n ? '#' + r.n + ' ' : 'Szkic: ') + (r.n ? r.nazwa : r.nazwa) + (limitInfo && limitInfo.pin === r.n ? ' (na stałe)' : '');
      const m = document.createElement('div');
      m.className = 'meta';
      m.textContent = przecinek(r.b / 1024, 1) + ' KB (' + (r.m === 1 ? 'paleta + RLE' : 'surowy RGB') + ', ' + r.k + ' kol.), w pamięci plików ' + blokKB(r.b) + ' KB' +
        (r.t > 1e9 ? ', ' + dzien.format(r.t * 1000) + ' ' + godzina.format(r.t * 1000) : '');
      const a = document.createElement('div');
      a.className = 'akcje';
      a.append(
        przycisk('Otwórz', () => otworz(r)),
        przycisk('Na tablicę', () => naTablice(r)),
        przycisk(usunPotw === r.n ? 'Na pewno?' : 'Usuń', () => usun(r), 'ostrozny' + (usunPotw === r.n ? ' potw' : '')),
      );
      d.append(n, m, a);
      L.append(d);
    }
    const zapisane = lista.filter((r) => r.n > 0);
    const razem = lista.reduce((s, r) => s + r.b, 0), blok = lista.reduce((s, r) => s + blokKB(r.b), 0);
    $('rys-lista-suma').textContent = 'Zapisane: ' + zapisane.length + ' z ' + (limitInfo ? limitInfo.max : 16) + ' (plus Szkic). Razem ' + przecinek(razem / 1024, 1) +
      ' KB, w pamięci plików z zaokrągleniem do bloków 4 KB: ' + blok + ' KB.' + (limitInfo ? ' Wolne w pamięci tablicy: ' + Math.floor(limitInfo.wolne / 1024) + ' KB.' : '');
    const sel = $('rys-gdzie');
    const poprzedni = sel.value;
    sel.replaceChildren();
    const pelne = zapisane.length >= (limitInfo ? limitInfo.max : 16);
    const nowy = document.createElement('option');
    nowy.value = '0';
    nowy.textContent = pelne ? 'Pełno: nadpisz jeden' : 'Nowy';
    nowy.disabled = pelne;
    sel.append(nowy);
    for (const r of zapisane) {
      const op = document.createElement('option');
      op.value = String(r.n);
      op.textContent = 'Nadpisz #' + r.n + ' ' + r.nazwa;
      sel.append(op);
    }
    sel.value = [...sel.options].some((o) => o.value === poprzedni && !o.disabled) ? poprzedni : (pelne && zapisane.length ? String(zapisane[0].n) : '0');
  }
  async function otworz(r) {
    if (zmiany && $('rys-info').dataset.otw !== String(r.n)) {
      $('rys-info').dataset.otw = String(r.n);
      komunikat('Masz niezapisane zmiany. Dotknij "Otwórz" jeszcze raz, żeby je porzucić i otworzyć: ' + r.nazwa + '.');
      return;
    }
    $('rys-info').dataset.otw = '';
    if (!(await start())) return;
    await wyslijWszystko();
    const odp = await zapytanie(adres('/api/rysunki/otworz', r.n), 'POST');
    const j = await json(odp);
    if (!j.ok) { komunikat(M.tekstBledu(j.kod)); return; }
    const p = await pobierzPlotno().catch(() => ({ ok: false }));
    if (!p.ok) { komunikat(M.tekstBledu(p.kod)); return; }
    zmiany = false;
    nazwaPlotna = r.nazwa;
    komunikat('Otwarto: ' + r.nazwa + ' (historia cofania wyczyszczona).', false);
  }
  async function usun(r) {
    if (usunPotw !== r.n) {
      usunPotw = r.n;
      pokazListe();
      setTimeout(() => { if (usunPotw === r.n) { usunPotw = -1; pokazListe(); } }, 3000);
      return;
    }
    usunPotw = -1;
    const odp = await zapytanie(adres('/api/rysunki/usun', r.n), 'POST');
    const j = await json(odp);
    komunikat(j.ok ? 'Usunięto: ' + r.nazwa + '.' : M.tekstBledu(j.kod), !j.ok);
    odswiezListe();
  }
  $('rys-zapisz').addEventListener('click', async () => {
    if (!(await start())) return;
    await wyslijWszystko();
    const nazwa = ($('rys-nazwa').value || nazwaPlotna || 'Bez nazwy').slice(0, 16);
    $('rys-zapisz').disabled = true;
    komunikat('Zapisuję w pamięci tablicy...', false);
    try {
      const odp = await zapytanie(adres('/api/rysunki/zapisz', Number($('rys-gdzie').value)), 'POST', nazwa);
      const j = await json(odp);
      if (!j.ok) { komunikat(M.tekstBledu(j.kod)); return; }
      zmiany = false;
      nazwaPlotna = nazwa;
      komunikat('Zapisano "' + nazwa + '" jako #' + j.n + '. Zapis trwa chwilę, tablica rysuje dalej.', false);
      odswiezListe();
    } catch { komunikat('Brak połączenia z tablicą.'); } finally { $('rys-zapisz').disabled = false; pokazStan(); }
  });
  $('rys-zakoncz').addEventListener('click', zakonczSesje);

  // co pokazuje tablica
  // Na stałe: zapisany rysunek (n) wczytuje się do osobnego bufora w tablicy i dopiero wtedy kafel jest dostępny.
  async function pokazNaTablicy(slot) {
    if (tryb === 0) {
      let n = slot;
      if (n === undefined) n = stan && stan.rysP > 0 ? stan.rysP : (lista.find((r) => r.n > 0) || {}).n;
      if (!n) { komunikat('Na stałe da się pokazać tylko zapisany rysunek (po restarcie tablica wczytuje go z pamięci plików). Zapisz rysunek albo wybierz 15 min, 1 h lub 3 h.'); return false; }
      const odp = await zapytanie(adres('/api/rysunki/stale', n), 'POST');
      const j = await json(odp);
      if (!j.ok) { komunikat(M.tekstBledu(j.kod)); return false; }
    } else if (!sesja && !(await start())) {
      return false;  // na czas pokazujemy bieżące płótno, a ono istnieje tylko w sesji
    } else {
      await wyslijWszystko();
    }
    komunikat('');
    await polecenie('wybor', IND_RYS, tryb);
    odswiezListe();
    return true;
  }
  async function naTablice(r) {
    if (tryb === 0) { await pokazNaTablicy(r.n); return; }
    await otworz(r);
    if (!zmiany) await pokazNaTablicy();
  }
  $('rys-pokaz').addEventListener('click', () => pokazNaTablicy());
  $('rys-plan').addEventListener('click', () => polecenie('plan'));
  for (const b of document.querySelectorAll('.tryb button')) b.addEventListener('click', () => setTimeout(pokazStan, 0));

  // Kafel RYSOWANIE na liście ekranów: otwiera sekcję i pokazuje rysunek w wybranym czasie (pilot.js, wybierz()).
  window.RYS_KAFEL = async () => {
    $('rys-sek').open = true;
    $('rys-sek').scrollIntoView({ block: 'start' });
    return pokazNaTablicy();
  };

  $('rys-sek').addEventListener('toggle', () => {
    if (!$('rys-sek').open) return;
    uklad();
    odswiezListe();
    start();
  });
  // Stan tablicy (rysS, rysK, ekran) przychodzi razem ze stanem pilota: odświeżamy ekran sekcji po każdym.
  setInterval(() => { if ($('rys-sek').open && !document.hidden) { pokazPrad(); pokazStan(); } }, 3000);

  rysujSiatke();
  uklad();
  narysuj();
  pokazStan();
})();
)PILOT";

const char kPilotTextJs[] = R"PILOT('use strict';
// Własny napis i odliczania (sekcja "Napis i odliczanie" strony pilota, C5). Układ: docs/makiety/pilot_napis_odliczanie.html,
// opis: docs/20_c5_napis_odliczanie.md. Strona nie rysuje ekranów: podgląd na górze strony idzie z tablicy. Tu jest ta
// sama normalizacja co w rdzeniu (core/text_input.cpp, wspólne wektory tests/vectors/napis_translit.tsv), tylko po to,
// żeby pokazać "Na tablicy: ..." przed zapisem. Tablica i tak sprawdza tekst jeszcze raz.
// Wymaga pilot.js (globalne: $, wyslij, stan, zaplanujStan, godzina, sparowany).
const NAPIS_MODEL = (() => {
  const MAX_NAPIS = 40, MAX_NAZWA = 16, MAX_DNI = 9999, ILE_ODLICZAN = 3;
  const WIERSZ_NAPIS = 17;  // wiersz tabeli wyboru (core/screen_choice.cpp): inne.napis
  const GRUPY = [
    ['A', 'ĄąÀÁÂÃÄÅàáâãäå'],
    ['C', 'ĆćÇçČč'],
    ['D', 'ĐđÐð'],
    ['E', 'ĘęÈÉÊËèéêëĚě'],
    ['L', 'Łł'],
    ['N', 'ŃńÑñŇň'],
    ['O', 'ÒÓÔÕÖØòóôõöø'],
    ['R', 'Řř'],
    ['S', 'ŚśŠš'],
    ['Z', 'ŹźŻżŽž'],
    ['I', 'ÌÍÎÏìíîï'],
    ['U', 'ÙÚÛÜùúûüŮů'],
    ['Y', 'Ýýÿ'],
    ['SS', 'ß'],
    ['AE', 'Ææ'],
    ["'", '‘’“”„'],
    ['-', '–—−'],
    ['...', '…'],
    [' ', ' \t\n\r'],
  ];
  const MAPA = new Map();
  for (const [na, z] of GRUPY) for (const znak of z) MAPA.set(znak, na);
  const DOZWOLONE = /^[A-Z0-9 !$%&'()+,\-./:]$/;

  function normalizuj(wejscie, limit) {
    let wynik = '';
    const pominiete = [];
    let uciety = false;
    const dopisz = (c) => {
      if (uciety) return;
      if (c === ' ') {
        if (wynik === '' || wynik.endsWith(' ') || wynik.length >= limit) return;
      } else if (wynik.length >= limit) {
        uciety = true;
        return;
      }
      wynik += c;
    };
    for (const znak of wejscie) {
      if (uciety) break;
      const na = MAPA.get(znak);
      if (na !== undefined) {
        for (const c of na) dopisz(c);
        continue;
      }
      const duzy = znak >= 'a' && znak <= 'z' ? znak.toUpperCase() : znak;
      if (DOZWOLONE.test(duzy)) dopisz(duzy);
      else if (!pominiete.includes(znak)) pominiete.push(znak);
    }
    return { tekst: wynik.replace(/ +$/, ''), pominiete, uciety };
  }

  // Data dzisiejsza w Warszawie jako liczba dni (do porównania z polem daty "RRRR-MM-DD").
  const formatDaty = new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Warsaw', year: 'numeric', month: '2-digit', day: '2-digit' });
  const dniZTekstu = (t) => {
    const m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(t || '');
    if (!m) return null;
    const ms = Date.UTC(Number(m[1]), Number(m[2]) - 1, Number(m[3]));
    const d = new Date(ms);
    return d.getUTCDate() === Number(m[3]) && d.getUTCMonth() === Number(m[2]) - 1 ? ms / 86400000 : null;
  };
  const dzisDni = (ms) => dniZTekstu(formatDaty.format(ms));

  // Błąd formularza odliczania ('' gdy dobrze).
  function bladOdliczania(nazwa, data, teraz) {
    if (!normalizuj(nazwa, MAX_NAZWA).tekst) return 'Podaj nazwę (litery i cyfry).';
    const cel = dniZTekstu(data);
    if (cel === null) return 'Wybierz datę.';
    const zostalo = cel - dzisDni(teraz);
    if (zostalo < 0) return 'Ta data już minęła.';
    if (zostalo > MAX_DNI) return 'Data jest dalej niż 9999 dni.';
    return '';
  }

  const adresNapisu = (tekst, kolor) => `/api/polecenie?c=napis&kol=${kolor}&t=${encodeURIComponent(tekst)}`;
  const adresOdliczania = (n, nazwa, data, kolor, pasek) =>
    `/api/polecenie?c=odlicz&n=${n}&d=${data.replaceAll('-', '')}&kol=${kolor}&pasek=${pasek ? 1 : 0}&t=${encodeURIComponent(nazwa)}`;
  // Pierwsze wolne miejsce na odliczanie (-1: wszystkie zajęte).
  const wolneMiejsce = (odl) => [0, 1, 2].find((n) => !(odl || []).some((o) => o.n === n)) ?? -1;

  return { MAX_NAPIS, MAX_NAZWA, ILE_ODLICZAN, WIERSZ_NAPIS, normalizuj, bladOdliczania, adresNapisu, adresOdliczania, wolneMiejsce };
})();

(() => {
  if (!document.getElementById('napis-sek')) return;
  const M = NAPIS_MODEL;
  let kolor = 0;
  let polaWypelnione = false;
  let slad = '';

  const kolorNazwy = ['bursztyn', 'biały', 'błękit', 'żółty'];
  const element = (znacznik, klasa, tekst) => {
    const e = document.createElement(znacznik);
    if (klasa) e.className = klasa;
    if (tekst !== undefined) e.textContent = tekst;
    return e;
  };

  function wynik(tekst, blad) {
    const e = $('napis-wynik');
    e.textContent = tekst;
    e.className = blad ? 'komunikat' : 'dobry';
    e.hidden = !tekst;
  }

  async function wyslijPolecenie(adres, udalo) {
    try {
      const odpowiedz = await wyslij(adres, 'POST');
      if (!odpowiedz.ok) {
        let powod = '';
        try { powod = (await odpowiedz.json()).powod || ''; } catch { /* odpowiedź bez treści */ }
        wynik('Tablica odrzuciła polecenie' + (powod ? ': ' + powod : '') + '.', true);
        return false;
      }
      wynik(udalo, false);
      zaplanujStan();
      return true;
    } catch {
      wynik('Brak połączenia z tablicą.', true);
      return false;
    }
  }

  function podgladNapisu() {
    const r = M.normalizuj($('napis-tekst').value, M.MAX_NAPIS);
    const czesci = [r.tekst ? 'Na tablicy: ' + r.tekst : 'Na tablicy: (pusto)', `${r.tekst.length} z ${M.MAX_NAPIS} znaków.`];
    if (r.pominiete.length) czesci.push('Tych znaków tablica nie ma i je pomijam: ' + r.pominiete.join(' '));
    if (r.uciety) czesci.push('Za długo: tablica pokaże pierwsze 40 znaków.');
    $('napis-podglad').textContent = czesci.join(' ');
    return r.tekst;
  }

  function ustawKolor(n) {
    kolor = n;
    for (const b of document.querySelectorAll('[data-nk]')) b.setAttribute('aria-pressed', String(Number(b.dataset.nk) === n));
  }

  function pokazStan() {
    if (!stan || stan.napis === undefined) return;
    if (!polaWypelnione) {  // pierwszy stan: pole pokazuje to, co jest zapisane na tablicy
      polaWypelnione = true;
      if (!$('napis-tekst').value) $('napis-tekst').value = stan.napis;
      ustawKolor(stan.napisKol || 0);
      podgladNapisu();
    }
    const nowy = JSON.stringify([stan.napis, stan.napisKol, stan.napisPasek, stan.odl]);
    if (nowy === slad) return;
    slad = nowy;
    $('napis-stan').textContent = !stan.napis ? 'Na tablicy nie ma zapisanego napisu.'
      : `Zapisany napis: ${stan.napis} (${kolorNazwy[stan.napisKol] || kolorNazwy[0]}).`
        + (stan.napisPasek > 0 ? ` Jest na pasku do ${godzina.format(stan.napisPasek)}.` : '');
    for (const b of document.querySelectorAll('[data-npas]')) b.disabled = !stan.napis;
    $('napis-zdejmij').hidden = !(stan.napisPasek > 0);
    const odl = stan.odl || [];
    $('odl-lista').replaceChildren(...odl.map((o) => {
      const li = element('li', 'karta');
      const d = String(o.d);
      const kiedy = o.dni === 0 ? 'DZIŚ' : o.dni === 1 ? '1 dzień' : `${o.dni} dni`;
      li.append(element('b', '', o.t), element('div', 'opis',
        `${kiedy}, ${d.slice(6)}.${d.slice(4, 6)}.${d.slice(0, 4)}, ${kolorNazwy[o.k] || ''}${o.p ? ', także w pasku' : ''}`));
      const usun = element('button', 'ostrozny', 'Usuń');
      usun.type = 'button';
      usun.addEventListener('click', () => { wyslijPolecenie(`/api/polecenie?c=odliczkasuj&n=${o.n}`, 'Usunięto odliczanie.'); });
      li.append(usun);
      return li;
    }));
    $('odl-dodaj').disabled = M.wolneMiejsce(odl) < 0;
    $('odl-opis').textContent = M.wolneMiejsce(odl) < 0 ? 'Wszystkie trzy miejsca zajęte: usuń jedno.' : `Zajęte: ${odl.length} z ${M.ILE_ODLICZAN}.`;
  }

  $('napis-tekst').addEventListener('input', podgladNapisu);
  for (const b of document.querySelectorAll('[data-nk]')) b.addEventListener('click', () => ustawKolor(Number(b.dataset.nk)));
  $('napis-zapisz').addEventListener('click', () => {
    const tekst = podgladNapisu();
    if (!tekst) { wynik('Wpisz napis (litery i cyfry).', true); return; }
    wyslijPolecenie(M.adresNapisu(tekst, kolor), 'Zapisano napis na tablicy.');
  });
  $('napis-usun').addEventListener('click', () => {
    wyslijPolecenie('/api/polecenie?c=napiskasuj', 'Usunięto napis.').then((ok) => {
      if (ok) { $('napis-tekst').value = ''; podgladNapisu(); }
    });
  });
  for (const b of document.querySelectorAll('[data-npas]')) {
    b.addEventListener('click', () => { wyslijPolecenie(`/api/polecenie?c=napispasek&min=${b.dataset.npas}`, 'Napis jest na pasku Notowań.'); });
  }
  $('napis-zdejmij').addEventListener('click', () => { wyslijPolecenie('/api/polecenie?c=napispasek&min=0', 'Pasek Notowań wrócił.'); });
  for (const b of document.querySelectorAll('[data-nekran]')) {
    b.addEventListener('click', () => {
      wyslijPolecenie(`/api/polecenie?c=wybor&v=${M.WIERSZ_NAPIS}&min=${b.dataset.nekran}`, 'Pełny ekran napisu i odliczań jest na tablicy.');
    });
  }
  $('odl-dodaj').addEventListener('click', () => {
    const nazwa = $('odl-nazwa').value, data = $('odl-data').value;
    const blad = M.bladOdliczania(nazwa, data, stan && stan.teraz > 0 ? stan.teraz : Date.now());
    if (blad) { wynik(blad, true); return; }
    const miejsce = M.wolneMiejsce(stan && stan.odl);
    if (miejsce < 0) { wynik('Wszystkie trzy miejsca zajęte.', true); return; }
    const adres = M.adresOdliczania(miejsce, M.normalizuj(nazwa, M.MAX_NAZWA).tekst, data, Number($('odl-kolor').value), $('odl-pasek').checked);
    wyslijPolecenie(adres, 'Zapisano odliczanie na tablicy.').then((ok) => { if (ok) $('odl-nazwa').value = ''; });
  });
  $('odl-nazwa').addEventListener('input', () => {
    const r = M.normalizuj($('odl-nazwa').value, M.MAX_NAZWA);
    $('odl-podglad').textContent = r.tekst ? 'Na tablicy: ' + r.tekst : '';
  });
  ustawKolor(0);
  setInterval(() => { if (typeof sparowany !== 'undefined' && sparowany) pokazStan(); }, 1000);
})();
)PILOT";

const char kPilotAlarmsJs[] = R"PILOT('use strict';
// Alarmy cen (sekcja "Alarmy cen" strony pilota, C6). Układ: docs/makiety/pilot_alarmy_cen.html, opis:
// docs/21_c6_alarmy_cen.md. Alarmy liczy tablica; strona tylko ustawia progi i pokazuje stany.
// Wymaga pilot.js (globalne: $, wyslij, stan, zaplanujStan, sparowany).
const ALARMY_MODEL = (() => {
  // Ta sama kolejność co kAlarmNames w core/alarms.cpp (numer pozycji idzie do tablicy).
  const NAZWY = ['SPX', 'NASDAQ', 'STOXX600', 'NIKKEI', 'KOSPI', 'WIG', 'WIG20', 'MWIG40', 'SWIG80', 'DAX', 'MDAX', 'BTC', 'ETH',
    'EURUSD', 'EURPLN', 'USDPLN', 'GBPPLN', 'ZLOTO', 'SREBRO', 'ROPA'];
  const HISTEREZA = 0.005;
  const FAZY = { nowy: 0, gotowy: 1, poPrzekroczeniu: 2, wywolany: 3, wyciszony: 4 };

  // Pole progu: przecinek jak kropka, spacje pomijane. '' brak progu, null zły zapis.
  function tekstProgu(wejscie) {
    const t = String(wejscie ?? '').replace(/\s/g, '').replace(',', '.');
    if (t === '') return '';
    if (t.length > 15 || !/^(\d+(\.\d*)?|\.\d+)$/.test(t)) return null;
    const x = Number(t);
    return x > 0 && x <= 1e9 ? t : null;
  }

  // Błąd pary progów ('' gdy dobrze).
  function blad(gorny, dolny) {
    const g = tekstProgu(gorny), d = tekstProgu(dolny);
    if (g === null || d === null) return 'Próg to liczba większa od zera (np. 4,25).';
    if (g === '' && d === '') return 'Podaj próg górny albo dolny.';
    if (g !== '' && d !== '' && Number(d) >= Number(g)) return 'Próg dolny musi być niższy od górnego.';
    return '';
  }

  const liczba = (x, miejsca) => (x === null || x === undefined ? 'brak' : Number(x).toFixed(miejsca));

  // Ostrzeżenie przed zapisem: cena już za progiem, więc alarm nie zapali się od razu.
  function ostrzezenie(nazwa, gorny, dolny, cena, miejsca) {
    if (cena === null || cena === undefined) return '';
    const g = tekstProgu(gorny), d = tekstProgu(dolny);
    const czesci = [];
    if (g && Math.fround(cena) >= Math.fround(Number(g))) {
      czesci.push(`${nazwa} jest już powyżej progu: alarm zadziała po spadku poniżej ${liczba(Number(g) * (1 - HISTEREZA), miejsca)} i ponownym przekroczeniu.`);
    }
    if (d && Math.fround(cena) <= Math.fround(Number(d))) {
      czesci.push(`${nazwa} jest już poniżej progu: alarm zadziała po wzroście powyżej ${liczba(Number(d) * (1 + HISTEREZA), miejsca)} i ponownym przekroczeniu.`);
    }
    return czesci.join(' ');
  }

  function stanStrony(faza, od, stara) {
    if (faza === FAZY.wywolany) return `WYWOŁANY od ${od}`;
    if (stara) return 'DANE STARE: wstrzymany';
    if (faza === FAZY.gotowy) return 'GOTOWY';
    if (faza === FAZY.poPrzekroczeniu) return 'PO PRZEKROCZENIU';
    if (faza === FAZY.wyciszony) return 'WYCISZONY do cofnięcia ceny';
    return 'CZEKA NA CENĘ';
  }

  const adres = (n, gorny, dolny, zapisz) => `/api/polecenie?c=alarm&n=${n}&g=${tekstProgu(gorny)}&d=${tekstProgu(dolny)}&zap=${zapisz ? 1 : 0}`;

  // Pozycje, których pola różnią się od zapisu na tablicy (po wartości, nie po zapisie liczby).
  function zmiany(szkic, tablica) {
    const rowne = (a, b) => {
      const t = tekstProgu(a);
      return t === '' ? b === null || b === undefined : b !== null && b !== undefined && Math.fround(Number(t)) === Math.fround(b);
    };
    return [...szkic.keys()].sort((a, b) => a - b).filter((n) => {
      const s = szkic.get(n), p = tablica.find((x) => x.n === n);
      return !p || !rowne(s.g, p.g) || !rowne(s.d, p.d);
    });
  }

  return { NAZWY, FAZY, tekstProgu, blad, ostrzezenie, stanStrony, liczba, adres, zmiany };
})();

(() => {
  if (!document.getElementById('alarmy-sek')) return;
  const M = ALARMY_MODEL;
  let tablica = { p: [], ceny: [] };  // ostatnia odpowiedź GET /api/alarmy
  let wczytane = false;
  const szkic = new Map();            // numer pozycji -> { g, d } (teksty z pól)
  const zmienione = new Set();        // pozycje edytowane na telefonie i niezapisane
  let slad = '';
  let pobieranie = false;

  const element = (znacznik, klasa, tekst) => {
    const e = document.createElement(znacznik);
    if (klasa) e.className = klasa;
    if (tekst !== undefined) e.textContent = tekst;
    return e;
  };
  const przycisk = (klasa, tekst, akcja) => {
    const b = element('button', klasa, tekst);
    b.type = 'button';
    b.addEventListener('click', akcja);
    return b;
  };
  const cenaPozycji = (n) => {
    const c = tablica.ceny[n] || [null, 0, 1, ''];
    return { wartosc: c[0], miejsca: c[1], stara: c[2] === 1, data: c[3] };
  };
  const opisCeny = (c) => (c.wartosc === null ? 'brak ceny' : `${M.liczba(c.wartosc, c.miejsca)}${c.stara && c.data ? ' z ' + c.data : ''}`);

  function wynik(tekst, blad) {
    const e = $('alarmy-wynik');
    e.textContent = tekst;
    e.className = blad ? 'komunikat' : 'dobry';
    e.hidden = !tekst;
  }

  async function polecenie(adres) {
    try {
      const odpowiedz = await wyslij(adres, 'POST');
      if (odpowiedz.ok) return true;
      let powod = '';
      try { powod = (await odpowiedz.json()).powod || ''; } catch { /* odpowiedź bez treści */ }
      wynik('Tablica odrzuciła polecenie' + (powod ? ': ' + powod : '') + '.', true);
    } catch {
      wynik('Brak połączenia z tablicą.', true);
    }
    return false;
  }

  async function pobierz() {
    if (pobieranie || !sparowany) return;
    pobieranie = true;
    try {
      const r = await wyslij('/api/alarmy');
      if (r.ok) {
        tablica = await r.json();
        wczytane = true;
        for (const p of tablica.p) {
          if (!zmienione.has(p.n)) szkic.set(p.n, { g: p.g === null ? '' : String(p.g), d: p.d === null ? '' : String(p.d) });
        }
        for (const n of [...szkic.keys()]) if (!zmienione.has(n) && !tablica.p.some((p) => p.n === n)) szkic.delete(n);
        rysuj();
      }
    } catch {
      wynik('Brak połączenia z tablicą.', true);
    } finally {
      pobieranie = false;
    }
  }

  function kartaProgu(n) {
    const s = szkic.get(n), p = tablica.p.find((x) => x.n === n), c = cenaPozycji(n);
    const li = element('li', 'karta');
    li.append(element('b', '', M.NAZWY[n]), element('span', c.stara ? 'cena stara' : 'cena', ' ' + opisCeny(c)));
    const uwaga = element('p', 'opis');
    const odswiezUwage = () => {
      uwaga.textContent = zmienione.has(n) ? M.ostrzezenie(M.NAZWY[n], s.g, s.d, c.wartosc, c.miejsca) : '';
    };
    for (const [klucz, nazwa, faza, od] of [['g', 'Powyżej ▲', 'sg', 'og'], ['d', 'Poniżej ▼', 'sd', 'od']]) {
      const etykieta = element('label', '', nazwa);
      const pole = element('input');
      pole.inputMode = 'decimal';
      pole.autocomplete = 'off';
      pole.value = s[klucz];
      pole.addEventListener('input', () => { s[klucz] = pole.value; zmienione.add(n); odswiezUwage(); });
      etykieta.append(pole);
      li.append(etykieta);
      if (p && p[klucz] !== null) li.append(element('div', 'znacznik-alarmu', M.stanStrony(p[faza], p[od], c.stara)));
    }
    odswiezUwage();
    li.append(uwaga, przycisk('ostrozny', 'Usuń pozycję', async () => {
      if (p && !(await polecenie(`/api/polecenie?c=alarmusun&n=${n}`))) return;
      szkic.delete(n);
      zmienione.delete(n);
      wynik(p ? `Usunięto progi ${M.NAZWY[n]}.` : '', false);
      if (p) await pobierz(); else rysuj();
    }));
    return li;
  }

  function rysujWywolane() {
    const lista = (stan && stan.alarmy) || [];
    $('alarmy-wywolane').replaceChildren(...lista.map((a) => {
      const p = tablica.p.find((x) => x.n === a.n), c = cenaPozycji(a.n);
      const li = element('li', 'karta alarm');
      const prog = p ? (a.k ? p.g : p.d) : null;
      li.append(element('b', '', `${a.k ? '▲' : '▼'} ${M.NAZWY[a.n] || '?'} ${a.k ? 'powyżej' : 'poniżej'} ${prog === null ? 'progu' : M.liczba(prog, c.miejsca)}`),
        element('div', 'opis', `Cena ${opisCeny(c)}. Wywołany o ${a.od}.${a.st ? ' Dane stare.' : ''}`),
        przycisk('', 'Skasuj alarm', async () => {
          if (await polecenie(`/api/polecenie?c=alarmkasuj&n=${a.n}`)) { wynik('Skasowano alarm.', false); zaplanujStan(); }
        }));
      return li;
    }));
  }

  function rysuj() {
    $('alarmy-progi').replaceChildren(...[...szkic.keys()].sort((a, b) => a - b).map(kartaProgu));
    const wolne = M.NAZWY.map((nazwa, n) => [n, nazwa]).filter(([n]) => !szkic.has(n));
    $('alarmy-nowa').replaceChildren(...wolne.map(([n, nazwa]) => {
      const o = element('option', '', `${nazwa} (${opisCeny(cenaPozycji(n))})`);
      o.value = String(n);
      return o;
    }));
    $('alarmy-dodaj').disabled = !wolne.length;
    $('alarmy-miejsce').textContent = wczytane ? `Progi ma ${tablica.p.length} z ${M.NAZWY.length} pozycji.` : '';
    rysujWywolane();
  }

  async function zapisz() {
    if (!wczytane) { wynik('Najpierw musi odpowiedzieć tablica.', true); return; }
    const lista = M.zmiany(szkic, tablica.p);
    for (const n of lista) {
      const blad = M.blad(szkic.get(n).g, szkic.get(n).d);
      if (blad) { wynik(`${M.NAZWY[n]}: ${blad}`, true); return; }
    }
    if (!lista.length) { wynik('Nic się nie zmieniło.', false); return; }
    for (let i = 0; i < lista.length; i++) {
      const n = lista[i];
      // Zapis do pamięci tablicy raz, przy ostatniej pozycji.
      if (!(await polecenie(M.adres(n, szkic.get(n).g, szkic.get(n).d, i === lista.length - 1)))) return;
    }
    zmienione.clear();
    wynik('Zapisano progi na tablicy.', false);
    await pobierz();
    zaplanujStan();
    setTimeout(pobierz, 1500);  // tablica ocenia nowy próg w najbliższym obiegu: drugi odczyt pokaże stan
  }

  function pokazStan() {
    if (!stan || stan.alarmy === undefined) return;
    $('alarmy-diag').textContent = stan.alarmN
      ? `Alarmy cen: pozycje z progami ${stan.alarmN}, wstrzymane przez stare dane ${stan.alarmW}, wywołane ${stan.alarmy.length}.`
      : 'Alarmy cen: brak progów.';
    const nowy = JSON.stringify([stan.alarmy, stan.alarmN, stan.alarmW]);
    if (nowy === slad) return;
    slad = nowy;
    rysujWywolane();
    if (stan.alarmy.length || $('alarmy-sek').open) pobierz();
  }

  $('alarmy-sek').addEventListener('toggle', () => { if ($('alarmy-sek').open) pobierz(); });
  $('alarmy-dodaj').addEventListener('click', () => {
    if ($('alarmy-nowa').value === '') return;
    const n = Number($('alarmy-nowa').value);
    szkic.set(n, { g: '', d: '' });
    zmienione.add(n);
    rysuj();
  });
  $('alarmy-zapisz').addEventListener('click', zapisz);
  setInterval(() => { if (typeof sparowany !== 'undefined' && sparowany) pokazStan(); }, 1000);
})();
)PILOT";

const char kPilotUpdateJs[] = R"PILOT('use strict';
// Aktualizacja programu (sekcja "Aktualizacja programu" strony pilota, C2). Układ: docs/makiety/pilot_aktualizacja.html,
// opis: docs/22_c2_aktualizacja_z_pilota.md. Strona niczego nie pobiera ani nie wysyła na tablicę: mówi tylko "sprawdź",
// "pokaż kod", "instaluj" (numer wydania i kod z tablicy) i "przerwij", a potem pokazuje GET /api/akt.
// Wymaga pilot.js (globalne: $, wyslij, stan, zaplanujStan, sparowany).
const AKT_MODEL = (() => {
  // Etapy jak UpdateStage w firmware/logika/aktualizacja.h.
  const E = { bezczynny: 0, sprawdzam: 1, dostepna: 2, aktualna: 3, starsza: 4, przygotowanie: 5, pobieranie: 6, zapis: 7, sprawdzanie: 8, restart: 9, blad: 10 };
  const KROKI = ['Pobieranie', 'Zapis', 'Sprawdzanie', 'Restart'];
  const KROK_ETAPU = { 5: 0, 6: 0, 7: 1, 8: 2, 9: 3 };
  const BEZ_ZMIAN = ' Nic nie zostało zmienione, tablica działa dalej na tej samej wersji.';
  const BLEDY = {
    siec: () => 'tablica nie ma połączenia z internetem albo nie zna godziny.',
    brak_wydania: () => 'nie udało się pobrać opisu wydania z naszej strony.',
    zly_opis: () => 'opis wydania jest niepełny (brak sumy, rozmiaru albo numeru), więc nie instaluję.',
    pamiec: (a) => `za mało wolnej pamięci na bezpieczne pobieranie (potrzeba bloku 21 KB, jest ${a.blok} KB). Spróbuj po restarcie tablicy albo użyj ustawień (BOOT 3 s).`,
    niepotwierdzona: () => 'obecna wersja jest jeszcze sprawdzana, a poprzednia jest jej kopią zapasową.',
    nie_nowsza: () => 'wydanie w internecie nie jest nowsze od tego na tablicy.',
    zmienione: () => 'w międzyczasie pojawiło się inne wydanie. Sprawdź aktualizacje jeszcze raz.',
    za_duzy: () => 'program z wydania nie mieści się w pamięci tablicy.',
    serwer: () => 'serwer nie oddał pliku programu.',
    rozmiar: () => 'plik ma inny rozmiar niż w opisie wydania. Odrzucony.',
    zerwane: (a) => `połączenie z siecią zniknęło w trakcie pobierania (przy ${a.pct}%).`,
    czas: () => 'pobieranie trwało za długo.',
    zapis: () => 'zapis do pamięci tablicy się nie udał.',
    suma: () => 'pobrany plik nie zgadza się z sumą kontrolną z opisu wydania. Odrzucony.',
    obraz: () => 'tablica odrzuciła obraz programu.',
    przelaczenie: () => 'nie udało się przełączyć na nową wersję.',
  };
  const ODMOWY = {
    zajete: 'Aktualizacja już trwa.',
    za_czesto: 'Za często. Sprawdzać można co 30 s, a po nieudanej instalacji odczekaj 2 minuty (po trzech złych kodach minutę).',
    niepotwierdzona: 'Obecna wersja jest jeszcze sprawdzana. Spróbuj po potwierdzeniu.',
    brak_wydania: 'Najpierw sprawdź aktualizacje.',
    brak_kodu: 'Kod już nie działa. Naciśnij "Zainstaluj" jeszcze raz.',
    zly_kod: 'Kod się nie zgadza. Przepisz kod z tablicy.',
  };

  const mmss = (s) => `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
  const dataPl = (iso) => {
    const m = /^(\d{4})-(\d{2})-(\d{2})/.exec(iso || '');
    return m ? `${Number(m[3])}.${m[2]}.${m[1]}` : 'brak';
  };
  const rozmiar = (b) => `${(b / 1048576).toFixed(2).replace('.', ',')} MB`;
  const tylkoCyfry = (t) => String(t || '').replace(/\D/g, '').slice(0, 4);
  const odmowa = (kod) => ODMOWY[kod] || 'Tablica odrzuciła polecenie.';
  const zajety = (s) => s === E.sprawdzam || (s >= E.przygotowanie && s <= E.restart);

  // Co pokazać. a: GET /api/akt, s: GET /api/stan, cel: wersja, na którą trwała instalacja ('' gdy żadna).
  function widok(a, s, cel) {
    const etap = a && a.s !== undefined ? a.s : 0;
    const czeka = !!(s && s.aktualizacjaCzeka);
    const w = {
      sym: !!(a && a.sym),
      obecna: s && s.wersja ? s.wersja : '-',
      dostepna: '(nie sprawdzono)',
      stanWersji: czeka ? `czeka na potwierdzenie (jeszcze ${mmss(s.doPotwierdzeniaS)})` : s ? 'potwierdzona' : '-',
      opisObecnej: '', komunikat: '', blad: '', ostrz: '', karta: null, kod: 0, postep: null,
      mozeSprawdzic: !zajety(etap), mozeInstalowac: false,
    };
    if (a && a.w) {
      w.dostepna = etap === E.starsza ? `${a.w} (starsza)` : a.w;
      if (a.nowsza) w.karta = { wersja: a.w, numer: a.num, data: dataPl(a.data), rozmiar: rozmiar(a.roz), suma: a.sha, opis: a.opis ? `Zmiany: ${a.opis}` : '' };
    }
    if (etap === E.sprawdzam) w.komunikat = 'Sprawdzam...';
    if (etap === E.aktualna) {
      w.komunikat = 'Masz najnowszą wersję.';
      if (a.opis) w.opisObecnej = `Zmiany w tej wersji: ${a.opis}`;
    }
    if (etap === E.starsza) w.komunikat = `Wydanie w internecie (${a.w}) jest starsze niż Twoja wersja. Nie instaluję.`;
    if (etap === E.blad) {
      if (a.e === 'przerwane') w.komunikat = 'Przerwano. Nic nie zostało zmienione.';
      else w.blad = `Błąd: ${(BLEDY[a.e] || (() => 'operacja się nie udała.'))(a)}${BEZ_ZMIAN}`;
    }
    if (KROK_ETAPU[etap] !== undefined) {
      const pct = etap >= E.sprawdzanie ? 100 : a.pct || 0;
      const opisy = {
        5: 'Przygotowanie i łączenie z serwerem wydań.',
        6: 'Łączenie z serwerem wydań.',
        7: 'Pobieranie i zapis. Panele są zgaszone, to normalne. Nie wyłączaj zasilania i nie naciskaj BOOT.',
        8: 'Sprawdzanie sumy kontrolnej i obrazu. Teraz nie da się już przerwać.',
        9: 'Tablica uruchamia się ponownie z nową wersją. Strona połączy się sama.',
      };
      w.postep = { pct, krok: KROK_ETAPU[etap], opis: opisy[etap], przerwij: etap < E.sprawdzanie };
    }
    if (czeka && w.karta) {
      w.ostrz = `Nie można teraz instalować: obecna wersja jest dopiero sprawdzana (jeszcze ${mmss(s.doPotwierdzeniaS)}). Poprzednia wersja jest jej kopią zapasową i nie wolno jej nadpisać.`;
    }
    w.mozeInstalowac = !!w.karta && !czeka && !zajety(etap) && !(a.za > 0);
    if (w.karta && a.za > 0 && !czeka) w.ostrz = `Następna próba za ${mmss(a.za)}.`;
    w.kod = w.mozeInstalowac && a.kodS > 0 ? a.kodS : 0;
    // Po restarcie tablica zapomina o operacji (etap 0): wynik poznajemy po numerze wersji w stanie.
    if (cel && etap === E.bezczynny && s) {
      if (s.wersja === cel) {
        if (czeka) w.ostrz = `Nowa wersja ${cel} działa i czeka na potwierdzenie (jeszcze ${mmss(s.doPotwierdzeniaS)}). Restart przed tym przywróci poprzednią.`;
        else w.komunikat = `OK: nowa wersja ${cel} działa i jest potwierdzona.`;
      } else if (s.powrot && s.odStartuS < 600) {
        w.blad = `Błąd: wersja ${cel} nie przeszła sprawdzenia i tablica wróciła do wersji ${s.wersja}.`;
      } else {
        w.komunikat = 'Czekam na tablicę po restarcie...';
      }
    }
    return w;
  }

  return { E, KROKI, widok, tylkoCyfry, odmowa, zajety, mmss, dataPl };
})();

(() => {
  if (!document.getElementById('akt-sek')) return;
  const M = AKT_MODEL;
  let akt = null;
  let cel = '';       // wersja, na którą trwa instalacja (do potwierdzenia po restarcie)
  let odmowa = '';
  let pytam = false;

  const ustaw = (id, tekst) => { const e = $(id); e.textContent = tekst; e.hidden = !tekst; };

  function pokaz() {
    const w = M.widok(akt, stan, cel);
    $('akt-sym').hidden = !w.sym;
    $('akt-obecna').textContent = w.obecna;
    $('akt-dost').textContent = w.dostepna;
    $('akt-stan').textContent = w.stanWersji;
    ustaw('akt-opis-obecna', w.opisObecnej);
    ustaw('akt-komunikat', w.komunikat);
    ustaw('akt-blad', odmowa || w.blad);
    ustaw('akt-ostrz', w.ostrz);
    $('akt-sprawdz').disabled = !w.mozeSprawdzic;
    $('akt-nowa').hidden = !w.karta || !!w.postep;
    if (w.karta) {
      $('akt-d-wersja').textContent = w.karta.wersja;
      $('akt-d-data').textContent = w.karta.data;
      $('akt-d-rozmiar').textContent = w.karta.rozmiar;
      $('akt-d-suma').textContent = w.karta.suma;
      $('akt-d-opis').textContent = w.karta.opis;
    }
    $('akt-instaluj').disabled = !w.mozeInstalowac || w.kod > 0;
    $('akt-kod-blok').hidden = !w.kod;
    $('akt-kod-czas').textContent = w.kod ? `Pozostało ${w.kod} s.` : '';
    $('akt-postep').hidden = !w.postep;
    if (w.postep) {
      $('akt-pasek').value = w.postep.pct;
      $('akt-procent').textContent = `${w.postep.pct}%`;
      $('akt-kroki').replaceChildren(...M.KROKI.map((nazwa, i) => {
        const li = document.createElement('li');
        const stanKroku = i < w.postep.krok ? 'GOTOWE' : i === w.postep.krok ? 'TERAZ' : 'CZEKA';
        li.className = stanKroku === 'TERAZ' ? 'teraz' : '';
        li.textContent = `${stanKroku}: ${nazwa}`;
        return li;
      }));
      $('akt-postep-opis').textContent = w.postep.opis;
      $('akt-przerwij').hidden = !w.postep.przerwij;
    }
  }

  async function pobierz() {
    if (pytam || !sparowany) return;
    pytam = true;
    try {
      const r = await wyslij('/api/akt');
      if (r.ok) {
        akt = await r.json();
        if (akt.s >= M.E.przygotowanie && akt.s <= M.E.restart && akt.w) cel = akt.w;
        if (akt.s === M.E.blad) cel = '';
        pokaz();
      }
    } catch { /* tablica restartuje albo nie ma sieci: następna próba za chwilę */ }
    pytam = false;
  }

  async function polecenie(adres) {
    odmowa = '';
    try {
      const r = await wyslij(adres, 'POST');
      if (!r.ok) {
        let kod = '';
        try { kod = (await r.json()).kod || ''; } catch { /* bez treści */ }
        odmowa = M.odmowa(kod);
      }
    } catch { odmowa = 'Brak połączenia z tablicą.'; }
    zaplanujStan();
    await pobierz();
    pokaz();
    return !odmowa;
  }

  $('akt-sprawdz').addEventListener('click', () => { cel = ''; polecenie('/api/polecenie?c=aktsprawdz'); });
  $('akt-instaluj').addEventListener('click', () => {
    if (!akt || !akt.num) return;
    $('akt-kod').value = '';
    polecenie(`/api/polecenie?c=aktkod&v=${akt.num}`);
  });
  $('akt-kod').addEventListener('input', () => { $('akt-kod').value = M.tylkoCyfry($('akt-kod').value); });
  $('akt-kod-ok').addEventListener('click', () => {
    const kod = M.tylkoCyfry($('akt-kod').value);
    if (kod.length !== 4) { odmowa = 'Wpisz cztery cyfry z tablicy.'; pokaz(); return; }
    polecenie(`/api/polecenie?c=aktinstaluj&v=${akt.num}&kod=${kod}`);
  });
  $('akt-kod-anuluj').addEventListener('click', () => { polecenie('/api/polecenie?c=aktprzerwij'); });
  $('akt-przerwij').addEventListener('click', () => { polecenie('/api/polecenie?c=aktprzerwij'); });
  $('akt-sek').addEventListener('toggle', () => { if ($('akt-sek').open) pobierz(); });
  // Pytamy tylko przy otwartej sekcji i w trakcie operacji (także po jej zwinięciu).
  setInterval(() => {
    if (document.hidden) return;
    if ($('akt-sek').open || (akt && (M.zajety(akt.s) || akt.kodS > 0)) || cel) pobierz();
  }, 1500);
})();
)PILOT";

const char kPilotSelfTestJs[] = R"PILOT('use strict';
// "Test po wgraniu" (sekcja Diagnostyka). Przebieg: cisza, pomiar, 500 zapytań o stan w tempie normalnego
// odświeżania, cisza, pomiar. Pomiar to GET /api/samotest (firmware/logika/samotest). Na czas testu pilot.js nie
// wysyła nic innego (pilotWstrzymany). Przerwany test, restart tablicy albo brak pomiaru nigdy nie dają ZALICZONY.
// SAMOTEST_MODEL: przebieg, ocena i tekst wyniku bez przeglądarki (tests/pilot_js/samotest.test.js).
// Wymaga pilot.js (globalne: $, zPonowieniami, pilotWstrzymany, ODSTEP_STANU_MS, zaplanujStan, czasTrwania).
const SAMOTEST_MODEL = (() => {
  // Cisza 130 s: połączenie zamknięte przez tablicę zostaje w TIME_WAIT lwIP 120 s (jak kSettleMs w pilot_serwer.cpp).
  // Cisza jest też przed pierwszym pomiarem, żeby oba pomiary były w takich samych warunkach.
  const parametry = (odstepMs) => ({
    zapytan: 500, odstepMs, ciszaMs: 130000, pomiarow: 3, progB: 1024,
    lukaMs: 10000,           // o tyle spóźniony zegar strony znaczy, że telefon ją uśpił
    najdluzejMs: 60000,      // jedno zapytanie trwające dłużej: jak wyżej
    bezLacznosciMs: 90000,   // tyle samych nieudanych zapytań kończy test
  });
  // W symulatorze nie ma czego mierzyć: te same kroki, tylko szybko.
  const skrocone = (p) => ({ ...p, odstepMs: 20, ciszaMs: 5000 });
  const przewidywanyMs = (p) => 2 * p.ciszaMs + p.zapytan * p.odstepMs + 2 * (p.pomiarow - 1) * p.odstepMs;

  class Stop extends Error {
    constructor(powod, restart = false) {
      super(powod);
      this.restart = restart;
    }
  }

  // io: teraz() w ms, spij(ms), probka() i stan() (obiekty z tablicy, błąd: wyjątek), postep(opis).
  // sygnal.powod: niepusty, gdy użytkownik anulował albo strona zniknęła z ekranu.
  async function przebieg(parametryTablicy, io, sygnal) {
    let p = parametryTablicy;
    const w = { p, przed: null, po: null, start: null, udane: 0, nieudane: 0, obce: 0, czasMs: 0, przerwany: '', restart: false, sym: false, odStartuS: 0 };
    const poczatek = io.teraz();
    let koniecSerii = 0;
    const pilnuj = () => { if (sygnal.powod) throw new Stop(sygnal.powod); };

    async function czekaj(ms, faza) {
      const koniec = io.teraz() + ms;
      for (;;) {
        pilnuj();
        const zostalo = koniec - io.teraz();
        if (zostalo <= 0) return;
        if (faza) io.postep({ faza, zostaloMs: zostalo, udane: w.udane, p });
        const kawalek = Math.min(zostalo, 1000);
        const przed = io.teraz();
        await io.spij(kawalek);
        pilnuj();
        if (io.teraz() - przed > kawalek + p.lukaMs) throw new Stop('telefon uśpił stronę (zgaszony ekran albo inna aplikacja)');
      }
    }

    // Zapytanie z powtarzaniem; restart tablicy rozpoznajemy po numerze uruchomienia i czasie od startu.
    async function zapytaj(co) {
      let pierwszyBlad = 0;
      for (;;) {
        pilnuj();
        const przed = io.teraz();
        let o = null;
        try {
          o = await co();
        } catch (blad) {
          if (blad && blad.message === 'brak parowania') throw new Stop('telefon nie jest już sparowany z tablicą');
        }
        pilnuj();
        if (io.teraz() - przed > p.najdluzejMs) throw new Stop('telefon uśpił stronę albo tablica nie odpowiadała ponad minutę');
        if (o) {
          if (o.odStartuS < w.odStartuS || (w.start !== null && o.start !== undefined && o.start !== w.start)) {
            w.odStartuS = o.odStartuS;
            throw new Stop('tablica uruchomiła się ponownie w trakcie testu', true);
          }
          w.odStartuS = o.odStartuS;
          return o;
        }
        w.nieudane++;
        if (!pierwszyBlad) pierwszyBlad = przed;
        if (io.teraz() - pierwszyBlad >= p.bezLacznosciMs) throw new Stop('brak łączności z tablicą (tak wygląda też jej restart albo zawieszenie)');
        await czekaj(p.odstepMs);
      }
    }

    // Kilka próbek: bierzemy największą wolną pamięć i blok, żeby chwilowe pobieranie danych nie udawało ubytku.
    async function pomiar() {
      const probki = [];
      for (let i = 0; i < p.pomiarow; i++) {
        if (i) await czekaj(p.odstepMs);
        io.postep({ faza: 'pomiar', udane: w.udane, p });
        probki.push(await zapytaj(io.probka));
      }
      const ostatnia = probki[probki.length - 1];
      return {
        ...ostatnia,
        wolna: Math.max(...probki.map((s) => s.wolna)),
        blok: Math.max(...probki.map((s) => s.blok)),
        zapytaniaPierwsze: probki[0].zapytania,
      };
    }

    try {
      // Rozpoznanie przed ciszą: wersja, numer uruchomienia i czy to symulator.
      const pierwsza = await zapytaj(io.probka);
      w.start = pierwsza.start;
      w.sym = !!pierwsza.sym;
      w.wersja = pierwsza.wersja;
      w.restartPowod = pierwsza.restart;
      if (w.sym) p = w.p = skrocone(p);
      await czekaj(p.ciszaMs, 'cisza-przed');
      w.przed = await pomiar();
      let nastepne = io.teraz() + p.odstepMs;
      const nieudanePrzed = w.nieudane;
      while (w.udane < p.zapytan) {
        await czekaj(nastepne - io.teraz());
        nastepne = io.teraz() + p.odstepMs;
        await zapytaj(io.stan);
        w.udane++;
        io.postep({ faza: 'zapytania', udane: w.udane, p });
      }
      koniecSerii = w.udane + w.nieudane - nieudanePrzed;
      await czekaj(p.ciszaMs, 'cisza-po');
      w.po = await pomiar();
      // Zapytania obsłużone przez tablicę między pomiarami, których nie wysłał ten test (zapas na ciche ponowienia).
      w.obce = Math.max(0, w.po.zapytaniaPierwsze - w.przed.zapytania - koniecSerii - 1);
    } catch (blad) {
      if (!(blad instanceof Stop)) throw blad;
      w.przerwany = blad.message;
      w.restart = blad.restart;
    }
    w.czasMs = io.teraz() - poczatek;
    return w;
  }

  const znak = (n) => (n > 0 ? '+' : '') + n;

  function ocen(w) {
    const powody = [];
    const uwagi = [];
    let netto = null;
    let blok = null;
    if (w.restart) powody.push('Tablica uruchomiła się ponownie w trakcie testu.');
    else if (w.przerwany) powody.push(`Test przerwany: ${w.przerwany}.`);
    if (w.przed && w.po) {
      netto = w.po.wolna - w.przed.wolna;
      blok = w.po.blok - w.przed.blok;
      if (netto < -w.p.progB) powody.push(`Ubyło ${-netto} B pamięci wewnętrznej (próg ${w.p.progB} B).`);
      if (netto > w.p.progB) powody.push(`Przybyło ${netto} B, więcej niż próg ${w.p.progB} B: pierwszy pomiar był zaniżony (np. trwało pobieranie danych). Powtórz test.`);
      if (blok < 0) powody.push(`Największy wolny blok zmalał o ${-blok} B.`);
      if (w.po.buforZmian > w.przed.buforZmian) uwagi.push('Bufor odpowiedzi stanu zmienił pojemność w trakcie testu.');
      if (w.obce > 5) uwagi.push(`Tablica obsłużyła ${w.obce} zapytań spoza testu (inny telefon albo karta): wynik może być zakłócony.`);
    } else if (!powody.length) {
      powody.push('Brak obu pomiarów.');
    }
    if (w.udane < w.p.zapytan && !powody.length) powody.push(`Przeszło tylko ${w.udane} z ${w.p.zapytan} zapytań.`);
    if (w.nieudane > 0) uwagi.push(`Nieudane zapytania po drodze: ${w.nieudane}.`);
    return { zaliczony: powody.length === 0, powody, uwagi, netto, blok };
  }

  const trwanie = (ms) => {
    const s = Math.round(ms / 1000);
    return s < 60 ? `${s} s` : `${Math.floor(s / 60)} min ${s % 60} s`;
  };

  // Samowystarczalny wynik do skopiowania. Tylko pola z /api/samotest: bez PIN-u, tokenów, nazw sieci i adresów.
  function tekst(w, o, data) {
    const p = w.p;
    const linie = [`TEST PO WGRANIU: ${o.zaliczony ? 'ZALICZONY' : 'NIEZALICZONY'}`];
    if (w.sym) linie.push('SYMULACJA: to nie jest pomiar tablicy, liczby są udawane, a czasy skrócone.');
    for (const x of o.powody) linie.push('Powód: ' + x);
    for (const x of o.uwagi) linie.push('Uwaga: ' + x);
    linie.push(`Data (zegar telefonu): ${data}`);
    linie.push(`Wersja programu: ${w.wersja || 'nieznana'}`);
    linie.push(`Od startu tablicy: ${w.start === null ? 'nieznane' : trwanie(w.odStartuS * 1000)}; powód ostatniego restartu: ${w.restartPowod || 'nieznany'}`);
    linie.push(`Zapytania o stan: ${w.udane} z ${p.zapytan}, co ${p.odstepMs / 1000} s; cisza przed i po: ${p.ciszaMs / 1000} s; czas testu: ${trwanie(w.czasMs)}`);
    const para = (nazwa, klucz, jedn = ' B') => {
      const a = w.przed ? w.przed[klucz] + jedn : 'brak';
      const b = w.po ? w.po[klucz] + jedn : 'brak';
      linie.push(`${nazwa}: przed ${a}, po ${b}`);
    };
    para('Wolna pamięć wewnętrzna', 'wolna');
    linie.push(`Netto po ciszy: ${o.netto === null ? 'brak' : znak(o.netto) + ' B'} (próg +-${p.progB} B)`);
    para('Największy wolny blok', 'blok');
    linie.push(`Zmiana bloku: ${o.blok === null ? 'brak' : znak(o.blok) + ' B'} (nie może zmaleć)`);
    para('Najmniej wolnej od startu', 'minimum');
    para('Bufor stanu, pojemność', 'buforPoj');
    para('Bufor stanu, zmiany pojemności od startu', 'buforZmian', '');
    para('Bufor stanu, największa odpowiedź', 'buforSzczyt');
    para('Bufor stanu, zbudowane odpowiedzi', 'buforZbudowano', '');
    para('Gniazda otwarte', 'gniazda', '');
    para('Gniazda, najwięcej od startu', 'gniazdaMax', '');
    para('Zamknięcia przez telefon (od startu)', 'zamkKlient', '');
    para('Zamknięcia przez tablicę, z TIME_WAIT (od startu)', 'zamkSerwer', '');
    para('Zamknięcia: reset albo błąd (od startu)', 'zamkInne', '');
    return linie.join('\n');
  }

  return { parametry, skrocone, przewidywanyMs, przebieg, ocen, tekst, trwanie };
})();

(() => {
  if (!document.getElementById('st-start')) return;
  const M = SAMOTEST_MODEL;
  let sygnal = null;  // niepusty obiekt: test trwa

  $('st-czas').textContent = `Przewidywany czas: ${M.trwanie(M.przewidywanyMs(M.parametry(ODSTEP_STANU_MS)))} ` +
    `(zapytanie o stan co ${ODSTEP_STANU_MS / 1000} s, jak przy zwykłym odświeżaniu).`;

  async function pobierz(adres) {
    const odpowiedz = await zPonowieniami(adres, 'GET');
    if (!odpowiedz.ok) throw new Error('błąd ' + odpowiedz.status);
    return odpowiedz.json();
  }

  function postep(x) {
    const e = $('st-postep');
    $('st-sym').hidden = x.p.odstepMs >= ODSTEP_STANU_MS;
    if (x.faza === 'cisza-przed') e.textContent = `Cisza przed pomiarem: jeszcze ${M.trwanie(x.zostaloMs)}. Strona nic nie wysyła.`;
    else if (x.faza === 'cisza-po') e.textContent = `Cisza po zapytaniach: jeszcze ${M.trwanie(x.zostaloMs)}. Strona nic nie wysyła.`;
    else if (x.faza === 'zapytania') e.textContent = `Zapytania: ${x.udane} z ${x.p.zapytan}, zostało ok. ${M.trwanie((x.p.zapytan - x.udane) * x.p.odstepMs + x.p.ciszaMs)}.`;
    else e.textContent = 'Pomiar...';
  }

  function przyciski(trwa) {
    $('st-start').hidden = trwa;
    $('st-anuluj').hidden = !trwa;
    $('st-postep').hidden = !trwa;
  }

  async function uruchom() {
    if (sygnal) return;
    sygnal = { powod: '' };
    pilotWstrzymany = true;
    przyciski(true);
    $('st-wynik').hidden = true;
    $('st-sym').hidden = true;
    $('st-kopia').textContent = '';
    $('st-postep').textContent = 'Zaczynam...';
    let w = null;
    try {
      w = await M.przebieg(M.parametry(ODSTEP_STANU_MS), {
        teraz: () => Date.now(),
        spij: (ms) => new Promise((r) => setTimeout(r, ms)),
        probka: () => pobierz('/api/samotest'),
        stan: () => pobierz('/api/stan'),
        postep,
      }, sygnal);
    } catch (blad) {
      $('st-postep').textContent = 'Test się nie udał: ' + blad.message;
    }
    sygnal = null;
    pilotWstrzymany = false;
    przyciski(false);
    zaplanujStan();
    if (!w) { $('st-postep').hidden = false; return; }
    const o = M.ocen(w);
    $('st-sym').hidden = !w.sym;
    $('st-ocena').textContent = (o.zaliczony ? 'ZALICZONY' : 'NIEZALICZONY') + (w.sym ? ' (symulacja)' : '') +
      (o.powody.length ? '. ' + o.powody.join(' ') : '.');
    $('st-ocena').className = o.zaliczony ? 'dobry' : 'komunikat';
    $('st-tekst').value = M.tekst(w, o, new Date().toLocaleString('pl-PL'));
    $('st-wynik').hidden = false;
  }

  // iPhone po http nie ma navigator.clipboard (tylko https), więc zaznaczamy tekst i kopiujemy starym sposobem.
  // Musi to nastąpić od razu w obsłudze dotknięcia. Gdy i to się nie uda, tekst zostaje zaznaczony do ręcznej kopii.
  function kopiujZaznaczone() {
    const pole = $('st-tekst');
    pole.focus();
    pole.select();
    pole.setSelectionRange(0, pole.value.length);
    let ok = false;
    try { ok = document.execCommand('copy'); } catch { ok = false; }
    $('st-kopia').textContent = ok ? 'Skopiowano.' : 'Nie udało się skopiować samo. Tekst jest zaznaczony: przytrzymaj go i wybierz Kopiuj.';
  }

  function kopiuj() {
    if (typeof navigator !== 'undefined' && navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText($('st-tekst').value).then(() => { $('st-kopia').textContent = 'Skopiowano.'; }, kopiujZaznaczone);
    } else {
      kopiujZaznaczone();
    }
  }

  $('st-start').addEventListener('click', () => { uruchom(); });
  $('st-anuluj').addEventListener('click', () => { if (sygnal) sygnal.powod = 'anulowany przyciskiem'; });
  $('st-kopiuj').addEventListener('click', kopiuj);
  const zniknela = () => { if (sygnal && !sygnal.powod) sygnal.powod = 'strona zniknęła z ekranu (zgaszony ekran albo inna aplikacja)'; };
  document.addEventListener('visibilitychange', () => { if (document.hidden) zniknela(); });
  if (typeof window !== 'undefined' && window.addEventListener) window.addEventListener('pagehide', zniknela);
})();
)PILOT";

const char kPilotManifest[] = R"PILOT({
  "name": "Tablica LED: pilot",
  "short_name": "Tablica",
  "description": "Pilot do domowej tablicy LED (tylko w sieci domowej).",
  "lang": "pl",
  "start_url": "/",
  "scope": "/",
  "display": "standalone",
  "background_color": "#0b0f14",
  "theme_color": "#0b0f14",
  "icons": [
    { "src": "/ikona.png", "sizes": "192x192", "type": "image/png", "purpose": "any" }
  ]
}
)PILOT";

const unsigned char kPilotIcon[] = {
    137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 192, 0, 0, 0, 192,
    8, 2, 0, 0, 0, 221, 190, 251, 80, 0, 0, 3, 152, 73, 68, 65, 84, 120, 218, 237, 219, 177, 77, 4,
    65, 12, 5, 208, 203, 9, 72, 40, 135, 152, 34, 174, 8, 98, 10, 35, 166, 18, 122, 57, 42, 96, 110, 214,
    227, 213, 106, 236, 39, 253, 248, 36, 190, 30, 210, 200, 246, 222, 94, 94, 223, 68, 194, 185, 169, 64, 0, 18,
    128, 4, 32, 1, 72, 4, 32, 1, 72, 182, 7, 244, 184, 127, 60, 205, 224, 119, 31, 63, 239, 243, 25, 252,
    206, 231, 239, 215, 124, 6, 191, 115, 255, 126, 204, 103, 244, 119, 77, 212, 82, 178, 31, 128, 0, 2, 8, 160,
    98, 128, 254, 235, 232, 80, 59, 131, 142, 14, 181, 51, 232, 232, 144, 158, 65, 95, 135, 244, 20, 235, 7, 32,
    128, 0, 2, 168, 24, 32, 111, 32, 111, 32, 128, 0, 2, 8, 160, 29, 1, 61, 157, 81, 174, 183, 115, 168,
    163, 167, 191, 179, 174, 103, 253, 117, 184, 111, 63, 201, 128, 38, 231, 220, 235, 237, 76, 118, 52, 249, 59, 235,
    122, 178, 254, 187, 182, 235, 39, 19, 208, 161, 93, 201, 122, 59, 79, 59, 58, 244, 59, 235, 122, 122, 246, 19,
    95, 166, 198, 122, 25, 52, 181, 248, 59, 177, 94, 6, 77, 173, 254, 93, 189, 251, 177, 141, 23, 231, 28, 2,
    144, 0, 36, 0, 137, 0, 36, 0, 73, 33, 64, 230, 55, 250, 9, 29, 213, 155, 32, 155, 176, 79, 148, 19,
    1, 100, 135, 213, 112, 199, 151, 12, 200, 22, 189, 91, 63, 249, 128, 220, 241, 180, 234, 7, 32, 128, 0, 2,
    168, 24, 32, 95, 83, 244, 233, 7, 32, 128, 0, 2, 168, 24, 32, 111, 32, 111, 32, 128, 0, 2, 8, 160,
    29, 1, 153, 68, 155, 68, 219, 133, 217, 133, 93, 177, 11, 179, 141, 183, 141, 119, 15, 228, 30, 232, 228, 123,
    32, 17, 39, 173, 2, 144, 0, 36, 0, 137, 0, 36, 0, 201, 126, 128, 204, 111, 244, 19, 1, 100, 130, 108,
    194, 62, 83, 78, 4, 144, 29, 86, 195, 29, 95, 50, 32, 91, 244, 110, 253, 228, 3, 114, 199, 211, 170, 31,
    128, 0, 2, 8, 160, 98, 128, 124, 77, 209, 167, 31, 128, 0, 2, 8, 160, 98, 128, 188, 129, 188, 129, 0,
    2, 8, 32, 128, 118, 4, 100, 18, 109, 18, 109, 23, 102, 23, 118, 197, 46, 204, 54, 222, 54, 222, 61, 144,
    123, 160, 147, 239, 129, 68, 156, 180, 10, 64, 2, 144, 0, 36, 2, 144, 0, 36, 251, 1, 50, 191, 209, 79,
    4, 144, 9, 178, 9, 251, 76, 57, 17, 64, 118, 88, 13, 119, 124, 201, 128, 108, 209, 187, 245, 147, 15, 200,
    29, 79, 171, 126, 0, 2, 8, 32, 128, 138, 1, 242, 53, 69, 159, 126, 0, 2, 8, 32, 128, 138, 1, 242,
    6, 242, 6, 2, 8, 32, 128, 0, 218, 17, 144, 73, 180, 73, 180, 93, 152, 93, 216, 21, 187, 48, 219, 120,
    219, 120, 247, 64, 238, 129, 78, 190, 7, 18, 113, 210, 42, 0, 9, 64, 2, 144, 8, 64, 2, 144, 236, 7,
    200, 252, 70, 63, 17, 64, 38, 200, 38, 236, 51, 229, 68, 0, 217, 97, 53, 220, 241, 37, 3, 178, 69, 239,
    214, 79, 62, 32, 119, 60, 173, 250, 1, 8, 32, 128, 0, 42, 6, 200, 215, 20, 125, 250, 1, 8, 32, 128,
    0, 42, 6, 200, 27, 200, 27, 8, 32, 128, 0, 2, 104, 71, 64, 38, 209, 38, 209, 118, 97, 118, 97, 87,
    236, 194, 108, 227, 109, 227, 221, 3, 185, 7, 58, 249, 30, 72, 196, 73, 171, 0, 36, 0, 9, 64, 34, 0,
    9, 64, 178, 225, 119, 97, 230, 55, 250, 137, 124, 23, 102, 130, 108, 194, 62, 81, 78, 4, 144, 29, 86, 195,
    29, 95, 50, 32, 91, 244, 110, 253, 228, 3, 114, 199, 211, 170, 31, 128, 0, 2, 8, 160, 98, 128, 124, 77,
    209, 167, 31, 128, 0, 2, 8, 160, 98, 128, 188, 129, 188, 129, 0, 2, 8, 32, 128, 118, 4, 100, 18, 109,
    18, 109, 23, 102, 23, 118, 197, 46, 204, 54, 222, 54, 222, 61, 144, 123, 160, 147, 239, 129, 68, 156, 180, 10,
    64, 2, 144, 0, 36, 2, 144, 0, 36, 251, 1, 50, 191, 209, 79, 4, 144, 9, 178, 9, 251, 76, 57, 17,
    64, 118, 88, 13, 119, 124, 201, 128, 108, 209, 187, 245, 147, 15, 200, 29, 79, 171, 126, 0, 2, 8, 32, 128,
    138, 1, 242, 53, 69, 159, 126, 0, 2, 8, 32, 128, 138, 1, 242, 6, 242, 6, 2, 8, 32, 128, 0, 218,
    17, 144, 73, 180, 73, 180, 93, 152, 93, 216, 21, 187, 48, 219, 120, 219, 120, 247, 64, 238, 129, 78, 190, 7,
    18, 113, 210, 42, 0, 9, 64, 2, 144, 8, 64, 2, 144, 236, 7, 200, 252, 70, 63, 17, 64, 38, 200, 38,
    236, 51, 229, 68, 0, 217, 97, 53, 220, 241, 37, 3, 178, 69, 239, 214, 79, 62, 32, 119, 60, 173, 250, 1,
    8, 32, 128, 0, 42, 6, 200, 215, 20, 125, 250, 1, 8, 32, 128, 0, 42, 6, 200, 27, 200, 27, 8, 32,
    128, 206, 1, 36, 98, 27, 47, 0, 9, 64, 2, 144, 8, 64, 2, 144, 0, 36, 165, 242, 7, 176, 3, 244,
    131, 3, 122, 33, 92, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130,
};
const unsigned kPilotIconSize = 977;
