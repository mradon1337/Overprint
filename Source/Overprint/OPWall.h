#pragma once
#include "CoreMinimal.h"
class AOPMap;

/** One registry of everything mounted on a wall, filled by every layer (facades, landmarks, scenes, greenery, lanterns).
 *  Each piece claims its real rectangle in the wall plane; a lower priority piece that collides moves along the wall or is dropped.
 *  -OPNoWallFix keeps everything where it was put; -OPWallCheck lists every remaining fault and ends PASS or FAIL. */
namespace OPWall
{
	/** Forget everything (also the signs). Claims are accepted unchanged until Begin. */
	void Reset();
	void AddBacking(const FBox& Box);
	/** A painted arrow or site sign: fixed, nothing may stand on it or in front of it. */
	void AddSign(const FBox& Box, const FVector& Nrm);
	/** A thing built from plain blocks (boards, gate frames, shelves): fixed, others keep clear of it. */
	void AddFixed(const FBox& Box, const FVector& Nrm, const TCHAR* Name);
	/** Starts resolving. */
	void Begin(AOPMap* Map);
	/** Order in which pieces of one layer must claim (lower first); -1 for names that are not wall pieces. */
	int32 Priority(const FString& Name);
	/** False: do not draw the piece. Move is added to its position, ScaleZ multiplies its height (drain pipes are stretched to the eaves). */
	bool Claim(const FString& Name, const FBox& Box, const FVector& Out, FVector& Move, float& ScaleZ);
	/** Every registered sign: centre on the wall, out of the wall, half width, bottom and top (world). */
	void ForEachSign(TFunctionRef<void(const FVector&, const FVector&, float, float, float)> Fn);
	/** -OPWallCheck: writes OPWALL lines and returns the number of faults; -1 when the switch is absent. */
	int32 Report();
}
