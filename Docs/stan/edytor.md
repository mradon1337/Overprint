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
- **Zmiana mapy**: układ 2 (134 x 120) działa od gałęzi `mapa150`: `OPMapEdit::ConvertLayout()` przelicza zapisy z układu 1 przez `OPMapRemap::World`. Przy następnej zmianie podnieść `LayoutVersion` i dopisać krok (pilnuje tego `static_assert`).
  Zanim cokolwiek zastąpi lub skasuje plik ze starszej mapy, jego kopia trafia do `moja_mapa.uklad1.json` (autozapis: `moja_mapa.autozapis.uklad1.json`).
  Każde położenie w pliku ma obok `podloga` (wysokość podłogi pod częścią na mapie, na której zapisano),
  więc po przeliczeniu część zostaje na tej samej wysokości nad podłogą.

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

## Klawisze (to samo pod H w edytorze)
- Kamera: prawy przycisk trzymany = rozglądanie, W A S D = lot, E / Q = góra / dół, kółko = prędkość, Shift = trzy razy szybciej, F = zaznaczone z bliska.
- Zaznaczanie: lewy przycisk, Shift + klik = kilka części, Esc = odznacz.
- Zmienianie: ciągnij część po podłodze lub ścianie, ciągnij strzałkę = jedna oś, 1 / 2 / 3 = przesuń / obróć / skaluj, strzałki i PgUp / PgDn = krok siatki,
  R i Shift+R = obrót, Ctrl+D lub Alt + ciągnij = kopia, Delete = usuń, Ctrl+Z / Ctrl+Y = cofnij / ponów.
- Reszta: G = siatka, T = przyciąganie do powierzchni, X = osie, L = kropki świateł, Tab = paleta, Ctrl+F = szukaj, U = ukryj interfejs, Ctrl+S = zapisz.

## Znane ograniczenia
- Podglądy w palecie mają własną białą lampę i własną ekspozycję (`TakePicture`). „Krążące ptaki” nie mają podglądu.
- Poświata `OPAir` idzie za lampionem (`OPLanterns::GlowOf`, `OPAir::Refresh`); jej kolor zależy od modelu lampionu, nie od zmienionego materiału.
- Światło lampionu na ścianach zmienia się dopiero po „Przelicz światło” albo zapisie.
- Części inne niż „osłona” nie mają kolizji, także te dodane z palety.
