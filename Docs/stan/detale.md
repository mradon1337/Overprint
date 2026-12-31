# Detale (gałąź `detale`) – etap 3: sceny ustawiane ręcznie

Losowe kompozycje (etap 2) są WYŁĄCZONE (`kRandomScenes = false` w OPDressDetail.cpp: kompozycje A0, dachy `Roof()`, sznury i kupki `OPDetailLaneAndHeaps`) oraz lista `DroppedDetail` (zwraca `false`). Okna, znaki A/B, skrzynie i rośliny z `scalanie` zostają, chyba że linia tabeli mówi inaczej.

## Jak to działa
Tabela `Source/Overprint/OPDressScenes.inc` (edytowana ręcznie): jedna linia = jeden element: operacja, nazwa, komórka X/Y (ułamki dozwolone), wysokość nad podłogą, obrót, skala, kolor.
- `K` element kitu na ścianie (Face = yaw normalnej ściany na zewnątrz: 0=+X, 90=+Y, 180=−X, −90=−Y; Z = cm nad podłogą komórki przed ścianą), `KF` element kitu na podłodze,
- `N` / `NF` element z kitu przyrody (kwiaty, rośliny, plakat, bluszcz), `RP` lina między dwoma punktami (pranie / światełka; kotwice na końcach), `FB` obwódka z `floor_border_100` wokół punktu,
- `R` usuń elementy bazowe po prefiksie nazwy w promieniu (Sx cm), Z w świecie (Z..Yaw).
- Uwaga „over”: linia może zachodzić na okna/drzwi/okiennice bazy; uwaga „corner”: kupka w narożniku (≤ 60 cm od ściany, ≤ 70 cm wysokości).
Kolejność w `OPDress::Build`: ściany → podłogi → `OPMarks` (znaki, landmarki, namioty) → **`OPDressDetail::Scenes`** → Flush → `OPDressNature` (zieleń, pranie, skrzynki pod oknami; sceny z `N/NF/RP` idą tą drogą).
Zasady głębokości: > 2,6 m do 1,5 m (balkony, markizy, galerie); < 2,6 m do 15 cm na drogach; w narożnikach, gdzie nikt nie chodzi, do 60 cm i 70 cm wysokości.
Test: `-OPDressCheck` liczy też `SceneCheck` (głębokość względem najbliższej zablokowanej komórki) i chroni okna, drzwi, znaki, litery, nisze, balkony i markizy bazy (`HitsProtected`: linia, która by je zasłoniła, jest pomijana i logowana jako `OPSCENE ... SKIPPED`).

## Sceny
1. **Dziedziniec A (`v_dziedz`)**: witryna `shopfront_300` z głęboką markizą `awning_b` i szyldem chleba, dwa balkony z pelargoniami i praniem, drzwi z progiem, doniczki, kinkiet, gzyms na całej długości; ściana z literą A (litera wolna): wysoka bugenwilla przy szwie z zielonym domem, pilastry na obu końcach, kupka w narożniku (beczka + worki), okrągłe okno ze skrzynką; zielony dom: balkon z roślinami, drzwi z daszkiem, lampa; nad głową pranie (4,6 m) i światełka (5,6 m); podłoga: `floor_medallion_400`, obwódka `floor_border`, liście w narożnikach.
2. **Uliczka do rynku (`s2_*`, `Rynek`, `v_rynek_w`)**: lewa ściana z dwoma ślepymi łukami (`arcade2_a`, jedne drzwi z desek, drugi plakat `poster_b`), dwa okna z okiennicami i skrzynkami, dwa kinkiety, gzyms; krótka ściana na wejściu w uliczkę ma to samo w węższej wersji; prawa strona: rośliny na balkonie, drugi balkon dalej, pranie 5 m z przodu i światełka 5,6 m dalej, kierunkowskaz A/B zostaje; bluszcz przy łuku; za łukiem dwa dodatkowe namioty z towarem tylko nad istniejącymi osłonami.
Nowe meshe (Scripts/make_kit_detail.py): `arcade2_a`, `poster_b`, `awning_b`, `laundry_a`, `sail_a`, `trellis_a`, `lamp_span_a`, `dormer_a`, `aerial_a`, `cluster_a/b`.

## Poprawki znalezione przy okazji
- Komin na dachu przy wieży (`v_dziedz`, góra) wisiał ok. 1,5 m nad dachem: `SurfaceZ` to szczyt bryły dachu, a dach jest pochyły. Komin z Marks jest teraz zatopiony (−150 cm, skala Z 1,5), siedzi na dachu.
- Bramy na wschodzie i zachodzie mapy: elementy rytmu ściany (`buttress`, `pilaster`, `flue_`, `skirt_stones`) wystawały w otwór bramy; usuwane przed Marks.
- Brak `/Game/Materials/M_Paint` w tej kopii (log „M_Paint was not available”): skrzynki na kwiaty i część drewna renderują się na czarno. To nie jest błąd detalu, tylko kopii; w głównym repo materiał jest.

