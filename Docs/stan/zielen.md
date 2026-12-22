# Zieleń, życie, skyline (gałąź `zielen`)

Wszystko własnej roboty (Python -> GeometryScript -> StaticMesh), bez Fab. Jednostki cm, Z w górę.

## Jak odtworzyć
1. `bash Scripts/kitrun_py.sh Scripts/make_materials_nature.py` -> `/Game/Materials/Kit` (M_Leaf, M_Cloth, M_Far, M_Mote, M_Bird, MF_OPAmbient + instancje MI_*).
2. `bash Scripts/kitrun_py.sh Scripts/make_kit_nature.py` -> `/Game/Kit/{Nature,Life,Skyline}`; filtr: `OP_KIT_ONLY=Olive,Cypress`.
   Generuje też `Source/Overprint/OPKitNaturePieces.inc` (tabela) i `Saved/kit_pieces.json`. Po zmianie tabeli zbudować edytor.
3. Pokaz: `bash Scripts/natrun.sh 280 1920 1080 -OPNatureShow` (4K: `3840 2160`), zrzuty `Saved/Shots/nat_<rozdz>_<widok>.png`,
   zbiorczy: `powershell Scripts/natsheet.ps1 -Res 1920x1080 -Names "lane1,wide" -Out s.png`.
   Flagi: `-OPNatureEmpty` (same ściany), `-OPNatureLane`, `-OPNatureSky`, `-OPNatureOnly=<n>`, `-OPPerf`. Pomiar: `bash Scripts/natperf.sh` -> `Saved/natperf.txt`.
4. Kod: `OPKitNature.h/.cpp` (tabela `OPKitNaturePieces()`, `FOPKitScatter` = ISM bez kolizji, `OPKitBuildSkyline(Scatter, Centre, Scale, Yaw)`, `AOPNatureShow`).

## Konwencje
Kolor wierzchołka: R sway, G flutter, B faza/ID, A AO. Elementy ścienne: początek na powierzchni ściany, +X od ściany. Elementy rozpięte (Laundry/Bunting/Lights `_3/_45/_6`):
początek = lewy punkt zaczepienia, +Y do prawego, wiszą pod `AnchorZ` (385/375/370 cm; najniższy punkt >= 2,7 m). Skyline: środek = środek mapy, rozmiar do r ~ 480 m, skalować `Scale`.

## Elementy (tris LOD0)
Nature: Olive 2640, Cypress 424, BougainWall 740, BougainHang 352, BougainArch_3/_45 1148/1476, IvyWall 660, FlowerBox 540, LemonPot 1060, PotPlantA/B 360/268, Agave 96, Oleander 684, GrassTuft 12, WallFlowers 164, FallenLeaves 32.
Life: Laundry_3/45/6 (416-704), Bunting_* (160-200), Lights_* (508-1116, emisyjne), Awning_3/2 (~580), PennantPole 132, Poster_A/B 24, Birds 28, Motes 560, LeafDrift 56, Smoke 32.
Skyline: Sky_Town 5220 (195 domów, 8 typów + kościół z kopułą i dzwonnicą), Sky_Land 27142 (tarasowe wzgórza, ~400 drzew, mur miejski), Sky_Ridges 640, Sky_Sea 88 (morze + żagle).
Uczciwość: nic wiszącego nie sięga niżej niż 2,7 m; kolizje (kapsuła) tylko doniczki i pnie; brak dominującej czerwieni (dachy dalekie, ceglaste, wyblakłe mgłą).

## Runda 2 (22.12.2026)
- Liście: nowy tryb `M_Leaf` Mode 5 = klaster (jedna karta = gałązka z 10-30 liści malowanych komórkami, bez jąder/klocków). Rozmiary liści: oliwka ~6 cm, cytryna ~9, bluszcz ~8, bugenwilla 4-5 cm; korony z 5-10 nakładających się płatów z lukami, normalne wygięte od środka płata. `AmbGain` podbija światło w cieniu. Ściany: `BackAmt=0` (karty widać od tyłu).
- Skyline: gęste stare miasto na zboczu (ok. 1700 domów, 8 typów, wspólny shader fasad: okna 3 wzory, okiennice, balkony, gzyms, pranie, kominy), kościół z kopułą i dzwonnicą (kierunek 140 st., r = 195 m), mur miejski, tarasy z drzewami, grzbiety, wąski pas morza po stronie +X. Mapa gry: `-OPSkyline` (OPEnv::Decorate) rysuje je wokół środka mapy; sprawdzenie: `-OPTour -OPSkyline`.
- Dodatkowe widoki sceny pokazowej: olive5m/15m/30m, sea, birds*, drift. Zrzuty końcowe: `Saved/Keep`.
- Światło (po scaleniu z `swiatlo`): M_Leaf i M_Cloth używają `mat_light.lit_color` (wolumen; poza nim półkula); M_Far ma własny tani ambient (daleko poza wolumenem). `MF_OPAmbient` zostaje dla reszty. Skrypt materiałów woła `mat_light.ensure_assets()` (nie regeneruje Content/Light).

