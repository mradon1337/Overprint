#pragma once
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "OPTypes.h"
#include "OPCharacter.generated.h"
class UOPWeaponComponent; class UOPLagCompComponent; class UOPMovementComponent; class UCameraComponent; class USceneComponent; class UStaticMeshComponent; class UMaterialInstanceDynamic;

UCLASS()
class OVERPRINT_API AOPCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	AOPCharacter(const FObjectInitializer& OI);
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UOPWeaponComponent> Weapon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UOPLagCompComponent> LagComp;
	UOPMovementComponent* GetOPMove() const;

	UPROPERTY(ReplicatedUsing = OnRep_Health) int32 Health = 100;
	UFUNCTION() void OnRep_Health(int32 OldHealth);
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY(Replicated) bool bHasBomb = false;   // set by the game mode
	UPROPERTY(Replicated) bool bUsing = false;     // E held: plant / defuse; read by the game mode
	bool IsAlive() const { return Health > 0; }
	EOPTeam GetTeam() const;                       // from AOPPlayerState
	FVector GetEye() const;                        // world eye position (also crouched)
	FOPHitPose GetHitPose() const;                 // pose now

	/** Server. Lowers health; on death calls AOPGameMode::OnKilled and starts the death visuals on all machines. */
	void ServerDamage(float Amount, AController* From, EOPWeaponId WeaponId, bool bHead);
	/** Server RPC when called on an owning client, direct on the server (bots). */
	void SetUsing(bool b);
	/** Owning client only: white screen. HUD reads GetFlashAlpha (0..1). Bots: IsBlind on the server. */
	UFUNCTION(Client, Reliable) void ClientFlash(float Strength, float Duration);
	float GetFlashAlpha() const;
	void ServerSetBlind(float Duration) { BlindUntil = GetWorld()->GetTimeSeconds() + Duration; }
	bool IsBlind() const { return GetWorld()->GetTimeSeconds() < BlindUntil; }
	/** Local view kick in degrees (yaw, pitch), visual recoil only; the weapon owns the values. */
	void SetViewPunch(const FVector2D& Punch) { ViewPunch = Punch; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;
	virtual bool CanJumpInternal_Implementation() const override;
	UFUNCTION(Server, Reliable) void ServerSetUsing(bool b);

protected:
	void StartDeath();
	void UpdateShapes(float HalfHeight);
	void RefreshColors();
	UStaticMeshComponent* MakeBrick(FName Name, USceneComponent* Parent, bool bOwnerNoSee, bool bOnlyOwnerSee);
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BodyBrick;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HeadBrick;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WeaponBrick;
	UPROPERTY() TObjectPtr<USceneComponent> FPRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FPGun;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FPGrip;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BodyMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GunMat;
	bool bDeathStarted = false;
	float LastShapeHH = -1.f, CamSmooth = 0.f, BobTime = 0.f;
	EOPTeam CachedMyTeam = EOPTeam::None, CachedViewTeam = EOPTeam::None;
	bool bColorInit = false;
	float FlashStrength = 0, FlashDuration = 1; double FlashStart = -100;
	double BlindUntil = 0;
	FVector2D ViewPunch = FVector2D::ZeroVector;
	// sounds (steps / landing from the rendered position)
	void TickFootSounds(float DT);
	FVector StepLastPos = FVector::ZeroVector;
	float StepDist = 0.f, StepSpeed = 0.f, AirTime = 0.f;
	bool bStepInit = false, bStepWasFalling = false;
};
