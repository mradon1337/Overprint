#pragma once
#include "CoreMinimal.h"

/** Faction glow colours of the style "Noc lampionow" (linear). The viewer decides: an enemy is always magenta, an ally always cyan.
 *  Local copy on purpose: OPVisuals.h is being changed on branch `styl`. When the style constants exist there, use them and delete this file. */
namespace OPFaction
{
	inline const FLinearColor Enemy(1.00f, 0.04f, 0.55f), Ally(0.05f, 0.85f, 1.00f);
	// emissive gain of the glow panels, below the bloom threshold (1.05 luminance) on purpose: no halo that would show somebody behind cover.
	// Magenta is much darker to the eye than cyan at the same value, hence the two numbers.
	constexpr float EnemyGlow = 1.55f, AllyGlow = 0.95f;
	constexpr float EnemyRim = 0.90f, AllyRim = 0.50f;
	constexpr float OwnArmsGlow = 0.35f, OwnArmsRim = 0.10f;   // the own arms are close to the eye and must not compete with the enemy
}
