#pragma once
#include "CoreMinimal.h"
class AOPMap; class AActor; class USceneComponent;

/** One lantern light of the night look (world cm). It is baked into the light volume (OPLight), so it casts soft shadows and follows broken walls. */
struct FOPLampDesc
{
	FVector3f Pos = FVector3f::ZeroVector;
	FLinearColor Color = FLinearColor::Black;   // radiance at the lamp, linear
	float RadiusM = 6.f;
};

/** One visible paper lantern (centre of the paper, not the hang point), for the glow cards and the water mirror. */
struct FOPLanternGlow { FVector Pos; float Radius; FLinearColor Color; };

/** Lanterns of the festival night: one layout used by both the light bake and the visible models. Decoration only: instanced meshes, no collision, no tick.
 *  Courtyard A and the lane that leads to it are composed by hand, the rest of the map is filled by rules. Deterministic. */
namespace OPLanterns
{
	void Lamps(AOPMap* Map, TArray<FOPLampDesc>& Out);
	void Glows(AOPMap* Map, TArray<FOPLanternGlow>& Out);
	/** Papers of one lantern model standing at T; false = not a paper lantern. */
	bool GlowOf(FName Piece, const FTransform& T, TArray<FOPLanternGlow>& Out);
	void Build(AActor* Owner, USceneComponent* Root, AOPMap* Map);
	/** Murals and direction signs that nothing may hang in front of. Filled by the dressing before the light bake and before Build.
	 *  Face = centre of the painted rectangle on the wall, N = out of the wall (axis), HalfW along the wall, Z0..Z1 world height. */
	/** A small thing on the floor (candles, pot): is there a wall, a crate or the edge of a terrace right beside it? */
	bool HasSupport(const AOPMap* Map, const FVector& P);
	void ResetKeepClear();
	void KeepClear(const FVector& Face, const FVector& N, float HalfW, float Z0, float Z1);
}