## Budżet i testy
`-OPDressCheck` PASS, `SceneCheck` PASS, `-OPMapCheck` PASS, mecz botów 80 s bez błędów. Draw calls (mediana, z vs bez `-OPNoDetail`, po scaleniu `scalanie`): `v_dziedz` 1215 vs 973 (+242), `v_rynek_w` 1696 vs 1443 (+253), czyli ok. 50 ponad budżet +200. Lista `DroppedDetail` przywrócona bez crate_e/f i tarp_a. Do ucięcia w razie potrzeby: obwódka podłogi `FB`, sznury światełek, gzyms.

## Zdjęcia (tylko Saved/Keep)
`Saved/Keep/detale_s1_*`, `detale_s2_*` (sceny 1 i 2), stare `detale_s2_przed_*`/`po_*` dotyczą etapu 2.

# Etap 4 (gałąź `detal3`, 24.12.2026): poprawność tego, co wisi na ścianach

## Rejestr ścian (`OPWall.h/.cpp`)
Każdy element na ścianie zgłasza się do jednego rejestru z priorytetem (znaki, malowidła, drzwi, okna, balkony, dopiero potem markizy, lampy, chorągwie, szyldy, tablice, rośliny, rury, pilastry). `Fault()` mówi, dlaczego element nie może tu zostać; wtedy jest przesuwany wzdłuż ściany (do 2,6 m), a gdy to nie pomaga, usuwany. Usunięcie jest dobrą poprawką.
Kolejność w `OPDress::Build`: ściany → podłogi → Marks → sceny → `ResolveWalls` (kamienie narożne i pilastry szwów jako stałe → priorytety → gzymsy `Courses` → lamperie `PlaceDados` → cokoły) → bruk → Flush → przyroda i lampiony (też przez rejestr).

Co jest sprawdzane: nakładanie, zasłonięty znak (4,5 m przed nim), cięcie przez narożnik lub gzyms, wystawanie ponad ścianę, element w świetle łuku, balkon bez drzwi, noren bez drzwi (noren staje na środku swoich drzwi), markiza nad niczym, rura lub pilaster kończące się w pół ściany, pnącze, które nie zaczyna się przy ziemi, dwa szyldy, dwie lampy, dwie rury lub dwie nisze obok siebie.

## Zasady, które warto pamiętać
- Tynk ma 3 cm grubości. Element cieńszy niż 3 cm, postawiony na linii ściany, jest zakopany: stąd były okna bez szyb, strzałki i tabliczki widoczne jako kropki. Okna i okiennice: +4 cm i skala Y 0,6 / 0,7. `plaque_a` i `poster_b` ze scen są pomijane.
- Element pominięty dopiero w `Flush` dalej tnie lamperię i gzyms (tak powstawały dziury w pasach). Usuwać tylko przed `ResolveWalls` albo w nim.
- Gzyms biegnie od przeszkody do przeszkody; wolny kawałek krótszy niż 2,6 m znika. Lamperia ma co najmniej 1,2 m.
- Łaty cegły i odpryski tynku są w materiale, nie w elementach.

## Runda po scaleniu (24.12.2026)
- Łuki stoją na środku prawdziwego otworu (`DressArch`): slot leży na środku pola, więc przy parzystej szerokości jeden filar stał 0,5 m w przejściu. Gdzie któryś filar nie ma muru (wejście na site A i trzy inne miejsca), łuku nie ma.
- Kamienie narożne jednego rogu układa raz `StackQuoins`, od dołu do góry, bez drugiego rzędu w środku pierwszego.
- Gzyms między piętrami znika, gdy ma poniżej 2,6 m, kończy się przy czymś wiszącym (łódź, sieć, szyld, tablica) albo ma poniżej 4 m i kończy się przy znaku lub malowidle.
- Znaki ze strzałką szukają najpierw ściany widocznej ze swojego skrzyżowania; znak niewidoczny i dalszy niż 15 m jest pomijany. Medaliony odsuwają się od kamieni narożnych.
- Pnącza omijają pilastry i kamienie narożne.
- Jasne płótno robi się w nocnym świetle różowe, więc pranie i proporczyki dostają tylko bursztyn, morski, zielony i niebieski (`FOPKitScatter::Flush`).

