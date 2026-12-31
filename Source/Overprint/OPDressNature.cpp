// OPDressNature: greenery, hanging life and skyline of the big map, from the dressing slots by fixed rules (see OPDressNature.h, Docs/stan/zielen.md).
#include "OPDressNature.h"
#include "OPMapEdit.h"
#include "OPWall.h"
#include "OPMap.h"
#include "OPCover.h"
#include "OPKitNature.h"
#include "OPDressMarks.h"
#include "OPDressDetail.h"
#include "OPLanterns.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformTime.h"

TArray<FBox2D> GArchBoxes;   // stone arch modules of this build (filled by OPDress): greenery on a jamb is on a wall too

namespace OPDN
{
	enum : uint8 { CCore = 0, CMid = 1, CSmall = 2 };
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> GSky;
	TArray<UInstancedStaticMeshComponent*> GCls[3];

	struct FRec { const FOPNatPiece* P; FTransform T; uint8 Cls; uint8 Kind; };   // Kind: 0 wall item, 1 floor item, 2 high item (>2.6 m), 3 trunk on cover
	TArray<FRec> GRec;

	float H01(uint32 A, uint32 B = 0, uint32 C = 0)
	{
		uint32 H = A * 73856093u ^ B * 19349663u ^ C * 83492791u; H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return (H & 0xFFFFFF) / 16777216.f;
	}
	FString Inf(const FString& Info, const TCHAR* Key)
	{
		TArray<FString> Parts; Info.ParseIntoArray(Parts, TEXT(";"));
		const FString Pre = FString(Key) + TEXT("=");
		for (const FString& P : Parts) if (P.StartsWith(Pre)) return P.Mid(Pre.Len());
		return FString();
	}
	struct FFace
	{
		FVector O = FVector::ZeroVector, X = FVector::XAxisVector, N = FVector::YAxisVector;
		FVector P(float U, float V, float Z) const { return FVector(O.X + X.X * U + N.X * V, O.Y + X.Y * U + N.Y * V, Z); }
	};
	FFace MakeFace(const FOPMapSlot& S)
	{
		FFace F; const float Th = FMath::DegreesToRadians(S.Yaw);
		F.O = FVector(S.Loc.X, S.Loc.Y, 0.f); F.N = FVector(FMath::Cos(Th), FMath::Sin(Th), 0.f); F.X = FVector(FMath::Sin(Th), -FMath::Cos(Th), 0.f);
		return F;
	}
	bool Blocking(char C) { return C == '#' || C == 'c' || C == 'C' || C == 'F' || C == 'w' || C == 'k'; }

	// how much greenery an area gets: 0 none (bomb sites, long gun-fight lanes), 1 sparse, 2 medium, 3 dense (yards, gardens, market)
	int32 Density(const FString& A)
	{
		static const TCHAR* const Dense[] = { TEXT("ogrod"), TEXT("dziedziniec"), TEXT("podworze_a"), TEXT("podworze_b"), TEXT("targ"), TEXT("plac"), TEXT("nisza"), TEXT("balkon"), TEXT("sklad") };
		static const TCHAR* const Mid[] = { TEXT("rynek"), TEXT("szewska"), TEXT("zaulek"), TEXT("kolanko"), TEXT("pasaz_a"), TEXT("pasaz_b"), TEXT("rzeznicza"), TEXT("kantor"), TEXT("sklep"), TEXT("arkady"), TEXT("magazyn"), TEXT("garaz") };
		static const TCHAR* const None[] = { TEXT("site_a"), TEXT("site_b"), TEXT("heaven") };
		for (const TCHAR* S : None) if (A == S) return 0;
		for (const TCHAR* S : Dense) if (A == S) return 3;
		for (const TCHAR* S : Mid) if (A == S) return 2;
		return 1;
	}
}

namespace OPDressNature
{
	using namespace OPDN;

