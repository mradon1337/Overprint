# Zestaw modeli: tabela elementów (generowana przez Scripts/make_kit.py)

| Nazwa | Grupa | Rozmiar X×Y×Z (cm) | Trójkąty LOD0/1/2 | Kolizja (pół-rozmiary) | Tagi | Uwagi |
|---|---|---|---|---|---|---|
| cornice_a | arch | 100×23×36 | 160/64/24 | - | wall,trim | plain moulded cornice, 100 cm run, 36 cm high, 23 proud |
| cornice_b | arch | 100×23×36 | 1600/640/240 | - | wall,trim | cornice with dentils |
| cornice_c | arch | 100×23×36 | 336/134/50 | - | wall,trim | cornice with scroll brackets every 50 cm |
| string_course | arch | 100×6×14 | 52/24 | - | wall,trim | thin band, 14 high |
| plinth_a | arch | 100×8×58 | 450/180/67 | - | wall,trim | stone plinth 60 high from irregular blocks, 8 proud |
| plinth_b | arch | 100×7×45 | 52/24 | - | wall,trim | smooth rendered plinth 45 high with stone cap, 5 proud |
| quoin_corner_400 | arch | 65×63×400 | 1692/675/253 | - | wall,corner | outside corner quoins 4 m; corner edge at the origin, walls at x<=0 and y<=0, stones 4.5 proud |
| quoin_corner_400b | arch | 65×63×400 | 1692/676/252 | - | wall,corner | darker variant |
| pilaster_a | arch | 48×18×398 | 496/198/74 | - | wall,trim | smooth pilaster 4 m, 14 proud |
| pilaster_b | arch | 48×18×398 | 1260/504/188 | - | wall,trim | fluted pilaster |
| pilaster_c | arch | 48×18×398 | 1630/652/244 | - | wall,trim | rusticated pilaster |
| column_300 | arch | 68×68×300 | 3216/1286/771 | c(0,0,150) e(26,26,150) | column,wall | free-standing column 3 m, lathe with entasis |
| column_400 | arch | 82×82×400 | 3216/1286/800 | c(0,0,200) e(30,30,200) | column,wall | free-standing column 4 m |
| arch_300 | arch | 390×110×399 | 1948/779/292 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 300 cm lane: opening 300 wide, springing at 190, intrados apex at 340, depth 104 (Y may be scaled 0.4..1) |
| arch_400 | arch | 490×110×399 | 1672/668/250 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 400 cm lane: opening 400 wide, springing at 150, intrados apex at 340, depth 104 (Y may be scaled 0.4..1) |
| arch_500 | arch | 590×110×399 | 2468/987/370 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 500 cm lane: opening 500 wide, springing at 255, intrados apex at 345, depth 104 (Y may be scaled 0.4..1) |
| arch_600 | arch | 690×110×399 | 2468/987/370 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 600 cm lane: opening 600 wide, springing at 235, intrados apex at 340, depth 104 (Y may be scaled 0.4..1) |
| window_a | arch | 121×18×174 | 1730/692/259 | - | wall,window | rectangular window with stone surround, 90x140 opening, sill and lintel with keystone |
| window_b | arch | 111×18×198 | 1752/700/261 | - | wall,window | arched window 80x170 |
| window_c | arch | 91×18×94 | 2000/799/299 | - | wall,window | small barred window 60x60 |
| window_d | arch | 161×18×174 | 1838/734/274 | - | wall,window | double window 130x140 |
| shutters_closed | arch | 91×7×140 | 2310/924/346 | - | wall,window | pair of louvred shutters closed over a 90x140 window, 6 proud |
| shutters_open | arch | 209×7×140 | 2580/1032/387 | - | wall,window | pair of louvred shutters open flat against the wall beside a 90 wide window |
| door_arch | arch | 203×20×399 | 4640/1856/695 | - | wall,door | arched plank door 120 wide in stone ring with iron straps |
| door_panel | arch | 180×20×250 | 1942/776/290 | - | wall,door | painted panel door 110x220 with stone pilasters and pediment |
| gate_iron | arch | 260×12×240 | 3250/1300/487 | - | wall,door | wrought iron double gate 200 wide, spear tops, scrolls |
| balcony_a | arch | 200×86×154 | 2232/892/334 | - | wall,balcony | balcony 200x80, slab on corbels, wrought-iron railing 100 high; place at z>=280 |
| awning_a | arch | 256×132×65 | 1148/459/172 | - | wall,awning,life | striped awning 250x130 on iron arms; attach at z>=285 so that the lower edge stays above 2.5 m |
| wall_lamp | arch | 16×40×37 | 814/324/122 | - | wall,lamp | iron bracket lantern with glass; emissive; place at z about 300 |
| drain_pipe | arch | 24×31×401 | 932/372/185 | - | wall,pipe | drain pipe 4 m with brackets and a hopper head, 9 proud |
| chimney_a | arch | 72×72×178 | 512/203/92 | - | roof,chimney | chimney stack 60x60x150 with stone cap and two clay pots (stands on a roof) |
| gable_wall | arch | 1014×46×281 | 608/243/90 | - | wall,roof | gable end 1000 wide, rise 266 (pitch 28 deg), 40 thick, rake trim; the base is at the wall top |
| roof_tiles | arch | 100×204×116 | 2238/895/335 | - | roof | barrel-tile roof plane 100 wide x 200 on the slope, pitch 28 degrees; the slope climbs along +Y (away from the eaves) |
| roof_tiles_b | arch | 100×204×116 | 2238/895/335 | - | roof | barrel-tile roof, lighter clay variant |
| roof_ridge | arch | 101×24×16 | 156/62/24 | - | roof | ridge cap, 100 long, 22 high |
| roof_eave | arch | 100×37×21 | 880/352/132 | - | roof,trim | eave: fascia board, rafter tails and a tile overhang, 100 long, 30 proud |
| lowwall_100 | arch | 106×44×99 | 666/266/98 | c(0,0,50) e(54,22,50) | cover,prop,wall | low wall 100 high, 100 long, 36 thick, stone cap; place end to end |
| lowwall_pier | arch | 58×60×129 | 552/220/82 | c(0,0,65) e(29,29,65) | cover,prop,wall | end pier 52x52x130 for the low wall |
| stairs_200x100 | arch | 200×152×115 | 1818/727/271 | - | stairs | stairs 200 wide, rise 100 in 5 steps, run 150 (30 per step), stone stringers; climbs along +Y |
| stairs_300x150 | arch | 300×242×165 | 2970/1187/445 | - | stairs | stairs 300 wide, rise 150 in 8 steps (18.75), run 240 |
| ramp_300x100 | arch | 300×301×124 | 686/274/102 | - | stairs,ramp | ramp 300 wide, rise 100 over run 300, stone kerbs; climbs along +Y |
| crate_a | arch | 100×100×100 | 1104/440/165 | c(0,0,50) e(50,50,50) | cover,prop | 100 cm shipping crate: boards, corner posts, lid battens |
| crate_b | arch | 120×60×66 | 938/374/140 | c(0,0,33) e(60,30,33) | cover,prop | low slatted crate 120x60x66 |
| crate_c | arch | 100×100×63 | 1038/415/336 | c(0,0,31) e(50,50,31) | cover,prop | open fruit crate 100x100x62 with lemons (ready-made decoration, no cover above 62) |
| crate_d | arch | 100×100×100 | 944/376/141 | c(0,0,50) e(50,50,50) | cover,prop | 100 cm crate with X braces and rope handles (variant of crate_a, same collision box) |
| barrel_a | arch | 72×72×95 | 2176/870/428 | c(0,0,47) e(34,34,47) | cover,prop | upright barrel 68x68x95, iron hoops |
| barrel_b | arch | 62×62×80 | 2176/870/417 | c(0,0,40) e(30,30,40) | cover,prop | smaller barrel 60x60x80 |
| barrel_lying | arch | 95×72×72 | 2356/942/431 | c(0,0,36) e(48,36,36) | cover,prop | barrel on its side on two wedges, 95 long |
| amphora_a | arch | 47×44×98 | 2140/856/548 | c(0,0,45) e(18,18,45) | prop,cover | amphora 90 high, standing on its pointed foot in a ring, with handles |
| amphora_b | arch | 56×56×72 | 1168/467/238 | c(0,0,35) e(22,22,35) | prop | round water jar 70 high |
| sacks_a | arch | 100×102×73 | 2688/1075/754 | c(22,-10,34) e(48,48,34) | prop,cover | pile of four grain sacks 130x120x80 |
| planks_stack | arch | 162×66×54 | 4050/1620/606 | c(0,0,28) e(80,30,28) | prop,cover | stack of boards on sleepers 160x60x58 |
| planter_stone | arch | 126×56×60 | 928/370/138 | c(0,0,30) e(60,25,30) | prop,cover | stone planter 120x50x60 with moulded rim and soil |
| fountain_round | arch | 316×314×272 | 6630/2652/1315 | c(0,0,40) e(150,150,40) | prop,cover,landmark | round fountain 300 diameter, basin 80 high, tiered column to 230, water surface |
| bench_a | arch | 176×53×89 | 1944/777/290 | c(0,0,22) e(90,22,22) | prop,cover | park bench 180x50x85 with iron ends and slatted seat/back |
| stall_market | arch | 208×108×253 | 5952/2380/1727 | c(0,0,50) e(100,50,50) | prop,cover,life | festival food stall 200x110: counter 100 high (cover), striped canopy above 215 with lanterns under it, steamer baskets, dumplings and skewers |
| cart_hand | arch | 259×199×58 | 3592/1436/538 | c(-10,0,52) e(80,40,30); c(-10,0,90) e(80,40,10) | prop,cover | two-wheel hand cart 220x110x110 with bed, side rails, shafts and wheels |
| kerb_stone_100 | arch | 99×20×18 | 108/43/24 | - | trim,floor | stone kerb 100 long, 20 wide, 18 high; floor trim, origin bottom centre of the front (y 0 .. 20) |
| step_edge_100 | arch | 99×32×8 | 58/24 | - | trim,floor,stairs | stone step nosing 100 x 32 x 8, anti-slip grooves; y 0 is the riser line |
| doorstep_120 | arch | 120×45×12 | 234/93/34 | - | trim,floor,door | doorstep 120 x 45 x 12: two stone steps worn in the middle |
| drain_cover_100 | arch | 100×40×4 | 182/72/27 | - | trim,floor | cast iron drain grate 100 x 40 x 4, flush with the floor |
| canal_cover_100 | arch | 99×39×8 | 214/85/32 | - | trim,floor | stone canal cover slab 100 x 40 x 6 with three slots and an iron lifting ring, flush with the floor |
| floor_medallion_400 | arch | 400×400×5 | 3440/1376/622 | - | trim,floor,landmark | round floor inlay D 400, 5 high: rings of stone and an eight-point star; origin centre |
| floor_border_100 | arch | 99×29×4 | 292/115/42 | - | trim,floor | floor border strip 100 x 30 x 3 with a row of diamond inlays |
| bollard_a | arch | 32×32×70 | 616/246/181 | c(0,0,35) e(15,15,35) | prop,cover | stone bollard 30 x 70 with iron band |
| well_a | arch | 156×138×293 | 1628/650/251 | c(0,0,45) e(62,62,45) | prop,cover,landmark | village well D 124 x 90 with timber frame, windlass and a little tiled roof from 2.6 m (frame posts are thin) |
| statue_pedestal | arch | 180×180×444 | 1570/627/257 | c(0,0,82) e(90,90,82); c(0,0,282) e(28,28,118) | prop,cover,landmark | statue on a stepped pedestal, 400 high: a robed figure raising a torch (stylised, no text) |
| market_tent_300 | arch | 303×303×366 | 1024/408/153 | c(-146,-146,128) e(4,4,128); c(146,-146,128) e(4,4,128); c(-146,146,128) e(4,4,128); c(146,146,128) e(4,4,128) | prop,awning,life | market tent 300 x 300: four poles, striped pyramid canopy whose lower edge stays at 2.5 m; nothing below hides a player |
| sign_bread | arch | 46×50×63 | 430/172/71 | - | wall,trim,sign | hanging shop sign with a loaf of bread (no text), bracket 45 proud; place at z about 280 |
| sign_fish | arch | 46×49×63 | 398/159/73 | - | wall,trim,sign | hanging shop sign with a fish (no text) |
| sign_key | arch | 46×49×63 | 998/399/149 | - | wall,trim,sign | hanging shop sign with a key (no text) |
| sign_scissors | arch | 46×49×63 | 946/378/173 | - | wall,trim,sign | hanging shop sign with scissors (no text) |
| wall_letter_A_200 | arch | 200×17×200 | 3428/1370/514 | - | wall,landmark,sign | enamel wall medallion D 200 with a big block letter A (tile ring, not text); centre at z 100, 14 proud; place at z about 200 |
| wall_letter_B_200 | arch | 200×17×200 | 3724/1489/558 | - | wall,landmark,sign | enamel wall medallion D 200 with a big block letter B (tile ring, not text); centre at z 100, 14 proud; place at z about 200 |
| wall_niche_a | arch | 94×19×134 | 1146/458/171 | - | wall,trim | arched wall niche 70 x 120 with a stone surround, shelf and a clay jar; 12 proud, the recess is painted inset |
| vent_grille_a | arch | 64×6×40 | 506/202/75 | - | wall,trim | ventilation grille 60 x 40 in a stone frame, 6 proud |
| electric_box_a | arch | 214×27×137 | 916/366/137 | - | wall,life | utility electric box 50 x 22 x 70 with conduit and two sagging cables; mount at z 140, cables span 200 to the right |
| frieze_tile_a | arch | 99×3×20 | 288/114/42 | - | wall,trim | frieze strip 100 x 20 x 3, tile/chalk pattern 1 of 3, flat on the wall (mount at z >= 250 or as a band at 100) |
| frieze_wave_b | arch | 99×4×20 | 640/255/96 | - | wall,trim | frieze strip 100 x 20 x 3, tile/chalk pattern 2 of 3, flat on the wall (mount at z >= 250 or as a band at 100) |
| frieze_check_c | arch | 99×3×20 | 324/128/47 | - | wall,trim | frieze strip 100 x 20 x 3, tile/chalk pattern 3 of 3, flat on the wall (mount at z >= 250 or as a band at 100) |
| shopfront_300 | arch | 300×48×340 | 3422/1367/512 | - | wall,window,door,life | shop front 300 wide, 340 high: big window 200 x 170 in a timber frame, hinged stall board 200 x 45 at 100, blank sign board above; 12 proud at the apron |
| bridge_arch_300 | arch | 390×118×781 | 2278/911/341 | c(0,0,590) e(184,46,190) | wall,arch,bridge | archway with a room above for a 300 cm lane: the arch module of arch_300 plus a closed upper storey z 400-760 with windows on both faces and a flat tiled terrace roof; depth 92, Y not scalable |
| bridge_arch_400 | arch | 490×118×781 | 2150/860/322 | c(0,0,590) e(234,46,190) | wall,arch,bridge | archway with a room above for a 400 cm lane: the arch module of arch_400 plus a closed upper storey z 400-760 with windows on both faces and a flat tiled terrace roof; depth 92, Y not scalable |
| bridge_arch_500 | arch | 590×118×781 | 2890/1155/433 | c(0,0,590) e(284,46,190) | wall,arch,bridge | archway with a room above for a 500 cm lane: the arch module of arch_500 plus a closed upper storey z 400-760 with windows on both faces and a flat tiled terrace roof; depth 92, Y not scalable |
| bridge_arch_600 | arch | 690×118×781 | 3038/1215/455 | c(0,0,590) e(334,46,190) | wall,arch,bridge | archway with a room above for a 600 cm lane: the arch module of arch_600 plus a closed upper storey z 400-760 with windows on both faces and a flat tiled terrace roof; depth 92, Y not scalable |
| tower_clock_1200 | arch | 320×320×1202 | 5866/2346/879 | c(0,0,600) e(160,160,600) | prop,landmark,tower | clock tower 320 x 320 x 1200: stone base, plaster shaft with quoins and slit windows, four clock faces, open belfry, pyramid roof with finial; the whole body is solid cover |
| tower_dome_1200 | arch | 448×448×1195 | 7140/2856/1071 | c(0,0,600) e(190,190,600) | prop,landmark,tower | dome tower D 380 x 1200: round shaft with string courses, balcony ring, windowed drum, patina-green ribbed dome, lantern and gilt ball; solid cover |
| lan_round | arch | 46×45×70 | 556/222/133 | - | lamp,life | round paper lantern d46, hangs from its origin, 66 long with tassel |
| lan_tall | arch | 30×30×88 | 460/184/120 | - | lamp,life | tall ribbed cylinder lantern d30, 80 long |
| lan_box | arch | 37×37×78 | 1544/616/230 | - | lamp,life | square frame lantern 34 x 34 x 52 with a little hipped roof |
| lan_string | arch | 200×13×31 | 528/211/144 | - | lamp,life | 200 cm sagging cord with six small paper lanterns, ends at z 0 (x -100 / +100) |
| lan_bracket | arch | 9×51×36 | 418/167/62 | - | wall,lamp | wall bracket for a hanging lantern: hook at y 48, z 0; plate on the wall |
| lan_post | arch | 24×61×340 | 372/148/55 | - | prop,lamp,life | festival post 330 high with a crossbar arm towards +Y (hook at y 45, z 300); stands against a wall |
| candles | arch | 34×22×30 | 510/260/260 | - | prop,lamp,life | cluster of floor candles on a tray, 34 x 24 x 26 |
| banner_fest | arch | 85×6×225 | 550/220/82 | - | wall,life | hanging cloth banner 62 x 220 with a moon emblem; origin at the rod, on the wall (y 0..6) |
| crate_cloth | arch | 103×69×40 | 126/49/24 | - | life | cloth thrown over a 100 cm crate: top and two hemmed flaps (origin at the crate's bottom centre); covers no more than the crate does |
| crate_seal | arch | 42×103×42 | 120/80/80 | - | life | paper festival seal pasted on the +Y and -Y faces of a 100 cm crate, with a short garland |
| sky_lantern | arch | 44×44×55 | 60/26 | - | life | flying sky lantern, far away only |
