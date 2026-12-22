# Boty (gałąź `boty`)

Pliki: `OPPath.*` (siatka, A*, kolejka, analiza mapy), `OPBotBrain.*` (mózg drużyny, poziomy, statystyki), `OPBotController.*` (pojedynczy bot: zmysły, ruch, celowanie).

## Jak to działa
1. **Migawka siatki** (`FOPNav`): z `AOPMap` (tylko interfejs: `CellWalkable`, `CanStep`, `FloorZ`, `CellBreakable`, `GridVersion`, `GetBombsite*`, `GetSpawn`) powstają tablice: przejścia na 8 kierunków (z/bez zamkniętych zniszczalnych), wysokość, odległość od ściany. Po zmianie `GridVersion` odbudowa (kilka ms, tylko po zniszczeniu).
2. **A\***: kopiec, tablice ze znacznikiem (bez alokacji na szukanie), wznawialne szukanie w kawałkach po 48 węzłów. Kolejka żądań z budżetem 0,2 ms na klatkę dla wszystkich botów (`PumpOncePerFrame`). Wynik: wygładzanie z zapasem na kapsułę (próbkowanie ±36 cm, różnica wysokości ≤ 25 cm), bufor 24 wyników ważny 4 s i do zmiany `GridVersion`. Mapy kosztów: tłok (koledzy wybierają inne linie) i niebezpieczeństwo (gdzie widziano wroga), zanikają co sekundę.
3. **Analiza przy ładowaniu mapy** (`FOPNav::Analyze`, bez współrzędnych ręcznych): dla każdego site'u trasy ataku i obrony (do 3 różnych linii), wejście i najwęższe miejsce (choke), pozycje obrońców z kątem na wejście (mała ekspozycja, przy ścianie), miejsca podłożenia, pozycje po podłożeniu, miejsca zbiórki do odbicia, pozycje do czyszczenia site'u, rozwidlenie linii (mid). Wszystko przez widoczność na siatce z wysokością oczu.
4. **Mózg drużyny** (`FOPTeamBrain`): na początku rundy plan (A, B, split, wolny domyślny, czasem skrót przez zniszczalną ścianę), role, ekonomia drużyny (pistol/eco/half/full, jedna snajperka, limity smoke i ładunków). W rundzie wydaje botom rozkazy (`FOPOrder`: Move, Hold, Plant, Defuse, Pick, Breach) z informacją o rzucie granatu. Informacje drużyny: tylko z widoku, słuchu i meldunków z opóźnieniem.
5. **Bot**: widok 120° z promieniami (smoke zasłania, flash oślepia), słuch (kroki biegiem do 14 m, strzały wg `MaxDist` dźwięku, błąd pozycji), reakcja, obrót z limitem deg/s, błąd celu malejący z czasem na celu, kompensacja odrzutu wg poziomu, hamowanie przed strzałem (counter-strafe), serie zależne od dystansu. Rzut granatu: rozwiązanie toru balistycznego (prędkość 1400, grawitacja 980) i sprawdzenie łuku.

## Poziomy
`BotLevel=0|1|2` (opcja URL, np. `?BotLevel=2`) lub `-OPBotLevel=N` (domyślnie 1). Tabela w `OPLevel()` w `OPBotBrain.cpp`. Menu startowe nie ma wyboru (nie robiłem, to osobna zmiana w `OPMenu`).

## Flagi
- `-OPBotStats=<rund>`: wiele rund bez człowieka (człowiek bez drużyny), wydruk `OPBOTSTATS` i wyjście. Szybko: `-benchmark -fps=60` (stały krok 1/60 s, bez czekania). Przykład w sekcji niżej.
- `-OPBotDump`: co 20 s rundy stan wszystkich botów.
- `-OPPathBench`: czasy szukania na mapie i na syntetycznej siatce 112 x 100.
- Log: `OPBOT stuck` (bot bez postępu > 2,4 s przy ruchu, z szczegółami), `OPBOT learned blocked cell`, `OPBOT round`, `OPBOT plan`, `OPBOT throw impossible`.

Uruchomienie: `UnrealEditor.exe <uproject> -game -RenderOffscreen -windowed -ResX=640 -ResY=360 -unattended -nosplash -nosound -OPBotStats=40 -benchmark -fps=60 -abslog=<plik>`.

## Zawieszony bot (przyczyna)
Zob. raport: stary `WalkTo` przy nieudanym A\* dodawał prostą linię do celu, a `RandomNear` wybierał cele tylko po `IsWalkable`, więc bot szedł w ścianę. Dodatkowo cel w zamkniętej kieszeni był nieosiągalny. Teraz: nieosiągalny cel = bot uznaje rozkaz za wykonany i loguje `OPBOT unreachable`; brak postępu 0,8 s skok i krok w bok, 1,5 s koszt komórki przed nosem i nowa ścieżka, 2,4 s log `OPBOT stuck` plus nauczenie się zablokowanej komórki (siatka mówiła „przejście”, kolizja nie), strzał w zniszczalną ścianę przed nosem, albo ustąpienie koledze. Trzymanie pozycji celowo nie liczy się jako zawieszenie.

## Otwarte punkty
Patrz raport końcowy w rozmowie oraz sekcja „Wyniki” poniżej (uzupełniana po testach).

## Wyniki (mapa 52817fc, 112 x 100, poziom normal, `-benchmark -fps=60`)
- Szukanie ścieżek (mapa): mediana 0,12 ms, p95 0,52 ms, najgorsze 1,05 ms; syntetyczna 112x100: mediana 0,09, najgorsze 1,5 ms. 10 botów co 1,5 s: średnio 0,03 ms/klatkę, najgorsza klatka 0,9 ms (kończące się szukanie + wygładzanie).
- Analiza mapy przy ładowaniu: 8,4 ms. Wszystkie boty razem: średnio 0,08 ms/klatkę (z pompą ścieżek 0,0015), skoki do 7 ms (początek rundy).
- 30 rund: atak 63 %, podłożenie 77 %, 5 rozbrojeń, 2 zawieszenia. 28 rund (druga seria po zmianie rotacji, przerwana): atak 54 %, podłożenie 68 %, 4 zawieszenia.
- Rzuty: ~50 smoke i ~70 flash na 30 rund. Przebicie ładunkiem (breach): 0 w testach, nieprzetestowane.
## Otwarte
- Zawieszenia przy komórce (100,67/100,68) na wysokości 90: siatka mówi „przejście”, kolizja (OPBlk_397) nie. Naprawa po stronie siatki mapy (`CanStep` vs. rzeczywista kolizja); boty uczą się komórki, ale uczenie ginie przy przebudowie rund. Czasy 44–53 s.
- Mid = 0 punktów na nowej mapie (rozwidlenie 5397 nie daje kandydatów).
- Poziomy easy/hard nie mierzone statystycznie; brak wyboru w menu.
