// OPDressMarks: landmarks (clock tower, dome tower), orientation signs, bridges, spawn squares, market, plaza and lane accents. See OPDressMarks.h, Docs/stan/znaki.md.
// Decoration only. Rules that make it safe for play (checked by -OPDressCheck):
//  - walkable cells: nothing between 0 and 2.2 m deeper than 25 cm from a solid cell, except pieces that FILL a solid cover cell (tents over tent covers, goods <= 12 cm above cover);
//  - no piece touches a breakable (w / k) below 4.2 m, nothing overlaps windows/doors/niches of the base dressing;
//  - everything is a fixed function of the grid and the slots: same on every machine, no randomness, no tick.
#include "OPDressMarks.h"
#include "OPLanterns.h"
#include "OPWall.h"
#include "OPMap.h"
#include "OPMapRemap.h"
#include "OPKit.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Algo/Sort.h"
#include "CollisionQueryParams.h"
#include "HAL/PlatformTime.h"
#include "Misc/Parse.h"

namespace OPMarksNS
{
	enum EK : uint8 { KWall = 0, KFill = 1, KFlat = 2, KHigh = 3, KBridge = 4, KTower = 5, KRoof = 6 };
	enum { CCore = 0, CMid = 1, CSmall = 2 };
	constexpr int32 GWc = AOPMap::GW, GHc = AOPMap::GH;

	struct FItem { FName Piece; FVector Pos; FQuat Q; FVector Sc; EK Kind; FVector Mn, Mx; int32 Tag = 0; };
	struct FRun { FVector O, N, X; float Psi = 0.f, Len = 0.f, Floor = 0.f, Top = 0.f; FString Area; int32 Id = 0; };
	struct FFace
	{
		FVector O = FVector::ZeroVector, X = FVector::XAxisVector, N = FVector::YAxisVector; float Psi = 0.f, Floor = 0.f;
		FVector P(float U, float V, float Z) const { return FVector(O.X + X.X * U + N.X * V, O.Y + X.Y * U + N.Y * V, Floor + Z); }
		FQuat Q() const { return FQuat(FRotator(0.f, Psi, 0.f)); }
	};
	struct FSignRec { FString Name; int32 Site = 0; FVector Centre = FVector::ZeroVector, X = FVector::ZeroVector, N = FVector::ZeroVector; float S = 1.f; FVector2D Dir = FVector2D::ZeroVector; FVector2D MapDir = FVector2D::ZeroVector; bool bMapDir = false; };
	struct FBridgeRec { FName Piece; FVector Pos; float Psi = 0.f; int32 Span = 0; bool bCrossY = false; FString Area; };
	struct FTowerRec { FName Piece; FVector Pos; float Half = 0.f; float Base = 0.f; float Belfry = 0.f; int32 Site = 0; };

	TArray<FItem> GItems;
	TArray<FBox> GOcc;
	TArray<FRun> GRuns;
	TArray<FSignRec> GSigns;
	TArray<FBridgeRec> GBridges;
	TArray<FTowerRec> GTowers;
	TArray<FString> GMsgs;
	TArray<FVector> GStatues;
	FOPMarksSink GS;
	TWeakObjectPtr<AOPMap> GMapPtr;
	TSet<int32> GCut;
	int32 GNoEye = 0;
	const FName NCube(TEXT("$cube")), NCyl(TEXT("$cyl"));
	const FLinearColor White = FLinearColor::White;

	float H01(uint32 A, uint32 B = 0, uint32 C = 0)
	{
		uint32 H = A * 73856093u ^ B * 19349663u ^ C * 83492791u ^ 0x9e3779b9u; H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return (H & 0xFFFFFF) / 16777216.f;
	}
	/** layout 1 cell coordinates (everything written by hand in this file) -> world */
	FVector CellW(float X, float Y, float Z = 0.f) { return FVector((OPMapRemap::X(X) - GWc * 0.5f) * 100.f, (OPMapRemap::Y(Y) - GHc * 0.5f) * 100.f, Z); }
	float FloorAtOld(AOPMap* M, float X, float Y) { return M->FloorZ((int32)OPMapRemap::X(X), (int32)OPMapRemap::Y(Y)); }
	bool Bounds(FName P, FVector& Mn, FVector& Mx)
	{
		if (P == NCube || P == NCyl) { Mn = FVector(-50.f); Mx = FVector(50.f); return true; }
		if (const FOPKitPiece* K = FOPKit::Find(P)) { Mn = K->BMin; Mx = K->BMax; return true; }
		return false;
	}
	FBox WorldBox(const FItem& I)
	{
		FBox B(ForceInit);
		for (int32 k = 0; k < 8; ++k) B += FTransform(I.Q, I.Pos, I.Sc).TransformPosition(FVector((k & 1) ? I.Mx.X : I.Mn.X, (k & 2) ? I.Mx.Y : I.Mn.Y, (k & 4) ? I.Mx.Z : I.Mn.Z));
		return B;
	}
	void PutQ(FName Piece, const FVector& Pos, const FQuat& Q, const FVector& Sc, FName S0, FName S1, int32 Cls, bool bSh, EK Kind, const FLinearColor& Tint = FLinearColor::White, int32 Tag = 0)
	{
		FItem It; It.Piece = Piece; It.Pos = Pos; It.Q = Q; It.Sc = Sc; It.Kind = Kind; It.Tag = Tag;
		if (!Bounds(Piece, It.Mn, It.Mx)) return;
		GS.Put(Piece, Q, Pos, Sc, Tint, S0, S1, Cls, bSh);
		GItems.Add(It);
	}
	void Put(FName Piece, const FVector& Pos, float Yaw, const FVector& Sc, FName S0, FName S1, int32 Cls, bool bSh, EK Kind, const FLinearColor& Tint = FLinearColor::White)
	{
		PutQ(Piece, Pos, FQuat(FRotator(0.f, Yaw, 0.f)), Sc, S0, S1, Cls, bSh, Kind, Tint);
	}
	void Cube(const FVector& Pos, const FQuat& Q, const FVector& SizeCm, FName Slot, EK Kind, int32 Cls = CMid, const FLinearColor& Tint = FLinearColor::White)
	{
		PutQ(NCube, Pos, Q, SizeCm / 100.f, Slot, NAME_None, Cls, false, Kind, Tint);
	}
	void CubeF(const FFace& F, float U, float V, float Z, FVector SizeCm, FName Slot, EK Kind, int32 Cls = CMid, const FLinearColor& Tint = FLinearColor::White)
	{
		Cube(F.P(U, V, Z), F.Q(), SizeCm, Slot, Kind, Cls, Tint);   // size: X along the wall, Y out of the wall, Z up; Z is the CENTRE height
	}
	FFace FaceOf(const FRun& R) { FFace F; F.O = R.O; F.X = R.X; F.N = R.N; F.Psi = R.Psi; F.Floor = R.Floor; return F; }

	bool FreeBox(const FBox& B)
	{
		if (GS.Overlaps && GS.Overlaps(B)) return false;
		for (const FBox& O : GOcc) if (O.Intersect(B)) return false;
		return true;
	}
	/** World box of a wall region: U range, V range (out of the wall), absolute Z range. */
	FBox RegionBox(const FFace& F, float U0, float U1, float V0, float V1, float Z0, float Z1)
	{
		FBox B(ForceInit);
		for (int32 k = 0; k < 4; ++k) { const FVector P = F.P((k & 1) ? U1 : U0, (k & 2) ? V1 : V0, 0.f); B += FVector(P.X, P.Y, F.Floor + FMath::Max(Z0, 4.f)); B += FVector(P.X, P.Y, F.Floor + Z1); }
		return B;
	}
	bool TakeRegion(const FFace& F, float U0, float U1, float V1, float Z0, float Z1)
	{
		const FBox B = RegionBox(F, U0, U1, 3.5f, V1, Z0, Z1);
		if (!FreeBox(B)) return false;
		GOcc.Add(B.ExpandBy(FVector(1.f)));
		return true;
	}

	// ------------------------------------------------------------------------------------------------ map access
	float WallTopAt(const AOPMap* M, int32 X, int32 Y)
	{
		if (M->GetCell(X, Y) != '#') return -1.f;
		float Top = -1e9f; bool bTouch = false;
		for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
		{
			if ((!dx && !dy) || M->GetCell(X + dx, Y + dy) == '#') continue;
			bTouch = true; Top = FMath::Max(Top, M->FloorZ(X + dx, Y + dy));
		}
		const int32 Bm = M->BuildingHeightM(X, Y);
		return bTouch ? Top + (Bm > 0 ? Bm : 4) * 100.f : -1.f;
	}
	bool OpenFloor(const AOPMap* M, int32 X, int32 Y) { const char C = M->GetCell(X, Y); return (C == '.' || C == 'A' || C == 'B' || C == 'T' || C == 'D') && !M->IsRampCell(X, Y); }
	bool Solid(const AOPMap* M, int32 X, int32 Y) { const char C = M->GetCell(X, Y); return C == '#' || C == 'c' || C == 'C' || C == 'F' || C == 'w' || C == 'k'; }

	void BuildRuns(AOPMap* M)
	{
		GRuns.Reset();
		static const int32 DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
		struct FCell { int32 Area = 0, Floor = 0, Top = 0; bool bOk = false; };
		for (int32 d = 0; d < 4; ++d)
		{
			TArray<FCell> G; G.SetNum(GWc * GHc);
			for (int32 y = 0; y < GHc; ++y) for (int32 x = 0; x < GWc; ++x)
			{
				if (!OpenFloor(M, x, y)) continue;
				const int32 wx = x + DX[d], wy = y + DY[d];
				if (M->GetCell(wx, wy) != '#' || GCut.Contains(wy * GWc + wx)) continue;
				const float T = WallTopAt(M, wx, wy); if (T <= 0.f) continue;
				FCell& C = G[y * GWc + x]; C.Area = M->AreaId(x, y); C.Floor = FMath::RoundToInt(M->FloorZ(x, y)); C.Top = FMath::RoundToInt(T); C.bOk = true;
			}
			TArray<uint8> Used; Used.Init(0, GWc * GHc);
			const bool bAxisY = DX[d] != 0;
			for (int32 y = 0; y < GHc; ++y) for (int32 x = 0; x < GWc; ++x)
			{
				const FCell& C0 = G[y * GWc + x]; if (!C0.bOk || Used[y * GWc + x]) continue;
				int32 n = 1;
				while (true)
				{
					const int32 nx = x + (bAxisY ? 0 : n), ny = y + (bAxisY ? n : 0);
					if (nx >= GWc || ny >= GHc) break;
					const FCell& C1 = G[ny * GWc + nx];
					if (!C1.bOk || Used[ny * GWc + nx] || C1.Area != C0.Area || C1.Floor != C0.Floor) break;
					++n;
				}
				for (int32 i = 0; i < n; ++i) Used[(y + (bAxisY ? i : 0)) * GWc + x + (bAxisY ? 0 : i)] = 1;
				FRun R;
				const FVector A = AOPMap::GetCellCenter(x, y) + FVector(DX[d] * 50.f, DY[d] * 50.f, 0.f);
				const FVector B = AOPMap::GetCellCenter(x + (bAxisY ? 0 : n - 1), y + (bAxisY ? n - 1 : 0)) + FVector(DX[d] * 50.f, DY[d] * 50.f, 0.f);
				R.O = (A + B) * 0.5f; R.N = FVector(-DX[d], -DY[d], 0.f); R.X = FVector(R.N.Y, -R.N.X, 0.f);
				R.Psi = FMath::RadiansToDegrees(FMath::Atan2(R.N.Y, R.N.X)) - 90.f;
				R.Len = n * 100.f; R.Floor = (float)C0.Floor; R.Top = (float)C0.Top; R.Id = GRuns.Num();
				for (int32 i = 1; i < n; ++i) R.Top = FMath::Min(R.Top, (float)G[(y + (bAxisY ? i : 0)) * GWc + x + (bAxisY ? 0 : i)].Top);
				R.Area = AOPMap::AreaKeyById(C0.Area).ToString();
				GRuns.Add(R);
			}
		}
	}

