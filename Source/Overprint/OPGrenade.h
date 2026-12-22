#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPTypes.h"
#include "OPGrenade.generated.h"
class AOPCharacter; class USphereComponent; class UStaticMeshComponent; class UProjectileMovementComponent;
class UInstancedStaticMeshComponent; class USceneComponent; class UMaterialInstanceDynamic;

/** Thrown smoke or flash. */
UCLASS()
class OVERPRINT_API AOPGrenade : public AActor
{
	GENERATED_BODY()
public:
	AOPGrenade();
	/** Server. Item is Smoke or Flash. */
	static void ServerThrow(AOPCharacter* Thrower, EOPItem Item, const FVector& Eye, const FVector& Dir);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Sphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Brick;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Pop;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProjectileMovementComponent> Move;
	UPROPERTY(ReplicatedUsing = OnRep_Item) EOPItem Item = EOPItem::Flash;
	UFUNCTION() void OnRep_Item();
	UFUNCTION() void OnBounce(const FHitResult& Hit, const FVector& Velocity);
	UFUNCTION() void OnStop(const FHitResult& Hit);
	UFUNCTION(NetMulticast, Reliable) void MulticastPop();
	void ApplyLook();
	void Detonate();
	void DoFlash();
	void DoSmoke();
	bool bGroundTimer = false, bDetonated = false;
	double PopStart = -1;
	FTimerHandle Timer;
};

/** Smoke cloud, 18 s, radius ~290 cm. */
UCLASS()
class OVERPRINT_API AOPSmoke : public AActor
{
	GENERATED_BODY()
public:
	AOPSmoke();
	static constexpr float Radius = 290.f;
	static constexpr float BlockFactor = 0.85f;   // blocking radius = Radius * Growth * BlockFactor (horizontal), vertical Radius * BlockFactor * 200 / Radius
	static constexpr float Lifetime = 18.f;
	/** Walls (ECC_Visibility) and smoke. Pawns never block. Used by bots and flash. */
	static bool HasLineOfSight(const UWorld* World, const FVector& A, const FVector& B, bool bIgnoreSmoke = false);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	/** 0..1 growth/shrink factor now. */
	float GetGrowth() const;
	FVector GetCenter() const { return GetActorLocation() + FVector(0, 0, 120.f); }

protected:
	UPROPERTY(Replicated) double StartTime = 0;
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Shell;     // ONE ellipsoid = exactly the blocking volume of HasLineOfSight
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ShellMat;
	float LastDissolve = -1.f;
	double Now() const;
	void UpdateScale();
};

/** Demolition charge: sticks to the wall in reach (200 cm), explodes after 2.5 s, breaks AOPBreakable within 160 cm, hurts players within 300 cm. */
UCLASS()
class OVERPRINT_API AOPCharge : public AActor
{
	GENERATED_BODY()
public:
	AOPCharge();
	/** Server. False when no wall is in reach (item is not used up). */
	static bool ServerPlace(AOPCharacter* Owner, const FVector& Eye, const FVector& Dir);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Brick;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Blast;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BrickMat;
	UFUNCTION(NetMulticast, Reliable) void MulticastExplode();
	void Explode();
	TWeakObjectPtr<AController> OwnerController;
	double BlastStart = -1;
	int32 LastBeep = -1;
	FTimerHandle Timer;
};