## Runda do 0.7.1, w nowym wyglądzie (24.12.2026)
- Szum w szybach (co drugi piksel z innego pokoju): `M_Kit_S6` wybierał pokój przez `floor(pozycja / 40 + 0.5)`, a okna stoją na siatce 20 cm, czyli dokładnie na granicy. Przesunięcie 0,6825. Ogólnie: w materiale nie zaokrąglać pozycji na granicy siatki mapy.
- Pasy na markizach i namiotach (`M_Kit_S5`) mają krawędź szeroką na piksel, a pasy cieńsze niż piksel zlewają się w jeden kolor; wcześniej migotały pod ostrym kątem.
- `Unfight()` (OPDress.cpp, tuż przed `Flush`) rozsuwa o milimetry elementy leżące w tej samej płaszczyźnie. Kontrola: `-OPSurfCheck` (OPSurfCheck.cpp) liczy wspólne płaszczyzny skierowanych w tę samą stronę trójkątów i kończy grę.
- `DropCrossedRoofs()`: dach, którego okap wystaje ze szczytu sąsiedniego domu, znika; w logu `OPDRESS roof dropped at ...`.
- Skrzynki na kwiaty stoją na parapecie; kamienie narożne piętra (`_up`) zaczynają się nad gzymsem; szczyty dachów są równe; łuki dochodzą do ścian; litera A na bruku ma prosty wierzchołek.
- Po przebudowie siatek kitu trzeba uruchomić `Scripts/make_contact_access.py` (cień kontaktowy czyta siatki z CPU).

## Przełączniki
`-OPWallCheck` (ma być 0 błędów), `-OPWallDump` (lista elementów), `-OPNoWallFix` (stan bez poprawek), `"-LogCmds=LogTemp Verbose"` (powód każdego przesunięcia i usunięcia), `-OPViews=a,b` z `-OPTour` (wybrane ujęcia). Sprawdzeń nie łączyć z obchodem: gra kończy się przed zdjęciami.
Automat nie wystarcza: część błędów (szyby, dziury w pasach, kropki, pnącza znikąd) było widać tylko na zdjęciach w pełnej rozdzielczości.

## Zostaje (poza tą gałęzią)
- Łaty cegły w materiale wypadają też pod gzymsem i przy oknach; kwadratowe plamy zielonego światła na ścianach przy site A (objętość światła, `Wk_styl`).

# Etap 5 (gałąź `mapa_detale`, 31.12.2026): detale większej mapy

## Zasady w kodzie (`OPDress::ResolveWalls`: rejestr → `ColourSeams` → `Courses` → pasy → cokoły → `RampFeet` → `TidyHung`)
- `ColourSeams`: zmiana koloru tynku na środku ściany dostaje pilaster. Zostało 5 miejsc bez pilastra (brak miejsca).
- `RampFeet`: stopa ściany przy rampie biegnie ciągle, bez schodków z kamieni cokołu.
- `TidyHung`: usuwa wiosło krzyżujące pilaster i drugie drzwi w tym samym otworze, przedłuża murek oporowy wzdłuż całego stopnia. Krawężniki stopni mają kamienie narożne (bez kolizji).
- Podłogi z desek (Kantor, szewc): wąskie deski. Medaliony A/B najdalej 22 m od swojego site'u.
- Lampiony: dwa wiszące w tym samym miejscu (do 3 cm) to jeden; końce sznurów są przy czymś zaczepione, świece tylko przy ścianie.
- Kapliczka `wa_shrine` zastąpiona niszą: zapisana w edytorze zmiana takiej kapliczki może się nie odnaleźć (inny EditId).
- `Unfight`: odsunięcia dobrane tak, żeby nie robić nowych par z osłonami (drzwi z desek 2,6, przy 3,0 pojawiały się pary po 0,8 m²).
- `OPSurfCheck.cpp`: poszerzony tylko obszar (cała mapa 134 x 119 m), progi bez zmian.

## Wyniki (31.12.2026)
| Kontrola | Wynik |
| --- | --- |
| MapCheck | dobrze, 0 z 19523 kroków zablokowanych |
| WallCheck | dobrze, 0 błędów, 6789 elementów |
| DressCheck | NIE przechodzi: 3 ściśnięte namioty (1550, 750/850/950), 5 szwów koloru bez pilastra; reszta 0 |
| SurfCheck | NIE przechodzi: 15 wspólnych płaszczyzn (było 68 na mniejszym obszarze), największa 0,09 m² |
| Edytor (`-OPEditTest`) | dobrze |
| Wywołania rysowania | 58 tych samych kamer: średnio 788,8 (25.12, `Wk_mapa` r4) → 775,7 |

## Otwarte
- Łaty cegły są w materiale tynku, więc przecinają je pilastry, chorągwie, znaki i okna.
- 15 par z SurfCheck: 7 drzwi/okiennic za osłonami, 3 dachy na ok. 5 m, 5 drobnych.
- Końce niektórych sznurów bez widocznego haka; pilaster na okrągłym oknie (tar2) i na małym oknie (sch3); chorągiew przed okrągłym oknem (szewc).
- Słabe prostokątne plamy w pasie wilgoci, pomarańczowe drobinki przy dolnych rogach, szara kreska pod łukiem przy B short.
- Czas GPU i FPS niezmierzone.
