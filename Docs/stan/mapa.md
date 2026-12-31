# Stan: duża mapa (etap 1b: nowy układ A/B, mid, obszary, sloty) — 22.12.2026

**Etap 1b zrobiony** (branch `mapa`): układ 112 x 100 m bez lustra, 25 zniszczalnych, walidator, nazwy obszarów, sloty dekoracji. Wygląd to tylko bryły ze starymi materiałami (bez fasad); dekoracja to etap 2.
Pomiary i wyniki meczu botów: sekcja „Wyniki” na dole.

## Skąd się biorą dane
`Scripts/map_design.py` (ręczny projekt: A i B nie są lustrem, nazwy obszarów, rekwizyty, punkty) + `Scripts/map_layout.py` (analiza, pliki generowane). `python Scripts/map_layout.py` zapisuje:
- `OPMapConst.h`, `OPMapLayout.inc` (teren, strefy, wysokości, rampy, punkty, chokes, sloty spawnu, kamery, **GArea** = id obszaru na komórkę, **GBld** = wysokość budynku 4–9 m na komórkach ściany, **GCut** = ścięte narożniki, nazwy obszarów),
- `OPMapSlots.inc` + `Scripts/map_slots.json` (sloty dekoracji), `Scripts/map_layout.json`, `Saved/Shots/plan.png` (z nazwami obszarów), metryki w konsoli.
Po zmianie układu: uruchom skrypt, zbuduj. Żadnych literałów rozmiaru mapy w C++.
Znaki terenu bez zmian: `#` ściana, `.` podłoga, `T`/`D` pokoje spawnu, `A`/`B` witryna, `c` 1 m, `C` 2 m (blokuje wzrok), `F`, `w`, `k`.
Orientacja: atak zachód, obrona wschód, A północ (mały y), B południe. Komórka 1 m. Typ rekwizytu (crate, barrel, stall, tent, planter, cart, well…) decyduje o znaku i trafia do slotów.

## Układ (etap 1b, 22.12.2026)
**A (północ) zostaje otwarta:** Pasaż A → Targ (lobby, kramy) → „A long” 6 m szeroko, ok. 44 m → Dziedziniec → Tunel A (rampa 4 m) → Site A (150 cm, Heaven 270 cm). Boczne: Kantor (pokój przy Targu), Piwnica (zamknięta, tylko przez zniszczalne), Ogród (wąskie drugie wejście), A short (rampa z mida), Brama A (rampa od obrony), Podwórze A (5 m szeroki).
**B (południe) to ciasne uliczki:** Pasaż B (4 m, stos kontenerów łamie linię do spawnu) → Skład (lobby L) → Szewska → Kolanko (przesunięcie o 6 rzędów, brak linii prostej) → Rzeźnicza (S-zakręt ze skrzyń) → **Arkady** (kryty przejazd 4 m z zatokami co 5 m) → Site B (17 x 22 m, poziom 60 cm). Druga droga: **Kręta** (4 m, cztery zakręty, wejście od zachodu na południu witryny). Wewnątrz witryny: **Studnia** (zapadnięty dziedziniec 0 cm, schody z zachodu i wschodu, studnia 2x2), **Balkon** (150 cm, po wschodniej stronie, schody od północy; A ma Heaven na północy), kontenery tną linię link–arkady. B short: rampa z placu, korytarz z dwoma zakrętami, wejście od północy. Boczne: Sklep, Magazyn (zniszczalna deska), Podwórze B (L), Brama B (rampa).
**Mid:** zjazd z bazy → przedsionek (przegroda, brak linii spawn–mid) → dwie ulice rozdzielone rzędem domów: **Rynek** (południe, 9 m, namioty w schodkach tną każdy rząd poza pasem snajperskim y 56–58, 44 m) i **Zaułek** (północ, 5 m, +40 cm, szykana ze skrzyń). **Okno** = zniszczalne deski w domu między nimi (alkowy po obu stronach). **Nisze** = 4 kieszenie 3x2. **Plac** na wschodzie (budynek i kiosk zasłaniają wylot Przejazdu, A short i B short zaczynają się tu).
**Obrona:** Garaż 14 x 10 m (spawn w dwóch rzędach, każdy slot patrzy w otwartą przestrzeń ≥ 7 m), na północ Podwórze A, na południe Podwórze B, na zachód Przejazd (do mida). Rzędy są tuż przy wylotach, więc bliska witryna 5,9–6,9 s, dalsza do 7,4 s, a rotacja przez obronę nadal 13,3 s (rotacja = bliska + dalsza, więc nie da się mieć obu bliżej bez zejścia poniżej 13 s).
Zniszczalne: 25 (4 ściany na A, Okno, Magazyn, skrzynie).

