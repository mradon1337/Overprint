#pragma once
#include "CoreMinimal.h"
class AOPMap; class AActor; class USceneComponent; struct FOPMapCam;

/** Dresses the bare map (grid + slots from OPMap) as a mediterranean old town: facades, roofs, props, floors, signs.
 *  Pure decoration (instanced meshes, no collision, no tick). Deterministic: no randomness except fixed hashes. See Docs/stan/ubranie.md. */
namespace OPDress
{
	/** Builds everything and creates the instanced components under Root. Returns true when it replaced the simple crates and site letters of OPEnv.
	 *  -OPNoDress skips it (before/after pictures). */
	bool Build(AActor* Owner, USceneComponent* Root, AOPMap* Map);
	/** Environment detail level: 2 all, 1 without the smallest parts, 0 only the parts that carry orientation (never cover). */
	void SetDetailLevel(int32 Level);
	/** Average painted wall / floor colour of an area for the bounce light (false when the dressing is off). */
	bool AreaAlbedo(FName Area, FLinearColor& Wall, FLinearColor& Floor);
	/** What the feet are on in this area (ascii key), for the footsteps: 0 paving, 1 slabs and concrete, 2 planks. */
	uint8 StepFloor(FName AreaKey);
	/** Fixed eye-height views of the big map for comparable before/after pictures (appended to the layout cameras by -OPTour). */
	void AppendTourViews(AOPMap* Map, TArray<FOPMapCam>& Views);
}