	bool Build(AActor* Owner, USceneComponent* Root, AOPMap* Map)
	{
		const double T0 = FPlatformTime::Seconds();
		const TCHAR* CL = FCommandLine::Get();
		GRec.Reset(); for (auto& V : GCls) V.Reset(); GSky.Reset();
		if (!Owner || !Root || !Map) return true;

		// ------------------------------------------------------------------ skyline (default on)
		if (!FParse::Param(CL, TEXT("OPNoSky")))
		{
			FOPKitScatter Sky(Owner, Root);
			// modelled round the 112 x 100 m map: pushed out with the map, so that no house of the ring stands inside it
			OPKitBuildSkyline(Sky, FVector::ZeroVector, FMath::Max(1.f, FMath::Max((float)AOPMap::GW / OPMapData::OldGW, (float)AOPMap::GH / OPMapData::OldGH) * 1.02f), 0.f, 1.1f);
			Sky.Flush();
			for (int32 c = 0; c < 3; ++c) for (UInstancedStaticMeshComponent* I : Sky.Created[c]) GSky.Add(I);
		}
		if (FParse::Param(CL, TEXT("OPNoNature"))) return true;

		FOPKitScatter G(Owner, Root);
		G.ChunkCm = 2000.f; G.EditLayer = OPMapEdit::LGreen;
		const TArray<FOPMapSlot>& S = Map->GetSlots();
		TArray<FVector> Candles;   // groups of candles on the floor (their lamp hangs 45 cm over it): no flower pot in the flames
		{
			TArray<FOPLampDesc> Lamps; OPLanterns::Lamps(Map, Lamps);
			for (const FOPLampDesc& D : Lamps) { int32 X, Y; const FVector P(D.Pos); if (Map->WorldToCell(P, X, Y) && P.Z - Map->FloorZ(X, Y) < 60.f) Candles.Add(P); }
		}
		int32 NPotSkip = 0;
		auto Put = [&](const TCHAR* Name, const FVector& Pos, float Yaw, const FVector& Sc0, uint8 Cls, uint8 Kind, int32 Var = 0)
		{
			FVector Sc = Sc0;
			if (FCString::Strstr(Name, TEXT("PotPlant")))
			{
				if (Candles.ContainsByPredicate([&](const FVector& C) { return FVector::Dist2D(C, Pos) < 42.f && FMath::Abs(C.Z - Pos.Z) < 80.f; })) { ++NPotSkip; return; }
				// a pot on the floor belongs to a wall; where layout 2 opened the wall it would stand alone in the lane
				int32 X, Y;
				if (Map->WorldToCell(Pos, X, Y) && Pos.Z - Map->FloorZ(X, Y) < 30.f && !OPLanterns::HasSupport(Map, Pos)) { ++NPotSkip; return; }
				// the blades of PotPlantB turn into black smears when seen edge on (shared leaf material, mode 1): the leafy pot stands in for it
				if (FCString::Strcmp(Name, TEXT("PotPlantB")) == 0) { Name = TEXT("PotPlantA"); Sc = FVector(0.40f, 0.40f, 0.44f); }
			}
			const FOPNatPiece* P = OPKitFind(Name); if (!P) return;
			{ const FString Nm(Name); if ((Nm.StartsWith(TEXT("FlowerBox")) || Nm.Contains(TEXT("Ivy")) || Nm.Contains(TEXT("Vine")) || Nm.Contains(TEXT("Bougain"))) && OPDressDetail::GMurals.ContainsByPredicate([&](const FBox& B)
			{
				// the whole leafy panel, not only its origin, stays off a painting
				FBox L(ForceInit); const FTransform Tp(FRotator(0.f, Yaw, 0.f), Pos, Sc);
				for (int32 k = 0; k < 8; ++k) L += Tp.TransformPosition(P->BoundsMin + FVector((k & 1) ? P->Size.X : 0.f, (k & 2) ? P->Size.Y : 0.f, (k & 4) ? P->Size.Z : 0.f));
				return B.Intersect(L);
			})) return; }
			FVector At = Pos, S2 = Sc;
			// climbers stand at most 24 cm off their wall (the fairness limit is 25 cm)
			if (FCString::Strstr(Name, TEXT("IvyWall")) || FCString::Strstr(Name, TEXT("BougainWall"))) S2.X = FMath::Min(S2.X, 24.f / FMath::Max(1.f, P->BoundsMin.X + P->Size.X));
			// things spanning a lane hang with their lowest point 2.65 m or more over the floor under them
			if (Kind == 2 && !FCString::Strstr(Name, TEXT("Cypress")))
			{
				int32 X, Y;
				if (Map->WorldToCell(At, X, Y))
				{
					const float Low = FBox(P->BoundsMin, P->BoundsMin + P->Size).TransformBy(FTransform(FRotator(0.f, Yaw, 0.f), At, S2)).Min.Z;
					At.Z += FMath::Max(0.f, Map->FloorZ(X, Y) + 265.f - Low);
				}
			}
			FTransform T(FRotator(0.f, Yaw, 0.f), At, S2);
			{
				FVector Move; float Sz;
				if (!OPWall::Claim(FString(Name), FBox(P->BoundsMin, P->BoundsMin + P->Size).TransformBy(T), T.GetRotation().RotateVector(FVector::XAxisVector), Move, Sz)) return;
				T.AddToTranslation(Move);
			}
			if (G.Add(Name, T, Var, Cls)) GRec.Add({ P, T, Cls, Kind });
		};
		auto WallTop = [&](int32 X, int32 Y) -> float
		{
			if (Map->GetCell(X, Y) != '#') return -1.f;
			float Top = -1e9f; bool bTouch = false;
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				if ((!dx && !dy) || Map->GetCell(X + dx, Y + dy) == '#') continue;
				bTouch = true; Top = FMath::Max(Top, Map->FloorZ(X + dx, Y + dy));
			}
			const int32 Bm = Map->BuildingHeightM(X, Y);
			return bTouch ? Top + (Bm > 0 ? Bm : 4) * 100.f : -1.f;
		};

