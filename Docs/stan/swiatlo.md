# Swiatlo (22.12.2026) — gałąź `swiatlo`, kopia `Saved/Wk_swiatlo`

## Wniosek
Rekomendacja: **wariant A (własny wolumen irradiancji)**. GPU Lightmass (B) działa headless, ale wymaga zmiany całego projektu
(RayTracing, AllowStaticLighting, skin cache), nie obejmuje zniszczalnych ani postaci i wymaga mapy jako `.umap` ze statycznymi aktorami.

## 1. Dlaczego SkyLight był czarny (naprawione)
`SkyDistanceThreshold` domyślnie 150000 cm. Kopuła nieba jest 600 m (60000 cm) od światła, więc przechwytywanie traktowało ją jako geometrię,
a nie niebo → czarny cubemap. Poprawka: `Sky->SkyDistanceThreshold = 20000` (`-OPSkyOldThreshold` przywraca stare). Zrzuty: `Saved/Cmp/S_g0_2.png` (czarny),
`S_g0cube_2.png` (cubemap silnika działał), `S_g0fix_2.png` (po poprawce). Sam SkyLight daje płaską, jasną poświatę bez okluzji (cienie giną), więc
nie wystarcza; w wariancie A jest wyłączony (nie tworzony; `-OPSkyOn` / `-OPSky=cube|boost` do testów).

