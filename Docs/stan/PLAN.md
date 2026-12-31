# Stan i plan (31.12.2026)

Zacznij tutaj. Szczegóły obszarów są w tym folderze (`siec.md`, `mapa.md`, `postacie.md`, `ustawienia.md`, `swiatlo.md`, `efekty.md`, `znaki.md`). Wtyczka do edytora: `../unreal-mcp.md`.

## Gałęzie
| Gałąź | Kopia robocza | Stan |
| --- | --- | --- |
| `main` | `D:\Overprint` (zwykle otwarta jest gałąź robocza) | ostatnia wersja wydana graczowi |
| `scalanie` | `D:\Overprint` | v0.9.0: większa mapa, boty na czas, napis o upuszczonej bombie, grafika 2 etap C, zegar obrazu innych graczy, detale mapy |
| `grafika2` | `Saved/Wk_styl` | etap C scalony 31.12.2026, razem z poprawką przeciągania okna w edytorze |
| `mapa_detale` | `Saved/Wk_modele` | scalone 31.12.2026: błędy detali na większej mapie; `detal3` scalone 25.12.2026 |
| `postacie7` | `Saved/Wk_postacie` | bez peleryn scalone (v0.7.1); przenikanie ubrań w toku |
| `odrzut` | `Saved/Wk_naprawa` | scalone 25.12.2026 (v0.7.1) |
| `boty9` | `Saved/Wk_boty` | scalone 31.12.2026: atak nie przegrywa na czas (`boty.md`) |
| `edytor` | `Saved/Wk_ubranie` | scalone 27.12.2026 (v0.8.0) |
| `mapa150` | `Saved/Wk_mapa` | scalone 31.12.2026: mapa 134 x 119 m (`mapa.md`) |
| `migawki` | `Saved/Wk_postacie` | scalone 31.12.2026: zegar obrazu innych graczy (`siec.md`) |
| `boty6`, `bledy` | `Wk_boty`, `Wk_ubranie` | scalone 24.12.2026 |
| `mapa_a`, `mapa_b`, `swiatlo_noc` | `Saved/Wk_ubranie`, `Wk_modele`, `Wk_styl` | scalone 23.12.2026, kopie wolne |
| `boty4`, `glowa`, `sklep`, `mapa_c` (w `Wk_modele`) | `Saved/Wk_boty`, `Wk_postacie`, `Wk_naprawa` | scalone, kopie wolne |
| `detal_sciany`, `detal_oslony` | `Saved/Wk_modele`, `Saved/Wk_ubranie` | scalone 23.12.2026 (v0.6.0), kopie wolne |
| `bieg`, `postacie5`, `boty5`, `porzadki`, `detal2` | `Wk_postacie`, `Wk_boty`, `Wk_naprawa`, `Wk_modele` | scalone 23.12.2026 (v0.7.0), kopie wolne |

Ozdoby stron mapy: strona A powstaje ze skryptu `Scripts/gen_scenes_a.py` (nie edytować `OPDressScenes_A.inc` ręcznie), strona B z `OPDressScenes_B.inc`, malowidła i pasy z `Scripts/gen_scenes_d.py` (`OPDressScenes_D.inc`). Osłony: `OPCover.cpp`, `Scripts/make_cover_kit.py`, `make_cover_materials.py`. Lampiony: `OPLanterns_A.inc`, `OPLanterns_B.inc`.
Pomiar kosztu samej strony B: `-OPNoB`. Porównanie dwóch paczek na zmianę: `OLD=<folder paczki> bash Scripts/perfab_paczki.sh <rundy> <wynik.txt> <kamery...>`.

## Wydawanie wersji
1. `bash Scripts/wydaj_pk.sh scalanie`: paczka do `Dist_test`, test koła, mecz botów. Ze zrzutami: `bash Scripts/pktest.sh origin/scalanie Dist_test <nazwa>`.
2. Przestawić `main` na `scalanie`, przygotować `Saved/Release/opis-vX.Y.Z.md`.
3. `bash Scripts/wydaj.sh vX.Y.Z "opis"`: ZIP z licencją, rozpakowanie i próba, `publish.sh`, `gh release create`, kopia do `Dist` (gdy gra nie działa).

