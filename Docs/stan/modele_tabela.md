# Zestaw modeli: tabela elementów (generowana przez Scripts/make_kit.py)

| Nazwa | Grupa | Rozmiar X×Y×Z (cm) | Trójkąty LOD0/1/2 | Kolizja (pół-rozmiary) | Tagi | Uwagi |
|---|---|---|---|---|---|---|
| cornice_a | arch | 100×23×36 | 160/64/24 | - | wall,trim | plain moulded cornice, 100 cm run, 36 cm high, 23 proud |
| cornice_b | arch | 100×23×43 | 1024/409/153 | - | wall,trim | cornice with dentils |
| cornice_c | arch | 100×23×36 | 336/134/50 | - | wall,trim | cornice with scroll brackets every 50 cm |
| string_course | arch | 100×6×14 | 52/24 | - | wall,trim | thin band, 14 high |
| plinth_a | arch | 100×8×58 | 450/180/67 | - | wall,trim | stone plinth 60 high from irregular blocks, 8 proud |
| plinth_b | arch | 100×7×45 | 52/24 | - | wall,trim | smooth rendered plinth 45 high with stone cap, 5 proud |
| quoin_corner_400 | arch | 60×58×400 | 1692/675/253 | - | wall,corner | outside corner quoins 4 m; corner edge at the origin, walls at x<=0 and y<=0, stones 4.5 proud |
| quoin_corner_400b | arch | 60×58×400 | 1692/676/252 | - | wall,corner | darker variant |
| pilaster_a | arch | 48×18×398 | 496/198/74 | - | wall,trim | smooth pilaster 4 m, 14 proud |
| pilaster_b | arch | 48×18×398 | 1260/504/188 | - | wall,trim | fluted pilaster |
| pilaster_c | arch | 48×18×398 | 1630/652/244 | - | wall,trim | rusticated pilaster |
| column_300 | arch | 68×68×300 | 3216/1286/771 | c(0,0,150) e(26,26,150) | column,wall | free-standing column 3 m, lathe with entasis |
| column_400 | arch | 82×82×400 | 3216/1286/800 | c(0,0,200) e(30,30,200) | column,wall | free-standing column 4 m |
| arch_300 | arch | 390×110×399 | 1816/725/272 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 300 cm lane: opening 300 wide, springing at 190, intrados apex at 340, depth 104 (Y may be scaled 0.4..1) |
| arch_400 | arch | 490×110×399 | 1540/615/231 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 400 cm lane: opening 400 wide, springing at 150, intrados apex at 340, depth 104 (Y may be scaled 0.4..1) |
| arch_500 | arch | 590×110×399 | 2336/933/350 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 500 cm lane: opening 500 wide, springing at 255, intrados apex at 345, depth 104 (Y may be scaled 0.4..1) |
| arch_600 | arch | 690×110×399 | 2336/934/350 | - | wall,arch | arch module (ring + jambs + plaster fill up to 4 m) over a 600 cm lane: opening 600 wide, springing at 235, intrados apex at 340, depth 104 (Y may be scaled 0.4..1) |
| window_a | arch | 121×18×174 | 1730/692/259 | - | wall,window | rectangular window with stone surround, 90x140 opening, sill and lintel with keystone |
| window_b | arch | 111×18×198 | 1752/700/261 | - | wall,window | arched window 80x170 |
| window_c | arch | 91×18×94 | 2000/799/299 | - | wall,window | small barred window 60x60 |
| window_d | arch | 161×18×174 | 1838/734/274 | - | wall,window | double window 130x140 |
| shutters_closed | arch | 91×7×140 | 2310/924/346 | - | wall,window | pair of louvred shutters closed over a 90x140 window, 6 proud |
| shutters_open | arch | 209×7×140 | 2580/1032/387 | - | wall,window | pair of louvred shutters open flat against the wall beside a 90 wide window |
| door_arch | arch | 203×20×399 | 4508/1803/675 | - | wall,door | arched plank door 120 wide in stone ring with iron straps |
| door_panel | arch | 180×20×250 | 1942/776/291 | - | wall,door | painted panel door 110x220 with stone pilasters and pediment |
| gate_iron | arch | 260×11×240 | 3250/1300/487 | - | wall,door | wrought iron double gate 200 wide, spear tops, scrolls |
| balcony_a | arch | 200×86×154 | 8712/3484/3200 | - | wall,balcony | balcony 200x80, slab on corbels, wrought-iron railing 100 high; place at z>=280 |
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
| crate_a | arch | 99×101×102 | 3726/1490/558 | c(0,0,50) e(50,50,50) | cover,prop | 100 cm shipping crate: boards, corner posts, lid battens |
| crate_b | arch | 120×62×63 | 4206/1682/630 | c(0,0,33) e(60,30,33) | cover,prop | low slatted crate 120x60x66 |
| crate_c | arch | 100×100×62 | 4120/1648/1292 | c(0,0,31) e(50,50,31) | cover,prop | open fruit crate 100x100x62 with lemons (ready-made decoration, no cover above 62) |
| barrel_a | arch | 72×72×95 | 2176/870/428 | c(0,0,47) e(34,34,47) | cover,prop | upright barrel 68x68x95, iron hoops |
| barrel_b | arch | 62×62×80 | 2176/870/417 | c(0,0,40) e(30,30,40) | cover,prop | smaller barrel 60x60x80 |
| barrel_lying | arch | 95×72×72 | 2356/942/431 | c(0,0,36) e(48,36,36) | cover,prop | barrel on its side on two wedges, 95 long |
| amphora_a | arch | 47×44×98 | 2140/856/548 | c(0,0,45) e(18,18,45) | prop,cover | amphora 90 high, standing on its pointed foot in a ring, with handles |
| amphora_b | arch | 56×56×72 | 1168/467/238 | c(0,0,35) e(22,22,35) | prop | round water jar 70 high |
| sacks_a | arch | 100×102×73 | 2688/1075/754 | c(22,-10,34) e(48,48,34) | prop,cover | pile of four grain sacks 130x120x80 |
| planks_stack | arch | 162×66×54 | 4050/1620/606 | c(0,0,28) e(80,30,28) | prop,cover | stack of boards on sleepers 160x60x58 |
| planter_stone | arch | 126×56×60 | 928/370/138 | c(0,0,30) e(60,25,30) | prop,cover | stone planter 120x50x60 with moulded rim and soil |
| fountain_round | arch | 316×316×272 | 7040/2816/1594 | c(0,0,40) e(150,150,40) | prop,cover,landmark | round fountain 300 diameter, basin 80 high, tiered column to 230, water surface |
| bench_a | arch | 176×53×89 | 1944/777/290 | c(0,0,22) e(90,22,22) | prop,cover | park bench 180x50x85 with iron ends and slatted seat/back |
| stall_market | arch | 208×111×253 | 14356/5742/3880 | c(0,0,50) e(100,50,50) | prop,cover,life | market stall 200x110: counter 100 high (cover), canopy above 215, crates of fruit on top |
| cart_hand | arch | 257×199×63 | 8380/3352/1257 | c(-10,0,52) e(80,40,30); c(-10,0,90) e(80,40,10) | prop,cover | two-wheel hand cart 220x110x110 with bed, side rails, shafts and wheels |
