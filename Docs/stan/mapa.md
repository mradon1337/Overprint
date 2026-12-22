# Stan: duża mapa (etap 1: układ i bryły) — 22.12.2026

**Etap 1 zrobiony w kodzie** (branch `mapa`): układ 112 x 100 m, wysokości, rampy, 30 zniszczalnych, walidator. Wygląd to tylko bryły ze starymi materiałami (bez fasad); dekoracja to etap 2.
Pomiary i wyniki meczu botów: sekcja „Wyniki” na dole.

## Skąd się biorą dane
`Scripts/map_layout.py` (Python, bez bibliotek) jest jedynym źródłem układu. `python Scripts/map_layout.py` zapisuje:
- `Source/Overprint/OPMapConst.h` (GW, GH, CellCm, prędkość biegu) — stałe używane wszędzie (`AOPMap::GW/GH/Cell/WorldHalfX()`),
- `Source/Overprint/OPMapLayout.inc` (teren znakami, strefy, wysokości w cm, rampy, punkty, chokes, sloty spawnów, kamery) — wkompilowane w `OPMap.cpp`, więc działa w paczce,
- `Scripts/map_layout.json` (to samo + lista zniszczalnych; wejście dla późniejszego skryptu edytorowego pisającego `.umap`),
- `Saved/Shots/plan.png` (widok z góry: wysokości kolorem, zniszczalne pomarańczowe, osłony brązowe) i metryki w konsoli (czasy BFS, LOS, ekspozycja spawnów).
Po zmianie układu: uruchom skrypt, zbuduj. Żadnych literałów rozmiaru mapy w C++ (OPEnv: AO, skyline, tour liczą z `AOPMap::WorldHalfX/Y`).

Znaki terenu: `#` ściana, `.` podłoga, `T`/`D` pokoje spawnu (strefa kupowania), `A`/`B` podłoga witryny, `c` skrzynia 1 m, `C` skrzynia 2 m (blokuje wzrok), `F` fontanna 1,2 m, `w` zniszczalna ściana 4 m, `k` zniszczalna skrzynia 1 m.
Wysokość podłogi na komórkę (cm). Rampy to lista prostokątów (kierunek wznoszenia, h0, h1) z nachylonym pudłem kolizji; schody to sąsiednie komórki co 20 cm.
Orientacja: atak na zachodzie (mały x), obrona na wschodzie, A na północy (mały y), B na południu. Komórka = 1 m.

## Układ
- Spawn ataku x 2..17, spawn obrony x 95..108 (dwa pasma wokół „budynku” w środku, żeby rotacja przez obronę była dłuższa).
- Trzy linie. A: spawn → ciasny korytarz → lobby z fontanną → długa linia głównej (ok. 43 m) → dziedziniec → tunel-rampa 4 m szerokości do witryny. „Garden” = drugie wąskie wejście obok tunelu (4 m), rozdzielone zniszczalną ścianą. A short = rampa z mida (4 m). A link = rampa od strony obrony (4 m).
- Mid: obniżony do 0 (reszta 60), rampa zjazdowa ze spawnu, przegroda przy wyjściu, wyspa i „budynek” zasłaniający korytarz obrony, fontanna jako prawdziwa osłona.
- Witryna A: podniesiona do 150 cm, „heaven” 270 cm ze schodami (zeskok jednokierunkowy 120 cm), ok. 21 x 19 m. Witryna B: bez heavenu, słup (drzewo) pośrodku, dziedziniec przed nią obniżony do 0.
- Zniszczalne: 30 (4 ściany na połowę mapy: przegroda garden/tunel, pokój boczny ↔ main, korytarz ↔ zamknięty pokój, zamknięty pokój ↔ mid, plus 22 skrzynie-barykady). Nic nie otwiera widoku spawn–spawn (walidator).

## Kod
- `OPMap.h/.cpp`: wspólny interfejs dla botów (`WorldToCell, CellCenter(Z=podłoga), FloorZ, CellWalkable, CanStep, CellBreakable, GridVersion`), `GetBlocks()` (lista pudeł podłóg/ramp/ścian dla kolizji i wyglądu), `GetPoint`, `GetCams`, `IsReachable`. `CanStep`: góra ≤ 35 cm, dół do 180 cm jednokierunkowo (kara w A*), ukośnie oba narożniki otwarte i w granicy 35 cm względem obu końców.
  `FindPath` (stary A*, tylko dostosowany do wysokości) przejmie agent „Boty” (OPPath.*).
- `OPMapCheck.cpp`: walidator + monitor meczu. W buildach deweloperskich startuje 1,5 s po BeginPlay (serwer/standalone); `-OPMapCheck` kończy po nim grę. Linie `OPCHECK ...` (MISS/FAIL = cel niespełniony). Sprawdza: osiągalność, czasy (siatka i A* wygładzony), szerokość chokes, najdłuższe linie widzenia, ekspozycję spawnów (siatka + 2400 promieni na wysokości oczu), sweep kapsuły (komórka bez przeszkody i z podłogą ±3 cm; każdy dozwolony krok z dolną krawędzią kapsuły 36 cm nad wyższym końcem). Całość ok. 35 ms.
  `-OPMonitor` / `-OPWatch`: `MonitorTick` loguje fazy, długość rund, podłożenia, liczbę atakujących na witrynach i boty stojące ≥ 3 s (`OPSTUCK`, z informacją, czy przy ścianie/zniszczalnej).