	// ------------------------------------------------------------------------------------------------ routes (own search over the static grid: breakables count as walls, so every machine agrees)
	struct FDist { TArray<float> D; };
	FDist GDist[2];
	void BuildDist(AOPMap* M, int32 Site)
	{
		FDist& R = GDist[Site]; R.D.Init(1e9f, GWc * GHc);
		auto Pass = [&](int32 x, int32 y) { const char C = M->GetCell(x, y); return C == '.' || C == 'A' || C == 'B' || C == 'T' || C == 'D'; };
		auto Move = [&](int32 x0, int32 y0, int32 x1, int32 y1)   // can one walk from 0 to 1
		{
			if (!Pass(x1, y1)) return false;
			const float dz = M->FloorZ(x1, y1) - M->FloorZ(x0, y0);
			if (dz > 45.f || dz < -180.f) return false;
			if (x0 != x1 && y0 != y1 && (!Pass(x0, y1) || !Pass(x1, y0))) return false;
			return true;
		};
		const FVector SC = M->GetBombsiteCenter(Site); int32 TX, TY; if (!M->WorldToCell(SC, TX, TY)) return;
		TArray<TPair<float, int32>> Heap; auto Less = [](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; };
		R.D[TY * GWc + TX] = 0.f; Heap.HeapPush(TPair<float, int32>(0.f, TY * GWc + TX), Less);
		while (Heap.Num())
		{
			TPair<float, int32> Top; Heap.HeapPop(Top, Less, EAllowShrinking::No);
			const int32 cx = Top.Value % GWc, cy = Top.Value / GWc; if (Top.Key > R.D[Top.Value]) continue;
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				if (!dx && !dy) continue;
				const int32 nx = cx + dx, ny = cy + dy; if (nx < 0 || ny < 0 || nx >= GWc || ny >= GHc) continue;
				if (!Move(nx, ny, cx, cy)) continue;
				const float Nd = Top.Key + ((dx && dy) ? 1.414f : 1.f);
				if (Nd < R.D[ny * GWc + nx]) { R.D[ny * GWc + nx] = Nd; Heap.HeapPush(TPair<float, int32>(Nd, ny * GWc + nx), Less); }
			}
		}
	}
	/** Horizontal direction of the shortest route from P to the site after Look cm of walking. */
	bool RouteDir(AOPMap* M, const FVector& P, int32 Site, float Look, FVector2D& Out)
	{
		const FDist& R = GDist[Site]; int32 x, y; if (!M->WorldToCell(P, x, y)) return false;
		const int32 x0 = x, y0 = y; float Walked = 0.f;
		if (R.D[y * GWc + x] > 1e8f) return false;
		auto Pass = [&](int32 a, int32 b) { const char C = M->GetCell(a, b); return C == '.' || C == 'A' || C == 'B' || C == 'T' || C == 'D'; };
		for (int32 it = 0; it < 400 && Walked < Look; ++it)
		{
			float Best = R.D[y * GWc + x]; int32 bx = x, by = y;
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				if (!dx && !dy) continue;
				const int32 nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= GWc || ny >= GHc || !Pass(nx, ny)) continue;
				if (dx && dy && (!Pass(x, ny) || !Pass(nx, y))) continue;
				const float Dv = R.D[ny * GWc + nx]; if (Dv < Best) { Best = Dv; bx = nx; by = ny; }
			}
			if (bx == x && by == y) break;
			Walked += ((bx != x && by != y) ? 141.4f : 100.f); x = bx; y = by;
		}
		const FVector Q = AOPMap::GetCellCenter(x, y) - AOPMap::GetCellCenter(x0, y0);
		const FVector2D V(Q.X, Q.Y); if (V.SizeSquared() < 1.f) return false;
		Out = V.GetSafeNormal(); return true;
	}

	// ------------------------------------------------------------------------------------------------ landmarks
	void PlaceTower(AOPMap* M, FName Piece, float CX, float CY, float Half, float Belfry, int32 Site)
	{
		const FVector C = CellW(CX, CY);
		float Sz = GS.SurfaceZ ? GS.SurfaceZ(FBox2D(FVector2D(C.X - Half, C.Y - Half), FVector2D(C.X + Half, C.Y + Half))) : -1.f;
		if (Sz < 0.f) { int32 X, Y; M->WorldToCell(C, X, Y); float T = 1e9f; for (int32 dy = -4; dy <= 4; ++dy) for (int32 dx = -4; dx <= 4; ++dx) { const float W = WallTopAt(M, X + dx, Y + dy); if (W > 0.f) T = FMath::Min(T, W); } Sz = T < 1e8f ? T : 600.f; }
		const float Base = Sz - 90.f;
		PutQ(Piece, FVector(C.X, C.Y, Base), FQuat::Identity, FVector(1.f), FName("StoneDark"), FName("PaintCream"), CCore, true, KTower);
		FTowerRec R; R.Piece = Piece; R.Pos = FVector(C.X, C.Y, Base); R.Half = Half; R.Base = Base; R.Belfry = Belfry; R.Site = Site; GTowers.Add(R);
	}

	// ------------------------------------------------------------------------------------------------ orientation signs
	struct FSignSpec { const TCHAR* Name; float X, Y; int32 Site; };
	const FSignSpec GSpecs[] = {
		{ TEXT("att_N_A"), 20.5f, 40.5f, 0 }, { TEXT("att_S_B"), 20.5f, 58.5f, 1 }, { TEXT("att_mid_A"), 33.5f, 47.5f, 0 }, { TEXT("att_mid_B"), 33.5f, 53.5f, 1 },
		{ TEXT("plac_A"), 66.5f, 43.5f, 0 }, { TEXT("plac_B"), 66.5f, 55.5f, 1 }, { TEXT("rynek_B"), 42.5f, 55.5f, 1 }, { TEXT("zaulek_A"), 42.5f, 43.5f, 0 },
		{ TEXT("rot_A_to_B"), 96.5f, 27.5f, 1 }, { TEXT("rot_B_to_A"), 93.0f, 69.5f, 0 }, { TEXT("ashort_B"), 75.5f, 33.5f, 1 }, { TEXT("bshort_A"), 78.5f, 63.5f, 0 },
		{ TEXT("def_N_A"), 102.5f, 41.5f, 0 }, { TEXT("def_S_B"), 106.5f, 58.5f, 1 }, { TEXT("def_W_A"), 90.5f, 46.5f, 0 }, { TEXT("def_W_B"), 94.0f, 47.5f, 1 } };

	void PlaceArrowSign(AOPMap* M, const FSignSpec& Sp, int32 Try = 0)   // tries: 0 free wall in view, 1 crowded or short wall in view, 2 and 3 the same out of view
	{
		const bool bRelax = (Try & 1) != 0;
		const FVector Pc = CellW(Sp.X, Sp.Y);
		FVector2D D; if (!RouteDir(M, Pc, Sp.Site, 700.f, D)) { GMsgs.Add(FString::Printf(TEXT("OPMARKS sign %s: no route"), Sp.Name)); return; }
		auto Seen = [&](const FVector& To)
		{
			const FVector D0 = To - Pc; const int32 N = FMath::CeilToInt(D0.Size2D() / 25.f);
			for (int32 i = 1; i < N; ++i) { int32 X, Y; if (M->WorldToCell(Pc + D0 * ((float)i / N), X, Y) && M->GetCell(X, Y) == '#') return false; }
			return true;
		};
		int32 Best = -1; float BestScore = 1e9f; float BestUm = 0.f; float BestS = 1.f; float BestZ = 250.f, BestK = 1.f; int32 C1 = 0, C2 = 0, C3 = 0, C4 = 0;
		for (const FRun& R : GRuns)
		{
			if (R.Len < (bRelax ? 260.f : 420.f) || R.Top - R.Floor < (bRelax ? 380.f : 500.f)) continue; ++C1;
			const FVector PC = Pc - R.O; const float Dn = FVector::DotProduct(PC, R.N), Along = FVector::DotProduct(PC, R.X);
			if (Dn < 150.f || Dn > (bRelax ? 4000.f : 3000.f) || FMath::Abs(Along) > 3400.f) continue; ++C2;
			const float Par = D.X * R.X.X + D.Y * R.X.Y; if (FMath::Abs(Par) < (bRelax ? 0.3f : 0.55f)) continue; ++C3;
			const float S = Par > 0.f ? 1.f : -1.f;
			if (R.Area == TEXT("site_a") || R.Area == TEXT("site_b")) continue;
			for (const float Kk : { 1.f, 0.8f, 0.65f, 0.5f })
			for (int32 k = 0; k < 60 && (Best != R.Id || BestScore >= 6000.f); ++k)
			{
				if (Kk < 0.6f && !bRelax) break;
				const float Off = ((k & 1) ? 1.f : -1.f) * ((k + 1) / 2) * 40.f;
				const float Um = Along + Off;
				const float U0 = FMath::Min(Um - 85.f * Kk, Um + S * 345.f * Kk), U1 = FMath::Max(Um + 85.f * Kk, Um + S * 345.f * Kk);
				if (U0 < -R.Len * 0.5f + (bRelax ? 20.f : 60.f) || U1 > R.Len * 0.5f - (bRelax ? 20.f : 60.f)) continue;
				const FFace F = FaceOf(R);
				for (const float Zo : { 250.f, 220.f, 280.f, 300.f })
				{
					if (R.Top - R.Floor < Zo + 164.f * Kk + 60.f) continue;
					const FBox Want = RegionBox(F, U0, U1, 3.5f, 40.f, Zo - 2.f, Zo + 164.f * Kk);
					if (bRelax) { bool bTaken = !GS.CanClear || !GS.CanClear(Want); for (const FBox& O : GOcc) bTaken |= O.Intersect(Want); if (bTaken) continue; }
					else if (!FreeBox(Want)) continue;
					const float Score = Dn * 0.6f + FMath::Abs(Off) * 0.8f + (1.f - FMath::Abs(Par)) * 700.f + FMath::Abs(Along) * 0.3f + FMath::Abs(Zo - 250.f) + (Seen(F.P(U0, 25.f, 0.f)) && Seen(F.P(U1, 25.f, 0.f)) ? 0.f : 6000.f);   // hidden behind a house only when no wall is in view
					if (Score < BestScore) { BestScore = Score; Best = R.Id; BestUm = Um; BestS = S; BestZ = Zo; BestK = Kk; }
					break;
				}
			}
		}
		if ((Best < 0 || (Try < 2 && BestScore >= 6000.f)) && Try < 3) { PlaceArrowSign(M, Sp, Try + 1); return; }
		// nobody at the crossing sees it, and its arrow is meant for that crossing: far away it only misleads
		if (Best >= 0 && BestScore >= 6000.f && FVector::Dist2D(FaceOf(GRuns[Best]).P(BestUm, 0.f, 0.f), Pc) > 1500.f) { GMsgs.Add(FString::Printf(TEXT("OPMARKS sign %s left out: no wall in view"), Sp.Name)); return; }
		if (Best < 0) { GMsgs.Add(FString::Printf(TEXT("OPMARKS sign %s: no wall found (long %d, in front %d, parallel %d, dir %.2f,%.2f)"), Sp.Name, C1, C2, C3, D.X, D.Y)); (void)C4; return; }
		const FRun& R = GRuns[Best]; const FFace F = FaceOf(R); const float S = BestS, Um = BestUm, K = BestK;
		GOcc.Add(RegionBox(F, FMath::Min(Um - 85.f * K, Um + S * 345.f * K), FMath::Max(Um + 85.f * K, Um + S * 345.f * K), 3.5f, 40.f, BestZ - 2.f, BestZ + 164.f * K));
		const bool bA = Sp.Site == 0;
		if (bRelax && GS.Clear) GS.Clear(RegionBox(F, FMath::Min(Um - 85.f * K, Um + S * 345.f * K), FMath::Max(Um + 85.f * K, Um + S * 345.f * K), 0.f, 30.f, BestZ - 2.f, BestZ + 164.f * K));
		PutQ(bA ? FName("wall_letter_A_200") : FName("wall_letter_B_200"), F.P(Um, 0.f, BestZ), F.Q(), FVector(0.8f * K, 1.f, 0.8f * K), NAME_None, NAME_None, CMid, false, KWall);
		const float Pu = Um + S * 217.f * K, Zc = BestZ + 80.f * K;   // plate centre
		const FName Ink("EnamelBlue");   // one ink for A and B: fewer instanced-mesh keys (draw calls)
		CubeF(F, Pu, 4.f, Zc, FVector(250.f * K, 6.f, 112.f * K), FName("EnamelCream"), KWall, CMid);
		CubeF(F, Pu, 8.f, Zc + 51.f * K, FVector(250.f * K, 4.f, 7.f * K), Ink, KWall, CMid);
		CubeF(F, Pu, 8.f, Zc - 51.f * K, FVector(250.f * K, 4.f, 7.f * K), Ink, KWall, CMid);
		// arrow: shaft and two head bars, built in the wall plane (u along the wall, z up)
		auto Bar = [&](float U0, float Z0, float U1, float Z1, float Th)
		{
			const float a = Pu + S * U0 * K, b = Pu + S * U1 * K; const FVector A = F.P(a, 0.f, Zc + Z0 * K), B = F.P(b, 0.f, Zc + Z1 * K);
			const FVector Dv = B - A; const float Ln = Dv.Size();
			const FQuat Local = FMath::Abs(Z1 - Z0) < 0.5f ? FQuat::Identity : FQuat::FindBetweenNormals(FVector::XAxisVector, FVector(S * (U1 - U0), 0.f, Z1 - Z0).GetSafeNormal());
			const FVector Mid = (A + B) * 0.5f + F.N * 9.f;
			Cube(Mid, F.Q() * Local, FVector(Ln + Th * K * 0.8f, 5.f, Th * K), Ink, KWall, CMid);
		};
		Bar(-98.f, 0.f, 70.f, 0.f, 20.f);
		Bar(82.f, 0.f, 38.f, 34.f, 18.f);
		Bar(82.f, 0.f, 38.f, -34.f, 18.f);
		FSignRec Rec; Rec.Name = Sp.Name; Rec.Site = Sp.Site; Rec.Centre = F.P(Um, 0.f, BestZ + 80.f * K); Rec.X = F.X; Rec.N = F.N; Rec.S = S; Rec.Dir = D;
		GSigns.Add(Rec);
		GMsgs.Add(FString::Printf(TEXT("OPMARKS sign %s at %.0f,%.0f size %.2f %s"), Sp.Name, Rec.Centre.X, Rec.Centre.Y, K, BestScore >= 6000.f ? TEXT("HIDDEN from its viewpoint") : TEXT("in view")));
		{
			const float U0 = FMath::Min(Um - 85.f * K, Um + S * 345.f * K), U1 = FMath::Max(Um + 85.f * K, Um + S * 345.f * K);
			OPLanterns::KeepClear(F.P((U0 + U1) * 0.5f, 0.f, BestZ), F.N, (U1 - U0) * 0.5f, F.Floor + BestZ - 2.f, F.Floor + BestZ + 164.f * K);
			{ FBox Sb(ForceInit); Sb += F.P(U0, 0.f, BestZ); Sb += F.P(U1, 12.f, BestZ + 164.f * K); OPWall::AddSign(Sb, F.N); }
		}
		if (bRelax) GMsgs.Add(FString::Printf(TEXT("OPMARKS sign %s: second try, at (%.0f,%.0f,%.0f) facing (%.0f,%.0f) size %.2f"), Sp.Name, Rec.Centre.X, Rec.Centre.Y, Rec.Centre.Z, Rec.N.X, Rec.N.Y, K));
	}

	// ------------------------------------------------------------------------------------------------ bridges over lanes
	void PlaceBridges(AOPMap* M)
	{
		const TArray<FOPMapSlot>& S = M->GetSlots();
		struct FCand { int32 X, Y; bool bCrossY; int32 Span, Y0; float Score; FString Area; };
		TArray<FCand> C; int32 S1 = 0, S2 = 0, S3 = 0, S4 = 0;
		for (int32 y = 3; y < GHc - 3; ++y) for (int32 x = 3; x < GWc - 3; ++x)
		{
			if (!OpenFloor(M, x, y)) continue;
			for (int32 cr = 0; cr < 2; ++cr)
			{
				const bool bCrossY = cr == 0;   // lane runs along x, cross-section along y
				auto At = [&](int32 a, int32 b) { return bCrossY ? FIntPoint(x + a, y + b) : FIntPoint(x + b, y + a); };   // a along the lane, b across
				// start of the open run across
				int32 b0 = 0; while (OpenFloor(M, At(0, b0 - 1).X, At(0, b0 - 1).Y) && b0 > -8) --b0;
				if (b0 != 0) continue;   // count each cross-section once, from its first cell
				int32 b1 = 0; while (OpenFloor(M, At(0, b1 + 1).X, At(0, b1 + 1).Y) && b1 < 8) ++b1;
				const int32 Span = b1 - b0 + 1; if (Span < 5 || Span > 6) continue; ++S1;
				if (!Solid(M, At(0, -1).X, At(0, -1).Y) || M->GetCell(At(0, -1).X, At(0, -1).Y) != '#' || M->GetCell(At(0, Span).X, At(0, Span).Y) != '#') continue;
				bool bOk = true; const float Fl = M->FloorZ(x, y);
				for (int32 a = -1; a <= 1 && bOk; ++a) for (int32 b = -1; b <= Span && bOk; ++b)
				{
					const FIntPoint P = At(a, b); const char Ch = M->GetCell(P.X, P.Y);
					if (b == -1 || b == Span) { if (Ch != '#') bOk = false; }
					else if (!OpenFloor(M, P.X, P.Y) || FMath::Abs(M->FloorZ(P.X, P.Y) - Fl) > 1.f) bOk = false;
				}
				if (!bOk) continue; ++S2;
				const float T0 = WallTopAt(M, At(0, -1).X, At(0, -1).Y) - Fl, T1 = WallTopAt(M, At(0, Span).X, At(0, Span).Y) - Fl;
				const float Tm = FMath::Min(T0, T1); if (Tm < 520.f) continue; ++S3;
				FCand K; K.X = x; K.Y = y; K.bCrossY = bCrossY; K.Span = Span; K.Y0 = 0; K.Score = Tm + H01(x, y, 3) * 120.f; K.Area = AOPMap::AreaKeyById(M->AreaId(x, y)).ToString();
				C.Add(K);
			}
		}
		Algo::Sort(C, [](const FCand& A, const FCand& B) { return A.Score > B.Score; });
		GMsgs.Add(FString::Printf(TEXT("OPMARKS bridge candidates: span ok %d, straight %d, tall %d, final %d"), S1, S2, S3, C.Num())); (void)S4;
		static const TCHAR* const Lanes[] = { TEXT("a_long"), TEXT("zaulek"), TEXT("szewska"), TEXT("kolanko"), TEXT("kreta"), TEXT("rzeznicza"), TEXT("pasaz_a"), TEXT("pasaz_b"), TEXT("sklad"), TEXT("magazyn"), TEXT("arkady"), TEXT("ogrod"), TEXT("dziedziniec") };
		TMap<FString, int32> PerLane;
		for (const FCand& K : C)
		{
			bool bLane = false; for (const TCHAR* L : Lanes) if (K.Area == L) bLane = true;
			GMsgs.Add(FString::Printf(TEXT("OPMARKS bridge cand %s (%d,%d) span %d lane %d"), *K.Area, K.X, K.Y, K.Span, (int32)bLane));
			if (!bLane || PerLane.FindRef(K.Area) >= 2 || GBridges.Num() >= 6) continue;
			FVector Pos = AOPMap::GetCellCenter(K.X, K.Y); Pos.Z = M->FloorZ(K.X, K.Y);
			// centre across the lane
			const float Off = (K.Span - 1) * 50.f; if (K.bCrossY) Pos.Y += Off; else Pos.X += Off;
			bool bNear = false;
			for (const FOPMapSlot& A : S) if (A.Kind == TEXT("arch") && FVector::Dist2D(A.Loc, Pos) < 420.f) bNear = true;
			for (const FBridgeRec& B : GBridges) if (FVector::Dist2D(B.Pos, Pos) < 1500.f) bNear = true;
			{
				const FVector Hs(K.bCrossY ? 59.f : K.Span * 50.f + 45.f, K.bCrossY ? K.Span * 50.f + 45.f : 59.f, 400.f); const FBox Foot(Pos - Hs, Pos + Hs + FVector(0.f, 0.f, 500.f));
				if (GS.Letter && GS.Letter(Foot)) bNear = true;
				for (const FSignRec& G : GSigns) if (FBox(G.Centre - FVector(200.f), G.Centre + FVector(200.f)).ExpandBy(G.N.GetAbs() * 80.f).Intersect(Foot)) bNear = true;
			}
			if (bNear) continue;
			const FName Pc = K.Span == 5 ? FName("bridge_arch_500") : FName("bridge_arch_600");
			const float Psi = K.bCrossY ? 90.f : 0.f;
			static const TCHAR* const Pl[3] = { TEXT("Plaster"), TEXT("PlasterTerra"), TEXT("PlasterRose") };
			const FLinearColor Tn(0.96f + 0.08f * H01(K.X, K.Y, 1), 0.95f, 1.1f);
			GMsgs.Add(FString::Printf(TEXT("OPMARKS bridge at %s (%.0f,%.0f) span %d"), *K.Area, Pos.X, Pos.Y, K.Span));
			PutQ(Pc, Pos, FQuat(FRotator(0.f, Psi, 0.f)), FVector(1.f), NAME_None, FName(Pl[(K.X + K.Y) % 3]), CCore, false, KBridge, Tn);
			FBridgeRec B; B.Piece = Pc; B.Pos = Pos; B.Psi = Psi; B.Span = K.Span; B.bCrossY = K.bCrossY; B.Area = K.Area; GBridges.Add(B);
			PerLane.FindOrAdd(K.Area) += 1;
		}
	}

	// ------------------------------------------------------------------------------------------------ small helpers for rooms
	const FRun* LongestRun(const TCHAR* Area, float NX, float NY, float MinDot = 0.9f)
	{
		const FRun* Best = nullptr;
		for (const FRun& R : GRuns) if (R.Area == Area && R.N.X * NX + R.N.Y * NY > MinDot && (!Best || R.Len > Best->Len)) Best = &R;
		return Best;
	}
	void Lamp(const FFace& F, float U, float Z = 300.f)
	{
		if (!TakeRegion(F, U - 30.f, U + 30.f, 45.f, Z - 30.f, Z + 15.f)) return;
		// the lantern itself comes from OPLanterns (with baked light); the region stays reserved
	}
	void Pipe(const FFace& F, float U0, float Z = 0.f)
	{
		FVector Mn, Mx; if (!Bounds(FName("drain_pipe"), Mn, Mx)) return;
		for (float Dx : { 0.f, 60.f, -60.f, 120.f, -120.f })
		{
			const float U = U0 + Dx;
			bool bBad = false;
			if (GS.Overlaps)   // the same test the check applies to the real piece box
			{
				FBox Sh(ForceInit); const FTransform Tr(F.Q(), F.P(U, 0.f, Z), FVector(1.f, 0.7f, 1.f)); FVector M2 = Mn; M2.Y = FMath::Max(M2.Y, 1.f);
				for (int32 k = 0; k < 8; ++k) Sh += Tr.TransformPosition(FVector((k & 1) ? Mx.X : M2.X, (k & 2) ? Mx.Y : M2.Y, (k & 4) ? Mx.Z : M2.Z));
				Sh.Min += FVector(1.5f); Sh.Max -= FVector(1.5f); Sh.Min.Z += 12.f;
				bBad = GS.Overlaps(Sh);
			}
			if (bBad) continue;
			if (!TakeRegion(F, U - 40.f, U + 40.f, 26.f, Z, Z + 440.f)) continue;
			PutQ(FName("drain_pipe"), F.P(U, 0.f, Z), F.Q(), FVector(1.f, 0.7f, 1.f), NAME_None, NAME_None, CSmall, false, KWall);
			return;
		}
	}
	void Vent(const FFace& F, float U, float Z)
	{
		if (!TakeRegion(F, U - 36.f, U + 36.f, 10.f, Z, Z + 42.f)) return;
		PutQ(FName("vent_grille_a"), F.P(U, 0.f, Z), F.Q(), FVector(1.f), NAME_None, NAME_None, CSmall, false, KWall);
	}
	void Niche(const FFace& F, float U, float Z)
	{
		if (!TakeRegion(F, U - 54.f, U + 54.f, 20.f, Z - 8.f, Z + 136.f)) return;
		PutQ(FName("wall_niche_a"), F.P(U, -2.f, Z), F.Q(), FVector(1.f), NAME_None, NAME_None, CSmall, false, KWall);
	}
	void Box(const FFace& F, float U, float Z, float W, float H, FName Slot, float Th = 5.f, float V0 = 3.f, int32 Cls = CMid, const FLinearColor& Tint = FLinearColor::White)
	{
		CubeF(F, U, V0 + Th * 0.5f, Z + H * 0.5f, FVector(W, Th, H), Slot, KWall, Cls, Tint);
	}
	/** Band of frieze strips along the wall at height Z. */
	bool GFriezeOn = false;
	void Frieze(const FFace& F, float U0, float U1, float Z, int32 Variant)
	{
		if (!GFriezeOn) return;   // off: short isolated squiggles read badly (review 22.12.2026)
		static const TCHAR* const Nm[3] = { TEXT("frieze_tile_a"), TEXT("frieze_wave_b"), TEXT("frieze_check_c") };
		const int32 N = FMath::FloorToInt((U1 - U0) / 100.f);
		for (int32 i = 0; i < N; ++i)
		{
			const float U = U0 + 50.f + i * 100.f;
			if (!TakeRegion(F, U - 50.f, U + 50.f, 6.f, Z, Z + 22.f)) continue;
			PutQ(FName(Nm[1]), F.P(U, 0.f, Z), F.Q(), FVector(1.f), NAME_None, NAME_None, CSmall, false, KHigh);
		}
	}
	/** Wall shelf unit: two posts, boards, jars and boxes, everything within 24 cm of the wall. */
	void Shelf(const FFace& F, float U, int32 Seed)
	{
		const float W = 240.f;
		if (!TakeRegion(F, U - W * 0.5f - 5.f, U + W * 0.5f + 5.f, 26.f, 0.f, 215.f)) return;
		OPWall::AddFixed(RegionBox(F, U - W * 0.5f - 5.f, U + W * 0.5f + 5.f, 0.f, 26.f, 4.f, 215.f), F.N, TEXT("shelf"));
		for (int32 s = -1; s <= 1; s += 2) CubeF(F, U + s * (W * 0.5f - 3.f), 13.f, 105.f, FVector(6.f, 22.f, 210.f), FName("WoodDark"), KWall, CSmall);
		static const float Zs[4] = { 38.f, 88.f, 138.f, 188.f };
		for (int32 b = 0; b < 4; ++b)
		{
			CubeF(F, U, 12.f, Zs[b], FVector(W, 22.f, 4.f), FName("Wood"), KWall, CSmall);
			for (int32 k = 0; k < 6; ++k)
			{
				const float R = H01(Seed, b, k); if (R < 0.3f) continue;
				const float Uk = U - W * 0.5f + 22.f + k * (W - 44.f) / 5.f;
				if (R < 0.62f) PutQ(FName("amphora_b"), F.P(Uk, 12.f, Zs[b] + 2.f), F.Q(), FVector(0.36f, 0.36f, 0.36f * (b == 3 ? 0.7f : 1.f)), NAME_None, NAME_None, CSmall, false, KWall);
				else { static const TCHAR* const Cs[4] = { TEXT("PaintCream"), TEXT("PaintTeal"), TEXT("WoodH"), TEXT("Sack") }; CubeF(F, Uk, 12.f, Zs[b] + 2.f + 9.f, FVector(24.f, 20.f, 18.f), FName(Cs[(int32)(R * 40.f) & 3]), KWall, CSmall); }
			}
		}
	}

	// ------------------------------------------------------------------------------------------------ attack spawn: town gate square
	/** Relief and rhythm for a big bare wall: blind arches, windows with shutters, awnings, in bays of about 4.4 m. Everything is a wall-mounted piece (max 20 cm deep), awnings sit above 2.5 m. */
	void ReliefRun(const FRun& R, int32 Seed)
	{
		const FFace F = FaceOf(R);
		const float Hgt = R.Top - R.Floor; int32 NPl = 0;
		if (Hgt < 480.f) { GMsgs.Add(FString::Printf(TEXT("OPMARKS relief: run %d too low (%.0f)"), R.Id, Hgt)); return; }
		int32 Bay = 0;
		for (float U = -R.Len * 0.5f + 230.f; U < R.Len * 0.5f - 210.f; U += 20.f)   // scan along the wall, take the first pattern that fits, then leave a gap
		{
			bool bDone = false;
			for (int32 Try = 0; Try < 3 && !bDone; ++Try)
			{
				const int32 K = (Bay + Try + (int32)(H01(Seed, Bay, 77) * 3.f)) % 3;
				if (K == 0)
				{
					if (Hgt < 430.f || !TakeRegion(F, U - 197.f, U + 197.f, 21.f, 6.f, 402.f)) continue;
					++NPl; PutQ(FName("arch_300"), F.P(U, 11.f, 0.f), F.Q(), FVector(1.f, 0.19f, 1.f), FName("Stone"), FName("PaintCream"), CMid, false, KWall);
					U += 197.f + 120.f; bDone = true;
				}
				else if (K == 1)
				{
					if (!TakeRegion(F, U - 106.f, U + 106.f, 20.f, 240.f, 430.f)) continue;
					++NPl; const bool bB = H01(Seed, Bay, 78) < 0.4f;
					PutQ(FName(bB ? "window_b" : "window_a"), F.P(U, 4.f, 250.f), F.Q(), FVector(1.f, 0.6f, 1.f), FName("Stone"), FName("PaintCream"), CMid, false, KWall);
					PutQ(FName("shutters_open"), F.P(U, 4.f, 250.f), F.Q(), FVector(1.f, 0.7f, 1.f), FName("PaintTeal"), NAME_None, CSmall, false, KWall);
					U += 106.f + 120.f; bDone = true;
				}
				else
				{
					if (Hgt < 400.f || !TakeRegion(F, U - 130.f, U + 130.f, 135.f, 285.f, 360.f)) continue;
					++NPl; PutQ(FName("awning_a"), F.P(U, 0.f, 295.f), F.Q(), FVector(1.f), FName("FabricSand"), NAME_None, CSmall, false, KHigh);
					U += 130.f + 120.f; bDone = true;
				}
			}
			if (bDone) ++Bay;
		}
		GMsgs.Add(FString::Printf(TEXT("OPMARKS relief: run %d len %.0f h %.0f placed %d"), R.Id, R.Len, Hgt, NPl));
	}

	void DressAttackSpawn(AOPMap* M)
	{
		const FRun* W = LongestRun(TEXT("baza"), 1.f, 0.f);
		if (!W) { GMsgs.Add(TEXT("OPMARKS attack spawn: no west wall")); return; }
		const FFace F = FaceOf(*W);
		float GateU = 0.f;
		// the gate: blind arch with a leaf and an iron gate in front
		{
			float Uc = 0.f;
			for (const float Try : { 0.f, 100.f, -100.f, 200.f, -200.f, 300.f, -300.f, 400.f, -400.f, 500.f, -500.f, 600.f, -600.f, 700.f, -700.f, 800.f, -800.f }) { const FBox Rb = RegionBox(F, Try - 250.f, Try + 250.f, 3.5f, 24.f, 0.f, 400.f); const bool bEx = GS.Overlaps && GS.Overlaps(Rb); bool bOc = false; for (const FBox& O : GOcc) if (O.Intersect(Rb)) bOc = true; GMsgs.Add(FString::Printf(TEXT("OPMARKS gate try %.0f ext %d own %d"), Try, (int32)bEx, (int32)bOc)); if (!bEx && !bOc) { Uc = Try; break; } }
			GMsgs.Add(FString::Printf(TEXT("OPMARKS attack gate at U %.0f on run len %.0f centre (%.0f,%.0f)"), Uc, W->Len, W->O.X, W->O.Y));
			// one stone portal with an iron gate in front of plank leaves (the arch behind it was larger and stuck out on all sides)
			CubeF(F, Uc, 1.f, 150.f, FVector(300.f, 6.f, 300.f), FName("WoodDark"), KWall, CMid);
			PutQ(FName("gate_iron"), F.P(Uc, 1.f, 0.f), F.Q(), FVector(1.45f, 1.f, 1.3f), FName("Stone"), FName("Iron"), CMid, false, KWall);
			GOcc.Add(RegionBox(F, Uc - 250.f, Uc + 250.f, 3.f, 24.f, 0.f, 400.f));
			GateU = Uc;
		}
		// notice wall: board with pinned sheets
		{
			float Un = -700.f; bool bUn = false;
			for (const float T : { -700.f, -820.f, -940.f, -580.f, -460.f, -1060.f, -1180.f }) if (FMath::Abs(T) + 185.f < W->Len * 0.5f && TakeRegion(F, T - 160.f, T + 160.f, 10.f, 90.f, 290.f)) { Un = T; bUn = true; break; }
			if (bUn)
			{
				OPWall::AddFixed(RegionBox(F, Un - 160.f, Un + 160.f, 0.f, 12.f, 90.f, 290.f), F.N, TEXT("noticeboard"));
				CubeF(F, Un, 5.f, 190.f, FVector(320.f, 6.f, 200.f), FName("WoodDark"), KWall, CMid);
				CubeF(F, Un, 7.f, 190.f, FVector(300.f, 4.f, 180.f), FName("Wood"), KWall, CMid);
				static const TCHAR* const Pc[5] = { TEXT("PaintCream"), TEXT("PaintCream"), TEXT("PaintCream"), TEXT("PaintCream"), TEXT("PaintCream") };
				for (int32 i = 0; i < 12; ++i)
				{
					const float Uu = Un - 125.f + (i % 6) * 50.f + (H01(i, 1) - 0.5f) * 8.f, Zz = (i < 6) ? 235.f : 150.f;
					const float Wd = 30.f + H01(i, 2) * 12.f, Hh = 38.f + H01(i, 3) * 14.f;
					CubeF(F, Uu, 10.f, Zz + (H01(i, 4) - 0.5f) * 10.f, FVector(Wd, 1.5f, Hh), FName(Pc[i % 5]), KWall, CSmall);
				}
			}
			float Us = 700.f; bool bUs = false;
			for (const float T : { 700.f, 820.f, 940.f, 580.f, 460.f, 1060.f, 1180.f }) if (FMath::Abs(T) + 185.f < W->Len * 0.5f && TakeRegion(F, T - 160.f, T + 160.f, 10.f, 90.f, 290.f)) { Us = T; bUs = true; break; }
			if (bUs)
			{
				OPWall::AddFixed(RegionBox(F, Us - 160.f, Us + 160.f, 0.f, 12.f, 90.f, 290.f), F.N, TEXT("noticeboard"));
				CubeF(F, Us, 5.f, 190.f, FVector(320.f, 6.f, 200.f), FName("WoodDark"), KWall, CMid);
				CubeF(F, Us, 7.f, 190.f, FVector(300.f, 4.f, 180.f), FName("Wood"), KWall, CMid);
				for (int32 i = 0; i < 9; ++i) CubeF(F, Us - 120.f + (i % 5) * 60.f, 10.f, (i < 5 ? 230.f : 150.f) + (H01(i, 9) - 0.5f) * 10.f, FVector(34.f, 1.5f, 44.f), FName("PaintCream"), KWall, CSmall);
			}
		}
		// north and south wall of the square: lamps, frieze, pipes
		for (const FRun& R : GRuns)
		{
			if (R.Area != TEXT("baza") || &R == W || R.Len < 300.f) continue;
			const FFace G = FaceOf(R);
			if (R.Len >= 600.f)
			{
				Frieze(G, -R.Len * 0.5f + 100.f, R.Len * 0.5f - 100.f, 262.f, R.Id);
				for (float U = -R.Len * 0.5f + 300.f; U < R.Len * 0.5f - 200.f; U += 470.f) Lamp(G, U + (H01(R.Id, (int32)U) - 0.5f) * 80.f);
				Pipe(G, -R.Len * 0.5f + 90.f); Pipe(G, R.Len * 0.5f - 90.f);
				Vent(G, -R.Len * 0.25f, 70.f); Niche(G, R.Len * 0.2f, 100.f);
			}
		}
		for (const FRun& R : GRuns) if (R.Area == TEXT("baza") && R.Len >= 500.f) ReliefRun(R, R.Id);
		for (const float U : { GateU - 330.f, GateU + 330.f, GateU - 820.f, GateU + 820.f }) Lamp(F, U);
		// floor: medallion in the middle, border strips round it
		{
			const FVector C = CellW(10.f, 50.f); const float Fz = FloorAtOld(M, 10.f, 50.f);
			PutQ(FName("floor_medallion_400"), FVector(C.X, C.Y, Fz + 1.f), FQuat::Identity, FVector(1.f), NAME_None, NAME_None, CMid, false, KFlat, FLinearColor(0.85f, 0.82f, 0.78f));
			for (int32 s = -1; s <= 1; s += 2) for (int32 i = -4; i <= 4; ++i)
			{
				PutQ(FName("floor_border_100"), FVector(C.X + i * 100.f, C.Y + s * 330.f, Fz + 1.f), FQuat::Identity, FVector(1.f), NAME_None, NAME_None, CSmall, false, KFlat);
				if (i >= -2 && i <= 2) PutQ(FName("floor_border_100"), FVector(C.X + s * 480.f, C.Y + i * 100.f, Fz + 1.f), FQuat(FRotator(0.f, 90.f, 0.f)), FVector(1.f), NAME_None, NAME_None, CSmall, false, KFlat);
			}
		}
	}

	// ------------------------------------------------------------------------------------------------ defence spawn: workshop yard
	void DressGarage(AOPMap* M)
	{
		(void)M;
		const FRun* E = LongestRun(TEXT("garaz"), -1.f, 0.f);   // east wall, faces west
		const FRun* So = LongestRun(TEXT("garaz"), 0.f, -1.f);  // south wall, faces north
		if (E)
		{
			const FFace F = FaceOf(*E);
			// workshop gate: stone frame, dark leaf, iron gate
			float Ug = 0.f;
			for (float D = 0.f; D <= E->Len * 0.5f - 260.f; D += 25.f)
			{
				bool bFree = false;
				for (const float Try : { D, -D }) if (!bFree && FreeBox(RegionBox(F, Try - 250.f, Try + 250.f, 3.5f, 20.f, 0.f, 400.f))) { Ug = Try; bFree = true; }
				if (bFree) break;
				if (D + 25.f > E->Len * 0.5f - 260.f) UE_LOG(LogTemp, Display, TEXT("OPMARKS no free place for the workshop gate on the %.0f cm wall"), E->Len);
			}
			OPWall::AddFixed(RegionBox(F, Ug - 235.f, Ug + 235.f, 0.f, 16.f, 4.f, 392.f), F.N, TEXT("workshopgate"));
			CubeF(F, Ug, 6.f, 168.f, FVector(400.f, 8.f, 336.f), FName("StoneDark"), KWall, CMid);
			PutQ(FName("gate_iron"), F.P(Ug, 7.f, 0.f), F.Q(), FVector(1.5f, 1.f, 1.38f), FName("Stone"), FName("Iron"), CMid, false, KWall);
			for (int32 s = -1; s <= 1; s += 2) CubeF(F, Ug + s * 215.f, 7.f, 190.f, FVector(34.f, 14.f, 380.f), FName("Stone"), KWall, CMid, FLinearColor(0.85f, 0.83f, 0.8f));
			CubeF(F, Ug, 7.f, 372.f, FVector(470.f, 14.f, 40.f), FName("Stone"), KWall, CMid, FLinearColor(0.85f, 0.83f, 0.8f));
			GOcc.Add(RegionBox(F, Ug - 250.f, Ug + 250.f, 3.f, 18.f, 0.f, 400.f));
			for (const float U : { Ug - 360.f, Ug + 360.f }) Lamp(F, U, 330.f);
			if (TakeRegion(F, -E->Len * 0.5f + 100.f, -E->Len * 0.5f + 330.f, 26.f, 130.f, 280.f)) PutQ(FName("electric_box_a"), F.P(-E->Len * 0.5f + 140.f, 0.f, 140.f), F.Q(), FVector(1.f, 0.85f, 1.f), NAME_None, NAME_None, CSmall, false, KWall);
			Vent(F, 560.f, 60.f); Vent(F, -560.f, 260.f);
			Pipe(F, E->Len * 0.5f - 90.f);
			Frieze(F, -E->Len * 0.5f + 100.f, E->Len * 0.5f - 100.f, 420.f, 2);
		}
		if (So)
		{
			const FFace F = FaceOf(*So);
			const int32 N = FMath::Clamp(FMath::FloorToInt((So->Len - 200.f) / 300.f), 1, 3);
			for (int32 i = 0; i < N; ++i) Shelf(F, -So->Len * 0.5f + 180.f + 140.f + i * 300.f, 11 + i);
			for (float U = -So->Len * 0.5f + 150.f; U < So->Len * 0.5f - 100.f; U += 520.f) Lamp(F, U, 330.f);
			Pipe(F, -So->Len * 0.5f + 80.f);
			Frieze(F, -So->Len * 0.5f + 100.f, So->Len * 0.5f - 100.f, 420.f, 1);
		}
		for (const FRun& R : GRuns)
		{
			if (R.Area != TEXT("garaz") || &R == E || &R == So || R.Len < 300.f) continue;
			const FFace G = FaceOf(R);
			for (float U = -R.Len * 0.5f + 200.f; U < R.Len * 0.5f - 100.f; U += 520.f) Lamp(G, U, 330.f);
			if (R.Len >= 450.f) { Vent(G, 0.f, 70.f); Pipe(G, R.Len * 0.5f - 80.f); Frieze(G, -R.Len * 0.5f + 100.f, R.Len * 0.5f - 100.f, 420.f, 0); }
		}
		// floor drains and canal covers across the yard
		const FVector C = CellW(101.5f, 50.f); const float Fz = FloorAtOld(M, 101.5f, 50.f);
		for (int32 i = -2; i <= 2; ++i) PutQ(FName("canal_cover_100"), FVector(C.X + i * 100.f, C.Y + 80.f, Fz + 0.5f), FQuat::Identity, FVector(1.f), NAME_None, NAME_None, CSmall, false, KFlat);
		for (int32 i = -1; i <= 1; ++i) PutQ(FName("drain_cover_100"), FVector(C.X + i * 260.f, C.Y - 120.f, Fz + 0.6f), FQuat::Identity, FVector(1.f), NAME_None, NAME_None, CSmall, false, KFlat);
	}

	// ------------------------------------------------------------------------------------------------ market tents, plaza statue and benches
	void DressMarket(AOPMap* M)
	{
		const TArray<FOPMapSlot>& S = M->GetSlots(); int32 Cnt = 0;
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& K = S[i]; if (K.Kind != TEXT("prop") || K.Tag != TEXT("tent")) continue;
			FString Sz = K.Info; Sz.ReplaceInline(TEXT("size="), TEXT("")); int32 W = 1, Hh = 1; { FString A, B; if (Sz.Split(TEXT("x"), &A, &B)) { W = FMath::Max(1, FCString::Atoi(*A)); Hh = FMath::Max(1, FCString::Atoi(*B)); } }
			int32 X0, Y0; if (!M->WorldToCell(K.Loc + FVector(-(W - 1) * 50.f, -(Hh - 1) * 50.f, 0.f), X0, Y0)) continue;
			const char Ch = M->GetCell(X0, Y0); const float Hc = Ch == 'C' ? 200.f : (Ch == 'F' ? 120.f : (Ch == 'c' ? 100.f : 0.f)); if (Hc <= 0.f) continue;
			const float Fz = K.Loc.Z;
			const FName Fab = (Cnt & 1) ? FName("FabricSand") : FName("Fabric");
			const bool bBig = W >= 2 && Hh >= 2;
			if (bBig) PutQ(FName("market_tent_300"), FVector(K.Loc.X, K.Loc.Y, Fz), FQuat::Identity, FVector((W * 100.f - 8.f) / 303.f, (Hh * 100.f - 8.f) / 303.f, 1.f), Fab, NAME_None, CMid, false, KFill);
			else for (int32 j = 0; j < W * Hh; ++j)
			{
				const FVector Cc = K.Loc + FVector(W > 1 ? (j - (W - 1) * 0.5f) * 100.f : 0.f, Hh > 1 ? (j - (Hh - 1) * 0.5f) * 100.f : 0.f, 0.f);
				PutQ(FName("market_tent_300"), FVector(Cc.X, Cc.Y, Fz), FQuat::Identity, FVector(0.31f, 0.31f, 0.92f), Fab, NAME_None, CMid, false, KFill);
			}
			// goods on top of the covers: low heaps of lemons, flat so that they stay within 10 cm of the cover top
			for (int32 j = 0; j < W; ++j) for (int32 k = 0; k < Hh; ++k)
			{
				const FVector Cc = K.Loc + FVector((j - (W - 1) * 0.5f) * 100.f, (k - (Hh - 1) * 0.5f) * 100.f, 0.f);
				for (int32 g = 0; g < 3; ++g)
					PutQ(NCyl, FVector(Cc.X + (g - 1) * 27.f, Cc.Y + (H01(i, j * 3 + k, g) - 0.5f) * 30.f, Fz + Hc + 4.f), FQuat::Identity, FVector(0.26f, 0.26f, 0.07f), FName("Terracotta"), NAME_None, CSmall, false, KFill);
			}
			++Cnt;
		}
		GMsgs.Add(FString::Printf(TEXT("OPMARKS tents: %d"), Cnt));
	}

	void DressPlaza(AOPMap* M)
	{
		// statue on the kiosk roof (x 69..72, y 44..51 is solid; the map has no free 2x2 cover on the plaza)
		const FVector C = CellW(71.f, 48.f);
		float Sz = GS.SurfaceZ ? GS.SurfaceZ(FBox2D(FVector2D(C.X - 90.f, C.Y - 90.f), FVector2D(C.X + 90.f, C.Y + 90.f))) : -1.f;
		if (Sz > 0.f) { PutQ(FName("statue_pedestal"), FVector(C.X, C.Y, Sz - 30.f), FQuat::Identity, FVector(1.f), NAME_None, NAME_None, CCore, true, KRoof); GStatues.Add(FVector(C.X, C.Y, Sz)); }
		else GMsgs.Add(TEXT("OPMARKS statue: no roof under the kiosk"));
		// benches flat against walls (24 cm deep): plaza and the two big squares
		int32 NB = 0;
		static const TCHAR* const Where[] = { TEXT("plac"), TEXT("plac"), TEXT("plac"), TEXT("targ"), TEXT("dziedziniec") };
		TSet<int32> Used;
		for (const TCHAR* A : Where)
		{
			int32 Best = -1; float BS = -1e9f;
			for (const FRun& R : GRuns)
			{
				if (R.Area != A || R.Len < 500.f || Used.Contains(R.Id) || R.Top - R.Floor < 450.f) continue;
				const float Sc = R.Len + H01(R.Id, 5) * 300.f; if (Sc > BS) { BS = Sc; Best = R.Id; }
			}
			if (Best < 0) continue;
			Used.Add(Best); const FRun& R = GRuns[Best]; const FFace F = FaceOf(R);
			for (int32 t = 0; t < 8; ++t)
			{
				const float U = ((t & 1) ? 1.f : -1.f) * ((t + 1) / 2) * 120.f;
				if (!TakeRegion(F, U - 95.f, U + 95.f, 28.f, 0.f, 95.f)) continue;
				PutQ(FName("bench_a"), F.P(U, 12.5f, 0.f), F.Q() * FQuat(FRotator(0.f, 180.f, 0.f)), FVector(1.f, 0.45f, 1.f), NAME_None, NAME_None, CMid, false, KWall);
				++NB; break;
			}
		}
		GMsgs.Add(FString::Printf(TEXT("OPMARKS benches: %d"), NB));
	}

	// ------------------------------------------------------------------------------------------------ accents on long empty walls of the lanes (rhythm, eye level stays calm)
	void DressLanes(AOPMap* M)
	{
		static const TCHAR* const Skip[] = { TEXT("baza"), TEXT("garaz"), TEXT("piwnica"), TEXT("kantor"), TEXT("magazyn"), TEXT("sklep"), TEXT("site_a"), TEXT("site_b"), TEXT("okno"), TEXT("nisza") };
		static const TCHAR* const Shops[] = { TEXT("szewska"), TEXT("zaulek"), TEXT("rynek"), TEXT("targ"), TEXT("kolanko"), TEXT("sklad"), TEXT("plac"), TEXT("a_long"), TEXT("rzeznicza"), TEXT("zjazd") };
		int32 NL = 0, NF = 0, NS = 0, NE = 0, NCh = 0;
		for (const FRun& R : GRuns)
		{
			bool bSkip = false; for (const TCHAR* A : Skip) if (R.Area == A) bSkip = true;
			if (bSkip || R.Len < 600.f || R.Top - R.Floor < 480.f) continue;
			bool bShop = false; for (const TCHAR* A : Shops) if (R.Area == A) bShop = true;
			const FFace F = FaceOf(R); const uint32 Hs = (uint32)(R.Id * 977 + 13);
			float LastEye = -1e9f;
			// frieze band on some walls
			if (R.Len >= 800.f && H01(Hs, 1) < 0.38f && R.Top - R.Floor >= 550.f) { Frieze(F, -R.Len * 0.5f + 120.f, R.Len * 0.5f - 120.f, 255.f, (int32)(H01(Hs, 2) * 3.f)); ++NF; }
			float U = -R.Len * 0.5f + 150.f + H01(Hs, 3) * 250.f; int32 Step = 0;
			while (U < R.Len * 0.5f - 150.f)
			{
				const float Rn = H01(Hs, 10 + Step, 1); ++Step;
				const bool bEyeOk = U - LastEye > 1500.f;
				if (Rn < 0.34f) { const uint32 Cnt = GItems.Num(); Lamp(F, U); if ((uint32)GItems.Num() > Cnt) ++NL; U += 560.f + H01(Hs, Step, 4) * 500.f; }
				else if (Rn < 0.44f && bShop && bEyeOk && R.Len >= 560.f)
				{
					if (TakeRegion(F, U - 160.f, U + 160.f, 26.f, 0.f, 345.f)) { PutQ(FName("shopfront_300"), F.P(U, 0.f, 0.f), F.Q(), FVector(1.f, 0.5f, 1.f), NAME_None, NAME_None, CMid, false, KWall); LastEye = U + 160.f; ++NS; }
					U += 520.f + H01(Hs, Step, 5) * 500.f;
				}
				else if (Rn < 0.52f && bEyeOk) { const uint32 Cnt = GItems.Num(); Niche(F, U, 110.f); if ((uint32)GItems.Num() > Cnt) { LastEye = U; ++NE; } U += 420.f + H01(Hs, Step, 6) * 400.f; }
				else if (Rn < 0.58f && bEyeOk)
				{
					if (TakeRegion(F, U - 40.f, U + 240.f, 26.f, 130.f, 280.f)) { PutQ(FName("electric_box_a"), F.P(U, 0.f, 140.f), F.Q(), FVector(1.f, 0.85f, 1.f), NAME_None, NAME_None, CSmall, false, KWall); LastEye = U + 220.f; ++NE; }
					U += 520.f + H01(Hs, Step, 7) * 400.f;
				}
				else if (Rn < 0.64f && bEyeOk) { const uint32 Cnt = GItems.Num(); Vent(F, U, 85.f); if ((uint32)GItems.Num() > Cnt) { LastEye = U; ++NE; } U += 420.f; }
				else if (Rn < 0.69f && bEyeOk) { const uint32 Cnt = GItems.Num(); Pipe(F, U); if ((uint32)GItems.Num() > Cnt) { LastEye = U; ++NE; } U += 400.f; }
				else if (Rn < 0.80f && R.Top - R.Floor >= 500.f)
				{
					// chimney rising out of the roof behind the facade (SurfaceZ is the top of the roof's bounding box, the sloped roof is up to 1.5 m lower: the chimney is sunk into the roof so it never floats)
					const FVector Cp = F.P(U, -230.f, 0.f);
					const float Sz = GS.SurfaceZ ? GS.SurfaceZ(FBox2D(FVector2D(Cp.X - 36.f, Cp.Y - 36.f), FVector2D(Cp.X + 36.f, Cp.Y + 36.f))) : -1.f;
					int32 CX, CY;
					if (Sz > R.Top - 150.f && M->WorldToCell(Cp, CX, CY) && M->GetCell(CX, CY) == '#') { PutQ(FName("chimney_a"), FVector(Cp.X, Cp.Y, Sz - 150.f), F.Q(), FVector(1.f, 1.f, 1.5f), NAME_None, NAME_None, CMid, false, KRoof); ++NCh; }
					U += 900.f + H01(Hs, Step, 8) * 700.f;
				}
				else U += 300.f;
			}
		}
		GMsgs.Add(FString::Printf(TEXT("OPMARKS lanes: lamps %d, friezes %d, shopfronts %d, eye-level accents %d, chimneys %d"), NL, NF, NS, NE, NCh));
	}
}

