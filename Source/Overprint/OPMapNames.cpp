#include "OPMapNames.h"

namespace OPMapNames
{
	namespace
	{
		struct FRowDef { const TCHAR* Id; const TCHAR* Name; uint8 Cat; };
		const FRowDef PieceRows[] = {
			// greenery
			{ TEXT("Agave"), TEXT("Agawa"), CGreen }, { TEXT("Cypress"), TEXT("Cyprys"), CGreen }, { TEXT("Olive"), TEXT("Drzewko oliwne"), CGreen }, { TEXT("Oleander"), TEXT("Oleander (krzew)"), CGreen },
			{ TEXT("LemonPot"), TEXT("Cytryna w donicy"), CGreen }, { TEXT("PotPlantA"), TEXT("Roślina w donicy"), CGreen }, { TEXT("PotPlantB"), TEXT("Agawa w donicy"), CGreen },
			{ TEXT("FlowerBox"), TEXT("Skrzynka z kwiatami"), CGreen }, { TEXT("IvyWall"), TEXT("Bluszcz na ścianie"), CGreen }, { TEXT("BougainWall"), TEXT("Pnącze kwitnące na ścianie"), CGreen },
			{ TEXT("BougainHang"), TEXT("Pnącze zwisające"), CGreen }, { TEXT("BougainArch_3"), TEXT("Pnącze nad uliczką 3 m"), CGreen }, { TEXT("BougainArch_45"), TEXT("Pnącze nad uliczką 4,5 m"), CGreen },
			{ TEXT("GrassTuft"), TEXT("Kępka trawy"), CGreen }, { TEXT("WallFlowers"), TEXT("Kwiatki pod murem"), CGreen }, { TEXT("FallenLeaves"), TEXT("Opadłe liście"), CGreen },
			{ TEXT("cv_plant"), TEXT("Roślina szerokolistna"), CGreen }, { TEXT("planter_stone"), TEXT("Kamienna donica"), CGreen }, { TEXT("trellis_a"), TEXT("Kratka na pnącza"), CGreen },
			{ TEXT("bracket_pot_a"), TEXT("Doniczka na wsporniku"), CGreen }, { TEXT("LeafDrift"), TEXT("Unoszące się liście"), CGreen },
			// lanterns and lights
			{ TEXT("lan_round"), TEXT("Lampion okrągły"), CLight }, { TEXT("lan_tall"), TEXT("Lampion wysoki"), CLight }, { TEXT("lan_box"), TEXT("Lampion kwadratowy"), CLight }, { TEXT("nb_box"), TEXT("Lampion skrzynkowy morski"), CLight },
			{ TEXT("nb_mini"), TEXT("Mały lampion"), CLight }, { TEXT("lan_string"), TEXT("Sznur małych lampionów 2 m"), CLight }, { TEXT("lan_bracket"), TEXT("Wspornik na lampion"), CLight }, { TEXT("lan_post"), TEXT("Słup na lampion"), CLight },
			{ TEXT("wall_lamp"), TEXT("Latarnia ścienna"), CLight }, { TEXT("candles"), TEXT("Świece na tacy"), CLight }, { TEXT("lamp_span_a"), TEXT("Lampa na linie nad ulicą"), CLight }, { TEXT("na_great_lantern"), TEXT("Wielki lampion"), CLight },
			{ TEXT("nb_wheel"), TEXT("Koło lampionów"), CLight }, { TEXT("nb_lotus"), TEXT("Pływający lampion lotos"), CLight }, { TEXT("nb_fish"), TEXT("Lampion karp"), CLight }, { TEXT("dt_drying"), TEXT("Stojak z lampionami"), CLight },
			{ TEXT("Lights_3"), TEXT("Girlanda świateł 3 m"), CLight }, { TEXT("Lights_45"), TEXT("Girlanda świateł 4,5 m"), CLight }, { TEXT("Lights_6"), TEXT("Girlanda świateł 6 m"), CLight }, { TEXT("$lampa"), TEXT("Światło"), CLight },
			// festival
			{ TEXT("banner_fest"), TEXT("Chorągiew z księżycem"), CFest }, { TEXT("na_fest_gate"), TEXT("Brama święta na ścianę"), CFest }, { TEXT("na_mon"), TEXT("Okrągły herb święta"), CFest }, { TEXT("na_drape"), TEXT("Zwisająca tkanina"), CFest },
			{ TEXT("na_parasol"), TEXT("Papierowy parasol"), CFest }, { TEXT("nb_umbrella"), TEXT("Otwarta parasolka"), CFest }, { TEXT("na_noren"), TEXT("Zasłonka sklepowa"), CFest }, { TEXT("crate_cloth"), TEXT("Tkanina na skrzynię"), CFest },
			{ TEXT("crate_seal"), TEXT("Pieczęć święta na skrzynię"), CFest }, { TEXT("Bunting_3"), TEXT("Chorągiewki 3 m"), CFest }, { TEXT("Bunting_45"), TEXT("Chorągiewki 4,5 m"), CFest }, { TEXT("Bunting_6"), TEXT("Chorągiewki 6 m"), CFest },
			{ TEXT("PennantPole"), TEXT("Proporzec na drzewcu"), CFest }, { TEXT("sail_a"), TEXT("Żagiel przeciwsłoneczny"), CFest }, { TEXT("gd_scraps"), TEXT("Skrawki papieru na ziemi"), CFest }, { TEXT("wa_shrine"), TEXT("Kapliczka ścienna"), CFest },
			{ TEXT("Birds"), TEXT("Krążące ptaki"), CFest }, { TEXT("Motes"), TEXT("Świetliste drobinki"), CFest },
			// murals
			{ TEXT("mu_wave"), TEXT("Mural: fala"), CMural }, { TEXT("mu_fish"), TEXT("Mural: karp"), CMural }, { TEXT("mu_boat"), TEXT("Mural: łódź pod żaglem"), CMural }, { TEXT("mu_lighthouse"), TEXT("Mural: latarnia morska"), CMural },
			{ TEXT("mu_heron"), TEXT("Mural: czapla"), CMural }, { TEXT("mu_moon"), TEXT("Mural: księżyc i lampiony"), CMural }, { TEXT("mu_octopus"), TEXT("Mural: ośmiornica"), CMural }, { TEXT("mu_guild"), TEXT("Mural: znak portowy"), CMural },
			{ TEXT("mu_kite"), TEXT("Mural: latawiec"), CMural }, { TEXT("mu_compass"), TEXT("Mural: róża wiatrów"), CMural }, { TEXT("mu_teapot"), TEXT("Mural: czajnik"), CMural }, { TEXT("mu_parade"), TEXT("Mural: parada łodzi"), CMural },
			{ TEXT("dt_band_sea"), TEXT("Malowany pas: fale"), CMural }, { TEXT("dt_band_teal"), TEXT("Malowany pas: romby morskie"), CMural }, { TEXT("dt_band_navy"), TEXT("Malowany pas: kropki"), CMural }, { TEXT("dt_band_rust"), TEXT("Malowany pas: romby rdzawe"), CMural },
			{ TEXT("dt_end"), TEXT("Zakończenie malowanego pasa"), CMural }, { TEXT("dt_tiles"), TEXT("Kafelki na ścianie"), CMural }, { TEXT("tile_pic_a"), TEXT("Obrazek z kafla 1"), CMural }, { TEXT("tile_pic_b"), TEXT("Obrazek z kafla 2"), CMural }, { TEXT("tile_pic_c"), TEXT("Obrazek z kafla 3"), CMural },
			{ TEXT("poster_b"), TEXT("Plakat papierowy"), CMural }, { TEXT("Poster_A"), TEXT("Plakat mały"), CMural }, { TEXT("Poster_B"), TEXT("Plakat duży"), CMural }, { TEXT("frieze_tile_a"), TEXT("Fryz z kafli"), CMural }, { TEXT("frieze_wave_b"), TEXT("Fryz w fale"), CMural }, { TEXT("frieze_check_c"), TEXT("Fryz w kratkę"), CMural },
			// windows
			{ TEXT("window_a"), TEXT("Okno prostokątne"), CWindow }, { TEXT("window_b"), TEXT("Okno łukowe"), CWindow }, { TEXT("window_c"), TEXT("Okienko z kratą"), CWindow }, { TEXT("window_d"), TEXT("Okno podwójne"), CWindow }, { TEXT("window_e"), TEXT("Okno okrągłe"), CWindow }, { TEXT("window_f"), TEXT("Okno bliźniacze"), CWindow },
			{ TEXT("shutters_closed"), TEXT("Okiennice zamknięte"), CWindow }, { TEXT("shutters_open"), TEXT("Okiennice otwarte"), CWindow }, { TEXT("shutters_half_a"), TEXT("Okiennice przymknięte"), CWindow }, { TEXT("bars_a"), TEXT("Krata w oknie"), CWindow }, { TEXT("curtain_a"), TEXT("Zasłony w oknie"), CWindow },
			{ TEXT("bay_oriel_a"), TEXT("Wykusz"), CWindow }, { TEXT("dormer_a"), TEXT("Okno w dachu"), CWindow },
			// doors
			{ TEXT("door_arch"), TEXT("Drzwi łukowe"), CDoor }, { TEXT("door_panel"), TEXT("Drzwi malowane"), CDoor }, { TEXT("door_plank_b"), TEXT("Drzwi z desek"), CDoor }, { TEXT("gate_iron"), TEXT("Brama kuta"), CDoor }, { TEXT("shopfront_300"), TEXT("Witryna sklepu"), CDoor },
			{ TEXT("doorstep_120"), TEXT("Próg kamienny"), CDoor }, { TEXT("door_canopy_a"), TEXT("Daszek nad drzwiami"), CDoor },
			// walls
			{ TEXT("cornice_a"), TEXT("Gzyms gładki"), CWall }, { TEXT("cornice_b"), TEXT("Gzyms z ząbkami"), CWall }, { TEXT("cornice_c"), TEXT("Gzyms z wolutami"), CWall }, { TEXT("string_course"), TEXT("Pas między piętrami"), CWall }, { TEXT("plinth_a"), TEXT("Cokół z kamieni"), CWall }, { TEXT("plinth_b"), TEXT("Cokół gładki"), CWall },
			{ TEXT("quoin_corner_400"), TEXT("Kamienny narożnik"), CWall }, { TEXT("quoin_corner_400b"), TEXT("Kamienny narożnik ciemny"), CWall }, { TEXT("pilaster_a"), TEXT("Pilaster gładki"), CWall }, { TEXT("pilaster_b"), TEXT("Pilaster żłobkowany"), CWall }, { TEXT("pilaster_c"), TEXT("Pilaster boniowany"), CWall },
			{ TEXT("wall_niche_a"), TEXT("Nisza z dzbanem"), CWall }, { TEXT("arcade_blind_a"), TEXT("Ślepe arkady (3 łuki)"), CWall }, { TEXT("arcade2_a"), TEXT("Ślepe arkady wysokie"), CWall }, { TEXT("wa_arch"), TEXT("Ślepy łuk z niszą"), CWall }, { TEXT("wa_timber"), TEXT("Mur pruski"), CWall },
			{ TEXT("buttress_a"), TEXT("Przypora"), CWall }, { TEXT("wa_buttress"), TEXT("Przypora schodkowa"), CWall }, { TEXT("dt_retain"), TEXT("Mur oporowy"), CWall }, { TEXT("patchr_a"), TEXT("Odpadający tynk 1 (brzeg)"), CWall }, { TEXT("patchb_a"), TEXT("Odpadający tynk 1 (cegła)"), CWall },
			{ TEXT("patchr_b"), TEXT("Odpadający tynk 2 (brzeg)"), CWall }, { TEXT("patchb_b"), TEXT("Odpadający tynk 2 (cegła)"), CWall }, { TEXT("patchr_c"), TEXT("Odpadający tynk 3 (brzeg)"), CWall }, { TEXT("patchb_c"), TEXT("Odpadający tynk 3 (cegła)"), CWall },
			{ TEXT("patch_fix_a"), TEXT("Załatany tynk"), CWall }, { TEXT("stain_a"), TEXT("Zaciek"), CWall }, { TEXT("stain_b"), TEXT("Plama wilgoci"), CWall }, { TEXT("tie_rod_a"), TEXT("Ściąg żelazny"), CWall }, { TEXT("wall_anchor_a"), TEXT("Kotwa ścienna"), CWall },
			{ TEXT("skirt_stones_a"), TEXT("Kamienie pod ścianą 1"), CWall }, { TEXT("skirt_stones_b"), TEXT("Kamienie pod ścianą 2"), CWall },
			// balconies
			{ TEXT("balcony_a"), TEXT("Balkon"), CBalcony }, { TEXT("gallery_a"), TEXT("Galeria z kolumnami"), CBalcony }, { TEXT("awning_a"), TEXT("Markiza szeroka"), CBalcony }, { TEXT("awning_b"), TEXT("Markiza wąska"), CBalcony }, { TEXT("Awning_2"), TEXT("Markiza w paski 2 m"), CBalcony }, { TEXT("Awning_3"), TEXT("Markiza w paski 3 m"), CBalcony },
			{ TEXT("laundry_a"), TEXT("Pranie na sznurze 4 m"), CBalcony }, { TEXT("Laundry_3"), TEXT("Pranie 3 m"), CBalcony }, { TEXT("Laundry_45"), TEXT("Pranie 4,5 m"), CBalcony }, { TEXT("Laundry_6"), TEXT("Pranie 6 m"), CBalcony },
			// roofs
			{ TEXT("roof_tiles"), TEXT("Dachówki"), CRoof }, { TEXT("roof_tiles_b"), TEXT("Dachówki jasne"), CRoof }, { TEXT("roof_ridge"), TEXT("Kalenica"), CRoof }, { TEXT("roof_eave"), TEXT("Okap"), CRoof }, { TEXT("gable_wall"), TEXT("Ściana szczytowa"), CRoof }, { TEXT("chimney_a"), TEXT("Komin"), CRoof },
			{ TEXT("flue_base"), TEXT("Komin na ścianie: dół"), CRoof }, { TEXT("flue_mid"), TEXT("Komin na ścianie: środek"), CRoof }, { TEXT("flue_top"), TEXT("Komin na ścianie: góra"), CRoof }, { TEXT("aerial_a"), TEXT("Antena"), CRoof }, { TEXT("tiles_stack_a"), TEXT("Stos dachówek"), CRoof }, { TEXT("Smoke"), TEXT("Dym z komina"), CRoof },
			// goods
			{ TEXT("crate_a"), TEXT("Skrzynia z listwami"), CGoods }, { TEXT("crate_b"), TEXT("Niska skrzynia ażurowa"), CGoods }, { TEXT("crate_c"), TEXT("Skrzynka z cytrynami"), CGoods }, { TEXT("crate_d"), TEXT("Skrzynia z krzyżakiem"), CGoods }, { TEXT("crate_e"), TEXT("Skrzynia okuta"), CGoods }, { TEXT("crate_f"), TEXT("Skrzynia ze znakami"), CGoods },
			{ TEXT("barrel_a"), TEXT("Beczka duża"), CGoods }, { TEXT("barrel_b"), TEXT("Beczka mała"), CGoods }, { TEXT("barrel_lying"), TEXT("Beczka leżąca"), CGoods }, { TEXT("amphora_a"), TEXT("Amfora"), CGoods }, { TEXT("amphora_b"), TEXT("Dzban na wodę"), CGoods }, { TEXT("sacks_a"), TEXT("Worki ze zbożem"), CGoods },
			{ TEXT("planks_stack"), TEXT("Stos desek"), CGoods }, { TEXT("tarp_a"), TEXT("Towar pod plandeką"), CGoods }, { TEXT("cluster_a"), TEXT("Sterta: beczki i worki"), CGoods }, { TEXT("cluster_b"), TEXT("Sterta: wózek i krzesła"), CGoods }, { TEXT("bucket_a"), TEXT("Wiadro"), CGoods }, { TEXT("rope_coil_a"), TEXT("Zwój liny"), CGoods },
			{ TEXT("cv_chest"), TEXT("Czerwona skrzynia lampionnika"), CGoods }, { TEXT("cv_tea"), TEXT("Skrzynia herbaty"), CGoods }, { TEXT("cv_baskets"), TEXT("Kosze wiklinowe"), CGoods }, { TEXT("cv_fish"), TEXT("Skrzynki z rybami"), CGoods }, { TEXT("cv_bales"), TEXT("Bele tkanin"), CGoods }, { TEXT("cv_cart"), TEXT("Wózek pod plandeką"), CGoods },
			{ TEXT("cv_tools"), TEXT("Skrzynia z narzędziami"), CGoods }, { TEXT("cv_rack"), TEXT("Regał z lampionami 2 m"), CGoods }, { TEXT("cv_cabinet"), TEXT("Szafka kupca 2 m"), CGoods }, { TEXT("cv_drum"), TEXT("Wielki bęben"), CGoods }, { TEXT("cv_float"), TEXT("Wóz paradny"), CGoods }, { TEXT("cv_anchor"), TEXT("Ładunek z kotwicą"), CGoods },
			{ TEXT("cv_planter"), TEXT("Drewniana donica"), CGoods }, { TEXT("cv_pallet"), TEXT("Paleta"), CGoods }, { TEXT("na_boat"), TEXT("Łódka na ścianie"), CGoods }, { TEXT("na_oars"), TEXT("Skrzyżowane wiosła"), CGoods }, { TEXT("na_net"), TEXT("Sieć rybacka"), CGoods }, { TEXT("nb_cartwheel"), TEXT("Stare koło wozu"), CGoods }, { TEXT("nb_shoes"), TEXT("Buty na linie"), CGoods },
			// street
			{ TEXT("bench_a"), TEXT("Ławka"), CStreet }, { TEXT("fountain_round"), TEXT("Fontanna"), CStreet }, { TEXT("well_a"), TEXT("Studnia"), CStreet }, { TEXT("nb_basin"), TEXT("Misa z wodą"), CStreet }, { TEXT("statue_pedestal"), TEXT("Pomnik"), CStreet }, { TEXT("bollard_a"), TEXT("Słupek kamienny"), CStreet }, { TEXT("cart_hand"), TEXT("Wózek ręczny"), CStreet },
			{ TEXT("stall_market"), TEXT("Stragan z jedzeniem"), CStreet }, { TEXT("market_tent_300"), TEXT("Namiot targowy"), CStreet }, { TEXT("lowwall_100"), TEXT("Niski murek"), CStreet }, { TEXT("lowwall_pier"), TEXT("Słupek murka"), CStreet }, { TEXT("stairs_200x100"), TEXT("Schody 2 m"), CStreet }, { TEXT("stairs_300x150"), TEXT("Schody 3 m"), CStreet }, { TEXT("ramp_300x100"), TEXT("Rampa"), CStreet },
			{ TEXT("kerb_stone_100"), TEXT("Krawężnik"), CStreet }, { TEXT("step_edge_100"), TEXT("Krawędź stopnia"), CStreet }, { TEXT("drain_cover_100"), TEXT("Kratka ściekowa"), CStreet }, { TEXT("canal_cover_100"), TEXT("Płyta kanału"), CStreet }, { TEXT("floor_medallion_400"), TEXT("Medalion w bruku"), CStreet }, { TEXT("floor_border_100"), TEXT("Obramowanie w bruku"), CStreet },
			{ TEXT("gd_inlay"), TEXT("Pas bruku ze strzałkami"), CStreet }, { TEXT("gd_gutter"), TEXT("Rynsztok 4 m"), CStreet }, { TEXT("gutter_a"), TEXT("Rynsztok 1 m"), CStreet }, { TEXT("drain_stone_a"), TEXT("Kamień odpływowy"), CStreet }, { TEXT("rubble_a"), TEXT("Gruz"), CStreet },
			// signs
			{ TEXT("sign_bread"), TEXT("Szyld: chleb"), CSign }, { TEXT("sign_fish"), TEXT("Szyld: ryba"), CSign }, { TEXT("sign_key"), TEXT("Szyld: klucz"), CSign }, { TEXT("sign_scissors"), TEXT("Szyld: nożyczki"), CSign }, { TEXT("nb_sign_boot"), TEXT("Szyld szewca"), CSign }, { TEXT("nb_boot"), TEXT("Wielki but"), CSign },
			{ TEXT("wall_letter_A_200"), TEXT("Znak strefy A"), CSign }, { TEXT("wall_letter_B_200"), TEXT("Znak strefy B"), CSign }, { TEXT("dt_notice"), TEXT("Tablica ogłoszeń"), CSign }, { TEXT("dt_prices"), TEXT("Tablica z cenami"), CSign }, { TEXT("plaque_a"), TEXT("Tabliczka z numerem"), CSign }, { TEXT("nb_clock"), TEXT("Zegar ścienny"), CSign }, { TEXT("nb_bell"), TEXT("Dzwon na wsporniku"), CSign },
			// pipes and fittings
			{ TEXT("drain_pipe"), TEXT("Rynna pionowa"), CPipe }, { TEXT("pipe_h_a"), TEXT("Rura z zaworem"), CPipe }, { TEXT("cable_run_a"), TEXT("Kabel w peszlu"), CPipe }, { TEXT("electric_box_a"), TEXT("Skrzynka elektryczna"), CPipe }, { TEXT("vent_grille_a"), TEXT("Kratka wentylacyjna"), CPipe }, { TEXT("nb_hose"), TEXT("Wąż strażacki"), CPipe }, { TEXT("nb_buckets"), TEXT("Wiadra strażackie"), CPipe },
			{ TEXT("nb_ladder"), TEXT("Drabina ścienna"), CPipe }, { TEXT("wa_ladder"), TEXT("Drabina z lampionami"), CPipe }, { TEXT("nb_crane"), TEXT("Dźwig magazynowy"), CPipe }, { TEXT("$linka"), TEXT("Linka"), CPipe },
			// buildings
			{ TEXT("arch_300"), TEXT("Łuk nad uliczką 3 m"), CBuilding }, { TEXT("arch_400"), TEXT("Łuk nad uliczką 4 m"), CBuilding }, { TEXT("arch_500"), TEXT("Łuk nad uliczką 5 m"), CBuilding }, { TEXT("arch_600"), TEXT("Łuk nad uliczką 6 m"), CBuilding },
			{ TEXT("bridge_arch_300"), TEXT("Przejazd z pokojem 3 m"), CBuilding }, { TEXT("bridge_arch_400"), TEXT("Przejazd z pokojem 4 m"), CBuilding }, { TEXT("bridge_arch_500"), TEXT("Przejazd z pokojem 5 m"), CBuilding }, { TEXT("bridge_arch_600"), TEXT("Przejazd z pokojem 6 m"), CBuilding },
			{ TEXT("column_300"), TEXT("Kolumna 3 m"), CBuilding }, { TEXT("column_400"), TEXT("Kolumna 4 m"), CBuilding }, { TEXT("tower_clock_1200"), TEXT("Wieża zegarowa"), CBuilding }, { TEXT("tower_dome_1200"), TEXT("Wieża z kopułą"), CBuilding },
			{ TEXT("$cube"), TEXT("Bryła"), CNum }, { TEXT("$oslona"), TEXT("Osłona"), CNum }, { TEXT("$cyl"), TEXT("Walec"), CNum }, { TEXT("$cone"), TEXT("Stożek"), CNum },
		};
		const FRowDef* FindRow(FName N)
		{
			static TMap<FName, const FRowDef*> M;
			if (!M.Num()) for (const FRowDef& R : PieceRows) M.Add(FName(R.Id), &R);
			const FRowDef* const* F = M.Find(N); return F ? *F : nullptr;
		}
	}

