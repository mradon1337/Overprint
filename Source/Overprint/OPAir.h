#pragma once
#include "CoreMinimal.h"
class AOPMap; class AActor; class USceneComponent;

/** Air and water of the festival night. Glow round the paper lanterns and faint warm haze over the streets: additive camera-facing cards, all above head height,
 *  no light, no tick, no shadow. The well water mirrors a small map of its surroundings (sky, moon, house fronts, lanterns) that is painted once at load. */
namespace OPAir
{
	void Build(AActor* Owner, USceneComponent* Root, AOPMap* Map);
	/** 0 = nothing (Low), 1 = lantern glow, 2 = glow and haze. */
	void SetLevel(int32 Level);
	/** Map editor: glow and haze again after lanterns or lights were moved. */
	void Refresh(AOPMap* Map);
	/** A glow card stands within 5 cm of P (tests). */
	bool HasGlowAt(const FVector& P);
}