## Kod
- `OPMap.h/.cpp`: interfejs bez zmian + nowe: `AreaName(FVector)` (FName, polska nazwa), `AreaText`, `AreaKey` (ascii), `AreaId(x,y)`, `AreaCount/AreaNameById/AreaKeyById`, `BuildingHeightM(x,y)`, `GetSlots()` (`OPMapSlots.cpp`).
- **Wysokości budynków**: ściana ma teraz wierzch = najwyższa sąsiednia podłoga + 4…9 m (z GBld), czyli ten sam blok służy wyglądowi i wysokiej kolizji; niskie mury ogrodu/podwórzy 4 m. Wysokość zmienia się co ok. 7 m ulicy, wieże 9 m przy landmarkach.
- **Ścięte narożniki 45°**: włączone (7 sztuk, `GCut`). Komórka zostaje w siatce pełną ścianą (A*, LOS, kapsuła nic nie wiedzą), a kolizja i wygląd to jeden obrócony blok wzdłuż przekątnej plus podłoga pod komórką (`OPMap.cpp`, pętla „corner cuts”). Wybierane tylko na wypukłych narożnikach w jednym obszarze i tej samej wysokości, nie przy chokes ani zniszczalnych. Walidator sprawdza kapsułę.
- `OPMapCheck.cpp`: dodane: czasy slotów obrony (dwa rzędy, blisko/daleko), linie wzroku ≥ 38 m tylko w midzie i A long (z nazwami obszarów końców), miara symetrii, widok ze spawnu (ślad 7 m z oczu), liczba obszarów (≥ 14), liczba slotów.

## Sloty dekoracji (`GetSlots()` / `Scripts/map_slots.json`)
Każdy slot: `Kind, Tag, Area` (klucz ascii), `Loc` (świat, Z = podłoga lub wysokość montażu), `Yaw` (wzdłuż ściany: patrzy w przestrzeń), `Len`, `Height` (m), `Info` (`k=v;...`).
- `wall`: odcinek ściany ≤ 10 m, Tag = obszar, Height = wysokość budynku, Info `bh=6;c0=inner|outer|flat;c1=...;n0=<indeks sąsiada>;n1=...;house|low`.
- `window` (Tag ground/upper, sill w Info), `door` (shop/room), `awning`, `balcony`, `boards` (zniszczalne), `arch` (Tag choke lub lane, `span=`), `cut` (narożnik, `orient=`), `rope` (sznur z praniem przez wąską ulicę, `span=`), `tree`.
- `prop`: Tag = crate, crate2, barrel, barrels, stall, cart, planter, well, tent (`size=WxH`), `landmark`: Tag = typ (po jednym na obszar, 37 sztuk).
Modele: tabela nazwa → mesh, a sloty wybierają po Kind/Tag.

## Bot stojący przy zniszczalnej ścianie — ustalenie
Niepotwierdzone na żywo (nie udało się odtworzyć na starej mapie), ale w kodzie są dwie rzeczy, które to powodują:
1. `WalkTo`: gdy `FindPath` zawodzi (cel w pokoju osiągalnym tylko przez nienaruszoną zniszczalną ścianę), bot dostaje ścieżkę „prosto do celu” (`Path.Add(D2)`) i idzie w ścianę. Skok i obejście po 0,7 s też planują do tego samego celu, więc nic nie zmieniają. To jest zgodne z objawem (nos w ścianie, 30 s).
2. Cele wybierane przez `RandomNear` sprawdzały tylko `IsWalkable`, nie osiągalność. Nowe `IsReachable` / `GetRandomWalkable` (tylko komórki połączone ze spawnem przy nienaruszonych ścianach) i `GridVersion` są w interfejsie; naprawę po stronie bota (porzucenie celu, strzał w ścianę) robi agent „Boty”.
Poprawione po stronie mapy: A* i kolizja korzystają z tej samej definicji „komórka chodna” (walidator ze sweepem kapsuły to pilnuje), a pasmo przejścia przez dziurę w ścianie jest liczone od podłogi.

