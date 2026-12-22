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