		// openings per wall slot
		TArray<TArray<int32>> Kids; Kids.SetNum(S.Num());
		TArray<int32> Walls;
		for (int32 i = 0; i < S.Num(); ++i) if (S[i].Kind == TEXT("wall")) Walls.Add(i);
		for (int32 k = 0; k < S.Num(); ++k)
		{
			const FOPMapSlot& K = S[k];
			if (!(K.Kind == TEXT("window") || K.Kind == TEXT("door") || K.Kind == TEXT("awning") || K.Kind == TEXT("balcony"))) continue;
			for (int32 w : Walls)
			{
				const FOPMapSlot& W = S[w];
				if (W.Area != K.Area || !FMath::IsNearlyEqual(W.Yaw, K.Yaw, 1.f)) continue;
				const FFace F = MakeFace(W); const FVector D = K.Loc - W.Loc;
				if (FMath::Abs(FVector::DotProduct(D, F.N)) > 8.f || FMath::Abs(FVector::DotProduct(D, F.X)) > W.Len * 50.f + 2.f) continue;
				Kids[w].Add(k); break;
			}
		}

		int32 NSkip = 0, NWalls = 0, NClimb = 0, NBox = 0, NPot = 0, NTree = 0, NRope = 0, NMisc = 0;
		for (int32 w : Walls)
		{
			const FOPMapSlot& W = S[w];
			if (!W.Info.Contains(TEXT("house"))) continue;
			const int32 Dn = Density(W.Area.ToString());
			const FFace F = MakeFace(W); const float L = W.Len * 100.f;
			if (L < 120.f) continue;
			// breakable or chamfered runs get nothing; so do runs whose open side is blocked
			bool bOk = true; const int32 NC = FMath::RoundToInt(W.Len);
			for (int32 c = 0; c < NC && bOk; ++c)
			{
				const float U = -L * 0.5f + (c + 0.5f) * 100.f; int32 X, Y;
				if (!Map->WorldToCell(F.P(U, -50.f, 0.f), X, Y)) { bOk = false; break; }
				const char In = Map->GetCell(X, Y); if (In == 'w' || In == 'k') bOk = false;
				if (Map->WorldToCell(F.P(U, 50.f, 0.f), X, Y) && Blocking(Map->GetCell(X, Y))) bOk = false;
			}
			if (!bOk) { ++NSkip; continue; }
			const float Fz = W.Loc.Z; ++NWalls;

			// intervals between openings
			struct FIv { float A, B; };
			TArray<FIv> Free; Free.Add({ -L * 0.5f + 40.f, L * 0.5f - 40.f });
			for (int32 k : Kids[w])
			{
				const FOPMapSlot& K = S[k];
				const float U = FVector::DotProduct(K.Loc - W.Loc, F.X);
				const float Hw = K.Len * 50.f + (K.Kind == TEXT("door") ? 45.f : 28.f);
				TArray<FIv> Nx;
				for (const FIv& I : Free)
				{
					if (U + Hw <= I.A || U - Hw >= I.B) { Nx.Add(I); continue; }
					if (U - Hw > I.A) Nx.Add({ I.A, U - Hw });
					if (U + Hw < I.B) Nx.Add({ U + Hw, I.B });
				}
				Free = Nx;
			}
			// windows: flower boxes below, doors: pots beside
			for (int32 k : Kids[w])
			{
				const FOPMapSlot& K = S[k];
				const float U = FVector::DotProduct(K.Loc - W.Loc, F.X);
				if (K.Kind == TEXT("window") && K.Len > 0.7f && K.Len < 1.6f)
				{
					const float P = Dn == 3 ? 0.7f : (Dn == 2 ? 0.45f : (Dn == 1 ? 0.12f : 0.f));
					if (K.Loc.Z - Fz < 220.f && H01(k, 3) < P)
					{
						const float Sx = K.Len / 1.27f;
						Put(TEXT("FlowerBox"), F.P(U, 0.5f, K.Loc.Z + 5.f), W.Yaw, FVector(0.6f, FMath::Clamp(Sx * 1.05f, 0.7f, 1.1f), 1.f), CSmall, 0, (int32)(H01(k, 4) * 3.f)); ++NBox;
					}
				}
				else if (K.Kind == TEXT("door") && Dn > 0)
				{
					const float P = Dn == 3 ? 0.8f : (Dn == 2 ? 0.55f : 0.2f);
					if (H01(k, 5) < P)
					{
						const int32 Np = 2 + (int32)(H01(k, 6) * 1.99f);
						for (int32 j = 0; j < Np; ++j)
						{
							const float Sd = (j & 1) ? 1.f : -1.f;
							const float Uo = U + Sd * (K.Len * 50.f + 30.f + (j / 2) * 38.f + H01(k, j, 7) * 8.f);
							if (FMath::Abs(Uo) > L * 0.5f - 40.f) continue;
							const bool bA = H01(k, j, 8) < 0.6f;
							Put(bA ? TEXT("PotPlantA") : TEXT("PotPlantB"), F.P(Uo, 20.f, K.Loc.Z - (K.Loc.Z - Fz < 20.f ? 0.f : 0.f)), W.Yaw + H01(k, j, 9) * 360.f, FVector(bA ? 0.5f : 0.38f), CSmall, 1, 0); ++NPot;
						}
					}
				}
			}
			// climbers in the free intervals
			const float P = Dn == 3 ? 0.9f : (Dn == 2 ? 0.55f : (Dn == 1 ? 0.14f : 0.f));
			for (int32 ii = 0; ii < Free.Num(); ++ii)
			{
				const FIv& I = Free[ii]; const float Wd = I.B - I.A;
				if (Wd < 110.f || H01(w, ii, 11) >= P) continue;
				const bool bIvy = H01(w, ii, 12) < 0.55f;
				const float Pw = bIvy ? 254.f : 276.f;
				const float Wc = FMath::Min(Wd - 10.f, Pw);
				const float Uc = I.A + Wd * 0.5f + (Wd - Wc) * (H01(w, ii, 13) - 0.5f) * 0.5f;
				const float Sy = FMath::Clamp(Wc / Pw, 0.4f, 1.f);
				if (OPMarks::Occupied(F.P(Uc - Wc * 0.5f, 0.f, Fz), F.P(Uc + Wc * 0.5f, 0.f, Fz))) continue;   // shelves, gates and signs of OPDressMarks stay free
				bool bCover = false;   // nothing leafy where somebody stands behind cover next to this wall: it would hide the head
				for (float Du = -Wc * 0.5f; Du <= Wc * 0.5f && !bCover; Du += 50.f) for (float Out = 50.f; Out <= 150.f; Out += 100.f)
				{
					int32 Cx, Cy; if (!Map->WorldToCell(F.P(Uc + Du, Out, Fz), Cx, Cy)) continue;
					const char Cc = Map->GetCell(Cx, Cy); if (Cc == 'c' || Cc == 'C' || Cc == 'F') { bCover = true; break; }
				}
				if (bCover) continue;
				if (bIvy) Put(TEXT("IvyWall"), F.P(Uc, 0.5f, Fz + 41.f), W.Yaw, FVector(0.45f, Sy, 1.f), CMid, 0);
				else Put(TEXT("BougainWall"), F.P(Uc, 0.5f, Fz + 50.f), W.Yaw, FVector(0.35f, Sy, 1.f), CMid, 0, H01(w, ii, 14) < 0.75f ? 0 : 2);
				Put(TEXT("FlowerBox"), F.P(Uc, 4.f, Fz + 18.f), W.Yaw, FVector(0.27f, FMath::Clamp(Wc * 0.6f / 127.f, 0.35f, 1.f), 0.5f), CMid, 0);   // it grows out of a trough at the foot of the wall
				++NClimb;
				if (Dn >= 2 && H01(w, ii, 15) < 0.5f) { Put(TEXT("WallFlowers"), F.P(Uc + (H01(w, ii, 16) - 0.5f) * 80.f, 12.f, Fz), W.Yaw + 360.f * H01(w, ii, 17), FVector(1.f), CSmall, 1, (int32)(H01(w, ii, 18) * 3.f)); ++NMisc; }
			}
			// cypress peeking over garden walls (stands on the wall top, inside the wall cells: nothing at eye height)
			if (Dn == 3 && W.Info.Contains(TEXT("low")) == false && H01(w, 21) < 0.35f)
			{
				int32 X, Y; const float U = (H01(w, 22) - 0.5f) * (L - 200.f);
				if (Map->WorldToCell(F.P(U, -50.f, 0.f), X, Y))
				{
					const float Top = WallTop(X, Y);
					if (Top > 0.f) { Put(TEXT("Cypress"), F.P(U, -50.f, Top - 4.f), H01(w, 23) * 360.f, FVector(0.8f), CMid, 2); ++NTree; }
				}
			}
		}

