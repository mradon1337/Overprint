# Znaki i punkty orientacyjne (gałąź `znaki`)

Kod: `Source/Overprint/OPDressMarks.h/.cpp`, jedno wywołanie z `OPDress::Build` (po `DressHooks`). Wyłącznik: `-OPNoMarks`.
Wszystko to dekoracja bez kolizji, bez ticka, deterministyczna (stałe hashe). Instancje idą do tego samego systemu chunków co reszta ubrania.

## Co stoi
- **Wieże**: `tower_clock_1200` przy site A (komórka 71,24) i `tower_dome_1200` przy site B (70,65), na dachach domów poza polem chodzenia. Rzucają cień, zawsze widoczne (CCore).
- **Znaki kierunkowe**: emaliowana tarcza `wall_letter_A/B_200` + biała tablica ze strzałką (z klocków, nie z desek), na wysokości 2,5–4,2 m. Tablica jest w 3 rozmiarach (1, 0,8, 0,65) zależnie od miejsca na ścianie. Kierunek liczony z trasy (Dijkstra od site'u po statycznej siatce), sprawdzany w `-OPDressCheck` (iloczyn ze strzałką > 0,55) i porównywany z `Map->FindPath`. Postawiono 12 z 16 miejsc decyzyjnych (patrz „Nie zrobione”).
- **Mosty** `bridge_arch_500/600` nad uliczkami (≥ 5,2 m): 2 sztuki (a_long, magazyn).
- **Baza ataku** (plac-brama): łuk z bramą żelazną, 2 tablice ogłoszeń, banery, lampy, nisze, kratki, fryz-fala, `floor_medallion_400` z obwódką.
- **Garaż obrony** (warsztat): brama żelazna z ościeżnicą, skrzynka elektryczna, kratki wentylacyjne, rury spustowe, regał ścienny z amforami i skrzynkami, lampy, pokrywy kanałów.
- **Rynek**: 4 namioty `market_tent_300` skalowane do istniejących osłon 2x2 (towar to walce na osłonie).
- **Plac**: `statue_pedestal` na dachu kiosku (mapa nie ma wolnej osłony 2x2 na placu), 5 ławek `bench_a` płasko przy ścianach.
- **Uliczki**: lampy `wall_lamp`, fryzy, nisze, skrzynki, rury, kominy `chimney_a` na dachach; co najwyżej jeden akcent na wysokości oczu (0–2,2 m) na 15 m ściany, w rytmie z hasha.

## Zasady (sprawdzane w `-OPDressCheck`, linie `OPMARKS ...`)
- W polach chodzenia nic między 0 a 2,2 m głębiej niż 25 cm od ściany (brak naruszeń).
- Nic nie zasłania ścian `w`, skrzyń `k`, okien, drzwi, dużych medalionów A/B ani istniejących detali ubrania.
- Bez czerwieni, magenty, różu, fioletu. Bez żółtych kwiatków.
- Wynik testu: `OPMARKS check: 245 pieces tested; eye-level 0, floating 0, covers breakable 0, overlaps dressing 0, towers 0, bridges 0 (placed 2), wrong arrows 0 => PASS`.

## Widoczność wież (promienie ECC_Visibility z oczu 1,65 m z komórek uliczek)
- Zegar: widać z 32% komórek; ≥ 50% w 8 obszarach (a_long 98%, site_a 94%, dziedziniec 76%, balkon 82%, ogród 55%, targ 51%, okno 50%, heaven 100%).
- Kopuła: 27%; ≥ 50% w 7 obszarach (b_short 84%, site_b 67%, arkady 63%, rzeźnicza 61%, rynek 56%, studnia 100%, balkon).
- Pomiar z pierwszego przebiegu (potem tylko dołożono dekorację; wieże się nie ruszały).

## Koszt
Pomiar `Scripts/perfmarks.sh v_rynek_w` (A-B, `-OPNoMarks`): draw calls mediana ok. 1475 vs 1325 = **ok. +150** (limit +120 PRZEKROCZONY, ok. +30). GPU: maszyna była mocno obciążona przez inne procesy (mediany 6–10 ms, jeden przebieg 91 ms), więc mediany nie nadają się do porównania; minima 1,68–1,97 ms (z elementami) vs 1,74–1,81 ms (bez), czyli w szumie. Surowe linie: `Saved/Logs/perfmarks_v_rynek_w.txt`.
Co zrobiono dla draw calli: bez cieni wież, lampy CSmall, mniej slotów materiałów w klockach. Dalsze cięcie: namioty (6 szt., wiele sekcji) i wieże (dużo sekcji) to prawdopodobnie największe pozycje; nie rozbito tego pomiarem.
Liczba elementów: ok. 245 sztuk, kilkanaście komponentów ISM (te same chunki co reszta).

## Eksporty w OPDress.cpp
- `#include "OPDressMarks.h"` (cienie wież wyłączone dla kosztu);
- cache `FMarksCache` + blok w `Build` budujący `FOPMarksSink` (Put / Overlaps / SurfaceZ);
- wywołania `OPMarks::RunCheck` i `OPMarks::AppendTourViews`.

## Propozycje (wymagają zmian w mapie, nie dodane)
- Przy ścianach bazy ataku dwie osłony 1x2 `c` na wozy/beczki/worki i stos desek.
- Blok 2x2 `C` na placu pod rzeźbę / fontannę (teraz posąg stoi na dachu kiosku).
- Osłony `c` pod `well_a` / `fountain_round` na rynku.

## Nie zrobione / uwagi
- Brakuje znaków w 4 miejscach: ashort_B, def_S_B, def_W_A, def_W_B (ściany zapchane oknami, brak 4–5 m wolnej ściany).
- Bluszcz z `OPDressNature` przechodzi przez regał w garażu (nature nie zna moich elementów).
- Kierunki istniejących znaków z bazowego ubrania (`PlaceSigns`) nie były weryfikowane.
- `att_mid_B` i `rot_A_to_B`: zgodność z `FindPath` słaba (0,18 / 0,27), ale zgodna z trasą statyczną (0,71 / 0,78) – trasy do site'u mają tam kilka równorzędnych dróg.

## Poprawki 22.12.2026 (po przeglądzie koordynatora)
- Wieże: tynk `PaintCream`, kamień `StoneDark` (kremowy trzon, ciemniejsze narożniki i pasy), zielona kopuła i zegar bez zmian.
- Fryz `frieze_wave_b` wyłączony (`GFriezeOn=false`), bo wyglądał jak pływające kreski.
- Zieleń: `OPDressNature` omija miejsca zajęte przez znaki (hak `OPMarks::Occupied`, jedna linia w OPDressNature.cpp). Bluszcz nie przechodzi już przez regał.
- Baza ataku: `ReliefRun` – okna z otwartymi okiennicami (`window_a/b` + `shutters_open`, z 2,5 m), markizy `awning_a` (≥ 2,95 m), ślepe łuki `arch_300` (Y x0,19), większe banery. Mało miejsc (6 sztuk na trzech ścianach), bo reszta ścian jest zajęta przez istniejące detale bazy.
- Draw calls w v_rynek_w, `Scripts/perfcat.sh` (`-OPMarksSkip=<kategoria>`): pełne 1457; bez wież 1439 (-18), mosty 1452 (-5), spawn 1449 (-8), garaż 1437 (-20, w granicach szumu), znaki 1387 (-70), rynek 1445 (-12), plac 1448 (-9), uliczki 1448 (-9). Największe: znaki (4 sekcje materiału na tarczę × wiele chunków). Po skróceniu: tarcza i płytki w CMid (cull 75 m), jeden kolor farby dla A i B: pełne ok. 1449 vs `-OPNoMarks` 1330 = **+119** (limit +120, szum pomiaru ok. ±10).
- `-OPMapCheck`: wynik pojawia się w logu przy `-OPWatch` (linia `OPCHECK RESULT`), nie przy samym `-OPMapCheck` w menu: PASS (0 misses).
