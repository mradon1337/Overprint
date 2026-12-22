#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Async/Future.h"
#include "OPLight.generated.h"

class AOPMap; class AOPBreakable; class UVolumeTexture; class UMaterialInstanceDynamic;

/** Surface kinds for the albedo callback. */
enum class EOPSurf : uint8 { Floor = 0, Wall = 1, Crate = 2, Breakable = 3 };

struct FOPLightParams
{
	FVector ToSun = FVector(0.5, -0.4, 0.77);                    // unit vector towards the sun
	FLinearColor SunRadiometry = FLinearColor(9.f, 7.5f, 5.4f);  // sun colour * lux (same numbers as the dynamic light)
	FLinearColor SkyZenith = FLinearColor(0.17f, 0.30f, 0.62f);  // sky radiance as seen from the ground
	FLinearColor SkyHorizon = FLinearColor(0.40f, 0.42f, 0.50f);
	int32 Rays = 256;       // per probe
	int32 Bounces = 3;
	float Gain = 0.85f;      // overall multiplier of the stored irradiance
	float SkyOcclusionBoost = 1.f;
};

/**
 * Own baked irradiance volume ("variant A"): 50 cm probes, SH L1 per colour channel in three RGBA16F volume textures.
 * Traces sun + sky with several bounces on the 25 cm occupancy voxels of the map (the same grid the breakables use).
 * Materials sample it with a single UVW (3 texture reads); a changed breakable re-bakes the nearby probes on a worker thread.
 */
UCLASS()
class OVERPRINT_API UOPLightSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UOPLightSubsystem* Get(const UWorld* W);
	/** Scene from the map grid, bake (or load the cache), create the textures. Blocks until done (multithreaded). */
	void Build(AOPMap* Map, const FOPLightParams& P, TFunction<FLinearColor(int32 CellX, int32 CellY, EOPSurf Kind)> Albedo);
	/** Breakable state changed (also at registration): voxels are updated and the neighbourhood is re-baked later. */
	void NotifyBreakable(const AOPBreakable* B);
	bool IsReady() const { return bReady; }
	void Bind(UMaterialInstanceDynamic* M) const;

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return bReady; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UOPLightSubsystem, STATGROUP_Tickables); }
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	struct FImpl;
private:
	UPROPERTY() TObjectPtr<UVolumeTexture> Tex[3];
	TSharedPtr<FImpl> Impl;
	bool bReady = false;
};

/** Call after creating a material instance that uses a light-volume material (M_Paint, M_Suit, M_Prop). Safe if the volume does not exist. */
OVERPRINT_API void OPLightBind(const UWorld* W, UMaterialInstanceDynamic* M);
