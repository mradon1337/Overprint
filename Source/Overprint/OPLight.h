#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Async/Future.h"
#include "OPLanterns.h"
#include "OPLight.generated.h"

class AOPMap; class AOPBreakable; class UVolumeTexture; class UMaterialInstanceDynamic; class UMaterialParameterCollection;

/** Surface kinds for the albedo callback. */
enum class EOPSurf : uint8 { Floor = 0, Wall = 1, Crate = 2, Breakable = 3 };

struct FOPLightParams
{
	FVector ToSun = FVector(0.5, -0.4, 0.77);                    // unit vector towards the sun
	FLinearColor SunRadiometry = FLinearColor(9.f, 7.5f, 5.4f);  // sun colour * lux (same numbers as the dynamic light)
	FLinearColor SkyZenith = FLinearColor(0.30f, 0.46f, 0.90f);  // sky radiance seen from the ground: clearly blue, this is what the shade is made of
	FLinearColor SkyHorizon = FLinearColor(0.46f, 0.52f, 0.66f);
	int32 Rays = 96;        // per probe
	int32 Bounces = 2;
	float Gain = 1.2f;       // overall multiplier of the stored irradiance
	float SunBounce = 0.50f; // how much of the sun light that hits a surface is passed on as bounce (keeps the warm fill near sunlit walls only)
	float AlbedoSat = 0.45f; // saturation of the albedo used for bounces (1 = as painted)
	float AlbedoMax = 0.55f; // clamp of the bounce albedo (per channel)
	float EndFill = 0.30f;   // sky share added where a path ends (unresolved ambient)
	float Pad = 0.f;
	// lanterns baked into the volume (OPLanterns); must stay the last member (the hash covers the plain fields before it)
	TArray<FOPLampDesc> Lamps;
};

/**
 * Own baked irradiance volume: 50 cm probes, 8 layers of 50 cm that follow the floor of each map cell (layer 0 = floor), SH L1 per colour channel in
 * three RGBA16F volume textures + one floor-height volume. Traces sky + sun bounces on the 25 cm occupancy voxels of the map (the grid the breakables use).
 * Materials never need binding: they reference the persistent assets /Game/Light/T_LightVol{R,G,B,F} (data swapped in here) and the
 * parameter collection /Game/Light/MPC_OPLight (see Scripts/mat_light.py). Bake runs on worker threads (behind the loading screen);
 * a changed breakable re-bakes the nearby probes and uploads only that box.
 */
UCLASS()
class OVERPRINT_API UOPLightSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UOPLightSubsystem* Get(const UWorld* W);
	/** Scene from the map grid, then bake (or load the cache) in the background. Returns at once. */
	void Build(AOPMap* Map, const FOPLightParams& P, TFunction<FLinearColor(int32 CellX, int32 CellY, EOPSurf Kind)> Albedo);
	/** Breakable state changed (also at registration): voxels are updated and the neighbourhood is re-baked later. */
	void NotifyBreakable(const AOPBreakable* B);
	/** True once the textures are live. */
	bool IsReady() const { return bReady; }
	/** True from Build() until the first upload finished (the loading screen waits for this). */
	bool IsBaking() const { return bBaking; }
	/** Kept for old call sites; materials do not need it any more. */
	void Bind(UMaterialInstanceDynamic* M) const { (void)M; }

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return bBaking || bReady; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UOPLightSubsystem, STATGROUP_Tickables); }
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;

	struct FImpl;
private:
	void UploadStage();
	void UpdateMpc(bool bReadyFlag);
	UPROPERTY() TObjectPtr<UVolumeTexture> Tex[4];
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Mpc;
	TSharedPtr<FImpl> Impl;
	bool bReady = false, bBaking = false;
	int32 Stage = 0;
};

/** Call after creating a material instance: no longer needed (materials read the volume through assets + MPC); kept so old call sites compile. */
OVERPRINT_API void OPLightBind(const UWorld* W, UMaterialInstanceDynamic* M);
/** Loading screen: true while the first bake / upload is running. */
OVERPRINT_API bool OPLightBusy(const UWorld* W);
