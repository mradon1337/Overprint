# Edytor mapy w grze (gałąź `edytor`)

Menu główne > **Edytor mapy**. Działa też w spakowanej grze, bez Unreala. Mapę dalej budują generatory (OPDress, OPDressNature, OPLanterns);
zapis gracza nakłada się na ich wynik.

## Pliki
| Plik | Co robi |
| --- | --- |
| `OPMapEdit` | dane, plik JSON, dopasowanie wpisów do części, osłony (kształt, przenoszenie części razem z osłoną) |
| `OPMapCovers.cpp` | część `AOPMap`: osłony w siatce, kolizja, sprawdzenie przejść, wysłanie zapisu hosta do klientów |
| `OPMapEditor.cpp` / `OPMapEditorUi.cpp` | kamera, zaznaczanie, przesuwanie, cofanie, paleta / rysowanie paneli |
| `OPMapEditorTest.cpp` | `-OPEditTest`, `-OPEditShots` (tylko wersje deweloperskie) |
| `OPMapNames` | polskie nazwy części, kategorie, materiały i kolory (bez różu i magenty) |

Haczyki w generatorach: `OPMapEdit::Pass(warstwa, części)` tuż przed utworzeniem komponentów. Bez zapisu `Active()` jest fałszem i nic z tego
nie działa: żadnego Ticka, żadnych dodatkowych komponentów.

## Zapis
- `Saved/Mapy/moja_mapa.json` w folderze gry; obok `.poprzednia.json` (poprzedni zapis), `.autozapis.json` (niezapisane zmiany),
  `.przed_przywroceniem.json` (po „Oryginał”). Wyłącznik: Ustawienia > Obraz > „Moja wersja mapy (z edytora)”.
- Tożsamość części = nazwa + miejsce z generatora. Wpis bierze najbliższą część tej nazwy do 60 cm. Niedopasowane wpisy zostają w pliku
  (`niedopasowane`), są w logu (`OPMAPEDIT`) i w edytorze.
- **Zmiana mapy (`mapa150`)**: podnieść `OPMapEdit::LayoutVersion` i dopisać przeliczenie w `OPMapEdit::ConvertLayout()`. To jedyne takie miejsce.

## Osłony (skrzynie, stragany, donice)
- Osłona to grupa stykających się pól `c`/`C`/`F`. Rusza się co metr i co 90 stopni, wszystko, co w niej stoi, jedzie razem.
- Generatory zawsze widzą oryginalną siatkę (`UseOriginalGrid`), dopiero po ubraniu mapy siatka jest zmieniana (`FinishCovers`), potem kolizja i światło.
- `AOPMap::SetCovers` odmawia: ściana, inna osłona, zniszczalna ściana, rampa, start graczy, punkt trasy, zamknięte przejście.
- Osłony z pliku, które nie mieszczą się na mapie, są odrzucane razem ze swoim wyglądem (żadnych skrzyń bez kolizji).

## Sieć
Host wysyła swój zapis raz, przy dołączaniu (`AOPMap::NetEdits`, spakowany, najwyżej 48 KB). Klient buduje mapę dopiero w `PostNetInit`,
z zapisu hosta; własnego pliku nie używa. Gdy zapis jest za duży, klient dostaje same osłony, a ozdoby widzi oryginalne.

## Sprawdzanie
`UnrealEditor Overprint.uproject "/Engine/Maps/Entry?Bots=0?Edit=1" -game -nullrhi -OPEditTest -OPMapFile=test_edytora` i `OPEDITTEST RESULT` w logu.
`-OPMapFile=` jest po to, żeby test nie ruszał pliku gracza.