## 2. Wariant A, wersja 2 (22.12.2026, duża mapa) — jak działa
`OPLight.h/.cpp` (`UOPLightSubsystem`, podsystem świata, nie na dedykowanym serwerze).
- Scena: voxele 25 cm z wysokościami z `AOPMap` (podłoga `FloorZ` na komórkę, ściany do `FloorZ` najwyższego otwartego sąsiada + `BuildingHeightM`, skrzynie, zniszczalne 4 m / 1 m). 448x400x40 voxeli, 6,8 MB.
- Sondy co 50 cm w X/Y, **8 warstw po 50 cm, które podążają za podłogą kolumny** (warstwa 0 = podłoga). SH L1 na kanał koloru w 3 teksturach RGBA16F + tekstura wysokości podłogi `F` (X x Y x 1).
  224 x 200 x 8 = 358 400 sond, z tego 133 912 z wolną przestrzenią (reszta w litych murach jest dopełniana sąsiadami). GPU: 8,54 MB (3 x 2,73 + 0,36). CPU: dane float 17 MB (do lokalnych re-bake'ów) + voxele 6,8 MB.
- Ton: niebo wyraźnie niebieskie (zenit 0,30/0,46/0,90) tworzy cień; odbicie od oświetlonych powierzchni ma ciepły kolor, ale: albedo użyte do odbić jest odbarwione (nasycenie 0,45) i obcięte do 0,55, światło słońca przekazane dalej x0,5, 2 odbicia + wypełnienie końca ścieżki 0,30, wzmocnienie 1,2. Parametry: `FOPLightParams` w `OPLight.h`, do testów `-OPLSunBounce= -OPLSat= -OPLAlbMax= -OPLEndFill= -OPLRays= -OPLBounces= -OPLightGain= -OPLightMin=`.
- Bake: wątek roboczy (`Async`), 96 promieni, 2 odbicia: 2,2 s na cichym komputerze (7–8 s, gdy jednocześnie kompilują się shadery / inni agenci obciążają CPU). Ekran ładowania (`OPLoading`) czeka na `OPLightBusy()`. Cache `Saved/OPLight/light_<hash>.bin` (hash voxeli, wysokości, albedo i parametrów, więc zmiana układu mapy unieważnia plik; wczytanie ok. 0,1–0,4 s). Paczka liczy przy pierwszym starcie i potem czyta plik. Plik dostarczany z grą nie został zrobiony (wystarczy 2 s w tle).
- Wysyłka na GPU: po bake'u jedna tekstura na klatkę (4 klatki, ok. 0,5 ms każda), dane podmieniane w trwałych assetach.
- Re-bake po zniszczeniu: sondy w promieniu 6 m, wątek roboczy, na GPU tylko ten prostokąt (`RHICmdList.UpdateTexture3D`), wątek gry: kopiowanie ok. 40 KB na teksturę.
- **Materiały nie wymagają bindowania**: `Scripts/mat_light.py` (patrz niżej). Tekstury to assety `/Game/Light/T_LightVol{R,G,B,F}` (zastępcze 1x1x1 powstają ze skryptu; w edytorze trzeba wołać `UTexture::UpdateResourceWithParams` bez ponownego cache źródła, inaczej wraca pusta zastępcza), liczby (początek, rozmiar, flaga gotowości, wzmocnienie, minimum, tryb debug) w `/Game/Light/MPC_OPLight`.
- Poza wolumenem i przed bake'iem funkcja daje starą półkulę; minimum światła (chłodne 0,045) → brak zgniecionej czerni.

### Funkcja dla wszystkich materiałów (`Scripts/mat_light.py`)
```python
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # w skrypcie z Scripts/
import mat_light
mat_light.ensure_assets()                                   # raz na uruchomienie (tworzy /Game/Light/*)
amb = mat_light.lit_color(mat, base_expr, normal_expr, wpos_expr, base_out="", x=-1400, y=1500)   # = Base * E, dodaj do EMISSIVE
E   = mat_light.irradiance(mat, wpos_expr, normal_expr, x, y)                                     # sama irradiancja/pi, float3
```
`wpos_expr` = WorldPosition, `normal_expr` = VertexNormalWS albo PixelNormalWS. Nic więcej: ani wywołania w C++, ani parametrów MID. M_Kit, M_Leaf, M_Cloth, M_Far: dopisać to wywołanie i ewentualnie `max(E, ...)` jako minimum dla postaci.
Widoki diagnostyczne: `-OPLightDbg=1` (współrzędne wolumenu), `2` (a0 x4), `3` (normalna), `4` (waga półkuli). `-OPHemi` = stara półkula (M_PaintHemi + flaga gotowości 0).

### Postacie i broń
M_Suit i M_Prop czytają wolumen w pozycji piksela (płynnie przy przejściu słońce → cień). Minimum ambientu postaci 0,16–0,21 (chłodne), do tego `Lift` i rim; broń w ręku: `Base * max(E, 0.2) * 1.2 + Base * Lift`. Czarna sylweta pistoletu w cieniu: naprawiona (zrzut w `Saved/Cmp/w_sheet.png`).

### Efekty obrazu (ustawienie `PostFx`, menu Grafika)
0 niskie: czysty obraz; 1 średnie: bloom 0,22, krzywa filmowa, ciepłe światła/chłodne cienie, winieta; 2 wysokie: + cienie chmur (funkcja światła, ściemnienie max 16%) i promienie słońca (BloomScale 0,035). Presety: niskie 0, średnie 1, wysokie i ultra 2. `-OPLook=N` nadpisuje. AO ekranowe usunięte (w forward nic nie dawało); kontakt z podłożem z wolumenu (50 cm) i statycznych map AO w materiałach. Mgła rzadsza (gęstość 0,0025, max 0,5).

## 3. Wariant B — GPU Lightmass
Próba: `Scripts/gplm_test.py` (edytor offscreen, mały dziedziniec z 7 StaticMeshActorów + słońce/niebo stationary).
Wymaga: plugin GPULightmass w .uproject, `r.RayTracing=True`, `r.SkinCache.CompileShaders=True` (bez tego fatal), `r.AllowStaticLighting=True`.
Wyniki: bake headless działa (`GPULM` przez `UGPULightmassSubsystem` z Pythona), 1,2 s dla malutkiej sceny, BuiltData 715 kB;
zapis `.umap` + `_BuiltData`; poziom renderuje się w forward z wypalonym światłem (`Saved/Cmp/GPULM_test.png`, jakość niemiarodajna — niska rozdzielczość lightmap, domyślne ustawienia).
Pierwsze uruchomienie z RT skompilowało ok. 3 min shaderów edytora; włączenie RT/skin cache w projekcie powiększa permutacje shaderów całej gry (nie sprawdzano rozmiaru paczki).
Konsekwencje: mapa musiałaby być poziomem `.umap` (dziś budowana kodem z tekstu), zniszczalne i postacie nie mają baked (potrzebny volumetric lightmap/sondy → i tak własny wolumen),
`r.AllowStaticLighting=True` wyłącza część ścieżek (dla stylu nie przeszkadza), czas pieczenia mapy 110x100 m nieznany (nie mierzony), plugin eksperymentalny.
Nie wdrażano dalej: A daje ten sam efekt bez tych kosztów i obsługuje niszczenie.

## 4. Wykończenie obrazu (`OPApplyLook`, poziom `-OPLook=0|1|2`, domyślnie 2; do podpięcia pod menu ustawień)
- 1: bloom 0,22 (próg 1,05), krzywa filmowa (slope .86 / toe .5), nasycenie 1,12, split toning (ciepłe światła / chłodne cienie), winieta 0,25.
- 2: + AO ekranowe (0,55, promień 70) — w forward efekt prawie niewidoczny, do ponownej oceny/pomiaru; chmury (światło-funkcja `M_Cloud`, dryf 0,7 m/s, ~38% przyciemnienia),
  promienie słońca (LightShaftBloom 0,07), mgła z kierunkowym rozpraszaniem (ciepła, przy słońcu).
- Kontakt na małej skali nadal robią statyczne mapy AO w materiałach (podłoga `AOTex`, przyciemnienie przy ziemi). Sonda 50 cm nie daje AO na 10 cm.

## 5. Pomiary (22.12.2026, duża mapa)
Zrzuty, 14 widoków `-OPTour`, układ trójstronny: `Saved/Cmp/H_N.png` (stara półkula, `-OPHemi -OPLook=0`), `V_N.png` (pierwszy wolumen, płaska scena 4 m), `N3_N.png` (nowy). Zestawienia: `Saved/Cmp/final3.png` (widoki 2, 4, 6), `s5.png` (0, 5, 8, 11). Skrypt zestawień: `Scripts/cmp3.ps1`, próbki pikseli: `Scripts/px.ps1`.
Stosunek słońce : cień (jasność liniowa piksela → wyświetlana, widok 4): podłoga 0,727 / 0,042 (liniowo 17 : 1, po gammie 3,7 : 1), ściana 0,515 / 0,064 (8 : 1 liniowo, 2,5 : 1 po gammie). Stara półkula: podłoga 13 : 1, pierwszy wolumen 21 : 1.
GPU (ms, `-OPPerf`, mediana z 4 par A-B-A-B, `Scripts/perfab.sh`, komputer współdzielony z innymi agentami → szum 2–3x, odczyty min. dużo niższe od mediany):
| konfiguracja 1080p | mediana GPU (4 biegi, ms) | najlepszy bieg |
|---|---|---|
| półkula, look 2 (stare) | 3,46 (3 biegi, 1 pusty) | 3,00 |
| wolumen, look 0 | 2,99 | 2,44 |
| wolumen, look 1 | 3,49 | 1,19 (zakłócony) |
| wolumen, look 2 | 2,99 | 2,47 |
| półkula, look 0 | 3,08 | 1,36 |
4K (3 pary, `RESX=3840 RESY=2160 Scripts/perf4k.sh`): półkula look 2 mediany 12,6 / 13,2 / 6,9 ms, wolumen look 2: 14,0 / 11,5 (+1 bieg zakłócony 3,1). Wniosek: różnica mieści się w szumie; celu "+0,6 ms przy 1080p" nie da się potwierdzić ani obalić na współdzielonym GPU, ale mediany wolumenu nie są gorsze od półkuli. Do powtórzenia na pustym komputerze.
Bake: 96 promieni, 2 odbicia: 2,2 s na cichym komputerze, 7–8 s przy obciążonym CPU; wczytanie cache 0,1–0,5 s; 133 912 aktywnych sond z 358 400; GPU 8,54 MB. Re-bake po zniszczeniu (6 ścian, `-OPBreakTest`): 217 ms i 61 ms w tle, wątek gry 0,03 ms (kopia) + polecenie renderowania.

## Ryzyka / niesprawdzone
- Koszt GPU na nieobciążonym komputerze; paczka (`Overprint.exe`) uruchomiona tylko jako cel budowania.
- M_Kit, M_Leaf, M_Cloth, M_Far (inne gałęzie) trzeba przełączyć na `mat_light` (do tego czasu mają własną półkulę).
- Skyline poza wolumenem używa półkuli; wolumen sięga 4 m nad podłogę kolumny (wyższe fragmenty ścian dostają warstwę 7).
- Widoczność postaci 5/15/35 m w każdej strefie: nie sprawdzono systematycznie (tylko zrzuty -OPWatch).
- Klienci liczą wolumen sami (deterministycznie, ten sam hash); klient dołączający w trakcie rundy dostaje zmiany z `OnBreakableChanged`.

## Grafika 2, prototyp (25.12.2026, gałąź `grafika2`)
- `OPAir.h/.cpp`: poświaty lampionów (533 karty) i mgiełka u wylotów ulic (95 kart, nie niżej niż 4,2 m nad podłogą), materiał `M_Glow`.
  Poziom obrazu 0: brak, 1: poświaty, 2: poświaty i mgiełka. Wyłącznik do porównań: `-OPNoGlow`. Budowa przy starcie: 16 ms.
- Woda (`M_KitWater`): lustro 512x128 malowane przy starcie z pozycji lampionów, księżyca i domów. Nie odbija graczy.
- Liście: światło lampionów przechodzi przez liść (`leaf_color` w `mat_light.py`), nowa roślina w donicy (`cv_plant`).
- Niebo: dwie warstwy płynących chmur ze srebrnym brzegiem; dalekie miasto z mgłą i światłem u stóp domów. Lampiony okrąglejsze, płomienie migoczą.
- Koszt GPU, 1440p, Wysokie, edytor `-game`, mediany z 2 przebiegów na przemian (`Scripts/lookperf3.sh 2`), widoki a / b / c / targ / site B:
  wobec wyglądu v0.7.0 +0,21 / +0,17 / +0,10 / +0,24 / +0,17 ms; wobec v0.7.1 +0,08 / +0,08 / +0,03 / +0,12 / +0,05 ms.
- Kolejność generowania: `make_materials.py` (`OP_MAT_ONLY=make_sky`), `make_materials_nature.py`, `make_kit_materials.py`, `make_cover_materials.py`, `make_air_materials.py`, potem siatki.
- Otwarte: chmury i dalekie miasto są też na Niskich, koszt tam niezmierzony; ruch chmur i migotanie widziane tylko na nieruchomych zdjęciach.

## Grafika 2, etapy A i B (25.12.2026, gałąź `grafika2`)
- Niebo: trzy poziome, malowane ławice chmur z jasnym brzegiem od księżyca, na poziomie obrazu 0 wyłączone. Poświata lampionów mniejsza i bardziej bursztynowa, woda granatowa ze złotymi odbiciami, bluszcz ciemniejszy.
- Osłony: `Scripts/cover_lib.py` (osobne deski z fazą, okucia, ćwieki, wypukłe znaki, liny, cień z wokseli zapisany w wierzchołkach). Używają go `make_cover_kit.py`, `make_kit.py` (skrzynie, beczki, stragan) i `make_kit_detail.py` (`crate_e`).
  Alfa wierzchołka poniżej 0,75 = „deska z modelu”: materiał bierze słoje z UV i nie rysuje własnych łączeń.
- LOD osłon: stałe progi 0,11 i 0,045 ekranu (`screens` w `save_static_mesh`), `FOPKit::FullLodRange` daje im pełny zasięg. Skrzynie nie mają już dodatkowego pudła 94 cm (zasłaniało deski), własny rdzeń ma 88 cm.
- Obrazy: `Scripts/covershot.sh <tag>` (każda osłona z 2 m), `Scripts/look5.sh <tag>`.
- Koszt GPU, 1440p, mediany z 2 przebiegów, widoki a / b / c / targ / site B: Wysokie wobec v0.7.0 +0,26 / +0,20 / +0,15 / +0,27 / +0,25 ms, wobec v0.7.1 +0,13 / +0,11 / +0,07 / +0,16 / +0,12.
  Poziom obrazu 0 (`-OPLook=0`, reszta ustawień jak na Wysokich): wobec v0.7.0 +0,16 / +0,16 / +0,10 / +0,14 / +0,21, wobec v0.7.1 +0,04 / +0,04 / +0,03 / +0,01 / +0,06.
- Wywołania rysowania w 8 ujęciach: od -2,7 % do +4,7 % wobec prototypu.
- Otwarte: cały preset Niskie niezmierzony; ruch chmur niewidziany; niszczone skrzynie z godłem (z klocków) nadal płaskie, z jasnymi kropkami na łączeniach; prawy filar na targu nadal lekko oliwkowy.

## Grafika 2, etap C (25.12.2026, gałąź `grafika2`)
- Zniszczalne ściany i skrzynie: `Scripts/make_break_kit.py` (`SM_bk_k`, `SM_bk_w2`…`w12`), materiały `M_BreakShell` i `M_BreakShellCut` w `make_cover_materials.py`.
  Kolizja, trafienia i sieć działają jak dotąd na klockach (`Mesh`). `Shell` to sam wygląd: cała ściana = model z desek, klocki niewidoczne;
  po pierwszym trafieniu ten sam model wycina usunięte klocki (tekstura `Occ`, jeden teksel na klocek), a klocki pokazują surowe drewno 3 cm pod deskami.
  Brak siatki dla danej długości = klocki z rysowanym wzorem. Porównania: `-OPBoxBreak` (wzór rysowany), `-OPOldBreak` (jeszcze starszy).
- `make_kit.py`: kamienna rama okna 11 cm przed szybą (było 6), okiennice 6,6 cm z ramą i osadzonymi lamelami, kamienie łuków po 4 odcinki, gzyms z kapinosem i cieniem w wierzchołkach, okap z dachówek 2,4 cm.
  Nazwy i wymiary zewnętrzne bez zmian. Te same funkcje zasilają `bridge_arch_*` i `shutters_half_a`; `window_e` i `window_f` poprawione osobno.
- `Bounce` (materiały osłon i drewna): światło odbite od bruku na bokach odwróconych od lampionów. Postacie go nie używają.
- Malowane drewno ma słabszy odblask lampionów pod ostrym kątem (lamele robiły się białe).
- Koszt niszczenia w najgorszym przypadku (`-OPFxBench -OPFxOnly=destroy_nofight`, bez przecinka: przecinek ucina parametr), 5 rund, wobec gry bez niszczenia: wątek gry +0,16 ms mediana, +0,3 ms p99, GPU bez różnicy.
- `-OPBreakTest` (`OPBreakTest.cpp`, tylko wersje deweloperskie; start na `"/Engine/Maps/Entry?Bots=0"`): ściana i skrzynia rozbijane strzałami (`ServerFire`) i ładunkiem (`AOPCharge`),
  po każdym kroku porównanie klocków z kolizją gracza, testem strzału i materiałem powłoki, na końcu nowa runda. Wynik `OPBREAKTEST RESULT`, zdjęcia `Saved/Shots/bt_*`.
- Koszt GPU etapu C wobec v0.8.0 (1440p, Wysokie, jedna runda, mediany, widoki a / b / c / targ / site B): +0,01 / +0,01 / -0,02 / +0,05 / +0,05 ms.
- Otwarte: `-OPEditTest` ma 1 FAIL (przeciągane okno, wada znana z v0.8.0, to samo okno co w paczce); lamele okiennic w pełnym świetle księżyca jaśniejsze od ramy; nierówne krawędzie tynku niezrobione.
