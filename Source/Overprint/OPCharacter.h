#pragma once
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "OPTypes.h"
#include "OPRecoil.h"
#include "OPView.h"
#include "OPCharacter.generated.h"
struct FOPAnimInput; class UOPWeaponModel; class USkeletalMeshComponent; class UOPWeaponComponent; class UOPLagCompComponent; class UOPMovementComponent; class UCameraComponent; class USceneComponent; class UStaticMeshComponent; class UMaterialInstanceDynamic; class USkeletalMesh;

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
	UPROPERTY(Replicated) bool bProtected = false; // deathmatch: just respawned, cannot be hurt; ends with the first shot
	bool IsAlive() const { return Health > 0; }
	EOPTeam GetTeam() const;                       // from AOPPlayerState
	FVector GetEye() const;                        // world eye position (also crouched)
	/** Simulated proxies: crouch and aim pitch interpolated to the render time with the position (OPLagCompComponent::UpdateVisual), used by the animation. */
	float VisHalfHeight = 90.f, VisAimPitch = 0.f; bool bVisState = false, bVisAir = false;
	/** Where the local camera is: the eye plus what is left of the crouch easing. A player's shot starts here, at what is on screen. */
	FVector GetViewEye() const { return GetEye() + FVector(0, 0, CamSmooth); }
	/** Owning machine, once per frame before the weapon fires. */
	void StepCameraEase(float DT) { CamSmooth = FMath::FInterpTo(CamSmooth, 0.f, DT, 14.f); }
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	FOPHitPose GetHitPose() const;                 // pose now

	/** Server. Lowers health; on death calls AOPGameMode::OnKilled and starts the death visuals on all machines. */
	void ServerDamage(float Amount, AController* From, EOPWeaponId WeaponId, bool bHead);
	/** The use key, on the machine that controls the character (server RPC on an owning client, direct for bots and the host). */
	void SetUsing(bool b);
	bool bWantsUse = false;   // local: the key is held; bUsing is the server's copy
	/** What holding the use key would do where the character stands: 0 nothing, 1 plant, 2 defuse (range, height and line of sight).
	 *  One answer for the server, the client's movement prediction and the HUD hint. Standing still is checked by the caller. */
	int32 UseModeHere() const;
	/** Owning client only: white screen. HUD reads GetFlashAlpha (0..1). Bots: IsBlind on the server. */
	UFUNCTION(Client, Reliable) void ClientFlash(float Strength, float Duration, FVector_NetQuantize Pos);
	float GetFlashAlpha() const;
	/** Owning client only: a shot hit, coming from this world yaw (0..255 of a circle). Drawn by the HUD; body in OPHUD.cpp. */
	UFUNCTION(Client, Unreliable) void ClientHurtFrom(uint8 Yaw);
	/** After-image of the flash: dark blob where the grenade was (world pos), 0 when none. */
	float GetAfterImage(FVector& OutWorldPos) const;
	void ServerSetBlind(float Duration) { BlindUntil = GetWorld()->GetTimeSeconds() + Duration; }
	bool IsBlind() const { return GetWorld()->GetTimeSeconds() < BlindUntil; }
	/** Local view kick in degrees (yaw, pitch), visual recoil only; the weapon owns the values. */
	void SetViewPunch(const FVector2D& Punch) { ViewPunch = Punch; }

	/** Visual hooks (all machines): a shot was fired by this character. */
	void OnShotVisual();
	/** World position bullets visually start from: first person muzzle for the viewer, third person model for everybody else. */
	FVector GetMuzzleWorld() const;
	/** Called by the animation instances every frame (game thread). */
	void FillAnimInput(FOPAnimInput& Out, bool bFirstPerson, float Dt);
	UPROPERTY(Replicated) uint8 DeathVariant = 0;   // index of the death clip, chosen by the server from the hit direction
#if !UE_BUILD_SHIPPING
	/** Test studio (-OPModelShots): forced look of a dummy character. */
	struct FDbgView { bool bOn = false, bDefend = false, bEnemy = false, bCrouch = false, bDead = false, bReload = false, bAir = false; float Speed = 0, Angle = 0, Pitch = 0; int32 Variant = 0; EOPWeaponId W = EOPWeaponId::Pistol; EOPItem Item = EOPItem::None; };
	FDbgView Dbg;
	void LogVisible(const FString& Tag);
	void LogHeadTable(const FString& Tag);   // -OPHeadTable: drawn head centre in the capsule frame
	void LogFPNear(const FString& Tag);
