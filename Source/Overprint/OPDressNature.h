#pragma once
#include "CoreMinimal.h"
class AOPMap; class AActor; class USceneComponent;

/** Greenery, hanging life and the skyline of the big map, placed from the dressing slots by fixed rules (see Docs/stan/zielen.md).
 *  One call from OPDress::Build (after the facades). Pure decoration: instanced meshes in chunks, no collision, no tick, fixed hashes only.
 *  Flags: -OPNoNature (no greenery), -OPNoSky (no skyline), -OPDressCheck (also runs the gameplay fairness check of the greenery and logs OPNATCHECK lines). */
namespace OPDressNature
{
	/** Builds greenery + skyline under Root. Always returns true. */
	bool Build(AActor* Owner, USceneComponent* Root, AOPMap* Map);
	/** Environment detail (setting "Szczegoly otoczenia"): 2 all, 1 without the small plants, 0 no plants at all (skyline stays at >= 1). */
	void SetDetailLevel(int32 Level);
}
