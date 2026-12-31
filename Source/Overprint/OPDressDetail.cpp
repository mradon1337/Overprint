// OPDressDetail: facade composition, wall furniture, floor wear and contact zone of the town (see OPDressDetail.h, Docs/stan/detale.md).
// Rules: no collision, no tick, fixed hashes only. Below 2.2 m nothing stands out of a wall more than 15 cm (25 cm for the listed pieces); the eye zone 0.8-2.0 m stays calm
// (strong contrast and busy patterns only above 2.2 m, on the base and on the floor). Breakable walls (w), boxes (k) and the A/B medallions are never covered.
#include "OPDressDetail.h"
#include "OPLanterns.h"
#include "OPKit.h"
#include "Misc/CommandLine.h"
#include "OPDressInternal.h"
#include "OPMap.h"
#include "OPMapRemap.h"

namespace
{
	constexpr bool kRandomScenes = false;   // the random compositions, heaps, lane overhead and dormers of round 1 (coordinator: off, scenes are hand-placed)
	struct FOPDetailRect { float U0, U1, Z0, Z1; bool bUp = false; };
	const FLinearColor OPDetailWhite(1.f, 1.f, 1.f);

	bool OPDetailBreakableNear(AOPMap* M, const FVector& P, float R)
	{
		for (float dy = -R; dy <= R; dy += 50.f) for (float dx = -R; dx <= R; dx += 50.f)
		{
			int32 X, Y; if (!M->WorldToCell(P + FVector(dx, dy, 0.f), X, Y)) continue;
			const char Ch = M->GetCell(X, Y); if (Ch == 'w') return true;
		}
		return false;
	}
	bool OPDetailSiteArea(const FString& A) { return A == TEXT("site_a") || A == TEXT("site_b") || A == TEXT("heaven"); }
	bool OPDetailOpenCh(char Ch) { return Ch == '.' || Ch == 'A' || Ch == 'B' || Ch == 'T' || Ch == 'D'; }
	/** Per district weights of the large pieces (see Docs/stan/detale.md) */
	struct FOPDetailProfile { float Bay, Gallery, Flue, Arcade, Buttress, Patch, Tile, Tie; };
	FOPDetailProfile OPDetailProfile(int32 Grp)
	{
		switch (Grp)
		{
		case 0: return { 0.30f, 0.20f, 0.12f, 0.16f, 0.14f, 0.55f, 0.40f, 0.20f };   // north / attack side: ochre houses with arcades and galleries
		case 1: return { 0.26f, 0.10f, 0.20f, 0.10f, 0.12f, 0.45f, 0.30f, 0.30f };   // centre: bays and chimneys
		case 2: return { 0.14f, 0.06f, 0.22f, 0.14f, 0.18f, 0.60f, 0.22f, 0.45f };   // south coast: plain walls, tie rods, buttresses, weathered
		default: return { 0.10f, 0.f, 0.10f, 0.10f, 0.10f, 0.30f, 0.20f, 0.15f };   // spawns: sparse
		}
	}
	FLinearColor OPDetailFloorTint(int32 St, int32 Grp)
	{
		// the same tints as the floor slabs in OPDress.cpp (DressGround)
		if (St == 0) return Grp == 2 ? FLinearColor(0.88f, 0.94f, 1.02f) : (Grp == 1 ? FLinearColor(0.96f, 0.96f, 0.96f) : FLinearColor(1.f, 0.98f, 0.98f));
		if (St == 1) return Grp == 2 ? FLinearColor(1.14f, 1.16f, 1.20f) : FLinearColor(1.22f, 1.18f, 1.18f);
		if (St == 4) return FLinearColor(0.70f, 0.70f, 0.72f);
		if (St == 2) return FLinearColor(1.30f, 0.82f, 0.62f);
		return FLinearColor(0.9f, 0.85f, 0.8f);
	}
}

