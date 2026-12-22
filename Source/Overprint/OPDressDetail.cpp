// OPDressDetail: facade composition, wall furniture, floor wear and contact zone of the town (see OPDressDetail.h, Docs/stan/detale.md).
// Rules: no collision, no tick, fixed hashes only. Below 2.2 m nothing stands out of a wall more than 15 cm (25 cm for the listed pieces); the eye zone 0.8-2.0 m stays calm
// (strong contrast and busy patterns only above 2.2 m, on the base and on the floor). Breakable walls (w), boxes (k) and the A/B medallions are never covered.
#include "OPDressDetail.h"
#include "OPKit.h"
#include "Misc/CommandLine.h"

namespace
{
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
		if (St == 0) return Grp == 2 ? FLinearColor(0.30f, 0.36f, 0.45f) : (Grp == 1 ? FLinearColor(0.34f, 0.37f, 0.42f) : FLinearColor(0.36f, 0.38f, 0.44f));
		if (St == 1) return Grp == 2 ? FLinearColor(0.58f, 0.64f, 0.72f) : FLinearColor(0.62f, 0.66f, 0.74f);
		if (St == 4) return FLinearColor(0.33f, 0.34f, 0.37f);
		if (St == 2) return FLinearColor(0.82f, 0.46f, 0.32f);
		return FLinearColor(0.9f, 0.85f, 0.8f);
	}
}

