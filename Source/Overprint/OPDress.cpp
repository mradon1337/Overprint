// OPDress: automatic dressing of the big map from the grid and the slots (see OPDress.h, Docs/stan/ubranie.md).
// Everything here is decoration: instanced static meshes (chunked, culled), no collision, no tick. Fixed hashes only, so every machine builds the same town.
#include "OPDress.h"
#include "OPMapEdit.h"
#include "OPLanterns.h"
#include "OPWall.h"
#include "OPDressInternal.h"
#include "OPCover.h"
#include "OPMap.h"
#include "OPMapRemap.h"
#include "OPKit.h"
#include "OPDressMarks.h"
#include "OPDressNature.h"
#include "OPDressDetail.h"
#include "OPVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"

extern TArray<FBox2D> GArchBoxes;

namespace OPDr
{

	struct FPlaced
	{
		FName Piece, S0, S1;
		FTransform T;
		FLinearColor Tint = FLinearColor::White;
		uint8 Cls = CCore, Anchor = AFree, Group = GNone;
		bool bShadow = true;
		int32 Face = -1, Link = -1, EditId = -1;
	};
	struct FBKey
	{
		FName P, S0, S1; int32 CX = 0, CY = 0; uint8 Cls = 0; bool bSh = true;
		bool operator==(const FBKey& O) const { return P == O.P && S0 == O.S0 && S1 == O.S1 && CX == O.CX && CY == O.CY && Cls == O.Cls && bSh == O.bSh; }
		friend uint32 GetTypeHash(const FBKey& K) { return HashCombine(HashCombine(HashCombine(GetTypeHash(K.P), GetTypeHash(K.S0)), GetTypeHash(K.S1)), HashCombine(GetTypeHash(K.CX * 131 + K.CY), GetTypeHash((int32)(K.Cls * 2 + (K.bSh ? 1 : 0))))); }
	};

	struct FSeam { FBox Box; FVector N; int32 Link; };
	TArray<FSeam> GSeams;      // solid pilasters where two house fronts of a passage meet
	TArray<FVector> GArches;   // arches of this build (one per opening), cleared in Build
	TArray<FPlaced> GPlaced;
	bool GProtDirty = true;   // GPlaced changed since HitsProtected collected its boxes
	struct FMarksCache { TArray<FBox> Boxes; TArray<FName> Names; TMap<int64, TArray<int32>> Grid; TArray<FBox> Roofs; bool bReady = false; };
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> GComps[3];
	int32 GLink = 0;
	const FName NCube(TEXT("$cube")), NCyl(TEXT("$cyl")), NCone(TEXT("$cone"));

	float H01(uint32 A, uint32 B, uint32 C)
	{
		uint32 H = A * 73856093u ^ B * 19349663u ^ C * 83492791u; H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return (H & 0xFFFFFF) / 16777216.f;
	}
	bool Known(FName P) { return P == NCube || P == NCyl || P == NCone || FOPKit::Find(P) != nullptr; }
	bool LocalBounds(FName P, FVector& Mn, FVector& Mx)
	{
		if (P == NCube || P == NCyl || P == NCone) { Mn = FVector(-50.f); Mx = FVector(50.f); return true; }
		if (const FOPKitPiece* K = FOPKit::Find(P)) { Mn = K->BMin; Mx = K->BMax; return true; }
		return false;
	}

	// ---- helpers for the hand-placed scenes (OPDressScenes.inc, OPDressDetail.cpp)
	bool PieceBounds(FName P, FVector& Mn, FVector& Mx) { return LocalBounds(P, Mn, Mx); }
	int32 RemovePlaced(const FString& Prefix, float X, float Y, float R, float Z0, float Z1)
	{
		const int32 N = GPlaced.RemoveAll([&](const FPlaced& P)
		{
			const FVector L = P.T.GetLocation();   // the cheap test first: the names are strings
			return L.Z >= Z0 && L.Z <= Z1 && FVector2D::Distance(FVector2D(L.X, L.Y), FVector2D(X, Y)) <= R && P.Piece.ToString().StartsWith(Prefix);
		});
		if (N > 0) GProtDirty = true;
		return N;
	}
	void ForEachPlaced(TFunctionRef<void(FName, const FTransform&)> Fn) { for (const FPlaced& P : GPlaced) Fn(P.Piece, P.T); }
	/** A painted mural takes the wall over: whatever small fitting stood inside its box goes (openings without a door, bands, cables, rods, lamps). */
	int32 ClearForMural(const FBox& B0, TArray<FVector>& Openings, TArray<FBox>* Removed)
	{
		static const TCHAR* const Pr[] = { TEXT("window"), TEXT("shutters"), TEXT("wall_niche"), TEXT("string_course"), TEXT("cable"), TEXT("tie_rod"), TEXT("drain_pipe"), TEXT("plaque"), TEXT("vent"), TEXT("meter_box"),
			TEXT("conduit"), TEXT("pipe_"), TEXT("flue_"), TEXT("pilaster"), TEXT("buttress"), TEXT("awning"), TEXT("flower"), TEXT("bracket"), TEXT("banner"), TEXT("wall_lamp"), TEXT("$cube"), TEXT("$cyl"),
			TEXT("na_mon"), TEXT("na_noren") };
		const FBox B = B0.ExpandBy(FVector(-4.f));
		const int32 N = GPlaced.RemoveAll([&](const FPlaced& P)
		{
			FVector Mn, Mx; if (FVector::DistSquared(P.T.GetLocation(), B.GetCenter()) > 900.f * 900.f || !LocalBounds(P.Piece, Mn, Mx)) return false;
			FBox W(ForceInit); for (int32 k = 0; k < 8; ++k) W += P.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
			if (!W.Intersect(B)) return false;
			const FString Nm = P.Piece.ToString();
			if (Nm.StartsWith(TEXT("$")) && W.GetSize().GetMax() > 130.f) return false;   // large cubes are the painted house fronts themselves
			if (Nm.StartsWith(TEXT("window"))) Openings.Add(P.T.GetLocation());
			for (const TCHAR* Q : Pr) if (Nm.StartsWith(Q)) { if (Removed) Removed->Add(W); UE_LOG(LogTemp, Verbose, TEXT("OPMURAL removed %s at %.0f,%.0f,%.0f"), *Nm, P.T.GetLocation().X, P.T.GetLocation().Y, P.T.GetLocation().Z); return true; }
			return false;
		});
		if (N > 0) GProtDirty = true;
		return N;
	}
	/** a piece of the base dressing that must never be covered (windows, doors, signs, letters, niches, landmarks).
	 *  The boxes are kept between calls: the scenes ask about 1000 times and going through all pieces each time cost more than a second of loading. */
	bool HitsProtected(const FBox& B0, FString& Hit, bool bAllowOpenings)
	{
		struct FProt { FBox W; FString N; bool bOpening; };
		static TArray<FProt> Prot;
		if (GProtDirty)
		{
			GProtDirty = false; Prot.Reset();
			static const TCHAR* const Pr[] = { TEXT("window"), TEXT("door_"), TEXT("shutters"), TEXT("sign_"), TEXT("wall_letter"), TEXT("wall_niche"), TEXT("balcony"), TEXT("awning_a"), TEXT("arch_"), TEXT("shopfront"), TEXT("tower_"), TEXT("bridge_") };
			TMap<FName, int32> Kind;   // -1 not protected, otherwise the index in Pr
			for (const FPlaced& P : GPlaced)
			{
				if (P.Face == -77) continue;   // the scene's own pieces
				int32* K = Kind.Find(P.Piece);
				if (!K) { const FString N = P.Piece.ToString(); int32 I = -1; for (int32 q = 0; q < UE_ARRAY_COUNT(Pr); ++q) if (N.StartsWith(Pr[q])) { I = q; break; } K = &Kind.Add(P.Piece, I); }
				if (*K < 0) continue;
				FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
				FBox W(ForceInit); for (int32 k = 0; k < 8; ++k) W += P.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
				Prot.Add({ W, P.Piece.ToString(), *K <= 2 });
			}
		}
		const FBox B = B0.ExpandBy(FVector(-2.f));
		for (const FProt& P : Prot) if (!(bAllowOpenings && P.bOpening) && P.W.Intersect(B)) { Hit = P.N; return true; }
		return false;
	}
	/** First name of the list that exists in the kit table (the other agent adds better pieces under new names; the old ones stay the fallback). */
	FName Pick(std::initializer_list<const ANSICHAR*> Names)
	{
		for (const ANSICHAR* N : Names) if (FOPKit::Find(FName(N))) return FName(N);
		return NAME_None;
	}

	void PutQ(FName Piece, const FVector& Pos, const FQuat& Q, const FVector& Sc, const FLinearColor& Tint, FName S0, FName S1, uint8 Cls, bool bShadow, uint8 Anchor, uint8 Group, int32 Face, int32 Link)
	{
		if (Piece.IsNone() || !Known(Piece)) return;
		FPlaced P; P.Piece = Piece; P.T = FTransform(Q, Pos, Sc); P.Tint = Tint; P.S0 = S0; P.S1 = S1; P.Cls = Cls; P.bShadow = bShadow; P.Anchor = Anchor; P.Group = Group; P.Face = Face; P.Link = Link;
		GPlaced.Add(P);
		if (Face != -77) GProtDirty = true;
	}
	static bool DroppedDetail(FName P)   // draw-call budget: detail types that cost more than they show (see Docs/stan/detale.md)
	{
		static const TSet<FName> D = { FName("tile_pic_a"), FName("tile_pic_b"), FName("tile_pic_c"), FName("plaque_a"), FName("cable_run_a"), FName("bracket_pot_a"), FName("tie_rod_a"), FName("flue_base"), FName("flue_mid"), FName("flue_top"), FName("skirt_stones_a"), FName("skirt_stones_b"), FName("rubble_a"), FName("bucket_a"), FName("pipe_h_a"), FName("drain_stone_a"), FName("gutter_a") };
		return D.Contains(P);   // round 2 removed pieces the base dressing uses (crate_e/f, tarp_a): those are no longer in the list
	}
	void Put(FName Piece, const FVector& Pos, float Yaw, const FVector& Sc, const FLinearColor& Tint, FName S0, FName S1, uint8 Cls, bool bShadow, uint8 Anchor, uint8 Group, int32 Face, int32 Link)
	{
		if (DroppedDetail(Piece)) return;
		PutQ(Piece, Pos, FQuat(FRotator(0.f, Yaw, 0.f)), Sc, Tint, S0, S1, Cls, bShadow, Anchor, Group, Face, Link);
	}
	void Box(const FVector& C, float Yaw, const FVector& Size, FName Slot, const FLinearColor& Tint, uint8 Cls, bool bShadow, uint8 Anchor, uint8 Group, int32 Face)
	{
		Put(NCube, C, Yaw, Size / 100.f, Tint, Slot, NAME_None, Cls, bShadow, Anchor, Group, Face);
	}
	void BoxQ(const FVector& C, const FQuat& Q, const FVector& Size, FName Slot, const FLinearColor& Tint = FLinearColor::White, uint8 Cls = CCore, bool bShadow = false)
	{
		PutQ(NCube, C, Q, Size / 100.f, Tint, Slot, NAME_None, Cls, bShadow, AFree, GNone, -1);
	}

	/** Everything that hangs on a wall claims its place in one registry (OPWall), highest priority first; losers move or go. */
	/** A plinth never runs across a door or a gate: it is cut at the jambs, whoever hung the door there. */
	void CutPlinths()
	{
		struct FDoor { FVector C, Out; float Half, Z0, Z1; };
		TArray<FDoor> Doors;
		for (const FPlaced& P : GPlaced)
		{
			const FString Nm = P.Piece.ToString();
			if (!(Nm.StartsWith(TEXT("door_")) || Nm.StartsWith(TEXT("shopfront")) || Nm.StartsWith(TEXT("gate_"))) || Nm.StartsWith(TEXT("door_canopy"))) continue;
			FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
			const FVector T = P.T.GetRotation().RotateVector(FVector::XAxisVector);
			const FVector C = P.T.TransformPosition((Mn + Mx) * 0.5f);
			Doors.Add({ C, P.T.GetRotation().RotateVector(FVector::YAxisVector), (float)(((Mx.X - Mn.X) * 0.5 - (Nm == TEXT("door_panel") ? 15.0 : 0.0)) * FMath::Abs(P.T.GetScale3D().X)),   // down at the plinth only the jambs count
				(float)P.T.TransformPosition(Mn).Z, (float)P.T.TransformPosition(Mx).Z });
		}
		const int32 Count = GPlaced.Num();
		TArray<bool> Gone; Gone.Init(false, Count);
		for (int32 i = 0; i < Count; ++i)
		{
			const FPlaced P = GPlaced[i];
			if (!P.Piece.ToString().StartsWith(TEXT("plinth"))) continue;
			const FVector T = P.T.GetRotation().RotateVector(FVector::XAxisVector), Out = P.T.GetRotation().RotateVector(FVector::YAxisVector), At = P.T.GetLocation();
			const float Half = 50.f * FMath::Abs(P.T.GetScale3D().X);
			TArray<FVector2D> Seg = { FVector2D(-Half, Half) };      // what is left of the piece, along its own run
			bool bCut = false;
			for (const FDoor& D : Doors)
			{
				if (FVector::DotProduct(D.Out, Out) < 0.9f || FMath::Abs(FVector::DotProduct(D.C - At, Out)) > 30.f || D.Z0 > At.Z + 40.f || D.Z1 < At.Z + 10.f) continue;
				const float U = FVector::DotProduct(D.C - At, T), A = U - D.Half + 3.f, B = U + D.Half - 3.f;
				for (int32 k = Seg.Num() - 1; k >= 0; --k)
				{
					const FVector2D S = Seg[k];
					if (B <= S.X || A >= S.Y) continue;
					bCut = true; Seg.RemoveAtSwap(k);
					if (A - S.X > 8.f) Seg.Add(FVector2D(S.X, A));
					if (S.Y - B > 8.f) Seg.Add(FVector2D(B, S.Y));
				}
			}
			if (!bCut) continue;
			Gone[i] = Seg.Num() == 0;
			for (int32 k = 0; k < Seg.Num(); ++k)
			{
				FPlaced Q = P; FVector S = Q.T.GetScale3D(); S.X = (Seg[k].Y - Seg[k].X) / 100.f; Q.T.SetScale3D(S);
				Q.T.SetLocation(At + T * ((Seg[k].X + Seg[k].Y) * 0.5f));
				if (k == 0) GPlaced[i] = Q; else GPlaced.Add(Q);
			}
		}
		int32 n = 0;
		for (int32 i = 0; i < GPlaced.Num(); ++i) if (i >= Count || !Gone[i]) { if (n != i) GPlaced[n] = GPlaced[i]; ++n; }
		GPlaced.SetNum(n);
	}

