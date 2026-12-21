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
	void Setup(AOPMap* InMap);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<AOPMap> Map;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> Keep;
	void BuildLighting();
	void BuildDecor();
#if !UE_BUILD_SHIPPING
	void TickPerf(float Dt);
	void TickTour(float Dt);
	double PerfStart = 0; TArray<float> Dts, Gpus; bool bPerfDone = false;
	int32 TourStep = 0, TourWait = 0; bool bTourInit = false;
#endif
	UPROPERTY() TObjectPtr<AActor> TourCam;
};