	const TCHAR* Category(int32 C)
	{
		static const TCHAR* const N[CNum] = { TEXT("Rośliny"), TEXT("Lampiony i światła"), TEXT("Święto"), TEXT("Murale i plakaty"), TEXT("Okna"), TEXT("Drzwi i witryny"), TEXT("Ściany i gzymsy"), TEXT("Balkony i markizy"), TEXT("Dachy i kominy"),
			TEXT("Skrzynie i towary"), TEXT("Ulica i place"), TEXT("Szyldy i tablice"), TEXT("Instalacje"), TEXT("Łuki i wieże") };
		return C >= 0 && C < CNum ? N[C] : TEXT("Wszystkie");
	}
	FString Piece(FName Name) { const FRowDef* R = FindRow(Name); return R ? FString(R->Name) : Name.ToString(); }
	int32 CategoryOf(FName Name) { const FRowDef* R = FindRow(Name); return R && R->Cat < CNum && Name != FName(TEXT("$linka")) ? R->Cat : -1; }

	const TArray<FMat>& Materials()
	{
		static const TArray<FMat> M = {
			{ TEXT("Plaster"), TEXT("Tynk") }, { TEXT("PlasterSea"), TEXT("Tynk morski") }, { TEXT("PlasterTerra"), TEXT("Tynk ceglasty") }, { TEXT("Stone"), TEXT("Kamień") }, { TEXT("StoneDark"), TEXT("Ciemny kamień") }, { TEXT("Trim"), TEXT("Kamień gładki") },
			{ TEXT("WallBrick"), TEXT("Cegła") }, { TEXT("WallPlank"), TEXT("Ściana z desek") }, { TEXT("Paving"), TEXT("Bruk") }, { TEXT("PavingDamp"), TEXT("Bruk mokry") }, { TEXT("Terracotta"), TEXT("Dachówka") }, { TEXT("Clay"), TEXT("Glina") },
			{ TEXT("Wood"), TEXT("Drewno") }, { TEXT("WoodDark"), TEXT("Ciemne drewno") }, { TEXT("WoodH"), TEXT("Deski") }, { TEXT("CvSlat"), TEXT("Listwy") }, { TEXT("PaintTeal"), TEXT("Farba morska") }, { TEXT("PaintBlue"), TEXT("Farba niebieska") },
			{ TEXT("PaintGreen"), TEXT("Farba zielona") }, { TEXT("PaintCream"), TEXT("Farba kremowa") }, { TEXT("EnamelBlue"), TEXT("Emalia niebieska") }, { TEXT("EnamelTeal"), TEXT("Emalia morska") }, { TEXT("EnamelGold"), TEXT("Emalia złota") }, { TEXT("EnamelCream"), TEXT("Emalia kremowa") },
			{ TEXT("CvIndigo"), TEXT("Lakier granatowy") }, { TEXT("CvTeal"), TEXT("Lakier morski") }, { TEXT("CvOchre"), TEXT("Lakier ochra") }, { TEXT("CvPlum"), TEXT("Lakier śliwkowy") }, { TEXT("CvRed"), TEXT("Lakier czerwony") }, { TEXT("CvCanvas"), TEXT("Płótno") },
			{ TEXT("Fabric"), TEXT("Tkanina w paski") }, { TEXT("FabricSand"), TEXT("Tkanina piaskowa") }, { TEXT("Banner"), TEXT("Tkanina granatowa") }, { TEXT("BannerWarm"), TEXT("Tkanina ciepła") }, { TEXT("Sack"), TEXT("Juta") }, { TEXT("CvBasket"), TEXT("Wiklina") },
			{ TEXT("Iron"), TEXT("Żelazo") }, { TEXT("CvSteel"), TEXT("Stal") }, { TEXT("CvBrass"), TEXT("Mosiądz") }, { TEXT("Glass"), TEXT("Świecące okno") }, { TEXT("PaperAmber"), TEXT("Papier bursztynowy") }, { TEXT("PaperOrange"), TEXT("Papier pomarańczowy") },
			{ TEXT("PaperCream"), TEXT("Papier kremowy") }, { TEXT("Water"), TEXT("Woda") }, { TEXT("Soil"), TEXT("Ziemia") }, { TEXT("CvLeaf"), TEXT("Liście") } };
		return M;
	}
	FString Material(FName Id)
	{
		if (Id.IsNone()) return TEXT("Oryginalny");
		for (const FMat& M : Materials()) if (Id == FName(M.Id)) return M.Name;
		return Id.ToString();
	}
	const TArray<FCol>& Tints()
	{
		static const TArray<FCol> T = {
			{ TEXT("Bez zmiany"), FLinearColor(1.f, 1.f, 1.f) }, { TEXT("Jaśniej"), FLinearColor(1.35f, 1.35f, 1.35f) }, { TEXT("Ciemniej"), FLinearColor(0.6f, 0.6f, 0.6f) }, { TEXT("Prawie czarny"), FLinearColor(0.25f, 0.25f, 0.28f) },
			{ TEXT("Bursztyn"), FLinearColor(1.30f, 0.88f, 0.42f) }, { TEXT("Ochra"), FLinearColor(1.10f, 0.82f, 0.50f) }, { TEXT("Terakota"), FLinearColor(1.10f, 0.62f, 0.42f) }, { TEXT("Krem"), FLinearColor(1.20f, 1.12f, 0.95f) },
			{ TEXT("Morski"), FLinearColor(0.45f, 0.95f, 0.92f) }, { TEXT("Zieleń"), FLinearColor(0.60f, 0.95f, 0.58f) }, { TEXT("Granat"), FLinearColor(0.42f, 0.55f, 1.00f) }, { TEXT("Łupek"), FLinearColor(0.62f, 0.70f, 0.84f) }, { TEXT("Śliwka"), FLinearColor(0.62f, 0.52f, 0.76f) } };
		return T;
	}
	const TArray<FCol>& LightColours()
	{
		static const TArray<FCol> T = { { TEXT("Bursztyn"), FLinearColor(1.00f, 0.68f, 0.26f) }, { TEXT("Pomarańcz"), FLinearColor(1.00f, 0.58f, 0.18f) }, { TEXT("Krem"), FLinearColor(1.00f, 0.78f, 0.45f) }, { TEXT("Morski"), FLinearColor(0.35f, 0.95f, 0.85f) }, { TEXT("Księżyc"), FLinearColor(0.55f, 0.70f, 1.00f) } };
		return T;
	}
	FString Plain(const FString& S)
	{
		static const TCHAR* const From = TEXT("ąćęłńóśźżĄĆĘŁŃÓŚŹŻ"); static const TCHAR* const To = TEXT("acelnoszzacelnoszz");
		FString R; R.Reserve(S.Len());
		for (TCHAR C : S) { const TCHAR* F = FCString::Strchr(From, C); R.AppendChar(F ? To[F - From] : FChar::ToLower(C)); }
		return R;
	}
}
