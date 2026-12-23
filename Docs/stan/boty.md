# Boty (gałąź `boty`)

Pliki: `OPPath.*` (siatka, A*, kolejka, analiza mapy), `OPBotBrain.*` (mózg drużyny, poziomy, statystyki), `OPBotController.*` (pojedynczy bot: zmysły, ruch, celowanie).

## Jak to działa
1. **Migawka siatki** (`FOPNav`): z `AOPMap` (tylko interfejs: `CellWalkable`, `CanStep`, `FloorZ`, `CellBreakable`, `GridVersion`, `GetBombsite*`, `GetSpawn`) powstają tablice: przejścia na 8 kierunków (z/bez zamkniętych zniszczalnych), wysokość, odległość od ściany. Po zmianie `GridVersion` przeliczane są tylko zmienione pola i ich sąsiedzi (0,12 ms zamiast 0,81 ms; `-OPPathBench` porównuje wynik z pełną przebudową).
2. **A\***: kopiec, tablice ze znacznikiem (bez alokacji na szukanie), wznawialne szukanie w kawałkach po 48 węzłów. Kolejka żądań z budżetem 0,2 ms na klatkę dla wszystkich botów (`PumpOncePerFrame`). Wynik: wygładzanie z zapasem na kapsułę (próbkowanie ±36 cm, różnica wysokości ≤ 25 cm), bufor 24 wyników ważny 4 s i do zmiany `GridVersion`. Mapy kosztów: tłok (koledzy wybierają inne linie) i niebezpieczeństwo (gdzie widziano wroga), zanikają co sekundę.
3. **Analiza przy ładowaniu mapy** (`FOPNav::Analyze`, bez współrzędnych ręcznych): dla każdego site'u trasy ataku i obrony (do 3 różnych linii), wejście i najwęższe miejsce (choke), pozycje obrońców z kątem na wejście (mała ekspozycja, przy ścianie), miejsca podłożenia, pozycje po podłożeniu, miejsca zbiórki do odbicia, pozycje do czyszczenia site'u, rozwidlenie linii (mid). Wszystko przez widoczność na siatce z wysokością oczu.
4. **Mózg drużyny** (`FOPTeamBrain`): na początku rundy plan (A, B, split, wolny domyślny, czasem skrót przez zniszczalną ścianę), role, ekonomia drużyny (pistol/eco/half/full, jedna snajperka, limity smoke i ładunków). W rundzie wydaje botom rozkazy (`FOPOrder`: Move, Hold, Plant, Defuse, Pick, Breach) z informacją o rzucie granatu. Informacje drużyny: tylko z widoku, słuchu i meldunków z opóźnieniem.
5. **Ruch i użycie**: bot biegnie. Idzie cicho (`ShouldWalk`) tylko, gdy rozkaz na to pozwala (`bQuiet`): ostatnie metry do kąta albo znany przeciwnik w 14 m; ostrożnie na zakrętach (`bClear`) przy site'cie lub znanym kontakcie. Retake, naciąg na site i ucieczka pod ogniem: zawsze bieg. Kąt z rozkazu pilnowania jest obserwowany dopiero przy miejscu; po drodze patrzy przed siebie (z szansą `PreAim` na widoczny kąt). Rozbraja jeden bot (najkrótsza droga do bomby), zmiana tylko gdy zginie, zatnie się lub nie zdąży. Podkłada i rozbraja stojąc i bez strzelania; gdy po puszczeniu nie byłoby drugiej próby, nie reaguje na wroga. Po przyklejeniu ładunku odbiega na 4 m.
6. **Bot (zmysły i walka)**: widok 120° z promieniami (smoke zasłania, flash oślepia), słuch (kroki biegiem do 14 m, strzały wg `MaxDist` dźwięku, błąd pozycji), reakcja, obrót z limitem deg/s, błąd celu malejący z czasem na celu, kompensacja odrzutu wg poziomu, hamowanie przed strzałem (counter-strafe), serie zależne od dystansu. Rzut granatu: rozwiązanie toru balistycznego (prędkość 1400, grawitacja 980) i sprawdzenie łuku.

## Poziomy
`BotLevel=0|1|2` (opcja URL, np. `?BotLevel=2`) lub `-OPBotLevel=N` (domyślnie 1). Tabela w `OPLevel()` w `OPBotBrain.cpp`. Menu startowe nie ma wyboru (nie robiłem, to osobna zmiana w `OPMenu`).

## Flagi
- `-OPBotStats=<rund>`: wiele rund bez człowieka (człowiek bez drużyny), wydruk `OPBOTSTATS` i wyjście. Szybko: `-benchmark -fps=60` (stały krok 1/60 s, bez czekania). Przykład w sekcji niżej.
- `-OPBotDump`: co 20 s rundy stan wszystkich botów.
- `-OPPathBench`: czasy szukania na mapie i na syntetycznej siatce 112 x 100.
- Log: `OPBOT stuck` (bot bez postępu > 2,4 s przy ruchu, z szczegółami), `OPBOT learned blocked cell`, `OPBOT round`, `OPBOT plan`, `OPBOT throw impossible`.

