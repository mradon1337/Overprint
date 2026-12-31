#pragma once
#include "CoreMinimal.h"
class AOPMap;
struct FOPMapSlot;

/** Which model stands on a cover cell (looks only; collision and the grid are the map's). Deterministic, so every user of it agrees. */
namespace OPCover
{
	enum class EKind : uint8
	{
		Crate,    // the plain plank crate of the kit (about a third of the cover)
		One,      // a 1 m piece on this level of this cell
		Tall,     // a 2 m piece: placed on level 0, level 1 draws nothing
		Big,      // a 1x2 x 2 m landmark: placed once, on the first of its two cells
		Covered   // already drawn by a Tall or Big piece
	};
	struct FChoice { EKind Kind = EKind::Crate; FName Piece; float Yaw = 0.f; FVector Offset = FVector::ZeroVector; };

	/** Cell (X, Y), level 0 = on the floor, 1 = the second metre. Tag = the prop slot's tag (crate, crate2, cart, barrels, tent). */
	FChoice Choose(const AOPMap* Map, int32 X, int32 Y, int32 Level, const FString& Tag);
	/** The cover cell (c, C) a tree slot grows from: its own or a neighbour. False when there is none: no tree. */
	bool TreeCell(const AOPMap* Map, const FOPMapSlot& Tree, int32& X, int32& Y);
	/** True when a tree grows on this cover cell: it is drawn as a planter, whatever prop it carries. */
	bool HasTree(const AOPMap* Map, int32 X, int32 Y);
	/** True when the crate standing at this world position (its bottom centre) is a plain one (cloths and seals may go on it). */
	bool IsPlainCrate(const AOPMap* Map, const FVector& Bottom);
}