		for (const OPDressDetail::FSceneNat& E : OPDressDetail::GSceneNat) 
		{
			Put(*E.Name, E.Pos, E.Yaw, E.Sc, E.Cls, E.Kind, E.Var);   // hand-placed scenes (OPDressScenes.inc)
			const bool bIvy = E.Name == TEXT("IvyWall"); if (!bIvy && E.Name != TEXT("BougainWall")) continue;
			const FVector Out = FRotator(0.f, E.Yaw, 0.f).Vector(); int32 X, Y;
			if (!Map->WorldToCell(E.Pos + Out * 40.f, X, Y) || Map->IsRampCell(X, Y) || E.Pos.Z - Map->FloorZ(X, Y) > 60.f) continue;
			FVector P = E.Pos + Out * 3.5f; P.Z = Map->FloorZ(X, Y) + 18.f;
			Put(TEXT("FlowerBox"), P, E.Yaw, FVector(0.27f, FMath::Clamp(1.2f * E.Sc.Y, 0.35f, 1.f), 0.5f), CMid, 0);
		}

		// ------------------------------------------------------------------ planters: lemon pots and olive trees (trunk inside the cover cells)
		int32 PlIdx = 0;
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& K = S[i];
			if (K.Kind != TEXT("prop") || K.Tag != TEXT("planter")) continue;
			const FString Sz = Inf(K.Info, TEXT("size")); int32 Wc = 1, Hc = 1; { FString A, B; if (Sz.Split(TEXT("x"), &A, &B)) { Wc = FMath::Max(1, FCString::Atoi(*A)); Hc = FMath::Max(1, FCString::Atoi(*B)); } }
			int32 X0, Y0; if (!Map->WorldToCell(K.Loc, X0, Y0)) continue;
			const char Ch = Map->GetCell(X0, Y0); if (!Blocking(Ch) || Ch == '#') continue;
			const float Topz = K.Loc.Z + (Ch == 'C' ? 200.f : (Ch == 'F' ? 120.f : 100.f));
			const int32 Cycle = PlIdx++ % 3;
			// a crown over 1 m or 1.2 m cover sits exactly on the head of whoever stands behind it: only a low cushion there
			if (Ch != 'C') continue;   // the open box and its plant (cv_plant) come from OPDress
			else if (Cycle == 0 && Wc * Hc >= 2) { Put(TEXT("Olive"), FVector(K.Loc.X, K.Loc.Y, Topz - 6.f), H01(i, 1) * 360.f, FVector(0.8f), CMid, 3); ++NTree; }
			else if (Cycle == 1) Put(TEXT("LemonPot"), FVector(K.Loc.X, K.Loc.Y, Topz - 4.f), H01(i, 2) * 360.f, FVector(0.42f), CMid, 3);
			else { Put(TEXT("Oleander"), FVector(K.Loc.X, K.Loc.Y, Topz - 4.f), H01(i, 3) * 360.f, FVector(0.36f), CMid, 3); }
			++NPot;
		}
		// tree slots whose cell (or a neighbour) already blocks: the trunk goes there
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& K = S[i]; if (K.Kind != TEXT("tree")) continue;
			int32 X, Y; if (!OPCover::TreeCell(Map, K, X, Y)) continue;
			const FVector C = Map->CellCenter(X, Y);
			Put(TEXT("Olive"), FVector(C.X, C.Y, C.Z + (Map->GetCell(X, Y) == 'C' ? 200.f : 100.f) - 16.f), H01(i, 4) * 360.f, FVector(0.8f), CMid, 3); ++NTree;   // roots in the soil of the planter
		}

		// ------------------------------------------------------------------ ropes: laundry / bunting over lanes (slots, then lanes 3..6 m wide in the quiet areas)
		auto Rope = [&](const FVector& Left, bool bAlongY, float SpanCm, int32 Sel)
		{
			const int32 Kind = Sel % 3;   // 0 laundry, 1 bunting, 2 bunting
			const TCHAR* Nm; float Base;
			if (SpanCm <= 360.f) { Nm = Kind == 0 ? TEXT("Laundry_3") : TEXT("Bunting_3"); Base = 304.f; }
			else if (SpanCm <= 520.f) { Nm = Kind == 0 ? TEXT("Laundry_45") : TEXT("Bunting_45"); Base = 454.f; }
			else { Nm = Kind == 0 ? TEXT("Laundry_6") : TEXT("Bunting_6"); Base = 604.f; }
			const float Sc = SpanCm / Base;
			if (bAlongY) Put(Nm, Left, 0.f, FVector(1.f, Sc, 1.f), CMid, 2);
			else Put(Nm, Left, 90.f, FVector(1.f, Sc, 1.f), CMid, 2);
			++NRope;
		};
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& K = S[i]; if (K.Kind != TEXT("rope")) continue;
			const float Span = FCString::Atof(*Inf(K.Info, TEXT("span"))) * 100.f; if (Span < 250.f) continue;
			const bool bAlongY = Inf(K.Info, TEXT("axis")) != TEXT("y");
			Rope(bAlongY ? FVector(K.Loc.X, K.Loc.Y - Span * 0.5f, K.Loc.Z - 35.f) : FVector(K.Loc.X + Span * 0.5f, K.Loc.Y, K.Loc.Z - 35.f), bAlongY, Span, i);
		}
		{
			constexpr int32 GW = AOPMap::GW, GH = AOPMap::GH;
			TSet<int32> Taken;
			for (int32 pass = 0; pass < 2; ++pass)
				for (int32 y = 2; y < GH - 2; ++y) for (int32 x = 2; x < GW - 2; ++x)
				{
					if (Map->GetCell(x, y) != '.') continue;
					const FString Ak = Map->AreaKey(Map->GetCellCenter(x, y)).ToString();
					static const TCHAR* const Ok[] = { TEXT("pasaz_a"), TEXT("pasaz_b"), TEXT("szewska"), TEXT("zaulek"), TEXT("kolanko"), TEXT("rzeznicza"), TEXT("targ"), TEXT("rynek"), TEXT("nisza"), TEXT("kantor") };
					bool bOk = false; for (const TCHAR* O : Ok) if (Ak == O) bOk = true;
					if (!bOk) continue;
					// pass 0: lane running along Y (rope across X), pass 1: lane along X
					const int32 dx = pass == 0 ? 1 : 0, dy = pass == 0 ? 0 : 1;
					if (Blocking(Map->GetCell(x - dx, y - dy))) {} else continue;   // start of the free run
					int32 Wd = 0; while (Wd < 8 && Map->GetCell(x + dx * Wd, y + dy * Wd) == '.') ++Wd;
					if (Wd < 3 || Wd > 6 || Map->GetCell(x + dx * Wd, y + dy * Wd) != '#' || Map->GetCell(x - dx, y - dy) != '#') continue;
					const int32 Key = (y / 7) * 1000 + (x / 7) * 2 + pass; if (Taken.Contains(Key)) continue;
					if (H01(x, y, 31 + pass) > 0.045f * (Ak == TEXT("targ") || Ak == TEXT("rynek") ? 1.3f : 1.f)) continue;
					Taken.Add(Key);
					const FVector A = Map->CellCenter(x, y); const float Fz = A.Z;
					const float Span = Wd * 100.f;
					const FVector Left(A.X - 50.f + (pass == 0 ? 0.f : 0.f), A.Y - 50.f, Fz + 450.f);
					if (pass == 0) Rope(FVector(A.X, A.Y - 50.f, Fz + 450.f), false, Span, x + y);   // lane along Y: rope along +X
					else Rope(FVector(A.X - 50.f, A.Y, Fz + 450.f), true, Span, x + y);
					(void)Left;
				}
		}

		// ------------------------------------------------------------------ very sparse air life: drifting leaves near trees, a few dust motes and birds
		{
			int32 Cnt = 0;
			const TArray<FRec> Trees = GRec;   // Put() appends to GRec
			for (const FRec& R : Trees)
			{
				if (R.Kind != 3 || !R.P->Name || FCString::Strcmp(R.P->Name, TEXT("Olive")) != 0) continue;
				if ((Cnt++ & 1) == 0) { Put(TEXT("LeafDrift"), R.T.GetLocation() + FVector(120.f, 0.f, 440.f), 0.f, FVector(1.f), CMid, 2); ++NMisc; }
			}
			const FVector Pts[3] = { Map->GetBombsiteCenter(0), Map->GetBombsiteCenter(1), FVector::ZeroVector };
			Put(TEXT("Birds"), FVector(Pts[0].X, Pts[0].Y, 1500.f), 0.f, FVector(1.f), CMid, 2);
			Put(TEXT("Birds"), FVector(Pts[1].X, Pts[1].Y, 1700.f), 90.f, FVector(1.f), CMid, 2);
			Put(TEXT("Motes"), FVector(0.f, 0.f, 500.f), 0.f, FVector(1.f), CMid, 2);
		}

		G.Flush();
		for (int32 c = 0; c < 3; ++c) GCls[c] = G.Created[c];
		UE_LOG(LogTemp, Display, TEXT("OPNATURE walls used %d skipped %d"), NWalls, NSkip);
		UE_LOG(LogTemp, Display, TEXT("OPNATURE built: %d instances (climbers %d, flower boxes %d, pots %d (candles in the way %d), trees %d, ropes %d, misc %d) in %.0f ms"), G.NumInstances, NClimb, NBox, NPot, NPotSkip, NTree, NRope, NMisc, (FPlatformTime::Seconds() - T0) * 1000.0);

		// ------------------------------------------------------------------ fairness check (dev): nothing may hide a player between 0 and 2.2 m deeper than 25 cm from a wall, outside cover cells
		if (FParse::Param(CL, TEXT("OPDressCheck")))
		{
			int32 Bad = 0, Checked = 0;
			for (const FRec& R : GRec)
			{
				if (R.Kind == 2) { const FBox B = FBox(R.P->BoundsMin, R.P->BoundsMin + R.P->Size).TransformBy(R.T); int32 X, Y; if (Map->WorldToCell(R.T.GetLocation(), X, Y)) { const float Fz = Map->FloorZ(X, Y); if (B.Min.Z < Fz + 260.f && FCString::Strstr(R.P->Name, TEXT("Cypress")) == nullptr) { UE_LOG(LogTemp, Warning, TEXT("OPNATCHECK low hanging %s min z %.0f floor %.0f"), R.P->Name, B.Min.Z, Fz); ++Bad; } } ++Checked; continue; }
				const FBox B = FBox(R.P->BoundsMin, R.P->BoundsMin + R.P->Size).TransformBy(R.T);
				++Checked;
				if (R.Kind == 3)
				{
					// trunk / pot stand inside blocking cells: the footprint of the low part (r ~ 40 cm) must be in cover cells
					const FVector C = R.T.GetLocation(); const float Rr = 40.f * R.T.GetScale3D().X;
					for (int32 s = 0; s < 4; ++s)
					{
						int32 X, Y; const FVector Q = C + FVector((s & 1 ? 1 : -1) * Rr, (s & 2 ? 1 : -1) * Rr, 0.f);
						if (!Map->WorldToCell(Q, X, Y) || !Blocking(Map->GetCell(X, Y))) { UE_LOG(LogTemp, Warning, TEXT("OPNATCHECK trunk outside cover: %s at %.0f %.0f"), R.P->Name, C.X, C.Y); ++Bad; break; }
					}
					continue;
				}
				int32 X, Y; if (!Map->WorldToCell(R.T.GetLocation(), X, Y)) continue;
				const float Fz = Map->FloorZ(X, Y);
				if (B.Max.Z < Fz + 55.f) continue;     // knee-high things do not hide anyone
				if (B.Min.Z >= Fz + 220.f) continue;   // neither does anything wholly over head height (balcony pots, upper window boxes)
				// depth from the wall: distance of each XY corner to the nearest '#' cell
				float Depth = 0.f;
				for (int32 s = 0; s < 4; ++s)
				{
					const FVector Q(s & 1 ? B.Max.X : B.Min.X, s & 2 ? B.Max.Y : B.Min.Y, 0.f);
					int32 QX, QY; if (!Map->WorldToCell(Q, QX, QY)) continue;
					if (Map->GetCell(QX, QY) == '#') continue;
					float Dm = 1e9f;
					for (int32 dy = -2; dy <= 2; ++dy) for (int32 dx = -2; dx <= 2; ++dx)
					{
						if (Map->GetCell(QX + dx, QY + dy) != '#') continue;
						const FVector Cc = AOPMap::GetCellCenter(QX + dx, QY + dy);
						const float Ex = FMath::Max(0.f, FMath::Abs(Q.X - Cc.X) - 50.f), Ey = FMath::Max(0.f, FMath::Abs(Q.Y - Cc.Y) - 50.f);
						Dm = FMath::Min(Dm, FMath::Sqrt(Ex * Ex + Ey * Ey));
					}
					for (const FBox2D& A : GArchBoxes) Dm = FMath::Min(Dm, (float)FMath::Sqrt(A.ComputeSquaredDistanceToPoint(FVector2D(Q.X, Q.Y))));
					Depth = FMath::Max(Depth, Dm);
				}
				if (Depth > 27.f) { UE_LOG(LogTemp, Warning, TEXT("OPNATCHECK too deep (%.0f cm): %s at %.0f %.0f z %.0f"), Depth, R.P->Name, R.T.GetLocation().X, R.T.GetLocation().Y, R.T.GetLocation().Z); ++Bad; }
			}
			UE_LOG(LogTemp, Display, TEXT("OPNATCHECK %s: %d pieces checked, %d violations"), Bad ? TEXT("FAIL") : TEXT("PASS"), Checked, Bad);
		}
		return true;
	}

	void SetDetailLevel(int32 Level)
	{
		for (auto& W : GSky) if (UInstancedStaticMeshComponent* I = W.Get()) I->SetVisibility(Level >= 1);
		for (int32 c = 1; c <= 2; ++c)
		{
			const bool bShow = (c == 1) ? Level >= 1 : Level >= 2;
			for (UInstancedStaticMeshComponent* I : GCls[c]) if (I) I->SetVisibility(bShow);
		}
	}
}
