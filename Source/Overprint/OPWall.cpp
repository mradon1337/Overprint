#include "OPWall.h"
#include "OPMap.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	// the order is the priority
	enum EKind : uint8 { KLine, KSign, KMural, KStruct, KWindow, KBalcony, KAttach, KAwning, KNoren, KLamp, KBanner, KEmblem, KFest, KBoard, KPlant, KPipe, KPilaster, KRope, KNever, KNone };
	const TCHAR* const KindName[] = { TEXT("line"), TEXT("sign"), TEXT("mural"), TEXT("door"), TEXT("window"), TEXT("balcony"), TEXT("shutter"), TEXT("awning"), TEXT("noren"), TEXT("lamp"), TEXT("banner"),
		TEXT("emblem"), TEXT("festive"), TEXT("board"), TEXT("plant"), TEXT("pipe"), TEXT("pilaster"), TEXT("rope"), TEXT("never"), TEXT("none") };
	struct FRule { const TCHAR* Prefix; EKind Kind; };
	const FRule WallRules[] = {
		{ TEXT("cornice"), KLine }, { TEXT("string_course"), KLine }, { TEXT("roof_eave"), KLine }, { TEXT("frieze"), KLine },
		{ TEXT("wall_letter"), KSign }, { TEXT("mu_"), KMural },
		{ TEXT("door_canopy"), KNever }, { TEXT("door_"), KStruct }, { TEXT("shopfront"), KStruct }, { TEXT("gate_"), KStruct }, { TEXT("arch_"), KStruct }, { TEXT("bridge_"), KStruct }, { TEXT("arcade"), KStruct }, { TEXT("na_fest_gate"), KStruct },
		{ TEXT("window_"), KWindow }, { TEXT("shutters"), KAttach }, { TEXT("curtain"), KAttach }, { TEXT("bars_"), KAttach }, { TEXT("balcony"), KBalcony },
		{ TEXT("awning_b"), KNever }, { TEXT("cable_run"), KNever }, { TEXT("bracket_pot"), KNever }, { TEXT("buttress_a"), KNever }, { TEXT("wa_timber"), KNever }, { TEXT("wa_arch"), KNever }, { TEXT("tile_pic"), KNever }, { TEXT("pipe_h"), KNever }, { TEXT("awning"), KAwning }, { TEXT("na_noren"), KNoren },
		{ TEXT("wall_lamp"), KLamp }, { TEXT("lan_bracket"), KLamp }, { TEXT("banner"), KBanner },
		{ TEXT("na_mon"), KEmblem }, { TEXT("nb_clock"), KEmblem }, { TEXT("nb_bell"), KEmblem }, { TEXT("nb_sign"), KEmblem }, { TEXT("sign_"), KEmblem },
		{ TEXT("na_boat"), KFest }, { TEXT("na_oars"), KFest }, { TEXT("na_net"), KFest },
		{ TEXT("Poster"), KBoard }, { TEXT("poster"), KBoard }, { TEXT("dt_notice"), KBoard }, { TEXT("dt_prices"), KBoard }, { TEXT("dt_drying"), KBoard }, { TEXT("wa_"), KBoard }, { TEXT("wall_niche"), KBoard },
		{ TEXT("vent_grille"), KBoard }, { TEXT("plaque"), KBoard },
		{ TEXT("FlowerBox"), KPlant }, { TEXT("IvyWall"), KPlant }, { TEXT("BougainWall"), KPlant },
		{ TEXT("drain_pipe"), KPipe }, { TEXT("pilaster"), KPilaster },
		{ TEXT("Laundry"), KRope }, { TEXT("Bunting"), KRope }, { TEXT("laundry_"), KRope }, { TEXT("sail_a"), KRope }, { TEXT("electric_box"), KBoard }, { TEXT("trellis"), KPlant } };

	EKind KindOf(const FString& N)
	{
		for (const FRule& R : WallRules) if (N.StartsWith(R.Prefix, ESearchCase::CaseSensitive)) return R.Kind;
		return KNone;
	}

	struct FIt
	{
		FString Name; EKind Kind = KNone; FBox Box = FBox(ForceInit);
		int32 N = -1; float L = 0.f, U0 = 0.f, U1 = 0.f, Z0 = 0.f, Z1 = 0.f, Back = 0.f, Depth = 0.f, FaceA = 0.f, FaceB = 0.f, Floor = 0.f;
	};
	TArray<FIt> GItems, GSigns, GFixed;
	TArray<FBox> GBacking;                        // house fronts built of boxes, which the grid does not know
	AOPMap* GMap = nullptr;
	bool GFix = true;
	int32 GDrop = 0, GMoved = 0;
	TMap<FString, int32> GDropBy;

	const FVector Dirs[4] = { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0) };
	FVector Tangent(int32 N) { return FVector(FMath::Abs(Dirs[N].Y), FMath::Abs(Dirs[N].X), 0.f); }

	char Cell(const FVector& P, int32* X = nullptr, int32* Y = nullptr)
	{
		int32 Cx, Cy; if (!GMap->WorldToCell(P, Cx, Cy)) return '#';
		if (X) *X = Cx; if (Y) *Y = Cy;
		return GMap->GetCell(Cx, Cy);
	}
	/** Is there wall behind and open ground in front at (u on plane L of direction N)? */
	bool IsFace(int32 N, float L, float U)
	{
		const FVector P = Dirs[N] * (L * (Dirs[N].X + Dirs[N].Y)) + Tangent(N) * U;
		int32 X, Y;
		return Cell(P - Dirs[N] * 20.f) == '#' && Cell(P + Dirs[N] * 20.f) != '#' && !(GMap->WorldToCell(P - Dirs[N] * 20.f, X, Y) && GMap->IsCutCell(X, Y));   // a chamfered corner is no flat wall
	}
	/** Top of the wall in this cell (the same rule as WallTopAt of the facades). */
	float TopAt(const FVector& P)
	{
		int32 X, Y; if (!GMap->WorldToCell(P, X, Y) || GMap->GetCell(X, Y) != '#') return 1e9f;
		float Top = -1e9f;
		for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx) if ((dx || dy) && GMap->GetCell(X + dx, Y + dy) != '#') Top = FMath::Max(Top, GMap->FloorZ(X + dx, Y + dy));
		const int32 Bm = GMap->BuildingHeightM(X, Y);
		return Top > -1e8f ? Top + (Bm > 0 ? Bm : 4) * 100.f : 1e9f;
	}
	/** Corner stones and seam pilasters: part of the house, registered so that windows, lamps and boards keep off them. */
	bool IsFrame(const FIt& It) { return It.Name == TEXT("quoin") || It.Name == TEXT("seam"); }
	bool IsMount(EKind K) { return K == KLamp || K == KBanner || K == KEmblem || K == KFest; }
	/** Fills the wall-plane fields; false when the box does not sit on a wall face with this outward direction. */
	bool Anchor(FIt& It, const FVector& Out)
	{
		int32 N = 0; float Best = -2.f;
		for (int32 i = 0; i < 4; ++i) { const float D = FVector::DotProduct(Out, Dirs[i]); if (D > Best) { Best = D; N = i; } }
		if (Best < 0.9f) return false;
		const FVector Dn = Dirs[N], T = Tangent(N), C = It.Box.GetCenter(), E = It.Box.GetExtent();
		const float Sign = Dn.X + Dn.Y, Cn = FVector::DotProduct(C, Dn), En = FVector::DotProduct(E, Dn.GetAbs());
		const float Back = Cn - En;                              // along the outward direction
		const float Plane = FMath::RoundToFloat(Back / 100.f) * 100.f;
		const float Off = Back - Plane;
		if (Off < -30.f || Off > 45.f) return false;
		const float L = Plane * Sign;                            // world coordinate of the plane
		const float Uc = FVector::DotProduct(C, T), Ue = FVector::DotProduct(E, T);
		float Um = Uc;
		if (!IsFace(N, L, Um)) { Um = Uc - Ue * 0.8f; if (!IsFace(N, L, Um)) { Um = Uc + Ue * 0.8f; if (!IsFace(N, L, Um)) return false; } }
		It.N = N; It.L = L; It.U0 = Uc - Ue; It.U1 = Uc + Ue; It.Z0 = It.Box.Min.Z; It.Z1 = It.Box.Max.Z; It.Back = Off; It.Depth = Off + 2.f * En;
		It.FaceA = Um; while (It.FaceA > Um - 6000.f && IsFace(N, L, It.FaceA - 10.f)) It.FaceA -= 10.f;
		It.FaceB = Um; while (It.FaceB < Um + 6000.f && IsFace(N, L, It.FaceB + 10.f)) It.FaceB += 10.f;
		// snap the run ends to the cell borders
		It.FaceA = FMath::FloorToFloat(It.FaceA / 100.f) * 100.f; It.FaceB = FMath::CeilToFloat(It.FaceB / 100.f) * 100.f;
		int32 X, Y; const FVector Front = Dn * (L * Sign) + T * Um + Dn * 40.f;
		It.Floor = GMap->WorldToCell(Front, X, Y) ? GMap->FloorZ(X, Y) : It.Z0;
		return true;
	}
	FIt Shifted(const FIt& In, float Du)
	{
		FIt It = In; It.U0 += Du; It.U1 += Du; It.Box = It.Box.ShiftBy(Tangent(In.N) * Du); return It;
	}
	bool SameWall(const FIt& A, const FIt& B) { return A.N == B.N && FMath::Abs(A.L - B.L) < 5.f; }
	bool Overlap(const FIt& A, const FIt& B, float Shrink = 3.f)
	{
		return SameWall(A, B) && A.U0 + Shrink < B.U1 && B.U0 + Shrink < A.U1 && A.Z0 + Shrink < B.Z1 && B.Z0 + Shrink < A.Z1;
	}
	bool OnWindow(const FIt& Small, const FIt& W)
	{
		const float Uc = (Small.U0 + Small.U1) * 0.5f, Zc = (Small.Z0 + Small.Z1) * 0.5f;
		return SameWall(Small, W) && Uc > W.U0 - 20.f && Uc < W.U1 + 20.f && Zc > W.Z0 - 30.f && Zc < W.Z1 + 30.f;
	}
	bool Allowed(const FIt& A, const FIt& B)
	{
		const EKind X = FMath::Min(A.Kind, B.Kind), Y = FMath::Max(A.Kind, B.Kind);
		if (X == KLine || Y == KRope) return true;
		if (IsFrame(A) && IsFrame(B)) return true;
		if ((IsFrame(A) || IsFrame(B)) && (Y == KStruct || Y == KBalcony)) return true;
		if (X == KWindow && Y == KBalcony) return true;                       // a balcony door
		if (A.Name == TEXT("workshopgate") && B.Name.StartsWith(TEXT("gate_"))) return true;
		if (B.Name == TEXT("workshopgate") && A.Name.StartsWith(TEXT("gate_"))) return true;
		if (X == KStruct && Y == KStruct) return true;                        // gates in arches, leaves in arcades
		if (X == KBalcony && Y == KPlant) return true;                        // flower boxes on balconies
		if (X == KPlant && Y == KPlant) return true;                          // climbers into one another
		if (X == KAttach && Y == KAttach) return !(A.Name.StartsWith(TEXT("shutters")) && B.Name.StartsWith(TEXT("shutters")));
		if (X == KStruct && (Y == KAwning || Y == KNoren || Y == KBalcony)) return true;
		if (X == KWindow && Y == KAwning) return true;
		if (Y == KAttach && (X == KWindow || X == KBalcony || X == KStruct)) return true;
		if (X == KBalcony && Y == KAttach) return true;
		return false;
	}
	/** A sign seen from the front: nothing between it and the viewer. */
	const FIt* BlocksSign(const FIt& It)
	{
		for (const FIt& S : GSigns)
		{
			FBox P = S.Box.ExpandBy(FVector(-6.f));
			if (S.N >= 0) { const FVector Far = Dirs[S.N] * (It.Name.StartsWith(TEXT("arch_")) || It.Name.StartsWith(TEXT("bridge_")) ? 260.f : 450.f); P += P.ShiftBy(Far); }
			if (!P.Intersect(It.Box) || (It.Kind == KSign && It.Box.GetCenter().Equals(S.Box.GetCenter(), 30.f))) continue;
			// seen from the front: a flat thing on a side wall only shows its edge and covers nothing
			const FVector In = P.Overlap(It.Box).GetSize(); const float Across = S.N < 0 ? 100.f : FVector::DotProduct(In, Tangent(S.N));
			if (Across > 20.f && In.Z > 8.f) return &S;
		}
		return nullptr;
	}
	/** Why the piece cannot stay here (empty when it can). Items = what else is on the walls. */
	FString Fault(const FIt& It, const TArray<FIt>& Items, int32 Self)
	{
		if (It.Kind != KSign && It.Kind != KLine) if (const FIt* S = BlocksSign(It)) return FString::Printf(TEXT("covers the sign %s"), *S->Name);
		if (It.Kind == KRope)
		{
			if (It.Name.StartsWith(TEXT("Laundry")) || It.Name.StartsWith(TEXT("laundry_")))
				for (const FIt& O : Items) if ((O.Kind == KBalcony || O.Kind == KWindow) && O.Box.ExpandBy(FVector(-4.f)).Intersect(It.Box)) return FString::Printf(TEXT("hangs through %s"), *O.Name);
			return FString();
		}
		if (It.N < 0 || It.Kind == KLine) return FString();
		if (It.U0 < It.FaceA - 3.f || It.U1 > It.FaceB + 3.f) return FString::Printf(TEXT("cut by a corner (%.0f cm past)"), FMath::Max(It.FaceA - It.U0, It.U1 - It.FaceB));
		if (IsFrame(It)) return FString();
		if (IsMount(It.Kind) || It.Kind == KBoard || It.Kind == KWindow)
			for (const float U : { It.U0 + 6.f, It.U1 - 6.f })
			{
				const float T = TopAt(Dirs[It.N] * (It.L * (Dirs[It.N].X + Dirs[It.N].Y) - 20.f) + Tangent(It.N) * U);
				if (It.Z1 > T + 2.f) return FString::Printf(TEXT("stands over the top of the wall (%.0f cm)"), It.Z1 - T);
			}
		if (IsMount(It.Kind))
			for (const FIt& O : Items)
				if (O.Name.StartsWith(TEXT("arch_")) && O.Box.ExpandBy(FVector(6.f, 6.f, 30.f)).Intersect(It.Box)) return TEXT("hangs in front of an arch");
		if (It.Name.StartsWith(TEXT("wall_niche")))   // twins side by side read as a copy
			for (const FIt& O : Items)
				if (O.Name == It.Name && !O.Box.Equals(It.Box, 1.f) && FVector::Dist2D(O.Box.GetCenter(), It.Box.GetCenter()) < 500.f && FMath::Abs(O.Z0 - It.Z0) < 250.f) return TEXT("a second niche within 5 m");
		if (It.Name == TEXT("lan_bracket"))
			for (const FIt& O : Items)
				if (O.Kind == KLamp && !O.Box.Equals(It.Box, 1.f) && SameWall(It, O) && FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) < 300.f && FMath::Abs(It.Z0 - O.Z0) < 150.f) return TEXT("two wall lanterns side by side");
		if (It.Name.StartsWith(TEXT("drain_pipe")))
			for (const FIt& O : Items)
				if (O.Name == It.Name && !O.Box.Equals(It.Box, 1.f) && FVector::Dist2D(O.Box.GetCenter(), It.Box.GetCenter()) < 80.f) return TEXT("two drain pipes in one corner");
		if (It.Kind == KEmblem && It.Name.Contains(TEXT("sign_")))
			for (const FIt& O : Items)
				if (O.Kind == KEmblem && &O != &It && O.Name.Contains(TEXT("sign_")) && !O.Box.Equals(It.Box, 1.f) && SameWall(It, O) && FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) < 700.f && FMath::Abs(It.Z0 - O.Z0) < 250.f) return TEXT("two shop signs side by side");
		if (It.Kind != KStruct && It.Kind != KPlant && It.Z0 < It.Floor - 6.f) return TEXT("sunk into the ground");
		if ((It.Name.StartsWith(TEXT("IvyWall")) || It.Name.StartsWith(TEXT("BougainWall"))) && It.Z0 > It.Floor + 70.f) return TEXT("a climber that grows out of the bare wall");
		if (It.Back > 12.f && It.Kind != KPlant) return FString::Printf(TEXT("floats %.0f cm off the wall"), It.Back);
		if (It.Kind != KPipe && It.Kind != KPilaster && It.Kind != KStruct)
			for (const FIt& O : Items)
				if (O.Kind == KLine && !O.Name.StartsWith(TEXT("string_course")) && SameWall(It, O) && It.U0 < O.U1 && O.U0 < It.U1 && It.Z0 + 4.f < O.Z1 && O.Z0 + 4.f < It.Z1 && O.Depth + 2.f > It.Depth && (O.Z1 < It.Z1 - 3.f || O.Z0 > It.Z0 + 3.f))
					return FString::Printf(TEXT("cut by %s"), *O.Name);
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const FIt& O = Items[i];
			if (i == Self || O.N < 0 || O.Kind == KLine || Allowed(It, O) || !Overlap(It, O, IsMount(It.Kind) && O.Kind <= KAwning ? -6.f : 3.f)) continue;
			// a window unit: the pieces of one window are not a collision
			if (It.Kind == KWindow && O.Kind == KWindow && It.Name != O.Name) { if (FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) < 30.f && FMath::Abs(It.Z0 - O.Z0) < 40.f) continue; }
			if (It.Kind == KPlant && It.Name.StartsWith(TEXT("FlowerBox")) && O.Kind == KWindow && OnWindow(It, O)) continue;
			if (It.Kind == KWindow && O.Name.StartsWith(TEXT("FlowerBox")) && OnWindow(O, It)) continue;
			if (O.Kind == KAttach && It.Name.StartsWith(TEXT("FlowerBox"))) continue;
			if (It.Kind == KAttach && O.Name.StartsWith(TEXT("FlowerBox"))) continue;
			return FString::Printf(TEXT("overlaps %s"), *O.Name);
		}
		// support
		if (It.Name.StartsWith(TEXT("FlowerBox")))
		{
			for (const FIt& O : Items)
				if (O.Kind == KWindow && !O.Name.StartsWith(TEXT("window_c")) && !O.Name.StartsWith(TEXT("window_e")) && SameWall(It, O) && FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) < 70.f && O.Z0 > It.Z0 - 25.f && O.Z0 < It.Z1 + 15.f) return FString();
			return TEXT("flower box without a rectangular window");
		}
		if (It.Kind == KBalcony)
		{
			for (const FIt& O : Items)
				if ((O.Kind == KWindow || O.Kind == KStruct) && SameWall(It, O) && FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) < 140.f && O.Z0 > It.Z0 && O.Z0 < It.Z0 + 130.f && O.Z1 > It.Z1 + 10.f) return FString();
			return TEXT("balcony without a door behind it");
		}
		if (It.Kind == KNoren)
		{
			for (const FIt& O : Items)
				if ((O.Kind == KStruct || O.Name == TEXT("workshopgate")) && SameWall(It, O) && FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) < 120.f && O.Z1 > It.Z0 - 40.f && O.Z0 < It.Z0 - 60.f) return FString();
			return TEXT("door curtain without a door");
		}
		if (It.Kind == KAwning)
		{
			for (const FIt& O : Items)
				if ((O.Kind == KStruct || O.Kind == KWindow) && SameWall(It, O) && It.U0 < O.U1 - 30.f && O.U0 < It.U1 - 30.f && O.Z1 < It.Z1 + 20.f && O.Z1 > It.Z0 - 140.f) return FString();
			return TEXT("awning over nothing");
		}
		if (It.Kind == KPipe && It.Name.StartsWith(TEXT("drain_pipe")))
		{
			for (const FIt& O : Items) if (O.Kind == KLine && SameWall(It, O) && It.U0 < O.U1 && O.U0 < It.U1 && It.Z1 > O.Z0 - 20.f && It.Z1 < O.Z1 + 25.f) return FString();
			return TEXT("pipe ends in the middle of the wall");
		}
		if (It.Kind == KPilaster)
		{
			bool bTop = false, bBase = It.Z0 - It.Floor < 30.f;
			for (const FIt& O : Items)
			{
				if (O.Kind != KLine || !SameWall(It, O) || !(It.U0 < O.U1 + 30.f && O.U0 < It.U1 + 30.f)) continue;
				bTop |= It.Z1 > O.Z0 - 25.f && It.Z1 < O.Z1 + 25.f;
				bBase |= It.Z0 > O.Z0 - 25.f && It.Z0 < O.Z1 + 25.f;
			}
			if (!bTop || !bBase) return FString::Printf(TEXT("stump: %s"), bTop ? TEXT("base in the air") : TEXT("top ends on bare wall"));
		}
		return FString();
	}
	/** A pot or a tuft must stand on something: the ground, a balcony or a window sill. */
	bool Hanging(const FBox& Box)
	{
		int32 X, Y; const FVector C = Box.GetCenter();
		if (!GMap->WorldToCell(C, X, Y)) return false;
		const char Ch = GMap->GetCell(X, Y);
		if (Ch != '.' && Ch != 'A' && Ch != 'B' && Ch != 'T' && Ch != 'D') return false;
		if (Box.Min.Z < GMap->FloorZ(X, Y) + 40.f) return false;
		for (const FIt& O : GItems)
			if ((O.Kind == KBalcony || O.Kind == KWindow) && O.Box.ExpandBy(FVector(8.f, 8.f, 0.f)).Intersect(FBox(FVector(Box.Min.X, Box.Min.Y, Box.Min.Z - 15.f), FVector(Box.Max.X, Box.Max.Y, Box.Min.Z + 5.f)))) return false;
		return true;
	}
	/** A wall-mounted piece that no grid face took: is there a fixed wall (not a breakable one), a house front, an arch or a balcony behind it? */
	bool NeedsWall(EKind K) { return K == KLamp || K == KBanner || K == KEmblem || K == KFest || K == KBoard || K == KPlant || K == KAttach || K == KAwning || K == KPipe || K == KPilaster || K == KWindow; }
	bool Supported(const FIt& It)
	{
		const FVector C = It.Box.GetCenter();
		for (const FVector& P : { FVector(It.Box.Min.X - 10.f, C.Y, C.Z), FVector(It.Box.Max.X + 10.f, C.Y, C.Z), FVector(C.X, It.Box.Min.Y - 10.f, C.Z), FVector(C.X, It.Box.Max.Y + 10.f, C.Z) })
			if (Cell(P) == '#') return true;
		const FBox B = It.Box.ExpandBy(FVector(8.f));
		for (const FBox& O : GBacking) if (O.Intersect(B)) return true;
		for (const FIt& O : GItems) if ((O.Kind == KStruct || O.Kind == KBalcony) && !(IsMount(It.Kind) && (O.Name.StartsWith(TEXT("arch_")) || O.Name.StartsWith(TEXT("bridge_")))) && !O.Box.Equals(It.Box, 1.f) && O.Box.Intersect(B)) return true;
		return false;
	}
	/** Two medallions with the same letter next to each other on one wall read as a copy. */
	bool Twin(const FIt& A, const FIt& B)
	{
		return A.Kind == KSign && B.Kind == KSign && A.N >= 0 && A.Name == B.Name && A.Name.StartsWith(TEXT("wall_letter")) && SameWall(A, B) && FMath::Abs((A.U0 + A.U1) - (B.U0 + B.U1)) < 800.f;
	}
	bool Drop(const FIt& It, const FString& Why)
	{
		++GDrop; ++GDropBy.FindOrAdd(FString(KindName[It.Kind]));
		const FVector C = It.Box.GetCenter();
		UE_LOG(LogTemp, Verbose, TEXT("OPWALLFIX drop %s at %.0f,%.0f,%.0f: %s"), *It.Name, C.X, C.Y, C.Z, *Why);
		return false;
	}
}

