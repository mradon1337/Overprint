# Detale (gałąź `detale`) – etap 2: duże kształty

Stan: raport pośredni, rynek (`v_rynek_w`) i dziedziniec A. Reszta mapy korzysta z tego samego kodu, ale NIE była jeszcze oglądana po zdjęciach.

## Podział pracy
Zużycie ścian i podłóg (łaty, zacieki, ścieżki, strefy przy cokole) robi materiał (gałąź `sciany`). Tu usunięto meshe `patch*`, `stain*`, `wall_anchor_a`, pasy mchu, łatane płyty, wydeptane pasy.
Moja część: duże bryły czytelne z 20–40 m.

## Kompozycje fasad (OPDressDetail.cpp, sekcja A0)
Na jednostkę ściany (Len ≥ 250, nie niska, nie ściana ze znakiem A/B) wybierana jest JEDNA kompozycja (druga tylko przy Len ≥ 650), kolejność losowana wagami grupy:
0 wykusz + markiza, 1 galeria + sznur z praniem przez uliczkę, 2 ślepe arkady, 3 pilastry + okna lancetowe, 4 witryna sklepu (markiza + tabliczka), 5 drzwi klatki z daszkiem i lampą, 6 kratownica pod pnącza, 7 fryz malowany + okno okrągłe.
Kompozycja może wyrzucić okna ze swojego odcinka (`FPlan.Blocked`, każde piętro). Losowe `window_e/f` usunięto. Nic na `w`, `k`, znakach A/B.

## Nad uliczkami (Floor → OPDetailLaneAndHeaps)
Sznury z praniem, kable z latarniami, żagle: wszystko > 3 m, rozpięte między ścianami o wysokości ≥ 4,8 m, 2,5–6,5 m szerokości, nie przy site'ach, bez kolizji.
Kupki (`cluster_a/b`, jeden mesh, ≤ 66 cm wysokości, bez kolizji) w ślepych zaułkach i ciasnych narożnikach, nie przy site'ach.

## Dachy
`OPDressDetail::Roof`: lukarny (`dormer_a`) i anteny (`aerial_a`) na dachach dwuspadowych.

## Budżet draw calli
Usunięte z detalu typy o złym stosunku kosztu do efektu (lista `DroppedDetail` w OPDress.cpp): tile_pic_*, plaque_a, cable_run_a, bracket_pot_a, tie_rod_a, flue_*, skirt_stones_*, rubble_a, bucket_a, crate_e/f, tarp_a, pipe_h_a, gutter/drain_stone. (`wall_lamp` zostaje: należy do bazowego dressingu.)
Pomiar (`-OPPerf`, bez/z `-OPNoDetail`, draw calls mediana): `v_rynek_w` 1449 → 1593 (+144), `v_along_e` 932 → 1032 (+100), `v_siteA_att` bez przyrostu (637 vs 650, szum widoku). GPU jest zaszumiony (inne agenty na karcie), draw calls stabilne.

## Testy
`-OPDressCheck` PASS (6497 sztuk, 0 naruszeń) wraz z nowym testem pokrycia: żaden element detalu na ścianie nie dotyka `w` ani `k` (przy ścianie). `-OPMapCheck` PASS.
Statystyki kompozycji: log `OPDETSTAT`.

## Zdjęcia (tylko Saved/Keep)
`Saved/Keep/detale_s2_przed_*` (bez detalu) i `detale_s2_po_*`.
