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

## Stan po rundzie 6 (22.12.2026)
- Sprawdzenia: `-OPDressCheck` PASS (6422 elementów, 0 intruzji >15 cm, 0 unoszących, 0 przecięć), `-OPMapCheck` PASS, boty kończą rundę (`-OPWatch`), standalone `Overprint` buduje się.
- Zbudowanie: 10,5 tys. elementów -> 721 komponentów ISM, komponowanie ~12 ms, komponenty ~55-80 ms (budżet 300 ms).
- Koszt widoku `v_siteB_att` (1080p, RTX 4070 Ti, `Scripts/perfview.sh`, A-B-A-B; GPU współdzielone z innymi zadaniami, więc mediany są zaszumione, minima uczciwsze):
  GPU min 1,0 -> 1,6 ms (cicha maszyna, +0,6), mediana +4..7 ms przy obciążonym GPU; draw calls 200 -> 745 (limit 1500); wątek gry mediana +0,1..0,7 ms.
  Budżet +1,2 ms GPU w najgorszym widoku NIE jest potwierdzony: wymaga powtórzenia na wolnej maszynie. Dźwignie: cienie tylko dla dużych elementów (zrobione), mniej komponentów (większe kawałki 28 -> 40 m), LOD/dystans dachówki, scalenie okien.
- Plank „nad drzwiami” to zniszczalne ściany `w` (4 m, z mapy), nie ornament. Do ujednolicenia materiałem MI_Kit_WallPlank w AOPBreakable (poza zakresem ubrania).
- Jasne linie w łukach (`arch_*`): szczeliny w siatce zestawu (modele). Łuki są teraz deduplikowane w promieniu 6 m.
- Roślinność, pranie, wieńce, drzewa i panoramę przejmuje gałąź `zielen` (OPDressNature); haki rope/tree w OPDress.cpp zostają, można je zastąpić jednym wywołaniem.
- Skrypty: `Scripts/perfview.sh <widok> <pary>` (mój A-B), `Scripts/perfab.sh` (światło), `tourwk.sh`, `sheet.sh`, `buildwk.sh`, `runwk.sh`.
- Zdjęcia: `Saved/Keep/` (r2_*, r4_*, r6_*, przed: `Saved/Before`), pełne trasy `Saved/Tour/r1..r6`.

## Runda 7 (22.12.2026)
Zrobione: komponenty ISM 721 -> 616 (większe kawałki dla drobnicy/średnich, cull drobnicy 32 m, średnich 75 m); jaśniejsze skrzynie (+30 %, część malowana teal/kremowa); dach studni nachylony na zewnątrz (poprawiony obrót); płytki z fugami na terakocie, podłodze spawnu i garażu (Paving z tintem zamiast płaskich slotów); zniszczalne ściany dostały MI_Kit_WallPlank (OPBreakable, tylko materiał).
Nie zrobione / do sprawdzenia: smugi na tynku z bliska (nie zbadane, podejrzenie: UV sześcianu M_Kit przy nieuniform. skali, do przekazania modele); brak step_edge przy krawędziach wysokości; dziury w dachach; wieże zegar/kopuła, mosty, namioty rynku, posąg, spawn/garaż w środku; strzałki A/B w każdym punkcie decyzji; kolory średnie do OPLight; nettest.sh z ubraniem; pomiar draw calls z cieniami dla pięciu widoków.