`package.sh` buduje domyślnie bieżący commit `D:\Overprint` i kończy się błędem, gdy cook albo `Scripts/package_check.sh` (program, kontenery, każdy zasób z `Content/`) nie przejdzie.
`publish.sh` wysyła tylko to, co obejmuje `Scripts/publish_lista.txt`; lista plików Epica (`EPIC`) działa jak dotąd. Nowy folder w repozytorium trzeba dopisać do listy.

Paczka Shipping (nie włączona): cel `Overprint Win64 Shipping` kompiluje się (program 175 MB zamiast 345 MB), `package.sh Shipping` go zbuduje, samej paczki nie próbowano.
Stracilibyśmy konsolę, przełączniki testowe `-OP...` i logi (w silniku z launchera nie da się ich włączyć), a ustawienia i pamięć światła przeniosłyby się do
`%LOCALAPPDATA%\Overprint\Saved` (dotychczasowe ustawienia gracza nie zostaną wczytane, `wydaj.sh` musiałby przestać kopiować `Saved/OPLight`). `wydaj_pk.sh`, `wydaj.sh` i testy na paczce wymagają Development.

## Następne kroki
Zrobione po v0.5.0: sklep jako koło (`OPBuyWheel.h`, `OPHUDBuy.cpp`, ikony `Scripts/make_icons.py`, test `-OPWheelTest`), czytelne przeładowanie, ciężki pistolet, poziomy botów co ok. 67 %, kolorowe fronty w zakątkach (v0.5.1, v0.5.2); 12 modeli osłon, malowane ściany do zniszczenia, 11 malowideł, komplet drogowskazów (v0.6.0); głowa w miejscu pola trafienia, sylwetki drużyn, sprzątanie pamięci w czasie zakupów, atak botów razem (v0.7.0).
0. **v0.7.1 wydana 25.12.2026** (paczka z beea20f). Koszt nowego wyglądu wobec v0.7.0 w 1440p na Wysokich: od -0,09 do +0,09 ms na klatkę w 8 miejscach (jedna runda; drugą i pomiar w meczu przerwano na prośbę użytkownika, do powtórzenia przy v0.8.0).
   Zostało z tej wersji: 62 pary nakładających się powierzchni z `-OPSurfCheck`, naramienniki obrońcy przebijają świecące listwy, próby sieci gałęzi `migawki`.
   **v0.8.0 wydana 27.12.2026** z tym, co było gotowe (decyzja użytkownika): deathmatch, ćwiczenie odrzutu, stroje postaci, grafika 2 etapy A i B, edytor mapy.
   Sieci i płynności przed wydaniem nie sprawdzano (prośba użytkownika, „potem”): powtórzyć test sieci deathmatchu (korekty ok. 55 cm na zajętym komputerze, `dm.md`) i pomiar FPS wobec v0.7.1.
   **v0.9.0:** mapa większa o 50% (`mapa150`), grafika 2 etap C (`grafika2`), boty na czas (`boty9`), błędy detali na większej mapie
   (rozmazane deski w Kantorze i przy szewcu, płaskie dzbany i świeczki w niszach, szyld obok wysięgnika, chorągiew i pilaster na plamie cegieł, prześwit w kratce, wspólne płaszczyzny; narzędzie do błędów tekstur), przeliczenie zapisu edytora (`LayoutVersion`).
   Zrobione też: przeciągane okno trzyma się swojej ściany, zegar obrazu innych graczy z czasu rzeczywistego (`siec.md`).
   Boty na nowej mapie (300 rund, 5 ziaren): atak wygrywa 50,3 %, 2 rundy skończone czasem, runda średnio 65,7 s.
   Pułapka: spakowana gra nie zachowuje wielkości liter w `FName`, nazwy z `ToString()` porównywać bez względu na wielkość (było: `OPKitFind`, znikały plakaty i pranie).
