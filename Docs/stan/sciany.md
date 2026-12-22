# Ściany i podłogi z materiału (gałąź `sciany`)

Bogactwo ścian i podłóg jest w materiałach, bez nowych draw calli i bez pracy na wątku gry.

## Gdzie co jest
- **Tynk domów**: `M_Kit_S0` (slot `Plaster*`, płyty ścienne z OPDress). Źródło: `Scripts/make_kit_materials.py`, blok `st == 0`.
- **Kamień**: `M_Kit_S1` (ten sam plik, `st == 1`). Kamień nie dostaje tintu tynku.
- **Podłoga ulic i placów**: `M_Kit_S8` (slot `Paving`, `st == 8`). Płyta skóry 0,6 cm z `DressFloors`.
- `M_Paint_S0/S1/S2` (`Scripts/make_materials.py`) to samo dla brył mapy pod spodem (nie zawsze widoczne).

## Co robi tynk (wszystko w przestrzeni świata, bez powtórzeń)
- 2–6 m: miękka zmiana jasności i odcienia (ciepły <-> chłodny, bez zieleni i fioletu), rozjaśniona góra.
- Dolny pas 0,55–1,25 m, nieregularna krawędź: ciepły szaro-beżowy brud (nie zielony).
- Detail: zacieki pod gzymsami (od 1,8 m w górę), duże plamy z odsłoniętą cegłą (0,8–2 m, tylko nisko do ok. 1 m
  i wysoko od ok. 2,3 m; poziom oczu 0,8–2 m jest spokojny), ok. 1/3 ścian bez plam (hash z tintu domu),
  naprawy o miękkich konturach, drobne odpryski tylko przy dużych plamach, rysy włosowe, ślady kielni.
- Wariant domu: hash z tintu instancji (custom data), więc kolory z `HouseColour` zostają czytelne.

## Przełącznik jakości
Parametr `Detail` (0/1). `OPPaint` (M_Paint) ustawia go z `OPLookLevel()`; `FOPKit::Material` zwraca dla poziomu 0 wspólną
instancję dynamiczną z `Detail = 0` (po jednej na slot). Detail = 0 pomija zacieki, plamy, naprawy, rysy, odpryski i pęknięcia płyt.
Test: `-OPLook=0`.

## Odtwarzanie
`bash Scripts/materials.sh` (M_Paint), `bash Scripts/kit.sh materials` (M_Kit). Skrót z przeglądem: `bash Scripts/rtour.sh <tag>`
(materiały + tour + arkusze `Saved/Tour/<tag>/sheet1.png`, `sheet2.png`). Pomiar A-B-A-B: `Scripts/perfwall.sh` (wymaga
`Saved/ab_old` i `Saved/ab_new` z kopiami plików Content przed i po).