## Wyniki (walidator `-OPMapCheck`: PASS, 0 braków; prędkość karabinu 5,6 m/s)
| Cel | Wymagane | Zmierzone |
| --- | --- | --- |
| atak → bramy A / mid / B | 9–12 s | 10,8 / 10,4 / 10,7 s |
| atak → wejście A main / garden / short | 14–17 s | 15,6 / 16,5 / 14,9 s |
| atak → wejście B arkady / kręta / short | 14–17 s | 14,9 / 16,2 / 15,0 s |
| obrona, rząd północny → A / → B (dalsza) | 5–7 / 5–7,5 s | 5,9–6,5 / 6,9–7,4 s |
| obrona, rząd południowy → B / → A (dalsza) | 5–7 / 5–7,5 s | 6,3–6,9 / 6,4–7,1 s |
| rotacja A↔B przez obronę / przez mid | 13–17 / 10–13 s | 13,3 / 12,2 s |
| szerokość chokes (8) | 3–4 m | 4 m każdy |
| linie wzroku | ≥ 38 m tylko mid i A long, ≤ 45 m | 45 (A long), 44 i 42 (pas Rynku), reszta ≤ 37 |
| spawn → choke / bramy / drugi spawn | brak | 0 (siatka + 1904 promienie) |
| widok ze spawnu | ≥ 7 m wolnego | min 7,8 m |
| symetria B względem odbitego A | < 60 % | 30,6 % komórek otwartych w którejkolwiek połowie (65,4 % wszystkich, bo ściany) |
| obszary z nazwą | ≥ 14 | 37 |
| kapsuła | 0 | 0 z 4041 komórek, 0 z 12994 kroków |
Dojście do A: kryjówka co ≤ 5 m na ostatnich 46 m dla A main i garden (4 m dla short), kątów obrońców (sektory 30° widoczne z wejścia) po 4 przy każdym wejściu A; chokes 4 m = dymne. B: 5–6 sektorów (ciasne, bliskie).

Mecz botów offscreen (6 rund, bez crashy): B podłożone w rundach 1, 4, 5 (19,5 / 23,5 / 22 s), na A nigdy: w rundach 2, 3, 6 do A idą tylko 2 boty (reszta na B) i giną w 18–21 s. To rozdział botów na witryny (agent „Boty”), nie szerokość wejść. Boty stojące ≥ 3 s: 100 wpisów, najdłuższy 18 s, 18 przy ścianie (prawie wszystkie to obrońcy przy barykadach `k`), żaden nie utknął w ścianie.

## Propozycje czasów rund (nie zastosowane)
Czas rundy 100 s wystarcza na dojście (16 s) + podłożenie + rotację (15 s) + 35 s bomby; w testach rundy kończą się eliminacją po 17–48 s. Proponuję zostawić 100 s i ewentualnie 105 s po podłożeniu na A (rotacja obrońców 15 s + rozbrajanie 6 s zamyka się w 35 s bomby tylko przy sprawnej obronie), czas kupowania 12 s zostawić.

## Pieczenie światła (GPU Lightmass) — ocena wstępna (bez zmian)
- Plugin: `D:\UE_5.9\Engine\Plugins\Experimental\GPULightmass` (eksperymentalny, edytorowy). Wymaga `r.AllowStaticLighting=True` i aktorów StaticMesh w poziomie `.umap`, czyli skryptu edytorowego, który zapisze te same dane (`map_layout.json`, `GetBlocks()`).
- Zniszczalne (ISM, ruchome) nie mogą mieć wypieczonego światła. Ryzyka: eksperymentalny plugin, dwa tryby oświetlenia, czas pieczenia mapy 112 x 100 m. NIE zweryfikowane uruchomieniem.

## Druga runda detali (gałąź detal2, 23.12.2026)

