# Stan: duza mapa (etap 1) — 22.12.2026

**Stan kodu: kompiluje sie (commit 847fb35 + merge galezi `probna`). Etap 1 NIE jest zaczety w kodzie — jest tylko plan.**
Po merge z `probna` (HEAD e5e721e) nie budowalem ani nie uruchamialem gry; trzeba zbudowac edytor i standalone przed dalsza praca.
Moj OPEnv.cpp zostal zachowany (Glyph/skyline nadal w pliku).

## Co jest zrobione (poprzednie zadanie, wyglad)
Swiatlo, niebo, M_Paint/M_Sky, fasady, litery A/B, skyline, `-OPTour`, `-OPPerf`. Szczegoly w raporcie z 22.12 i w commicie 847fb35.

## Plan etapu 1 (do zrobienia)
Zrodlo prawdy dla ukladu: **Scripts/map_layout.py** (budowniczy w Pythonie) -> generuje `Source/Overprint/OPMapLayout.inc`
(siatka znakow terenu, siatka wysokosci co 10 cm, lista ramp, lista zniszczalnych, nazwane punkty/chokes, strefy z nazwami do HUD)
oraz `Saved/Shots/plan.png` (widok z gory z podpisami). Python liczy tez BFS-owe czasy do szybkiej iteracji, bez budowania C++.
Ten sam plik danych ma pozniej pisac edytorowy skrypt do `.umap` (wymaganie (a) koordynatora).

Rozmiar: Cell = 100 cm, GW = 112, GH = 100 (ok. 11200 komorek). Stale w jednym miejscu (OPMap.h), usunac literaly 60/48/30/24/3000/2400/240/192 z OPEnv.cpp (tekstura AO, skyline, litery na scianie x=2400, kamera wycieczki).
Orientacja jak dotad: atak na zachodzie (maly x), obrona na wschodzie, A na polnocy (maly y), B na poludniu.

Szkic (komorki, x 0..111, y 0..99), jeszcze niesprawdzony czasami:
- Spawn ataku: x 2..16, y 38..62. Spawn obrony: x 96..109, y 38..62.
- Z dziedzinca ataku trzy wyjscia: polnoc -> lobby A -> A main (dlugi korytarz y 14..20, x 24..60, jedyna dluga linia ok. 40 m);
  srodek -> mid (obnizony, dwa wyjscia: ku A i ku B, tez jedna dluga linia); poludnie -> lobby B -> B main.
- Dodatkowo: A short/link (waskie, schody z mida), drugie waskie wejscie na B, laczniki za witrynami (strona obrony).
- Witryny ok. 20 x 18 m: A x 64..84, y 12..30 (podwyzszona platforma "heaven" ok. 2,4 m ze schodami), B lustrzanie, wejscie na B rampa, obnizony dziedziniec.
- Cele czasowe (5 m/s): atak->choke 9-12 s (45-60 m), atak->wejscie na witryne 14-17 s (70-85 m), obrona->witryna 5-7 s (25-35 m),
  rotacja A<->B przez obrone 13-17 s, przez mid 10-13 s. Jesli nie wychodzi — zmienic rozmiar.
- Zniszczalne 25-35 szt. (skroty, zabite deskami okna, cienkie sciany przy chokach, skrzynie/barykady na witrynach), nic nie otwiera LOS spawn-spawn.
- Duze elementy z kolizja (fontanna, drzewo na dziedzincu) jako prawdziwe przeszkody w siatce; miejsce na balkony i luki nad uliczkami (tylko dekoracja >2,3 m).

## Wysokosci (decyzje)
- Jedna poziom chodny na komorke, 0..300 cm. Wysokosc komorki w siatce (jednostka 10 cm). Rampy: lista (prostokat, kierunek, h0, h1), kolizja jako obrocony box; schody = sasiednie komorki co 20 cm.
- A*: krok miedzy komorkami dozwolony przy |dh| <= 32 cm; zejscie w dol 32..180 cm dozwolone jednokierunkowo z kara; w gore nigdy. Wysokosc Z w sciezce bota = wysokosc komorki.
- Sciany: od najnizszej podlogi do (najwyzsza sasiednia podloga + 400). Kolizja podlogi: scalone prostokaty o rownej wysokosci (ukryte), widoczna podloga tak samo + material per strefa.
- Zniszczalne: wysokosc bazowa = wysokosc komorki; AOPBreakable bez zmian poza z.
- Interfejs AOPMap uzywany przez reszte gry jest maly (GetSpawn, IsInBuyZone, GetBombsite(Center), FindPath, IsWalkable, GetRandomWalkable, GetBreakables, ResetBreakables) — zachowac sygnatury; GetSpawn/GetRandomWalkable maja zwracac Z = wysokosc podlogi.

