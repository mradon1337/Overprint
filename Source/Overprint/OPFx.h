#pragma once
#include "CoreMinimal.h"
#include "OPTypes.h"
class UWorld; class UMaterialInterface; class UMaterialInstanceDynamic; class UPrimitiveComponent;

/** Surface classes for impact effects (derived from the "Style" of M_Paint). */
enum class EOPSurface : uint8 { Plaster, Stone, Tile, Wood, Metal, Cloth, Ground, Glass, MAX };

/**
 * Cosmetic effects, one shared allocation-free system (no actors per effect, no ticks):
 *  - three instanced-mesh pools (sprites 512, bullet marks 200, tracers 64) created once per world, oldest slot replaced first,
 *  - every effect is one instance whose animation (billboarding, drag, gravity, growth, fade) runs in the vertex/pixel shader of /Game/Materials/M_Fx
 *    from 16 per-instance floats and the material time, so the game thread only pays for the spawn (two array writes).
 * Everything is a no-op on a dedicated server. Counts of cosmetic particles follow the Effects setting; tracers, flash, smoke and hit feedback do not.
 */
namespace OPFx
{
	/** Surface under a hit (reads the Style of the hit component's material; breakables are wood). */
	OVERPRINT_API EOPSurface SurfaceOf(const struct FHitResult& H);
	/** Thin fast streak from Start to End. bOwn: discreet (the shooter's own). */
	OVERPRINT_API void Tracer(const UWorld* W, const FVector& Start, const FVector& End, bool bOwn, EOPWeaponId Weapon);
	/** Bullet impact: painted puff, chips, sparks on metal, a bullet mark aligned to the surface. */
	OVERPRINT_API void Impact(const UWorld* W, const FVector& P, const FVector& N, EOPSurface S, EOPWeaponId Weapon);
	/** Hit on a player: readable stylised burst (no gore). Dir = bullet direction. */
	OVERPRINT_API void BodyHit(const UWorld* W, const FVector& P, const FVector& Dir, bool bHead);
	/** Ejected case near the first-person camera. */
	OVERPRINT_API void Shell(const UWorld* W, const FVector& CamPos, const FVector& Right, const FVector& Up, const FVector& Fwd);
	/** Flash grenade pop. */
	OVERPRINT_API void FlashPop(const UWorld* W, const FVector& P);
	/** Warm glow on the surfaces near a muzzle flash (read by the map materials, no real light). */
	OVERPRINT_API void MuzzleGlow(const UWorld* W, const FVector& P, bool bOwn);
	/** Smoke grenade pop (the volume itself is AOPSmoke). */
	OVERPRINT_API void SmokePop(const UWorld* W, const FVector& P);
	/** Bomb: big stylised blast, shock ring, dust wave along the ground, smoke column, chips. */
	OVERPRINT_API void BombBlast(const UWorld* W, const FVector& P);
	/** Demolition charge on a wall (N = wall normal). */
	OVERPRINT_API void ChargeBlast(const UWorld* W, const FVector& P, const FVector& N);
	/** Wall blocks broken: dust along the broken edge and chips in the wall's material. Centre/extent in world space. */
	OVERPRINT_API void WallBreak(const UWorld* W, const FVector& Center, const FVector& Extent, const FVector& From, EOPSurface S, int32 Count);
	/** Removes bullet marks inside the box (a breakable block below disappeared). */
	OVERPRINT_API void RemoveMarksIn(const UWorld* W, const FBox& Box);
	/** Planted bomb beacon: a soft pulsing glow (cheap sprite, call about every 0.5 s). */
	OVERPRINT_API void BombPulse(const UWorld* W, const FVector& P, float Urgency);

	/** Camera shake (presentation only). Add at an explosion, read the rotation each frame; zero when disabled in settings. */
	OVERPRINT_API void AddShake(const UWorld* W, const FVector& From, float Strength, float Radius);
	OVERPRINT_API FRotator GetShake(const UWorld* W, const FVector& ViewPos);

	/** Materials (loaded once, null when the asset is missing). */
	OVERPRINT_API UMaterialInterface* MuzzleMaterial();
	OVERPRINT_API UMaterialInterface* SmokeMaterial();
	OVERPRINT_API UMaterialInterface* SmokeFogMaterial();
	UMaterialInterface* SmokeFogMaterial();
	/** Warm-up: draws every effect kind once so the first shot of the match compiles nothing (call from the loading screen). */
	OVERPRINT_API void WarmUp(const UWorld* W, const FVector& Where);

	/** Statistics for the benchmark: effects spawned since start. */
	OVERPRINT_API uint32 SpawnedCount();
}
