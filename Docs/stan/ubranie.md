# Stan: ubranie miasta (gałąź `ubranie`, 22.12.2026)

Całość w `Source/Overprint/OPDress.h/.cpp`, wołane jednym hookiem z `AOPEnv::Decorate()` (`OPDress::Build`). Stały seed, zero Ticka, zero kolizji dekoracji.
Siatka, kolizja i czasy dojścia bez zmian. `-OPNoDress` wyłącza ubranie (zdjęcia „przed”).

## Zasady kompozycji
- Fasada: cokół, tynk w kolorze domu (sąsiedzi różni, spokojne barwy per strefa), pilastry/ciosy na granicach domów i rogach, okna/drzwi/okiennice/balkony/markizy z gniazd, gzyms, dach z dachówką, tarasy.
- Strefa 0,5–2 m spokojna: nic głębiej niż 15 cm poza komórkami osłon (sprawdza `-OPDressCheck`). Wiszące rzeczy tylko powyżej 2,6 m.
- Osłony = ta sama objętość co kolizja (skrzynie, beczki w klatce, stragany, donice, namioty, studnie).
- Podłogi: nakładka 6 mm per obszar (bruk, płyty, terakota, drewno), cokoliki, kratki, pomarańczowy znak pod ścianami do zniszczenia, duże A/B na placach i tablice A/B na dachach.
- Hooki zieleni: `rope` → Laundry_*/Bunting_*, `tree` → Olive/Cypress, donice → LemonPot/PotPlantA/FlowerBox; nieznane nazwy pomijane po cichu.

## Narzędzia
- `bash Scripts/buildwk.sh [Target]`, `bash Scripts/runwk.sh <s> <w> <h> <tag> <flagi>`, `bash Scripts/tourwk.sh <tag>` (38 widoków do `Saved/Tour/<tag>`), `bash Scripts/sheet.sh <tag> out.png <części nazw>`.
- `-OPDressCheck` (wejście, intruzja >15 cm, unoszenie, przecięcia otworów), `-OPPerf -OPPerfCam=<nazwa widoku>` (mediana GPU/gry, draw calls).
- Ustawienie „Szczegóły otoczenia” niskie/średnie/wysokie (Grafika): chowa tylko drobnicę (CMid/CSmall), nigdy osłon.

## Ryzyka scalenia
`OPEnv.cpp` (hook Build, TourViews, TickPerf), `OPMenu.cpp` (etykieta), `OPEnv.h` (Gts, Calls). Reszta to nowe pliki.

## Życzenia do zestawu modeli / niezrobione
- Nowe nazwy z `modele` (kerb, step_edge, wieże, bridge_arch, market_tent, well_a, medaliony, frieze, shopfront) scalone, ale jeszcze NIE użyte przez OPDress (fallbacki działają).
- Landmarki (wieża zegarowa A, kopuła B) nie ustawione; znacznik ramy przy ścianach `w`/`k` tylko jako znak na podłodze.
- Duże płaskie tynki bez detalu na długich murach; podłogi placów prześwietlone słońcem.
