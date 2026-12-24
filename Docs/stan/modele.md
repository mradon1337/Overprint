# Zestaw modeli otoczenia (gałąź `modele`)

Wszystko generowane skryptem, żadnych gotowych paczek. Pełna tabela elementów (rozmiar, trójkąty LOD0/1/2, kolizja, tagi): `Docs/stan/modele_tabela.md`.

## Jak odtworzyć
- `bash Scripts/kit.sh` – materiały + wszystkie siatki (ok. 4 min, edytor bez okna). `kit.sh materials` / `kit.sh meshes`.
- `KIT_ONLY=nazwa,nazwa bash Scripts/kit.sh meshes` – tylko wybrane elementy (bez przepisywania tabel).
- Biblioteka: `Scripts/kit_lib.py` (Mesh: loft, sweep, revolve, box z fazą; kolory wierzchołków R=1-zużycie krawędzi, G=AO/brud, B=wariant).
- Elementy: `Scripts/make_kit.py` (`@piece`), materiały: `Scripts/make_kit_materials.py` (master `M_Kit`, instancje `MI_Kit_*`).
- Pokaz: `bash Scripts/kitrun.sh 240 1920 1080 -OPKitShow` (zrzuty `Saved/Shots/kit_*`), 4K: rozdzielczość 3840 2160.
- Koszt: `bash Scripts/kitperf.sh 3` (warianty -OPKitBare / -OPKitEmpty / pełny, wynik `Saved/kit_perf.txt`).

## C++
`OPKit.h/.cpp` – tabela nazwa → siatka, sloty materiałów, kolizja, tagi; `FOPKitPlacer` (jeden ISMC na element, tint w custom data). Wiersze z `OPKitTable_arch.inc` i `OPKitTable_props.inc`; inne grupy (np. natura) dodają się przez `FOPKit::Register` albo własny `.inc`. `OPKitShow.cpp` – scena pokazowa (`-OPKitShow`, tylko nie-shipping).

## Ryzyka przy scalaniu
- `OPEnv.cpp`: jeden hak `-OPKitShow` w `Prepare()` (+ include).
- `Overprint.uproject`: wtyczka GeometryScripting.
- `DefaultGame.ini`: `/Game/Kit` w DirectoriesToAlwaysCook.
- `M_Kit` ma własne światło otoczenia w `add_ambient_kit()` (emisyjne, jak M_Paint) – po scaleniu podmienić na wspólną funkcję agenta od światła.

## Do poprawy
Zob. raport: najsłabsze elementy to stall_market/cart_hand (za dużo trójkątów, płaskie kształty), skrzynie crate_* (ciężkie, mało charakteru), fontanna (woda bez życia, brak ruchu); planks_stack w scenie A lewituje (pozycja w OPKitShow).

## Druga runda (22.12.2026)
- Poprawione: drzwi/brama z w�asnym li�ciem 11-13 cm od �ciany (zakrywaj� cok� 8 cm), nogi kwoin�w dolne 64 cm wystaj� 10 cm, z�by gzymsu cornice_b ci�g�e na ca�e 100 cm, dach�wki losowe z kilkoma ja�niejszymi/ciemniejszymi i mchem przy okapie (kolor wierzcho�k�w A = brak mchu), skrzynie a/b/c/d <= 1,1k tri z dok�adnie tym samym obrysem kolizji, balkon 2,2k, stragan 2,65k, w�zek 3,6k, woda fontanny jasna z pier�cieniami fal.
- Nowe elementy (nazwy w modele_tabela.md): kerb_stone_100, step_edge_100, doorstep_120, drain_cover_100, canal_cover_100, floor_medallion_400, floor_border_100, bollard_a, well_a, statue_pedestal, market_tent_300, sign_bread/fish/key/scissors, wall_letter_A_200/B_200, wall_niche_a, vent_grille_a, electric_box_a, frieze_tile_a/wave_b/check_c, shopfront_300, bridge_arch_300/400/500/600, tower_clock_1200, tower_dome_1200, crate_d. Kod: Scripts/make_kit_more.py (wykonywany w przestrzeni nazw make_kit.py).
- Materia�y dla niszczalnych �cian 25 cm: MI_Kit_WallBrick (ceg�a 25x12,5) i MI_Kit_WallPlank (deski 12,5, gwo�dzie co 25 cm), dzia�aj� na sze�cianach jak MI_Kit_Plaster* (Cube=1).
- Scena pokazowa C (galeria) w OPKitShow, uj�cia C_* (1 m, 5 m, 20 m).
- �wiat�o: zostaje punkt wymiany add_ambient_kit(); mat_light.py wymaga asset�w /Game/Light i podsystemu z ga��zi swiatlo, nie ma go tu.

