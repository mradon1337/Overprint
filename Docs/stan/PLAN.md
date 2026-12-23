# Stan i plan (23.12.2026)

Zacznij tutaj. Szczegóły obszarów są w tym folderze (`siec.md`, `mapa.md`, `postacie.md`, `ustawienia.md`, `swiatlo.md`, `efekty.md`, `znaki.md`). Wtyczka do edytora: `../unreal-mcp.md`.

## Gałęzie
| Gałąź | Kopia robocza | Stan |
| --- | --- | --- |
| `main` | `D:\Overprint` (zwykle otwarta jest gałąź robocza) | ostatnia wersja wydana graczowi |
| `mapa_noc` = `scalanie` | `D:\Overprint` | wszystko sprawdzone: styl nocy na całej mapie, postacie i bronie, interfejs, boty; stąd v0.5.0 |
| `mapa_a`, `mapa_b`, `swiatlo_noc` | `Saved/Wk_ubranie`, `Wk_modele`, `Wk_styl` | scalone 23.12.2026, kopie wolne |
| `boty3`, `postacie`, `naprawa` | `Saved/Wk_boty`, `Wk_postacie`, `Wk_naprawa` | scalone, kopie wolne |

Ozdoby stron mapy: strona A powstaje ze skryptu `Scripts/gen_scenes_a.py` (nie edytować `OPDressScenes_A.inc` ręcznie), strona B z `OPDressScenes_B.inc`. Lampiony: `OPLanterns_A.inc`, `OPLanterns_B.inc`.
Pomiar kosztu samej strony B: `-OPNoB`. Porównanie dwóch paczek na zmianę: `Saved/perfab.sh` (poza repozytorium).

## Wydawanie wersji
1. `bash Saved/pktest.sh origin/scalanie Dist_test <nazwa>` (paczka i mecz botów), obejrzeć zrzuty.
2. Skopiować do `Dist` (gdy gra nie działa), z pamięcią światła `Saved/OPLight`, bez reszty `Saved`.
3. `main` na `scalanie`, `bash Scripts/publish.sh vX.Y.Z "opis"`, ZIP z `Docs/wydanie/LICENCJA.txt`, rozpakować i uruchomić, `gh release create`.

## Następne kroki
1. Uwagi po graniu w v0.5.0.
2. Słabe punkty postaci: słabo widoczne przeładowanie, podobne pistolety, sylwetki drużyn trudne do odróżnienia z 35 m (kolor pomaga).
3. Boty: poziom trudny za mocny wobec normalnego (78:2 rund), zacięcie przy rogu skrzyni koło pola 84,68.
4. Mapa: Kantor, Podwórze B i Pasaż B są jeszcze chłodne i puste, Przejazd ma duże gładkie ściany, powtarzają się nisze.
5. Paczka 5 z `Docs/rewizja/LISTA.md` (porządki w kodzie). Pięć stanów grafiki (PSO) powstaje dopiero w pierwszej rundzie. Brakuje 4 z 16 drogowskazów.

## Czekamy na użytkownika
- Ocena ruchu, nowego powrotu odrzutu, strzelania i dźwięków. (Obraz w 1440p: na ten moment w porządku, 22.12. Dalej według planu, zmiany po graniu.)
- Próba przez internet z drugą osobą (UDP 7777 na routerze).

## Pułapki
- Pomiar GPU bez okna waha się o 1 ms przez zmiany taktowania karty; porównywać na zmianę i patrzeć na minima.
- Pierwszy start z czystego ZIP-a przygotowuje ok. 2000 stanów grafiki: 70–120 s na zajętym komputerze. Limit ekranu ładowania podniesiony do 300 s (po v0.3.0).
- Obcy, otwarty edytor blokuje budowanie przez Live Coding: skrypty używają `-NoHotReloadFromIDE`, gra testowa `-NoLiveCoding`.
- `-OPDressCheck` kończy grę po sprawdzeniu, więc zdjęcia (`-OPTour`) robić osobno. Wynik `-OPMapCheck` pojawia się tylko razem z `-OPWatch`.
- Nazwy postaci (`OPCharacter_3`) są inne u klienta i na serwerze; w logach parować po położeniu.
- Wyniki sieci i FPS z obciążonego komputera nic nie znaczą. Regułę odrzucania biegów ustalić przed testem.
- `Scripts/package.sh` odłącza `Saved/PackSrc` od gałęzi; przed poprawką w kopii wróć na gałąź.
- Pola tylko z edytora (np. `MipGenSettings`) psują paczkę; budować też cel `Overprint`.
- SkyLight nic nie daje w tym ustawieniu; nowe materiały mają wołać `mat_light.lit_color` (`Scripts/mat_light.py`).
- Odcień tynku domów nie może trafić na kamień (łuki robią się fioletowe).
- Tekst na Canvasie wymaga `UFont`; sam font Slate jest po cichu pomijany.
- Wydajność ozdób (zmierzone 23.12.2026): małe grupy instancji (8–11 m) są tańsze niż duże, bo procesor pomija całe grupy za ścianami; łączenie rzadkich elementów w jedną grupę na mapę pogarsza wynik. `-OPCompStat` wypisuje grupy i wywołania rysowania.
- Pomiar etapów klatki w paczce: `-csvCaptureFrames=9000 -csvGpuStats -dpcvars=r.GPUCsvStatsEnabled=1` (w edytorze plik CSV nie powstaje).
- Każdy nowy plik zrobiony z modeli Epica (także przerobiony) dopisać do `EPIC` w `Scripts/publish.sh`. Siatki `Characters/Team` mają pod zbroją ciało Manny.