TMap<FName, int32> OPDetStat;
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
			TEXT("skirt_stones"), TEXT("rubble"), TEXT("bucket"), TEXT("rope_coil"), TEXT("tiles_stack"), TEXT("crate_e"), TEXT("crate_f"), TEXT("tarp_a"), TEXT("doorstep") };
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
		TArray<float> KidU; TArray<float> ShopDoorU;
		for (int32 Ki : C.Kids[Idx])
		{
			const FOPMapSlot& Ks = (*C.Slots)[Ki]; const float U = FVector::DotProduct(Ks.Loc - S.Loc, F.X);
			if (U < U0 - 200.f || U > U1 + 200.f) continue;
			if (Ks.Kind == TEXT("window")) AddOcc(U - 100.f, U + 100.f, Ks.Loc.Z - 18.f, Ks.Loc.Z + 195.f, Ks.Tag == TEXT("upper"));
			else if (Ks.Kind == TEXT("door")) { AddOcc(U - 125.f, U + 125.f, Base, Base + 285.f); AddOcc(U + 95.f, U + 175.f, Base + 255.f, Base + 380.f); AddOcc(U - 175.f, U - 95.f, Base + 205.f, Base + 270.f); if (Ks.Tag == TEXT("shop") && U > U0 + 140.f && U < U1 - 140.f) ShopDoorU.Add(U); }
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
		if (!bSignWall && Len >= 330.f && !bLow)
		{
			bool bGallery = false; float LastBay = -1e9f, LastFlue = -1e9f, LastArc = -1e9f, LastBut = -1e9f, LastPil = -1e9f; int32 Cnt = 0;
			for (float Cur = U0 + 110.f; Cur < U1 - 110.f; Cur += 50.f, ++Cnt)
			{
				const float R = H01(Hs, 100 + Cnt, 3); float Acc = 0.f;
				if (bTall)
				{
					Acc += Pr.Bay * RichK * 0.34f;
					if (R < Acc && Cur - LastBay > 450.f && Fits(Cur - 130.f, Cur + 130.f, Base + 330.f, Base + 715.f, true))
					{
						Wall(FName("bay_oriel_a"), Cur, 0.f, Base + 405.f, FVector(1.f), OPDetailWhite, NAME_None, CMid, true);
						AddOcc(Cur - 130.f, Cur + 130.f, Base + 330.f, Base + 720.f); Plan.NoUpperWin.Add(FVector2D(Cur - 232.f, Cur + 232.f)); LastBay = Cur; Br.Add(Cur); Cur += 120.f; continue;
					}
					Acc += Pr.Gallery * RichK * 0.28f;
					if (R < Acc && !bGallery && Len >= 560.f && Fits(Cur - 165.f, Cur + 165.f, Base + 360.f, Base + 705.f, true))
					{
						Wall(FName("gallery_a"), Cur, 0.f, Base + 400.f, FVector(1.f), OPDetailWhite, NAME_None, CMid, true);
						AddOcc(Cur - 165.f, Cur + 165.f, Base + 360.f, Base + 705.f); Plan.NoUpperWin.Add(FVector2D(Cur - 262.f, Cur + 262.f)); bGallery = true; Br.Add(Cur); Cur += 160.f; continue;
					}
				}
				if (H >= 620.f)
				{
					Acc += Pr.Flue * RichK * 0.30f;
					if (R < Acc && Cur - LastFlue > 400.f && Fits(Cur - 38.f, Cur + 38.f, Base + 250.f, T + 60.f)) { PlaceFlue(Cur); LastFlue = Cur; Br.Add(Cur); Cur += 80.f; continue; }
				}
				if (H >= 380.f)
				{
					Acc += Pr.Arcade * RichK * 0.30f;
					const float Za = H >= 560.f ? Base + 254.f : Base + 150.f;
					if (R < Acc && Cur - LastArc > 600.f && Fits(Cur - 155.f, Cur + 155.f, Za - 2.f, Za + 172.f) && Za + 172.f < T - 40.f)
					{
						Wall(FName("arcade_blind_a"), Cur, 3.f, Za, FVector(1.f), OPDetailWhite, NAME_None, CMid);
						AddOcc(Cur - 155.f, Cur + 155.f, Za - 2.f, Za + 172.f); LastArc = Cur; Br.Add(Cur); Cur += 100.f; continue;
					}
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

		// ---- B. medium: torn plaster, repaired squares, painted base zone (patches first: the base zone leaves them free)
		TArray<FVector2D> LowEx;
		{
			struct FPatchDef { const TCHAR* Key; float HW, HH; };
			static const FPatchDef Pd[3] = { { TEXT("a"), 73.f, 54.f }, { TEXT("b"), 40.f, 84.f }, { TEXT("c"), 34.f, 32.f } };
			const int32 NP = FMath::Max(1, FMath::RoundToInt(Len / 130.f));
			for (int32 k = 0; k < NP; ++k)
			{
				if (H01(Hs, 41, k) > Pr.Patch * RichK) continue;
				const float U = U0 + 110.f + H01(Hs, 42, k) * FMath::Max(1.f, Len - 220.f);
				const bool bUp = H >= 520.f && H01(Hs, 43, k) < 0.5f;
				int32 Kd = bUp ? (int32)(H01(Hs, 44, k) * 2.99f) : (H01(Hs, 44, k) < 0.5f ? 2 : 0);
				const float Sc = bUp ? 0.85f + 0.5f * H01(Hs, 45, k) : (Kd == 0 ? 0.62f : 1.0f);
				const float HW = Pd[Kd].HW * Sc, HHh = Pd[Kd].HH * Sc;
				const float Zc = bUp ? Base + 330.f + H01(Hs, 46, k) * FMath::Max(0.f, H - 330.f - 110.f - HHh) + HHh * 0.0f : Base + 64.f + HHh;
				if (bUp && Zc + HHh > T - 70.f) continue;
				if (!Fits(U - HW, U + HW, Zc - HHh, Zc + HHh) || (!bUp && NearBr(U))) continue;
				const FName Rim(*FString::Printf(TEXT("patchr_%s"), Pd[Kd].Key)), Body(*FString::Printf(TEXT("patchb_%s"), Pd[Kd].Key));
				Put(Rim, F.P(U, 3.f, Zc), Psi, FVector(Sc), HT, PlSlot, NAME_None, CMid, false, AWall, GNone, Idx, -1);
				Put(Body, F.P(U, 3.f, Zc), Psi, FVector(Sc), OPDetailWhite, NAME_None, NAME_None, CMid, false, AWall, GNone, Idx, -1);
				AddOcc(U - HW - 10.f, U + HW + 10.f, Zc - HHh - 8.f, Zc + HHh + 8.f);
				if (!bUp) LowEx.Add(FVector2D(U - HW - 4.f, U + HW + 4.f));
			}
			// repaired squares: a slightly different tone, anywhere between 1.4 and 4.5 m
			const int32 NF = FMath::RoundToInt(Len / 400.f);
			for (int32 k = 0; k < NF; ++k)
			{
				if (H01(Hs, 51, k) > 0.7f * RichK) continue;
				const float U = U0 + 110.f + H01(Hs, 52, k) * FMath::Max(1.f, Len - 220.f), Sc = 0.8f + 0.7f * H01(Hs, 53, k);
				const float Zc = Base + 150.f + H01(Hs, 54, k) * 220.f;
				if (Zc + 40.f * Sc > T - 60.f || !Fits(U - 50.f * Sc, U + 50.f * Sc, Zc - 40.f * Sc, Zc + 40.f * Sc) || NearBr(U)) continue;
				const bool bLight = H01(Hs, 55, k) < 0.5f;
				const FLinearColor Tn = bLight ? FLinearColor(HT.R * 1.07f, HT.G * 1.06f, HT.B * 1.0f) : FLinearColor(HT.R * 0.90f, HT.G * 0.91f, HT.B * 0.95f);
				Put(FName("patch_fix_a"), F.P(U, 3.f, Zc), Psi, FVector(Sc), Tn, PlSlot, NAME_None, CMid, false, AWall, GNone, Idx, -1);
				AddOcc(U - 50.f * Sc - 6.f, U + 50.f * Sc + 6.f, Zc - 40.f * Sc - 6.f, Zc + 40.f * Sc + 6.f);
			}
		}
		if (bGlass && Len >= 250.f)
		{
			// painted base zone above the plinth, 66 cm, a touch darker and cooler; a thin cream line on top
			TArray<FVector2D> Ex = LowEx;
			Ex.Add(FVector2D(U0 - 1.f, U0 + (EL.Type == 1 ? 6.f : (Len > 330.f ? 54.f : 8.f)))); Ex.Add(FVector2D(U1 - (ER.Type == 1 ? 6.f : (Len > 330.f ? 54.f : 8.f)), U1 + 1.f));
			for (int32 Ki : C.Kids[Idx])
			{
				const FOPMapSlot& Ks = (*C.Slots)[Ki]; const float U = FVector::DotProduct(Ks.Loc - S.Loc, F.X);
				if (Ks.Kind == TEXT("door")) Ex.Add(FVector2D(U - 126.f, U + 126.f));
				else if (Ks.Kind == TEXT("window") && Ks.Loc.Z < Base + 140.f) Ex.Add(FVector2D(U - 112.f, U + 112.f));
			}
			if (EL.Type == 2) Ex.Add(FVector2D(U0 - 1.f, U0 + 90.f)); if (ER.Type == 2) Ex.Add(FVector2D(U1 - 90.f, U1 + 1.f));
			Ex.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
			static const FLinearColor Dd[4] = { FLinearColor(0.80f, 0.82f, 0.84f), FLinearColor(0.82f, 0.82f, 0.82f), FLinearColor(0.78f, 0.83f, 0.88f), FLinearColor(0.88f, 0.89f, 0.9f) };
			const FLinearColor DT(HT.R * Dd[Grp & 3].R, HT.G * Dd[Grp & 3].G, HT.B * Dd[Grp & 3].B);
			float Cur = U0;
			auto Run = [&](float A, float B)
			{
				if (B - A < 60.f) return;
				const float Mid = (A + B) * 0.5f;
				if (NearBr(Mid)) return;
				Box(F.P(Mid, 3.8f, Base + 89.f), Psi, FVector(B - A, 1.6f, 66.f), PlSlot, DT, CMid, false, AWall, GNone, Idx);
				Box(F.P(Mid, 4.1f, Base + 123.f), Psi, FVector(B - A, 2.2f, 2.8f), FName("Trim"), FLinearColor(0.92f, 0.9f, 0.86f), CMid, false, AWall, GNone, Idx);
			};
			for (const FVector2D& E : Ex) { if (E.X > Cur) Run(Cur, FMath::Min(E.X, U1)); Cur = FMath::Max(Cur, E.Y); }
			if (Cur < U1) Run(Cur, U1);
		}

		// ---- B2. rain stains under the sills and blotches under the cornice, friezes below the cornice
		if (!bLow && H >= 380.f && S.Area != TEXT("baza") && S.Area != TEXT("garaz"))
		{
			const FLinearColor Dk(HT.R * 0.86f, HT.G * 0.86f, HT.B * 0.88f);
			for (int32 Ki : C.Kids[Idx])
			{
				const FOPMapSlot& Ks = (*C.Slots)[Ki]; if (Ks.Kind != TEXT("window")) continue;
				const float U = FVector::DotProduct(Ks.Loc - S.Loc, F.X); if (U < U0 + 100.f || U > U1 - 100.f) continue;
				const float Zs = Ks.Loc.Z - 6.f; if (Zs - 110.f < Base + 56.f) continue;
				for (float Sg : { -1.f, 1.f })
					if (H01(Hs, 130 + (uint32)Ki, (uint32)(Sg + 2.f)) < 0.42f * RichK && !NearBr(U))
						Put(FName("stain_a"), F.P(U + Sg * (36.f + 10.f * H01(Hs, 131, Ki)), 3.f, Zs - 55.f), Psi, FVector(0.85f + 0.5f * H01(Hs, 132, Ki)), Dk, PlSlot, NAME_None, CMid, false, AWall, GNone, Idx, -1);
			}
			if (H >= 440.f)
			{
				const int32 Nb = FMath::RoundToInt(Len / 450.f);
				for (int32 k = 0; k < Nb; ++k)
				{
					if (H01(Hs, 140, k) > 0.55f * RichK) continue;
					const float U = U0 + 80.f + H01(Hs, 141, k) * FMath::Max(1.f, Len - 160.f), Sc = 0.9f + 0.7f * H01(Hs, 142, k);
					if (Fits(U - 40.f * Sc, U + 40.f * Sc, T - 48.f - 46.f * Sc, T - 38.f)) Put(FName("stain_b"), F.P(U, 3.f, T - 40.f - 21.f * Sc), Psi, FVector(Sc), Dk, PlSlot, NAME_None, CMid, false, AWall, GNone, Idx, -1);
				}
			}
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
				if (OPDetailBreakableNear(M, F.P(Ud, -50.f, Base + 10.f), 100.f)) continue;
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
				else if (H >= 560.f && R < 0.2f + Pr.Tie * 0.5f * RichK && Fits(U - 95.f, U + 95.f, Base + 340.f, Base + 380.f))
				{
					const float Z = Base + 345.f + H01(Hs, 72, k) * FMath::Max(0.f, H - 345.f - 140.f); if (Z + 15.f > T - 90.f) continue;
					if (Fits(U - 95.f, U + 95.f, Z - 15.f, Z + 15.f)) { Wall(FName("tie_rod_a"), U, 3.f, Z, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 95.f, U + 95.f, Z - 15.f, Z + 15.f); }
				}
			}
			// tiles: a short row of 1-3 enamel pictures above 2.3 m
			const int32 Nt = FMath::RoundToInt(Len / 560.f);
			for (int32 k = 0; k < Nt; ++k)
			{
				if (H01(Hs, 80, k) > Pr.Tile * RichK) continue;
				const float U = U0 + 120.f + H01(Hs, 81, k) * FMath::Max(1.f, Len - 240.f); const int32 N = 1 + (int32)(H01(Hs, 82, k) * 2.99f);
				const float Z = Base + 262.f + (H01(Hs, 83, k) < 0.5f ? 0.f : 90.f);
				if (Z + 20.f > T - 70.f || !Fits(U - 25.f * N - 5.f, U + 25.f * N + 5.f, Z - 20.f, Z + 20.f)) continue;
				for (int32 t = 0; t < N; ++t) { static const char* const Tn[3] = { "tile_pic_a", "tile_pic_b", "tile_pic_c" }; Wall(FName(Tn[(int32)(H01(Hs, 84 + t, k) * 2.99f)]), U + (t - (N - 1) * 0.5f) * 50.f, 3.f, Z, FVector(1.f), OPDetailWhite, NAME_None, CSmall); }
				AddOcc(U - 25.f * N - 5.f, U + 25.f * N + 5.f, Z - 20.f, Z + 20.f);
			}
			// anchors, cable runs, pipes, meter boxes, bracket pots
			const int32 Na = FMath::Max(1, FMath::RoundToInt(Len / 500.f));
			for (int32 k = 0; k < Na; ++k)
			{
				const float R = H01(Hs, 90, k), U = U0 + 100.f + H01(Hs, 91, k) * FMath::Max(1.f, Len - 200.f);
				if (R < 0.25f && H >= 560.f)
				{
					const float Z = Base + 400.f + H01(Hs, 92, k) * FMath::Max(0.f, H - 400.f - 150.f);
					if (Z < T - 120.f && Fits(U - 14.f, U + 14.f, Z - 14.f, Z + 14.f)) { Wall(FName("wall_anchor_a"), U, 3.f, Z, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 14.f, U + 14.f, Z - 14.f, Z + 14.f); }
				}
				else if (R < 0.5f && H >= 480.f)
				{
					const float Z = T - 100.f;
					if (Fits(U - 100.f, U + 100.f, Z - 8.f, Z + 8.f)) { Wall(FName("cable_run_a"), U, 3.f, Z, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 100.f, U + 100.f, Z - 30.f, Z + 8.f); }
				}
				else if (R < 0.64f)
				{
					if (Fits(U - 100.f, U + 100.f, Base + 238.f, Base + 262.f)) { Wall(FName("pipe_h_a"), U, 3.f, Base + 250.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 100.f, U + 100.f, Base + 238.f, Base + 262.f); }
				}
				else if (R < 0.74f)
				{
					if (Fits(U - 30.f, U + 30.f, Base + 230.f, Base + 380.f) && !NearBr(U)) { Wall(FName("electric_box_a"), U, 3.f, Base + 232.f, FVector(1.f, 0.6f, 1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 110.f, U + 110.f, Base + 230.f, Base + 380.f); }
				}
				else if (R < 0.82f && H >= 480.f)
				{
					if (Fits(U - 20.f, U + 20.f, Base + 280.f, Base + 350.f)) { Wall(FName("bracket_pot_a"), U, 3.f, Base + 320.f, FVector(1.f), OPDetailWhite, NAME_None, CSmall); AddOcc(U - 20.f, U + 20.f, Base + 280.f, Base + 350.f); }
				}
			}
		}

		// ---- D. contact zone wall / floor (<= 25 cm from the wall): foot stones, rubble, weeds, moss, buckets, ropes, stacked tiles
		if (!bLow || Len > 300.f)
		{
			const int32 NMod = FMath::FloorToInt((Len - 160.f) / 100.f);
			for (int32 m = 0; m < NMod; ++m)
			{
				const float U = U0 + 80.f + (m + 0.5f) * 100.f;
				if (NearBr(U)) continue;
				const float R = H01(Hs, 200, m);
				if (!Fits(U - 50.f, U + 50.f, Base, Base + 30.f)) continue;
				if (R < 0.40f * RichK) Put((m + Idx) & 1 ? FName("skirt_stones_a") : FName("skirt_stones_b"), F.P(U, 0.f, Base), Psi, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AWall, GNone, Idx, -1);
				const float R2 = H01(Hs, 201, m);
				if (R2 < 0.10f && !bSite) Put(FName("rubble_a"), F.P(U + (H01(Hs, 202, m) - 0.5f) * 40.f, 2.f, Base), Psi + 180.f * (H01(Hs, 203, m) < 0.5f ? 0.f : 1.f) * 0.f, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AWall, GNone, Idx, -1);
				else if (R2 < 0.16f && !bSite) { const FName W = Pick({ "GrassTuft" }); if (!W.IsNone()) for (int32 g = 0; g < 3; ++g) Put(W, F.P(U + (g - 1) * 14.f + H01(Hs, 204, m * 3 + g) * 10.f, 5.f + H01(Hs, 205, m * 3 + g) * 4.f, Base), H01(Hs, 206, m * 3 + g) * 360.f, FVector(0.8f + 0.5f * H01(Hs, 207, m * 3 + g)), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AFree, GNone, Idx, -1); }
				else if (R2 < 0.19f && !bSite) Put(FName("bucket_a"), F.P(U, 9.5f, Base), Psi, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AGround, GNone, Idx, -1);
				else if (R2 < 0.215f && !bSite) Put(FName("rope_coil_a"), F.P(U, 1.0f, Base), H01(Hs, 208, m) * 360.f, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AGround, GNone, Idx, -1);
				else if (R2 < 0.235f && !bSite) Put(FName("tiles_stack_a"), F.P(U, 0.f, Base), Psi, FVector(1.f), OPDetailWhite, NAME_None, NAME_None, CSmall, false, AWall, GNone, Idx, -1);
				if (H01(Hs, 209, m) < 0.08f)   // moss streak on the foot of the plinth
					Box(F.P(U, 12.f, Base + 0.5f), Psi, FVector(60.f + 30.f * H01(Hs, 210, m), 14.f, 0.5f), FName("Soil"), FLinearColor(0.30f, 0.85f, 0.28f), CSmall, false, AGround, GNone, Idx);
			}
		}
		(void)Depth; (void)Uc;
		return Plan;
	}

	// ---------------------------------------------------------------------------------------------------- floor wear
	void Floor(FCtx& C)
	{
		{ FString L; for (auto& P : OPDetStat) L += FString::Printf(TEXT("%s=%d "), *P.Key.ToString(), P.Value); UE_LOG(LogTemp, Display, TEXT("OPDETSTAT %s"), *L); }
		if (!Enabled()) return;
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
			bool bG = false; int32 Left = 0; bool bB = false; int32 LeftB = 0;
			for (int32 m = 0; m < NC; ++m)
			{
				const float U = -L * 0.5f + (m + 0.5f) * 100.f;
				int32 X, Y; if (!M->WorldToCell(F.P(U, 50.f, 0.f), X, Y)) { bG = bB = false; continue; }
				const char Ch = M->GetCell(X, Y);
				const bool bOpen = OPDetailOpenCh(Ch) && !M->IsRampCell(X, Y) && FMath::Abs(M->FloorZ(X, Y) - W.Loc.Z) < 1.f;
				if (!bOpen || OPDetailSiteArea(Ar) || NearSite(F.P(U, 60.f, 0.f))) { bG = bB = false; continue; }
				if (St <= 1)
				{
					if (!bG && H01(i, m, 1) < 0.10f) { bG = true; Left = 3 + (int32)(H01(i, m, 2) * 6.f); }
					if (bG) { Put(((m + i) % 3 == 2) ? FName("drain_stone_a") : FName("gutter_a"), F.P(U, 62.f, Z), F.Psi, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CSmall, false, AFlat, GNone, -1, -1); if (--Left <= 0) bG = false; }
				}
				if (St == 1)
				{
					if (!bB && H01(i, m, 3) < 0.16f) { bB = true; LeftB = 3 + (int32)(H01(i, m, 4) * 5.f); }
					if (bB) { Put(FName("floor_border_100"), F.P(U, 36.f, Z), F.Psi, FVector(1.f), FLinearColor(0.85f, 0.83f, 0.8f), NAME_None, NAME_None, CSmall, false, AFlat, GNone, -1, -1); if (--LeftB <= 0) bB = false; }
				}
				if (H01(i, m, 5) < 0.06f) Box(F.P(U + (H01(i, m, 6) - 0.5f) * 40.f, 24.f + H01(i, m, 7) * 20.f, Z + 0.2f), F.Psi + (H01(i, m, 8) - 0.5f) * 40.f, FVector(30.f + 40.f * H01(i, m, 9), 10.f + 8.f * H01(i, m, 10), 0.5f), FName("Soil"), FLinearColor(0.30f, 0.85f, 0.28f), CSmall, false, AFlat);
			}
			// sand and leaves in inner corners
			for (int32 e = 0; e < 2; ++e)
			{
				if (Inf(W.Info, e == 0 ? TEXT("c0") : TEXT("c1")) != TEXT("inner") || OPDetailSiteArea(Ar)) continue;
				const float Ue = e == 0 ? -L * 0.5f : L * 0.5f; const float Sgn = e == 0 ? 1.f : -1.f;
				const FVector Pc = F.P(Ue + Sgn * 30.f, 30.f, 0.f); int32 X, Y; if (!M->WorldToCell(Pc, X, Y) || !OPDetailOpenCh(M->GetCell(X, Y)) || M->IsRampCell(X, Y)) continue;
				if (H01(i, e, 11) > 0.65f) continue;
				for (int32 k = 0; k < 3; ++k)
					Put(NCyl, F.P(Ue + Sgn * (24.f + k * 22.f), 24.f + k * 10.f + H01(i, e, 12 + k) * 12.f, Z + 0.35f), 0.f, FVector(0.5f - 0.1f * k, 0.36f - 0.05f * k, 0.007f), FLinearColor(0.95f, 0.85f, 0.7f), FName("Stone"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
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
			if (R < 0.028f)
			{
				const float Sx = H01(x, y, 22) < 0.5f ? -25.f : 25.f, Sy = H01(x, y, 23) < 0.5f ? -25.f : 25.f, Kt = 0.8f + 0.4f * H01(x, y, 24);
				Box(FVector(P.X + Sx, P.Y + Sy, Z0 + 0.75f), 0.f, FVector(49.f, 49.f, 0.3f), FName("Paving"), FLinearColor(Base0.R * Kt, Base0.G * Kt, Base0.B * Kt), CSmall, false, AFlat);
			}
			else if (R < 0.040f && St <= 1)   // polished walking strip over up to 5 cells
			{
				const bool bX = H01(x, y, 25) < 0.5f; const int32 Nn = 2 + (int32)(H01(x, y, 26) * 3.f);
				for (int32 k = 0; k < Nn; ++k)
				{
					const int32 cx = x + (bX ? k : 0), cy = y + (bX ? 0 : k); if (M->GetCell(cx, cy) != '.' || M->IsRampCell(cx, cy) || FMath::Abs(M->FloorZ(cx, cy) - Z0) > 1.f) break;
					const FVector Pk = M->CellCenter(cx, cy);
					Box(FVector(Pk.X, Pk.Y, Z0 + 0.7f), 0.f, bX ? FVector(100.f, 50.f, 0.2f) : FVector(50.f, 100.f, 0.2f), FName("Paving"), FLinearColor(Base0.R * 1.16f, Base0.G * 1.14f, Base0.B * 1.1f), CSmall, false, AFlat);
				}
			}
			else if (R < 0.046f && St <= 1)
			{
				bool bOk = true; for (int32 dy = -1; dy <= 1 && bOk; ++dy) for (int32 dx = -1; dx <= 1; ++dx) if (M->GetCell(x + dx, y + dy) != '.') { bOk = false; break; }
				if (!bOk) continue;
				Put(NCyl, FVector(P.X, P.Y, Z0 + 0.95f), 0.f, FVector(0.78f, 0.78f, 0.008f), FLinearColor(0.8f, 0.78f, 0.74f), FName("StoneDark"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
				Put(NCyl, FVector(P.X, P.Y, Z0 + 1.2f), 0.f, FVector(0.62f, 0.62f, 0.006f), FLinearColor::White, FName("Iron"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
				for (int32 k = 0; k < 3; ++k) Box(FVector(P.X, P.Y, Z0 + 1.55f), 60.f * k + 15.f, FVector(48.f, 2.4f, 0.4f), FName("Iron"), FLinearColor(0.7f, 0.7f, 0.7f), CSmall, false, AFlat);
			}
		}
		// damp zones around wells and fountains: three stacked darker discs
		for (const FOPMapSlot& K : S)
		{
			if (K.Kind != TEXT("prop") || !(K.Tag == TEXT("well") || K.Tag == TEXT("fountain"))) continue;
			int32 X, Y; if (!M->WorldToCell(K.Loc, X, Y)) continue;
			const FString Ar = AreaOf(X, Y); const int32 St = FloorStyle(Ar), Grp = GroupOf(Ar); const FLinearColor B0 = OPDetailFloorTint(St, Grp);
			static const float Rd[3] = { 2.8f, 2.1f, 1.5f }, Kd[3] = { 0.84f, 0.72f, 0.60f };
			for (int32 k = 0; k < 3; ++k)
				Put(NCyl, FVector(K.Loc.X + 10.f * k, K.Loc.Y - 8.f * k, K.Loc.Z + 0.7f + 0.12f * k), 0.f, FVector(Rd[k] * 2.f, Rd[k] * 1.7f, 0.004f), FLinearColor(B0.R * Kd[k], B0.G * Kd[k], B0.B * Kd[k] * 0.98f), FName("Paving"), NAME_None, CSmall, false, AFlat, GNone, -1, -1);
		}
	}
}
