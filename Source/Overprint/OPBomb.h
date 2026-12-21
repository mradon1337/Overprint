#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPBomb.generated.h"

/** Exists only when dropped or planted. A carried bomb is AOPCharacter::bHasBomb. */
UCLASS()
class OVERPRINT_API AOPBomb : public AActor
{
	GENERATED_BODY()
public:
	AOPBomb();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(Replicated) bool bPlanted = false;
	UPROPERTY(Replicated) int32 Site = -1;
	UPROPERTY(Replicated) double ExplodeAt = 0; // server world time
	UFUNCTION(NetMulticast, Reliable) void MulticastExplode();

protected:
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Light;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Blast;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> LightMat;
	bool bLightOn = false;
	bool bExploded = false;
	double ExplodeTime = 0;
	double NextBeep = 0;
};