- Sznury lampionów, które zasłaniałyby mural, zmieniają trasę (przesunięcie wzdłuż ścian, wyżej albo ciaśniej) zamiast tracić lampiony (`Reroute` w `OPLanterns.cpp`).
- OPNATCHECK: PASS. Pnącza nie wystają ponad 24 cm, pranie nad przejściem wisi od 265 cm w górę, rzeczy w całości powyżej 220 cm nie są liczone (nikogo nie zasłaniają), kamienne łuki liczą się jak ściana. Przestawione: bluszcz na filarze łuku, bugenwilla przy narożniku.
- Osłony (`make_cover_kit.py`): fałdy i jaśniejsze płótno wozu, cieniowane bele, zwój liny na skrzyni narzędziowej jako wypukłe pierścienie. Kolizje bez zmian.
- Mural czajniczka przeniesiony, żeby nie zasłaniała go skrzynia; mniejsza tablica ogłoszeń przy wejściu na A.
- Nowe (`make_kit_murals.py`, sceny w `gen_scenes_d.py`): mural z paradą łodzi (1 miejsce: wschodnia ściana krótkiej linii), stojaki z suszącymi się lampionami (5, od 2,7 m), skrawki papieru, rysunki kredą i kratki ściekowe na gołym bruku.
- `OPTOURCALLS` w logu obchodu (`tourwk.sh`) podaje medianę wywołań rysowania dla każdego ujęcia.
- `-OPTourClean` ukrywa postacie na obchodzie. Ten sam build różni się między obchodami nawet o 60 wywołań, więc porównywać średnie z dwóch albo pojedyncze ujęcia przez `-OPShots`.

## Trzecia runda detali (gałąź detal3, 23.12.2026)

- Architektura na długich pustych ścianach (`make_kit_murals.py`, sceny `wa_*` w `gen_scenes_d.py`): ślepe łuki, mur pruski w ciemnym dębie (tylko przejazd), kapliczki z dzbanem i świecami, przypory, drabiny z lampionami (spawn atakujących, Podwórze A). Najwyżej 15 cm od ściany, bez kolizji.
- `wa_*` nie staje na oknie, drzwiach, muralu ani tablicy (reguła w `OPDressDetail.cpp`); pasy cokołu kończą się na tych elementach. Wolne miejsca znaleziono sondowaniem: linie z notką `probe` i chwilowy log w miejscu `++NPut`.
- Bruk: obramowania ze strzałkami na spawnie atakujących i na Placu, rynienki w garażu i na Placu, dodatkowe włazy. Kreda usunięta (nie było jej widać).
- Stojaki z lampionami: lampiony z żebrami w trzech kolorach papieru.
- Kamery obchodu `B_short` i `v_siteA_att` stały w ścianie i zostały przesunięte (porównania tych dwóch ujęć ze starszymi obchodami nie mają sensu).
## Błędy detali po v0.7.0 (gałąź `bledy`, 23.12.2026)
- Miasto w tle: światło tylko w oknach na ścianach (maska w `M_Far`), bez plam na dachach; numer okna zaokrąglony przed losowaniem (stąd był „kod kreskowy”), z daleka spokojne. Przebudowa: `bash Scripts/kitrun_py.sh Scripts/make_far.py`.
- Bruk (`TidyGround` w `OPDress.cpp`): zamknięte ramki wokół medalionów, bez luźnych kawałków pasów; losowe kratki ściekowe usunięte, kratki nie leżą na medalionie ani pod rekwizytem. Fazowane narożniki mają teraz podłogę (była dziura przy narożniku domu). Cienki pas przy cokole węższy i jaśniejszy.
- `-OPDressCheck` sprawdza to samo (linie `OPGROUND`): otwarte końce pasów, kratki na medalionie lub pod rzeczą; ma być 0.
- Donice: otwarta drewniana skrzynia z ziemią i trzema krzewami. Studnia: słupy daszku poza niecką. Paleta z beczkami ma pełny rdzeń.
- Obchód ma nowe ujęcia `x_*` (donice, stragan, bęben, wózek, beczki, stojak, place). Pary przed/po: `Saved/Podglad/bledy_po/`.
- Kolizja, układ, linie widoku i siatka botów bez zmian.

Rzeczy na ścianach (bluszcz i cokół na drzwiach, łatka płytek, litera na ziemi) poprawione w gałęzi `detal3`: patrz `Docs/stan/detale.md`, rozdział „Etap 4”.

## Błędy detali, druga runda (gałąź `bledy`, 24.12.2026)
- Ramki bruku najwyżej 6 x 6 m, żeby z poziomu oczu były ramką, a nie pasem przez plac. Zostały dwie: baza i plac przy garażu (z medalionem 4 m).
  Medalion na site B (pole 58,19) stracił ramkę, bo nie ma tam wolnego kwadratu do 6 m.
