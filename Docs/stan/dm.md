# Deathmatch (gałąź `dm`, 25.12.2026)

Każdy na każdego, do 10 graczy, boty uzupełniają skład. Wybór w menu („TRYB GRY”) dla gry z botami i hostowania; dołączający dostaje tryb serwera.

## Gdzie co jest
- `OPDeathmatch.h/.cpp`: klasa `AOPDeathmatchMode : AOPGameMode`, wszystkie stałe w `namespace OPDm` (limit 40, 10 min, odrodzenie 1,5 s, ochrona 2 s, zmiana broni 6 s, ściany 90 s, odległości).
- `OPHUDDm.cpp`: górny pasek, tabela, ochrona, ekran po śmierci, sterownik zdjęć.
- Uruchomienie bez menu: adres `/Engine/Maps/Entry?game=/Script/Overprint.OPDeathmatchMode`.
- O tym, kto jest wrogiem, decyduje **tylko** `OPSameSide` / `OPIsEnemy` (`OPGameState.h`). W deathmatchu `Team` oznacza jedynie strój. Nie porównywać `Team` w nowym kodzie trafień, HUD-u i kolorów.
- Fazy z trybu z bombą: Warmup, Live (`PhaseEnd` = koniec meczu), MatchEnd (tabela 10 s, potem nowa gra).

## Zasady, które nie są oczywiste
- Miejsce odrodzenia: 64 losowe pola z całej mapy, najpierw daleko od wrogów i poza linią widoku. Bez współrzędnych na sztywno, więc zadziała na większej mapie.
- Ochrona: biały kontur zamiast magenty, brak obrażeń i znacznika trafienia, kończy się przy pierwszym strzale. Boty nie celują w chronionych.
- Broń: koło ma 3 kategorie, wszystko za darmo. Bez granatów i ładunku. Przez 6 s po odrodzeniu zmiana od razu, później od następnego życia.
- Ciało leży 6 s i przygasa. Zniszczona ściana wraca po 90 s, a jeśli ktoś przy niej stoi, dopiero gdy odejdzie.
- Boty nie używają mózgu drużyny: idą za ostatnio widzianym wrogiem lub hałasem, inaczej w inną część mapy.

## Sprawdzanie
- `-OPDmStats=<mecze>`: same boty, log `OPDM ...` (odrodzenia, śmierci, miejsca zabójstw), potem wyjście. Każda seria z własnym `-OPBotSeed`.
- `-OPDmShots`: zdjęcia `Saved/Shots/dm_*.png`. Sterownik na końcu wpisuje liderowi 40 zabójstw, więc wynik na `dm_end.png` nie jest prawdziwy.

## Pomiary (kod po scaleniu v0.7.1, 3 mecze botów)
| | mecz 1 | mecz 2 | mecz 3 |
| --- | --- | --- | --- |
| koniec | 40 zabójstw, 557 s | 40 zabójstw, 591 s | czas, 600 s (36) |
| rozrzut zabójstw | 23–40 | 27–40 | 29–36 |
| odrodzenia | 313 | 342 | 334 |
| najbliższy wróg: średnio / najmniej | 28,8 / 18,1 m | 28,7 / 15,1 m | 28,7 / 15,7 m |
| widziany przez wroga przy odrodzeniu | 0 | 0 | 0 |
| śmierć przed 2 s / przed 3 s | 0 / 2 | 0 / 5 | 0 / 5 |
| boty stoją (także w walce) | 21 % | 20 % | 19 % |

Wybór miejsca: średnio 0,08–0,13 ms, najwyżej 4,3 ms. W meczu 3 do 8 z 1705 celów botów nie było drogi; bot bierze wtedy inny cel.

Sieć (host + klient `-PktLag=30`, dołączenie po ok. 35 s meczu): tryb dotarł do klienta, bot ustąpił miejsca, 27 z 28 trafień klienta potwierdzonych, 2 śmierci i odrodzenia, wyjście bez błędów.
Korekty ruchu: 11 w ok. 70 s, 5 z nich ok. 53–56 cm, w sekundach, w których klient miał klatki 84–400 ms (komputer zajęty). Do powtórzenia na wolnym komputerze.

## Niesprawdzone
- Więcej niż jeden dołączony gracz; zdjęcia z ekranu klienta; FPS w deathmatchu na tle trybu z bombą.
- Większa mapa (`mapa150`): `SpawnFar` wystarcza (sprawdzone w 1 meczu, liczby w `mapa.md`).