namespace OPWall
{
	void AddBacking(const FBox& Box) { GBacking.Add(Box); }
	void Reset() { GBacking.Reset(); GItems.Reset(); GSigns.Reset(); GFixed.Reset(); GMap = nullptr; GDrop = GMoved = 0; GDropBy.Reset(); }

	void AddSign(const FBox& Box, const FVector& Nrm)
	{
		FIt S; S.Name = FString::Printf(TEXT("arrow%d"), GSigns.Num()); S.Kind = KSign; S.Box = Box;
		for (int32 i = 0; i < 4; ++i) if (FVector::DotProduct(Nrm, Dirs[i]) > 0.9f) S.N = i;
		GSigns.Add(S);
	}

	void AddFixed(const FBox& Box, const FVector& Nrm, const TCHAR* Name)
	{
		FIt S; S.Name = Name; S.Kind = KMural; S.Box = Box;
		for (int32 i = 0; i < 4; ++i) if (FVector::DotProduct(Nrm, Dirs[i]) > 0.9f) S.N = i;
		GFixed.Add(S);
	}

	void Begin(AOPMap* Map)
	{
		GMap = Map; GFix = !FParse::Param(FCommandLine::Get(), TEXT("OPNoWallFix"));
		for (FIt& S : GFixed) { const FBox B = S.Box; if (S.N >= 0 && Anchor(S, Dirs[S.N])) GItems.Add(S); S.Box = B; }
		for (FIt& S : GSigns)
		{
			const FBox B = S.Box; const FVector Out = S.N >= 0 ? Dirs[S.N] : FVector(1, 0, 0);
			if (Anchor(S, Out)) GItems.Add(S);
			S.Box = B;
		}
	}