Uruchomienie: `UnrealEditor.exe <uproject> -game -RenderOffscreen -windowed -ResX=640 -ResY=360 -unattended -nosplash -nosound -OPBotStats=40 -benchmark -fps=60 -abslog=<plik>`.

## Zacięcia
Bez postępu (90 cm) przez: 0,8 s skok i krok w bok; 1,5 s droga od nowa bez bufora i bez wygładzania; 2,4 s log, ewentualnie nauczenie pola (tylko po prawdziwym uderzeniu w ścianę, do końca rundy), strzał w zniszczalne albo ustąpienie koledze; po 4 s jeszcze raz od początku, potem porzucenie celu: krótki objazd i inny punkt (bombiarz: inne miejsce podłożenia, po dwóch porażkach podkłada tam, gdzie stoi). Główna przyczyna zacięć w biegu to za wczesny skręt na następny punkt drogi (ścięcie rogu), naprawione.

## Zawieszony bot (dawna przyczyna)
Zob. raport: stary `WalkTo` przy nieudanym A\* dodawał prostą linię do celu, a `RandomNear` wybierał cele tylko po `IsWalkable`, więc bot szedł w ścianę. Dodatkowo cel w zamkniętej kieszeni był nieosiągalny. Teraz: nieosiągalny cel = bot uznaje rozkaz za wykonany i loguje `OPBOT unreachable`; brak postępu 0,8 s skok i krok w bok, 1,5 s koszt komórki przed nosem i nowa ścieżka, 2,4 s log `OPBOT stuck` plus nauczenie się zablokowanej komórki (siatka mówiła „przejście”, kolizja nie), strzał w zniszczalną ścianę przed nosem, albo ustąpienie koledze. Trzymanie pozycji celowo nie liczy się jako zawieszenie.

## Rotacje obrońców
Liczy się żywych obrońców przy site'cie przeciw napastnikom znanym tam z meldunków (widok do 8 s, dźwięk do 5 s, tylko żywi). Jeden widziany albo same dźwięki (od dwóch): idzie tylko gracz ze środka, więc zmyłka działa. Dwóch widzianych albo widziana bomba i obrońców jest mniej niż znanych napastników: środek, potem jeden z drugiego site'u; ostatni zostaje jako kotwica, chyba że wszyscy żywi napastnicy są namierzeni tutaj albo widziano trzech z bombą. Przeniesiony zostaje min. 12 s i wraca tylko na nowszy meldunek. Na tej mapie nie ma pozycji na środku (mid = 0), więc po jednym widzianym nikt się nie rusza. Ok. 1 rotacja na rundę.

## Poziom przeciw poziomowi
`-OPBotLevelAtk=0|1|2 -OPBotLevelDef=0|1|2` (tylko do pomiarów, razem z `-OPBotStats=`). Po 40 rund na każdą stronę: normalny wygrał z łatwym 77:3, trudny z normalnym 79:1 (23.12.2026). Łatwy otwiera ogień, zanim dobrze wyceluje (`FireSlop` 2,5), więc pudłuje (celność 14–19 %).

## Celowanie
Obrót pełną prędkością poziomu daleko od celu, przy celu zwalnia: `AimEase` (1/s) razy pozostały kąt. Łatwy 12, normalny 22, trudny 40.

## Wyniki (22.12.2026, po rewizji, poziom normal, `-benchmark -fps=60 -nullrhi`, 60 rund)
| | przed | po |
| --- | --- | --- |
| Wygrane atak / obrona | 37 / 23 | 33 / 27 |
| Podłożenia | 42 | 48 |
| Rozbrojenia (rozpoczęte) | 10 (30) | 19 (24) |
| Wygrane przez upływ czasu | 7 | 0 |
| Czas do site'u | 39,1 s | 23,8 s |
| Średnia runda | 86 s | 60 s |
| Zacięcia | 0 | 0 |
| Celność botów | 58,7 % | 52,5 % |
| Klatka bez obrazu (czas rzeczywisty) | 0,66 ms | 0,69 ms |

„Przed” to stan po v0.3.0 (z dołożonymi tylko pomiarami).
Po dodaniu rotacji (poziom normal, dwie serie po 60 rund): atak/obrona 29/31 i 23/37, podłożenia 38 i 36, rozbrojenia 14 i 21, rotacje 67 i 69, zacięcia 0 (pomiar 23.12.2026, po naprawie `return` wciągniętego do komentarza w `ThinkDefend`; wcześniejsze liczby były nieważne).

## Otwarte
- Boty nigdy nie odpuszczają rundy (brak ratowania broni), przy szybkim retake'u bomba prawie nie wybucha.
- Mid = 0 punktów na nowej mapie (rozwidlenie nie daje kandydatów).
- Skrót przez zniszczalną ścianę (breach) nie występuje w meczach (0 w testach); ucieczkę od ładunku sprawdzono tylko wymuszonym testem.
- Brak wyboru poziomu w menu.