1. Uwagi po graniu w v0.7.0 (czułość wskaźnika w kole: `FOPBuyWheel::Reach` i `Dead`).
2. Głowa a pole trafienia (v0.7.0, paczka, PktLag 60, p95): równy bieg 1–2 cm, skok 2 cm, zmiana kucania 3–5 cm. Zostają pojedyncze spóźnione migawki, gdy przesunięte jest całe ciało. Bieg z bliska nieoceniony przez gracza.
3. Postacie: z przodu na 35 m drużyny nadal odróżnia głównie kolor.
4. Mapa: puste są zielona ściana przy Rynku (`s2_h`) i koniec Placu (`v_plac`), kreda na bruku ledwo widoczna. Boty: rzadko mszczą się za kolegę (18–21 %), ostatni bot nie gra na czas ani nie oszczędza broni, plany split i wolny podkładają w ok. 50 % rund.
5. Z paczki 5 (porządki) zostało: testy i studio w plikach, których wtedy nie można było ruszać (`OPView.cpp` studio postaci i broni, `OPCharacter.cpp`, `OPBot*`, `OPDress*`, `OPKit*`, `OPLanterns*`, `OPCover*`, `OPWeapon*`, `OPAnim*`, `OPHeadModel*`), oraz decyzja o paczce Shipping.
6. Płynność: klatka rozpoczęcia rundy (pojawienie się 10 postaci) trwa 10–12 ms na wątku gry, w czasie zakupów.

## Czekamy na użytkownika
- Ocena ruchu, nowego powrotu odrzutu, strzelania i dźwięków. (Obraz w 1440p: na ten moment w porządku, 22.12. Dalej według planu, zmiany po graniu.)
- Próba przez internet z drugą osobą (UDP 7777 na routerze).

## Pułapki
- Pomiar GPU bez okna waha się o 1 ms przez zmiany taktowania karty; porównywać na zmianę i patrzeć na minima.
- Pierwszy start z czystego ZIP-a przygotowuje ok. 2000 stanów grafiki: 70–120 s na zajętym komputerze. Limit ekranu ładowania podniesiony do 300 s (po v0.3.0).
- Obcy, otwarty edytor blokuje budowanie przez Live Coding: skrypty używają `-NoHotReloadFromIDE`, gra testowa `-NoLiveCoding`.
- `-OPFrameLog[=ms]` spisuje klatki dłuższe niż 8 ms po ekranie ładowania, z czasami wątków, PSO, GC, ładowaniami i spawnami (`OPFRAME`). Stany grafiki z nazwą przejścia: `-LogCmds="LogPSOHitching Verbose" -dpcvars=r.PSO.RuntimeCreationHitchThreshold=-1`.
- `-OPDressCheck` kończy grę po sprawdzeniu, więc zdjęcia (`-OPTour`) robić osobno. Wynik `-OPMapCheck` pojawia się tylko razem z `-OPWatch`.
- Nazwy postaci (`OPCharacter_3`) są inne u klienta i na serwerze; w logach parować po położeniu.
- Wyniki sieci i FPS z obciążonego komputera nic nie znaczą. Regułę odrzucania biegów ustalić przed testem.
- `Scripts/package.sh` odłącza `Saved/PackSrc` od gałęzi; przed poprawką w kopii wróć na gałąź.
- Pola tylko z edytora (np. `MipGenSettings`) psują paczkę; budować też cel `Overprint`.
- SkyLight nic nie daje w tym ustawieniu; nowe materiały mają wołać `mat_light.lit_color` (`Scripts/mat_light.py`).
- Odcień tynku domów nie może trafić na kamień (łuki robią się fioletowe).
- Tekst na Canvasie wymaga `UFont`; sam font Slate jest po cichu pomijany.
- Wydajność ozdób (zmierzone 23.12.2026): małe grupy instancji (8–11 m) są tańsze niż duże, bo procesor pomija całe grupy za ścianami; łączenie rzadkich elementów w jedną grupę na mapę pogarsza wynik. `-OPCompStat` wypisuje grupy i wywołania rysowania.
- `M_Breakable` ma 1513 instrukcji, ale ściana na cały ekran kosztuje tylko 0,05 ms GPU w 1440p (`-OPPerfCam=brk1m`, stary wygląd: `-OPOldBreak`).
- Zdjęcia na niskich ustawieniach: `-ini:GameUserSettings:[Overprint]:Preset=0,[Overprint]:RenderScale=75,...` (zrobić kopię `GameUserSettings.ini`).
- Pomiar etapów klatki w paczce: `-csvCaptureFrames=9000 -csvGpuStats -dpcvars=r.GPUCsvStatsEnabled=1` (w edytorze plik CSV nie powstaje).
- Każdy nowy plik zrobiony z modeli Epica (także przerobiony) dopisać do `EPIC` w `Scripts/publish.sh`. Siatki `Characters/Team` mają pod zbroją ciało Manny.