## Do zrobienia / ryzyka
- Skyline: dalekie domy mają płaską trawę wokół, brak ulic/ogrodów; lasy rzadkie; Sea/Sails bez testu wizualnego; Birds/Smoke/LeafDrift nie wstawione do sceny pokazowej poza tabelą.
- Korona oliwki/cytryny nadal „liściasta kula”, brakuje zbliżeń 4K do oceny (wykonać `3840 2160`).
- MF_OPAmbient ma zostać zastąpione funkcją agenta od światła. kit_lib.py z gałęzi `modele` nie użyty (własny `nature_geo.py`).
- Merge: Overprint.uproject (wtyczka GeometryScripting, ta sama linia co w `modele`), OPEnv.cpp (include + hak `-OPNatureShow` + P50 w logu OPPERF), DefaultGame.ini (cook `/Game/Kit`).

## Koszt (1920x1080, -OPPerf, GPU ms; maszyna zajęta innymi zadaniami, pomiary bardzo zaszumione)
Minimum: same ściany 0,84 / 0,85; z nami całość 1,23, sama aleja 1,40-1,51, sam skyline 0,65 -> różnica ~ +0,4 ms (min). Mediany (3,1-4,2 vs 3,5-7,1) nie nadają się do wniosków. Powtórzyć na wolnej maszynie.
CPU: ~230 instancji ISM (kilkanaście kubełków), brak Ticka poza animacją sceny pokazowej.


## Prawdziwa mapa (22.12.2026, runda 3)
- `OPDressNature.h/.cpp` (jedyny punkt styku: jedno wywołanie `OPDressNature::Build` w `OPDress::Build`, plus `SetDetailLevel` w `AOPEnv::SetDecorLevel`). Bez ubrania mapy (`-OPNoDress`) woła je `AOPEnv::Decorate`.
- Flagi: `-OPNoNature` (zieleń), `-OPNoSky` (skyline), `-OPDressCheck` (dodatkowo wiersze `OPNATCHECK`).
- Skyline domyślnie włączony; stare domki tła i stożkowe wieże z `OPEnv` usunięte. Miasto zaczyna się tuż za murami (prostokąt mapy 112 x 100 m + margines), gęste domy do 270 m, haze zaczyna się dopiero za 60 m.
- Zasady: pnącza (bluszcz/bugenwilla, głębokość <= 25 cm) na ścianach domów między otworami (okno +-0,8 m, drzwi +-1,1 m), nie na ścianach zniszczalnych; skrzynki pod oknami (23 cm); donice 2-3 przy drzwiach (kolana); drzewa tylko na planterach/komórkach osłon (pień w komórce, korona >= 2,7 m); cyprysy stoją na szczycie murów (nad głową); pranie/flagi nad zaułkami 3-6 m, >= 2,6 m nad podłogą; liście i pyłki bardzo rzadko. Gęsto: ogrody, dziedzińce, targ; rzadko: linie strzału; zero na site'ach.
- Klasy detalu: 0 rdzeń, 1 średnie (pnącza, drzewa, liny; ukryte na `niskim`), 2 drobne (skrzynki, donice, kwiaty; ukryte na `niskim` i `średnim`, cull 40 m, bez cieni). Chunki 28 m, cull 90 m / 40 m. Wiatr w materiale tylko do ok. 30 m od kamery.
- Kolory: bez magenta/fioletu/różu/czerwieni (bugenwilla pomarańczowa/żółta/biała, kwiaty biało-żółto-pomarańczowo-kremowe).
- Nie zrobione: drzewa w otwartych komórkach slotów `tree` (potrzebny pierścień-komórka kamienna w layoucie), łuki z roślinami, drzewa na dachach.
