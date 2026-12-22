#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPKitShow.generated.h"

/** Dev only (-OPKitShow): a street corner and a courtyard built purely from the kit, away from the map, plus a camera tour with screenshots. */
UCLASS(NotPlaceable, Transient)
class OVERPRINT_API AOPKitShow : public AActor
{
	GENERATED_BODY()
public:
	AOPKitShow();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
private:
	void Block(const FVector& Center, const FVector& Size, const TCHAR* Slot, float Yaw = 0.f);
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<AActor> Cam;
	int32 Step = 0, Wait = 0;
};
