#include "OPCover.h"
#include "OPMap.h"
#include "OPMapRemap.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	uint32 Mix(uint32 A, uint32 B, uint32 C) { uint32 H = A * 73856093u ^ B * 19349663u ^ C * 83492791u; H ^= H >> 13; H *= 0x5bd1e995u; return H ^ (H >> 15); }

	enum class EZone : uint8 { Festival, Harbour, Market, Carts };
	EZone ZoneOf(const FString& A)
	{
		if (A == TEXT("site_a") || A == TEXT("dziedziniec") || A == TEXT("heaven") || A == TEXT("tunel_a") || A == TEXT("a_long") || A == TEXT("a_short") || A == TEXT("ogrod")) return EZone::Festival;
		if (A == TEXT("targ") || A == TEXT("rynek") || A == TEXT("zaulek") || A == TEXT("plac") || A == TEXT("kantor") || A == TEXT("sklep")) return EZone::Market;
		if (A == TEXT("baza") || A.StartsWith(TEXT("podworze")) || A == TEXT("pasaz_a") || A == TEXT("garaz") || A == TEXT("przejazd")) return EZone::Carts;
		return EZone::Harbour;
	}

	// hand-placed landmarks and accents, in layout 1 cells (OPMapRemap). Big pieces cover (X, Y) and the next cell towards +Y (bAlongX: +X); Tall pieces one cell.
	struct FSpot { int32 X, Y; const TCHAR* Piece; bool bBig; bool bAlongX; };
	const FSpot Spots[] = {
		{ 80, 19, TEXT("cv_drum"), true, false },     // site A: the great drum
		{ 86, 26, TEXT("cv_float"), true, true },     // site A: the float
		{ 77, 12, TEXT("cv_rack"), false, false }, { 77, 13, TEXT("cv_rack"), false, false }, { 84, 12, TEXT("cv_rack"), false, false },
		{ 57, 15, TEXT("cv_rack"), false, false },
		{ 82, 82, TEXT("cv_anchor"), true, false },   // site B: the anchor cargo by the well
		{ 20, 24, TEXT("cv_cabinet"), false, false }, // market: the merchant's cabinet
	};
	const FSpot* SpotAt(int32 X, int32 Y, bool& bSecond)
	{
		bSecond = false;
		for (const FSpot& S : Spots)
		{
			const int32 Sx = (int32)OPMapRemap::X(S.X + 0.5f), Sy = (int32)OPMapRemap::Y(S.Y + 0.5f);
			if (Sx == X && Sy == Y) return &S;
			if (S.bBig && X == Sx + (S.bAlongX ? 1 : 0) && Y == Sy + (S.bAlongX ? 0 : 1)) { bSecond = true; return &S; }
		}
		return nullptr;
	}
}

namespace OPCover
{
	bool TreeCell(const AOPMap* Map, const FOPMapSlot& Tree, int32& X, int32& Y)
	{
		int32 X0, Y0; if (!Map || !Map->WorldToCell(Tree.Loc, X0, Y0)) return false;
		for (int32 r = 0; r <= 1; ++r) for (int32 dy = -r; dy <= r; ++dy) for (int32 dx = -r; dx <= r; ++dx)
		{
			const char Ch = Map->GetCell(X0 + dx, Y0 + dy);
			if (Ch == 'c' || Ch == 'C') { X = X0 + dx; Y = Y0 + dy; return true; }
		}
		return false;
	}

	bool HasTree(const AOPMap* Map, int32 X, int32 Y)
	{
		int32 Tx, Ty;
		if (Map) for (const FOPMapSlot& S : Map->GetSlots()) if (S.Kind == TEXT("tree") && TreeCell(Map, S, Tx, Ty) && Tx == X && Ty == Y) return true;
		return false;
	}

	FChoice Choose(const AOPMap* Map, int32 X, int32 Y, int32 Level, const FString& Tag)
	{
		FChoice R;
		if (!Map || FParse::Param(FCommandLine::Get(), TEXT("OPNoCover"))) return R;   // dev: the old crates, for before / after pictures
		const EZone Z = ZoneOf(AOPMap::AreaKeyById(Map->AreaId(X, Y)).ToString());
		const bool bTwo = Map->GetCell(X, Y) == 'C';
		const uint32 H = Mix(X, Y, 7), HL = Mix(X, Y, 11 + Level);
		R.Yaw = 90.f * (HL % 4);
		bool bSecond = false;
		if (const FSpot* S = SpotAt(X, Y, bSecond))
		{
			if (bSecond || Level > 0) { R.Kind = EKind::Covered; return R; }
			R.Piece = S->Piece;
			R.Kind = S->bBig ? EKind::Big : EKind::Tall;
			R.Yaw = S->bBig ? (S->bAlongX ? 90.f : 0.f) : 90.f * (H % 4);
			if (S->bBig) R.Offset = S->bAlongX ? FVector(50.f, 0.f, 0.f) : FVector(0.f, 50.f, 0.f);
			return R;
		}
		if (Tag == TEXT("cart") && Level == 0) { R.Kind = EKind::One; R.Piece = TEXT("cv_cart"); R.Yaw = 180.f * (H % 2); return R; }
		// 2 m columns: some are one tall piece
		if (bTwo && (H % 3) == 0 && (Z == EZone::Festival || Z == EZone::Market))
		{
			if (Level > 0) { R.Kind = EKind::Covered; return R; }
			R.Kind = EKind::Tall; R.Piece = Z == EZone::Festival ? TEXT("cv_rack") : TEXT("cv_cabinet"); R.Yaw = 90.f * (H % 4);
			return R;
		}
		// about a third stays a plain crate: a fixed pattern over cells and levels, so neighbours differ
		if ((uint32)(X + 2 * Y + Level) % 3u == 0u) return R;
		static const TCHAR* const Set[4][3] = {
			{ TEXT("cv_chest"), TEXT("cv_bales"), TEXT("cv_tea") },        // festival being set up
			{ TEXT("cv_fish"), TEXT("cv_tea"), TEXT("cv_baskets") },       // harbour goods
			{ TEXT("cv_baskets"), TEXT("cv_bales"), TEXT("cv_chest") },    // merchants' goods
			{ TEXT("cv_cart"), TEXT("cv_tools"), TEXT("cv_tools") } };     // carts and tools
		int32 I = (int32)((uint32)(X * 2 + Y + Level * 2 + Mix(X / 4, Y / 4, 3)) % 3u);
		R.Kind = EKind::One; R.Piece = Set[(int32)Z][I];
		if (Level > 0 && R.Piece == FName(TEXT("cv_cart"))) R.Piece = TEXT("cv_baskets");   // no cart on top of anything
		return R;
	}

	bool IsPlainCrate(const AOPMap* Map, const FVector& Bottom)
	{
		int32 X, Y; if (!Map || !Map->WorldToCell(Bottom, X, Y)) return true;
		if (HasTree(Map, X, Y)) return false;   // a planter stands there
		const int32 Level = FMath::Clamp(FMath::RoundToInt((Bottom.Z - Map->FloorZ(X, Y)) / 100.f), 0, 1);
		return Choose(Map, X, Y, Level, TEXT("crate")).Kind == EKind::Crate;
	}
}