- `OPEnv.cpp`: podłoga/rampy/ściany z `GetBlocks()` (materiał wg strefy), skrzynie i fontanny z siatki z wysokością, litery A/B na podłodze, skyline i AO z stałych mapy. Fasady wycięte (etap 2).
- `OPBreakable.cpp`: `IsColumnOpen` liczy pasmo przejścia od podstawy ściany, nie od Z = 0.
- Tour: `-OPTour` robi 8 zrzutów z oczu z kamer zapisanych w układzie (`Saved/Shots/tour_*.png`).

## Bot stojący przy zniszczalnej ścianie — ustalenie
Niepotwierdzone na żywo (nie udało się odtworzyć na starej mapie), ale w kodzie są dwie rzeczy, które to powodują:
1. `WalkTo`: gdy `FindPath` zawodzi (cel w pokoju osiągalnym tylko przez nienaruszoną zniszczalną ścianę), bot dostaje ścieżkę „prosto do celu” (`Path.Add(D2)`) i idzie w ścianę. Skok i obejście po 0,7 s też planują do tego samego celu, więc nic nie zmieniają. To jest zgodne z objawem (nos w ścianie, 30 s).
2. Cele wybierane przez `RandomNear` sprawdzały tylko `IsWalkable`, nie osiągalność. Nowe `IsReachable` / `GetRandomWalkable` (tylko komórki połączone ze spawnem przy nienaruszonych ścianach) i `GridVersion` są w interfejsie; naprawę po stronie bota (porzucenie celu, strzał w ścianę) robi agent „Boty”.
Poprawione po stronie mapy: A* i kolizja korzystają z tej samej definicji „komórka chodna” (walidator ze sweepem kapsuły to pilnuje), a pasmo przejścia przez dziurę w ścianie jest liczone od podłogi.

## Wyniki (walidator `-OPMapCheck`: PASS, 0 braków; prędkość karabinu 5,6 m/s)
| Cel | Wymagane | Zmierzone (A* wygładzony) |
| --- | --- | --- |
| atak → bramy kontaktu (A / mid / B) | 9–12 s | 10,8 / 9,9 / 10,6 s |
| atak → wejście na A: main / garden / short | 14–17 s | 15,5 / 16,3 / 14,3 s |
| atak → wejście na B: main / garden / short | 14–17 s | 15,1 / 16,0 / 14,5 s |
| obrona → witryna (bliższe pasmo spawnu) A / B | 5–7 s | 5,6 / 5,6 s (z drugiego pasma 9,5 s) |
| rotacja A↔B przez obronę | 13–17 s | 15,2 s (siatka) |
| rotacja A↔B przez mid | 10–13 s | 12,4 s (siatka) |
| szerokość chokes (8 sztuk) | 3–4 m | 4 m każdy |
| najdłuższe linie widzenia | ≤ 45 m, 2 miejsca | 45 m: mid, A main, B main (pozostałe ≤ 42 m) |
| LOS spawn → choke / bramy / drugi spawn | brak | 0 (siatka + 2400 promieni) |
| sweep kapsuły | wszystkie chodne komórki i kroki | 0 z 4205 komórek, 0 z 14201 kroków |
Przy 5,0 m/s czasy są o 12% dłuższe (atak → wejścia 16–19 s).

Mecz botów offscreen (aktualni boty, 7 rund do przerwania, nikt nie kończył meczu; człowiek ginie na starcie rundy, więc atak ma 4 boty): atakowano obie witryny (A w rundach 2, 3, 6, 7, B w 1, 4, 5, 8); bomba podłożona na B w 4 rundach (po 20–23,5 s gry), na A nigdy (atakujący giną na wejściu w 17–25 s). Długość rund 17,5–48,5 s gry, limit 100 s nigdy nie został osiągnięty. Brak crashy.
Stojące boty (OPSTUCK, ≥ 3 s w bezruchu): 130 linii, najdłużej 18 s; prawie wszystkie to obrońcy trzymający pozycję przy barykadach `k` lub w otwartym polu (walka/hold). Bot nie zgłasza z zewnątrz, czy stoi celowo, więc test nie odróżnia utknięcia od trzymania pozycji; żaden przypadek „pchania w ścianę” nie został potwierdzony.

## Propozycje czasów rund (nie zastosowane)
Czas rundy 100 s wystarcza na dojście (16 s) + podłożenie + rotację (15 s) + 35 s bomby; w testach rundy kończą się eliminacją po 17–48 s. Proponuję zostawić 100 s i ewentualnie 105 s po podłożeniu na A (rotacja obrońców 15 s + rozbrajanie 6 s zamyka się w 35 s bomby tylko przy sprawnej obronie), czas kupowania 12 s zostawić.

## Pieczenie światła (GPU Lightmass) — ocena wstępna (bez zmian)
- Plugin: `D:\UE_5.9\Engine\Plugins\Experimental\GPULightmass` (eksperymentalny, edytorowy). Wymaga `r.AllowStaticLighting=True` i aktorów StaticMesh w poziomie `.umap`, czyli skryptu edytorowego, który zapisze te same dane (`map_layout.json`, `GetBlocks()`).
- Zniszczalne (ISM, ruchome) nie mogą mieć wypieczonego światła. Ryzyka: eksperymentalny plugin, dwa tryby oświetlenia, czas pieczenia mapy 112 x 100 m. NIE zweryfikowane uruchomieniem.