// ==================================================================================================== public
namespace OPMarks
{
	using namespace OPMarksNS;

	void Build(AOPMap* Map, const FOPMarksSink& Sink)
	{
		if (!Map || FParse::Param(FCommandLine::Get(), TEXT("OPNoMarks"))) return;
		GItems.Reset(); GOcc.Reset(); GRuns.Reset(); GSigns.Reset(); GBridges.Reset(); GTowers.Reset(); GMsgs.Reset(); GStatues.Reset(); GCut.Reset();
		GS = Sink; GMapPtr = Map;
		const double T0 = FPlatformTime::Seconds();
		for (const FOPMapSlot& K : Map->GetSlots()) if (K.Kind == TEXT("cut")) { int32 X, Y; if (Map->WorldToCell(K.Loc, X, Y)) GCut.Add(Y * GWc + X); }
		BuildRuns(Map); BuildDist(Map, 0); BuildDist(Map, 1);
		{ TMap<FString, int32> Cnt; int32 Tall = 0, Long = 0; for (const FRun& R : GRuns) { Cnt.FindOrAdd(R.Area) += 1; if (R.Top - R.Floor >= 500.f) ++Tall; if (R.Len >= 560.f) ++Long; } UE_LOG(LogTemp, Display, TEXT("OPMARKS runs: %d (tall %d, long %d), areas %d; probe free %d"), GRuns.Num(), Tall, Long, Cnt.Num(), GRuns.Num() ? (int32)FreeBox(RegionBox(FaceOf(GRuns[GRuns.Num() / 2]), -50.f, 50.f, 3.5f, 20.f, 250.f, 300.f)) : -1); }
		// landmarks: clock tower next to site A, dome tower next to site B; both stand on top of houses, away from the walkable area
		FString Skip; FParse::Value(FCommandLine::Get(), TEXT("OPMarksSkip="), Skip);   // dev: comma list of towers,bridges,spawn,garage,signs,market,plaza,lanes (draw-call measurement by category)
		auto On = [&](const TCHAR* K) { return !Skip.Contains(K); };
		if (On(TEXT("towers"))) { PlaceTower(Map, FName("tower_clock_1200"), 71.5f, 24.5f, 165.f, 880.f, 0); PlaceTower(Map, FName("tower_dome_1200"), 70.5f, 65.5f, 230.f, 800.f, 1); }
		if (On(TEXT("spawn"))) DressAttackSpawn(Map);
		if (On(TEXT("garage"))) DressGarage(Map);
		if (On(TEXT("signs"))) for (const FSignSpec& Sp : GSpecs) PlaceArrowSign(Map, Sp);
		if (On(TEXT("bridges"))) PlaceBridges(Map);   // after the signs: a bridge must not stand in front of one
		if (On(TEXT("market"))) DressMarket(Map);
		if (On(TEXT("plaza"))) DressPlaza(Map);
		if (On(TEXT("lanes"))) DressLanes(Map);
		for (const FString& L : GMsgs) UE_LOG(LogTemp, Display, TEXT("%s"), *L);
		{ TMap<FName, int32> Cn; for (const FItem& I : GItems) Cn.FindOrAdd(I.Piece) += 1; FString L; for (auto& KV : Cn) L += FString::Printf(TEXT(" %s=%d"), *KV.Key.ToString(), KV.Value); UE_LOG(LogTemp, Display, TEXT("OPMARKS pieces:%s"), *L); }
		UE_LOG(LogTemp, Display, TEXT("OPMARKS built: %d pieces, %d towers, %d bridges, %d signs, %.0f ms"), GItems.Num(), GTowers.Num(), GBridges.Num(), GSigns.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
	}

	// ------------------------------------------------------------------------------------------------ check
	bool Occupied(const FVector& A, const FVector& B)
	{
		FBox Q(ForceInit); Q += A; Q += B; Q.Min -= FVector(30.f, 30.f, 0.f); Q.Max += FVector(30.f, 30.f, 250.f);
		for (const FBox& O : GOcc) if (O.Intersect(Q)) return true;
		return false;
	}
	bool RunCheck(AOPMap* M)
	{
		if (!M || GItems.Num() == 0) { UE_LOG(LogTemp, Display, TEXT("OPMARKS check: nothing placed => SKIP")); return true; }
		int32 NEye = 0, NFloat = 0, NBreak = 0, NOver = 0, NTower = 0, NBridge = 0, NSign = 0, NTested = 0; TArray<FString> Lines;
		auto Fail = [&](const TCHAR* Kind, const FItem& I, const FString& More) { if (Lines.Num() < 80) Lines.Add(FString::Printf(TEXT("OPMARKS FAIL %s %s at (%.0f,%.0f,%.0f) %s"), Kind, *I.Piece.ToString(), I.Pos.X, I.Pos.Y, I.Pos.Z, *More)); };
		for (const FItem& I : GItems)
		{
			if (I.Kind == KFlat || I.Kind == KRoof || I.Kind == KTower || I.Kind == KBridge) continue;
			++NTested;
			const FTransform T(I.Q, I.Pos, I.Sc); const FBox WB = WorldBox(I);
			const FVector Ext = (I.Mx - I.Mn) * 0.5f * I.Sc, Ctr = T.TransformPosition((I.Mx + I.Mn) * 0.5f);
			const float Step = 6.f; const int32 NX = FMath::Clamp(FMath::CeilToInt(Ext.X * 2.f / Step), 1, 120), NY = FMath::Clamp(FMath::CeilToInt(Ext.Y * 2.f / Step), 1, 120);
			float Worst = 0.f; FVector WorstAt = FVector::ZeroVector; bool bBreak = false;
			for (int32 ix = 0; ix <= NX; ++ix) for (int32 iy = 0; iy <= NY; ++iy)
			{
				const FVector Lc(-Ext.X + ix * (Ext.X * 2.f / NX), -Ext.Y + iy * (Ext.Y * 2.f / NY), 0.f);
				const FVector W = Ctr + I.Q.RotateVector(Lc);
				int32 X, Y; if (!M->WorldToCell(W, X, Y)) continue;
				const char Ch = M->GetCell(X, Y);
				if ((Ch == 'w' || Ch == 'k') && WB.Min.Z < M->FloorZ(X, Y) + 420.f) bBreak = true;
				if (Solid(M, X, Y)) continue;
				const float F2 = M->FloorZ(X, Y);
				if (I.Kind == KHigh) { if (WB.Min.Z >= F2 + 218.f) continue; }
				else if (WB.Min.Z > F2 + 220.f || WB.Max.Z < F2 + 2.f) continue;
				float D = 1e9f;
				for (int32 dy = -2; dy <= 2; ++dy) for (int32 dx = -2; dx <= 2; ++dx)
				{
					if (!Solid(M, X + dx, Y + dy)) continue;
					const float MinX = (X + dx - GWc / 2) * 100.f, MinY = (Y + dy - GHc / 2) * 100.f;
					const float DX2 = FMath::Max(MinX - W.X, FMath::Max(0.f, W.X - (MinX + 100.f))), DY2 = FMath::Max(MinY - W.Y, FMath::Max(0.f, W.Y - (MinY + 100.f)));
					D = FMath::Min(D, FMath::Sqrt(DX2 * DX2 + DY2 * DY2));
				}
				if (D > Worst) { Worst = D; WorstAt = W; }
			}
			const float Lim = (I.Kind == KFill) ? 8.f : 25.5f;
			if (Worst > Lim) { ++NEye; Fail(TEXT("eye-level"), I, FString::Printf(TEXT("%.1f cm deep (limit %.0f) at (%.0f,%.0f) z %.0f..%.0f kind %d"), Worst, Lim, WorstAt.X, WorstAt.Y, WB.Min.Z, WB.Max.Z, (int32)I.Kind)); }
			if (bBreak) { ++NBreak; Fail(TEXT("covers-breakable"), I, TEXT("")); }
			if (I.Kind == KWall)
			{
				const FVector Back = I.Pos + I.Q.RotateVector(FVector(0.f, -22.f, 0.f)); int32 BX, BY;
				const FVector Back2 = I.Pos + I.Q.RotateVector(FVector(0.f, 22.f, 0.f)); int32 B2X, B2Y; const bool bW2 = M->WorldToCell(Back2, B2X, B2Y) && M->GetCell(B2X, B2Y) == '#';
				if (!bW2 && (!M->WorldToCell(Back, BX, BY) || M->GetCell(BX, BY) != '#')) { ++NFloat; Fail(TEXT("floating"), I, TEXT("no wall behind")); }
				// vs the base dressing: only the part more than 3.5 cm out of the wall face counts (the wall slabs themselves are the background)
				{
					const FVector Nn = I.Q.RotateVector(FVector::YAxisVector); FVector Mn = I.Mn;
					if ((FMath::Abs(Nn.X) > 0.9f || FMath::Abs(Nn.Y) > 0.9f) && FMath::Abs(I.Sc.Y) > 0.01f)
					{
						const float Cc = FVector::DotProduct(I.Pos, Nn), V0 = Cc - FMath::RoundToFloat(Cc / 100.f) * 100.f;
						Mn.Y = FMath::Max(Mn.Y, (3.5f - V0) / I.Sc.Y);
					}
					if (Mn.Y < I.Mx.Y)
					{
						FBox Sh(ForceInit); const FTransform Tr(I.Q, I.Pos, I.Sc);
						for (int32 k = 0; k < 8; ++k) Sh += Tr.TransformPosition(FVector((k & 1) ? I.Mx.X : Mn.X, (k & 2) ? I.Mx.Y : Mn.Y, (k & 4) ? I.Mx.Z : Mn.Z));
						Sh.Min += FVector(1.5f); Sh.Max -= FVector(1.5f); Sh.Min.Z = FMath::Max(Sh.Min.Z, WB.Min.Z + 8.f);
						if (GS.Overlaps && I.Piece != NCube && GS.Overlaps(Sh)) { ++NOver; Fail(TEXT("overlaps-dressing"), I, FString::Printf(TEXT("Sh %s..%s bounds %s..%s"), *Sh.Min.ToString(), *Sh.Max.ToString(), *I.Mn.ToString(), *I.Mx.ToString())); }
					}
				}
			}
		}
		// towers: footprint solid, base inside the roof, belfry
		for (const FTowerRec& R : GTowers)
		{
			bool bOk = true;
			for (float a = -R.Half; a <= R.Half && bOk; a += 40.f) for (float b = -R.Half; b <= R.Half && bOk; b += 40.f)
			{ int32 X, Y; if (!M->WorldToCell(R.Pos + FVector(a, b, 0.f), X, Y) || M->GetCell(X, Y) != '#') bOk = false; }
			if (!bOk) { ++NTower; UE_LOG(LogTemp, Display, TEXT("OPMARKS FAIL tower %s footprint reaches a walkable or cover cell"), *R.Piece.ToString()); }
		}
		// bridges: straight lane, flat floor, no breakable, walls both sides
		for (const FBridgeRec& B : GBridges)
		{
			bool bOk = true; const int32 Sp = B.Span;
			for (int32 a = -1; a <= 1 && bOk; ++a) for (int32 b = -1; b <= Sp && bOk; ++b)
			{
				const FVector P = B.Pos + (B.bCrossY ? FVector(a * 100.f, (b - (Sp - 1) * 0.5f) * 100.f, 0.f) : FVector((b - (Sp - 1) * 0.5f) * 100.f, a * 100.f, 0.f));
				int32 X, Y; if (!M->WorldToCell(P, X, Y)) { bOk = false; break; }
				const char Ch = M->GetCell(X, Y);
				if (b == -1 || b == Sp) { if (Ch != '#') bOk = false; } else if (!OpenFloor(M, X, Y) || FMath::Abs(M->FloorZ(X, Y) - B.Pos.Z) > 1.f) bOk = false;
			}
			if (!bOk) { ++NBridge; UE_LOG(LogTemp, Display, TEXT("OPMARKS FAIL bridge %s at (%.0f,%.0f) lane not straight/clear"), *B.Piece.ToString(), B.Pos.X, B.Pos.Y); }
		}
		// signs: the arrow must point along the route; also compare with the A* of the map
		int32 NMapDiff = 0;
		for (const FSignRec& S : GSigns)
		{
			const float Mine = S.Dir.X * S.X.X * S.S + S.Dir.Y * S.X.Y * S.S;
			FVector2D MapDir(0, 0); bool bMap = false;
			{
				TArray<FVector> Path; const FVector From = S.Centre + S.N * 600.f; int32 FX, FY;
				// start from the viewer side: the decision point itself is stored in the spec table, find it by name
				for (const FSignSpec& Sp : GSpecs) if (S.Name == Sp.Name) { const FVector P0 = CellW(Sp.X, Sp.Y, FloorAtOld(M, Sp.X, Sp.Y)); if (M->FindPath(P0, M->GetBombsiteCenter(S.Site), Path) && Path.Num() > 1) { float Acc = 0.f; FVector Last = P0; for (const FVector& Q : Path) { Acc += FVector::Dist2D(Last, Q); Last = Q; if (Acc >= 700.f) break; } const FVector V = Last - P0; MapDir = FVector2D(V.X, V.Y).GetSafeNormal(); bMap = true; } }
				(void)From; (void)FX; (void)FY;
			}
			const float WithMap = bMap ? (MapDir.X * S.X.X * S.S + MapDir.Y * S.X.Y * S.S) : 1.f;
			const bool bOk = Mine > 0.55f;
			if (!bOk) ++NSign;
			if (bMap && WithMap < 0.f) ++NMapDiff;
			UE_LOG(LogTemp, Display, TEXT("OPMARKS sign %-11s site %c arrow dir along route %.2f, with map A* %.2f %s"), *S.Name, S.Site ? TEXT('B') : TEXT('A'), Mine, WithMap, bOk ? TEXT("ok") : TEXT("WRONG"));
		}
		// landmark visibility: line traces from lane cells (eye 1.65 m) to the belfry of each tower
		UWorld* W = M->GetWorld(); int32 Hits = 0, Rays = 0; int32 LanesOk[2] = { 0, 0 };
		if (W)
		{
			for (int32 ti = 0; ti < GTowers.Num(); ++ti)
			{
				const FTowerRec& R = GTowers[ti]; TMap<FString, TPair<int32, int32>> Per; int32 All = 0, AllSee = 0;
				for (int32 y = 0; y < GHc; ++y) for (int32 x = 0; x < GWc; ++x)
				{
					if (!OpenFloor(M, x, y) || ((x + y) & 1)) continue;
					const FString Ak = AOPMap::AreaKeyById(M->AreaId(x, y)).ToString(); if (Ak == TEXT("baza") || Ak == TEXT("garaz")) continue;
					const FVector A = AOPMap::GetCellCenter(x, y) + FVector(0.f, 0.f, M->FloorZ(x, y) + 165.f);
					const FVector B = R.Pos + FVector(0.f, 0.f, R.Belfry);
					FHitResult Hit; FCollisionQueryParams Q(SCENE_QUERY_STAT(OPMarksVis), false); ++Rays;
					const bool bHit = W->LineTraceSingleByChannel(Hit, A, B, ECC_Visibility, Q); if (bHit) ++Hits;
					TPair<int32, int32>& P = Per.FindOrAdd(Ak); ++P.Key; if (!bHit) ++P.Value; ++All; if (!bHit) ++AllSee;
				}
				FString Out; int32 Ok = 0;
				for (auto& KV : Per) { const float Pc = 100.f * KV.Value.Value / FMath::Max(1, KV.Value.Key); if (Pc >= 50.f && KV.Value.Key >= 6) ++Ok; if (Pc >= 15.f) Out += FString::Printf(TEXT(" %s %.0f%%"), *KV.Key, Pc); }
				LanesOk[ti & 1] = Ok;
				UE_LOG(LogTemp, Display, TEXT("OPMARKS visibility %s (belfry z %.0f): %.0f%% of %d lane cells see it; areas with >=50%%: %d;%s"), *R.Piece.ToString(), R.Pos.Z + R.Belfry, 100.f * AllSee / FMath::Max(1, All), All, Ok, *Out);
			}
			UE_LOG(LogTemp, Display, TEXT("OPMARKS visibility rays: %d, blocked: %d"), Rays, Hits);
		}
		const bool bVis = !W || LanesOk[0] >= 3 || GTowers.Num() < 2;
		for (const FString& L : Lines) UE_LOG(LogTemp, Display, TEXT("%s"), *L);
		const bool bPass = (NEye + NFloat + NBreak + NOver + NTower + NBridge + NSign) == 0 && ((LanesOk[0] >= 3 && LanesOk[1] >= 3) || !W) && GBridges.Num() >= 2;
		(void)bVis;
		UE_LOG(LogTemp, Display, TEXT("OPMARKS check: %d pieces tested; eye-level: %d, floating: %d, covers breakable: %d, overlaps dressing: %d, towers: %d, bridges: %d (placed %d), wrong arrows: %d (map A* disagrees: %d) => %s"),
			NTested, NEye, NFloat, NBreak, NOver, NTower, NBridge, GBridges.Num(), NSign, NMapDiff, bPass ? TEXT("PASS") : TEXT("FAIL"));
		return bPass;
	}

	void AppendTourViews(AOPMap* Map, TArray<FOPMapCam>& Views)
	{
		if (!Map || GItems.Num() == 0) return;
		auto Add = [&](const TCHAR* Name, const FVector& EyeCell, float TargetZ, const FVector& Target)
		{
			FOPMapCam C; C.Name = Name; C.Loc = FVector(EyeCell.X, EyeCell.Y, EyeCell.Z + 165.f);
			C.Rot = (Target - C.Loc).Rotation(); (void)TargetZ; Views.Add(C);
		};
		auto AtCell = [&](float X, float Y) { return CellW(X, Y, FloorAtOld(Map, X, Y)); };
		auto AtNew = [&](float X, float Y) { return AOPMap::GetCellCenter((int32)X, (int32)Y) + FVector(0.f, 0.f, Map->FloorZ((int32)X, (int32)Y)); };   // present cells (Pick)
		Add(TEXT("m_gate"), AtCell(13.5f, 50.5f), 0.f, CellW(2.f, 50.f, 220.f));
		Add(TEXT("m_att_NW"), AtCell(14.5f, 55.5f), 0.f, CellW(4.f, 41.f, 250.f));
		Add(TEXT("m_att_ground"), AtCell(15.5f, 43.5f), 0.f, CellW(3.f, 56.f, 150.f));
		Add(TEXT("m_garage_gate"), AtCell(98.5f, 50.5f), 0.f, CellW(109.f, 50.f, 220.f));
		Add(TEXT("m_garage_shelf"), AtCell(100.5f, 48.5f), 0.f, CellW(100.f, 55.f, 130.f));
		Add(TEXT("m_garage_NW"), AtCell(106.5f, 52.5f), 0.f, CellW(96.f, 46.f, 250.f));
		Add(TEXT("m_tower_clock"), AtCell(44.5f, 21.5f), 0.f, CellW(71.5f, 24.5f, 1300.f));
		Add(TEXT("m_tower_clock_site"), AtCell(82.5f, 16.5f), 0.f, CellW(71.5f, 24.5f, 1000.f));
		// open cell in one of the named areas, nearest to a wanted distance (cells) from a target cell
		auto Pick = [&](std::initializer_list<const TCHAR*> Areas, float TX, float TY, float Want, float Lo, float Hi, float& OX, float& OY) -> bool
		{
			float Best = 1e9f; bool bFound = false;
			for (int32 y = 0; y < GHc; ++y) for (int32 x = 0; x < GWc; ++x)
			{
				if (!OpenFloor(Map, x, y)) continue;
				const FString Ak = AOPMap::AreaKeyById(Map->AreaId(x, y)).ToString(); bool bIn = Areas.size() == 0;
				for (const TCHAR* A : Areas) if (Ak == A) bIn = true;
				if (!bIn) continue;
				const float D = FVector2D::Distance(FVector2D(x + 0.5f, y + 0.5f), FVector2D(TX, TY)); if (D < Lo || D > Hi) continue;
				bool bClear = true;   // 1 m clear around, so the camera is not in a corner
				for (int32 dy = -1; dy <= 1 && bClear; ++dy) for (int32 dx = -1; dx <= 1; ++dx) if (!OpenFloor(Map, x + dx, y + dy)) { bClear = false; break; }
				if (!bClear) continue;
				const float Sc = FMath::Abs(D - Want); if (Sc < Best) { Best = Sc; OX = x + 0.5f; OY = y + 0.5f; bFound = true; }
			}
			return bFound;
		};
		float PX = 0.f, PY = 0.f;
		if (Pick({ TEXT("rzeznicza"), TEXT("b_short"), TEXT("arkady") }, OPMapRemap::X(70.5f), OPMapRemap::Y(65.5f), 22.f, 16.f, 30.f, PX, PY)) Add(TEXT("m_tower_dome"), AtNew(PX, PY), 0.f, CellW(70.5f, 65.5f, 1100.f));
		if (Pick({ TEXT("site_b") }, OPMapRemap::X(70.5f), OPMapRemap::Y(65.5f), 18.f, 12.f, 30.f, PX, PY)) Add(TEXT("m_tower_dome_B"), AtNew(PX, PY), 0.f, CellW(70.5f, 65.5f, 1100.f));
		if (Pick({ TEXT("rynek") }, OPMapRemap::X(53.f), OPMapRemap::Y(53.f), 12.f, 8.f, 18.f, PX, PY)) Add(TEXT("m_rynek_tents"), AtNew(PX, PY), 0.f, CellW(53.f, 53.f, 200.f));
		if (GStatues.Num() > 0 && Pick({}, GStatues[0].X / 100.f + GWc * 0.5f, GStatues[0].Y / 100.f + GHc * 0.5f, 14.f, 9.f, 26.f, PX, PY)) Add(TEXT("m_plac_statue"), AtNew(PX, PY), 0.f, GStatues[0] + FVector(0.f, 0.f, 260.f));
		for (int32 i = 0; i < GBridges.Num() && i < 3; ++i)
		{
			const FBridgeRec& B = GBridges[i];
			const FVector Dir = B.bCrossY ? FVector(1.f, 0.f, 0.f) : FVector(0.f, 1.f, 0.f);
			for (float Dst : { 1000.f, 700.f, 500.f })
			{
				const FVector P = B.Pos - Dir * Dst; int32 X, Y;
				if (Map->WorldToCell(P, X, Y) && Map->GetCell(X, Y) != '#' && !Solid(Map, X, Y)) { Add(*FString::Printf(TEXT("m_bridge_%d"), i), FVector(P.X, P.Y, B.Pos.Z), 0.f, B.Pos + FVector(0.f, 0.f, 350.f)); break; }
			}
		}
		const int32 SignViews[] = { 0, 1, 2, 4, 5, 8, 9, 11 };
		for (int32 k : SignViews)
		{
			if (k >= GSigns.Num()) continue;
			const FSignRec& S = GSigns[k];
			for (float Dst : { 1100.f, 900.f, 700.f, 550.f, 420.f })
			{
				const FVector Eye = S.Centre + S.N * Dst - S.X * S.S * 100.f; int32 X, Y;
				if (Map->WorldToCell(Eye, X, Y) && OpenFloor(Map, X, Y)) { Add(*FString::Printf(TEXT("m_sign_%s"), *S.Name), FVector(Eye.X, Eye.Y, Map->FloorZ(X, Y)), 0.f, S.Centre); break; }
			}
		}
	}
}