- Donice: rośliny z szerokimi liśćmi (`cv_plant`), najwyżej ok. 115 cm (obrót co 90°, szerokość 93%, żeby liście nie wychodziły za daleko poza pole), czyli tuż nad rantem i poniżej głowy kucającego.
- Migotanie okien miasta w tle: 12 zdjęć co 10 cm w bok (`-OPTourOnly=flick`). Po zdjęciu ruchu kamery różnica sąsiednich klatek 0,57/255,
  0,14% pikseli różni się o ponad 24 (to samo miejsce dwa razy: 0,12/255 i 0%; ściana z bliska: 2,7/255 i 1%). Liczba zapalonych pikseli okien 448–474.
  To zdjęcia z postojem, nie ruch na żywo.
- Osłony w stosach: każdy element ma podstawę 1 x 1 m, największa różnica szerokości 1,2 cm (wpisy `OPSTACK` przy `-OPDressCheck`), bez zmian. Pola ze zdjęć:
  Szewska 34,75 / 34,76 / 34,77 i 45,74 / 45,75; Rynek 52,52 / 52,53 / 53,53 oraz 60,54 / 60,55 / 61,55; Zaułek 47,41 i 49,43.
- Doniczki (`PotPlantA`, `LemonPot`) były na lewą stronę: generator zieleni układa trójkąty odwrotnie niż silnik, więc materiał jednostronny pokazywał tylko tylną ściankę.
  Naprawione w `solid_out()` (`kit_pieces_nature.py`). Ten sam błąd mogą mieć inne jednostronne części z tego generatora (skrzynki okienne, pnie, gałęzie).
- `PotPlantB` nie jest już stawiany (zastępuje go `PotPlantA`): liście z trybu 1 w `M_Leaf` widziane pod kątem robią się czarnymi plamami, bo `rel` nie jest ograniczone do 1.
- 16 doniczek wisiało w powietrzu na wysokości 336 cm przy oknach bez balkonu: usunięte z `OPDressScenes_B.inc`. Doniczki stojące w świecach są pomijane (`OPDressNature.cpp`).
- Stragany: dach równy szerokości pola (sąsiednie się nie nakładają), boki z pionowych desek. Regał latarni: bez ciemnych żeber, okrągłe zakończenia.
- Skrzynia donicy (`cv_planter`) i podest beczek (`cv_pallet`) to siatki w prawdziwej skali zamiast rozciągniętych kostek: wzór drewna nie jest już ściśnięty.

# Mapa 2 (gałąź `mapa150`, 24.12.2026): 134 x 120 pól, +50% powierzchni chodzenia

- Źródło: `Scripts/map_design.py`. `build()` jest nadal zapisane w polach układu 1 i przechodzi przez tabele `INS_X` / `INS_Y` (wstawione kolumny i rzędy); `extend()` dodaje nowe miejsca i osłony w polach układu 2.
  Liczba rzędów musi być parzysta, bo część kodu przyciąga do siatki przez `GH / 2`.
- Nowe miejsca (zatwierdzone przez użytkownika): **Schodki** (Zaułek – Dziedziniec), **Przesmyk** (Rynek – Sklep), **Warsztat** (podwórko przy Krętej, deski do site B), **Taras** (tylne schody obrony na Heaven).
- **Przeliczanie starych pozycji: tylko `OPMapRemap.h`** (`X`, `Y`, `World`, `OldCell`; wersja układu `OPMapData::LayoutVersion`). Tabela powstaje w `OPMapConst.h` ze skryptu. Edytor mapy ma użyć `OPMapRemap::World` dla zapisów z wersji 1
  i trzymać wysokość nad podłogą pola, bo rampy są dłuższe.
- Stare tabele zostają w polach układu 1: `OPDressScenes.inc`, `_A`, `_B`, `_D`, `OPLanterns_A/B.inc`, `GPassages`, punkty znaków, kamery obchodu. Rzeczy na ścianie, której już nie ma, są pomijane (`left out ... whose wall is gone`).
- Nowe sceny i lampiony w obecnych polach: `Scripts/gen_scenes_2.py` -> `OPDressScenes_2.inc` (między `MARK_2` i `MARK_1`) i `OPLanterns_2.inc`. Skrypt składa cztery nowe miejsca ręcznie, a puste odcinki wydłużonych ścian wypełnia regułą.
  Kolejność: `map_layout.py`, potem `gen_scenes_2.py`.
