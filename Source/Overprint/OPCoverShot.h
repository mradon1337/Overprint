#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "OPCoverShot.generated.h"

class AOPMap;
class AOPBreakable;
class ACameraActor;
class AStaticMeshActor;

UCLASS()
class UOPCoverShot : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UOPCoverShot, STATGROUP_Tickables); }
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		const UWorld* W = Cast<UWorld>(Outer);
		return W && W->IsGameWorld() && FParse::Param(FCommandLine::Get(), TEXT("OPCoverShot"));
#endif
	}
	virtual void Tick(float Dt) override;

private:
	struct FShot { FString Name; FVector Eye, At; FName Piece; int32 Wall = -1; bool bBreak = false; };
	TArray<FShot> Shots;
	TArray<TWeakObjectPtr<AOPBreakable>> Walls;
	UPROPERTY() TObjectPtr<ACameraActor> Cam = nullptr;
	UPROPERTY() TObjectPtr<AStaticMeshActor> Shown = nullptr;
	int32 Index = 0;
	float T = 0.f;
	bool bSet = false, bShot = false;
	void Plan(AOPMap* Map);
};