#include "OPDressScenes.inc"
TMap<FName, int32> OPDetStat;
TArray<OPDressDetail::FSceneNat> OPDressDetail::GSceneNat;
TArray<FBox> OPDressDetail::GMurals;
namespace OPDressDetail
{
	using namespace OPDr;
	bool Enabled()
	{
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("OPNoDetail"));
		return !bOff;
	}

	float AllowedDepth(const FString& P)
	{
		static const TCHAR* const Deep[] = { TEXT("buttress"), TEXT("skirt_stones"), TEXT("rubble"), TEXT("bucket"), TEXT("rope_coil"), TEXT("tiles_stack"), TEXT("doorstep") };
		for (const TCHAR* D : Deep) if (P.StartsWith(D)) return 25.5f;
		return 15.5f;
	}
	bool IsDetailPiece(const FString& P)
	{
		static const TCHAR* const Names[] = { TEXT("patch"), TEXT("bay_"), TEXT("arcade_"), TEXT("gallery"), TEXT("flue_"), TEXT("buttress"), TEXT("window_e"), TEXT("window_f"), TEXT("bars_a"), TEXT("curtain"), TEXT("shutters_half"),
			TEXT("door_plank"), TEXT("door_canopy"), TEXT("tie_rod"), TEXT("wall_anchor"), TEXT("tile_pic"), TEXT("plaque"), TEXT("cable_run"), TEXT("pipe_h"), TEXT("bracket_pot"), TEXT("gutter"), TEXT("drain_stone"),
			TEXT("skirt_stones"), TEXT("rubble"), TEXT("bucket"), TEXT("rope_coil"), TEXT("tiles_stack"), TEXT("awning_b"), TEXT("laundry_a"), TEXT("sail_a"), TEXT("trellis_a"), TEXT("lamp_span"), TEXT("dormer_a"), TEXT("aerial_a"), TEXT("cluster_"), TEXT("crate_e"), TEXT("crate_f"), TEXT("tarp_a"), TEXT("doorstep"), TEXT("wa_"), TEXT("gd_") };
		for (const TCHAR* N : Names) if (P.StartsWith(N)) return true;
		return false;
	}

	FPlan Unit(FCtx& C, int32 Idx, const FFace& F, float U0, float U1, float Base, float T, int32 Depth, const FEnd& EL, const FEnd& ER, int32 Unit, bool bLow, bool bAwn, bool bHasBalc)
	{
		FPlan Plan;
		if (!Enabled()) return Plan;
		const bool bTallU = (T - Base) >= 760.f && !bLow;
		AOPMap* M = C.Map; const FOPMapSlot& S = (*C.Slots)[Idx];
		const FString AreaS = S.Area.ToString();
		const int32 Grp = GroupOf(AreaS);
		const float Len = U1 - U0, H = T - Base, Psi = F.Psi, Uc = (U0 + U1) * 0.5f;
		if (Len < 140.f) return Plan;
		const uint32 Hs = (uint32)Idx * 977u + (uint32)Unit * 61u + 5u;
		const FCol Cl = HouseColour(Grp, C.HouseK[Idx]);
		const FLinearColor HT(Cl.R, Cl.G, Cl.B); const FName PlSlot(Cl.Slot);
		FOPDetailProfile Pr = OPDetailProfile(Grp); Pr.Bay *= 2.4f; Pr.Gallery *= 2.4f; Pr.Flue *= 2.4f; Pr.Arcade *= 2.6f; Pr.Buttress *= 2.4f; Pr.Patch = FMath::Min(0.8f, Pr.Patch * 1.2f);
		const bool bSite = OPDetailSiteArea(AreaS);
		int32 SignSite = -1; for (const TPair<int32, int32>& Sg : GSigns) if (Sg.Key == Idx) SignSite = Sg.Value;
		const bool bSignWall = false;
		const float RichK = bSite ? 0.7f : 1.f;   // bomb sites stay readable
		const bool bGlass = !bLow && H >= 500.f && S.Area != TEXT("baza") && S.Area != TEXT("garaz");

		// ---- occupancy of the unit: rectangles (U range x height) that detail keeps clear
		TArray<FOPDetailRect> Occ;
		auto AddOcc = [&](float A, float B, float Z0, float Z1, bool bUp = false) { Occ.Add({ A, B, Z0, Z1, bUp }); };
		if (Len > 330.f) { AddOcc(U0, U0 + 78.f, Base, T + 100.f); AddOcc(U1 - 78.f, U1, Base, T + 100.f); } else { AddOcc(U0, U0 + 22.f, Base, T + 100.f); AddOcc(U1 - 22.f, U1, Base, T + 100.f); }
		TArray<float> KidU; TArray<float> ShopDoorU; TArray<float> StairDoorU;
		for (int32 Ki : C.Kids[Idx])
		{
			const FOPMapSlot& Ks = (*C.Slots)[Ki]; const float U = FVector::DotProduct(Ks.Loc - S.Loc, F.X);
			if (U < U0 - 200.f || U > U1 + 200.f) continue;
			if (Ks.Kind == TEXT("window")) AddOcc(U - 100.f, U + 100.f, Ks.Loc.Z - 18.f, Ks.Loc.Z + 195.f, true);
			else if (Ks.Kind == TEXT("door")) { AddOcc(U - 125.f, U + 125.f, Base, Base + 285.f); AddOcc(U + 95.f, U + 175.f, Base + 255.f, Base + 380.f, true); AddOcc(U - 175.f, U - 95.f, Base + 205.f, Base + 270.f, true); if (U > U0 + 140.f && U < U1 - 140.f) { if (Ks.Tag == TEXT("shop")) ShopDoorU.Add(U); else StairDoorU.Add(U); } }
			else if (Ks.Kind == TEXT("balcony")) { AddOcc(U - 135.f, U + 135.f, Base + 285.f, Base + 520.f); KidU.Add(U); }
			else if (Ks.Kind == TEXT("awning")) { AddOcc(U - Ks.Len * 50.f - 30.f, U + Ks.Len * 50.f + 30.f, Base + 230.f, Base + 400.f); KidU.Add(U); }
		}
		if (!bLow && H >= 400.f)   // the niche and the vent of OPDress.cpp: same hashes, same places
		{
			auto FreeK = [&](float U, float Half) { for (int32 Ki : C.Kids[Idx]) if (FMath::Abs(FVector::DotProduct((*C.Slots)[Ki].Loc - S.Loc, F.X) - U) < Half + 100.f) return false; return U - Half > U0 + 60.f && U + Half < U1 - 60.f; };
			bool bNiche = false;
			if (Len >= 400.f && H01(Hs, 21, 0) < 0.5f) { const float Un = U0 + 120.f + H01(Hs, 22, 0) * (Len - 240.f); if (FreeK(Un, 50.f)) { bNiche = true; AddOcc(Un - 70.f, Un + 70.f, Base + 100.f, Base + 270.f); } }
			if (!bNiche && Len >= 300.f && H01(Hs, 23, 0) < 0.35f) { const float Uv = U0 + 100.f + H01(Hs, 24, 0) * (Len - 200.f); if (FreeK(Uv, 40.f)) AddOcc(Uv - 60.f, Uv + 60.f, Base + 70.f, Base + 160.f); }
		}
		if (SignSite >= 0)   // the letter medallion and its arrow stay free (same geometry as PlaceSigns)
		{
			const float Dir = FVector::DotProduct(M->GetBombsiteCenter(SignSite) - S.Loc, F.X) >= 0.f ? 1.f : -1.f;
			AddOcc(-Dir * 120.f - 140.f, -Dir * 120.f + 140.f, Base + 140.f, Base + 540.f); AddOcc(Dir * 60.f - 120.f, Dir * 60.f + 120.f, Base + 300.f, Base + 520.f);
		}
		if (EL.Type == 2 || ER.Type == 2) { AddOcc(U0, U0 + 60.f, Base, T); AddOcc(U1 - 60.f, U1, Base, T); }
		auto Fits = [&](float A, float B, float Z0, float Z1, bool bTakeUp = false)
		{
			if (A < U0 + 4.f || B > U1 - 4.f) return false;
			for (const FOPDetailRect& R : Occ) if (!(bTakeUp && R.bUp) && A < R.U1 && B > R.U0 && Z0 < R.Z1 && Z1 > R.Z0) return false;
			return true;
		};
		auto NearBr = [&](float U) { return OPDetailBreakableNear(M, F.P(U, -50.f, Base + 10.f), 60.f); };
		auto Wall = [&](FName Piece, float U, float V, float Z, const FVector& Sc, const FLinearColor& Tn, FName S0, uint8 Cls, bool bSh = false)
		{
			OPDetStat.FindOrAdd(Piece)++;
			Put(Piece, F.P(U, V, Z), Psi, Sc, Tn, S0, NAME_None, Cls, bSh, AWall, GNone, Idx, -1);
		};
		OPDetStat.FindOrAdd(FName("_units"))++; if (Len >= 330.f && !bLow) OPDetStat.FindOrAdd(FName("_units330"))++; if (bTallU) OPDetStat.FindOrAdd(FName("_tall"))++;
		auto PlaceFlue = [&](float U)
		{
			const float Zb = Base + 260.f, Ztop = T + 52.f;
			Wall(FName("flue_base"), U, 0.f, Zb, FVector(1.f), OPDetailWhite, NAME_None, CMid);
			const float Rest = Ztop - 120.f - (Zb + 230.f);
			if (Rest > 20.f) { const int32 Nm = FMath::Max(1, FMath::CeilToInt(Rest / 200.f)); const float Sz = Rest / (Nm * 200.f); for (int32 i = 0; i < Nm; ++i) Wall(FName("flue_mid"), U, 0.f, Zb + 230.f + i * 200.f * Sz, FVector(1.f, 1.f, Sz), OPDetailWhite, NAME_None, CMid); }
			Wall(FName("flue_top"), U, 0.f, Ztop - 120.f, FVector(1.f), OPDetailWhite, NAME_None, CMid);
			AddOcc(U - 38.f, U + 38.f, Base + 250.f, T + 60.f);
		};

		// ---- A. large composition: breaks every long plane (bays, galleries, arcades, flues, buttresses); upper features only on houses of 2+ storeys
		TArray<float> Br; Br.Add(U0); Br.Add(U1); for (float K : KidU) Br.Add(K);
		const bool bTall = H >= 760.f && !bLow;
		// ---- A0. ONE designed composition per facade: bay with awning, gallery with laundry, blind arcade, pilasters with a lancet group, shopfront, stair door, trellis, frieze with a round window
		TArray<float> ShopAw;
		auto LaneD = [&](float U) -> float
		{
			for (float V = 30.f; V <= 760.f; V += 20.f)
			{
				int32 X, Y; if (!M->WorldToCell(F.P(U, V, S.Loc.Z + 50.f), X, Y)) return -1.f;
				const char Ch = M->GetCell(X, Y);
				if (Ch == '#') return WallTopAt(M, X, Y) > S.Loc.Z + 480.f ? V - 6.f : -1.f;
				if (!OPDetailOpenCh(Ch) && Ch != 'k') return -1.f;
			}
			return -1.f;
		};
		auto BrSpan = [&](float Cc, float W) { for (float Uq = Cc - W - 20.f; Uq <= Cc + W + 20.f; Uq += 40.f) if (NearBr(Uq)) return true; return false; };
		auto FindC = [&](float W, float Z0, float Z1, float& OutC) -> bool
		{
			const float A = U0 + W + 6.f, B = U1 - W - 6.f; if (B < A) return false;
			const int32 N = FMath::Max(1, (int32)((B - A) / 25.f) + 1), St = (int32)(H01(Hs, 298, 0) * N);
			for (int32 n = 0; n < N; ++n) { const float Uc2 = A + ((n + St) % N) * 25.f; if (Fits(Uc2 - W, Uc2 + W, Z0, Z1, true) && !BrSpan(Uc2, W)) { OutC = Uc2; return true; } }
			return false;
		};
		auto TakeWin = [&](float Cc, float W) { Plan.NoUpperWin.Add(FVector2D(Cc - W - 100.f, Cc + W + 100.f)); Br.Add(Cc); OPDetStat.FindOrAdd(FName("_comp"))++; };
		static const FLinearColor AwT[4] = { FLinearColor(0.10f, 0.42f, 0.46f), FLinearColor(0.07f, 0.14f, 0.36f), FLinearColor(0.10f, 0.36f, 0.20f), FLinearColor(0.95f, 0.90f, 0.76f) };
		const FLinearColor AwC = AwT[(int32)(H01(Hs, 310, 0) * 3.99f)];
		bool bPlacedAny = false;
		for (int32 Pass = 0; kRandomScenes && Pass < 2 && !bSignWall && Len >= 250.f && !bLow && (Pass == 0 || (Len >= 650.f && bPlacedAny)); ++Pass)
		{
			const uint32 HsC = Hs + (uint32)Pass * 131u;
			OPDetStat.FindOrAdd(FName(*FString::Printf(TEXT("_elig%d"), Pass)))++;
			static const float Wt[4][8] = { { 0.6f, 1.2f, 1.0f, 1.0f, 0.7f, 0.8f, 0.7f, 0.8f }, { 1.1f, 0.5f, 0.6f, 1.0f, 1.2f, 0.9f, 0.5f, 0.7f }, { 1.2f, 0.4f, 0.8f, 0.6f, 0.6f, 0.8f, 1.2f, 1.1f }, { 0.5f, 0.f, 0.3f, 0.3f, 0.4f, 0.8f, 0.3f, 0.3f } };
			static const float Pc[4] = { 0.95f, 0.92f, 0.9f, 0.4f };
			if (H01(HsC, 299, 0) < Pc[Grp & 3] * (bSite ? 0.85f : 1.f))
			{
				OPDetStat.FindOrAdd(FName(*FString::Printf(TEXT("_gate%d"), Pass)))++;
				int32 Ord[8]; float Sc8[8];
				for (int32 i = 0; i < 8; ++i) { Ord[i] = i; Sc8[i] = Wt[Grp & 3][i] * (0.25f + H01(HsC, 300 + i, 1)); }
				for (int32 i = 0; i < 8; ++i) for (int32 j = i + 1; j < 8; ++j) if (Sc8[Ord[j]] > Sc8[Ord[i]]) Swap(Ord[i], Ord[j]);
				bool bDone = false;
				for (int32 oi = 0; oi < 8 && !bDone; ++oi)
				{
					float Cc = 0.f;
					switch (Ord[oi])
					{
					case 0: if (bTall && FindC(130.f, Base + 250.f, Base + 720.f, Cc))
					{
						Wall(FName("bay_oriel_a"), Cc, 0.f, Base + 405.f, FVector(1.f), OPDetailWhite, NAME_None, CMid, true);
						Wall(FName("awning_b"), Cc, 3.f, Base + 305.f, FVector(1.f), AwC, NAME_None, CMid);
						AddOcc(Cc - 130.f, Cc + 130.f, Base + 250.f, Base + 720.f); TakeWin(Cc, 130.f); bDone = true; bPlacedAny = true;
					} break;
					case 1: if (bTall && Len >= 560.f && FindC(165.f, Base + 360.f, Base + 705.f, Cc))
					{
						Wall(FName("gallery_a"), Cc, 0.f, Base + 400.f, FVector(1.f), OPDetailWhite, NAME_None, CMid, true);
						AddOcc(Cc - 165.f, Cc + 165.f, Base + 360.f, Base + 705.f); TakeWin(Cc, 165.f); bDone = true; bPlacedAny = true;
						const float D = bSite ? -1.f : LaneD(Cc);
						if (D >= 330.f && D <= 700.f) Put(FName("laundry_a"), F.P(Cc, 100.f + (D - 100.f) * 0.5f, Base + 395.f), Psi + 90.f, FVector((D - 100.f) / 400.f, 1.f, 1.f), OPDetailWhite, NAME_None, NAME_None, CMid, false, AFlat, GNone, Idx, -1);
					} break;
					case 2: { const float Za = H >= 510.f ? Base + 292.f : Base + 150.f;
						if (H >= 380.f && Za + 172.f < T - 40.f && FindC(155.f, Za - 2.f, Za + 172.f, Cc))
						{
							Wall(FName("arcade_blind_a"), Cc, 3.f, Za, FVector(1.f), OPDetailWhite, NAME_None, CMid);
							AddOcc(Cc - 155.f, Cc + 155.f, Za - 2.f, Za + 172.f); TakeWin(Cc, 155.f); bDone = true; bPlacedAny = true;
						} } break;
					case 3: if (H >= 440.f && FindC(150.f, Base, Base + 400.f, Cc))
					{
						static const char* const Pn[3] = { "pilaster_a", "pilaster_b", "pilaster_c" };
						const FName Pl(Pn[(int32)(H01(HsC, 311, 0) * 2.99f)]);
						Wall(Pl, Cc - 112.f, 0.f, Base, FVector(1.f, 0.8f, 1.f), OPDetailWhite, NAME_None, CMid, true); Wall(Pl, Cc + 112.f, 0.f, Base, FVector(1.f, 0.8f, 1.f), OPDetailWhite, NAME_None, CMid, true);
						Put(FName("window_f"), F.P(Cc, 4.f, H >= 640.f ? Base + 250.f : Base + 110.f), Psi, FVector(1.f, 0.6f, 1.f), OPDetailWhite, NAME_None, NAME_None, CMid, false, AWall, GNone, Idx, -1);
						AddOcc(Cc - 150.f, Cc + 150.f, Base, Base + 400.f); TakeWin(Cc, 150.f); bDone = true; bPlacedAny = true;
					} break;
					case 4: for (float Ud : ShopDoorU)
					{
						if (BrSpan(Ud, 125.f) || !Fits(Ud - 125.f, Ud + 125.f, Base + 288.f, Base + 400.f, true)) continue;
						Wall(FName("awning_b"), Ud, 3.f, Base + 340.f, FVector(1.15f, 1.f, 1.f), AwC, NAME_None, CMid);
						Wall(FName("plaque_a"), Ud, 3.f, Base + 378.f, FVector(4.5f, 1.f, 2.2f), OPDetailWhite, NAME_None, CSmall);
						AddOcc(Ud - 125.f, Ud + 125.f, Base + 288.f, Base + 400.f); TakeWin(Ud, 125.f); ShopAw.Add(Ud); bDone = true; bPlacedAny = true; break;
					} break;
					case 5: for (float Ud : StairDoorU)
					{
						if (OPDetailBreakableNear(M, F.P(Ud, -50.f, Base + 10.f), 100.f) || !Fits(Ud - 100.f, Ud + 190.f, Base + 287.f, Base + 365.f, true)) continue;
						Wall(FName("door_canopy_a"), Ud, 3.f, Base + 292.f, FVector(1.f), OPDetailWhite, NAME_None, CMid, true);
						Wall(FName("wall_lamp"), Ud + 150.f, 0.f, Base + 320.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall);
						AddOcc(Ud - 100.f, Ud + 190.f, Base + 287.f, Base + 365.f); TakeWin(Ud, 145.f); bDone = true; bPlacedAny = true; break;
					} break;
					case 6: if (H >= 560.f && FindC(150.f, Base + 240.f, T - 70.f, Cc))
					{
						const float Hh = T - 70.f - (Base + 240.f); const int32 Ns = FMath::CeilToInt(Hh / 360.f);
						for (int32 k = 0; k < Ns; ++k) Wall(FName("trellis_a"), Cc, 0.f, Base + 240.f + k * Hh / Ns, FVector(1.f, 1.f, Hh / Ns / 360.f), OPDetailWhite, NAME_None, CMid);
						AddOcc(Cc - 100.f, Cc + 100.f, Base + 240.f, T - 70.f); TakeWin(Cc, 100.f); bDone = true; bPlacedAny = true;
					} break;
					case 7: if (H >= 500.f && Len >= 420.f && FindC(200.f, T - 240.f, T - 60.f, Cc))
					{
						static const char* const Fr[3] = { "frieze_tile_a", "frieze_wave_b", "frieze_check_c" };
						const FName Fn(Fr[(int32)(H01(HsC, 312, 0) * 2.99f)]);
						for (int32 i = 0; i < 4; ++i) Wall(Fn, Cc - 150.f + i * 100.f, 3.f, T - 82.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall);
						Put(FName("window_e"), F.P(Cc, 4.f, T - 215.f), Psi, FVector(1.f, 0.6f, 1.f), OPDetailWhite, NAME_None, NAME_None, CMid, false, AWall, GNone, Idx, -1);
						AddOcc(Cc - 200.f, Cc + 200.f, T - 240.f, T - 60.f); TakeWin(Cc, 200.f); bDone = true; bPlacedAny = true;
					} break;
					}
				}
			}
		}
		if (!bSignWall && Len >= 330.f && !bLow)
		{
			bool bGallery = false; float LastBay = -1e9f, LastFlue = -1e9f, LastArc = -1e9f, LastBut = -1e9f, LastPil = -1e9f; int32 Cnt = 0;
			for (float Cur = U0 + 110.f; Cur < U1 - 110.f; Cur += 50.f, ++Cnt)
			{
				const float R = H01(Hs, 100 + Cnt, 3); float Acc = 0.f;
				if (H >= 620.f)
				{
					Acc += Pr.Flue * RichK * 0.30f;
					if (R < Acc && Cur - LastFlue > 400.f && Fits(Cur - 38.f, Cur + 38.f, Base + 250.f, T + 60.f)) { PlaceFlue(Cur); LastFlue = Cur; Br.Add(Cur); Cur += 80.f; continue; }
				}
				if (H >= 440.f)   // pilaster rhythm between the openings
				{
					Acc += 0.20f * RichK * 0.34f;
					if (R < Acc && Cur - LastPil > 300.f && Fits(Cur - 32.f, Cur + 32.f, Base, Base + 400.f) && !NearBr(Cur))
					{
						static const char* const Pn[3] = { "pilaster_a", "pilaster_b", "pilaster_c" };
						Wall(FName(Pn[(int32)(H01(Hs, 120 + Cnt, 4) * 2.99f)]), Cur, 0.f, Base, FVector(1.f, 0.8f, 1.f), OPDetailWhite, NAME_None, CMid, true);
						AddOcc(Cur - 32.f, Cur + 32.f, Base, Base + 400.f); LastPil = Cur; Br.Add(Cur); Cur += 50.f; continue;
					}
				}
				Acc += Pr.Buttress * RichK * 0.34f;
				if (R < Acc && Cur - LastBut > 380.f && Fits(Cur - 40.f, Cur + 40.f, Base, Base + 345.f) && !NearBr(Cur))
				{
					Wall(FName("buttress_a"), Cur, 0.f, Base, FVector(1.f, 0.9f, 1.f), OPDetailWhite, NAME_None, CMid, true);
					AddOcc(Cur - 40.f, Cur + 40.f, Base, Base + 345.f); LastBut = Cur; Br.Add(Cur); Cur += 60.f; continue;
				}
			}
			Br.Sort();   // no plane longer than 6.5 m: fill the gaps
			for (int32 i = 0; i + 1 < Br.Num(); ++i)
			{
				const float A = Br[i], B = Br[i + 1];
				if (B - A <= 440.f) continue;
				const float Mid = (A + B) * 0.5f; bool bDone = false;
				for (float Off = 0.f; Off <= FMath::Min(190.f, (B - A) * 0.3f) && !bDone; Off += 30.f) for (float Sg : { -1.f, 1.f })
				{
					const float U = Mid + Sg * Off;
					if (H >= 620.f && Fits(U - 38.f, U + 38.f, Base + 250.f, T + 60.f)) { PlaceFlue(U); bDone = true; break; }
					if (Fits(U - 40.f, U + 40.f, Base, Base + 345.f) && !NearBr(U))
					{
						Wall(FName("buttress_a"), U, 0.f, Base, FVector(1.f, 0.9f, 1.f), OPDetailWhite, NAME_None, CMid, true);
						AddOcc(U - 40.f, U + 40.f, Base, Base + 345.f); bDone = true; break;
					}
				}
			}
		}

		// ---- B2. painted friezes below the cornice (surface wear is done in the material by branch sciany)
		if (!bLow && H >= 380.f && S.Area != TEXT("baza") && S.Area != TEXT("garaz"))
		{
			if (Len >= 480.f && H >= 640.f && H01(Hs, 150, 0) < (Grp == 0 ? 0.65f : (Grp == 1 ? 0.5f : (Grp == 2 ? 0.3f : 0.1f))) * RichK)
			{
				static const char* const Fr[3] = { "frieze_tile_a", "frieze_wave_b", "frieze_check_c" };
				const FName Fn(Fr[(int32)(H01(Hs, 151, 0) * 2.99f)]); const float Zf = T - 82.f;
				const int32 N = FMath::Clamp((int32)((Len - 200.f) / 100.f), 3, 9);
				const float Us = U0 + 100.f + H01(Hs, 152, 0) * FMath::Max(0.f, Len - 200.f - N * 100.f);
				if (Fits(Us, Us + N * 100.f, Zf - 12.f, Zf + 12.f)) { for (int32 i = 0; i < N; ++i) Wall(Fn, Us + 50.f + i * 100.f, 3.f, Zf, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(Us, Us + N * 100.f, Zf - 12.f, Zf + 12.f); }
			}
		}

		// ---- C. small furniture (above 2.2 m, eye zone stays calm): lamps, tie rods, anchors, tiles, plaques, canopies, cables, pipes, meter boxes, bracket pots
		if (bGlass && !bSignWall)
		{
			for (float Ud : ShopDoorU)
			{
				if (OPDetailBreakableNear(M, F.P(Ud, -50.f, Base + 10.f), 100.f) || ShopAw.Contains(Ud)) continue;
				if (H01(Hs, 60, (uint32)Ud) < 0.85f) Wall(FName("plaque_a"), Ud - 135.f, 3.f, Base + 236.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall);
				if (!bAwn && !bHasBalc && H >= 480.f && H01(Hs, 61, (uint32)Ud) < 0.55f && Fits(Ud - 95.f, Ud + 95.f, Base + 287.f, Base + 335.f))
					Wall(FName("door_canopy_a"), Ud, 3.f, Base + 292.f, FVector(1.f), OPDetailWhite, NAME_None, CMid, true);
			}
			const int32 Nm = FMath::Max(1, FMath::RoundToInt(Len / 400.f));
			for (int32 k = 0; k < Nm; ++k)
			{
				const float R = H01(Hs, 70, k);
				const float U = U0 + 90.f + H01(Hs, 71, k) * FMath::Max(1.f, Len - 180.f);
				if (H >= 480.f && R < 0.20f * RichK && Fits(U - 30.f, U + 30.f, Base + 300.f, Base + 365.f)) { Wall(FName("wall_lamp"), U, 0.f, Base + 320.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 30.f, U + 30.f, Base + 300.f, Base + 365.f); }
				// no iron tie rods: high on a moonlit wall their thin anchors read as grave crosses
			}
			// tiles: a short row of 1-3 enamel pictures above 2.3 m
			const int32 Nt = FMath::RoundToInt(Len / 560.f);
			for (int32 k = 0; k < Nt; ++k)
			{
				if (H01(Hs, 80, k) > Pr.Tile * RichK) continue;
				const float U = U0 + 120.f + H01(Hs, 81, k) * FMath::Max(1.f, Len - 240.f); const int32 N = 1 + (int32)(H01(Hs, 82, k) * 2.99f);
				const float Z = Base + 262.f + (H01(Hs, 83, k) < 0.5f ? 0.f : 90.f);
				if (Z + 20.f > T - 70.f || !Fits(U - 25.f * N - 5.f, U + 25.f * N + 5.f, Z - 20.f, Z + 20.f)) continue;
				for (int32 t = 0; t < N; ++t) { static const char* const Tn[3] = { "tile_pic_a", "tile_pic_a", "tile_pic_a" }; Wall(FName(Tn[(int32)(H01(Hs, 84 + t, k) * 2.99f)]), U + (t - (N - 1) * 0.5f) * 50.f, 3.f, Z, FVector(1.f), OPDetailWhite, NAME_None, CSmall); }
				AddOcc(U - 25.f * N - 5.f, U + 25.f * N + 5.f, Z - 20.f, Z + 20.f);
			}
			// anchors, cable runs, pipes, meter boxes, bracket pots
			const int32 Na = FMath::Max(1, FMath::RoundToInt(Len / 500.f));
			for (int32 k = 0; k < Na; ++k)
			{
				const float R = H01(Hs, 90, k), U = U0 + 100.f + H01(Hs, 91, k) * FMath::Max(1.f, Len - 200.f);
				if (R < 0.5f && H >= 480.f)
				{
					const float Z = T - 100.f;
					if (Fits(U - 100.f, U + 100.f, Z - 8.f, Z + 8.f)) { Wall(FName("cable_run_a"), U, 3.f, Z, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 100.f, U + 100.f, Z - 30.f, Z + 8.f); }
				}
				else if (R < 0.7f && H >= 480.f)
				{
					if (Fits(U - 20.f, U + 20.f, Base + 280.f, Base + 350.f)) { Wall(FName("bracket_pot_a"), U, 3.f, Base + 320.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 20.f, U + 20.f, Base + 280.f, Base + 350.f); }
				}
			}
		}

		// ---- D. contact zone wall / floor (<= 25 cm from the wall): foot stones, rubble, weeds, moss, buckets, ropes, stacked tiles
		if (!bLow || Len > 300.f)
		{
			const int32 NMod = FMath::FloorToInt((Len - 160.f) / 100.f);
			auto bRampU = [&](float U) { int32 X, Y; return C.Map->WorldToCell(F.P(U, 50.f, 0.f), X, Y) && C.Map->IsRampCell(X, Y); };
			for (int32 m = 0; m < NMod; ++m)
			{
				const float U = U0 + 80.f + (m + 0.5f) * 100.f;
				if (NearBr(U)) continue;
				const float R = H01(Hs, 200, m);
				if (!Fits(U - 50.f, U + 50.f, Base, Base + 30.f)) continue;
				if (R < 0.40f * RichK && !bRampU(U)) Put((m + Idx) & 1 ? FName("skirt_stones_a") : FName("skirt_stones_b"), F.P(U, 0.f, Base), Psi, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AWall, GNone, Idx, -1);
				const float R2 = H01(Hs, 201, m);
				if (false) {}
				else if (R2 < 0.16f && !bSite) { const FName W = Pick({ "GrassTuft" }); if (!W.IsNone()) for (int32 g = 0; g < 3; ++g) Put(W, F.P(U + (g - 1) * 14.f + H01(Hs, 204, m * 3 + g) * 10.f, 5.f + H01(Hs, 205, m * 3 + g) * 4.f, Base), H01(Hs, 206, m * 3 + g) * 360.f, FVector(0.8f + 0.5f * H01(Hs, 207, m * 3 + g)), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AFree, GNone, Idx, -1); }
				else if (R2 < 0.19f && !bSite) Put(FName("bucket_a"), F.P(U, 9.5f, Base), Psi, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AGround, GNone, Idx, -1);
			}
		}
		(void)Depth; (void)Uc;
		return Plan;
	}

	void Roof(FCtx& C, int32 Idx, const FFace& F, float RU0, float RU1, float T, int32 R, uint32 Hs)
	{
		if (!Enabled() || !kRandomScenes) return;
		const FOPMapSlot& S = (*C.Slots)[Idx]; const FString Ar = S.Area.ToString(); const int32 Grp = GroupOf(Ar);
		const float Len = RU1 - RU0; if (Len < 320.f) return;
		static const float Pd[4] = { 0.55f, 0.40f, 0.35f, 0.10f };
		const float Psi = F.Psi;
		float LastU = -1e9f;
		const int32 N = FMath::Max(1, FMath::RoundToInt(Len / 480.f));
		for (int32 k = 0; k < N; ++k)
		{
			if (H01(Hs, 400, k) > Pd[Grp & 3] * (OPDetailSiteArea(Ar) ? 0.6f : 1.f)) continue;
			const float U = RU0 + 120.f + H01(Hs, 401, k) * FMath::Max(1.f, Len - 240.f);
			if (FMath::Abs(U - LastU) < 330.f) continue;
			const float Zr = T + 3.f + (30.f + 45.f) * 0.532f - 6.f;
			Put(FName("dormer_a"), F.P(U, -45.f, Zr), Psi, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CMid, false, AFlat, GNone, Idx, -1);
			OPDetStat.FindOrAdd(FName("_dormer"))++; LastU = U;
		}
		if (H01(Hs, 402, 0) < 0.35f)
		{
			const float VR = 30.f - 176.6f * R, U = RU0 + 80.f + H01(Hs, 403, 0) * FMath::Max(1.f, Len - 160.f);
			if (FMath::Abs(U - LastU) > 160.f) { Put(FName("aerial_a"), F.P(U, VR, T + 3.f + 93.9f * R - 2.f), Psi + (H01(Hs, 404, 0) - 0.5f) * 50.f, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AFlat, GNone, Idx, -1); OPDetStat.FindOrAdd(FName("_aerial"))++; }
		}
	}

	/** overhead things across the lanes (laundry, lantern cables, sails) and heaps in dead ends / corners (merged meshes, no collision) */
	static void OPDetailLaneAndHeaps(FCtx& C)
	{
		AOPMap* M = C.Map; const TArray<FOPMapSlot>& S = *C.Slots;
		FVector Sites[2] = { M->GetBombsiteCenter(0), M->GetBombsiteCenter(1) };
		auto NearSite = [&](const FVector& P, float R) { for (const FVector& Sc : Sites) if (FVector::Dist2D(P, Sc) < R) return true; return false; };
		TSet<int64> Used;
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& W = S[i]; if (W.Kind != TEXT("wall") || W.Len < 3.f || W.Info.Contains(TEXT("low"))) continue;
			const FString Ar = W.Area.ToString(); if (OPDetailSiteArea(Ar) || Ar == TEXT("baza") || Ar == TEXT("garaz")) continue;
			const FFace F = MakeFace(W); const int32 NC = FMath::RoundToInt(W.Len); const float L = W.Len * 100.f;
			float LastU = -1e9f;
			for (int32 m = 1; m + 1 < NC; ++m)
			{
				const float U = -L * 0.5f + (m + 0.5f) * 100.f;
				if (H01(i, m, 31) > 0.30f || U - LastU < 400.f) continue;
				// distance across the lane to the opposite wall; everything between must be open floor at the same level
				float D = -1.f; bool bOk = true;
				for (float V = 30.f; V <= 700.f && bOk; V += 20.f)
				{
					int32 X, Y; if (!M->WorldToCell(F.P(U, V, W.Loc.Z + 50.f), X, Y)) { bOk = false; break; }
					const char Ch = M->GetCell(X, Y);
					if (Ch == '#') { if (WallTopAt(M, X, Y) > W.Loc.Z + 480.f) D = V - 6.f; else bOk = false; break; }
					if (!OPDetailOpenCh(Ch) || FMath::Abs(M->FloorZ(X, Y) - W.Loc.Z) > 60.f) { bOk = false; break; }
				}
				if (!bOk || D < 250.f || D > 650.f) continue;
				const FVector Mid = F.P(U, D * 0.5f, 0.f); int32 MX, MY; if (!M->WorldToCell(Mid, MX, MY) || NearSite(Mid, 1500.f)) continue;
				const int64 Key = (int64)MY * 1000 + MX; bool bClash = false; for (int32 dy = -2; dy <= 2 && !bClash; ++dy) for (int32 dx = -2; dx <= 2; ++dx) if (Used.Contains((int64)(MY + dy) * 1000 + MX + dx)) { bClash = true; break; }
				if (bClash) continue;
				Used.Add(Key); LastU = U;
				const float R = H01(i, m, 32); const float Z = W.Loc.Z;
				if (R < 0.40f) Put(FName("laundry_a"), F.P(U, D * 0.5f, Z + 392.f), F.Psi + 90.f, FVector(D / 400.f, 1.f, 1.f), FLinearColor::White, NAME_None, NAME_None, CMid, false, AFlat, GNone, -1, -1);
				else if (R < 0.72f) Put(FName("lamp_span_a"), F.P(U, D * 0.5f, Z + 405.f), F.Psi + 90.f, FVector(D / 400.f, 1.f, 1.f), FLinearColor::White, NAME_None, NAME_None, CMid, false, AFlat, GNone, -1, -1);
				else
				{
					static const FLinearColor Sl[3] = { FLinearColor(0.95f, 0.90f, 0.76f), FLinearColor(0.10f, 0.42f, 0.46f), FLinearColor(0.85f, 0.78f, 0.6f) };
					Put(FName("sail_a"), F.P(U, D * 0.5f, Z + 375.f), F.Psi, FVector(1.f, D / 300.f, 1.f), Sl[(int32)(H01(i, m, 33) * 2.99f)], NAME_None, NAME_None, CMid, false, AFlat, GNone, -1, -1);
				}
				OPDetStat.FindOrAdd(FName("_lane"))++;
			}
		}
		// heaps: dead ends (3 solid sides) and, rarely, tight corners (low and small)
		int32 NHeap = 0;
		for (int32 y = 2; y < AOPMap::GH - 2 && NHeap < 70; ++y) for (int32 x = 2; x < AOPMap::GW - 2 && NHeap < 70; ++x)
		{
			if (M->GetCell(x, y) != '.' || M->IsRampCell(x, y)) continue;
			const FString Ar = AOPMap::AreaKeyById(M->AreaId(x, y)).ToString(); if (OPDetailSiteArea(Ar) || Ar == TEXT("baza") || Ar == TEXT("garaz")) continue;
			const FVector P = M->CellCenter(x, y); if (NearSite(P, 900.f)) continue;
			const bool bE = M->GetCell(x + 1, y) == '#', bW = M->GetCell(x - 1, y) == '#', bN = M->GetCell(x, y - 1) == '#', bS = M->GetCell(x, y + 1) == '#';
			const int32 Ns = (bE ? 1 : 0) + (bW ? 1 : 0) + (bN ? 1 : 0) + (bS ? 1 : 0);
			const float R = H01(x, y, 41); const float Z0 = M->FloorZ(x, y);
			if (Ns == 3 && R < 0.8f)
			{
				const float Ox = bE ? 10.f : (bW ? -10.f : 0.f), Oy = bS ? 10.f : (bN ? -10.f : 0.f);
				Put(R < 0.4f ? FName("cluster_a") : FName("cluster_b"), FVector(P.X + Ox, P.Y + Oy, Z0 + 0.5f), H01(x, y, 42) * 360.f, FVector(0.85f), FLinearColor::White, NAME_None, NAME_None, CMid, false, AFlat, GNone, -1, -1); ++NHeap; OPDetStat.FindOrAdd(FName("_heapDead"))++;
			}
			else if (Ns == 2 && ((bE || bW) && (bN || bS)) && R < 0.22f)
			{
				const float Sx = bE ? 1.f : -1.f, Sy = bS ? 1.f : -1.f;
				Put(FName("cluster_a"), FVector(P.X + Sx * 22.f, P.Y + Sy * 22.f, Z0 + 0.5f), H01(x, y, 43) * 360.f, FVector(0.6f), FLinearColor::White, NAME_None, NAME_None, CMid, false, AFlat, GNone, -1, -1); ++NHeap; OPDetStat.FindOrAdd(FName("_heapCorner"))++;
			}
		}
	}

	// ---------------------------------------------------------------------------------------------------- floor wear
	void Floor(FCtx& C)
	{
		if (!Enabled()) return;
		if (kRandomScenes) OPDetailLaneAndHeaps(C);
		{ FString L; for (auto& P : OPDetStat) L += FString::Printf(TEXT("%s=%d "), *P.Key.ToString(), P.Value); UE_LOG(LogTemp, Display, TEXT("OPDETSTAT %s"), *L); }
		AOPMap* M = C.Map; const TArray<FOPMapSlot>& S = *C.Slots;
		FVector Sites[2] = { M->GetBombsiteCenter(0), M->GetBombsiteCenter(1) };
		auto NearSite = [&](const FVector& P) { for (const FVector& Sc : Sites) if (FVector::Dist2D(P, Sc) < 900.f) return true; return false; };
		auto AreaOf = [&](int32 X, int32 Y) { return AOPMap::AreaKeyById(M->AreaId(X, Y)).ToString(); };
		// along the house walls: gutters with drain stones, borders, moss, sand drift in the inner corners
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& W = S[i]; if (W.Kind != TEXT("wall") || W.Len < 2.f) continue;
			const FFace F = MakeFace(W); const int32 NC = FMath::RoundToInt(W.Len); const float L = W.Len * 100.f;
			const FString Ar = W.Area.ToString(); const int32 Grp = GroupOf(Ar), St = FloorStyle(Ar);
			const float Z = W.Loc.Z + 0.6f;
			// a gutter runs the whole length of its wall (never a few loose metres of it)
			const bool bG = St <= 1 && H01(i, 0, 1) < 0.22f;
			for (int32 m = 0; m < NC && bG; ++m)
			{
				const float U = -L * 0.5f + (m + 0.5f) * 100.f;
				int32 X, Y; if (!M->WorldToCell(F.P(U, 50.f, 0.f), X, Y)) continue;
				const bool bOpen = OPDetailOpenCh(M->GetCell(X, Y)) && !M->IsRampCell(X, Y) && FMath::Abs(M->FloorZ(X, Y) - W.Loc.Z) < 1.f;
				if (!bOpen || OPDetailSiteArea(Ar) || NearSite(F.P(U, 60.f, 0.f))) continue;
				Put(((m + i) % 3 == 2) ? FName("drain_stone_a") : FName("gutter_a"), F.P(U, 62.f, Z), F.Psi, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CSmall, false, AFlat, GNone, -1, -1);
			}
			// leaves in inner corners (the flat sand discs read as pale stains on the paving: removed)
			for (int32 e = 0; e < 2; ++e)
			{
				if (Inf(W.Info, e == 0 ? TEXT("c0") : TEXT("c1")) != TEXT("inner") || OPDetailSiteArea(Ar)) continue;
				const float Ue = e == 0 ? -L * 0.5f : L * 0.5f; const float Sgn = e == 0 ? 1.f : -1.f;
				const FVector Pc = F.P(Ue + Sgn * 30.f, 30.f, 0.f); int32 X, Y; if (!M->WorldToCell(Pc, X, Y) || !OPDetailOpenCh(M->GetCell(X, Y)) || M->IsRampCell(X, Y)) continue;
				if (H01(i, e, 11) > 0.65f) continue;
				const FName Lv = Pick({ "FallenLeaves" }); if (!Lv.IsNone() && H01(i, e, 15) < 0.7f) Put(Lv, F.P(Ue + Sgn * 40.f, 36.f, Z), H01(i, e, 16) * 360.f, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CSmall, false, AFlat, GNone, -1, -1);
			}
		}
		// per cell: patched slabs, polished walking strips, manholes
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			const char Ch = M->GetCell(x, y);
			if (Ch != '.' || M->IsRampCell(x, y)) continue;
			const FString Ar = AreaOf(x, y); if (OPDetailSiteArea(Ar)) continue;
			const FVector P = M->CellCenter(x, y); if (NearSite(P)) continue;
			const int32 St = FloorStyle(Ar), Grp = GroupOf(Ar); if (St == 3 || St == 4) continue;
			const float Z0 = M->FloorZ(x, y);
			const FLinearColor Base0 = OPDetailFloorTint(St, Grp);
			const float R = H01(x, y, 21);
				if (R > 0.030f && R < 0.046f && St <= 1)
			{
				bool bOk = true; for (int32 dy = -1; dy <= 1 && bOk; ++dy) for (int32 dx = -1; dx <= 1; ++dx) if (M->GetCell(x + dx, y + dy) != '.') { bOk = false; break; }
				if (!bOk) continue;
				Put(NCyl, FVector(P.X, P.Y, Z0 + 0.95f), 0.f, FVector(0.78f, 0.78f, 0.008f), FLinearColor(0.8f, 0.78f, 0.74f), FName("StoneDark"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
				Put(NCyl, FVector(P.X, P.Y, Z0 + 1.45f), 0.f, FVector(0.62f, 0.62f, 0.006f), FLinearColor(1.6f, 1.6f, 1.6f), FName("Iron"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
				for (int32 k = 0; k < 3; ++k) Box(FVector(P.X, P.Y, Z0 + 2.05f), 60.f * k + 15.f, FVector(48.f, 2.4f, 0.4f), FName("Iron"), FLinearColor(0.7f, 0.7f, 0.7f), CSmall, false, AFlat);
			}
		}
		// damp zones around wells and fountains: one disc, the material fades it into the paving
		for (const FOPMapSlot& K : S)
		{
			if (K.Kind != TEXT("prop") || !(K.Tag == TEXT("well") || K.Tag == TEXT("fountain"))) continue;
			int32 X, Y; if (!M->WorldToCell(K.Loc, X, Y)) continue;
			const FString Ar = AreaOf(X, Y); const int32 St = FloorStyle(Ar), Grp = GroupOf(Ar); const FLinearColor B0 = OPDetailFloorTint(St, Grp);
			Put(NCyl, FVector(K.Loc.X, K.Loc.Y, K.Loc.Z + 0.7f), 0.f, FVector(5.6f, 4.8f, 0.004f), B0, FName("PavingDamp"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
		}
	}

	// ------------------------------------------------------------------------------------------------ hand-placed scenes
	namespace
	{
		struct FSceneRec { FName Piece; FTransform T; FString Note; int32 Line; };
		TArray<FSceneRec> GSceneRecs;
		FLinearColor SceneTint(const FString& N)
		{
			if (N == TEXT("teal")) return FLinearColor(0.10f, 0.42f, 0.46f);
			if (N == TEXT("navy")) return FLinearColor(0.07f, 0.14f, 0.36f);
			if (N == TEXT("green")) return FLinearColor(0.10f, 0.36f, 0.20f);
			if (N == TEXT("dark")) return FLinearColor(0.34f, 0.27f, 0.28f);   // old, weathered oak
			if (N == TEXT("cream")) return FLinearColor(0.95f, 0.90f, 0.76f);
			return FLinearColor::White;
		}
	}
	/** One 2 m dado section asked for by a scene line; the sections are only placed once every door, window and pilaster stands. */
	struct FDado { FName Piece; FVector Nrm, Pos; FVector Sc; FLinearColor Tint; uint8 Cls; int32 Line; const TCHAR* Note; };

	TArray<FDado> GDados;

	/** Painted bands run from corner to corner or from opening to opening: the sections of one wall are joined, grown along the wall,
	 *  cut at frames and pilasters, and get a painted end motif where they stop in front of bare wall. Plaster damage in their way goes. */
	int32 PlaceDados(AOPMap* M, const TArray<FDado>& In)
	{
		constexpr float Grow = 2000.f;
		static const TCHAR* const Stop[] = { TEXT("door_"), TEXT("shopfront"), TEXT("shutters"), TEXT("window"), TEXT("wall_niche"), TEXT("pilaster"), TEXT("buttress"), TEXT("na_noren"), TEXT("na_boat"), TEXT("na_mon"),
			TEXT("na_net"), TEXT("arch_"), TEXT("bridge_"), TEXT("sign_"), TEXT("wall_letter"), TEXT("bars_"), TEXT("dt_"), TEXT("mu_"), TEXT("wa_"), TEXT("arcade") };
		int32 NPut = 0;
		TArray<bool> Done; Done.Init(false, In.Num());
		for (int32 g = 0; g < In.Num(); ++g)
		{
			if (Done[g]) continue;
			const FDado& D = In[g];
			const FVector N = D.Nrm.GetSafeNormal2D(), T(-N.Y, N.X, 0.f);
			const float Plane = FVector::DotProduct(D.Pos, N), Base = D.Pos.Z;
			const FVector O = N * Plane + FVector(0, 0, Base);
			const float Z0 = Base + 42.f * D.Sc.Z, Z1 = Base + 108.f * D.Sc.Z;
			auto Wall = [&](float U)
			{
				int32 X, Y; const FVector Back = O + T * U - N * 20.f, Front = O + T * U + N * 20.f;
				if (!M->WorldToCell(Back, X, Y) || M->GetCell(X, Y) != '#') return false;
				if (!M->WorldToCell(Front, X, Y) || M->GetCell(X, Y) == '#') return false;
				return FMath::Abs(M->FloorZ(X, Y) - Base) < 30.f;   // a painted band stays level over a shallow ramp
			};
			// frames, pilasters, murals and other bands on this wall, as intervals along it
			struct FCut { float A, B; bool bCap; };
			TArray<FCut> Cuts;
			ForEachPlaced([&](FName Piece, const FTransform& Pt)
			{
				FVector Mn, Mx;
				if (FMath::Abs(FVector::DotProduct(Pt.GetLocation(), N) - Plane) > 300.f || !PieceBounds(Piece, Mn, Mx)) return;
				const FString Nm = Piece.ToString();
				bool bStop = false; for (const TCHAR* Q : Stop) if (Nm.StartsWith(Q)) { bStop = true; break; }
				if (!bStop) return;
				FBox B(ForceInit); for (int32 k = 0; k < 8; ++k) B += Pt.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
				const FVector C = B.GetCenter(), E = B.GetExtent(), An = N.GetAbs(), At = T.GetAbs();
				const float Dc = FVector::DotProduct(C, N) - Plane, De = FVector::DotProduct(E, An);
				if (Dc + De < 2.f || Dc - De > 25.f || B.Max.Z < Z0 || B.Min.Z > Z1) return;
				const float Uc = FVector::DotProduct(C, T), Ue = FVector::DotProduct(E, At) - (Nm == TEXT("door_panel") ? 15.f : 0.f);   // the lintel is wider than the jambs
				Cuts.Add({ Uc - Ue - 1.f, Uc + Ue + 1.f, Nm.StartsWith(TEXT("mu_")) });
			});
			TArray<FVector2D> Want;
			for (int32 i = g; i < In.Num(); ++i)
			{
				const FDado& E = In[i];
				if (Done[i] || E.Piece != D.Piece || !E.Nrm.GetSafeNormal2D().Equals(N, 0.01f) || FMath::Abs(FVector::DotProduct(E.Pos, N) - Plane) > 1.f || FMath::Abs(E.Pos.Z - Base) > 30.f) continue;
				Done[i] = true;
				const float U = FVector::DotProduct(E.Pos, T);
				float A = U - 100.f, B = U + 100.f;
				for (float S = 0.f; S < Grow && Wall(A - 5.f); S += 10.f) A -= 10.f;
				for (float S = 0.f; S < Grow && Wall(B + 5.f); S += 10.f) B += 10.f;
				Want.Add(FVector2D(A, B));
			}
			Want.Sort([](const FVector2D& P, const FVector2D& Q) { return P.X < Q.X; });
			for (int32 i = 1; i < Want.Num(); ++i)
				if (Want[i].X <= Want[i - 1].Y + 1.f) { Want[i - 1].Y = FMath::Max(Want[i - 1].Y, Want[i].Y); Want.RemoveAt(i--); }
			for (const FVector2D& W : Want)
			{
				// free pieces of [W.X, W.Y]: wall behind, nothing in the way
				float A = W.X;
				while (A < W.Y - 1.f)
				{
					while (A < W.Y - 1.f && (!Wall(A + 5.f) || Cuts.ContainsByPredicate([&](const FCut& C) { return C.A <= A + 0.5f && C.B > A + 0.5f; })))
					{
						float Next = A + 10.f; for (const FCut& C : Cuts) if (C.A <= A + 0.5f && C.B > A + 0.5f) Next = FMath::Max(Next, C.B);
						A = Next;
					}
					if (A >= W.Y - 1.f) break;
					float B = A; while (B < W.Y - 0.5f && Wall(FMath::Min(B + 5.f, W.Y - 1.f))) B = FMath::Min(B + 10.f, W.Y);
					for (const FCut& C : Cuts) if (C.A > A && C.A < B) B = C.A;
					const float Len = B - A;
					if (Len >= 120.f)   // shorter stubs read as leftovers
					{
						const int32 K = FMath::Max(1, FMath::RoundToInt(Len / 200.f));
						for (int32 i = 0; i < K; ++i)
						{
							const FVector P = O + T * (A + Len * (i + 0.5f) / K);
							const FTransform Tr(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(N.Y, N.X)) - 90.f, 0.f), P, FVector(Len / K / 200.f, D.Sc.Y, D.Sc.Z));
							PutQ(D.Piece, P, Tr.GetRotation(), Tr.GetScale3D(), D.Tint, NAME_None, NAME_None, D.Cls, false, ARoof, GNone, -77, -1);
							GSceneRecs.Add({ D.Piece, Tr, D.Note, D.Line }); ++NPut;
							int32 X, Y; if (M->WorldToCell(P + N * 30.f, X, Y)) { RemovePlaced(TEXT("patch"), P.X, P.Y, 130.f, Base + 10.f, Base + 165.f); RemovePlaced(TEXT("vent_grille"), P.X, P.Y, 100.f + 25.f, Base + 10.f, Base + 165.f); }
						}
						// an end in front of bare wall (a mural, or the wall goes on past the longest run) gets the painted motif
						for (int32 s = 0; s < 2; ++s)
						{
							const float End = s ? B : A;
							const bool bAtCut = Cuts.ContainsByPredicate([&](const FCut& C) { return FMath::Abs((s ? C.A : C.B) - End) < 1.f; });
							const bool bCap = bAtCut ? Cuts.ContainsByPredicate([&](const FCut& C) { return C.bCap && FMath::Abs((s ? C.A : C.B) - End) < 1.f; }) : Wall(End + (s ? 5.f : -5.f));
							if (!bCap) continue;
							const FVector P = O + T * (End + (s ? -6.f : 6.f));
							const FTransform Tr(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(N.Y, N.X)) - 90.f, 0.f), P, FVector(1.f, D.Sc.Y, D.Sc.Z));
							PutQ(FName("dt_end"), P, Tr.GetRotation(), Tr.GetScale3D(), D.Tint, NAME_None, NAME_None, D.Cls, false, ARoof, GNone, -77, -1);
							GSceneRecs.Add({ FName("dt_end"), Tr, D.Note, D.Line }); ++NPut;
						}
					}
					A = FMath::Max(B, A + 10.f);
				}
			}
		}
		return NPut;
	}

	void Scenes(FCtx& C)
	{
		GSceneRecs.Reset(); GSceneNat.Reset(); GMurals.Reset();
		if (!Enabled() || FParse::Param(FCommandLine::Get(), TEXT("OPNoScenes"))) return;
		AOPMap* M = C.Map; constexpr int32 GW = AOPMap::GW, GH = AOPMap::GH;
		int32 NPut = 0, NSkip = 0, NRem = 0, NGone = 0;
		TArray<FDado>& Dados = GDados; Dados.Reset();
		TArray<FVector> Gone;   // windows and balconies that were not placed: their flower boxes and pots must not hang there alone
		bool bNew = false;   // lines after MARK_2 are written in present cells, all others in layout 1 cells
		for (int32 li = 0; li < UE_ARRAY_COUNT(GSceneLines); ++li)
		{
			FSceneLine L = GSceneLines[li]; const FString Op = L.Op;
			if (FCString::Strcmp(L.Piece, TEXT("wa_shrine")) == 0) { L.Piece = TEXT("wall_niche_a"); L.Z += 6.f; }   // the shrine was a flat cut-out at eye level; the niche has real depth
			if (Op == TEXT("MARK_B")) { if (FParse::Param(FCommandLine::Get(), TEXT("OPNoB"))) break; continue; }   // side B lines follow (-OPNoB: A-B measurements)
			if (Op == TEXT("MARK_2") || Op == TEXT("MARK_1")) { bNew = Op == TEXT("MARK_2"); continue; }
			const FVector W(((bNew ? L.X : OPMapRemap::X(L.X)) - GW * 0.5f) * 100.f, ((bNew ? L.Y : OPMapRemap::Y(L.Y)) - GH * 0.5f) * 100.f, 0.f);
			const float Th = FMath::DegreesToRadians(L.Face);
			const FVector Nrm(FMath::Cos(Th), FMath::Sin(Th), 0.f);
			const bool bWall = (Op == TEXT("K") || Op == TEXT("N") || Op == TEXT("R"));
			int32 CX, CY; M->WorldToCell(bWall ? W + Nrm * 30.f : W, CX, CY);
			const float Fz = M->FloorZ(CX, CY);
			{ const FString Nt(L.Note); if ((Nt == TEXT("arch3") || Nt == TEXT("paving") || Nt == TEXT("drain")) && FParse::Param(FCommandLine::Get(), TEXT("OPNoRound3"))) continue; }
			if (Op == TEXT("R")) { NRem += RemovePlaced(L.Piece, W.X, W.Y, L.Sx, Fz + L.Z, Fz + L.Yaw); continue; }
			// a wall that a later layout opened (a new way, a shorter house): its pieces would hang in the air
			if (Op == TEXT("K") || Op == TEXT("N"))
			{
				auto Solid = [&](float D) { int32 X, Y; M->WorldToCell(W - Nrm * D, X, Y); const char Ch = M->GetCell(X, Y); return Ch == '#' || Ch == 'w' || M->FloorZ(X, Y) > Fz + 40.f; };   // a higher deck counts as a wall
				if (!Solid(30.f) && !Solid(90.f)) { ++NGone; if (FParse::Param(FCommandLine::Get(), TEXT("OPDressCheck"))) UE_LOG(LogTemp, Display, TEXT("OPSCENE no wall behind %s at old cell %.2f,%.2f"), L.Piece, L.X, L.Y); continue; }
			}
			FVector Pos(W.X, W.Y, Fz + L.Z); FVector Sc(L.Sx, L.Sy, L.Sz);
			if (Op == TEXT("K"))   // the plaster is 3 cm thick: a window put on the bare wall line had its glass buried in it
			{
				const FString Nm(L.Piece);
				const bool bWin = Nm.StartsWith(TEXT("window_")) && !Nm.StartsWith(TEXT("window_e")) && !Nm.StartsWith(TEXT("window_f")), bLeaf = Nm.StartsWith(TEXT("shutters")) || Nm.StartsWith(TEXT("bars_")) || Nm.StartsWith(TEXT("curtain"));
				if (Nm == TEXT("plaque_a") || Nm == TEXT("poster_b")) continue;   // thinner than the plaster: only specks of them showed
				if (Nm == TEXT("na_net")) Pos += Nrm * 4.f;
				if (bWin || bLeaf) { Pos += Nrm * 4.f; Sc.Y = FMath::Min(Sc.Y, bWin ? 0.6f : 0.7f); }
			}
			if (Op == TEXT("K") || Op == TEXT("KF"))
			{
				const float Yaw = (Op == TEXT("K") ? L.Face - 90.f : L.Face) + L.Yaw;
				const FTransform T(FRotator(0.f, Yaw, 0.f), Pos, Sc);
				FVector Mn, Mx; if (!PieceBounds(FName(L.Piece), Mn, Mx)) { UE_LOG(LogTemp, Warning, TEXT("OPSCENE line %d: unknown piece %s"), li, L.Piece); continue; }
				FBox B(ForceInit); for (int32 k = 0; k < 8; ++k) B += T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
				if (Op == TEXT("K") && L.Z < 260.f)   // eye level: no part of it in front of an opening
				{
					const FVector Along(-Nrm.Y, Nrm.X, 0.f), Half = Along * (FMath::Max(FMath::Abs(Mn.X), FMath::Abs(Mx.X)) * Sc.X * 0.85f);
					auto Open = [&](const FVector& P) { int32 X, Y; M->WorldToCell(P - Nrm * 30.f, X, Y); const char Ch = M->GetCell(X, Y); return Ch != '#' && Ch != 'w' && M->FloorZ(X, Y) <= Fz + 40.f; };
					if (Open(W - Half) || Open(W + Half)) { ++NGone; continue; }
				}
				const bool bMural = FString(L.Piece).StartsWith(TEXT("mu_")); if (bMural) GMurals.Add(FBox(B.Min - FVector(30.f, 30.f, 90.f), B.Max + FVector(30.f))); if (bMural) NRem += ClearForMural(B.ExpandBy(FVector(FMath::Abs(Nrm.X) * 22.f, FMath::Abs(Nrm.Y) * 22.f, 0.f)), Gone);
				if (FString(L.Piece).StartsWith(TEXT("dt_band")) || FString(L.Piece) == TEXT("dt_tiles")) { Dados.Add({ FName(L.Piece), Nrm, Pos, FVector(L.Sx, L.Sy, L.Sz), SceneTint(L.Tint), (uint8)L.Cls, li, L.Note }); continue; }
				FString Hit; if (HitsProtected(B, Hit, FString(L.Note).Contains(TEXT("over")))) { ++NSkip; if (FString(L.Piece).StartsWith(TEXT("window")) || FString(L.Piece).StartsWith(TEXT("balcony"))) Gone.Add(Pos); UE_LOG(LogTemp, Verbose, TEXT("OPSCENE line %d (%s): SKIPPED, overlaps %s"), li, L.Piece, *Hit); continue; }
				// the eye-level layer also keeps clear of the doors, shopfronts and hanging cloth that earlier scene lines put up
				if (FString(L.Piece).StartsWith(TEXT("dt_")) && GSceneRecs.ContainsByPredicate([&](const FSceneRec& R)
				{
					const FString N = R.Piece.ToString(); if (!(N.StartsWith(TEXT("door_")) || N.StartsWith(TEXT("shopfront")) || N.StartsWith(TEXT("shutters")) || N.StartsWith(TEXT("window")) || N.StartsWith(TEXT("wall_niche")) || N.StartsWith(TEXT("na_noren")) || N.StartsWith(TEXT("pilaster")) || N.StartsWith(TEXT("buttress")) || N.StartsWith(TEXT("na_boat")))) return false;
					FVector A0, A1; if (!PieceBounds(R.Piece, A0, A1)) return false;
					FBox O(ForceInit); for (int32 k = 0; k < 8; ++k) O += R.T.TransformPosition(FVector((k & 1) ? A1.X : A0.X, (k & 2) ? A1.Y : A0.Y, (k & 4) ? A1.Z : A0.Z));
					return O.Intersect(B.ExpandBy(FVector(-6.f)));
				})) { ++NSkip; continue; }
				// the wall architecture never crosses an arch, arcade, oriel, board or painting that already stands there
				if (FString(L.Piece).StartsWith(TEXT("wa_")))
				{
					auto Crosses = [&](FName Piece, const FTransform& Pt)
					{
						const FString N = Piece.ToString();
						if (!(N.StartsWith(TEXT("arcade")) || N.StartsWith(TEXT("gallery")) || N.StartsWith(TEXT("bay_")) || N.StartsWith(TEXT("door_")) || N.StartsWith(TEXT("shopfront")) || N.StartsWith(TEXT("shutters")) || N.StartsWith(TEXT("window")) || N.StartsWith(TEXT("pilaster")) || N.StartsWith(TEXT("poster")) || N.StartsWith(TEXT("mu_")) || N.StartsWith(TEXT("dt_notice")) || N.StartsWith(TEXT("dt_prices")) || N.StartsWith(TEXT("na_noren")) || N.StartsWith(TEXT("wall_letter")) || N.StartsWith(TEXT("sign_")))) return false;
						FVector A0, A1; if (!PieceBounds(Piece, A0, A1)) return false;
						FBox O(ForceInit); for (int32 k = 0; k < 8; ++k) O += Pt.TransformPosition(FVector((k & 1) ? A1.X : A0.X, (k & 2) ? A1.Y : A0.Y, (k & 4) ? A1.Z : A0.Z));
						return O.Intersect(B.ExpandBy(FVector(-4.f)));
					};
					bool bCross = GSceneRecs.ContainsByPredicate([&](const FSceneRec& R) { return Crosses(R.Piece, R.T); });
					ForEachPlaced([&](FName Piece, const FTransform& Pt) { if (!bCross && FVector::DistSquared2D(Pt.GetLocation(), Pos) < 500.f * 500.f && Crosses(Piece, Pt)) bCross = true; });
					if (bCross) { ++NSkip; UE_LOG(LogTemp, Verbose, TEXT("OPSCENE line %d (%s): SKIPPED, crosses the facade"), li, L.Piece); continue; }
				}
				PutQ(FName(L.Piece), Pos, T.GetRotation(), T.GetScale3D(), SceneTint(L.Tint), NAME_None, NAME_None, (uint8)L.Cls, false, ARoof, GNone, -77, -1);
				GSceneRecs.Add({ FName(L.Piece), T, L.Note, li }); ++NPut;
				if (bMural || FString(L.Piece) == TEXT("dt_notice") || FString(L.Piece) == TEXT("dt_prices"))
				{
					const FVector Ext = B.GetExtent(), An = Nrm.GetAbs();
					OPLanterns::KeepClear(B.GetCenter() - Nrm * FVector::DotProduct(Ext, An), Nrm, FMath::Abs(Ext.X * An.Y) + FMath::Abs(Ext.Y * An.X), B.Min.Z, B.Max.Z);
				}
			}
			else if (Op == TEXT("RP"))
			{
				const FVector W1(((bNew ? L.Sx : OPMapRemap::X(L.Sx)) - GW * 0.5f) * 100.f, ((bNew ? L.Sy : OPMapRemap::Y(L.Sy)) - GH * 0.5f) * 100.f, 0.f);
				const FString Nm = L.Piece; const FVector D = W1 - W; const float Len = D.Size2D(); if (Len < 100.f) continue;
				const float Base = Nm.EndsWith(TEXT("_3")) ? 304.f : (Nm.EndsWith(TEXT("_45")) ? 454.f : 604.f);
				const float AnchorZ = 0.f;   // the origin of the rope pieces is at the anchors
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-D.X / Len, D.Y / Len));
				GSceneNat.Add({ L.Piece, FVector(W.X, W.Y, Fz + L.Z - AnchorZ), Yaw, FVector(1.f, Len / Base, 1.f), 0, (uint8)L.Cls, 2 }); ++NPut;
			}
			else if (Op == TEXT("FB"))
			{
				const FName Pc(L.Piece); FVector Mn, Mx; if (!PieceBounds(Pc, Mn, Mx)) continue;
				for (int32 side = -1; side <= 1; side += 2)
				{
					for (float u = -L.Sx + 50.f; u < L.Sx; u += 100.f) PutQ(Pc, FVector(W.X + u, W.Y + side * L.Sy, Fz + L.Z), FQuat(FRotator(0.f, 0.f, 0.f)), FVector(1.f), FLinearColor::White, NAME_None, NAME_None, (uint8)L.Cls, false, ARoof, GNone, -77, -1);
					for (float v = -L.Sy + 50.f + 100.f; v < L.Sy - 50.f; v += 100.f) PutQ(Pc, FVector(W.X + side * L.Sx, W.Y + v, Fz + L.Z), FQuat(FRotator(0.f, 90.f, 0.f)), FVector(1.f), FLinearColor::White, NAME_None, NAME_None, (uint8)L.Cls, false, ARoof, GNone, -77, -1);
				}
				++NPut;
			}
			else if (Op == TEXT("N") || Op == TEXT("NF"))
			{
				const float Yaw = L.Face + L.Yaw;
				if (Gone.ContainsByPredicate([&](const FVector& G) { return FVector::Dist2D(G, Pos) < 70.f && FMath::Abs(G.Z - Pos.Z) < 100.f; })) { ++NSkip; continue; }
				GSceneNat.Add({ L.Piece, Pos, Yaw, FVector(L.Sx, L.Sy, L.Sz), 0, (uint8)L.Cls, (uint8)(Op == TEXT("N") ? 0 : 1) }); ++NPut;
			}
		}
		UE_LOG(LogTemp, Display, TEXT("OPSCENE placed %d lines, skipped %d (protected pieces), removed %d base pieces, left out %d whose wall is gone"), NPut, NSkip, NRem, NGone);
	}
	void Bands(AOPMap* M)
	{
		const int32 N = PlaceDados(M, GDados);
		UE_LOG(LogTemp, Display, TEXT("OPSCENE bands placed %d"), N);
		GDados.Reset();
	}
	int32 SceneCheck(AOPMap* M)
	{
		int32 NBad = 0;
		auto Blocked = [&](int32 X, int32 Y) { const char Ch = M->GetCell(X, Y); return Ch == '#' || Ch == 'c' || Ch == 'C' || Ch == 'F' || Ch == 'w' || Ch == 'k'; };
		for (const FSceneRec& R : GSceneRecs)
		{
			FVector Mn, Mx; if (!PieceBounds(R.Piece, Mn, Mx)) continue;
			const bool bCorner = R.Note.Contains(TEXT("corner"));
			float Z0 = 1e9f, Z1 = -1e9f;
			for (int32 k = 0; k < 8; ++k) { const FVector W = R.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z)); Z0 = FMath::Min(Z0, W.Z); Z1 = FMath::Max(Z1, W.Z); }
			const int32 CX0 = 0; (void)CX0;
			int32 CX, CY; M->WorldToCell(R.T.GetLocation(), CX, CY); const float Fl = M->FloorZ(CX, CY);
			const float Lo = Z0 - Fl, Hi = Z1 - Fl;
			if (Hi < 8.f) continue;   // floor coverings
			float Limit = Lo >= 260.f ? 150.f : (bCorner ? 60.f : 15.5f);
			if (bCorner && Hi > 70.f) { ++NBad; UE_LOG(LogTemp, Display, TEXT("OPDRESS FAIL scene line %d %s: corner heap %.0f cm high (max 70)"), R.Line, *R.Piece.ToString(), Hi); continue; }
			float Worst = 0.f; FVector WorstAt = FVector::ZeroVector;
			const FVector Ext = (Mx - Mn) * 0.5f, Ctr = (Mx + Mn) * 0.5f;
			const int32 NX = FMath::Max(1, FMath::CeilToInt(Ext.X * 2.f * FMath::Abs(R.T.GetScale3D().X) / 8.f)), NY = FMath::Max(1, FMath::CeilToInt(Ext.Y * 2.f * FMath::Abs(R.T.GetScale3D().Y) / 8.f));
			if (NX * NY > 40000) continue;
			for (int32 ix = 0; ix <= NX; ++ix) for (int32 iy = 0; iy <= NY; ++iy)
			{
				const FVector Lc(Ctr.X - Ext.X + ix * (Ext.X * 2.f / NX), Ctr.Y - Ext.Y + iy * (Ext.Y * 2.f / NY), 0.f);
				const FVector W = R.T.TransformPosition(FVector(Lc.X, Lc.Y, Ctr.Z));
				int32 X, Y; if (!M->WorldToCell(W, X, Y) || Blocked(X, Y)) continue;
				float D = 1e9f;
				for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
				{
					if (!Blocked(X + dx, Y + dy)) continue;
					const float MinX = (X + dx - AOPMap::GW / 2) * 100.f, MinY = (Y + dy - AOPMap::GH / 2) * 100.f;
					const float DX = FMath::Max(MinX - W.X, FMath::Max(0.f, W.X - (MinX + 100.f))), DY = FMath::Max(MinY - W.Y, FMath::Max(0.f, W.Y - (MinY + 100.f)));
					D = FMath::Min(D, FMath::Sqrt(DX * DX + DY * DY));
				}
				if (D < 1e8f && D > Worst) { Worst = D; WorstAt = W; }
			}
			if (Worst > Limit) { ++NBad; UE_LOG(LogTemp, Display, TEXT("OPDRESS FAIL scene line %d %s: %.1f cm out of the wall at (%.0f,%.0f), z %.0f..%.0f (limit %.0f)"), R.Line, *R.Piece.ToString(), Worst, WorstAt.X, WorstAt.Y, Lo, Hi, Limit); }
		}
		return NBad;
	}
}