- Narzędzia: `map_compare.py` (obrazki stary / nowy), `map_lines.py` (długie linie, wąskie miejsca), `map_remap_check.py` (co trafia źle po przeliczeniu), `checkwk.sh` (kontrole bez grafiki), `botseeds.sh` + `botways.py` (mecze botów: drogi, wygrane A / B, zegar).
  `OP_LAYOUT=1` odtwarza stary układ tylko w narzędziach; nie uruchamiać z nim `map_layout.py`.

Progi `-OPMapCheck` (stare -> nowe): atak do bram 9–12 -> 11–14 s; do wejść 14–17 -> 17–20 s, drogi okrężne (Ogród, Kręta) do 21 s; obrona do bliższego 5–7 -> 6–9 s, do dalszego 5–7,5 -> 6–10 s;
rotacja przez obronę 13–17 -> 16–20 s, przez mid 10–13 -> 14–17 s; linie wzroku najwyżej 45 -> 51 m, a poza midem i A long 38 -> 45 m. Bez zmian: przejścia 3–4 m, 0 linii ze spawnu, widok ze spawnu 7 m, kapsuła 0 błędów.

## Zasady przy dalszej pracy na mapie 2

- Malowidło (`mu_*`) usuwa lampiony, które zasłaniałyby je graczowi (`OPLanterns::KeepClear`). W uliczce szerokiej na 4 m znika przez to prawie całe światło: przy nowym malowidle dodać ciche lampy (`lamp(...)`) i świece w `gen_scenes_2.py`.
- Poświaty i karty mgły (`OPAir`) biorą się z układu lampionów, więc nowe ulice mają je same: 922 poświaty i 150 kart na całej mapie.
- Dach wyższego domu schodzi szczytem do niższego sąsiada (`OPDress.cpp`, wpisy `OPDRESS roof dropped`); wcześniej wisiał w powietrzu.
- Niższe skrzynie w site'ach próbowane i wycofane: otwierały linie wzroku do 61 m (`-OPMapCheck` nie przechodził), a wygranych ataku nie zmieniały.
- Deathmatch: odległości odrodzeń zostają. Jeden mecz: 251 odrodzeń, najbliższy wróg średnio 35,1 m, najmniej 23,2 m, 0 odrodzeń na widoku i 0 bliżej niż 14 m. Mecz kończy czas (600 s, najlepszy 29 z 40 zabójstw).
- `-OPSurfCheck` dalej nie przechodzi (tak samo jak w v0.7.1): pary płaszczyzn w tym samym miejscu, głównie szczyty narożników i osłony przy drzwiach.
- Tabele z polami układu 1 zawsze przez `OPMapRemap`. Pominięta była tabela dużych osłon w `OPCover.cpp` (bęben, wóz, kotwica, regały, szafa): na mapie 2 zniknęły, naprawione.
- Pole osłony, z którego rośnie drzewo (`OPCover::HasTree`), jest rysowane jako donica, niezależnie od rodzaju osłony; wcześniej oliwka stała na belach albo beczkach.

## Boty na mapie 2 (600 rund, 25.12.2026, zachowanie botów z v0.7.1)

- Atak wygrywa 53,5% (A 52,8%, B 54,6%), zakleszczeń 0, rund zakończonych czasem 0, średnia runda 69 s. Mecze po 60 rund różnią się mocno (43–63%), więc jeden mecz nic nie mówi.
- Wcześniejsze serie na tym samym układzie: 57,7% (300 rund) i 62,2% (180 rund). Logika rund się między nimi nie zmieniła.
- Bomba podłożona w 92% rund (stara mapa 62–73%); po podłożeniu atak wygrywa 57%. Zostaje wtedy 61 s rundy (mediana), a przy rozbrojeniu 7,8 s do wybuchu.
- Schodki w 36% rund, Taras przez atak w 14,5% (obrona w każdej rundzie), Przesmyk 2,3%, Warsztat 0,8%.
- Próby strojenia (po 41–120 rund: miejsca z widokiem na środek site'u, rozstawienie szersze, bliższy mid, brak obrońcy na midzie, wcześniejsze wezwanie, niższe skrzynie) dawały 59–73%, wszystkie wycofane.