## A* i wydajnosc (plan)
Obecny FindPath alokuje tablice GW*GH na kazde zapytanie i ma liniowe string pulling po 25 cm; przy 11200 komorek x 10 botow to za duzo.
Zamiana: bufory wielokrotnego uzytku (stamp zamiast Init), kopiec z TArray::Heap, limit rozwinietych wezlow, log czasu zapytania,
kolejka zapytan botow rozlozona na klatki (max 1-2 szukania/klatke).

## Walidator (plan, flaga -OPMapCheck + automatycznie w buildach dev)
Osiagalnosc spawnow -> obie witryny; czasy = dlugosc A*/5 m/s; szerokosc chokow; najdluzsze linie widzenia; ekspozycja spawnow (brak LOS spawn->choke i spawn->spawn);
test sweep kapsuly dla kazdej komorki, ktora A* uznaje za chodna.

## Bot stojacy 30 s przy zniszczalnej scianie — hipoteza (NIEZBADANA)
Nie zdazylem zbadac. Podejrzenia do sprawdzenia w tej kolejnosci:
1. `CellWalkable` traktuje 'w'/'k' jako przechodnie, gdy `BreakOpen != 0`; `BreakOpen` liczy `AOPBreakable::IsColumnOpen` (kapsula R=35, tylko pasmo wysokosci 45..180 cm), a prawdziwa kolizja `Mesh` ISM bloczkow ma pelna wysokosc i blokuje Pawn dla kazdego pozostalego bloczku (np. dolne bloczki <45 cm) -> A* mowi "przejscie", ruch stoi na dolnych bloczkach.
2. `OnBreakableChanged` odswieza tylko po zmianie; `RegisterBreakable` na kliencie/hoscie moze zdarzyc sie przed `OnRep_Removed`.
3. Kolizje skrzynek 'c'/'C' sa scalane w prostokaty, a A* uzywa komorek 1 m z promieniem 35 w LineClear — rozne okna tolerancji.
Naprawa: jedna definicja "chodnej komorki" = sweep kapsuly (walidator), a w bocie wykrywanie zaciecia (brak postepu > 1.5 s -> przeplanowanie/strzal w sciane) z logiem.

## Pieczenie swiatla (GPU Lightmass) — ocena wstepna (z dysku, bez wdrazania)
- Plugin istnieje: `D:\UE_5.9\Engine\Plugins\Experimental\GPULightmass` (eksperymentalny, edytorowy).
- Wymaga `r.AllowStaticLighting=True` w projekcie (u nas False) oraz zmiany mobilnosci swiatel (Static/Stationary) i meshy na Static z lightmapami (UV2/rozdzielczosc lightmapy);
  sciany/podlogi/dekoracje musza byc aktorami StaticMesh w poziomie `.umap`, nie komponentami budowanymi w BeginPlay — czyli wymaga skryptu edytorowego zapisujacego te same dane do mapy.
- Forward shading + statyczne oswietlenie: wspierane (lightmapy dzialaja w forward), ale MSAA 4x i ISM: instancje ISM maja swoje lightmapy per-instancja (ograniczona jakosc), lepsze sa osobne StaticMeshActory dla duzych brył.
- Zniszczalne (AOPBreakable, ISM Movable, zmienne w czasie gry) NIE moga miec wypieczonego swiatla — zostaja dynamiczne (ruchome) i potrzebuja dobrego ambientu (nasz emissive w M_Paint) oraz ewentualnie wolumenow Indirect Lighting Cache; po zniszczeniu odslonieta geometria za sciana nie ma wypieczonego cienia.
- Nasz sposob ambientu w materiale (emissive polkula) trzeba wylaczyc dla powierzchni z lightmapa, zeby nie liczyc dwa razy.
- Wniosek: wykonalne dla statycznej geometrii; ryzyka: (1) eksperymentalny plugin, (2) dwa tryby oswietlenia (baked vs dynamic) w jednym projekcie wymagaja przeniesienia ustawien renderera, (3) czas pieczenia i rozmiar lightmap (mapa 110x100 m). NIE zweryfikowane uruchomieniem.

## Kolejne kroki (komendy)
1. `cd D:/Overprint/Saved/Wk_mapa; "/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" OverprintEditor Win64 Development "D:/Overprint/Saved/Wk_mapa/Overprint.uproject" -WaitMutex` (sprawdzic merge z `probna`), potem tez target `Overprint`.
2. Napisac Scripts/map_layout.py (+ plan.png), wygenerowac OPMapLayout.inc, przepisac AOPMap (stale, wysokosci, A*), OPEnv (stale, bez fasad w etapie 1), OPBotController (wysokosci, detekcja zaciecia).
3. Walidator `-OPMapCheck`, potem mecz 5 rund botow: `bash Scripts/watch.sh 600 5 -OPWatch` i log zaciec.
4. Tour: `UnrealEditor.exe Overprint.uproject -game -RenderOffscreen -windowed -ResX=1600 -ResY=900 -unattended -nosplash -nosound -OPTour` (czeka na kompilacje shaderow; pierwsza kompilacja po zmianie materialu trwa kilka minut).