#endif
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;
	virtual bool CanJumpInternal_Implementation() const override;
	UFUNCTION(Server, Reliable) void ServerSetUsing(bool b);

protected:
	void StartDeath();
	void RefreshColors();
	void UpdateTeamCollision();                   // server and every client, so that movement prediction agrees
	void UpdateModels();
	void UpdateFirstPerson(float DT);
	void UpdateVisualVelocity();
	/** Camera while somebody else watches this character; false (and the camera restored) when nobody does. */
	bool UpdateSpectatorCamera();
	bool bSpectatorCam = false;
	EOPModel CurrentModel() const;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> FPArms;
	UPROPERTY() TObjectPtr<UOPWeaponModel> TPModel;
	UPROPERTY() TObjectPtr<UOPWeaponModel> FPModel;
	UPROPERTY() TObjectPtr<USkeletalMesh> BodyAtk;
	UPROPERTY() TObjectPtr<USkeletalMesh> BodyDef;
	UPROPERTY() TObjectPtr<USkeletalMesh> ArmsAtk;
	UPROPERTY() TObjectPtr<USkeletalMesh> ArmsDef;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyMats;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ArmsMats;
	EOPTeam MeshTeam = EOPTeam::None;
	bool bMateHidden = false;
	float ModelReloadAge = 0.f;
	float LiveMeasT = 0.f;
	float CorpseT = 0.f; bool bCorpseDone = false, bWeaponDropped = false; FVector CorpseMeshRel0 = FVector::ZeroVector;
	bool bCorpseInit = false; FRotator CorpseMeshRot0 = FRotator::ZeroRotator; float CorpseYaw = 0.f;   // fall direction chosen by free space at the moment of death
	float CorpseDrop = 0.f, CorpseFallen = 0.f;   // death in the air: height above the floor, and how much of it the body has fallen
	void UpdateCorpse(float DT);
	void ApplyTeamMeshes(EOPTeam T);
	bool bDeathStarted = false;
	float CamSmooth = 0.f, BobTime = 0.f, LastHH = -1.f;
	EOPTeam CachedMyTeam = EOPTeam::None, CachedViewTeam = EOPTeam::None;
	bool bColorInit = false; uint8 LastLook = 0;
	bool bCachedDm = false;
	float FlashStrength = 0, FlashDuration = 1; double FlashStart = -100; FVector FlashPos = FVector::ZeroVector;
	double BlindUntil = 0;
	FVector2D ViewPunch = FVector2D::ZeroVector;
	// sounds (steps / landing from the rendered position)
	void TickFootSounds(float DT);
	FVector StepLastPos = FVector::ZeroVector;
	float StepDist = 0.f, StepSpeed = 0.f, AirTime = 0.f;
	bool bStepInit = false, bStepWasFalling = false;
	int32 StepCount = 0, StepTake = 0;                                    // feet alternate, takes go round
	// animation inputs
	FVector VisPrevLoc = FVector::ZeroVector, VisVel = FVector::ZeroVector; double VisPrevTime = -1; double VisStamp = -1;
	uint32 FireCounter = 0, EquipCounter = 0; uint8 ModelShown = 255;
	// first person procedural motion
	FVector2D PrevLook = FVector2D::ZeroVector, Sway = FVector2D::ZeroVector;
	float ReloadU = -1.f; bool bCanted = false; FTransform GripSocketRel = FTransform::Identity; bool bGripInit = false; FTransform GripSocketL = FTransform::Identity; bool bLGripInit = false;
	FVector AnchorHand = FVector::ZeroVector; FQuat AnchorRot = FQuat::Identity; bool bAnchor = false; double LastShotVisual = -10, LastEquipVisual = -10;
	OPRecoil::FSpring KickBack, KickUp, KickRoll; float KickSpeed = 24.f;   // the gun in the hands after a shot (cm, deg, deg)
	float DipZ = 0.f, DipVel = 0.f, PrevVZ = 0.f;
};