## Osłony i zniszczalne ściany (gałąź `detal_oslony`, 23.12.2026)
- 12 modeli `cv_*`: skrzynia lampionnika, skrzynia herbaciana, kosze, skrzynki z rybami, bele sukna, wózek pod płótnem, skrzynia woźniców (1 m);
  stojak z lampionami, kredens kupca (2 m); wielki bęben i platforma festiwalowa (site A), skrzynia z kotwicą (site B), po 1x2x2 m.
  Zwykłe skrzynie zostają na ok. 1/3 pól. Kolizja, siatka i boty bez zmian; każdy model wypełnia swoją bryłę (płaski wierzch, pełny rdzeń).
- Wybór modelu na polu: `Source/Overprint/OPCover.cpp` (strefy po nazwie obszaru + tabela `Spots` z punktami orientacyjnymi). `-OPNoCover` przywraca stare skrzynie (zdjęcia „przed”, porównania).
- Siatki: `Scripts/make_cover_kit.py` (tabela `OPKitTable_cover.inc`), materiały: `Scripts/make_cover_materials.py`
  (instancje `MI_Kit_Cv*` na istniejących masterach, w tym jaśniejsze kopie drewna i żelaza, oraz `M_Breakable`). Po zmianie: `bash Scripts/kitrun_py.sh <skrypt>`; nie ma ich w `kit.sh`.
- Zniszczalne ściany i skrzynie: jeden wzór (ciemna rama, dwie żelazne obręcze, medalion festiwalowy), trzy kolory (morski z falami, rdzawy z lampionem,
  indygo ze słońcem). Medalion na wysokości oczu (ok. 1,5 m), pod nim szablonowy szlaczek na ok. 1 m. Wzór liczony w materiale od środka i rozmiaru ściany (MID w `AOPBreakable::BeginPlay`), więc dziury go nie przesuwają; odsłonięte boki pokazują surowe drewno.
- Zdjęcia kontrolne: `-OPCoverShot` (`OPCoverShot.cpp`, tylko poza Shipping): każdy model z bliska i ściany całe / rozbite do `Saved/Shots/cv_*`, `br_*`.

## Poprawki modeli po v0.7.0 (gałąź `bledy`, 23.12.2026)
- `stall_market`: jedna całość (grubsze słupki, zamknięta lada 96 cm, wspólny blat). Daszek i słupki wyżej niż kolizja 100 cm, jak dotąd.
- Beczki: obręcze przylegają do klepek (te same segmenty co korpus).
- `floor_border_100`: 4 romby na metr, łączą się na stykach.
- `cv_cart`: płótno ochrowe z zaokrąglonym wierzchem. `cv_drum`: jedna deska podstawy z okrągłym wycięciem (było wcięcie i blada łata), ciemne obręcze. `cv_rack`: lampiony z żebrami, jasny papier, słaby blask (`CvPaper`).
- Zostaje: czerwony płaski krążek na końcu podstawy bębna i plamiste okucia z bliska; wierzch bel w `cv_bales` wygląda jak falista pokrywa.
