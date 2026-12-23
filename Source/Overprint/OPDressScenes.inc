// OPDressScenes.inc - hand-placed scenes (round 2 of the detail layer). Included by OPDressDetail.cpp. One line per piece.
//   Op:   K  kit piece on a wall   (x, y = cell coordinates of the point ON the wall surface, Face = yaw of the outward normal: 0 +X, 90 +Y, 180 -X, -90 -Y)
//         KF kit piece on the floor (x, y = cell coordinates of the origin, Face = plain yaw)
//         N  nature piece on a wall (as K)       NF nature piece on the floor (as KF)
//         RP rope between two points (nature piece Laundry_x / Lights_x / Bunting_x): x,y = start, Sx,Sy = end (cells), Z = height of the anchors (cm); scale and yaw are computed
//         FB ring of floor_border_100 around (x, y): Sx, Sy = half sizes in cm
//         R  remove base pieces whose name starts with Piece, within radius Sx (cm) of (x, y), origin z between Z and Yaw (cm above the floor)
//   Z:    cm above the floor of the open cell in front of the wall.   Yaw: extra yaw.   Sx,Sy,Sz: scale (Sy = depth for wall pieces).
//   Cls:  0 never hidden, 1 hidden at the lowest detail level, 2 hidden at levels 0 and 1.   Note: "corner" = small heap in a corner nobody walks through (max 60 cm deep, 70 cm high).
//   Rules (checked by -OPDressCheck, SceneCheck): below 2.6 m max 15 cm out of a wall; above it max 150 cm; corner heaps max 60 cm and 70 cm high.
struct FSceneLine { const TCHAR* Op; const TCHAR* Piece; float X, Y, Face, Z, Yaw, Sx, Sy, Sz; const TCHAR* Tint; int32 Cls; const TCHAR* Note; };
static const FSceneLine GSceneLines[] = {
	// ================================================================ SCENE 1: site A yard (camera v_dziedz)
	// --- long light wall, y = 25, x 52..63, faces -Y (yaw -90); floor 60
	{ TEXT("R"), TEXT("window"), 59.5f, 25.f, -90.f, 100.f, 300.f, 80.f, 1.f, 1.f, TEXT(""), 1, TEXT("ground window makes room for the shopfront") },
	{ TEXT("R"), TEXT("awning_a"), 57.5f, 25.f, -90.f, 250.f, 400.f, 400.f, 1.f, 1.f, TEXT(""), 1, TEXT("replaced by the deep awning") },
	{ TEXT("K"), TEXT("shopfront_300"), 59.5f, 25.f, -90.f, 0.f, 0.f, 1.f, 0.3f, 1.f, TEXT(""), 0, TEXT("shopfront") },
	{ TEXT("K"), TEXT("awning_b"), 57.5f, 25.f, -90.f, 345.f, 0.f, 2.9f, 1.6f, 1.f, TEXT("teal"), 0, TEXT("deep awning over door and shopfront") },
	{ TEXT("K"), TEXT("sign_bread"), 61.2f, 25.f, -90.f, 335.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("bakery sign") },
	{ TEXT("K"), TEXT("wall_lamp"), 55.2f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("lamp left of the door") },
	{ TEXT("NF"), TEXT("PotPlantA"), 55.6f, 24.72f, 0.f, 0.f, 0.f, 0.55f, 0.55f, 0.55f, TEXT(""), 1, TEXT("pot by the door") },
	{ TEXT("NF"), TEXT("PotPlantA"), 57.45f, 24.72f, 0.f, 0.f, 90.f, 0.55f, 0.55f, 0.55f, TEXT(""), 1, TEXT("pot by the door") },
	// two balconies on the upper floor (in front of the shuttered windows), flower boxes, laundry between them
	{ TEXT("K"), TEXT("balcony_a"), 53.5f, 25.f, -90.f, 336.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 0, TEXT("balcony over") },
	{ TEXT("K"), TEXT("balcony_a"), 59.5f, 25.f, -90.f, 336.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 0, TEXT("balcony over") },
	{ TEXT("N"), TEXT("FlowerBox"), 53.5f, 24.26f, -90.f, 382.f, 0.f, 0.9f, 1.25f, 1.f, TEXT(""), 1, TEXT("flower box on the rail") },
	{ TEXT("N"), TEXT("FlowerBox"), 59.5f, 24.26f, -90.f, 382.f, 0.f, 0.9f, 1.25f, 1.f, TEXT(""), 1, TEXT("flower box on the rail") },
	{ TEXT("RP"), TEXT("Laundry_6"), 53.5f, 24.3f, 0.f, 540.f, 0.f, 55.5f, 24.3f, 1.f, TEXT(""), 1, TEXT("laundry between the balconies") },
	{ TEXT("K"), TEXT("string_course"), 52.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 53.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 54.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 55.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 56.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 57.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 58.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 59.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 60.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 61.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 62.5f, 25.f, -90.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	// --- cream wall with the letter A, x = 63, y 15..21, faces -X (yaw 180); the medallion stays free
	{ TEXT("N"), TEXT("BougainWall"), 62.99f, 21.3f, 180.f, 0.f, 0.f, 0.8f, 0.8f, 1.f, TEXT(""), 1, TEXT("tall bougainvillea at the seam") },
	{ TEXT("N"), TEXT("BougainWall"), 62.99f, 21.3f, 180.f, 150.f, 0.f, 0.8f, 0.75f, 1.f, TEXT(""), 1, TEXT("tall bougainvillea at the seam") },
	{ TEXT("N"), TEXT("BougainWall"), 62.99f, 21.3f, 180.f, 300.f, 0.f, 0.7f, 0.7f, 1.f, TEXT(""), 1, TEXT("tall bougainvillea at the seam") },
	{ TEXT("N"), TEXT("BougainWall"), 62.99f, 21.3f, 180.f, 430.f, 0.f, 0.6f, 0.6f, 0.6f, TEXT(""), 1, TEXT("tall bougainvillea at the seam") },
	{ TEXT("K"), TEXT("pilaster_b"), 63.f, 20.45f, 180.f, 0.f, 0.f, 1.f, 0.8f, 1.4f, TEXT(""), 1, TEXT("pilaster") },
	{ TEXT("K"), TEXT("pilaster_b"), 63.f, 15.55f, 180.f, 0.f, 0.f, 1.f, 0.8f, 1.4f, TEXT(""), 1, TEXT("pilaster") },
	{ TEXT("K"), TEXT("window_e"), 62.91f, 19.7f, 180.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("round window on the empty right half") },
	{ TEXT("N"), TEXT("FlowerBox"), 63.f, 19.7f, 180.f, 262.f, 0.f, 0.9f, 1.2f, 1.f, TEXT(""), 1, TEXT("flower box under the round window") },
	{ TEXT("KF"), TEXT("barrel_a"), 62.7f, 24.25f, 0.f, 0.f, 0.f, 0.7f, 0.7f, 0.7f, TEXT(""), 1, TEXT("corner heap: barrel") },
	{ TEXT("KF"), TEXT("sacks_a"), 62.0f, 24.75f, 0.f, 0.f, 10.f, 0.5f, 0.5f, 0.5f, TEXT(""), 1, TEXT("corner heap: sacks") },
	// --- green house, x = 63, y 21..25 (5 m): balcony with plants over the window, door with canopy, lamp
	{ TEXT("K"), TEXT("balcony_a"), 63.f, 22.55f, 180.f, 336.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 0, TEXT("balcony over") },
	{ TEXT("N"), TEXT("FlowerBox"), 63.f, 22.55f, 180.f, 382.f, 0.f, 0.9f, 1.25f, 1.f, TEXT(""), 1, TEXT("flower box") },
	{ TEXT("NF"), TEXT("PotPlantA"), 62.3f, 22.1f, 0.f, 336.f, 0.f, 0.5f, 0.5f, 0.5f, TEXT(""), 1, TEXT("pot on the balcony") },
	{ TEXT("K"), TEXT("door_plank_b"), 63.f, 24.1f, 180.f, 0.f, 0.f, 0.9f, 1.f, 1.f, TEXT(""), 1, TEXT("door") },
	{ TEXT("K"), TEXT("door_canopy_a"), 63.f, 24.1f, 180.f, 292.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("canopy") },
	{ TEXT("K"), TEXT("wall_lamp"), 63.f, 23.3f, 180.f, 300.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("lamp") },
	// --- overhead: laundry and lights from the cream wall to the light wall, above 4.5 m
	{ TEXT("RP"), TEXT("Laundry_6"), 62.95f, 20.2f, 0.f, 460.f, 0.f, 58.2f, 24.95f, 1.f, TEXT(""), 1, TEXT("laundry line") },
	{ TEXT("RP"), TEXT("Lights_6"), 62.95f, 22.6f, 0.f, 560.f, 0.f, 56.2f, 24.95f, 1.f, TEXT(""), 1, TEXT("string of lights") },
	// --- floor
	{ TEXT("KF"), TEXT("floor_medallion_400"), 58.f, 19.5f, 0.f, 1.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("medallion") },
	{ TEXT("FB"), TEXT("floor_border_100"), 58.f, 19.5f, 0.f, 1.f, 0.f, 330.f, 480.f, 1.f, TEXT(""), 2, TEXT("border ring") },
	{ TEXT("KF"), TEXT("floor_medallion_400"), 102.f, 50.f, 0.f, 1.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("garage square: medallion") },
	{ TEXT("FB"), TEXT("floor_border_100"), 102.f, 50.f, 0.f, 1.f, 0.f, 300.f, 300.f, 1.f, TEXT(""), 2, TEXT("garage square: closed frame") },
	// ================================================================ SCENE 2: lane to the market (cameras Rynek / v_rynek_w / s2_*)
	// --- blank wall on the left, x = 34, y 49..56, faces -X (yaw 180), 6 m high: blind arcade with a plank door and a poster, windows with shutters and flower boxes, lamps, string course
	{ TEXT("R"), TEXT("pilaster"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("buttress"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("flue_"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("tie_rod"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("cable_run"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("pipe_h"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("tile_pic"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("plaque"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("bracket_pot"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("bars_a"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("curtain_a"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the random leftovers of round 1") },
	{ TEXT("R"), TEXT("wall_niche"), 34.f, 52.5f, 180.f, 0.f, 700.f, 450.f, 1.f, 1.f, TEXT(""), 1, TEXT("the niche makes room for the arcade") },
	{ TEXT("K"), TEXT("arcade2_a"), 34.f, 52.5f, 180.f, 0.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 0, TEXT("two blind arches") },
	{ TEXT("K"), TEXT("door_plank_b"), 34.f, 51.4f, 180.f, 0.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("plank door in the left arch") },
	{ TEXT("K"), TEXT("poster_b"), 34.f, 53.6f, 180.f, 70.f, 0.f, 1.3f, 1.f, 1.3f, TEXT(""), 1, TEXT("poster in the right arch") },
	{ TEXT("K"), TEXT("window_a"), 34.f, 51.4f, 180.f, 360.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("upper window") },
	{ TEXT("K"), TEXT("shutters_open"), 34.f, 51.4f, 180.f, 367.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("open shutters") },
	{ TEXT("N"), TEXT("FlowerBox"), 34.f, 51.4f, 180.f, 350.f, 0.f, 0.9f, 1.2f, 1.f, TEXT(""), 1, TEXT("flower box") },
	{ TEXT("K"), TEXT("window_a"), 34.f, 53.6f, 180.f, 360.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("upper window") },
	{ TEXT("K"), TEXT("shutters_open"), 34.f, 53.6f, 180.f, 367.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("open shutters") },
	{ TEXT("N"), TEXT("FlowerBox"), 34.f, 53.6f, 180.f, 350.f, 0.f, 0.9f, 1.2f, 1.f, TEXT(""), 1, TEXT("flower box") },
	{ TEXT("K"), TEXT("wall_lamp"), 34.f, 49.75f, 180.f, 290.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("wall lamp") },
	{ TEXT("K"), TEXT("wall_lamp"), 34.f, 55.25f, 180.f, 290.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("wall lamp") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 49.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 50.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 51.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 52.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 53.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 54.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	{ TEXT("K"), TEXT("string_course"), 34.f, 55.5f, 180.f, 318.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 1, TEXT("string course") },
	// --- right side, y = 59, faces -Y: plants on the balcony, a second balcony further back, laundry and lights above the lane
	{ TEXT("N"), TEXT("FlowerBox"), 38.5f, 59.f, -90.f, 382.f, 0.f, 0.9f, 1.25f, 1.f, TEXT(""), 1, TEXT("flower box on the rail") },
	{ TEXT("NF"), TEXT("PotPlantA"), 38.f, 58.5f, 0.f, 336.f, 0.f, 0.5f, 0.5f, 0.5f, TEXT(""), 1, TEXT("pot on the balcony") },
	{ TEXT("NF"), TEXT("PotPlantA"), 39.f, 58.5f, 0.f, 336.f, 90.f, 0.5f, 0.5f, 0.5f, TEXT(""), 1, TEXT("pot on the balcony") },
	{ TEXT("K"), TEXT("balcony_a"), 43.5f, 59.f, -90.f, 336.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 0, TEXT("second balcony over") },
	{ TEXT("N"), TEXT("FlowerBox"), 43.5f, 59.f, -90.f, 382.f, 0.f, 0.9f, 1.25f, 1.f, TEXT(""), 1, TEXT("flower box on the rail") },
	{ TEXT("NF"), TEXT("PotPlantA"), 43.f, 58.5f, 0.f, 336.f, 0.f, 0.5f, 0.5f, 0.5f, TEXT(""), 1, TEXT("pot on the balcony") },
	{ TEXT("RP"), TEXT("Laundry_6"), 37.f, 56.03f, 0.f, 500.f, 0.f, 41.5f, 58.95f, 1.f, TEXT(""), 1, TEXT("laundry at 5 m, in front") },
	{ TEXT("RP"), TEXT("Lights_6"), 37.f, 56.03f, 0.f, 560.f, 0.f, 43.8f, 58.95f, 1.f, TEXT(""), 1, TEXT("lights at 5.6 m, further back") },
	// --- arch: ivy over one side
	{ TEXT("N"), TEXT("IvyWall"), 45.92f, 54.76f, 180.f, 0.f, 0.f, 0.6f, 0.2f, 1.f, TEXT(""), 1, TEXT("ivy on the arch pier") },

	// --- beyond the arch: two more market tents over cover cells, with goods on top (cover cells only: nothing stands in the open)
	{ TEXT("KF"), TEXT("market_tent_300"), 61.f, 55.f, 0.f, 0.f, 0.f, 0.634f, 0.634f, 1.f, TEXT(""), 1, TEXT("tent over the 2x2 cover") },
	{ TEXT("KF"), TEXT("amphora_a"), 60.6f, 54.6f, 0.f, 200.f, 0.f, 0.7f, 0.7f, 0.7f, TEXT(""), 1, TEXT("goods on the cover") },
	{ TEXT("KF"), TEXT("amphora_a"), 61.4f, 55.3f, 0.f, 200.f, 40.f, 0.7f, 0.7f, 0.7f, TEXT(""), 1, TEXT("goods on the cover") },
	{ TEXT("KF"), TEXT("market_tent_300"), 53.0f, 53.0f, 0.f, 0.f, 0.f, 0.634f, 0.634f, 1.f, TEXT(""), 1, TEXT("tent over the 2x1 cover") },
	{ TEXT("KF"), TEXT("sacks_a"), 52.6f, 52.7f, 0.f, 100.f, 20.f, 0.7f, 0.7f, 0.7f, TEXT(""), 1, TEXT("goods on the cover") },
	// --- the gates at the east/west ends of the map: no buttress of the wall rhythm may stand in the gate opening (map check)
	{ TEXT("R"), TEXT("buttress_a"), 2.0f, 50.f, 0.f, 0.f, 700.f, 350.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the gate") },
	{ TEXT("R"), TEXT("pilaster"), 2.0f, 50.f, 0.f, 0.f, 700.f, 350.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the gate") },
	{ TEXT("R"), TEXT("flue_"), 2.0f, 50.f, 0.f, 0.f, 700.f, 350.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the gate") },
	{ TEXT("R"), TEXT("buttress_a"), 109.0f, 50.f, 0.f, 0.f, 700.f, 350.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the gate") },
	{ TEXT("R"), TEXT("pilaster"), 109.0f, 50.f, 0.f, 0.f, 700.f, 350.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the gate") },
	{ TEXT("R"), TEXT("flue_"), 109.0f, 50.f, 0.f, 0.f, 700.f, 350.f, 1.f, 1.f, TEXT(""), 1, TEXT("clear the gate") },
	// --- stage-1 leftovers that touch breakable walls (check): removed
	{ TEXT("R"), TEXT("plaque_a"), 89.85f, 29.97f, 0.f, 0.f, 700.f, 120.f, 1.f, 1.f, TEXT(""), 1, TEXT("touches a breakable wall") },
	{ TEXT("R"), TEXT("plaque_a"), 62.97f, 18.15f, 0.f, 0.f, 700.f, 120.f, 1.f, 1.f, TEXT(""), 1, TEXT("touches a breakable wall") },
	{ TEXT("R"), TEXT("skirt_stones_a"), 43.0f, 71.7f, 0.f, 0.f, 700.f, 120.f, 1.f, 1.f, TEXT(""), 1, TEXT("touches a breakable wall") },
#include "OPDressScenes_A.inc"
#include "OPDressScenes_B.inc"
#include "OPDressScenes_D.inc"
};
