# Zestaw modeli otoczenia (gaÅ‚Ä…Åº `modele`)

Wszystko generowane skryptem, Å¼adnych gotowych paczek. PeÅ‚na tabela elementÃ³w (rozmiar, trÃ³jkÄ…ty LOD0/1/2, kolizja, tagi): `Docs/stan/modele_tabela.md`.

## Jak odtworzyÄ‡
- `bash Scripts/kit.sh` â€“ materiaÅ‚y + wszystkie siatki (ok. 4 min, edytor bez okna). `kit.sh materials` / `kit.sh meshes`.
- `KIT_ONLY=nazwa,nazwa bash Scripts/kit.sh meshes` â€“ tylko wybrane elementy (bez przepisywania tabel).
- Biblioteka: `Scripts/kit_lib.py` (Mesh: loft, sweep, revolve, box z fazÄ…; kolory wierzchoÅ‚kÃ³w R=1-zuÅ¼ycie krawÄ™dzi, G=AO/brud, B=wariant).
- Elementy: `Scripts/make_kit.py` (`@piece`), materiaÅ‚y: `Scripts/make_kit_materials.py` (master `M_Kit`, instancje `MI_Kit_*`).
- Pokaz: `bash Scripts/kitrun.sh 240 1920 1080 -OPKitShow` (zrzuty `Saved/Shots/kit_*`), 4K: rozdzielczoÅ›Ä‡ 3840 2160.
- Koszt: `bash Scripts/kitperf.sh 3` (warianty -OPKitBare / -OPKitEmpty / peÅ‚ny, wynik `Saved/kit_perf.txt`).

## C++
`OPKit.h/.cpp` â€“ tabela nazwa â†’ siatka, sloty materiaÅ‚Ã³w, kolizja, tagi; `FOPKitPlacer` (jeden ISMC na element, tint w custom data). Wiersze z `OPKitTable_arch.inc` i `OPKitTable_props.inc`; inne grupy (np. natura) dodajÄ… siÄ™ przez `FOPKit::Register` albo wÅ‚asny `.inc`. `OPKitShow.cpp` â€“ scena pokazowa (`-OPKitShow`, tylko nie-shipping).

## Ryzyka przy scalaniu
- `OPEnv.cpp`: jeden hak `-OPKitShow` w `Prepare()` (+ include).
- `Overprint.uproject`: wtyczka GeometryScripting.
- `DefaultGame.ini`: `/Game/Kit` w DirectoriesToAlwaysCook.
- `M_Kit` ma wÅ‚asne Å›wiatÅ‚o otoczenia w `add_ambient_kit()` (emisyjne, jak M_Paint) â€“ po scaleniu podmieniÄ‡ na wspÃ³lnÄ… funkcjÄ™ agenta od Å›wiatÅ‚a.

## Do poprawy
Zob. raport: najsÅ‚absze elementy to stall_market/cart_hand (za duÅ¼o trÃ³jkÄ…tÃ³w, pÅ‚askie ksztaÅ‚ty), skrzynie crate_* (ciÄ™Å¼kie, maÅ‚o charakteru), fontanna (woda bez Å¼ycia, brak ruchu); planks_stack w scenie A lewituje (pozycja w OPKitShow).

## Druga runda (22.12.2026)
- Poprawione: drzwi/brama z w³asnym liœciem 11-13 cm od œciany (zakrywaj¹ cokó³ 8 cm), nogi kwoinów dolne 64 cm wystaj¹ 10 cm, zêby gzymsu cornice_b ci¹g³e na ca³e 100 cm, dachówki losowe z kilkoma jaœniejszymi/ciemniejszymi i mchem przy okapie (kolor wierzcho³ków A = brak mchu), skrzynie a/b/c/d <= 1,1k tri z dok³adnie tym samym obrysem kolizji, balkon 2,2k, stragan 2,65k, wózek 3,6k, woda fontanny jasna z pierœcieniami fal.
- Nowe elementy (nazwy w modele_tabela.md): kerb_stone_100, step_edge_100, doorstep_120, drain_cover_100, canal_cover_100, floor_medallion_400, floor_border_100, bollard_a, well_a, statue_pedestal, market_tent_300, sign_bread/fish/key/scissors, wall_letter_A_200/B_200, wall_niche_a, vent_grille_a, electric_box_a, frieze_tile_a/wave_b/check_c, shopfront_300, bridge_arch_300/400/500/600, tower_clock_1200, tower_dome_1200, crate_d. Kod: Scripts/make_kit_more.py (wykonywany w przestrzeni nazw make_kit.py).
- Materia³y dla niszczalnych œcian 25 cm: MI_Kit_WallBrick (ceg³a 25x12,5) i MI_Kit_WallPlank (deski 12,5, gwoŸdzie co 25 cm), dzia³aj¹ na szeœcianach jak MI_Kit_Plaster* (Cube=1).
- Scena pokazowa C (galeria) w OPKitShow, ujêcia C_* (1 m, 5 m, 20 m).
- Œwiat³o: zostaje punkt wymiany add_ambient_kit(); mat_light.py wymaga assetów /Game/Light i podsystemu z ga³êzi swiatlo, nie ma go tu.
