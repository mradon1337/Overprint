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