	int32 Priority(const FString& Name)
	{
		const EKind K = KindOf(Name);
		if (Name.StartsWith(TEXT("arch_")) || Name.StartsWith(TEXT("bridge_"))) return (int32)KLine;   // arches before the signs: a sign gives way to an arch in front of it
		return K == KNone ? -1 : (K == KNever ? 0 : (int32)K);
	}

	bool Claim(const FString& Name, const FBox& Box, const FVector& Out, FVector& Move, float& ScaleZ)
	{
		Move = FVector::ZeroVector; ScaleZ = 1.f;
		const EKind K = KindOf(Name);
		if (GMap && K == KNone && FParse::Param(FCommandLine::Get(), TEXT("OPWallDump"))) UE_LOG(LogTemp, Display, TEXT("OPWALLIT %s none n-1 %.0f %.0f %.0f %.0f %.0f %.0f"), *Name, Box.Min.X, Box.Min.Y, Box.Min.Z, Box.Max.X, Box.Max.Y, Box.Max.Z);
		if (!GMap) return true;
		if (K == KNone)                          // pots and flowers on ledges still may not stand in front of a sign
		{
			FIt P; P.Name = Name; P.Box = Box;
			if (GFix && (Name.StartsWith(TEXT("PotPlant")) || Name.StartsWith(TEXT("WallFlowers"))))
			{
				if (BlocksSign(P)) return Drop(P, TEXT("covers a sign"));
				if (Hanging(Box)) return Drop(P, TEXT("a pot in the air"));
				if (Name.StartsWith(TEXT("WallFlowers")) && GItems.ContainsByPredicate([&](const FIt& O) { return (O.Name.StartsWith(TEXT("door_")) || O.Name.StartsWith(TEXT("shopfront")) || O.Name.StartsWith(TEXT("gate_"))) && O.Box.ExpandBy(FVector(15.f, 15.f, 10.f)).Intersect(Box); }))
					return Drop(P, TEXT("grows on a doorstep"));
			}
			return true;
		}
		FIt It; It.Name = Name; It.Kind = K; It.Box = Box;
		if (K == KNever)
		{
			if (GFix) return Drop(It, TEXT("this piece is not used any more"));
			It.Kind = KNever;
		}
		const bool bAnchored = K != KRope && !Name.StartsWith(TEXT("bridge_")) && Anchor(It, Out);
		if (GFix && K == KSign && bAnchored)     // a medallion near a corner moves onto the wall
		{
			const float Du = It.U0 < It.FaceA ? It.FaceA - It.U0 : (It.U1 > It.FaceB ? It.FaceB - It.U1 : 0.f);
			if (Du != 0.f) { It = Shifted(It, Du); Move = Tangent(It.N) * Du; ++GMoved; }
			for (const FIt& O : GItems)          // and off the corner stones
			{
				if (!IsFrame(O) || !Overlap(It, O)) continue;
				const float D2 = It.U0 + It.U1 < O.U0 + O.U1 ? O.U0 - It.U1 - 2.f : O.U1 - It.U0 + 2.f;
				const FIt M = Shifted(It, D2); bool bFree = M.U0 >= M.FaceA && M.U1 <= M.FaceB;
				for (const FIt& Q : GItems) bFree &= !(IsFrame(Q) || Q.Kind == KSign) || !Overlap(M, Q);
				if (bFree) { It = M; Move += Tangent(It.N) * D2; ++GMoved; break; }
			}
		}
		if (K == KSign)                      // every medallion counts, also one on a face the grid does not know
			{
				FIt S = It;
				if (!bAnchored) for (int32 i = 0; i < 4; ++i) if (FVector::DotProduct(Out, Dirs[i]) > 0.9f) S.N = i;
				GSigns.Add(S);
			}
		if (GFix && K == KSign)                 // a medallion behind an arch is not read: the painted arrow carries the direction there
			for (const FIt& O : GItems)
				if (O.Name.StartsWith(TEXT("arch_")) && bAnchored && O.Box.Intersect(FBox(Box) += Box.ShiftBy(Dirs[It.N] * 220.f))) { GSigns.Pop(); return Drop(It, TEXT("behind an arch")); }
		if (GFix && K == KMural && bAnchored)   // a painting stays whole below the eaves
		{
			float Down = 0.f;
			for (const FIt& O : GItems)
				if (O.Kind == KLine && SameWall(It, O) && It.U0 < O.U1 && O.U0 < It.U1 && O.Z0 > (It.Z0 + It.Z1) * 0.5f && O.Z0 < It.Z1 - 2.f) Down = FMath::Max(Down, It.Z1 - O.Z0 + 2.f);
			if (Down > 0.f && It.Z0 - Down > It.Floor + 40.f) { Move.Z = -Down; It.Z0 -= Down; It.Z1 -= Down; It.Box = It.Box.ShiftBy(Move); ++GMoved; }
		}
		if (!GFix || K == KLine || K == KSign || K == KMural) { GItems.Add(It); return true; }
		if (K == KStruct)                       // doors, gates and arches are the building: they stay unless a sign is painted there
		{
			if (bAnchored) if (const FIt* S = BlocksSign(It)) if (!Name.StartsWith(TEXT("arch_"))) return Drop(It, TEXT("covers a sign"));
			if (bAnchored && (Name.StartsWith(TEXT("door_")) || Name.StartsWith(TEXT("shopfront"))))
				for (const FIt& O : GItems) if (O.Kind == KMural && !IsFrame(O) && Overlap(It, O)) return Drop(It, TEXT("over a painting"));
			if (bAnchored && Name.StartsWith(TEXT("door_")) && (It.U0 < It.FaceA - 3.f || It.U1 > It.FaceB + 3.f)) return Drop(It, TEXT("cut by a corner"));
			if (Name.StartsWith(TEXT("door_")))   // an arch that springs from the wall right over the door cuts its frame
				for (const FIt& O : GItems) if ((O.Name.StartsWith(TEXT("arch_")) || O.Name.StartsWith(TEXT("bridge_"))) && !(bAnchored && O.N >= 0 && FMath::Abs(FVector::DotProduct(Dirs[O.N], Dirs[It.N])) > 0.5f) && O.Box.ExpandBy(FVector(-8.f)).Intersect(It.Box)) return Drop(It, TEXT("under the foot of an arch"));
			GItems.Add(It); return true;
		}
		if (K == KRope)
		{
			const FString Why = Fault(It, GItems, -1);
			if (!Why.IsEmpty()) return Drop(It, Why);
			GItems.Add(It); return true;
		}
		if (!bAnchored)
		{
			if (BlocksSign(It)) return Drop(It, TEXT("covers a sign"));
			if (NeedsWall(K) && !Supported(It)) return Drop(It, TEXT("no wall behind it"));
			for (int32 i = 0; i < 4; ++i)
			{
				int32 X, Y;
				if (NeedsWall(K) && K != KPlant && FVector::DotProduct(Out, Dirs[i]) > 0.9f && GMap->WorldToCell(It.Box.GetCenter() - Dirs[i] * (FVector::DotProduct(It.Box.GetExtent(), Dirs[i].GetAbs()) + 15.f), X, Y) && GMap->IsCutCell(X, Y)) return Drop(It, TEXT("on a chamfered corner"));
			}
			GItems.Add(It); return true;
		}

		if (K == KAttach)                       // shutters, curtains and bars follow their window; one pair of shutters per window
		{
			bool bHasWindow = false;
			for (const FIt& O : GItems)
			{
				if (O.Kind == KWindow && OnWindow(It, O)) bHasWindow = true;
				if (O.Kind == KAttach && Name.StartsWith(TEXT("shutters")) && O.Name.StartsWith(TEXT("shutters")) && Overlap(It, O, 25.f)) return Drop(It, TEXT("second pair of shutters on one window"));
			}
			if (!bHasWindow) return Drop(It, TEXT("shutters or curtain without a window"));
		}
		if (K == KPipe && Name.StartsWith(TEXT("drain_pipe")))
		{
			float Eave = 1e9f;
			for (const FIt& O : GItems) if (O.Kind == KLine && SameWall(It, O) && It.U0 < O.U1 && O.U0 < It.U1 && O.Z0 > It.Z1 - 40.f && O.Z1 - O.Z0 > 20.f) Eave = FMath::Min(Eave, O.Z0);
			if (Eave > 1e8f || Eave - It.Z0 > 900.f) return Drop(It, TEXT("no eaves to run from"));
			const float NewTop = Eave + 6.f, H = It.Z1 - It.Z0;
			if (H > 1.f && NewTop > It.Z1) { ScaleZ = (NewTop - It.Z0) / H; It.Z1 = NewTop; It.Box.Max.Z = NewTop; }
		}
		FString Why = Fault(It, GItems, -1);
		if (Why.IsEmpty() && Name.StartsWith(TEXT("FlowerBox")))      // stands on the sill of its window, never in the air in front of it
			for (const FIt& O : GItems)
			{
				if (O.Kind != KWindow || O.Name.StartsWith(TEXT("window_c")) || O.Name.StartsWith(TEXT("window_e")) || !SameWall(It, O) || FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) >= 70.f || O.Z0 <= It.Z0 - 25.f || O.Z0 >= It.Z1 + 15.f) continue;
				const float Foot = It.Z0 + (It.Z1 - It.Z0) * 0.408f, Dz = O.Z0 + 12.f - Foot;      // the leaves hang below the foot of the box; the sill top is 12 cm above the bottom of the window
				It.Z0 += Dz; It.Z1 += Dz; It.Box = It.Box.ShiftBy(FVector(0.f, 0.f, Dz)); Move.Z += Dz;
				Why = Fault(It, GItems, -1); break;
			}
		if (Why.IsEmpty())
		{
			if (K == KNoren)                    // the cloth hangs in front of the stones of the door frame
				for (const FIt& O : GItems)
				{
					if (O.Kind != KStruct || !O.Name.StartsWith(TEXT("door_")) || !SameWall(It, O) || FMath::Abs((It.U0 + It.U1) - (O.U0 + O.U1)) > 120.f || O.Z1 < It.Z0 - 40.f || O.Z0 > It.Z0) continue;
					const float Du = FMath::Max(It.FaceA - It.U0, FMath::Min(It.FaceB - It.U1, ((O.U0 + O.U1) - (It.U0 + It.U1)) * 0.5f));
					It = Shifted(It, Du); Move = Tangent(It.N) * Du;      // centred on its door
					if (Overlap(It, O)) Move += Dirs[It.N] * FMath::Clamp(O.Depth + 0.5f - It.Back, 0.f, 14.f);
					break;
				}
			GItems.Add(It); return true;
		}
		const bool bMovable = K == KLamp || K == KBanner || K == KEmblem || K == KFest || K == KBoard || K == KPipe || (K == KPlant && !Name.StartsWith(TEXT("FlowerBox")));
		if (bMovable)
		{
			const float Reach = K == KPipe ? 120.f : 260.f;
			for (float Step = 20.f; Step <= Reach; Step += 20.f)
				for (const float Du : { Step, -Step })
				{
					const FIt M = Shifted(It, Du);
					if (M.U0 < M.FaceA || M.U1 > M.FaceB || !Fault(M, GItems, -1).IsEmpty()) continue;
					Move = Tangent(It.N) * Du; ++GMoved;
					UE_LOG(LogTemp, Verbose, TEXT("OPWALLFIX move %s at %.0f,%.0f,%.0f by %.0f: %s"), *Name, Box.GetCenter().X, Box.GetCenter().Y, Box.GetCenter().Z, Du, *Why);
					GItems.Add(M); return true;
				}
		}
		return Drop(It, Why);
	}

	void ForEachSign(TFunctionRef<void(const FVector&, const FVector&, float, float, float)> Fn)
	{
		for (const FIt& S : GSigns)
		{
			if (S.N < 0) continue;
			const FVector N = Dirs[S.N], C = S.Box.GetCenter(), E = S.Box.GetExtent();
			Fn(C - N * FVector::DotProduct(E, N.GetAbs()), N, FVector::DotProduct(E, Tangent(S.N)), S.Box.Min.Z, S.Box.Max.Z);
		}
	}

	int32 Report()
	{
		if (!GMap || !FParse::Param(FCommandLine::Get(), TEXT("OPWallCheck"))) return -1;
		TMap<FString, int32> By; int32 NBad = 0, NPairs = 0;
		TSet<uint64> Seen;
		auto Say = [&](const FIt& It, const FString& Why)
		{
			const FVector C = It.Box.GetCenter(); int32 X = 0, Y = 0; GMap->WorldToCell(C, X, Y);
			++NBad; FString Kind = Why; int32 Cut; if (Kind.FindChar(TEXT('('), Cut)) Kind.LeftInline(Cut);
			if (Why.StartsWith(TEXT("overlaps"))) Kind = TEXT("overlap"); else if (Why.StartsWith(TEXT("covers the sign"))) Kind = TEXT("covers a sign");
			else if (Why.StartsWith(TEXT("cut by a corner"))) Kind = TEXT("cut by a corner"); else if (Why.StartsWith(TEXT("cut by"))) Kind = TEXT("cut by a cornice or band");
			else if (Why.StartsWith(TEXT("floats"))) Kind = TEXT("floats off the wall"); else if (Why.StartsWith(TEXT("hangs through"))) Kind = TEXT("laundry through a window or balcony");
			++By.FindOrAdd(Kind + TEXT(" / ") + KindName[It.Kind]);
			UE_LOG(LogTemp, Display, TEXT("OPWALL %s | %s | cell %d,%d z %.0f | face %d | %s"), *It.Name, KindName[It.Kind], X, Y, C.Z, It.N, *Why);
		};
		for (int32 i = 0; i < GItems.Num(); ++i)
		{
			const FIt& It = GItems[i];
			if (It.Kind == KSign && It.N >= 0 && (It.U0 < It.FaceA - 3.f || It.U1 > It.FaceB + 3.f)) Say(It, FString::Printf(TEXT("cut by a corner (%.0f cm past)"), FMath::Max(It.FaceA - It.U0, It.U1 - It.FaceB)));
			if (It.Kind == KSign) for (int32 j = 0; j < i; ++j) if (Twin(It, GItems[j])) { Say(It, TEXT("same site letter twice on one wall")); break; }
			if (It.Kind == KLine || It.Kind == KSign || IsFrame(It)) continue;
			if (It.N < 0 && NeedsWall(It.Kind) && !Supported(It)) { Say(It, TEXT("no wall behind it")); continue; }
			if (It.Kind == KNever) { Say(It, TEXT("piece that reads as an error (blade awning, empty bracket, stump)")); continue; }
			if (It.Kind == KAttach && It.Name.StartsWith(TEXT("shutters")))
				for (int32 j = 0; j < i; ++j) if (GItems[j].Kind == KAttach && GItems[j].Name.StartsWith(TEXT("shutters")) && Overlap(It, GItems[j], 25.f)) { Say(It, TEXT("second pair of shutters on one window")); break; }
			// an overlapping pair is one fault: reported by the lower priority piece
			FIt Probe = It;
			TArray<FIt> Above; Above.Reserve(GItems.Num());
			for (int32 j = 0; j < GItems.Num(); ++j) if (j != i && (GItems[j].Kind < It.Kind || (GItems[j].Kind == It.Kind && j < i) || GItems[j].Kind == KLine)) Above.Add(GItems[j]);
			FString Why = Fault(Probe, Above, -1);
			// support may come from a lower priority piece: check again against everything
			if (Why.StartsWith(TEXT("flower box")) || Why.StartsWith(TEXT("awning over")) || Why.StartsWith(TEXT("pipe ends")) || Why.StartsWith(TEXT("stump"))) Why = Fault(Probe, GItems, i);
			if (!Why.IsEmpty()) Say(It, Why);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("OPWallDump")))
			for (const FIt& It : GItems) UE_LOG(LogTemp, Display, TEXT("OPWALLIT %s %s n%d %.0f %.0f %.0f %.0f %.0f %.0f"), *It.Name, KindName[It.Kind], It.N, It.Box.Min.X, It.Box.Min.Y, It.Box.Min.Z, It.Box.Max.X, It.Box.Max.Y, It.Box.Max.Z);
		By.ValueSort([](int32 A, int32 B) { return A > B; });
		for (const auto& P : By) UE_LOG(LogTemp, Display, TEXT("OPWALLSUM %d x %s"), P.Value, *P.Key);
		for (const auto& P : GDropBy) UE_LOG(LogTemp, Display, TEXT("OPWALLDROPPED %d %s"), P.Value, *P.Key);
		UE_LOG(LogTemp, Display, TEXT("OPWALLCHECK %d pieces on walls, %d signs, moved %d, dropped %d, faults %d => %s"), GItems.Num(), GSigns.Num(), GMoved, GDrop, NBad, NBad ? TEXT("FAIL") : TEXT("PASS"));
		return NBad;
	}
}
