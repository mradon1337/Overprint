#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPEnv.generated.h"
class AOPMap;

/** Local (not replicated) environment: sun, sky, fog, decoration; also dev tour/perf logging. Built by AOPMap on every machine. */
UCLASS(NotPlaceable, Transient)
class OVERPRINT_API AOPEnv : public AActor
{
	GENERATED_BODY()
public:
	AOPEnv();
	/** Light, sky, fog, floor contact texture. Call before the map builds its bodies. */
	void Prepare(AOPMap* InMap);
	/** Floor, facades, props, skyline (instanced meshes). */
	void Decorate();
	/** 2 full, 1 without facade details, 0 also without the skyline (cosmetic only). */
	void SetDecorLevel(int32 Level);
	int32 CountVisibleDecor() const;
	int32 AreaOf(int32 X, int32 Y) const;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<AOPMap> Map;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<class UTexture2D> AOTex;
	UPROPERTY() TObjectPtr<class USkyLightComponent> SkyLightComp;
	FTimerHandle SkyTimer; int32 SkyCaptures = 0;
	float SunLux = 9.f, SkyLux = 2.5f;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> Keep;
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> DecorDetail;
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> DecorSky;
	TFunction<void()> EditLightBake;      // kept only while the map editor is open
	TFunction<void()> PendingLightBake;   // run by Decorate, after the dressing told the lanterns what must stay uncovered
	void BuildLighting();
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> SunComp;
	UPROPERTY() TObjectPtr<class APostProcessVolume> PPVol;
public:
	/** Re-applies the "Efekty obrazu" level (grading, bloom, cloud shadows, sun shafts) to this environment. */
	void RefreshLook();
	/** Map editor: bakes the light of the lanterns again (background, a few seconds). */
	void BuildAOTexture();   // contact shadows on the floor, from the grid; the editor calls it again when a cover has moved
	void RebakeLight() { if (EditLightBake) EditLightBake(); }
private:

#if !UE_BUILD_SHIPPING
	void TickPerf(float Dt);
	void TickTour(float Dt);
	bool MakeTeamsView(struct FOPMapCam& Out);
	bool bBreakTested = false;
	double PerfStart = 0; TArray<float> Dts, Gpus, Gts, Calls; bool bPerfDone = false;
	int32 TourStep = 0, TourWait = 0; bool bTourInit = false;
#endif
	UPROPERTY() TObjectPtr<AActor> TourCam;
};