	/** The band between the floors, laid again after the walls are settled: it runs from corner to corner or from opening to opening,
	 *  one band per storey, without gaps on bare wall and without short leftovers. */
	void Courses(AOPMap* Map)
	{
		const FName NCourse(TEXT("string_course"));
		struct FRow { int32 D; float P, Z; TArray<FVector2D> Iv; FPlaced Sample; };
		TArray<FRow> Rows;
		const FVector Dn[4] = { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0) };
		auto Tn = [](const FVector& N) { return FVector(-N.Y, N.X, 0.f); };
		TArray<FPlaced> Keep; Keep.Reserve(GPlaced.Num());
		for (const FPlaced& P : GPlaced)
		{
			int32 D = -1;
			if (P.Piece == NCourse) { const FVector O = P.T.GetRotation().RotateVector(FVector::YAxisVector); for (int32 i = 0; i < 4; ++i) if (FVector::DotProduct(O, Dn[i]) > 0.95f) D = i; }
			if (D < 0) { Keep.Add(P); continue; }
			const FVector L = P.T.GetLocation(); const float Pl = FVector::DotProduct(L, Dn[D]), U = FVector::DotProduct(L, Tn(Dn[D])), H = 50.f * FMath::Abs(P.T.GetScale3D().X);
			FRow* R = Rows.FindByPredicate([&](const FRow& Q) { return Q.D == D && FMath::Abs(Q.P - Pl) < 5.f && FMath::Abs(Q.Z - L.Z) < 1.f; });
			if (!R) { R = &Rows.AddDefaulted_GetRef(); R->D = D; R->P = Pl; R->Z = L.Z; R->Sample = P; }
			R->Iv.Add(FVector2D(U - H, U + H));
		}
		struct FBlock { FVector C, E, Out; bool bRound; int32 Soft = 0; };   // Soft: 1 = a painting or a sign, 2 = a hung thing (boat, net, shop sign, notice board)
		TArray<FBlock> Blocks;
		static const TCHAR* const Pr[] = { TEXT("window"), TEXT("shutters"), TEXT("door_"), TEXT("shopfront"), TEXT("gate_"), TEXT("arch_"), TEXT("wall_letter"), TEXT("mu_"), TEXT("wall_niche"), TEXT("balcony"), TEXT("awning"),
			TEXT("na_mon"), TEXT("na_boat"), TEXT("na_net"), TEXT("nb_"), TEXT("pilaster"), TEXT("quoin"), TEXT("wa_"), TEXT("bay_"), TEXT("arcade"), TEXT("gallery"), TEXT("dt_notice"), TEXT("bridge_"), TEXT("tower_") };
		for (const FPlaced& P : Keep)
		{
			const FString Nm = P.Piece.ToString(); bool bHit = false; for (const TCHAR* Q : Pr) if (Nm.StartsWith(Q)) { bHit = true; break; }
			FVector Mn, Mx; if (!bHit || !LocalBounds(P.Piece, Mn, Mx)) continue;
			const FBox W = FBox(Mn, Mx).TransformBy(P.T); Blocks.Add({ W.GetCenter(), W.GetExtent(), P.T.GetRotation().RotateVector(FVector::YAxisVector), Nm.StartsWith(TEXT("window_e")) || Nm.StartsWith(TEXT("wall_letter")) || Nm == TEXT("mu_compass"),
				Nm.StartsWith(TEXT("na_")) || Nm.StartsWith(TEXT("nb_")) || Nm.StartsWith(TEXT("dt_notice")) ? 2 : (Nm.StartsWith(TEXT("mu_")) || Nm.StartsWith(TEXT("wall_letter")) ? 1 : 0) });
		}
		for (const FSeam& S : GSeams) Blocks.Add({ S.Box.GetCenter(), S.Box.GetExtent(), S.N, false });
		OPWall::ForEachSign([&](const FVector& Face, const FVector& N, float HalfW, float Z0, float Z1) { Blocks.Add({ FVector(Face.X, Face.Y, (Z0 + Z1) * 0.5f) + N * 6.f, N.GetAbs() * 6.f + Tn(N).GetAbs() * HalfW + FVector(0, 0, (Z1 - Z0) * 0.5f), N, false, 1 }); });
		auto Merge = [](TArray<FVector2D>& A)
		{
			A.Sort([](const FVector2D& X, const FVector2D& Y) { return X.X < Y.X; });
			for (int32 i = 1; i < A.Num(); ++i) if (A[i].X <= A[i - 1].Y + 3.f) { A[i - 1].Y = FMath::Max(A[i - 1].Y, A[i].Y); A.RemoveAt(i--); }
		};
		auto Cut = [](TArray<FVector2D>& A, float X0, float X1)
		{
			for (int32 i = A.Num() - 1; i >= 0; --i)
			{
				const FVector2D S = A[i]; if (X1 <= S.X || X0 >= S.Y) continue;
				A.RemoveAt(i);
				if (X0 - S.X > 1.f) A.Add(FVector2D(S.X, X0));
				if (S.Y - X1 > 1.f) A.Add(FVector2D(X1, S.Y));
			}
		};
		auto Total = [](const TArray<FVector2D>& A) { float L = 0.f; for (const FVector2D& S : A) L += S.Y - S.X; return L; };
		for (FRow& R : Rows) Merge(R.Iv);
		// two bands close above each other: the longer one stays
		Rows.StableSort([&](const FRow& A, const FRow& B) { return Total(A.Iv) > Total(B.Iv); });
		GPlaced = MoveTemp(Keep);
		int32 NIn = 0, NOut = 0, NCutOff = 0;
		for (int32 Ri = 0; Ri < Rows.Num(); ++Ri)
		{
			FRow& R = Rows[Ri];
			const FVector N = Dn[R.D], T = Tn(N); const float Zc = R.Z + 7.f;
			auto Wall = [&](float U)
			{
				const FVector P = N * R.P + T * U; int32 X, Y;
				if (!Map->WorldToCell(P - N * 20.f, X, Y) || Map->GetCell(X, Y) != '#' || Map->IsCutCell(X, Y)) return false;
				if (WallTopAt(Map, X, Y) < R.Z + 60.f) return false;
				return Map->WorldToCell(P + N * 20.f, X, Y) && Map->GetCell(X, Y) != '#';
			};
			TArray<FVector2D> Stop; TArray<TPair<FVector2D, int32>> Soft;
			for (const FBlock& B : Blocks)
			{
				const float De = FVector::DotProduct(B.E, N.GetAbs()), Dc = FVector::DotProduct(B.C, N) - R.P;
				if (Dc + De < 2.f || Dc - De > 25.f || FMath::Abs(B.C.Z - Zc) > B.E.Z + 7.f) continue;
				float Ue = FVector::DotProduct(B.E, T.GetAbs()); const float Uc = FVector::DotProduct(B.C, T);
				if (B.bRound) { const float Dz = FMath::Abs(B.C.Z - Zc); if (Dz > Ue) continue; Ue = FMath::Sqrt(Ue * Ue - Dz * Dz); }
				Stop.Add(FVector2D(Uc - Ue, Uc + Ue));
				if (B.Soft) Soft.Emplace(FVector2D(Uc - Ue, Uc + Ue), B.Soft);
			}
			for (int32 j = 0; j < Ri; ++j)
				if (R.D == Rows[j].D && FMath::Abs(R.P - Rows[j].P) < 12.f && FMath::Abs(R.Z - Rows[j].Z) < 95.f) Stop.Append(Rows[j].Iv);   // rows laid before this one, final
			for (const FVector2D& S : Stop) Cut(R.Iv, S.X, S.Y);
			auto Blocked = [&](float U) { return !Wall(U) || Stop.ContainsByPredicate([&](const FVector2D& S) { return U > S.X && U < S.Y; }); };
			for (FVector2D& S : R.Iv)
			{
				NIn++;
				for (int32 e = 0; e < 2; ++e)
				{
					double& End = e ? S.Y : S.X; const float Dir = e ? 1.f : -1.f, From = End;
					if (Blocked(From + Dir * 2.f)) continue;
					for (float G = 5.f; G <= 260.f; G += 5.f)
					{
						const float U = From + Dir * G;
						const bool bMeets = R.Iv.ContainsByPredicate([&](const FVector2D& Q) { return &Q != &S && U > Q.X - 1.f && U < Q.Y + 1.f; });
						if (bMeets || Blocked(U)) { End = U; break; }
					}
				}
			}
			Merge(R.Iv);
			for (const FVector2D& S : Stop) Cut(R.Iv, S.X, S.Y);
			for (int32 i = R.Iv.Num() - 1; i >= 0; --i)
			{
				FVector2D& S = R.Iv[i];
				while (S.Y - S.X > 5.f && !Wall(S.X + 1.f)) S.X += 1.f;
				while (S.Y - S.X > 5.f && !Wall(S.Y - 1.f)) S.Y -= 1.f;
				const bool bA = Blocked(S.X - 3.f), bB = Blocked(S.Y + 3.f); const float Len = S.Y - S.X;
				// a band is part of the house: it ends at a corner, a pilaster or an opening. A stretch that stops at a hung thing, and a short one, goes
				auto SoftAt = [&](float U) { int32 K = 0; for (const TPair<FVector2D, int32>& Q : Soft) if (U > Q.Key.X && U < Q.Key.Y) K = FMath::Max(K, Q.Value); return K; };
				const int32 Sa = SoftAt(S.X - 3.f), Sb = SoftAt(S.Y + 3.f);
				if (Len < 260.f || !(bA && bB) || FMath::Max(Sa, Sb) == 2 || (Sa + Sb > 0 && Len < 400.f)) { ++NCutOff; R.Iv.RemoveAt(i); continue; }
				const int32 K = FMath::Max(1, FMath::RoundToInt(Len / 100.f));
				for (int32 k = 0; k < K; ++k)
				{
					FPlaced P = R.Sample; FVector L = N * R.P + T * (S.X + Len * (k + 0.5f) / K); L.Z = R.Z;
					FVector Sc = P.T.GetScale3D(); Sc.X = Len / K / 100.f; P.T.SetLocation(L); P.T.SetScale3D(Sc); GPlaced.Add(P); ++NOut;
				}
			}
		}
		// a doorstep whose door had to go
		TArray<FVector> Doors; for (const FPlaced& P : GPlaced) { const FString Nm = P.Piece.ToString(); if (Nm.StartsWith(TEXT("door_")) || Nm.StartsWith(TEXT("shopfront"))) Doors.Add(P.T.GetLocation()); }
		GPlaced.RemoveAll([&](const FPlaced& P)
		{
			return P.Piece.ToString().StartsWith(TEXT("doorstep")) && !Doors.ContainsByPredicate([&](const FVector& D) { return FVector::DistSquared(D, P.T.GetLocation()) < 60.f * 60.f; });
		});
		GProtDirty = true;
		UE_LOG(LogTemp, Display, TEXT("OPWALLFIX bands between floors: %d rows, %d stretches in, %d pieces out, %d leftovers removed"), Rows.Num(), NIn, NOut, NCutOff);
	}

	/** Corner stones and the pilasters between two fronts of a passage are part of the house: everything else keeps off them.
	 *  Only a door, an arch or a site sign is stronger: there the pilaster goes. */
	void StackQuoins()
	{
		// corner stones of one corner: laid once from the lowest to the highest, never two rows of stones inside each other
		struct FCorner { FPlaced P; float Z0, Z1; };
		TArray<FCorner> Cs; int32 NIn = 0, NOut = 0;
		TArray<FPlaced> Q;
		for (int32 i = GPlaced.Num() - 1; i >= 0; --i) if (GPlaced[i].Piece.ToString().StartsWith(TEXT("quoin"))) { Q.Add(GPlaced[i]); GPlaced.RemoveAt(i, EAllowShrinking::No); }
		Q.StableSort([](const FPlaced& A, const FPlaced& B) { return A.T.GetLocation().Z < B.T.GetLocation().Z; });
		for (const FPlaced& P : Q)
		{
			const FVector L = P.T.GetLocation(); const float Z1 = L.Z + 400.f * P.T.GetScale3D().Z; ++NIn;
			FCorner* C = Cs.FindByPredicate([&](const FCorner& O) { return FVector::Dist2D(O.P.T.GetLocation(), L) < 12.f && O.P.T.GetRotation().AngularDistance(P.T.GetRotation()) < 0.1f && L.Z < O.Z1 + 5.f; });
			if (C) C->Z1 = FMath::Max(C->Z1, Z1); else Cs.Add({ P, (float)L.Z, Z1 });
		}
		for (const FCorner& C : Cs)
		{
			const int32 N = FMath::Max(1, FMath::RoundToInt((C.Z1 - C.Z0) / 400.f)); const float H = (C.Z1 - C.Z0) / N;
			for (int32 i = 0; i < N; ++i)
			{
				FPlaced P = C.P; FVector L = P.T.GetLocation(), S = P.T.GetScale3D(); L.Z = C.Z0 + i * H; S.Z = H / 400.f;
				if (i > 0) { const FName Up(*(P.Piece.ToString() + TEXT("_up"))); if (FOPKit::Find(Up)) P.Piece = Up; }   // the wide foot stones only stand on the ground
				P.T.SetLocation(L); P.T.SetScale3D(S); GPlaced.Add(P); ++NOut;
			}
		}
		for (int32 i = 0; i < Cs.Num(); ++i) for (int32 j = 0; j < i; ++j)
			if (FVector::Dist2D(Cs[i].P.T.GetLocation(), Cs[j].P.T.GetLocation()) < 60.f && Cs[i].Z0 < Cs[j].Z1 - 5.f && Cs[j].Z0 < Cs[i].Z1 - 5.f)
				UE_LOG(LogTemp, Display, TEXT("OPWALLFIX two corner columns close together at %s and %s"), *Cs[i].P.T.ToHumanReadableString(), *Cs[j].P.T.ToHumanReadableString());
		UE_LOG(LogTemp, Display, TEXT("OPWALLFIX corner stones: %d pieces in, %d corners, %d pieces out"), NIn, Cs.Num(), NOut);
	}

	void RegisterFrames()
	{
		StackQuoins();
		TArray<int32> GoneSeams;
		for (int32 i = GSeams.Num() - 1; i >= 0; --i)
		{
			const FSeam S = GSeams[i]; bool bHit = false; const FBox Wide = S.Box.ExpandBy(FVector(2.f, 2.f, 0.f));
			for (const FPlaced& P : GPlaced)
			{
				const FString Nm = P.Piece.ToString();
				if (!(Nm.StartsWith(TEXT("door_")) || Nm.StartsWith(TEXT("shopfront")) || Nm.StartsWith(TEXT("gate_")) || Nm.StartsWith(TEXT("arch_")) || Nm.StartsWith(TEXT("bridge_")) || Nm.StartsWith(TEXT("wall_letter")))) continue;
				FVector Mn, Mx; if (LocalBounds(P.Piece, Mn, Mx) && FBox(Mn, Mx).TransformBy(P.T).Intersect(Wide)) { bHit = true; break; }
			}
			OPWall::ForEachSign([&](const FVector& Face, const FVector& N, float HalfW, float Z0, float Z1)
			{
				const FVector C = S.Box.GetCenter() - Face;
				if (FVector::DotProduct(N, S.N) > 0.9f && FMath::Abs(FVector::DotProduct(C, N)) < 40.f && FMath::Abs(C.X * N.Y) + FMath::Abs(C.Y * N.X) < HalfW + 20.f && S.Box.Min.Z < Z1 && S.Box.Max.Z > Z0) bHit = true;
			});
			if (bHit) { GoneSeams.Add(S.Link); GSeams.RemoveAt(i); } else OPWall::AddFixed(S.Box, S.N, TEXT("seam"));
		}
		if (GoneSeams.Num()) GPlaced.RemoveAll([&](const FPlaced& P) { return P.Piece == NCube && P.Link >= 0 && GoneSeams.Contains(P.Link); });
		for (const FPlaced& P : GPlaced)
		{
			if (!P.Piece.ToString().StartsWith(TEXT("quoin"))) continue;
			FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
			const FQuat Q = P.T.GetRotation();
			OPWall::AddFixed(FBox(FVector(Mn.X, 0.f, Mn.Z), Mx).TransformBy(P.T), Q.RotateVector(FVector::YAxisVector), TEXT("quoin"));
			OPWall::AddFixed(FBox(FVector(0.f, Mn.Y, Mn.Z), Mx).TransformBy(P.T), Q.RotateVector(FVector::XAxisVector), TEXT("quoin"));
		}
	}

	/** The wall colour changes only on a corner, behind a pilaster or a drain pipe: two plaster fields of different paint
	 *  that meet in the open get a solid pilaster on the joint, or the narrow one takes the paint of its neighbour. */
	int32 GSeamLeft = 0;
	void ColourSeams(AOPMap* Map)
	{
		struct FSlab { int32 I; FVector N, X; float D, U0, U1, Z0, Z1; };
		TArray<FSlab> Q;
		for (int32 i = 0; i < GPlaced.Num(); ++i)
		{
			const FPlaced& P = GPlaced[i]; if (P.Piece != NCube || P.Cls != CCore || !P.bShadow) continue;
			const FString Sl = P.S0.ToString(); if (!Sl.StartsWith(TEXT("Plaster")) && Sl != TEXT("Stone")) continue;
			const FVector S = P.T.GetScale3D().GetAbs() * 100.f; if (S.Y < 5.5f || S.Y > 6.5f || S.X < 20.f || S.Z < 150.f) continue;
			const FVector N = P.T.GetRotation().RotateVector(FVector::YAxisVector), X = P.T.GetRotation().RotateVector(FVector::XAxisVector), C = P.T.GetLocation();
			if (N.GetAbsMax() < 0.999f) continue;
			int32 Cx, Cy; if (!Map->WorldToCell(C + N * 50.f, Cx, Cy)) continue;
			const float U = FVector::DotProduct(C, X); Q.Add({ i, N, X, (float)FVector::DotProduct(C, N), U - (float)S.X * 0.5f, U + (float)S.X * 0.5f, FMath::Max((float)(C.Z - S.Z * 0.5f), Map->FloorZ(Cx, Cy)), (float)(C.Z + S.Z * 0.5f) });
		}
		struct FSolid { FBox B; FVector N; bool bCover; };
		TArray<FSolid> Sol;
		for (const FPlaced& P : GPlaced)
		{
			if (P.Piece == NCube) continue;
			const FString Nm = P.Piece.ToString(); FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
			if (Nm.StartsWith(TEXT("plinth")) || Nm.StartsWith(TEXT("cornice")) || Nm.StartsWith(TEXT("string_course")) || Nm.StartsWith(TEXT("skirt_")) || Nm.StartsWith(TEXT("roof")) || P.Anchor == AFlat || P.Anchor == ARoof) continue;
			const bool bCover = Nm.StartsWith(TEXT("pilaster")) || Nm.StartsWith(TEXT("quoin")) || Nm.StartsWith(TEXT("drain_pipe")) || Nm.Contains(TEXT("buttress"));
			Sol.Add({ FBox(Mn, Mx).TransformBy(P.T), P.T.GetRotation().RotateVector(FVector::YAxisVector), bCover });
		}
		for (const FSeam& S : GSeams) Sol.Add({ S.Box, S.N, true });
		int32 NNew = 0, NPaint = 0;
		TSet<uint64> Bad;   // joints that can be neither covered nor painted
		auto Same = [&](int32 a, int32 b) { return GPlaced[a].S0 == GPlaced[b].S0 && GPlaced[a].Tint.Equals(GPlaced[b].Tint, 0.02f); };
		for (int32 Pass = 0; Pass < 6; ++Pass)
		{
			bool bAgain = false; GSeamLeft = 0;
			for (int32 a = 0; a < Q.Num(); ++a) for (int32 b = 0; b < Q.Num(); ++b)
			{
				const FSlab &A = Q[a], &B = Q[b];
				if (a == b || FVector::DotProduct(A.N, B.N) < 0.9f || FMath::Abs(A.D - B.D) > 4.f || FMath::Abs(A.U1 - B.U0) > 3.f || Same(A.I, B.I)) continue;
				const float Z0 = FMath::Max(A.Z0, B.Z0), Z1 = FMath::Min(A.Z1, B.Z1); if (Z1 - Z0 < 100.f) continue;
				const float U = (A.U1 + B.U0) * 0.5f; const FVector At = A.N * A.D + A.X * U;
				int32 Hid = 0;
				for (int32 k = 0; k < 20; ++k)
				{
					const FVector P = At + A.N * 5.f + FVector(0, 0, Z0 + (Z1 - Z0) * (k + 0.5f) / 20.f);
					for (const FSolid& S : Sol) if (S.bCover && S.B.ExpandBy(FVector(3.f, 3.f, 8.f)).IsInside(P)) { ++Hid; break; }
				}
				if (Hid >= 12) continue;
				const float La = A.U1 - A.U0, Lb = B.U1 - B.U0; const float Top = Z1 - 36.f;
				FBox Pb(ForceInit); Pb += At - A.X * 24.f + FVector(0, 0, Z0 + 2.f); Pb += At + A.X * 24.f + A.N * 14.f + FVector(0, 0, Top);
				bool bFree = FMath::Min(La, Lb) >= 60.f && Top - Z0 > 200.f;
				for (const FSolid& S : Sol) if (bFree && S.B.Intersect(Pb)) bFree = false;
				for (const FBox& Mu : OPDressDetail::GMurals) if (bFree && Mu.Intersect(Pb)) bFree = false;
				if (bFree) OPWall::ForEachSign([&](const FVector& Face, const FVector& N, float HalfW, float S0, float S1)
				{
					const FVector D = Face - At;
					if (FVector::DotProduct(N, A.N) > 0.9f && FMath::Abs(FVector::DotProduct(D, N)) < 40.f && FMath::Abs(FVector::DotProduct(D, A.X)) < HalfW + 24.f && S0 < Top && S1 > Z0) bFree = false;
				});
				if (bFree && FMath::Min(La, Lb) >= 150.f)
				{
					const FLinearColor Stone(0.82f, 0.80f, 0.76f); const int32 Lk = GLink++; const float Psi = GPlaced[A.I].T.Rotator().Yaw;
					auto Part = [&](float Zc, const FVector& Sz) { FVector P = At; P.Z = Zc; Put(NCube, P, Psi, Sz / 100.f, Stone, FName("Stone"), NAME_None, CCore, false, AWall, GNone, -1, Lk); };
					Part(Z0 + 30.f, FVector(44.f, 24.f, 60.f)); Part((Z0 + 60.f + Top) * 0.5f, FVector(32.f, 18.f, Top - Z0 - 60.f)); Part(Top - 10.f, FVector(44.f, 24.f, 20.f));
					FBox Sb(ForceInit); Sb += At - A.X * 20.f + FVector(0, 0, Z0); Sb += At + A.X * 20.f + A.N * 11.f + FVector(0, 0, Top); GSeams.Add({ Sb, A.N, Lk });
					Sol.Add({ Sb, A.N, true }); ++NNew; continue;
				}
				const uint64 Key = ((uint64)FMath::Min(A.I, B.I) << 32) | (uint32)FMath::Max(A.I, B.I);
				if (Bad.Contains(Key))
				{
					// painted once already and still two colours: a slim stone strip fits beside windows where the full pilaster does not
					FBox Sb(ForceInit); Sb += At - A.X * 9.f + FVector(0, 0, Z0 + 2.f); Sb += At + A.X * 9.f + A.N * 9.f + FVector(0, 0, Z1 - 4.f);
					bool bSlim = true;
					for (const FSolid& S : Sol) if (S.B.Intersect(Sb)) { bSlim = false; break; }
					for (const FBox& Mu : OPDressDetail::GMurals) if (Mu.Intersect(Sb)) bSlim = false;
					if (bSlim)
					{
						const int32 Lk = GLink++; FVector P = At; P.Z = (Z0 + Z1 - 4.f) * 0.5f;
						Put(NCube, P, GPlaced[A.I].T.Rotator().Yaw, FVector(18.f, 18.f, Z1 - 4.f - Z0) / 100.f, FLinearColor(0.82f, 0.80f, 0.76f), FName("Stone"), NAME_None, CCore, false, AWall, GNone, -1, Lk);
						GSeams.Add({ Sb, A.N, Lk }); Sol.Add({ Sb, A.N, true }); ++NNew; continue;
					}
					++GSeamLeft; UE_LOG(LogTemp, Verbose, TEXT("OPSEAM open joint at (%.0f,%.0f) z %.0f..%.0f %s/%s"), At.X, At.Y, Z0, Z1, *GPlaced[A.I].S0.ToString(), *GPlaced[B.I].S0.ToString()); continue; }
				Bad.Add(Key);   // one try for a pair, so that two houses never paint the field between them in turns
				const int32 To = La <= Lb ? A.I : B.I, Fr = La <= Lb ? B.I : A.I;
				GPlaced[To].S0 = GPlaced[Fr].S0; GPlaced[To].Tint = GPlaced[Fr].Tint; ++NPaint; bAgain = true;
			}
			if (!bAgain) break;
		}
		GProtDirty = true;
		UE_LOG(LogTemp, Display, TEXT("OPSEAM %d pilasters on colour joints, %d fields repainted, %d joints left open"), NNew, NPaint, GSeamLeft);
	}

	/** Foot of the walls along a ramp: one sloped course of stone in line with the floor (level plinth stones made stairs with gaps there),
	 *  an upright block where it ends, a kerb along cover. */
	void RampFeet(AOPMap* M)
	{
		TArray<TPair<FBox, FVector>> Doors;
		for (const FPlaced& P : GPlaced)
		{
			const FString Nm = P.Piece.ToString(); FVector Mn, Mx;
			if ((Nm.StartsWith(TEXT("door_")) || Nm.StartsWith(TEXT("shopfront")) || Nm.StartsWith(TEXT("gate_"))) && !Nm.StartsWith(TEXT("door_canopy")) && LocalBounds(P.Piece, Mn, Mx)) Doors.Add({ FBox(Mn, Mx).TransformBy(P.T), P.T.GetRotation().RotateVector(FVector::YAxisVector) });
		}
		const FLinearColor White = FLinearColor::White; int32 NBand = 0;
		for (const FOPMapBlock& Bk : M->GetBlocks())
		{
			if (Bk.Kind != 1) continue;
			const FVector Up = Bk.Rot.RotateVector(FVector::UpVector), Ax = Bk.Rot.RotateVector(FVector::XAxisVector), Ay = Bk.Rot.RotateVector(FVector::YAxisVector), Top = Bk.Center + Up * 50.f;
			const int32 N = FMath::Max(1, FMath::RoundToInt(Bk.Size.X * Ax.Size2D() / 100.f)); const float St = Bk.Size.X / N;
			for (int32 s = -1; s <= 1; s += 2)
			{
				TArray<uint8> K; K.Init(0, N + 2);   // 1 wall, 2 cover
				for (int32 i = 0; i < N; ++i)
				{
					const FVector P = Top + Ax * (-Bk.Size.X * 0.5f + (i + 0.5f) * St) + Ay * (s * (Bk.Size.Y * 0.5f + 40.f)); int32 X, Y; if (!M->WorldToCell(P, X, Y)) continue;
					const char Ch = M->GetCell(X, Y); K[i + 1] = Ch == '#' ? 1 : ((Ch == 'c' || Ch == 'C' || Ch == 'F') ? 2 : 0);
					if (K[i + 1] == 1) for (const auto& D : Doors) if (D.Key.ExpandBy(FVector(6.f, 6.f, 0.f)).IsInsideXY(P - Ay * (s * 40.f)) && FMath::Abs(D.Key.Min.Z - P.Z) < 150.f) { K[i + 1] = 0; break; }
				}
				for (int32 i = 1; i <= N; )
				{
					if (!K[i]) { ++i; continue; }
					int32 j = i; while (j + 1 <= N && K[j + 1] == K[i]) ++j;
					const float A = -Bk.Size.X * 0.5f + (i - 1) * St, B = -Bk.Size.X * 0.5f + j * St, C = (A + B) * 0.5f; const FVector E = Ay * s; const float Ed = Bk.Size.Y * 0.5f;
					if (K[i] == 2) PutQ(NCube, Top + Ax * C + E * (Ed - 5.f) + Up * 5.f, Bk.Rot, FVector(B - A, 10.f, 10.f) / 100.f, White, FName("StoneDark"), NAME_None, CMid, false, AFree, GNone, -1);
					else
					{
						PutQ(NCube, Top + Ax * C + E * (Ed - 3.5f) + Up * 21.f, Bk.Rot, FVector(B - A, 7.f, 44.f) / 100.f, White, FName("Stone"), NAME_None, CCore, false, AFree, GNone, -1);
						PutQ(NCube, Top + Ax * C + E * (Ed - 4.5f) + Up * 45.f, Bk.Rot, FVector(B - A, 9.f, 6.f) / 100.f, White, FName("Trim"), NAME_None, CMid, false, AFree, GNone, -1);
						const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Ax.Y, Ax.X));
						for (int32 e = 0; e < 2; ++e)
						{
							const FVector P = Top + Ax * (e ? B - 10.f : A + 10.f) + E * (Ed - 6.f);
							Put(NCube, P + FVector(0, 0, 33.f), Yaw, FVector(20.f, 12.f, 78.f) / 100.f, FLinearColor(0.9f, 0.88f, 0.84f), FName("Stone"), NAME_None, CCore, false, AFree, GNone, -1);
						}
						++NBand;
					}
					i = j + 1;
				}
			}
		}
		GProtDirty = true;
		UE_LOG(LogTemp, Display, TEXT("OPDRESS ramp feet: %d sloped courses"), NBand);
	}

	/** Last word of the walls: a hung thing cut by a pilaster goes, one door stands in an opening, and a retaining wall laid in
	 *  courses goes on in courses to the end of its step. */
	void TidyHung(AOPMap* M)
	{
		const auto Is = [](const FPlaced& P, const TCHAR* Pf) { return P.Piece.ToString().StartsWith(Pf); };
		TArray<FBox> Post; for (const FSeam& S : GSeams) Post.Add(S.Box);
		TArray<FVector4> Panel; TArray<FPlaced> Ret;
		for (const FPlaced& P : GPlaced)
		{
			FVector Mn, Mx; const FVector L = P.T.GetLocation();
			if (Is(P, TEXT("pilaster")) && LocalBounds(P.Piece, Mn, Mx)) Post.Add(FBox(Mn, Mx).TransformBy(P.T));
			else if (Is(P, TEXT("door_plank"))) Panel.Add(FVector4(L.X, L.Y, L.Z, P.T.Rotator().Yaw));
			else if (Is(P, TEXT("dt_retain"))) Ret.Add(P);
		}
		int32 NOar = 0, NDoor = 0, NRet = 0;
		GPlaced.RemoveAll([&](const FPlaced& P)
		{
			const FVector L = P.T.GetLocation(); FVector Mn, Mx;
			if (Is(P, TEXT("na_oars")) && LocalBounds(P.Piece, Mn, Mx)) { const FBox B = FBox(Mn, Mx).TransformBy(P.T); for (const FBox& S : Post) if (S.Intersect(B)) { ++NOar; return true; } }
			if (Is(P, TEXT("door_panel"))) for (const FVector4& D : Panel) if (FVector::Dist(L, FVector(D.X, D.Y, D.Z)) < 40.f && FMath::Abs(FMath::FindDeltaAngleDegrees(P.T.Rotator().Yaw, (float)D.W)) < 10.f) { ++NDoor; return true; }
			return false;
		});
		TArray<FVector> At; for (const FPlaced& P : Ret) At.Add(P.T.GetLocation());
		for (const FPlaced& P : Ret)
		{
			const FVector N = P.T.GetRotation().RotateVector(FVector::YAxisVector), X = P.T.GetRotation().RotateVector(FVector::XAxisVector), L = P.T.GetLocation();
			const auto Step = [&](const FVector& Q, float& Hi, float& Lo)
			{
				int32 Ax, Ay, Bx, By; if (!M->WorldToCell(Q - N * 50.f, Ax, Ay) || !M->WorldToCell(Q + N * 50.f, Bx, By) || M->GetCell(Ax, Ay) == '#' || M->GetCell(Bx, By) == '#' || M->IsRampCell(Ax, Ay) || M->IsRampCell(Bx, By)) return false;
				Hi = M->FloorZ(Ax, Ay); Lo = M->FloorZ(Bx, By); return true;
			};
			float H0, L0; if (!Step(L + X * 50.f, H0, L0) || H0 - L0 < 60.f) continue;
			for (int32 s = -1; s <= 1; s += 2)
			{
				int32 n = 0;
				for (; n < 12; ++n)
				{
					const FVector Q = L + X * (s * (150.f + n * 100.f)); float Hi, Lo; if (!Step(Q, Hi, Lo) || FMath::Abs(Hi - H0) > 2.f || FMath::Abs(Lo - L0) > 2.f) break;
					bool bHas = false; for (const FVector& O : At) if (FMath::Abs(FVector::DotProduct(O - Q, X)) < 99.f && FVector::Dist2D(O, Q) < 101.f && FMath::Abs(O.Z - L.Z) < 20.f) bHas = true;
					if (bHas) break;
				}
				for (int32 k = 0; k < n; k += 2)
				{
					const bool bHalf = k + 1 >= n; FPlaced C = P; C.T.SetLocation(L + X * (s * (bHalf ? 150.f + k * 100.f : 200.f + k * 100.f)));
					if (bHalf) C.T.SetScale3D(C.T.GetScale3D() * FVector(0.5, 1., 1.));
					At.Add(C.T.GetLocation()); GPlaced.Add(C); ++NRet;
				}
			}
		}
		GProtDirty = true;
		UE_LOG(LogTemp, Display, TEXT("OPDRESS tidy: %d oars across a pilaster and %d second doors removed, %d retaining wall sections added"), NOar, NDoor, NRet);
	}

	void ResolveWalls(AOPMap* Map)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix"))) RegisterFrames();
		OPWall::Begin(Map);
		for (const FPlaced& P : GPlaced)
			if (P.Piece == NCube)
			{
				const FVector S = P.T.GetScale3D().GetAbs() * 100.f;
				if ((S.X >= 80.f) + (S.Y >= 80.f) + (S.Z >= 80.f) >= 2) OPWall::AddBacking(FBox(FVector(-50.f), FVector(50.f)).TransformBy(P.T));
			}
		// two medallions with one letter side by side: the small one next to its arrow stays
		{
			auto IsLetter = [](FName N) { return N.ToString().StartsWith(TEXT("wall_letter")); };
			const int32 Before = GPlaced.Num();
			if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix")))
				for (int32 i = GPlaced.Num() - 1; i >= 0; --i)
				{
					const FPlaced A = GPlaced[i];
					if (!IsLetter(A.Piece)) continue;
					const FVector Na = A.T.GetRotation().RotateVector(FVector::YAxisVector), Pa = A.T.GetLocation();
					for (const FPlaced& B : GPlaced)
					{
						if (B.Piece != A.Piece || B.T.GetScale3D().X >= A.T.GetScale3D().X - 0.05f) continue;
						const FVector D = B.T.GetLocation() - Pa;
						if (FVector::DotProduct(Na, B.T.GetRotation().RotateVector(FVector::YAxisVector)) > 0.9f && FMath::Abs(FVector::DotProduct(D, Na)) < 20.f && D.Size2D() < 450.f) { GPlaced.RemoveAt(i); break; }
					}
				}
			if (Before != GPlaced.Num()) UE_LOG(LogTemp, Display, TEXT("OPWALLFIX removed %d doubled site letters"), Before - GPlaced.Num());
		}
		TArray<TPair<int32, int32>> Order;   // priority, index
		TMap<FName, int32> Prio;
		for (int32 i = 0; i < GPlaced.Num(); ++i)
		{
			int32* P = Prio.Find(GPlaced[i].Piece);
			if (!P) P = &Prio.Add(GPlaced[i].Piece, OPWall::Priority(GPlaced[i].Piece.ToString()));
			if (*P >= 0) Order.Add(TPair<int32, int32>(*P, i));
		}
		Order.StableSort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key < B.Key; });
		TArray<bool> Gone; Gone.Init(false, GPlaced.Num());
		for (const TPair<int32, int32>& O : Order)
		{
			FPlaced& P = GPlaced[O.Value];
			FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
			FBox W(ForceInit); for (int32 k = 0; k < 8; ++k) W += P.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
			FVector Move; float Sz;
			if (!OPWall::Claim(P.Piece.ToString(), W, P.T.GetRotation().RotateVector(FVector::YAxisVector), Move, Sz)) { Gone[O.Value] = true; continue; }
			if (Sz != 1.f) { FVector S = P.T.GetScale3D(); const float Z = P.T.GetLocation().Z; const float NewZ = W.Min.Z + (Z - W.Min.Z) * Sz; S.Z *= Sz; P.T.SetScale3D(S); P.T.SetLocation(FVector(P.T.GetLocation().X, P.T.GetLocation().Y, NewZ)); }
			P.T.AddToTranslation(Move);
		}
		int32 n = 0;
		for (int32 i = 0; i < GPlaced.Num(); ++i) if (!Gone[i]) { if (n != i) GPlaced[n] = GPlaced[i]; ++n; }
		GPlaced.SetNum(n);
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix"))) { ColourSeams(Map); Courses(Map); }
		OPDressDetail::Bands(Map);   // after the walls are settled: a band is cut only at what really stands
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix"))) CutPlinths();
		RampFeet(Map);
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix"))) TidyHung(Map);
		GProtDirty = true;
		if (FParse::Param(FCommandLine::Get(), TEXT("OPWallDump")))
			for (const FPlaced& P : GPlaced)
			{
				const FString Nm = P.Piece.ToString(); FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
				const FBox W = FBox(Mn, Mx).TransformBy(P.T);
				UE_LOG(LogTemp, Display, TEXT("OPWALLALL %s cube n-1 %.0f %.0f %.0f %.0f %.0f %.0f"), *Nm, W.Min.X, W.Min.Y, W.Min.Z, W.Max.X, W.Max.Y, W.Max.Z);
			}
	}

	/** No two surfaces in one plane: they fight for the depth buffer and flicker while the player moves (found by -OPSurfCheck).
	 *  Of two blocks sharing a plane the smaller face comes forward by 4 mm; faces on the map grid (walls, breakable blocks) are left the same way. */
	void Unfight()
	{
		struct FCube { int32 I; double M[2][3]; bool bMoved = false; };
		TArray<FCube> Q; TMap<FIntPoint, TArray<int32>> At;
		const auto Set = [](FCube& C, int32 s, int32 a, double By) { C.M[s][a] += s ? By : -By; C.bMoved = true; };
		int32 NFace = 0, NKit = 0;
		for (int32 i = 0; i < GPlaced.Num(); ++i)
		{
			FPlaced& P = GPlaced[i];
			const FQuat R = P.T.GetRotation();
			if (P.Piece != NCube)
			{
				const FString N = P.Piece.ToString(); FVector Off = FVector::ZeroVector;
				if (N.StartsWith(TEXT("na_mon")) || N.StartsWith(TEXT("nb_sign")) || N.StartsWith(TEXT("dt_tiles")) || N.StartsWith(TEXT("shopfront")) || N.StartsWith(TEXT("planter_stone"))) Off = FVector(0.f, 0.6f, 0.f);
				else if (N.StartsWith(TEXT("cornice_"))) Off = FVector(0.f, 0.3f, -0.3f);
				else if (N.StartsWith(TEXT("step_edge"))) Off = FVector(0.f, 0.3f, 0.3f);
				else if (N.StartsWith(TEXT("quoin_"))) Off = FVector(0.f, 0.f, -2.2f);
				else if (N.StartsWith(TEXT("arch_")) || N.StartsWith(TEXT("bridge_arch"))) { P.T.SetScale3D(P.T.GetScale3D() * FVector(0.9985, 1., 1.)); ++NKit; }   // its springing ends lie in the plane of the wall coat
				else if (N.StartsWith(TEXT("door_plank"))) Off = FVector(0.f, 2.6f, 0.f);
				else if (N.StartsWith(TEXT("door_"))) Off = FVector(0.f, 0.8f, 0.f);
				else if (N.StartsWith(TEXT("window_"))) Off = FVector(0.f, 0.5f, 0.5f);
				else if (N.StartsWith(TEXT("shutters_open"))) Off = FVector(0.f, 1.f, 0.f);
				else if (N.StartsWith(TEXT("amphora"))) Off = FVector(0.f, 0.f, 0.6f);
				else if (N == TEXT("crate_seal")) { P.T.SetScale3D(P.T.GetScale3D() * 1.008f); ++NKit; }
				else if (N == TEXT("candles")) Off = FVector(0.f, 0.f, 0.6f);
				if (!Off.IsZero()) { P.T.AddToTranslation(R.RotateVector(Off)); ++NKit; }
				continue;
			}
			if (R.GetUpVector().Z < 0.99999)   // sloped caps and roofs: the side that lies along a gable steps back from its plane
			{
				const FVector Ax3[3] = { R.GetAxisX(), R.GetAxisY(), R.GetAxisZ() }; FVector S = P.T.GetScale3D();
				for (int32 a = 0; a < 3; ++a) if (FMath::Abs(Ax3[a].Z) < 1e-4 && Ax3[a].GetAbsMax() > 0.99999 && (FMath::Abs(S[a]) > 0.6 || P.S0.ToString().StartsWith(TEXT("Plaster")))) { S[a] += FMath::Sign(S[a]) * (FMath::Abs(S[a]) > 0.6 ? -0.018 : 0.024); ++NFace; }   // (a thin gable board comes forward instead)
				P.T.SetScale3D(S); continue;
			}
			if (R.GetForwardVector().GetAbsMax() < 0.99999) { P.T.AddToTranslation(FVector(0.f, 0.f, -0.2f)); continue; }      // blocks along chamfered corners
			const FBox B = FBox(FVector(-50.f), FVector(50.f)).TransformBy(P.T);
			FCube C; C.I = i; for (int32 a = 0; a < 3; ++a) { C.M[0][a] = B.Min[a]; C.M[1][a] = B.Max[a]; }
			for (int32 a = 0; a < 2; ++a) for (int32 s = 0; s < 2; ++s) if (FMath::Abs(C.M[s][a] - FMath::RoundToDouble(C.M[s][a] / 50.) * 50.) < 0.1) { Set(C, s, a, 0.4); ++NFace; }
			const int32 Id = Q.Add(C);
			for (int32 x = FMath::FloorToInt(B.Min.X / 300.f); x <= FMath::FloorToInt(B.Max.X / 300.f); ++x) for (int32 y = FMath::FloorToInt(B.Min.Y / 300.f); y <= FMath::FloorToInt(B.Max.Y / 300.f); ++y) At.FindOrAdd(FIntPoint(x, y)).Add(Id);
		}
		bool bAgain = true; int32 Pass = 0;
		for (; Pass < 8 && bAgain; ++Pass)
		{
			bAgain = false;
			for (const auto& KV : At)
				for (int32 u = 0; u < KV.Value.Num(); ++u) for (int32 v = u + 1; v < KV.Value.Num(); ++v)
				{
					FCube &A = Q[KV.Value[u]], &B = Q[KV.Value[v]];
					for (int32 a = 0; a < 3; ++a) for (int32 s = 0; s < 2; ++s)
					{
						if ((a == 2 && s == 0) || FMath::Abs(A.M[s][a] - B.M[s][a]) > 0.2) continue;
						const int32 b = (a + 1) % 3, c = (a + 2) % 3;
						if (FMath::Min(A.M[1][b], B.M[1][b]) - FMath::Max(A.M[0][b], B.M[0][b]) < 1. || FMath::Min(A.M[1][c], B.M[1][c]) - FMath::Max(A.M[0][c], B.M[0][c]) < 1.) continue;
						const double Fa = (A.M[1][b] - A.M[0][b]) * (A.M[1][c] - A.M[0][c]), Fb = (B.M[1][b] - B.M[0][b]) * (B.M[1][c] - B.M[0][c]);
						const bool bA = Fa < Fb - 1. || (FMath::Abs(Fa - Fb) <= 1. && A.I > B.I);
						Set(bA ? A : B, s, a, 0.4); ++NFace; bAgain = true;
					}
				}
		}
		for (const FCube& C : Q)
		{
			if (!C.bMoved) continue;
			FTransform& T = GPlaced[C.I].T;
			const FVector Mn(C.M[0][0], C.M[0][1], C.M[0][2]), Mx(C.M[1][0], C.M[1][1], C.M[1][2]); FVector S = (Mx - Mn) / 100.f;
			if (FMath::Abs(T.GetRotation().GetForwardVector().X) < 0.5f) Swap(S.X, S.Y);
			T.SetLocation((Mn + Mx) * 0.5f); T.SetScale3D(S);
		}
		UE_LOG(LogTemp, Display, TEXT("OPUNFIGHT %d block faces brought forward in %d passes, %d kit pieces"), NFace, Pass, NKit);
	}

	// ------------------------------------------------------------------------------------------------ flush into chunked instanced meshes
	struct FFlushStats { int32 Inst = 0, Comps = 0; };
	FFlushStats Flush(AActor* Owner, USceneComponent* Root)
	{
		FFlushStats St; TMap<FName, FIntVector> CompStat;
		if (OPMapEdit::Active())   // the player's own changes of the map (OPMapEdit.h)
		{
			TArray<OPMapEdit::FItem> It; It.Reserve(GPlaced.Num());
			for (const FPlaced& P : GPlaced) { OPMapEdit::FItem& I = It.AddDefaulted_GetRef(); I.Piece = P.Piece; I.Cls = P.Cls; I.bShadow = P.bShadow; I.Base.T = P.T; I.Base.Tint = P.Tint; I.Base.S0 = P.S0; I.Base.S1 = P.S1; }
			OPMapEdit::Pass(OPMapEdit::LTown, It);
			GPlaced.Reset(It.Num());
			for (const OPMapEdit::FItem& I : It)
			{
				if (I.Cur.bGone || !Known(I.Piece)) continue;
				FPlaced& P = GPlaced.AddDefaulted_GetRef(); P.Piece = I.Piece; P.Cls = I.Cls; P.bShadow = I.bShadow; P.T = I.Cur.T; P.Tint = I.Cur.Tint; P.S0 = I.Cur.S0; P.S1 = I.Cur.S1; P.EditId = I.Id;
			}
		}
		TMap<FBKey, TArray<int32>> B;
		for (int32 i = 0; i < GPlaced.Num(); ++i)
		{
			const FPlaced& P = GPlaced[i];
			FBKey K; K.P = P.Piece; K.S0 = P.S0; K.S1 = P.S1; K.Cls = P.Cls; K.bSh = P.bShadow;
			// Small squares: the CPU skips whole groups that stand behind walls, and that saves more than the extra components cost
			// (measured 23.12.2026 at 2560x1440: 28 m squares 2.70 ms GPU and 1213 draw calls, 8-11 m squares 2.47 ms and 1063).
			const FVector L = P.T.GetLocation(); const float Ck = P.Cls == CCore ? 850.f : 1100.f; K.CX = FMath::FloorToInt(L.X / Ck); K.CY = FMath::FloorToInt(L.Y / Ck);
			B.FindOrAdd(K).Add(i);
		}
		TMap<FName, UStaticMesh*> Meshes;
		auto MeshOf = [&](FName P) -> UStaticMesh*
		{
			if (UStaticMesh** F = Meshes.Find(P)) return *F;
			UStaticMesh* M = nullptr;
			if (P == NCube) M = OPCube(); else if (P == NCyl) M = OPCylinder();
			else if (P == NCone) M = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
			else if (const FOPKitPiece* K = FOPKit::Find(P)) M = FOPKit::LoadMesh(*K);
			Meshes.Add(P, M); return M;
		};
		TMap<FName, UMaterialInterface*> Mats;
		auto MatOf = [&](FName S) -> UMaterialInterface*
		{
			if (UMaterialInterface** F = Mats.Find(S)) return *F;
			UMaterialInterface* M = FOPKit::Material(S); Mats.Add(S, M); return M;
		};
		for (auto& KV : B)
		{
			const FBKey& K = KV.Key;
			UStaticMesh* Mesh = MeshOf(K.P);
			if (!Mesh) continue;
			UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Owner);
			I->SetStaticMesh(Mesh);
			// arches keep their full model: the simplified one loses the ends of the plaster over the ring, and the sky shows between arch and wall
			I->SetLODDistanceScale(K.P.ToString().StartsWith(TEXT("arch_")) ? 8.f : FOPKit::FullLodRange(K.P.ToString()) ? 1.f : 0.5f);   // simpler models from half the distance: no visible difference on buildings (plants keep theirs), 0.15 ms GPU in the market
			if (!K.S0.IsNone()) if (UMaterialInterface* M = MatOf(K.S0)) I->SetMaterial(0, M);
			if (!K.S1.IsNone()) if (UMaterialInterface* M = MatOf(K.S1)) I->SetMaterial(1, M);
			I->SetMobility(EComponentMobility::Static);
			I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			I->bDisableCollision = true;
			I->SetGenerateOverlapEvents(false);
			{
				const FString Nm = K.P.ToString();
				const bool bBig = Nm.StartsWith(TEXT("$")) || Nm.StartsWith(TEXT("cornice")) || Nm.StartsWith(TEXT("crate")) || Nm.StartsWith(TEXT("stall")) || Nm.StartsWith(TEXT("balcony")) || Nm.StartsWith(TEXT("arch_"));
				I->SetCastShadow(K.bSh && bBig && K.Cls == CCore);   // small kit parts never cast shadows (perf)
			}
			I->SetCanEverAffectNavigation(false);
			I->bFillCollisionUnderneathForNavmesh = false;
			I->NumCustomDataFloats = 3;
			I->SetupAttachment(Root);
			I->RegisterComponent();
			TArray<FTransform> Xf; Xf.Reserve(KV.Value.Num());
			for (int32 Idx : KV.Value) Xf.Add(GPlaced[Idx].T);
			I->AddInstances(Xf, false, true, false);
			for (int32 j = 0; j < KV.Value.Num(); ++j)
			{
				const FLinearColor& T = GPlaced[KV.Value[j]].Tint;
				if (T.R == 1.f && T.G == 1.f && T.B == 1.f) { const float D[3] = { 1.f, 1.f, 1.f }; I->SetCustomData(j, MakeArrayView(D, 3), false); }
				else { const float D[3] = { T.R, T.G, T.B }; I->SetCustomData(j, MakeArrayView(D, 3), false); }
				if (GPlaced[KV.Value[j]].EditId >= 0) OPMapEdit::Bind(GPlaced[KV.Value[j]].EditId, I, j);
			}
			const bool bDet = OPDressDetail::IsDetailPiece(K.P.ToString());   // the detail layer is culled sooner (draw call budget)
			if (K.Cls == CSmall) I->SetCullDistances(0, bDet ? 1600 : 3200);
			else if (K.Cls == CMid) I->SetCullDistances(0, bDet ? 3800 : 7500);
			I->MarkRenderStateDirty();
			GComps[K.Cls].Add(I);
			St.Inst += KV.Value.Num(); ++St.Comps;
			FIntVector& Cs = CompStat.FindOrAdd(K.P); ++Cs.X; Cs.Y += KV.Value.Num(); Cs.Z = Mesh->GetNumSections(0);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("OPCompStat")))   // dev: which pieces cost the most draw calls (components x material sections)
		{
			CompStat.ValueSort([](const FIntVector& A, const FIntVector& B2) { return A.X * A.Z > B2.X * B2.Z; });
			for (const auto& C : CompStat) UE_LOG(LogTemp, Display, TEXT("OPCOMP %s comps %d inst %d sections %d draws %d"), *C.Key.ToString(), C.Value.X, C.Value.Y, C.Value.Z, C.Value.X * C.Value.Z);
		}
		return St;
	}

	// ------------------------------------------------------------------------------------------------ palette
	FString Inf(const FString& Info, const TCHAR* Key)
	{
		TArray<FString> Parts; Info.ParseIntoArray(Parts, TEXT(";"));
		const FString Pre = FString(Key) + TEXT("=");
		for (const FString& P : Parts) if (P.StartsWith(Pre)) return P.Mid(Pre.Len());
		return FString();
	}
	bool InfHas(const FString& Info, const TCHAR* Flag)
	{
		TArray<FString> Parts; Info.ParseIntoArray(Parts, TEXT(";"));
		for (const FString& P : Parts) if (P == Flag) return true;
		return false;
	}

	/** 0 north / attack side (ochre), 1 centre (terracotta and rose), 2 south (cool sea tones), 3 spawns (cream). */
	int32 GroupOf(const FString& A)
	{
		static const TCHAR* const GA[] = { TEXT("pasaz_a"), TEXT("targ"), TEXT("kantor"), TEXT("piwnica"), TEXT("a_long"), TEXT("dziedziniec"), TEXT("tunel_a"), TEXT("ogrod"), TEXT("site_a"), TEXT("heaven"), TEXT("a_short"), TEXT("podworze_a"), TEXT("brama_a") };
		static const TCHAR* const GM[] = { TEXT("zjazd"), TEXT("rynek"), TEXT("zaulek"), TEXT("okno"), TEXT("plac"), TEXT("nisza"), TEXT("przejazd") };
		for (const TCHAR* S : GA) if (A == S) return 0;
		for (const TCHAR* S : GM) if (A == S) return 1;
		if (A == TEXT("baza") || A == TEXT("garaz")) return 3;
		return 2;
	}
	/** Colour scheme of the town: -OPPal=0..3; 3 = cool coast, chosen by the user on 22.12.2026 (default); 0 = the first, warm yellow/orange one. */
	int32 Palette()
	{
		static const int32 N = []() { int32 V = 3; FParse::Value(FCommandLine::Get(), TEXT("-OPPal="), V); return FMath::Clamp(V, 0, 3); }();
		return N;
	}
	/** Plaster tint that gives the wanted colour (as seen on screen, 0..1) on the material "Plaster". */
	FCol ToPlaster(float R, float G, float B)
	{
		return { TEXT("Plaster"), FMath::Pow(R / 0.97f, 2.2f), FMath::Pow(G / 0.80f, 2.2f), FMath::Pow(B / 0.46f, 2.2f) };
	}
	FCol HouseColour(int32 Grp, int32 K)
	{
		// night town: slate, blue-violet, sea green, some ochre that glows under the lanterns (screen colours); group x house
		static const float T[4][4][3] = {
			{ { .46f, .51f, .63f }, { .45f, .45f, .60f }, { .64f, .65f, .70f }, { .64f, .52f, .40f } },
			{ { .38f, .55f, .56f }, { .64f, .65f, .70f }, { .44f, .44f, .59f }, { .46f, .52f, .62f } },
			{ { .41f, .48f, .62f }, { .40f, .56f, .52f }, { .63f, .53f, .42f }, { .63f, .63f, .72f } },
			{ { .48f, .52f, .63f }, { .60f, .61f, .68f }, { .40f, .53f, .57f }, { .45f, .46f, .59f } } };
		const float* V = T[FMath::Clamp(Grp, 0, 3)][K & 3];
		return ToPlaster(V[0], V[1], V[2]);
	}
	// ------------------------------------------------------------------------------------------------ house fronts of three passages
	/** Three narrow passages of side A are built of long bare walls or of 1 m slots (which would all be bare stone). Each side is cut into
	 *  house fronts of different colours, with a pilaster on every cut. Colour only: the same 6 cm slab, no collision. Cells: along = x or y. */
	struct FPassage { bool bAlongX; float Fixed, Yaw, From, To; float Cut[3]; int32 NCut; int32 Col[4]; float New(float U) const { return bAlongX ? OPMapRemap::X(U) : OPMapRemap::Y(U); } };   // layout 1 cells, New() = present ones   // Col: 0 slate, 1 teal, 2 plum, 3 amber
	static const FPassage GPassages[] = {
		{ true,  41.f,  90.f, 36.f, 68.f, { 45.f, 54.f, 60.5f }, 3, { 0, 3, 2, 1 } },   // zaulek, north side
		{ true,  46.f, -90.f, 36.f, 68.f, { 43.f, 52.f, 63.f }, 3, { 3, 2, 1, 0 } },    // zaulek, south side
		{ false, 74.f,   0.f, 30.f, 41.f, { 33.8f, 36.5f }, 2, { 0, 3, 1 } },           // a_short, west
		{ false, 78.f, 180.f, 30.f, 41.f, { 33.1f, 36.5f }, 2, { 1, 3, 2 } },           // a_short, east
		{ true,  47.f,  90.f, 18.f, 31.f, { 21.2f, 27.7f }, 2, { 1, 3, 2 } },           // zjazd, north side
		{ true,  53.f, -90.f, 18.f, 31.f, { 22.25f, 28.7f }, 2, { 2, 0, 3 } },          // zjazd, south side
		// the dim places of the south half and the kantor (cream boxes hang here, so the fronts keep to cool and ochre tones)
		{ true,  45.f,  90.f, 78.f, 95.f, { 82.f, 86.f, 91.f }, 3, { 1, 3, 0, 2 } },      // przejazd, north side
		{ true,  49.f, -90.f, 78.f, 95.f, { 84.f, 88.f, 93.f }, 3, { 3, 2, 1, 0 } },      // przejazd, south side
		{ false, 100.f,  0.f, 58.f, 76.f, { 64.f, 71.f }, 2, { 1, 3, 0 } },               // podworze_b, west
		{ false, 105.f,  0.f, 55.f, 63.f, { 59.f }, 1, { 3, 1 } },                        // podworze_b, north pocket
		{ false, 109.f, 180.f, 55.f, 76.f, { 62.f, 69.f }, 2, { 3, 0, 1 } },              // podworze_b, east
		{ true,  75.f, -90.f, 100.f, 109.f, { 104.f }, 1, { 2, 3 } },                     // podworze_b, south
		{ false, 18.f,   0.f, 55.f, 70.f, { 63.f, 67.f }, 2, { 3, 1, 2 } },               // pasaz_b, west
		{ false, 22.f, 180.f, 55.f, 71.f, { 59.f, 64.f }, 2, { 1, 3, 0 } },               // pasaz_b, east
		{ false, 73.f,   0.f, 44.f, 53.f, { 49.07f }, 1, { 3, 1 } },                        // plac, the corner with the A sign
		{ true,  53.f,  90.f, 69.f, 73.f, {}, 0, { 3 } },                                 // plac, south face of the same house
		{ false, 45.f, 180.f, 12.f, 19.f, { 14.f, 16.f }, 2, { 1, 3, 2 } },               // kantor, east
		{ true,  12.f,  90.f, 35.f, 46.f, { 39.f, 43.f }, 2, { 2, 3, 1 } } };             // kantor, north
	FCol PassageColour(int32 C)
	{
		static const float T[4][3] = { { .36f, .47f, .70f }, { .36f, .50f, .52f }, { .43f, .37f, .63f }, { .66f, .50f, .33f } };
		return ToPlaster(T[C & 3][0], T[C & 3][1], T[C & 3][2]);
	}
	const FPassage* PassageOf(const FVector& Loc, float Yaw)
	{
		const float Cx = Loc.X / 100.f + AOPMap::GW * 0.5f, Cy = Loc.Y / 100.f + AOPMap::GH * 0.5f;
		for (const FPassage& P : GPassages)
		{
			const float Along = P.bAlongX ? Cx : Cy, Fix = P.bAlongX ? Cy : Cx, Fixed = P.bAlongX ? OPMapRemap::Y(P.Fixed) : OPMapRemap::X(P.Fixed);
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, P.Yaw)) < 1.f && FMath::Abs(Fix - Fixed) < 0.1f && Along > P.New(P.From) && Along < P.New(P.To)) return &P;
		}
		return nullptr;
	}
	int32 PassageColumn(const FPassage& P, float Along) { int32 i = 0; while (i < P.NCut && Along >= P.New(P.Cut[i])) ++i; return P.Col[i]; }

	/** One accent (shutters, doors, floor border) per area: its identity colour. */
	FName AccentOf(int32 AreaId, int32 Grp)
	{
		static const TCHAR* const A[3][4] = { { TEXT("PaintTeal"), TEXT("PaintGreen"), TEXT("WoodDark"), TEXT("PaintTeal") },
			{ TEXT("PaintGreen"), TEXT("WoodDark"), TEXT("PaintCream"), TEXT("Wood") }, { TEXT("PaintGreen"), TEXT("PaintCream"), TEXT("WoodDark"), TEXT("Terracotta") } };
		return FName(A[FMath::Clamp(Grp, 0, 2)][(AreaId * 7 + Grp) & 3]);
	}
	FName AwningOf(int32 AreaId) { return (AreaId & 1) ? FName(TEXT("FabricSand")) : FName(TEXT("Fabric")); }

	/** 0 cobbles, 1 big slabs, 2 terracotta (gardens), 3 wood (inside), 4 dark stone (cellar, garage) */
	int32 FloorStyle(const FString& A)
	{
		if (A == TEXT("site_a") || A == TEXT("site_b") || A == TEXT("targ") || A == TEXT("plac") || A == TEXT("dziedziniec") || A == TEXT("studnia") || A == TEXT("rynek")) return 1;
		if (A == TEXT("ogrod") || A == TEXT("podworze_a") || A == TEXT("podworze_b") || A == TEXT("balkon") || A == TEXT("heaven") || A == TEXT("nisza")) return 2;
		if (A == TEXT("kantor") || A == TEXT("sklep") || A == TEXT("magazyn")) return 3;
		if (A == TEXT("piwnica") || A == TEXT("garaz") || A == TEXT("baza")) return 4;
		return 0;
	}

	// ------------------------------------------------------------------------------------------------ wall faces
	FFace MakeFace(const FOPMapSlot& S)
	{
		FFace F; const float Th = FMath::DegreesToRadians(S.Yaw);
		F.O = FVector(S.Loc.X, S.Loc.Y, 0.f); F.N = FVector(FMath::Cos(Th), FMath::Sin(Th), 0.f); F.X = FVector(FMath::Sin(Th), -FMath::Cos(Th), 0.f); F.Psi = S.Yaw - 90.f;
		return F;
	}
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
	float TopAtWorld(const AOPMap* M, const FVector& P) { int32 X, Y; if (!M->WorldToCell(P, X, Y)) return -1.f; return WallTopAt(M, X, Y); }

	/** Modules of a band over [A,B] without the excluded intervals (doors, balconies): each free stretch gets 1 m modules scaled to fit. */
	template<typename F> void BandOver(float A, float B, TArray<FVector2D> Excl, F&& Fn)
	{
		Excl.Sort([](const FVector2D& X, const FVector2D& Y) { return X.X < Y.X; });
		float Cur = A;
		auto Run = [&](float P, float Q) { if (Q - P < 20.f) return; const int32 N = FMath::Max(1, FMath::RoundToInt((Q - P) / 100.f)); const float Sx = (Q - P) / (N * 100.f); for (int32 i = 0; i < N; ++i) Fn(P + (i + 0.5f) * Sx * 100.f, Sx); };
		for (const FVector2D& E : Excl) { if (E.X > Cur) Run(Cur, FMath::Min(E.X, B)); Cur = FMath::Max(Cur, E.Y); }
		if (Cur < B) Run(Cur, B);
	}

	// ------------------------------------------------------------------------------------------------ one unit of a facade
	/** Tiled roofs of this build. On a corner house two of them cross; when the gable of one stands over most of the other,
	 *  only a strip of eave sticks out of the gable wall, so that other roof goes. */
	struct FRoofRun { FFace F; float U0, U1, T, VEnd; int32 First, Last; };
	TArray<FRoofRun> GRoofs;
	void DropCrossedRoofs()
	{
		TArray<int32> Out;
		for (int32 a = 0; a < GRoofs.Num(); ++a)
		{
			const FRoofRun& A = GRoofs[a]; bool bGone = false;
			for (int32 b = 0; b < GRoofs.Num() && !bGone; ++b)
			{
				const FRoofRun& B = GRoofs[b];
				if (b == a || Out.Contains(b) || FMath::Abs(FVector::DotProduct(A.F.N, B.F.N)) > 0.1f || B.T - A.T < -60.f || B.T - A.T > 400.f) continue;
				for (const float Ue : { B.U0 + 3.f, B.U1 - 3.f })
				{
					const FVector P0 = B.F.P(Ue, 0.f, 0.f) - A.F.P(0.f, 0.f, 0.f), P1 = B.F.P(Ue, B.VEnd, 0.f) - A.F.P(0.f, 0.f, 0.f);
					const float V = FVector::DotProduct(P0, A.F.N); if (V > 30.f || V < -150.f) continue;                 // the gable stands right behind the front of A ...
					const float Mid = FVector::DotProduct(B.F.P((B.U0 + B.U1) * 0.5f, 0.f, 0.f) - A.F.P(0.f, 0.f, 0.f), A.F.N); if (Mid > V) continue;   // ... and its roof runs back over A
					const float Ua = FVector::DotProduct(P0, A.F.X), Ub = FVector::DotProduct(P1, A.F.X);
					if (FMath::Min(A.U1, FMath::Max(Ua, Ub)) - FMath::Max(A.U0, FMath::Min(Ua, Ub)) > 0.6f * (A.U1 - A.U0)) { bGone = true; break; }
				}
			}
			if (bGone) { Out.Add(a); const FVector P = A.F.P((A.U0 + A.U1) * 0.5f, 0.f, 0.f); UE_LOG(LogTemp, Display, TEXT("OPDRESS roof dropped at %.0f %.0f top %.0f, %.0f cm"), P.X, P.Y, A.T, A.U1 - A.U0); }
		}
		for (int32 i = Out.Num() - 1; i >= 0; --i) GPlaced.RemoveAt(GRoofs[Out[i]].First, GRoofs[Out[i]].Last - GRoofs[Out[i]].First, EAllowShrinking::No);
		GProtDirty = true;
		UE_LOG(LogTemp, Display, TEXT("OPDRESS %d of %d tiled roofs dropped: they stood inside the gable of the next house"), Out.Num(), GRoofs.Num());
		GRoofs.Reset();
	}

	void DressUnit(FCtx& C, int32 Idx, const FFace& F, float L, bool bFlip, float U0, float U1, float Base, float T, int32 Depth, const FEnd& EL, const FEnd& ER, int32 Unit)
	{
		const FOPMapSlot& S = (*C.Slots)[Idx];
		const FString& Info = S.Info; const bool bLow = InfHas(Info, TEXT("low"));
		const int32 Grp = GroupOf(S.Area.ToString()); int32 AreaId = 0;
		{ int32 X, Y; if (C.Map->WorldToCell(S.Loc - FVector(F.N.X, F.N.Y, 0.f) * 50.f, X, Y)) AreaId = C.Map->AreaId(X, Y); }
		const FCol Cl = HouseColour(Grp, C.HouseK[Idx]);
		FName Plaster(Cl.Slot); FLinearColor Tint(Cl.R, Cl.G, Cl.B);
		const bool bShort = (U1 - U0) < 330.f && !bLow && EL.Type != 0 && ER.Type != 0;   // a short piece that goes on into a longer house keeps its plaster
		if (bShort) { Plaster = FName("Stone"); Tint = FLinearColor(0.78f, 0.74f, 0.68f); }   // short pillars: full stone, one material
		const FName Accent = AccentOf(AreaId, Grp);
		const float Len = U1 - U0, Uc = (U0 + U1) * 0.5f, H = T - Base, Psi = F.Psi;
		// cell coordinate along a passage of the point at u
		const FPassage* Ps = PassageOf(S.Loc, S.Yaw);
		auto AlongAt = [&](float U) { const FVector P = F.P(U, 0.f, 0.f); return Ps->bAlongX ? P.X / 100.f + AOPMap::GW * 0.5f : P.Y / 100.f + AOPMap::GH * 0.5f; };
		if (Ps) { const FCol Pc = PassageColour(PassageColumn(*Ps, AlongAt(Uc))); Plaster = FName(Pc.Slot); Tint = FLinearColor(Pc.R, Pc.G, Pc.B); }
		const uint32 Hs = (uint32)Idx * 31u + (uint32)Unit;
		const FLinearColor White = FLinearColor::White;
		// plaster field: 6 cm slab around the face (3 cm proud), below the cornice line its top is hidden by the roof cap
		if (!Ps) Box(F.P(Uc, 0.f, Base - 20.f + (T - 1.f - Base + 20.f) * 0.5f), Psi, FVector(Len, 6.f, T - 1.f - (Base - 20.f)), Plaster, Tint, CCore, true);
		else
		{
			const float A0 = AlongAt(U0), A1 = AlongAt(U1), Lo = FMath::Min(A0, A1), Hi = FMath::Max(A0, A1);
			auto UOf = [&](float A) { return U0 + (A - A0) / (A1 - A0) * (U1 - U0); };
			float From = Lo;
			for (int32 i = 0; i <= Ps->NCut; ++i)
			{
				const float To = i < Ps->NCut ? FMath::Clamp(Ps->New(Ps->Cut[i]), From, Hi) : Hi;
				if (To - From > 0.001f)
				{
					const float Ua = UOf(From), Ub = UOf(To); const FCol Pc = PassageColour(Ps->Col[i]);
					Box(F.P((Ua + Ub) * 0.5f, 0.f, Base - 20.f + (T - 1.f - Base + 20.f) * 0.5f), Psi, FVector(FMath::Abs(Ub - Ua), 6.f, T - 1.f - (Base - 20.f)), FName(Pc.Slot), FLinearColor(Pc.R, Pc.G, Pc.B), CCore, true);
				}
				From = To;
			}
			const FLinearColor Stone(0.82f, 0.80f, 0.76f);
			for (int32 i = 0; i < Ps->NCut; ++i)
			{
				const float CutN = Ps->New(Ps->Cut[i]); if (CutN < Lo || CutN >= Hi) continue;
				const float Uk = UOf(CutN), Top = T - 36.f;   // a solid pilaster on the cut: base block, shaft, cap under the cornice
				const int32 Lk = GLink++;
				auto Part = [&](float Zc, const FVector& Sz) { Put(NCube, F.P(Uk, 0.f, Zc), Psi, Sz / 100.f, Stone, FName("Stone"), NAME_None, CCore, false, AWall, GNone, -1, Lk); };
				Part(Base + 30.f, FVector(44.f, 24.f, 60.f)); Part((Base + 60.f + Top) * 0.5f, FVector(32.f, 18.f, Top - Base - 60.f)); Part(Top - 10.f, FVector(44.f, 24.f, 20.f));
				FBox Sb(ForceInit); Sb += F.P(Uk - 20.f, 0.f, Base); Sb += F.P(Uk + 20.f, 11.f, Top); GSeams.Add({ Sb, F.N, Lk });
			}
		}
				auto Modules = [&](float A, float B, int32& N, float& Sx) { N = FMath::Max(1, FMath::RoundToInt((B - A) / 100.f)); Sx = (B - A) / (N * 100.f); };

		// children of this unit (needed to keep the bands clear of doors, balconies and awnings)
		TArray<FVector2D> Occ, DoorOcc;
		struct FKid { int32 I; float U; };
		TArray<FKid> Kids;
		bool bAwn = false;
		for (int32 K : C.Kids[Idx]) { const FOPMapSlot& Ks = (*C.Slots)[K]; const float U = FVector::DotProduct(Ks.Loc - S.Loc, F.X); if (U > U0 + 1.f && U < U1 - 1.f) Kids.Add({ K, U }); }
		TArray<FKid> AllKids;
		for (int32 K : C.Kids[Idx]) AllKids.Add({ K, (float)FVector::DotProduct((*C.Slots)[K].Loc - S.Loc, F.X) });
		for (const FKid& K : AllKids)
		{
			const FOPMapSlot& Ks = (*C.Slots)[K.I];
			if (Ks.Kind == FName(TEXT("balcony"))) Occ.Add(FVector2D(K.U - 110.f, K.U + 110.f));
			if (Ks.Kind == FName(TEXT("awning"))) { Occ.Add(FVector2D(K.U - Ks.Len * 50.f - 10.f, K.U + Ks.Len * 50.f + 10.f)); bAwn = true; }
			if (Ks.Kind == FName(TEXT("door")) && Ks.Tag == FName(TEXT("shop"))) DoorOcc.Add(FVector2D(K.U - 112.f, K.U + 112.f));
		}
		bool bRamp = false; { int32 X, Y; if (C.Map->WorldToCell(F.P(Uc, 50.f, 0.f), X, Y)) bRamp = C.Map->IsRampCell(X, Y); }   // along a ramp: RampFeet
		// plinth
		{
			const FName Pl = (Hs % 3 == 0) ? FName("plinth_b") : FName("plinth_a");
			if (!bRamp) BandOver(U0 - (EL.Type == 1 ? 7.4f : 0.f), U1 + (ER.Type == 1 ? 7.4f : 0.f), {}, [&](float U, float Sx) { Put(Pl, F.P(U, 0.f, Base), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, AWall, GBand, Idx); });
			// (round an outer corner both runs go on by their own depth; a whole module squeezed to 8 cm there looked like crumbs)
		}
		// cornice
		{
			int32 N; float Sx; Modules(U0, U1, N, Sx);
			const FName Co = bLow ? FName("cornice_a") : FName("cornice_b");   // one type, dentils run unbroken
			for (int32 i = 0; i < N; ++i) Put(Co, F.P(U0 + (i + 0.5f) * Sx * 100.f, 0.f, T - 36.f), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, AWall, GBand, Idx);
			if (EL.Type == 1) Put(Co, F.P(U0 - 11.f, 0.f, T - 36.f), Psi, FVector(0.23f, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, AFree, GBand, Idx);
			if (ER.Type == 1) Put(Co, F.P(U1 + 11.f, 0.f, T - 36.f), Psi, FVector(0.23f, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, AFree, GBand, Idx);
		}
		const bool bString = !bLow && !bRamp && H >= 560.f;
		if (bString)
		{
			TArray<FVector2D> Ex = Occ; Ex.Append(DoorOcc);
			BandOver(U0, U1, Ex, [&](float U, float Sx) { Put(FName("string_course"), F.P(U, 0.f, Base + 300.f), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, AWall, GBand, Idx); });
		}
		// pilasters / quoins at the ends
		auto Column = [&](float U, bool bQuoin, bool bRightEnd)
		{
			const float Top = T - 36.f;
			if (bQuoin)
			{
				const FName Q = (H01(Hs, 9) < 0.5f) ? FName("quoin_corner_400") : FName("quoin_corner_400b");
				const int32 N = FMath::Max(1, FMath::CeilToInt((T - Base) / 400.f));
				for (int32 i = 0; i < N; ++i)
				{
					const float Z = FMath::Min(Base + i * 400.f, T - 400.f);
					Put(Q, F.P(U, 0.f, Z), bRightEnd ? Psi : Psi + 90.f, FVector(1.f), White, NAME_None, NAME_None, CCore, true, AWall, GItem, Idx);
				}
			}
			else
			{
								const FName Pv = (Hs % 3 == 0) ? FName("pilaster_a") : ((Hs % 3 == 1) ? FName("pilaster_b") : FName("pilaster_c"));
				const int32 N = FMath::Max(1, FMath::CeilToInt((Top - Base) / 398.f));
				for (int32 i = 0; i < N; ++i)
				{
					const float Z = (i == N - 1) ? FMath::Max(Base, Top - 398.f) : Base + i * 398.f;
					Put(Pv, F.P(U + (bRightEnd ? -24.f : 24.f), 0.f, Z), Psi, FVector(1.f, 0.6f, 1.f), White, NAME_None, NAME_None, CCore, true, AWall, GItem, Idx);
				}
			}
		};
		auto EndLogic = [&](const FEnd& E, bool bRight)
		{
			const float U = bRight ? U1 : U0;
			if (E.Type == 1) { if (E.N < 0 || Idx < E.N) Column(U, true, bRight); }
			else if (E.Type == 0)
			{
				const bool bOwn = (E.N < 0) || (E.NTop < 0.f) || (E.NTop < T - 1.f) || (FMath::Abs(E.NTop - T) < 1.f && Idx < E.N);
				if (bOwn && Len > 330.f && !bLow) Column(U, false, bRight);
			}
			else if (E.Type == 2 && !bLow && !bAwn && H01(Hs, bRight ? 3 : 2) < 0.5f)
				Put(FName("drain_pipe"), F.P(U + (bRight ? -16.f : 16.f), 0.f, Base), Psi, FVector(1.f, 0.55f, 1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GItem, Idx);
		};
		EndLogic(EL, false); EndLogic(ER, true);
		// the taller neighbour's bare side wall above a lower house: plaster slab at the boundary plane, 4 m deep
		auto Side = [&](const FEnd& E, bool bRight)
		{
			if (E.Type != 0 || E.NTop < 0.f || E.NTop >= T - 1.f) return;   // only where THIS unit is taller than the neighbour
			const float U = bRight ? U1 : U0, Dp = FMath::Min(Depth, 4) * 100.f;
			Box(F.P(U, -Dp * 0.5f, 0.f) + FVector(0, 0, E.NTop + (T - 1.f - E.NTop) * 0.5f), Psi + 90.f, FVector(Dp, 6.f, T - 1.f - E.NTop), Plaster, Tint, CCore, true);
		};
		Side(EL, false); Side(ER, true);

		// ---- richness: wall niche, vent grille, hanging shop sign (all within 15 cm of the wall or above 2.6 m)
		if (!bLow && H >= 400.f)
		{
			auto Free = [&](float U, float Half) { for (const FKid& Kd : AllKids) if (FMath::Abs(Kd.U - U) < Half + 100.f) return false; return U - Half > U0 + 60.f && U + Half < U1 - 60.f; };
			bool bNiche = false;
			if (Len >= 400.f && H01(Hs, 21) < 0.5f)
			{
				const float Un = U0 + 120.f + H01(Hs, 22) * (Len - 240.f);
				if (Free(Un, 50.f)) { bNiche = true; Put(FName("wall_niche_a"), F.P(Un, 0.f, Base + 120.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GOpen, Idx); }
			}
			if (!bNiche && Len >= 300.f && H01(Hs, 23) < 0.35f)
			{
				const float Uv = U0 + 100.f + H01(Hs, 24) * (Len - 200.f);
				if (Free(Uv, 40.f)) Put(FName("vent_grille_a"), F.P(Uv, 0.f, Base + 90.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GOpen, Idx);
			}
			if (!bAwn)
				for (const FKid& Kd : AllKids)
				{
					const FOPMapSlot& Dk = (*C.Slots)[Kd.I];
					if (Dk.Kind == TEXT("door") && Dk.Tag == FName(TEXT("shop")) && Kd.U > U0 + 220.f && Kd.U < U1 - 120.f && H01(Hs, 25) < 0.8f)
					{
						static const char* const Sg[4] = { "sign_bread", "sign_fish", "sign_key", "sign_scissors" };
						const FName Sn = Pick({ Sg[(Idx + Kd.I) & 3] });
						if (!Sn.IsNone()) Put(Sn, F.P(Kd.U + 130.f, 0.f, Base + 280.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GOpen, Idx);
					}
				}
		}

		// ---- roof: cap, tiles, ridge, chimney or terrace
		const float DepthCm = FMath::Min(Depth, 8) * 100.f;
		const bool bTerrace = bLow || DepthCm < 200.f || C.ForceTerrace.Contains(Idx) || H01(Hs, 4) < 0.22f;
		const float Shr = 6.f;
		const float RU0 = U0 + Shr + (EL.Type == 1 || EL.Type == 2 ? 70.f : 0.f), RU1 = U1 - Shr - (ER.Type == 1 || ER.Type == 2 ? 70.f : 0.f);
		const FName RoofCap((H01(Hs, 5) < 0.5f) ? "Clay" : "Terracotta");
		if (bTerrace)
		{
			const float Dd = FMath::Max(40.f, FMath::Min(DepthCm, 400.f));
			Box(F.P(Uc, -Dd * 0.5f + 20.f, T + 5.f), Psi, FVector(Len - 2.f * Shr, Dd + 40.f, 12.f), FName("StoneDark"), FLinearColor(1.1f, 1.05f, 1.f), CCore, false);
			// parapet along the street edge with a cornice cap
			if (!bLow || true)
			{
				Box(F.P(Uc, -6.f, T + 50.f), Psi, FVector(Len - 2.f * Shr, 20.f, 90.f), Plaster, Tint, CCore, true);
				int32 N; float Sx; Modules(U0 + Shr, U1 - Shr, N, Sx);
				for (int32 i = 0; i < N; ++i) Put(FName("cornice_a"), F.P(U0 + Shr + (i + 0.5f) * Sx * 100.f, -6.f + 0.f, T + 90.f - 36.f + 36.f), Psi, FVector(Sx, 0.5f, 0.25f), White, NAME_None, NAME_None, CCore, false, ARoof, GBand, Idx);
			}
			if (!bLow && Len > 250.f && H01(Hs, 6) < 0.8f)
			{
				const float Pu = Uc + (H01(Hs, 7) - 0.5f) * Len * 0.5f;
				Put(FName("planter_stone"), F.P(Pu, -80.f, T + 11.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CMid, false, ARoof, GItem, Idx);
				Put(FName("amphora_b"), F.P(Pu + 120.f, -80.f, T + 11.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, ARoof, GItem, Idx);
			}
		}
		else if (RU1 - RU0 > 150.f)
		{
			const int32 RoofFirst = GPlaced.Num();
			const bool bDouble = DepthCm >= 440.f;
			const int32 R = bDouble ? FMath::Clamp(FMath::FloorToInt((DepthCm - 40.f) / 353.f), 1, 2) : 1;
			const float Dd = FMath::Min(DepthCm, bDouble ? R * 353.f + 40.f : 240.f);
			Box(F.P((RU0 + RU1) * 0.5f, -Dd * 0.5f + 25.f, T + 5.f), Psi, FVector(RU1 - RU0, Dd + 50.f, 12.f), RoofCap, White, CCore, false);
			int32 N; float Sx; Modules(RU0, RU1, N, Sx);
			const FName Rt = FName("roof_tiles"), Rb = FName("roof_tiles_b");
			for (int32 i = 0; i < N; ++i)
			{
				const float U = RU0 + (i + 0.5f) * Sx * 100.f;
				Put(FName("roof_eave"), F.P(U, 0.f, T), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, ARoof, GBand, Idx);
				for (int32 k = 0; k < R; ++k)
					Put(((i + k + Idx) & 1) ? Rt : Rb, F.P(U, 30.f - 176.6f * k, T + 3.f + 93.9f * k), Psi + 180.f, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, ARoof, GBand, Idx);
				const float VR = 30.f - 176.6f * R;
				if (bDouble)
				{
					for (int32 k = 0; k < R; ++k)
						Put(((i + k + Idx) & 1) ? Rb : Rt, F.P(U, VR - 176.6f * (R - k), T + 3.f + 93.9f * k), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, ARoof, GBand, Idx);
					Put(FName("roof_ridge"), F.P(U, VR, T + 3.f + 93.9f * R - 4.f), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, ARoof, GBand, Idx);
				}
				else Put(FName("roof_ridge"), F.P(U, VR, T + 3.f + 93.9f * R - 4.f), Psi, FVector(Sx, 1.f, 1.f), White, NAME_None, NAME_None, CCore, false, ARoof, GBand, Idx);
			}
			// gable closures: stepped plaster slabs under the tile slopes at both roof ends (no open roof ends seen from the ground)
			{
				const float VRr = 30.f - 176.6f * R, VEnd = bDouble ? VRr - 176.6f * R : VRr;
				for (int32 e = 0; e < 2; ++e)
				{
					const float Ue = e == 0 ? RU0 + 3.f : RU1 - 3.f;
					for (float v = 6.f; v > VEnd + 1.f; v -= 50.f)   // from behind the eave: nothing shows under the overhang
					{
						const float vc = FMath::Max(v - 25.f, VEnd);
						// a lower house next door: the gable goes down to its top, or the roof would float over a gap
						{
							int32 Qx, Qy; float Tn = -1.f;   // the roof may reach over the corner: look a little further in when that is the open side
							for (const float In : { 10.f, -40.f, 40.f, 100.f }) if (Tn < 0.f && vc < -10.f && C.Map->WorldToCell(F.P(e == 0 ? RU0 + In : RU1 - In, vc, 0.f), Qx, Qy)) Tn = WallTopAt(C.Map, Qx, Qy);
							if (Tn > 0.f && Tn < T - 30.f) Box(F.P(Ue, vc, (Tn - 6.f + T) * 0.5f), Psi, FVector(6.f, 50.f, T - Tn + 6.f), Plaster, Tint, CMid, false, ARoof, GNone, -1);
						}
						const float Hh = 3.f + 0.532f * ((vc >= VRr) ? (30.f - vc) : ((30.f - VRr) - (VRr - vc)));
						if (Hh < 6.f) continue;
						const float Ht = FMath::Max(Hh - 10.f, 4.f);   // the steps end inside the sloping board below
						Box(F.P(Ue, vc, T + Ht * 0.5f), Psi, FVector(6.f, 50.f, Ht), Plaster, Tint, CMid, false, ARoof, GNone, -1);
					}
					// one sloping board per roof side: a straight gable edge under the tiles, not a staircase
					for (int32 Sd = 0; Sd < (bDouble ? 2 : 1); ++Sd)
					{
						const FVector A = F.P(Ue, Sd == 0 ? -10.f : VEnd + 40.f, T + 3.f + 0.532f * 40.f), B = F.P(Ue, VRr, T + 3.f + 0.532f * (30.f - VRr));
						const FVector D = (B - A).GetSafeNormal(), Sdw = F.P(1.f, 0.f, 0.f) - F.P(0.f, 0.f, 0.f), Up = FVector::CrossProduct(D, Sdw).GetSafeNormal() * (FVector::CrossProduct(D, Sdw).Z > 0.f ? 1.f : -1.f);
						PutQ(NCube, (A + B) * 0.5f - Up * 15.f, FRotationMatrix::MakeFromXZ(D, Up).ToQuat(), FVector(FVector::Dist(A, B), 7.f, 30.f) / 100.f, Tint, Plaster, NAME_None, CMid, false, ARoof, GNone, -1);
					}
				}
			}
			if (bDouble && Len > 300.f && H01(Hs, 8) < 0.5f)
			{
				const float Pu = Uc + (H01(Hs, 10) - 0.5f) * Len * 0.4f;
				Put(FName("chimney_a"), F.P(Pu, 30.f - 176.6f * R - 10.f, T + 3.f + 93.9f * R - 30.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CMid, true, ARoof, GItem, Idx);
			}
			OPDressDetail::Roof(C, Idx, F, RU0, RU1, T, R, (uint32)Idx * 977u + (uint32)Unit * 61u + 5u);
			GRoofs.Add({ F, RU0, RU1, T, bDouble ? 30.f - 353.2f * R : 30.f - 176.6f * R, RoofFirst, GPlaced.Num() });
		}

		// ---- openings from the slots
		const bool bGlass = !bLow && H >= 500.f && S.Area != TEXT("baza") && S.Area != TEXT("garaz");
		int32 WinN = 0; bool bHasBalc = false;
		for (const FKid& K : Kids) if ((*C.Slots)[K.I].Kind == TEXT("balcony") && H >= 760.f) bHasBalc = true;
		const OPDressDetail::FPlan DPlan = OPDressDetail::Unit(C, Idx, F, U0, U1, Base, T, Depth, EL, ER, Unit, bLow, bAwn, bHasBalc);   // facade composition and wall furniture (OPDressDetail.cpp)
		const bool bDetail = OPDressDetail::Enabled();
		auto NearW = [&](float U)
		{
			for (float d = -400.f; d <= 400.f; d += 50.f)
			{
				for (float V : { -50.f, 50.f, -150.f })
				{
					int32 X, Y; if (!C.Map->WorldToCell(F.P(U + d, V, Base + 10.f), X, Y)) continue;
					const char Ch = C.Map->GetCell(X, Y); if (Ch == 'w' || Ch == 'k') return true;
				}
			}
			return false;
		};
		for (const FKid& K : Kids)
		{
			const FOPMapSlot& Ks = (*C.Slots)[K.I];
			const float Fl = Base;
			if (Ks.Kind == TEXT("door") && NearW(K.U)) continue;   // the plank panel of a breakable stays one clean element
			const int32 Link = GLink++;
			const uint32 Hk = (uint32)K.I * 17u;
			const FName Shut = Accent;
			if (Ks.Kind == TEXT("window") && bGlass)
			{
				++WinN;
				const bool bUpper = Ks.Tag == TEXT("upper");
				if (DPlan.Blocked(K.U)) continue;   // a bay or a gallery takes this place
				// a balcony door replaces the upper window under a balcony
				bool bBalc = false;
				for (const FKid& K2 : Kids) if ((*C.Slots)[K2.I].Kind == TEXT("balcony") && FMath::Abs(K2.U - K.U) < 30.f) bBalc = true;
				if (bBalc && bUpper) continue;
				const float Sill = Ks.Loc.Z;
				if (bUpper && Fl + 420.f + 170.f > T - 36.f - 10.f) continue;
				const float Rn = H01(Hk, 1);
				FName Win = (bUpper && Rn < 0.45f) ? FName("window_b") : ((Len > 520.f && Rn > 0.85f && !bUpper) ? FName("window_d") : FName("window_a"));
				float Oz = (Win == FName("window_a") || Win == FName("window_d")) ? Sill - 2.f : Sill;
				Put(Win, F.P(K.U, 4.f, Oz), Psi, FVector(1.f, 0.6f, 1.f), White, NAME_None, NAME_None, CMid, false, AWall, GOpen, Idx, Link);
				if (Win == FName("window_a"))
				{
					const float Sr = H01(Hk, 2);
					const float Edge = FMath::Min(K.U - U0, U1 - K.U);
					const float Dv = bDetail ? H01(Hk, 12) : 1.f;   // detail variants: half shutters, bars, curtains
					int32 Sh = 0;   // 0 none, 1 closed, 2 open, 3 half
					if (Edge < 62.f) Sh = 0;
					else if (Edge < 200.f || Sr < 0.40f) Sh = 1;
					else if (Sr < 0.85f) Sh = 2;
					if (Sh == 1 && Edge >= 200.f && Dv < 0.26f) Sh = 3; else if (Sh == 2 && Dv < 0.22f) Sh = 3;
					if (Sh == 1) Put(FName("shutters_closed"), F.P(K.U, 4.f, Oz), Psi, FVector(1.f, 0.7f, 1.f), White, Shut, NAME_None, CMid, false, AWall, GOpen, Idx, Link);
					else if (Sh == 2) Put(FName("shutters_open"), F.P(K.U, 4.f, Oz), Psi, FVector(1.f, 0.7f, 1.f), White, Shut, NAME_None, CMid, false, AWall, GOpen, Idx, Link);
					else if (Sh == 3) Put(FName("shutters_half_a"), F.P(K.U, 4.f, Oz), Psi, FVector(1.f, 0.7f, 1.f), White, Shut, NAME_None, CMid, false, AWall, GOpen, Idx, Link);
					if (bDetail && Sh != 1)
					{
						const float Cv = H01(Hk, 13);
						if (!bUpper && Sh != 3 && Cv < 0.40f) Put(FName("bars_a"), F.P(K.U, 4.f, Oz), Psi, FVector(1.f, 0.8f, 1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GNone, Idx, Link);
						else if (Cv > 0.50f && Cv < 0.88f) Put(FName("curtain_a"), F.P(K.U, 4.f, Oz), Psi, FVector(1.f), (K.I & 1) ? FLinearColor(1.f, 1.f, 1.f) : FLinearColor(1.1f, 1.05f, 0.9f), (Cv < 0.7f) ? FName("Fabric") : FName("FabricSand"), NAME_None, CSmall, false, AWall, GNone, Idx, Link);
					}
				}
			}
			else if (Ks.Kind == TEXT("door") && Ks.Tag == TEXT("shop") && bGlass)
			{
				const bool bTall = H < 650.f;
				if (bDetail && H01(Hk, 14) < 0.40f) Put(FName("door_plank_b"), F.P(K.U, 0.f, Fl), Psi, FVector(1.f, 0.8f, 1.f), White, FName("Stone"), Shut, CMid, false, AWall, GOpen, Idx, Link);
				else Put(FName("door_panel"), F.P(K.U, 0.f, Fl), Psi, FVector(1.f, 0.7f, 1.f), White, FName("Stone"), Shut, CMid, false, AWall, GOpen, Idx, Link);
				if (bDetail) Put(FName("doorstep_120"), F.P(K.U, 0.f, Fl), Psi, FVector(1.f, 0.5f, 0.8f), FLinearColor(0.9f, 0.88f, 0.84f), NAME_None, NAME_None, CSmall, false, AWall, GNone, Idx, -1);
				(void)bTall; (void)bAwn;   // wall lanterns come from OPLanterns (with baked light)
			}
			else if (Ks.Kind == TEXT("balcony") && bGlass && H >= 760.f)
			{
				const float Zb = Fl + 336.f;
				Put(FName("balcony_a"), F.P(K.U, 0.f, Zb), Psi, FVector(1.f), White, NAME_None, NAME_None, CMid, false, AWall, GOpen, Idx, Link);
				Put(FName("window_b"), F.P(K.U, 4.f, Zb + 4.f), Psi, FVector(1.f, 0.6f, 1.f), White, NAME_None, NAME_None, CMid, false, AWall, GOpen, Idx, Link);
			}
			else if (Ks.Kind == TEXT("awning") && !bLow && H >= 650.f && !bHasBalc)
			{
				float DoorU = 1e9f;
				for (const FKid& D : AllKids) { const FOPMapSlot& Dk = (*C.Slots)[D.I]; if (Dk.Kind == TEXT("door") && Dk.Tag == FName(TEXT("shop")) && D.U > U0 + 140.f && D.U < U1 - 140.f && FMath::Abs(D.U - K.U) < FMath::Abs(DoorU - K.U)) DoorU = D.U; }
				if (DoorU > 1e8f) continue;   // the modelled awning only above a shop door
				Put(FName("awning_a"), F.P(DoorU, 0.f, Fl + 326.f), Psi, FVector(1.f), White, AwningOf(AreaId), NAME_None, CMid, false, AWall, GOpen, Idx, Link);
			}
		}
		(void)WinN;
	}

	void DressWallSlot(FCtx& C, int32 Idx)
	{
		AOPMap* M = C.Map; const FOPMapSlot& S = (*C.Slots)[Idx];
		const FFace F = MakeFace(S);
		const float L = S.Len * 100.f;
		const bool bFlip = FMath::IsNearlyEqual(S.Yaw, -90.f, 1.f) || FMath::IsNearlyEqual(S.Yaw, 0.f, 1.f);
		const int32 NC = FMath::RoundToInt(S.Len);
		if (NC < 1) return;
		TArray<float> Tops; TArray<int32> Depths;
		const int32 Dx = FMath::RoundToInt(F.N.X), Dy = FMath::RoundToInt(F.N.Y);
		for (int32 c = 0; c < NC; ++c)
		{
			const float U = -L * 0.5f + (c + 0.5f) * 100.f;
			const FVector P = F.P(U, -50.f, 0.f);
			int32 X, Y; if (!M->WorldToCell(P, X, Y)) return;
			if (C.CutCells.Contains(Y * AOPMap::GW + X)) return;
			const float T = WallTopAt(M, X, Y); if (T < 0.f) return;
			Tops.Add(T);
			int32 D = 0; while (D < 8 && M->GetCell(X - Dx * D, Y - Dy * D) == '#') ++D;
			Depths.Add(D);
		}
		// slot ends -> left / right of the face frame
		auto ParseEnd = [&](int32 E) -> FEnd
		{
			FEnd R; const FString Ty = Inf(S.Info, E == 0 ? TEXT("c0") : TEXT("c1")); const FString Nb = Inf(S.Info, E == 0 ? TEXT("n0") : TEXT("n1"));
			R.Type = Ty == TEXT("outer") ? 1 : (Ty == TEXT("inner") ? 2 : 0); R.N = Nb.IsEmpty() ? -1 : FCString::Atoi(*Nb);
			if (R.N >= C.Slots->Num()) R.N = -1;
			return R;
		};
		FEnd Ends[2] = { ParseEnd(bFlip ? 1 : 0), ParseEnd(bFlip ? 0 : 1) };   // [0] at u = -L/2, [1] at u = +L/2
		// chamfer next to this run?
		for (int32 e = 0; e < 2; ++e)
		{
			const float U = (e == 0 ? -L * 0.5f - 50.f : L * 0.5f + 50.f);
			int32 X, Y; if (M->WorldToCell(F.P(U, -50.f, 0.f), X, Y) && C.CutCells.Contains(Y * AOPMap::GW + X)) { Ends[e].Type = 3; Ends[e].N = -1; }
			if (Ends[e].Type == 0 || Ends[e].Type == 1)
			{
				int32 X2, Y2; if (M->WorldToCell(F.P(U, -50.f, 0.f), X2, Y2)) Ends[e].NTop = WallTopAt(M, X2, Y2);
			}
		}
		int32 C0 = 0, Unit = 0;
		while (C0 < NC)
		{
			int32 C1 = C0; int32 Dm = Depths[C0];
			while (C1 + 1 < NC && FMath::Abs(Tops[C1 + 1] - Tops[C0]) < 1.f) { ++C1; Dm = FMath::Min(Dm, Depths[C1]); }
			FEnd EL = (C0 == 0) ? Ends[0] : FEnd(), ER = (C1 == NC - 1) ? Ends[1] : FEnd();
			if (C0 > 0) EL.NTop = Tops[C0 - 1];
			if (C1 < NC - 1) ER.NTop = Tops[C1 + 1];
			if (C0 > 0) EL.N = Idx;
			if (C1 < NC - 1) ER.N = Idx;
			DressUnit(C, Idx, F, L, bFlip, -L * 0.5f + C0 * 100.f, -L * 0.5f + (C1 + 1) * 100.f, S.Loc.Z, Tops[C0], Dm, EL, ER, Unit++);
			C0 = C1 + 1;
		}
	}

	// ------------------------------------------------------------------------------------------------ chamfers
	void DressCut(FCtx& C, const FOPMapSlot& S, int32 Idx)
	{
		const FString O = Inf(S.Info, TEXT("orient"));
		const float Sx = (O == TEXT("a") || O == TEXT("c")) ? 1.f : -1.f, Sy = (O == TEXT("a") || O == TEXT("b")) ? 1.f : -1.f;
		const FVector2D Nv = FVector2D(Sx, Sy).GetSafeNormal();
		const float Psi = FMath::RadiansToDegrees(FMath::Atan2(-Nv.X, Nv.Y));
		const float Top = S.Loc.Z + FMath::Max(S.Height, 4.f) * 100.f, Base = S.Loc.Z;
		const int32 Grp = GroupOf(S.Area.ToString());
		const FCol Cl = HouseColour(Grp, (int32)(H01(Idx, 3) * 4.f));
		const FVector C0(S.Loc.X, S.Loc.Y, 0.f);
		const FVector N3(Nv.X, Nv.Y, 0.f);
		Box(C0 + N3 * 0.f + FVector(0, 0, Base - 20.f + (Top - 1.f - Base + 20.f) * 0.5f), Psi, FVector(141.4f, 6.f, Top - 1.f - (Base - 20.f)), FName(Cl.Slot), FLinearColor(Cl.R, Cl.G, Cl.B), CCore, true);
		Put(FName("plinth_a"), C0 + FVector(0, 0, Base), Psi, FVector(1.414f, 1.f, 1.f), FLinearColor::White, NAME_None, NAME_None, CCore, false, AWall, GBand, -1);
		Put(NCube, C0 + N3 * 9.f + FVector(0, 0, Base + 0.7f), Psi, FVector(1.50f, 0.14f, 0.014f), Grp == 2 ? FLinearColor(1.5f, 1.55f, 1.6f) : FLinearColor(1.6f, 1.5f, 1.4f), FName("StoneDark"), NAME_None, CSmall, false, AFlat, GNone, -1);
		Put(FName("cornice_a"), C0 + FVector(0, 0, Top - 36.f), Psi, FVector(1.414f, 1.f, 1.f), FLinearColor::White, NAME_None, NAME_None, CCore, false, AWall, GBand, -1);
		Box(C0 - N3 * 30.f + FVector(0, 0, Top + 5.f), Psi, FVector(150.f, 80.f, 12.f), FName("Clay"), FLinearColor::White, CCore, false);
		(void)C;
	}

	// ------------------------------------------------------------------------------------------------ arches over chokes and lanes
	void DressArch(FCtx& C, const FOPMapSlot& S, int32 Idx)
	{
		const int32 Span = FCString::Atoi(*Inf(S.Info, TEXT("span")));
		FName P = Span == 3 ? FName("arch_300") : Span == 4 ? FName("arch_400") : Span == 5 ? FName("arch_500") : Span == 6 ? FName("arch_600") : NAME_None;
		if (P.IsNone()) return;
		AOPMap* M = C.Map; const float Half = Span * 50.f + 50.f;
		auto Wall = [&](const FVector& Q) { int32 X, Y; return M->WorldToCell(Q, X, Y) && M->GetCell(X, Y) == '#'; };
		TArray<FVector>& Placed = GArches;
		for (const FVector& Pq : Placed) if (FVector::DistSquared2D(Pq, S.Loc) < 600.f * 600.f) return;   // one arch per opening
		Placed.Add(S.Loc);
		FVector L = S.Loc;
		const bool bAlongY = Wall(L + FVector(0, -Half, 0)) && Wall(L + FVector(0, Half, 0));
		const bool bAlongX = Wall(L + FVector(-Half, 0, 0)) && Wall(L + FVector(Half, 0, 0));
		float Psi;
		if (bAlongY && !bAlongX) Psi = 90.f; else if (bAlongX && !bAlongY) Psi = 0.f; else Psi = (S.Yaw == 0.f) ? 90.f : 0.f;
		// the arch fills its real opening: the slot stands on a cell centre, half a metre off the middle of an even opening, and one pier then stood in the lane
		{
			const FVector Ax = Psi == 90.f ? FVector(0, 1, 0) : FVector(1, 0, 0);
			const FVector Cc = AOPMap::GetCellCenter(FMath::FloorToInt(L.X / 100.f) + AOPMap::GW / 2, FMath::FloorToInt(L.Y / 100.f) + AOPMap::GH / 2);
			auto Solid = [&](const FVector& Q) { int32 X, Y; if (!M->WorldToCell(Q, X, Y)) return true; const char Ch = M->GetCell(X, Y); return Ch == '#' || Ch == 'w'; };
			int32 A = 0, B = 0; while (A > -8 && !Solid(Cc + Ax * ((A - 1) * 100.f))) --A; while (B < 8 && !Solid(Cc + Ax * ((B + 1) * 100.f))) ++B;
			const int32 Real = B - A + 1;
			// a pier needs a real wall: beside a thin breakable gate the arch steps along the passage, or its plaster hangs in the air over the gate
			{
				const FVector Al(Ax.Y, Ax.X, 0.f);
				auto Cell = [&](const FVector& Q) { int32 X, Y; return M->WorldToCell(Q, X, Y) ? M->GetCell(X, Y) : '#'; };
				auto Good = [&](float D)
				{
					for (int32 i = A; i <= B; ++i) if (Solid(Cc + Al * D + Ax * (i * 100.f))) return false;
					return Cell(Cc + Al * D + Ax * ((A - 1) * 100.f)) == '#' && Cell(Cc + Al * D + Ax * ((B + 1) * 100.f)) == '#';
				};
				if (!Solid(Cc) && !Good(0.f))
				{
					float Best = 0.f; for (const float D : { 100.f, -100.f, 200.f, -200.f, 300.f, -300.f }) if (Good(D)) { Best = D; break; }
					UE_LOG(LogTemp, Display, TEXT("OPWALLFIX arch at %.0f,%.0f stood on a gate: moved %.0f cm along the passage"), L.X, L.Y, Best);
					L += Al * Best;
				}
			}
			P = Real == 3 ? FName("arch_300") : Real == 4 ? FName("arch_400") : Real == 5 ? FName("arch_500") : Real == 6 ? FName("arch_600") : NAME_None;
			if (Solid(Cc) || P.IsNone()) { UE_LOG(LogTemp, Display, TEXT("OPWALLFIX arch at %.0f,%.0f left out: opening %d m"), L.X, L.Y, Real); return; }   // no wall for one of its piers
			const FVector Mid = Cc + Ax * ((A + B) * 50.f); const float Off = FVector::DotProduct(Mid - L, Ax);
			if (FMath::Abs(Off) > 1.f || Real != Span) UE_LOG(LogTemp, Display, TEXT("OPWALLFIX arch at %.0f,%.0f moved %.0f cm, span %d -> %d"), L.X, L.Y, Off, Span, Real);
			L += Ax * Off;
		}
		const float RealHalf = P == FName("arch_300") ? 150.f : P == FName("arch_400") ? 200.f : P == FName("arch_500") ? 250.f : 300.f;
		int32 X, Y; int32 AreaId = 0; if (M->WorldToCell(L, X, Y)) AreaId = M->AreaId(X, Y);
		const int32 Grp = GroupOf(S.Area.ToString()); const FCol Cl = HouseColour(Grp, (int32)(H01(Idx, 11) * 4.f));
		const bool bStone = Palette() != 0;   // the plaster tint would turn the stone violet
		{ const float Hx = RealHalf + 45.f, Hy = 55.f; const bool bTurn = Psi == 90.f; GArchBoxes.Add(FBox2D(FVector2D(L.X - (bTurn ? Hy : Hx), L.Y - (bTurn ? Hx : Hy)), FVector2D(L.X + (bTurn ? Hy : Hx), L.Y + (bTurn ? Hx : Hy)))); }
		// a little thinner than the wall (1 m): the springing ledge ended as a loose slab between the corner stones
		Put(P, FVector(L.X, L.Y, L.Z), Psi, FVector(1.f, 0.92f, 1.f), bStone ? FLinearColor(0.96f, 0.95f, 0.94f) : FLinearColor(Cl.R, Cl.G, Cl.B), NAME_None, bStone ? FName(TEXT("Stone")) : FName(Cl.Slot), CCore, true, AFree, GNone, -1);
		(void)AreaId;
	}

	// ------------------------------------------------------------------------------------------------ props: the visible shape fills the grid cells of the cover (same volume as the collision)
	void DressProp(FCtx& C, const FOPMapSlot& S, int32 Idx)
	{
		AOPMap* M = C.Map;
		const FString Sz = Inf(S.Info, TEXT("size")); int32 W = 1, Hh = 1;
		{ FString A, B; if (Sz.Split(TEXT("x"), &A, &B)) { W = FMath::Max(1, FCString::Atoi(*A)); Hh = FMath::Max(1, FCString::Atoi(*B)); } }
		const FVector Ctr = S.Loc;
		const FLinearColor White = FLinearColor::White;
		const FString Tag = S.Tag.ToString();
		// cover height of the footprint from the grid (c 1 m, C 2 m, F 1.2 m)
		int32 CX0, CY0; if (!M->WorldToCell(Ctr + FVector(-(W - 1) * 50.f, -(Hh - 1) * 50.f, 0.f), CX0, CY0)) return;
		const char Ch = M->GetCell(CX0, CY0);
		const float Hc = Ch == 'C' ? 200.f : (Ch == 'F' ? 120.f : (Ch == 'c' ? 100.f : 0.f));
		if (Hc <= 0.f) return;
		const float Fz = Ctr.Z;
		auto Cell = [&](int32 i, int32 j) { return FVector(Ctr.X + (i + 0.5f - W * 0.5f) * 100.f, Ctr.Y + (j + 0.5f - Hh * 0.5f) * 100.f, Fz); };
		static const TCHAR* const Wd[3] = { TEXT("WoodDark"), TEXT("Wood"), TEXT("WoodDark") };   // not WoodH: its boards run diagonally on the X faces
		// own cover models (OPCover.cpp): the visible shape fills the cell(s) like the collision; returns true when nothing else has to be drawn
		auto CoverPiece = [&](int32 i, int32 j, int32 k, int32 Levels) -> bool
		{
			int32 X, Y; if (!M->WorldToCell(Cell(i, j), X, Y)) return false;
			const OPCover::FChoice Ch = OPCover::Choose(M, X, Y, k, Tag);
			if (Ch.Kind == OPCover::EKind::Crate && Levels > 1 && FParse::Param(FCommandLine::Get(), TEXT("OPDressCheck"))) UE_LOG(LogTemp, Display, TEXT("OPSTACK cell %d,%d level %d crate"), X, Y, k);
			if (Ch.Kind == OPCover::EKind::Crate) return false;
			if (Ch.Kind == OPCover::EKind::Covered) return true;
			if (!FOPKit::Find(Ch.Piece)) return false;
			if (Levels > 1 && Ch.Kind != OPCover::EKind::Covered && FParse::Param(FCommandLine::Get(), TEXT("OPDressCheck")))
			{
				FVector Mn, Mx; if (PieceBounds(Ch.Piece, Mn, Mx)) UE_LOG(LogTemp, Display, TEXT("OPSTACK cell %d,%d level %d %s width %.1f x %.1f"), X, Y, k, *Ch.Piece.ToString(), Mx.X - Mn.X, Mx.Y - Mn.Y);
			}
			const float T = 0.94f + 0.12f * H01((uint32)(X * 131 + Y), k, 9);
			Put(Ch.Piece, Cell(i, j) + Ch.Offset + FVector(0, 0, k * 100.f), Ch.Yaw, FVector(1.f), FLinearColor(T, T, T), NAME_None, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
			return true;
		};
		// stone base with an open wooden box on top, soil a little below the rim; as high as the cover
		auto Planter = [&](const FVector& Cc, float H)
		{
			Box(Cc + FVector(0, 0, 5.f), 0.f, FVector(110.f, 110.f, 10.f), FName("StoneDark"), FLinearColor(0.9f, 0.88f, 0.84f), CCore, false, AGround);   // a wider foot course: without it the block seemed to float on the setts
			Box(Cc + FVector(0, 0, (H - 52.f) * 0.5f), 0.f, FVector(100.f, 100.f, H - 52.f), FName("Stone"), FLinearColor(0.62f, 0.58f, 0.52f), CCore, true, AGround);
			Box(Cc + FVector(0, 0, H - 51.f), 0.f, FVector(104.f, 104.f, 6.f), FName("Trim"), FLinearColor(0.75f, 0.72f, 0.66f), CCore, true);
			Put(FName("cv_planter"), Cc + FVector(0, 0, H - 48.f), 0.f, FVector(1.f), White, NAME_None, NAME_None, CCore, true, AFree, GNone, -1);
		};
		auto TreeAt = [&](int32 i, int32 j) { int32 X, Y; return M->WorldToCell(Cell(i, j), X, Y) && OPCover::HasTree(M, X, Y); };   // the tree itself: OPDressNature.cpp
		if (Tag == TEXT("crate") || Tag == TEXT("crate2") || Tag == TEXT("cart") || Tag == TEXT("barrels"))
		{
			for (int32 j = 0; j < Hh; ++j) for (int32 i = 0; i < W; ++i)
			{
				if (TreeAt(i, j)) { Planter(Cell(i, j), Hc); continue; }
				const uint32 Hs = (uint32)(Idx * 13 + i * 5 + j * 7);
				for (int32 k = 0; k < FMath::RoundToInt(Hc / 100.f); ++k)
				{
					if (CoverPiece(i, j, k, FMath::RoundToInt(Hc / 100.f))) continue;
					const float R = H01(Hs, k, 1);
					static const TCHAR* const Cr[6] = { TEXT("Wood"), TEXT("WoodDark"), TEXT("PaintTeal"), TEXT("Wood"), TEXT("PaintBlue"), TEXT("WoodDark") };
					const uint32 Mix = (uint32)(Idx * 5 + i * 3 + j + k * 2);
					FName S0 = Tag == TEXT("cart") ? FName("WoodDark") : FName(Cr[(Mix + (uint32)(R * 2.f)) % 6]);
					const FLinearColor Tn(1.08f + 0.2f * H01(Hs, k, 2), 1.08f + 0.2f * H01(Hs, k, 3), 1.10f + 0.16f * H01(Hs, k, 4));
					// no extra core box: the crate models are solid themselves (88 cm core); a 94 cm box covered their boards
					const float Rv = OPDressDetail::Enabled() ? H01(Hs, k, 31) : 1.f;
						if (Rv < 0.16f) Put(FName("crate_e"), Cell(i, j) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Hs, k, 5) * 4.f), FVector(1.f), Tn, S0, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
						else if (R < 0.6f) Put(FName("crate_d"), Cell(i, j) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Hs, k, 5) * 4.f), FVector(1.f), Tn, S0, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
					else Put(FName("crate_a"), Cell(i, j) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Hs, k, 5) * 4.f), FVector(1.f), Tn, S0, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
				}
			}
		}
		else if (Tag == TEXT("barrel"))
		{
			for (int32 j = 0; j < Hh; ++j) for (int32 i = 0; i < W; ++i)
			{
				const FVector Cc = Cell(i, j);
				if (TreeAt(i, j)) { Planter(Cc, Hc); continue; }
				Put(FName("cv_pallet"), Cc, 0.f, FVector(1.f), White, NAME_None, NAME_None, CCore, true, AGround, GNone, -1);
				for (int32 a = 0; a < 2; ++a) for (int32 b = 0; b < 2; ++b)
					Put(FName("barrel_a"), Cc + FVector((a - 0.5f) * 50.f, (b - 0.5f) * 50.f, 43.f), 90.f * (int32)(H01(Idx, i + a, j + b) * 4.f), FVector(0.68f, 0.68f, 0.6f), White, NAME_None, NAME_None, CCore, true, AFree, GNone, -1);
				Box(Cc + FVector(0, 0, 64.f), 0.f, FVector(40.f, 40.f, 42.f), FName("WoodDark"), White, CCore, false);   // hidden core inside the barrels: the gap in the middle never sees through
			}
		}
		else if (Tag == TEXT("stall"))
		{
			Put(FName("stall_market"), Ctr, S.Yaw == 90.f ? 90.f : (H01(Idx, 1) < 0.5f ? 0.f : 180.f), FVector(0.5f, 0.9f, 1.f), White, NAME_None, NAME_None, CCore, true, AGround, GNone, -1);
			// the kit stall is 111 deep with 100 of counter: fills the cell
		}
		else if (Tag == TEXT("planter"))
		{
			for (int32 j = 0; j < Hh; ++j) for (int32 i = 0; i < W; ++i)
			{
				const FVector Cc = Cell(i, j);
				Planter(Cc, 100.f);
				if (TreeAt(i, j)) continue;
				Put(FName("cv_plant"), Cc + FVector(0, 0, 86.f), 90.f * (int32)(H01((uint32)(Idx * 7 + i), j, 3) * 4.f), FVector(0.93f, 0.93f, 1.f), White, NAME_None, NAME_None, CMid, true, AFree, GNone, -1);
			}
		}
		else if (Tag == TEXT("tent"))
		{
			for (int32 j2 = 0; j2 < Hh; ++j2) for (int32 i2 = 0; i2 < W; ++i2)
				for (int32 k = 0; k < FMath::RoundToInt(Hc / 100.f); ++k)
					if (!CoverPiece(i2, j2, k, FMath::RoundToInt(Hc / 100.f)))
					Put(FName("crate_d"), Cell(i2, j2) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Idx, i2 + k, j2) * 4.f), FVector(1.f), White, FName(Wd[(i2 + j2 + k) % 3]), NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
			Box(Ctr + FVector(0, 0, Hc + 3.f), 0.f, FVector(W * 100.f - 6.f, Hh * 100.f - 6.f, 6.f), FName("Fabric"), White, CCore, false);
		}
		else if (Tag == TEXT("well"))
		{
			Box(Ctr + FVector(0, 0, (Hc - 8.f) * 0.5f), 0.f, FVector(W * 100.f, Hh * 100.f, Hc - 8.f), FName("Paving"), FLinearColor(0.5f, 0.5f, 0.52f), CCore, true, AGround);
			Box(Ctr + FVector(0, 0, Hc - 4.f), 0.f, FVector(W * 100.f + 4.f, Hh * 100.f + 4.f, 8.f), FName("Trim"), White, CCore, true);
			Put(NCyl, Ctr + FVector(0, 0, Hc + 0.6f), 0.f, FVector(1.3f, 1.3f, 0.012f), White, FName("Water"), NAME_None, CCore, false, AFree, GNone, -1);
			for (int32 s = -1; s <= 1; s += 2) Box(Ctr + FVector(s * (W * 50.f - 4.f), 0, Hc + 110.f), 0.f, FVector(10.f, 10.f, 220.f), FName("WoodDark"), White, CMid, true);
			Box(Ctr + FVector(0, 0, Hc + 228.f), 0.f, FVector(W * 100.f + 8.f, 12.f, 12.f), FName("WoodDark"), White, CMid, true);
			for (int32 s = -1; s <= 1; s += 2) BoxQ(Ctr + FVector(0, s * 40.f, Hc + 262.f), FQuat(FRotator(0.f, 0.f, s * 28.f)), FVector(W * 100.f + 30.f, 90.f, 6.f), FName("Terracotta"), White, CMid, true);
		}
		else
		{
			for (int32 j = 0; j < Hh; ++j) for (int32 i = 0; i < W; ++i)
				Box(Cell(i, j) + FVector(0, 0, Hc * 0.5f), 0.f, FVector(100.f, 100.f, Hc), FName("Wood"), White, CCore, true, AGround);
		}
	}

	// ------------------------------------------------------------------------------------------------ floors
	void DressFloors(FCtx& C, USceneComponent* Root)
	{
		(void)Root;
		AOPMap* M = C.Map; constexpr int32 GW = AOPMap::GW, GH = AOPMap::GH;
		auto Key = [&](int32 X, int32 Y) -> int64
		{
			const char Ch = M->GetCell(X, Y);
			// A chamfered corner is a wall cell with only its back half built: pave it like the floor in front of it,
			// otherwise the open triangle reads as a black hole at the foot of the house.
			if (Ch == '#' && C.CutCells.Contains(Y * GW + X))
				for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					const int32 Nx = X + D.X, Ny = Y + D.Y;
					if (M->GetCell(Nx, Ny) != '#' && !M->IsRampCell(Nx, Ny))
						return ((int64)(M->FloorZ(Nx, Ny) + 1000.f) << 8) | (int64)M->AreaId(Nx, Ny);
				}
			if (Ch == '#' || M->IsRampCell(X, Y)) return -1;
			return ((int64)(M->FloorZ(X, Y) + 1000.f) << 8) | (int64)M->AreaId(X, Y);
		};
		TArray<uint8> Used; Used.Init(0, GW * GH);
		for (int32 y = 0; y < GH; ++y) for (int32 x = 0; x < GW; ++x)
		{
			const int64 K = Key(x, y); if (K < 0 || Used[y * GW + x]) continue;
			int32 W = 1; while (x + W < GW && !Used[y * GW + x + W] && Key(x + W, y) == K) ++W;
			int32 Hh = 1;
			for (; y + Hh < GH; ++Hh) { bool bRow = true; for (int32 i = 0; i < W; ++i) if (Used[(y + Hh) * GW + x + i] || Key(x + i, y + Hh) != K) { bRow = false; break; } if (!bRow) break; }
			for (int32 j = 0; j < Hh; ++j) for (int32 i = 0; i < W; ++i) Used[(y + j) * GW + x + i] = 1;
			const int32 Ar = (int32)(K & 0xFF); const FString Ak = AOPMap::AreaKeyById(Ar).ToString();
			const int32 Grp = GroupOf(Ak); const int32 St = FloorStyle(Ak);
			const FVector A = M->CellCenter(x, y), B = M->CellCenter(x + W - 1, y + Hh - 1);
			const float Z = (float)((K >> 8) - 1000);   // from the key: the first cell may be a chamfer
			static const TCHAR* const Slots[5] = { TEXT("Paving"), TEXT("Paving"), TEXT("Paving"), TEXT("WallPlank"), TEXT("Paving") };   // WallPlank: narrow boards with sharp joints (WoodH was a blur on a floor)
			FLinearColor Tn(1.f, 1.f, 1.f);
			if (St == 0) Tn = Grp == 2 ? FLinearColor(0.88f, 0.94f, 1.02f) : (Grp == 1 ? FLinearColor(0.96f, 0.96f, 0.96f) : FLinearColor(1.f, 0.98f, 0.98f));   // cobbles in lanes
			else if (St == 1) Tn = Grp == 2 ? FLinearColor(1.14f, 1.16f, 1.20f) : FLinearColor(1.22f, 1.18f, 1.18f);   // a little lighter on squares
			else if (St == 4) Tn = FLinearColor(0.70f, 0.70f, 0.72f);
			else if (St == 2) Tn = FLinearColor(1.30f, 0.82f, 0.62f);   // clay tiles of the gardens
			else if (St == 3) Tn = FLinearColor(0.9f, 0.85f, 0.8f);
			Box(FVector((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, Z + 0.3f), 0.f, FVector(W * 100.f, Hh * 100.f, 0.6f), FName(Slots[St]), Tn, CCore, false);
		}
		// ramps: thin stone skin on the sloped blocks, step edges every 40 cm, kerbs
		for (const FOPMapBlock& Bk : M->GetBlocks())
		{
			if (Bk.Kind != 1) continue;
			const FVector Up = Bk.Rot.RotateVector(FVector::UpVector), Ax = Bk.Rot.RotateVector(FVector::XAxisVector);
			const FVector Top = Bk.Center + Up * 50.f;
			PutQ(NCube, Top + Up * 0.3f, Bk.Rot, FVector(Bk.Size.X, Bk.Size.Y, 0.6f) / 100.f, FLinearColor(0.55f, 0.52f, 0.47f), FName("Stone"), NAME_None, CCore, false, AFlat, GNone, -1);
			const int32 NE = FMath::FloorToInt(Bk.Size.X / 40.f);
			for (int32 i = 0; i < NE; ++i)
				PutQ(NCube, Top + Ax * (-Bk.Size.X * 0.5f + 20.f + i * 40.f) + Up * 0.9f, Bk.Rot, FVector(3.f, Bk.Size.Y, 0.5f) / 100.f, FLinearColor(0.8f, 0.78f, 0.74f), FName("StoneDark"), NAME_None, CSmall, false, AFlat, GNone, -1);
		}
	}

	// ------------------------------------------------------------------------------------------------ skirting strips, site marks, breakable thresholds, drains
	void Letter(TCHAR Ch, const FVector& Ctr, const FVector& U, const FVector& V, const FVector& N, float Sc, float Stroke, float Ht, float Off, FName Slot, uint8 Cls)
	{
		TArray<FVector4> Sg;
		auto A = [&](float a, float b, float c, float d) { Sg.Add(FVector4(a, b, c, d)); };
		if (Ch == TEXT('A')) { A(-80, -150, 0, 150); A(80, -150, 0, 150); A(-45, -40, 45, -40); }
		else if (Ch == TEXT('B')) { A(-70, -150, -70, 150); A(-70, 150, 30, 150); A(-70, 0, 35, 0); A(-70, -150, 35, -150); A(55, 130, 55, 20); A(60, -20, 60, -130); }
		else if (Ch == TEXT('>')) { A(-80, 0, 80, 0); A(80, 0, 20, 60); A(80, 0, 20, -60); }
		for (const FVector4& S : Sg)
		{
			const FVector a = Ctr + U * S.X * Sc + V * S.Y * Sc, b = Ctr + U * S.Z * Sc + V * S.W * Sc; const FVector D = b - a; const float Ln = D.Size(); if (Ln < 0.5f) continue;
			const FQuat R = FRotationMatrix::MakeFromXZ(D / Ln, N).ToQuat();
			PutQ(NCube, (a + b) * 0.5f + N * (Off + Ht * 0.5f), R, FVector(Ln + Stroke, Stroke, Ht) / 100.f, FLinearColor::White, Slot, NAME_None, Cls, false, Ht < 3.f ? AFlat : AFree, GNone, -1);
		}
		// the two legs of an A cross at the top and leave a ragged end: a short bar squares it off
		if (Ch == TEXT('A')) PutQ(NCube, Ctr + V * (150.f * Sc + Stroke * 0.36f) + N * (Off + Ht * 0.5f), FRotationMatrix::MakeFromXZ(U, N).ToQuat(), FVector(Stroke * 1.25f, Stroke * 0.52f, Ht) / 100.f, FLinearColor::White, Slot, NAME_None, Cls, false, Ht < 3.f ? AFlat : AFree, GNone, -1);
	}

	void DressFlat(FCtx& C)
	{
		AOPMap* M = C.Map; const TArray<FOPMapSlot>& S = *C.Slots;
		// skirting strip (a kerb in the paving's own brightness: the dark one read as a gap under the wall) along every house wall
		for (int32 i = 0; i < S.Num(); ++i)
		{
			if (S[i].Kind != TEXT("wall") || S[i].Len < 1.f) continue;
			const FFace F = MakeFace(S[i]);
			const int32 Grp = GroupOf(S[i].Area.ToString());
			// a chamfered corner has its strip along the chamfer (DressCut), not round the corner that was cut off
			{
				bool bCut = false;
				for (float U = -S[i].Len * 50.f + 50.f; U < S[i].Len * 50.f; U += 100.f) { int32 X, Y; if (M->WorldToCell(F.P(U, -50.f, 0.f), X, Y) && C.CutCells.Contains(Y * AOPMap::GW + X)) bCut = true; }
				if (bCut) continue;
			}
			{ int32 X, Y; if (M->WorldToCell(F.P(0.f, 50.f, 0.f), X, Y) && M->IsRampCell(X, Y)) continue; }   // the ramp has its own foot stones
			// corners: outside one strip goes on round the corner, inside one stops at the other (both used to end in a notch or lie crossed)
			float Ka = -S[i].Len * 50.f, Kb = S[i].Len * 50.f;
			const bool bFlip = FMath::IsNearlyEqual(S[i].Yaw, -90.f, 1.f) || FMath::IsNearlyEqual(S[i].Yaw, 270.f, 1.f) || FMath::IsNearlyZero(S[i].Yaw, 1.f);
			for (int32 e = 0; e < 2; ++e)
			{
				const bool b1 = (e == 1) != bFlip; const FString Ty = Inf(S[i].Info, b1 ? TEXT("c1") : TEXT("c0")), Nb = Inf(S[i].Info, b1 ? TEXT("n1") : TEXT("n0"));
				const int32 Ni = Nb.IsEmpty() ? -1 : FCString::Atoi(*Nb); const bool bOwn = Ni < 0 || i < Ni;
				const float By = Ty == TEXT("outer") ? (bOwn ? 16.f : 0.f) : (Ty == TEXT("inner") ? (bOwn ? 0.f : -16.f) : 0.f);
				if (e == 0) Ka -= By; else Kb += By;
			}
			if (Kb - Ka < 4.f) continue;
			Put(NCube, F.P((Ka + Kb) * 0.5f, 9.f, S[i].Loc.Z + 0.8f), F.Psi, FVector((Kb - Ka) / 100.f, 0.14f, 0.016f), Grp == 2 ? FLinearColor(1.5f, 1.55f, 1.6f) : FLinearColor(1.6f, 1.5f, 1.4f), FName("StoneDark"), NAME_None, CSmall, false, AGround, GNone, -1);
		}
		// bomb sites: rings + big letter in the accent colour (radius limited to the flat part of the floor)
		for (int32 Site = 0; Site < 2; ++Site)
		{
			FVector SC = M->GetBombsiteCenter(Site);
			// the largest flat disc near the centre: kerbs, steps and boxes never cut the letter
			float Rm = 0.f, Best = -1e9f; const FVector Mid = SC;
			auto Flat = [&](const FVector& C, float Z, float R)
			{
				for (float Rr = 0.f; Rr < R + 0.45f; Rr += 0.5f) for (int32 a = 0; a < 24; ++a)
				{
					int32 X, Y; const float An = a * PI / 12.f, Rk = FMath::Min(Rr, R);
					if (!M->WorldToCell(C + FVector(FMath::Cos(An), FMath::Sin(An), 0.f) * Rk * 100.f, X, Y)) return false;
					const char Ch = M->GetCell(X, Y);
					if (Ch != (Site == 0 ? 'A' : 'B') || M->IsRampCell(X, Y) || FMath::Abs(M->FloorZ(X, Y) - Z) > 1.f) return false;
				}
				return true;
			};
			for (int32 dy = -14; dy <= 14; ++dy) for (int32 dx = -14; dx <= 14; ++dx)
			{
				FVector Cd = Mid + FVector(dx * 50.f, dy * 50.f, 0.f); int32 X, Y; if (!M->WorldToCell(Cd, X, Y)) continue;
				Cd.Z = M->FloorZ(X, Y); const float Off = 0.12f * FVector2D(dx * 0.5f, dy * 0.5f).Size();
				for (float R = 7.f; R >= 1.5f && R - Off > Best; R -= 0.5f) if (Flat(Cd, Cd.Z, R)) { Best = R - Off; Rm = R; SC = Cd; break; }
			}
			UE_LOG(LogTemp, Display, TEXT("OPDRESS site %d letter: radius %.1f m, %.1f m from the centre"), Site, Rm, FVector::Dist2D(SC, Mid) / 100.f);
			if (Rm < 1.5f) continue;
			const float Z = SC.Z;
			const float R2 = Rm;
			Put(NCyl, FVector(SC.X, SC.Y, Z + 1.0f), 0.f, FVector(2.f * R2, 2.f * R2, 0.02f), FLinearColor(1.f, 0.95f, 0.9f), FName("Terracotta"), NAME_None, CCore, false, AFree, GNone, -1);
			Put(NCyl, FVector(SC.X, SC.Y, Z + 1.3f), 0.f, FVector(2.f * R2 - 0.7f, 2.f * R2 - 0.7f, 0.02f), FLinearColor(1.05f, 1.02f, 0.98f), FName("Stone"), NAME_None, CCore, false, AFree, GNone, -1);
			Put(NCyl, FVector(SC.X, SC.Y, Z + 1.6f), 0.f, FVector(2.f * R2 * 0.72f, 2.f * R2 * 0.72f, 0.02f), FLinearColor(1.f, 0.95f, 0.9f), FName("Terracotta"), NAME_None, CCore, false, AFree, GNone, -1);
			Put(NCyl, FVector(SC.X, SC.Y, Z + 1.9f), 0.f, FVector(2.f * R2 * 0.72f - 0.5f, 2.f * R2 * 0.72f - 0.5f, 0.02f), FLinearColor(1.05f, 1.02f, 0.98f), FName("Stone"), NAME_None, CCore, false, AFree, GNone, -1);
			Letter(Site == 0 ? TEXT('A') : TEXT('B'), FVector(SC.X, SC.Y, Z), FVector::YAxisVector, FVector::XAxisVector, FVector::ZAxisVector, FMath::Min(2.2f, R2 * 0.3f), 50.f, 1.f, 2.9f, Site == 0 ? FName("PaintTeal") : FName("Terracotta"), CCore);
		}
		// breakable thresholds: a bright orange band on the floor under every w / k cell run (the same mark everywhere), and dark beams on the wall faces beside them
		for (int32 y = 0; y < AOPMap::GH; ++y) for (int32 x = 0; x < AOPMap::GW; ++x)
		{
			const char Ch = M->GetCell(x, y);
			if (Ch != 'w' && Ch != 'k') continue;
			const FVector P = M->CellCenter(x, y);
			const float Sz = Ch == 'k' ? 0.98f : 1.f;   // under a box: 1 cm inside its sides, or the two faces would fight
			Put(NCube, FVector(P.X, P.Y, P.Z + 1.4f), 0.f, FVector(Sz, Sz, 0.012f), FLinearColor(1.2f, 1.f, 0.9f), FName("Clay"), NAME_None, CCore, false, AFree, GNone, -1);
		}
		// stone step edges (nosing + riser skin) wherever two walkable floors differ in height (replaces the checker sides)
		{
			auto Walk = [&](int32 X, int32 Y) { const char Ch = M->GetCell(X, Y); return Ch != '#' && Ch != 'c' && Ch != 'C' && Ch != 'F' && Ch != 'w' && Ch != 'k' && !M->IsRampCell(X, Y); };
			const FName Se = Pick({ "step_edge_100" });
			static const int32 Dx[4] = { 1, 0, -1, 0 }, Dy[4] = { 0, 1, 0, -1 };
			for (int32 y = 1; y < AOPMap::GH - 1; ++y) for (int32 x = 1; x < AOPMap::GW - 1; ++x)
			{
				if (!Walk(x, y)) continue;
				const float Zh = M->FloorZ(x, y);
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 nx = x + Dx[d], ny = y + Dy[d];
					if (!Walk(nx, ny)) continue;
					const float Dz = Zh - M->FloorZ(nx, ny); if (Dz < 4.f || Dz > 260.f) continue;   // this cell is the high one
					const FVector C0 = M->CellCenter(x, y);
					const FVector Edge(C0.X + Dx[d] * 50.f, C0.Y + Dy[d] * 50.f, Zh);
					const float Th = FMath::Atan2(-(float)Dy[d], -(float)Dx[d]);   // direction into the high cell
					const float Psi = FMath::RadiansToDegrees(Th) - 90.f;
					if (!Se.IsNone()) Put(Se, Edge, Psi, FVector(1.f), FLinearColor(0.8f, 0.78f, 0.74f), NAME_None, NAME_None, CSmall, false, AFlat, GNone, -1);
					Box(FVector(Edge.X + Dx[d] * 1.5f, Edge.Y + Dy[d] * 1.5f, Zh - Dz * 0.5f), FMath::RadiansToDegrees(Th), FVector(3.f, 100.f, Dz), FName("Stone"), FLinearColor(0.62f, 0.58f, 0.52f), CMid, false, AFlat);
				}
				// corner stones: the kerbs cross at an outer corner and leave a notch at an inner one
				for (int32 d = 0; d < 4 && !Se.IsNone(); ++d)
				{
					const int32 e = (d + 1) & 3; const int32 Ax = x + Dx[d], Ay = y + Dy[d], Bx = x + Dx[e], By = y + Dy[e], Cx = Ax + Dx[e], Cy = Ay + Dy[e];
					const auto Low = [&](int32 X, int32 Y) { const float Dz = Walk(X, Y) ? Zh - M->FloorZ(X, Y) : 0.f; return Dz >= 4.f && Dz <= 260.f; };
					const auto Level = [&](int32 X, int32 Y) { return Walk(X, Y) && FMath::Abs(Zh - M->FloorZ(X, Y)) < 1.f; };
					if (!(Low(Ax, Ay) && Low(Bx, By)) && !(Low(Cx, Cy) && Level(Ax, Ay) && Level(Bx, By))) continue;
					const FVector C0 = M->CellCenter(x, y); const float Vx = Dx[d] + Dx[e], Vy = Dy[d] + Dy[e];
					Box(FVector(C0.X + Vx * 33.4f, C0.Y + Vy * 33.4f, Zh + 4.6f), 0.f, FVector(33.6f, 33.6f, 9.2f), FName("Stone"), FLinearColor(0.8f, 0.78f, 0.74f), CSmall, false, AFlat);
				}
			}
		}
		// floor medallions in the middle of the big open squares (cell with the largest clear radius)
		for (const TCHAR* An : { TEXT("rynek"), TEXT("plac"), TEXT("dziedziniec"), TEXT("studnia"), TEXT("targ") })
		{
			int32 BX = -1, BY = -1, BR = 0;
			for (int32 y = 3; y < AOPMap::GH - 3; ++y) for (int32 x = 3; x < AOPMap::GW - 3; ++x)
			{
				if (M->AreaKeyById(M->AreaId(x, y)) != An || M->GetCell(x, y) != '.') continue;
				const float Z0 = M->FloorZ(x, y); int32 R = 0;
				for (; R < 6; ++R)
				{
					bool bOk = true;
					for (int32 dy = -R; dy <= R && bOk; ++dy) for (int32 dx = -R; dx <= R && bOk; ++dx) { const char Ch = M->GetCell(x + dx, y + dy); if (Ch != '.' || M->IsRampCell(x + dx, y + dy) || FMath::Abs(M->FloorZ(x + dx, y + dy) - Z0) > 1.f) bOk = false; }
					if (!bOk) break;
				}
				if (R > BR) { BR = R; BX = x; BY = y; }
			}
			if (BR >= 2 && BX >= 0) { const FVector P = M->CellCenter(BX, BY); Put(FName("floor_medallion_400"), FVector(P.X, P.Y, P.Z + 1.f), 0.f, FVector(1.f), FLinearColor(0.8f, 0.78f, 0.74f), NAME_None, NAME_None, CMid, false, AFlat, GNone, -1); }
		}
	}

	// ------------------------------------------------------------------------------------------------ signs: A and B boards on rooftops at decision points
	struct FSignSpec { const TCHAR* Area; int32 Site; };
	const FSignSpec GSignSpecs[] = { { TEXT("pasaz_a"), 0 }, { TEXT("targ"), 0 }, { TEXT("a_long"), 0 }, { TEXT("dziedziniec"), 0 }, { TEXT("tunel_a"), 0 },
		{ TEXT("pasaz_b"), 1 }, { TEXT("sklad"), 1 }, { TEXT("szewska"), 1 }, { TEXT("arkady"), 1 }, { TEXT("kreta"), 1 }, { TEXT("plac"), 0 }, { TEXT("plac"), 1 }, { TEXT("rynek"), 1 }, { TEXT("zaulek"), 0 } };
	TArray<TPair<int32, int32>> GSigns;   // wall slot, site
	void PickSigns(FCtx& C)
	{
		const TArray<FOPMapSlot>& S = *C.Slots; GSigns.Reset(); TSet<int32> Done;
		for (const FSignSpec& Sp : GSignSpecs)
		{
			int32 Best = -1; float BestScore = -1e9f;
			for (int32 i = 0; i < S.Num(); ++i)
			{
				const FOPMapSlot& W = S[i];
				if (W.Kind != FName(TEXT("wall")) || W.Area != FName(Sp.Area) || W.Len < 4.f || W.Height < 6.f || Done.Contains(i) || InfHas(W.Info, TEXT("low"))) continue;
				const float Score = W.Len * 10.f + (FMath::IsNearlyEqual(W.Yaw, 180.f, 1.f) ? 60.f : 0.f);
				if (Score > BestScore) { BestScore = Score; Best = i; }
			}
			if (Best >= 0) { Done.Add(Best); GSigns.Add(TPair<int32, int32>(Best, Sp.Site)); }
		}
	}

	void PlaceSigns(FCtx& C)
	{
		AOPMap* M = C.Map; const TArray<FOPMapSlot>& S = *C.Slots;
		for (const TPair<int32, int32>& Sg : GSigns)
		{
			const int32 Best = Sg.Key; const FSignSpec Sp = { TEXT(""), Sg.Value };
			const FOPMapSlot& W = S[Best]; const FFace F = MakeFace(W);
			const FVector SC = M->GetBombsiteCenter(Sp.Site);
			const float Dir = FVector::DotProduct(SC - W.Loc, F.X) >= 0.f ? 1.f : -1.f;
			// enamel letter medallion on the wall at 3-5 m; the arrows belong to OPDressMarks
			// a bare letter tells the player "the site is here": it stays only on walls at the site, farther away the arrow signs show the way
			const float Away = FVector::Dist2D(W.Loc, SC); const bool bAt = Away <= 2200.f;
			UE_LOG(LogTemp, Display, TEXT("OPDRESS medallion %s in %s, %.0f m from the site: %s"), Sp.Site == 0 ? TEXT("A") : TEXT("B"), *W.Area.ToString(), Away / 100.f, bAt ? TEXT("kept") : TEXT("left out"));
			if (!bAt) continue;
			const float Fl = W.Loc.Z;
			const FName Med = Sp.Site == 0 ? FName("wall_letter_A_200") : FName("wall_letter_B_200");
			Put(Med, F.P(-Dir * 120.f, 0.f, Fl + 300.f), F.Psi, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CCore, false, AWall, GNone, -1);

		}
		(void)C;
	}

	// ------------------------------------------------------------------------------------------------ greenery hooks: placed by name, unknown names are skipped silently
	void DressHooks(FCtx& C)
	{
		const TArray<FOPMapSlot>& S = *C.Slots;
		for (int32 i = 0; i < S.Num(); ++i)
		{
			const FOPMapSlot& K = S[i];
			if (K.Kind == TEXT("rope"))
			{
				const int32 Span = FCString::Atoi(*Inf(K.Info, TEXT("span")));
				const FName Nm = (i & 1) ? (Span <= 3 ? FName("Laundry_3") : (Span <= 5 ? FName("Laundry_45") : FName("Laundry_6"))) : (Span <= 3 ? FName("Bunting_3") : (Span <= 5 ? FName("Bunting_45") : FName("Bunting_6")));
				// origin = left anchor, +Y to the right; the rope axis is Y for axis=x slots (they cross the lane along Y)
				Put(Nm, FVector(K.Loc.X, K.Loc.Y - Span * 50.f, K.Loc.Z - 35.f), 0.f, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CMid, false, AFree, GNone, -1);
			}
			else if (K.Kind == TEXT("tree"))
			{
				const FName Nm = (i & 1) ? FName("Olive") : FName("Cypress");
				Put(Nm, FVector(K.Loc.X, K.Loc.Y, K.Loc.Z), 0.f, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CMid, true, AGround, GNone, -1);
			}
		}
		(void)C;
	}

	// ------------------------------------------------------------------------------------------------ ground tidy-up
	// Inlaid lines never stop in the middle of nowhere: every border laid near a medallion is rebuilt as one closed frame,
	// all other loose border pieces go. Drains never lie on a medallion or under anything that stands on the ground.
	FBox PlacedBox(const FPlaced& P)
	{
		FVector Mn, Mx; FBox B(ForceInit);
		if (LocalBounds(P.Piece, Mn, Mx)) for (int32 k = 0; k < 8; ++k) B += P.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
		return B;
	}
	bool FloorClear(AOPMap* M, const TArray<FBox>& Standing, const FBox2D& R, float Fz)
	{
		for (float x = R.Min.X; ; x = FMath::Min(x + 25.f, R.Max.X))
		{
			for (float y = R.Min.Y; ; y = FMath::Min(y + 25.f, R.Max.Y))
			{
				int32 CX, CY;
				if (!M->WorldToCell(FVector(x, y, Fz), CX, CY)) return false;
				const char Ch = M->GetCell(CX, CY);
				if (!(Ch == '.' || Ch == 'A' || Ch == 'B' || Ch == 'T' || Ch == 'D') || M->IsRampCell(CX, CY) || FMath::Abs(M->FloorZ(CX, CY) - Fz) > 2.f) return false;
				if (y >= R.Max.Y) break;
			}
			if (x >= R.Max.X) break;
		}
		for (const FBox& B : Standing)
			if (B.Min.Z < Fz + 20.f && B.Max.Z > Fz + 12.f && B.Max.X > R.Min.X && B.Min.X < R.Max.X && B.Max.Y > R.Min.Y && B.Min.Y < R.Max.Y) return false;
		return true;
	}
	int32 TidyGround(AOPMap* M, bool bCheckOnly)
	{
		const FName Border(TEXT("floor_border_100")), Medal(TEXT("floor_medallion_400")), Drain(TEXT("drain_cover_100"));
		TArray<FBox> Standing; TArray<FVector> Medals; TArray<FVector> Old;
		for (const FPlaced& P : GPlaced)
		{
			if (P.Piece == Medal) Medals.Add(P.T.GetLocation());
			else if (P.Piece == Border) Old.Add(P.T.GetLocation());
			else if (P.Piece != Drain && P.Anchor != AFlat && !(P.Piece == NCube && P.T.GetScale3D().Z < 0.05f) && !(P.Piece == NCyl && P.T.GetScale3D().Z < 0.05f)) { const FBox B = PlacedBox(P); if (B.IsValid && B.Min.Z < 1000.f) Standing.Add(B); }
		}
		if (bCheckOnly)
		{
			int32 Bad = 0;
			auto Flag = [&](const TCHAR* Why, const FVector& L) { ++Bad; UE_LOG(LogTemp, Display, TEXT("OPGROUND %s at %.0f %.0f %.0f"), Why, L.X, L.Y, L.Z); };
			TArray<FBox> Lines; for (const FPlaced& P : GPlaced) if (P.Piece == Border) Lines.Add(PlacedBox(P));
			for (const FPlaced& P : GPlaced)
			{
				if (P.Piece != Drain && P.Piece != Border) continue;
				const FVector L = P.T.GetLocation(); const FBox B = PlacedBox(P);
				if (P.Piece == Drain) UE_LOG(LogTemp, Display, TEXT("OPGROUND drain %.0f %.0f %.0f box %.0f..%.0f %.0f..%.0f"), L.X, L.Y, L.Z, B.Min.X, B.Max.X, B.Min.Y, B.Max.Y);
				if (P.Piece == Drain) for (const FVector& Md : Medals) if (FMath::Abs(Md.Z - L.Z) < 50.f && FVector2D::Distance(FVector2D(Md.X, Md.Y), FVector2D(FMath::Clamp(Md.X, B.Min.X, B.Max.X), FMath::Clamp(Md.Y, B.Min.Y, B.Max.Y))) < 200.f) Flag(TEXT("drain on a medallion"), L);
				const float Fz = L.Z - 2.f;
				for (const FBox& S0 : Standing) if (S0.Min.Z < Fz + 20.f && S0.Max.Z > Fz + 15.f && S0.Max.X > B.Min.X + 2.f && S0.Min.X < B.Max.X - 2.f && S0.Max.Y > B.Min.Y + 2.f && S0.Min.Y < B.Max.Y - 2.f) { Flag(P.Piece == Drain ? TEXT("drain under a prop") : TEXT("border under a prop"), L); break; }
				if (P.Piece == Border)   // both ends of a line piece must touch another piece
				{
					const FVector Ax = P.T.GetRotation().GetAxisX() * 49.f * P.T.GetScale3D().X;
					for (int32 e = -1; e <= 1; e += 2)
					{
						const FVector E = L + Ax * (float)e; int32 Touch = 0;
						for (const FBox& O : Lines) if (O.ExpandBy(17.f).IsInsideOrOn(FVector(E.X, E.Y, O.GetCenter().Z))) ++Touch;
						if (Touch < 2) Flag(TEXT("open end of a border"), E);
					}
				}
			}
			UE_LOG(LogTemp, Display, TEXT("OPGROUND check: %d violations => %s"), Bad, Bad ? TEXT("FAIL") : TEXT("PASS"));
			return Bad;
		}
		GPlaced.RemoveAll([&](const FPlaced& P) { return P.Piece == Border; });
		int32 Frames = 0;
		for (const FVector& Md : Medals)
		{
			float Hx = 0.f, Hy = 0.f;
			for (const FVector& O : Old) if (FMath::Abs(O.X - Md.X) <= 600.f && FMath::Abs(O.Y - Md.Y) <= 600.f && FMath::Abs(O.Z - Md.Z) < 30.f) { Hx = FMath::Max(Hx, (float)FMath::Abs(O.X - Md.X)); Hy = FMath::Max(Hy, (float)FMath::Abs(O.Y - Md.Y)); }
			if (Hx < 200.f || Hy < 200.f) continue;   // no frame was asked for round this medallion
			const float Fz = Md.Z - 1.f;
			// biggest rectangle not larger than asked for whose four sides run over free, level floor
			float Bx = 0.f, By = 0.f;
			// no wider than 1 m beyond the medallion: a larger one reads from eye height as loose stripes across the square
			for (float x = FMath::Min(Hx, 300.f); x >= 225.f; x -= 25.f) for (float y = FMath::Min(Hy, 300.f); y >= 225.f; y -= 25.f)
			{
				if (x * y <= Bx * By) continue;
				bool bOk = true;
				for (int32 s = -1; s <= 1 && bOk; s += 2)
					bOk = FloorClear(M, Standing, FBox2D(FVector2D(Md.X - x - 15.f, Md.Y + s * y - 15.f), FVector2D(Md.X + x + 15.f, Md.Y + s * y + 15.f)), Fz)
						&& FloorClear(M, Standing, FBox2D(FVector2D(Md.X + s * x - 15.f, Md.Y - y - 15.f), FVector2D(Md.X + s * x + 15.f, Md.Y + y + 15.f)), Fz);
				if (bOk) { Bx = x; By = y; }
			}
			if (Bx <= 0.f) continue;
			auto Side = [&](const FVector& C, float Len, float Yaw)
			{
				const int32 N = FMath::Max(1, FMath::RoundToInt(Len / 100.f)); const float Step = Len / N;
				const FQuat Q(FRotator(0.f, Yaw, 0.f));
				for (int32 i = 0; i < N; ++i) PutQ(Border, C + Q.GetAxisX() * (-Len * 0.5f + (i + 0.5f) * Step), Q, FVector(Step / 99.4f, 1.f, 1.f), FLinearColor(0.85f, 0.83f, 0.8f), NAME_None, NAME_None, CSmall, false, ARoof, GNone, -1);
			};
			for (int32 s = -1; s <= 1; s += 2)
			{
				Side(FVector(Md.X, Md.Y + s * By, Md.Z), 2.f * Bx + 30.f, 0.f);          // long sides carry the corners
				Side(FVector(Md.X + s * Bx, Md.Y, Md.Z), 2.f * By - 30.f, 90.f);
			}
			UE_LOG(LogTemp, Display, TEXT("OPGROUND frame at %.0f %.0f half %.0f x %.0f"), Md.X, Md.Y, Bx, By);
			++Frames;
		}
		const int32 NDrain = GPlaced.RemoveAll([&](const FPlaced& P)
		{
			if (P.Piece != Drain) return false;
			const FBox B = PlacedBox(P); const float Fz = P.T.GetLocation().Z - 1.f;
			for (const FVector& Md : Medals) if (FMath::Abs(Md.Z - Fz) < 50.f && FVector2D::Distance(FVector2D(Md.X, Md.Y), FVector2D(FMath::Clamp(Md.X, B.Min.X, B.Max.X), FMath::Clamp(Md.Y, B.Min.Y, B.Max.Y))) < 225.f) return true;
			return !FloorClear(M, Standing, FBox2D(FVector2D(B.Min.X - 8.f, B.Min.Y - 8.f), FVector2D(B.Max.X + 8.f, B.Max.Y + 8.f)), Fz);
		});
		// the raised canal slabs across the yard and the grates beside them read as loose beams lying on the paving
		TArray<FVector> Canal; for (const FPlaced& P : GPlaced) if (P.Piece == FName(TEXT("canal_cover_100"))) Canal.Add(P.T.GetLocation());
		GPlaced.RemoveAll([&](const FPlaced& P)
		{
			if (P.Piece == FName(TEXT("canal_cover_100"))) return true;
			return P.Piece == Drain && Canal.ContainsByPredicate([&](const FVector& C) { return FVector::Dist2D(C, P.T.GetLocation()) < 260.f; });
		});
		GProtDirty = true;
		UE_LOG(LogTemp, Display, TEXT("OPGROUND tidy: %d medallion frames, %d drains removed"), Frames, NDrain);
		return 0;
	}

	// ------------------------------------------------------------------------------------------------ -OPDressCheck
	void RunCheck(AOPMap* M)
	{
		int32 NIntr = 0, NFloat = 0, NHit = 0, NCheck = 0; TArray<FString> Lines; int32 KindCount[4] = { 0, 0, 0, 0 }; int32 NMat = 0, NStretch = 0;
		auto Blocked = [&](int32 X, int32 Y) { const char Ch = M->GetCell(X, Y); return Ch == '#' || Ch == 'c' || Ch == 'C' || Ch == 'F'; };
		auto Fail = [&](const TCHAR* Kind, const FPlaced& P, const FString& More)
		{
			if (Lines.Num() < 200 && (KindCount[FCString::Strlen(Kind) - 8]++ < 25)) Lines.Add(FString::Printf(TEXT("OPDRESS FAIL %s %s at (%.0f,%.0f,%.0f) face %d %s"), Kind, *P.Piece.ToString(), P.T.GetLocation().X, P.T.GetLocation().Y, P.T.GetLocation().Z, P.Face, *More));
		};
		for (const FPlaced& P : GPlaced)
		{
			FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
			const FString Nm = P.Piece.ToString();
			if (Nm.StartsWith(TEXT("arch_"))) continue;   // ring and jambs: the opening itself is the lane
			const FVector Sc = P.T.GetScale3D(); const FQuat Q = P.T.GetRotation(); const FVector Loc = P.T.GetLocation();
			// textures: a slot without a material shows the grey engine checker; a piece pulled much more one way than the other smears its paint
			for (const FName Sl : { P.S0, P.S1 }) if (!Sl.IsNone() && !FOPKit::Material(Sl)) { ++NMat; Fail(TEXT("material"), P, FString::Printf(TEXT("no material %s"), *Sl.ToString())); }
			if (P.Piece != NCube && P.Piece != NCyl && P.Piece != NCone && !Nm.StartsWith(TEXT("cornice")) && !Nm.StartsWith(TEXT("plinth")) && !Nm.StartsWith(TEXT("string_course")))
			{
				const FVector Sa = Sc.GetAbs(); const float Rx = Sa.X / FMath::Max(0.001, Sa.Z);
				if (Rx > 2.2f || Rx < 1.f / 2.2f || Sa.GetMax() > 4.f) { ++NStretch; Fail(TEXT("stretched"), P, FString::Printf(TEXT("scale %s"), *Sc.ToString())); }
			}
			float Z0 = 1e9f, Z1 = -1e9f;
			for (int32 k = 0; k < 8; ++k)
			{
				const FVector Lc((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z);
				const FVector W = P.T.TransformPosition(Lc); Z0 = FMath::Min(Z0, W.Z); Z1 = FMath::Max(Z1, W.Z);
			}
			int32 CX, CY; if (!M->WorldToCell(Loc, CX, CY)) continue;
			const float Fl = M->FloorZ(CX, CY);
			if (P.Anchor == AWall && !Nm.StartsWith(TEXT("quoin")))
			{
				const FVector Back = Loc + Q.RotateVector(FVector(0.f, -8.f, 0.f));
				int32 BX, BY;
				if (!M->WorldToCell(Back, BX, BY) || M->GetCell(BX, BY) != '#') { ++NFloat; Fail(TEXT("floating"), P, TEXT("no wall behind")); }
				else { const float Tp = WallTopAt(M, BX, BY); if (Tp > 0.f && Z1 > Tp + 6.f && !Nm.StartsWith(TEXT("pilaster")) && !Nm.StartsWith(TEXT("flue_")) && !Nm.StartsWith(TEXT("roof")) && !Nm.StartsWith(TEXT("cornice"))) { ++NFloat; Fail(TEXT("floating"), P, FString::Printf(TEXT("above wall top %.0f > %.0f"), Z1, Tp)); } }
			}
			else if (P.Anchor == AGround && Z0 > Fl + 3.f && !M->IsRampCell(CX, CY)) { ++NFloat; Fail(TEXT("floating"), P, FString::Printf(TEXT("z %.1f floor %.1f"), Z0, Fl)); }
			if (P.Anchor == AWall && OPDressDetail::IsDetailPiece(Nm))   // coverage: nothing of the detail layer may touch breakable walls ('w') or boxes ('k')
			{
				bool bBad = false;
				for (int32 sx = 0; sx <= 6 && !bBad; ++sx) for (int32 sy = 0; sy <= 2 && !bBad; ++sy)
				{
					const FVector Lc(-(Mx.X - Mn.X) * 0.5f * Sc.X + sx * ((Mx.X - Mn.X) * Sc.X / 6.f), -8.f + sy * (Mx.Y * Sc.Y + 8.f) * 0.5f, 0.f);
					const FVector W = Loc + Q.RotateVector(FVector(Lc.X + (Mx.X + Mn.X) * 0.5f * Sc.X, Lc.Y, 0.f));
					int32 X, Y; if (!M->WorldToCell(W, X, Y)) continue;
					for (int32 dy = -1; dy <= 1 && !bBad; ++dy) for (int32 dx = -1; dx <= 1; ++dx) { const char Cc = M->GetCell(X + dx, Y + dy); if (Cc == 'w' || (Cc == 'k' && sy == 0)) { const float MinX = (X + dx - AOPMap::GW / 2) * 100.f, MinY = (Y + dy - AOPMap::GH / 2) * 100.f; if (W.X > MinX - 12.f && W.X < MinX + 112.f && W.Y > MinY - 12.f && W.Y < MinY + 112.f) { bBad = true; break; } } }
				}
				if (bBad) { ++NFloat; Fail(TEXT("breakable"), P, TEXT("detail piece touches a breakable wall or box")); }
			}
			if (Z1 - Fl <= 4.f && Z0 >= Fl - 30.f) continue;   // flat floor coverings
			if (P.Anchor == ARoof || P.Anchor == AFlat) continue;
			++NCheck;
			const FVector Ext = (Mx - Mn) * 0.5f * Sc, Ctr = P.T.TransformPosition((Mx + Mn) * 0.5f);
			const float Step = 5.f; float Worst = 0.f; FVector WorstAt = FVector::ZeroVector;
			const int32 NX = FMath::Max(1, FMath::CeilToInt(Ext.X * 2.f / Step)), NY = FMath::Max(1, FMath::CeilToInt(Ext.Y * 2.f / Step));
			if (NX * NY > 40000) continue;
			for (int32 ix = 0; ix <= NX; ++ix) for (int32 iy = 0; iy <= NY; ++iy)
			{
				const FVector Lc(-Ext.X + ix * (Ext.X * 2.f / NX), -Ext.Y + iy * (Ext.Y * 2.f / NY), 0.f);
				const FVector W = Ctr + Q.RotateVector(Lc);
				int32 X, Y; if (!M->WorldToCell(W, X, Y) || Blocked(X, Y)) continue;
				const float F2 = M->FloorZ(X, Y); if (Z0 > F2 + 220.f || Z1 < F2 + 2.f) continue;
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
			if (Worst > OPDressDetail::AllowedDepth(Nm)) { ++NIntr; Fail(TEXT("intrusion"), P, FString::Printf(TEXT("%.1f cm deep at (%.0f,%.0f) z %.0f..%.0f scale %s anchor %d"), Worst, WorstAt.X, WorstAt.Y, Z0, Z1, *Sc.ToString(), (int32)P.Anchor)); }
		}
		TMap<int32, TArray<int32>> ByFace;
		for (int32 i = 0; i < GPlaced.Num(); ++i) if (GPlaced[i].Face >= 0 && GPlaced[i].Group != GNone) ByFace.FindOrAdd(GPlaced[i].Face).Add(i);
		auto Obb = [&](const FPlaced& P, FVector& C, FVector& E, FQuat& Q)
		{
			FVector Mn, Mx; LocalBounds(P.Piece, Mn, Mx); if (P.Piece == FName("awning_a")) { Mn.Y = 0.f; Mx.Y = 40.f; Mn.Z = -12.f; Mx.Z = 2.f; } C = P.T.TransformPosition((Mx + Mn) * 0.5f); E = (Mx - Mn) * 0.5f * P.T.GetScale3D(); Q = P.T.GetRotation();
		};
		for (auto& KV : ByFace)
		{
			const TArray<int32>& L = KV.Value;
			for (int32 a = 0; a < L.Num(); ++a)
			{
				const FPlaced& A = GPlaced[L[a]]; if (A.Group != GOpen) continue;
				FVector Ca, Ea; FQuat Qa; Obb(A, Ca, Ea, Qa); Ea -= FVector(A.Piece == FName(TEXT("door_panel")) ? 17.f : 2.f, 2.f, 2.f);   // the lintel is 15 cm wider than the jambs
				for (int32 b = 0; b < L.Num(); ++b)
				{
					const FPlaced& B = GPlaced[L[b]]; if (&A == &B || (A.Link >= 0 && A.Link == B.Link) || (B.Group == GOpen && b < a)) continue;
					FVector Cb, Eb; FQuat Qb; Obb(B, Cb, Eb, Qb); Eb -= FVector(2.f);
					if (FMath::Abs(Ca.Z - Cb.Z) >= Ea.Z + Eb.Z) continue;
					const FVector Ax[4] = { Qa.RotateVector(FVector::XAxisVector), Qa.RotateVector(FVector::YAxisVector), Qb.RotateVector(FVector::XAxisVector), Qb.RotateVector(FVector::YAxisVector) };
					bool bSep = false; const FVector D = Cb - Ca;
					for (int32 k = 0; k < 4 && !bSep; ++k)
					{
						const FVector2D N(Ax[k].X, Ax[k].Y);
						auto Rad = [&](const FVector& E, const FQuat& Qr) { const FVector X = Qr.RotateVector(FVector::XAxisVector), Y = Qr.RotateVector(FVector::YAxisVector); return FMath::Abs(FVector2D::DotProduct(N, FVector2D(X.X, X.Y))) * E.X + FMath::Abs(FVector2D::DotProduct(N, FVector2D(Y.X, Y.Y))) * E.Y; };
						if (FMath::Abs(FVector2D::DotProduct(N, FVector2D(D.X, D.Y))) > Rad(Ea, Qa) + Rad(Eb, Qb)) bSep = true;
					}
					if (!bSep) { ++NHit; Fail(TEXT("intersects"), A, FString::Printf(TEXT("with %s at (%.0f,%.0f,%.0f) scale %.2f"), *B.Piece.ToString(), B.T.GetLocation().X, B.T.GetLocation().Y, B.T.GetLocation().Z, B.T.GetScale3D().X)); }
				}
			}
		}
		for (const FString& Ln : Lines) UE_LOG(LogTemp, Display, TEXT("%s"), *Ln);
		UE_LOG(LogTemp, Display, TEXT("OPDRESS check: %d pieces tested, intrusion >15cm: %d, floating: %d, intersecting openings: %d, no material: %d, stretched: %d, open colour joints: %d => %s"), NCheck, NIntr, NFloat, NHit, NMat, NStretch, GSeamLeft, (NIntr + NFloat + NHit + NMat + NStretch + GSeamLeft) == 0 ? TEXT("PASS") : TEXT("FAIL"));
	}
}

// ==================================================================================================== public
namespace OPDress
{
	uint8 StepFloor(FName AreaKey) { const int32 S = OPDr::FloorStyle(AreaKey.ToString()); return S == 3 ? 2 : (S == 0 ? 0 : 1); }
	bool AreaAlbedo(FName Area, FLinearColor& Wall, FLinearColor& Floor)
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("OPNoDress"))) return false;
		const FString A = Area.ToString(); const int32 G = OPDr::GroupOf(A), St = OPDr::FloorStyle(A);
		static const FLinearColor W[4] = { FLinearColor(0.22f, 0.22f, 0.40f), FLinearColor(0.20f, 0.28f, 0.38f), FLinearColor(0.26f, 0.24f, 0.34f), FLinearColor(0.21f, 0.24f, 0.38f) };   // averages of the night palette, linear
		Wall = W[FMath::Clamp(G, 0, 3)];
		switch (St) { case 1: Floor = FLinearColor(0.30f, 0.30f, 0.40f); break; case 2: Floor = FLinearColor(0.32f, 0.20f, 0.20f); break; case 3: Floor = FLinearColor(0.30f, 0.20f, 0.16f); break; case 4: Floor = FLinearColor(0.14f, 0.14f, 0.18f); break; default: Floor = FLinearColor(0.20f, 0.21f, 0.30f); }
		return true;
	}
}
namespace OPDress
{
	bool Build(AActor* Owner, USceneComponent* Root, AOPMap* Map)
	{
		using namespace OPDr;
		if (!Owner || !Root || !Map || FParse::Param(FCommandLine::Get(), TEXT("OPNoDress"))) return false;
		const double T0 = FPlatformTime::Seconds();
		OPLanterns::ResetKeepClear(); OPWall::Reset();
		GPlaced.Reset(); GProtDirty = true; GArches.Reset(); GSeams.Reset(); GArchBoxes.Reset(); for (auto& A : GComps) A.Reset(); GLink = 0;
		FCtx C; C.Map = Map; const TArray<FOPMapSlot>& S = Map->GetSlots(); C.Slots = &S;
		for (const FOPMapSlot& K : S) if (K.Kind == TEXT("cut")) { int32 X, Y; if (Map->WorldToCell(K.Loc, X, Y)) C.CutCells.Add(Y * AOPMap::GW + X); }
		// children (windows, shop doors, awnings, balconies) belong to the wall slot whose face they stand on
		C.Kids.SetNum(S.Num());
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
				C.Kids[w].Add(k); break;
			}
		}
		// house colours: neighbours differ
		C.HouseK.Init(-1, S.Num());
		for (int32 w : Walls)
		{
			const FOPMapSlot& W = S[w]; const FString N0 = Inf(W.Info, TEXT("n0")), N1 = Inf(W.Info, TEXT("n1"));
			const int32 A = N0.IsEmpty() ? -1 : FCString::Atoi(*N0), B = N1.IsEmpty() ? -1 : FCString::Atoi(*N1);
			const int32 K0 = (int32)(H01(w, 7) * 4.f);
			// a wall along a ramp comes in 1 m slots: they are one house, not a row of coloured stripes
			if (A >= 0 && A < S.Num() && C.HouseK[A] >= 0 && W.Len <= 1.01f && S[A].Len <= 1.01f && FMath::Abs(FMath::FindDeltaAngleDegrees(W.Yaw, S[A].Yaw)) < 1.f
				&& FMath::Abs(FVector::DotProduct(W.Loc - S[A].Loc, FRotator(0.f, W.Yaw, 0.f).Vector())) < 5.f) { C.HouseK[w] = C.HouseK[A]; continue; }
			for (int32 t = 0; t < 4; ++t)
			{
				const int32 K = (K0 + t) & 3;
				if ((A >= 0 && A < S.Num() && C.HouseK[A] == K) || (B >= 0 && B < S.Num() && C.HouseK[B] == K)) continue;
				C.HouseK[w] = K; break;
			}
			if (C.HouseK[w] < 0) C.HouseK[w] = K0;
		}
		PickSigns(C);
		GRoofs.Reset(); for (int32 w : Walls) DressWallSlot(C, w);
		DropCrossedRoofs();
		for (int32 i = 0; i < S.Num(); ++i)
		{
			if (S[i].Kind == TEXT("cut")) DressCut(C, S[i], i);
			else if (S[i].Kind == TEXT("arch")) DressArch(C, S[i], i);
			else if (S[i].Kind == TEXT("prop")) DressProp(C, S[i], i);
		}
		PlaceSigns(C);
		DressFloors(C, Root);
		DressFlat(C);
			OPDressDetail::Floor(C);
		DressHooks(C);
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoMarks")))
		{
			// landmarks, orientation signs, bridges, spawn squares, market, plaza (OPDressMarks.cpp); its pieces are anchored ARoof here and checked by OPMarks::RunCheck
			static FMarksCache Cache; Cache = FMarksCache();
			FOPMarksSink Sk;
			Sk.Put = [](FName P, const FQuat& Q, const FVector& Pos, const FVector& Sc, const FLinearColor& Tint, FName S0, FName S1, int32 Cls, bool bSh) { PutQ(P, Pos, Q, Sc, Tint, S0, S1, (uint8)Cls, bSh, ARoof, GNone, -1); };
			auto Prep = []()
			{
				if (Cache.bReady) return; Cache.bReady = true;
				for (const FPlaced& P : GPlaced)
				{
					FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
					const bool bRoofPart = P.Piece.ToString().StartsWith(TEXT("roof_")) || (P.Piece == NCube && P.Anchor == AFree && P.Cls == CCore);
					FBox B(ForceInit); for (int32 k = 0; k < 8; ++k) B += P.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
					if (bRoofPart) Cache.Roofs.Add(B);
					if (P.Anchor == AFlat || P.Anchor == ARoof || P.Group == GBand) continue;
					if (P.Piece == NCube && (P.S0 == FName("Plaster") || P.S0 == FName("PlasterTerra") || P.S0 == FName("PlasterRose") || P.S0 == FName("Stone"))) continue;   // wall slabs: background of everything
					const int32 Id = Cache.Boxes.Add(B); Cache.Names.Add(P.Piece);
					for (int32 gx = FMath::FloorToInt(B.Min.X / 500.f); gx <= FMath::FloorToInt(B.Max.X / 500.f); ++gx) for (int32 gy = FMath::FloorToInt(B.Min.Y / 500.f); gy <= FMath::FloorToInt(B.Max.Y / 500.f); ++gy)
						Cache.Grid.FindOrAdd(((int64)gx << 32) ^ (int64)(uint32)gy).Add(Id);
				}
			};
			Sk.CanClear = [](const FBox& B) { FString Hit; return !HitsProtected(B, Hit); };
			Sk.Clear = [](const FBox& B)
			{
				TArray<FVector> Openings; TArray<FBox> Gone; ClearForMural(B, Openings, &Gone);
				for (FBox& C0 : Cache.Boxes) if (Gone.ContainsByPredicate([&](const FBox& G) { return G.Min.Equals(C0.Min, 0.5f) && G.Max.Equals(C0.Max, 0.5f); })) C0 = FBox(FVector(-1e7f), FVector(-1e7f));
			};
			Sk.Overlaps = [Prep](const FBox& B) -> bool
			{
				Prep();
				for (int32 gx = FMath::FloorToInt(B.Min.X / 500.f); gx <= FMath::FloorToInt(B.Max.X / 500.f); ++gx) for (int32 gy = FMath::FloorToInt(B.Min.Y / 500.f); gy <= FMath::FloorToInt(B.Max.Y / 500.f); ++gy)
					if (const TArray<int32>* L = Cache.Grid.Find(((int64)gx << 32) ^ (int64)(uint32)gy)) for (int32 Id : *L) if (Cache.Boxes[Id].Intersect(B)) { if (FParse::Param(FCommandLine::Get(), TEXT("OPMarksDbg")) && B.Min.X > 5270.f && B.Min.X < 5290.f) UE_LOG(LogTemp, Display, TEXT("OPMARKS blocked by %s box %s query %s"), *Cache.Names[Id].ToString(), *Cache.Boxes[Id].ToString(), *B.ToString()); return true; }
				return false;
			};
			Sk.SurfaceZ = [Prep](const FBox2D& Foot) -> float
			{
				Prep(); float Z = -1.f;
				for (const FBox& R : Cache.Roofs) if (R.Max.X > Foot.Min.X && R.Min.X < Foot.Max.X && R.Max.Y > Foot.Min.Y && R.Min.Y < Foot.Max.Y) Z = FMath::Max(Z, R.Max.Z);
				return Z;
			};
			Sk.Letter = [](const FBox& Foot)   // a site letter on the wall whose front (2.6 m) reaches into this box
			{
				for (const FPlaced& P : GPlaced)
				{
					if (!P.Piece.ToString().StartsWith(TEXT("wall_letter"))) continue;
					FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
					FBox B = FBox(Mn, Mx).TransformBy(P.T); B += B.ShiftBy(P.T.GetRotation().RotateVector(FVector::YAxisVector) * 260.f);
					if (B.Intersect(Foot)) return true;
				}
				return false;
			};
			// the gates at both ends of the map (cells 2 and 109 of layout 1): no wall-rhythm piece may stand in the gate opening (the check sees the same boxes)
			for (const float Gx : { OPMapRemap::World(FVector(-5400.f, 0.f, 0.f)).X, OPMapRemap::World(FVector(5300.f, 0.f, 0.f)).X }) for (const TCHAR* Pf : { TEXT("buttress"), TEXT("pilaster"), TEXT("flue_"), TEXT("skirt_stones") }) RemovePlaced(Pf, Gx, OPMapRemap::World(FVector::ZeroVector).Y, 420.f, -1e6f, 1e6f);
			OPMarks::Build(Map, Sk);
		}
		OPDressDetail::Scenes(C);   // hand-placed scenes (after the signs and landmarks, which keep their places)
		if (FParse::Param(FCommandLine::Get(), TEXT("OPFacadeDump")))
			for (const FPlaced& P : GPlaced)
			{
				const FString N = P.Piece.ToString();
				if (!(N.StartsWith(TEXT("window")) || N.StartsWith(TEXT("door_")) || N.StartsWith(TEXT("shutters")) || N.StartsWith(TEXT("sign_")) || N.StartsWith(TEXT("shopfront")) || N.StartsWith(TEXT("balcony")) || N.StartsWith(TEXT("na_noren")) || N.StartsWith(TEXT("na_mon")) || N.StartsWith(TEXT("awning")) || N.StartsWith(TEXT("na_boat")) || N.StartsWith(TEXT("na_net")) || N.StartsWith(TEXT("na_oars")) || N.StartsWith(TEXT("banner")) || N.StartsWith(TEXT("laundry")) || N.StartsWith(TEXT("drain_pipe")) || N.StartsWith(TEXT("wall_lamp")))) continue;
				FVector Mn, Mx; if (!LocalBounds(P.Piece, Mn, Mx)) continue;
				FBox W(ForceInit); for (int32 k = 0; k < 8; ++k) W += P.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
				UE_LOG(LogTemp, Display, TEXT("OPFD P %s %.0f %.0f %.0f %.0f %.0f %.0f"), *N, W.Min.X, W.Max.X, W.Min.Y, W.Max.Y, W.Min.Z, W.Max.Z);
			}
		ResolveWalls(Map);
		TidyGround(Map, false);
		const double T1 = FPlatformTime::Seconds();
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix"))) Unfight();
		const FFlushStats St = Flush(Owner, Root);
		OPDressNature::Build(Owner, Root, Map);   // greenery, hanging life and skyline (OPDressNature.cpp)
		const double T2 = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("OPDRESS built: %d pieces -> %d instances in %d components; compose %.0f ms, components %.0f ms"), GPlaced.Num(), St.Inst, St.Comps, (T1 - T0) * 1000.0, (T2 - T1) * 1000.0);
		if (FParse::Param(FCommandLine::Get(), TEXT("OPDressCheck")))
		{
			RunCheck(Map);
			{ const int32 NS = OPDressDetail::SceneCheck(Map); UE_LOG(LogTemp, Display, TEXT("OPDRESS scene check: %d violations => %s"), NS, NS ? TEXT("FAIL") : TEXT("PASS")); }
			OPMarks::RunCheck(Map);
			TidyGround(Map, true);
			FPlatformMisc::RequestExit(false);
		}
		else GPlaced.Empty();
		return true;
	}

	void SetDetailLevel(int32 Level)
	{
		using namespace OPDr;
		for (int32 c = 1; c <= 2; ++c)
		{
			const bool bShow = (c == 2) ? Level >= 2 : Level >= 1;
			for (auto& W : GComps[c]) if (UInstancedStaticMeshComponent* I = W.Get()) I->SetVisibility(bShow);
		}
	}

	void AppendTourViews(AOPMap* Map, TArray<FOPMapCam>& Views)
	{
		if (!Map) return;
		struct FV { const TCHAR* Name; float X, Y, Yaw, Pitch; };
		static const FV V[] = {
			{ TEXT("v_spawn_att"), 9.5f, 50.f, 0.f, -2.f }, { TEXT("v_zjazd"), 26.f, 50.f, 0.f, -2.f }, { TEXT("v_rynek_w"), 30.f, 57.f, 0.f, -2.f }, { TEXT("v_rynek_e"), 62.f, 55.f, 180.f, -2.f },
			{ TEXT("v_zaulek"), 36.f, 43.f, 0.f, -1.f }, { TEXT("v_along_w"), 30.f, 21.5f, 0.f, -1.f }, { TEXT("v_along_e"), 58.f, 21.f, 180.f, -1.f }, { TEXT("v_dziedz"), 52.f, 17.f, 20.f, -2.f },
			{ TEXT("v_siteA_att"), 74.6f, 16.2f, 0.f, -3.f }, { TEXT("v_siteA_def"), 90.f, 17.f, 190.f, -3.f }, { TEXT("v_siteA_heaven"), 90.f, 14.f, 180.f, -4.f },
			{ TEXT("v_arkady"), 56.f, 71.5f, 0.f, -2.f }, { TEXT("v_siteB_att"), 71.f, 71.5f, 20.f, -3.f }, { TEXT("v_siteB_def"), 85.f, 82.f, 215.f, -4.f }, { TEXT("v_studnia"), 76.f, 80.f, 40.f, -8.f },
			{ TEXT("v_kreta"), 40.f, 88.5f, 0.f, -1.f }, { TEXT("v_szewska"), 30.f, 75.5f, 0.f, -2.f }, { TEXT("v_sklad_b"), 12.f, 74.f, 0.f, -2.f }, { TEXT("v_pasaz_a"), 20.5f, 29.f, 90.f, -2.f },
			{ TEXT("v_plac"), 64.f, 52.f, 90.f, -2.f }, { TEXT("v_garaz"), 106.f, 49.5f, 180.f, -2.f }, { TEXT("v_przejazd"), 80.f, 46.f, 180.f, -2.f },
			{ TEXT("c_prz_e"), 85.f, 47.f, 0.f, 0.f }, { TEXT("c_podw"), 104.f, 73.f, -90.f, 0.f }, { TEXT("c_pasaz"), 19.5f, 57.f, 90.f, 0.f }, { TEXT("c_plac"), 76.f, 54.f, 200.f, 2.f },
			// scene views (hand-placed scenes, OPDressScenes.inc)
			{ TEXT("s1_b"), 53.5f, 15.3f, 63.f, -2.f }, { TEXT("s1_c"), 61.f, 14.f, 112.f, -2.f }, { TEXT("s1_d"), 53.f, 23.f, -22.f, -2.f }, { TEXT("s1_e"), 58.f, 22.f, 170.f, -2.f }, { TEXT("s1_f"), 62.f, 17.f, 150.f, -2.f }, { TEXT("s1_g"), 55.5f, 22.3f, 5.f, -2.f }, { TEXT("s1_h"), 57.f, 14.f, 40.f, -2.f },
			// north half views (OPDressScenes_A.inc)
			{ TEXT("na_site_tun"), 74.6f, 12.8f, 35.f, -1.f }, { TEXT("na_site_w"), 75.f, 20.5f, 0.f, -1.f }, { TEXT("na_site_def"), 92.5f, 27.f, 215.f, -2.f }, { TEXT("na_site_short"), 76.f, 28.f, -75.f, -1.f }, { TEXT("na_site_heaven"), 93.f, 14.f, 155.f, -5.f }, { TEXT("na_site_e"), 79.f, 22.8f, -30.f, 0.f }, { TEXT("na_site_n"), 81.f, 24.f, -90.f, 2.f }, { TEXT("na_site_s"), 81.f, 15.f, 90.f, 0.f },
			{ TEXT("na_short_n"), 76.f, 41.f, -90.f, 0.f }, { TEXT("na_short_s"), 75.5f, 30.5f, 90.f, -3.f }, { TEXT("na_zaulek_w"), 33.f, 43.f, 0.f, 0.f }, { TEXT("na_zaulek_m"), 45.5f, 43.6f, 5.f, 2.f }, { TEXT("na_zaulek_e"), 66.f, 43.f, 180.f, 0.f },
			{ TEXT("na_along_w"), 51.f, 21.5f, 180.f, 0.f }, { TEXT("na_along_e"), 38.f, 21.5f, 0.f, 0.f }, { TEXT("na_tunel"), 57.f, 13.f, 3.f, 0.f }, { TEXT("na_ogrod"), 57.f, 6.5f, 0.f, -2.f },
			{ TEXT("na_spawn_a"), 4.f, 53.f, -20.f, 0.f }, { TEXT("na_spawn_b"), 15.f, 56.f, 250.f, 2.f }, { TEXT("na_spawn_c"), 15.f, 45.f, 180.f, 0.f }, { TEXT("na_zjazd_w"), 30.f, 50.f, 180.f, 0.f }, { TEXT("na_zjazd_e"), 22.f, 50.f, 0.f, -2.f },
			{ TEXT("na_targ_w"), 34.f, 22.f, 180.f, 0.f }, { TEXT("na_targ_n"), 26.f, 26.f, -75.f, 0.f }, { TEXT("na_targ_e"), 19.f, 17.f, 20.f, 0.f }, { TEXT("na_pasaz_n"), 20.f, 41.f, -90.f, 0.f }, { TEXT("na_pasaz_s"), 20.f, 29.f, 90.f, 0.f },
			{ TEXT("na_podw_n"), 102.f, 42.f, -90.f, 0.f }, { TEXT("na_podw_s"), 102.f, 28.f, 90.f, 0.f }, { TEXT("na_kantor"), 37.f, 15.f, 20.f, 0.f }, { TEXT("na_piwnica"), 31.f, 33.f, 150.f, 0.f },
			{ TEXT("s2_a"), 33.f, 57.f, 0.f, -2.f }, { TEXT("s2_b"), 31.5f, 56.5f, -12.f, -2.f }, { TEXT("s2_c"), 36.f, 57.5f, 15.f, -2.f }, { TEXT("s2_d"), 42.f, 57.f, 180.f, -2.f }, { TEXT("s2_e"), 45.f, 57.f, 200.f, -2.f }, { TEXT("s2_f"), 44.5f, 56.5f, 0.f, -2.f }, { TEXT("s2_g"), 44.5f, 53.5f, 15.f, -2.f }, { TEXT("s2_h"), 51.f, 56.5f, 0.f, -2.f }, { TEXT("s2_i"), 52.f, 54.5f, 330.f, -2.f }, { TEXT("s2_j"), 56.f, 56.5f, 200.f, -2.f },
			// cover and squares from other sides
			{ TEXT("x_planter_targ"), 25.f, 20.f, -45.f, -20.f }, { TEXT("x_planter_plac"), 66.5f, 56.f, -37.f, -20.f }, { TEXT("x_stall_front"), 28.5f, 18.5f, -45.f, -14.f }, { TEXT("x_stall_back"), 32.5f, 14.5f, 127.f, -14.f },
			{ TEXT("x_stall_rynek"), 38.5f, 55.f, -31.f, -12.f }, { TEXT("x_drum_e"), 83.5f, 19.5f, 180.f, -8.f }, { TEXT("x_drum_n"), 80.5f, 23.f, -90.f, -8.f }, { TEXT("x_cart"), 24.f, 78.5f, -39.f, -20.f },
			{ TEXT("x_barrels"), 53.5f, 22.5f, 135.f, -20.f }, { TEXT("x_rack"), 74.5f, 14.5f, -39.f, -10.f }, { TEXT("x_square_rynek"), 62.f, 48.f, 140.f, -14.f }, { TEXT("x_square_plac"), 58.f, 52.f, 35.f, -14.f } };
		for (const FV& E0 : V)
		{
			FV E = E0; E.X = OPMapRemap::X(E.X); E.Y = OPMapRemap::Y(E.Y);   // written in layout 1 cells
			int32 X = (int32)E.X, Y = (int32)E.Y;
			auto Free = [&](int32 A, int32 B) { const char Ch = Map->GetCell(A, B); return Ch == '.' || Ch == 'A' || Ch == 'B' || Ch == 'T' || Ch == 'D'; };
			for (int32 R = 0; R < 8 && !Free(X, Y); ++R) for (int32 dy = -R; dy <= R; ++dy) for (int32 dx = -R; dx <= R; ++dx) if (!Free(X, Y) && Free((int32)E.X + dx, (int32)E.Y + dy)) { X = (int32)E.X + dx; Y = (int32)E.Y + dy; }
			FOPMapCam C; C.Name = E.Name; const float Fz = Map->FloorZ(X, Y);
			C.Loc = FVector((X + 0.5f - AOPMap::GW * 0.5f) * 100.f, (Y + 0.5f - AOPMap::GH * 0.5f) * 100.f, Fz + 165.f); C.Rot = FRotator(E.Pitch, E.Yaw, 0.f);
			Views.Add(C);
		}
		// -OPTourOnly=flick: the distant town from a camera stepping 10 cm sideways (and twice from the same spot, the noise floor), for window shimmer
		if (FCString::Stristr(FCommandLine::Get(), TEXT("OPTourOnly=flick")))
		{
			const float Bx = OPMapRemap::X(80.5f), By = OPMapRemap::Y(23.5f);
			const FVector Base((Bx - AOPMap::GW * 0.5f) * 100.f, (By - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ((int32)Bx, (int32)By) + 165.f);
			const FRotator Rot(8.f, -90.f, 0.f);
			static TArray<FString> Names; Names.Reset();
			Names.Add(TEXT("flick_ref_a")); Names.Add(TEXT("flick_ref_b"));
			for (int32 i = 0; i < 12; ++i) Names.Add(FString::Printf(TEXT("flick_%02d"), i));
			for (int32 i = 0; i < Names.Num(); ++i) { FOPMapCam C; C.Name = FName(*Names[i]); C.Loc = Base + FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * (i < 2 ? 0.f : (i - 2) * 10.f); C.Rot = Rot; Views.Add(C); }
		}
		// close view of a wall at 1 m: the longest house run in the shoemakers' lane
		const TArray<FOPMapSlot>& S = Map->GetSlots(); int32 Best = -1; float BL = 0.f;
		for (int32 i = 0; i < S.Num(); ++i) if (S[i].Kind == TEXT("wall") && S[i].Area == TEXT("szewska") && S[i].Len > BL && !S[i].Info.Contains(TEXT("low"))) { BL = S[i].Len; Best = i; }
		if (Best >= 0)
		{
			const OPDr::FFace F = OPDr::MakeFace(S[Best]); FOPMapCam C; C.Name = TEXT("v_wall_1m");
			const FVector P = F.P(0.f, 100.f, S[Best].Loc.Z + 165.f); C.Loc = P; C.Rot = FRotator(5.f, S[Best].Yaw + 180.f, 0.f); Views.Add(C);
			FOPMapCam D; D.Name = TEXT("v_wall_5m"); D.Loc = F.P(-100.f, 500.f, S[Best].Loc.Z + 165.f); D.Rot = FRotator(8.f, S[Best].Yaw + 180.f - 12.f, 0.f); Views.Add(D);
		}
		OPMarks::AppendTourViews(Map, Views);
	}
}
