#pragma once
// OPDressDetail: the detail layer of the town (branch `detale`): facade composition, wall furniture, floor wear, contact zone. Pure decoration, no collision, no tick.
// One call per facade unit from OPDr::DressUnit (before the openings are placed) and one for the floors from OPDress::Build. -OPNoDetail switches it off.
#include "CoreMinimal.h"
#include "OPDressInternal.h"

namespace OPDressDetail
{
	bool Enabled();
	/** Upper windows that must not be placed (a bay or a gallery takes their place). */
	struct FPlan
	{
		TArray<FVector2D> NoUpperWin;
		bool Blocked(float U) const { for (const FVector2D& R : NoUpperWin) if (U > R.X && U < R.Y) return true; return false; }
	};
	FPlan Unit(OPDr::FCtx& C, int32 Idx, const OPDr::FFace& F, float U0, float U1, float Base, float T, int32 Depth, const OPDr::FEnd& EL, const OPDr::FEnd& ER, int32 Unit, bool bLow, bool bAwn, bool bHasBalc);
	void Floor(OPDr::FCtx& C);
	/** hand-placed scenes from OPDressScenes.inc (cell coordinates); kit pieces go to the dressing, nature pieces to GSceneNat (read by OPDressNature) */
	void Scenes(OPDr::FCtx& C);
	struct FSceneNat { FString Name; FVector Pos; float Yaw; FVector Sc; int32 Var; uint8 Cls; uint8 Kind; };
	extern TArray<FSceneNat> GSceneNat;
	extern TArray<FBox> GMurals;   // painted wall areas: no window boxes or climbing plants over them
	/** depth / height rules for the scene pieces (called from -OPDressCheck); returns the number of violations */
	int32 SceneCheck(AOPMap* M);
	/** the painted dado bands asked for by the scenes, placed once the walls are resolved */
	void Bands(AOPMap* M);
	/** pitched roof of a house run: dormers and an aerial on the ridge (R slopes, ridge at V = 30 - 176.6 R) */
	void Roof(OPDr::FCtx& C, int32 Idx, const OPDr::FFace& F, float RU0, float RU1, float T, int32 R, uint32 Hs);
	/** Largest depth (cm) a piece may stand out of a wall below 2.2 m in -OPDressCheck (15 cm for everything else). */
	float AllowedDepth(const FString& Piece);
	bool IsDetailPiece(const FString& Piece);
}
