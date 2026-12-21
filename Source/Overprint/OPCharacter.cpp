#include "OPCharacter.h"
#include "OPMovementComponent.h"
#include "OPWeaponComponent.h"
#include "OPLagCompComponent.h"
#include "OPGameState.h"
#include "OPGameMode.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "TimerManager.h"

static constexpr float EyeBelowTop = 14.f;

AOPCharacter::AOPCharacter(const FObjectInitializer& OI)
	: Super(OI.SetDefaultSubobjectClass<UOPMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(128.f);
	SetMinNetUpdateFrequency(60.f);
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCapsuleComponent* Cap = GetCapsuleComponent();
	Cap->InitCapsuleSize(32.f, 90.f);
	Cap->SetCollisionResponseToChannel(OP_TRACE_SHOT, ECR_Ignore);
	Cap->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Cap->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	if (USkeletalMeshComponent* M = GetMesh())
	{
		M->SetVisibility(false);
		M->SetHiddenInGame(true);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetComponentTickEnabled(false);
	}

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FPCamera"));
	Camera->SetupAttachment(Cap);
	Camera->SetRelativeLocation(FVector(0, 0, 90.f - EyeBelowTop));
	Camera->bUsePawnControlRotation = true;
	Camera->FieldOfView = 100.f;
	// flat colours: fixed exposure, no film curve
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = true; PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true; PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = 0.f;
	PP.bOverride_ToneCurveAmount = true; PP.ToneCurveAmount = 0.f;
	PP.bOverride_ExpandGamut = true; PP.ExpandGamut = 0.f;
	PP.bOverride_BlueCorrection = true; PP.BlueCorrection = 0.f;
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.f;

	Weapon = CreateDefaultSubobject<UOPWeaponComponent>(TEXT("Weapon"));
	Weapon->SetIsReplicated(true);
	LagComp = CreateDefaultSubobject<UOPLagCompComponent>(TEXT("LagComp"));

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Cap);
	VisualRoot->SetUsingAbsoluteLocation(false);
	VisualRoot->SetUsingAbsoluteRotation(false);
	BodyBrick = MakeBrick(TEXT("BodyBrick"), VisualRoot, true, false);
	HeadBrick = MakeBrick(TEXT("HeadBrick"), VisualRoot, true, false);
	WeaponBrick = MakeBrick(TEXT("WeaponBrick"), VisualRoot, true, false);
	WeaponBrick->SetRelativeLocation(FVector(30, 20, 10));
	WeaponBrick->SetRelativeScale3D(FVector(0.5f, 0.07f, 0.1f));

	FPRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FPRoot"));
	FPRoot->SetupAttachment(Camera);
	FPRoot->SetRelativeLocation(FVector(0, 0, 0));
	FPGun = MakeBrick(TEXT("FPGun"), FPRoot, false, true);
	FPGun->SetRelativeLocation(FVector(48, 15, -14));
	FPGun->SetRelativeScale3D(FVector(0.42f, 0.04f, 0.065f));
	FPGrip = MakeBrick(TEXT("FPGrip"), FPRoot, false, true);
	FPGrip->SetRelativeLocation(FVector(36, 15, -20));
	FPGrip->SetRelativeScale3D(FVector(0.05f, 0.035f, 0.1f));
}

UStaticMeshComponent* AOPCharacter::MakeBrick(FName Name, USceneComponent* Parent, bool bOwnerNoSee, bool bOnlyOwnerSee)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetupAttachment(Parent);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(false);
	C->SetOwnerNoSee(bOwnerNoSee);
	C->SetOnlyOwnerSee(bOnlyOwnerSee);
	return C;
}

UOPMovementComponent* AOPCharacter::GetOPMove() const { return Cast<UOPMovementComponent>(GetCharacterMovement()); }

void AOPCharacter::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Cube = OPCube();
	for (UStaticMeshComponent* C : { BodyBrick.Get(), HeadBrick.Get(), WeaponBrick.Get(), FPGun.Get(), FPGrip.Get() })
		if (C) C->SetStaticMesh(Cube);
	BodyMat = OPFlat(this, OPColor::Ally);
	GunMat = OPFlat(this, OPColor::Weapon);
	if (BodyMat) { BodyBrick->SetMaterial(0, BodyMat); HeadBrick->SetMaterial(0, BodyMat); }
	if (GunMat) for (UStaticMeshComponent* C : { WeaponBrick.Get(), FPGun.Get(), FPGrip.Get() }) C->SetMaterial(0, GunMat);
	UpdateShapes(GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	bColorInit = false;
	if (Health <= 0) StartDeath();
}

void AOPCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPCharacter, Health);
	DOREPLIFETIME(AOPCharacter, bHasBomb);
	DOREPLIFETIME(AOPCharacter, bUsing);
}

bool AOPCharacter::CanJumpInternal_Implementation() const
{
	if (const AOPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOPGameState>() : nullptr)
		if (!GS->CanMove()) return false;
	return Super::CanJumpInternal_Implementation();
}

EOPTeam AOPCharacter::GetTeam() const
{
	const AOPPlayerState* PS = GetPlayerState<AOPPlayerState>();
	return PS ? PS->Team : EOPTeam::None;
}

FVector AOPCharacter::GetEye() const
{
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	return Cap->GetComponentLocation() + FVector(0, 0, Cap->GetScaledCapsuleHalfHeight() - EyeBelowTop);
}

FOPHitPose AOPCharacter::GetHitPose() const
{
	FOPHitPose P;
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	P.Time = GS ? GS->GetServerWorldTimeSeconds() : 0.0;
	P.Location = GetCapsuleComponent()->GetComponentLocation();
	P.Yaw = GetActorRotation().Yaw;
	P.HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	P.bAlive = IsAlive();
	return P;
}

void AOPCharacter::ServerDamage(float Amount, AController* From, EOPWeaponId WeaponId, bool bHead)
{
	if (!HasAuthority() || Health <= 0) return;
	if (const AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>())
		if (GS->Phase == EOPRoundPhase::MatchEnd) return;
	const bool bSelf = From && From->GetPawn() == this;
	if (From && !bSelf)
	{
		const AOPPlayerState* FromPS = From->GetPlayerState<AOPPlayerState>();
		const EOPTeam MyTeam = GetTeam();
		if (FromPS && MyTeam != EOPTeam::None && FromPS->Team == MyTeam) return;
	}
	Health = FMath::Max(0, Health - FMath::CeilToInt(Amount));
	if (OPIsLocalPlayerPawn(this)) OPPlaySound2D(this, EOPSound::HitBody, 0.5f); // victim on the listen host (no OnRep there)
	if (Health > 0) return;
	if (AOPPlayerState* PS = GetPlayerState<AOPPlayerState>()) PS->bAlive = false;
	bUsing = false;
	StartDeath();
	if (AOPGameMode* GM = GetWorld()->GetAuthGameMode<AOPGameMode>()) GM->OnKilled(this, From, WeaponId, bHead);
}

void AOPCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	if (HasAuthority()) ServerDamage(100000.f, nullptr, EOPWeaponId::None, false);
}

void AOPCharacter::OnRep_Health(int32 OldHealth)
{
	// victim feedback on clients; not for the initial state of a just created character
	if (Health < OldHealth && GetGameTimeSinceCreation() > 0.5f && OPIsLocalPlayerPawn(this)) OPPlaySound2D(this, EOPSound::HitBody, 0.5f);
	if (Health <= 0) StartDeath();
}

void AOPCharacter::TickFootSounds(float DT)
{
	const UCharacterMovementComponent* M = GetCharacterMovement();
	if (!M || DT <= 0.f) return;
	const FVector Pos = VisualRoot ? VisualRoot->GetComponentLocation() : GetActorLocation(); // rendered position
	const bool bFalling = M->IsFalling();
	const bool bOwn = OPIsLocalPlayerPawn(this);
	if (!bStepInit || (Pos - StepLastPos).SizeSquared() > 150.f * 150.f) // first frame or teleport
	{
		bStepInit = true; StepLastPos = Pos; StepDist = 0.f; StepSpeed = 0.f; bStepWasFalling = bFalling; AirTime = 0.f;
		return;
	}
	const float HH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Foot = Pos - FVector(0, 0, HH);
	const float Dist2D = FVector::Dist2D(Pos, StepLastPos);
	StepLastPos = Pos;
	StepSpeed += (Dist2D / DT - StepSpeed) * FMath::Min(1.f, DT / 0.08f);

	if (bFalling) { AirTime += DT; StepDist = 0.f; }
	else
	{
		if (bStepWasFalling && AirTime > 0.3f) // real jump or fall, not a small step
		{
			if (bOwn) OPPlaySound2D(this, EOPSound::Land, 0.6f); else OPPlaySound(this, EOPSound::Land, Foot);
		}
		AirTime = 0.f;
		// walking (max 312 cm/s with every weapon) and crouching are silent, running (min 500 cm/s) is not
		if (StepSpeed > 400.f)
		{
			StepDist += Dist2D;
			if (StepDist >= 190.f)
			{
				StepDist -= 190.f;
				if (bOwn) OPPlaySound2D(this, EOPSound::Step, 0.5f); else OPPlaySound(this, EOPSound::Step, Foot);
			}
		}
		else StepDist = FMath::Min(StepDist, 95.f);
	}
	bStepWasFalling = bFalling;
}

void AOPCharacter::StartDeath()
{
	if (bDeathStarted) return;
	bDeathStarted = true;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->StopMovementImmediately();
		M->DisableMovement();
	}
	const float HH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	VisualRoot->SetRelativeRotation(FRotator(0, 0, 85));
	VisualRoot->SetRelativeLocation(FVector(0, 0, -(HH - 27.f)));
	if (FPRoot) FPRoot->SetVisibility(false, true);
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (VisualRoot) VisualRoot->SetVisibility(false, true);
	}), 3.f, false);
}

void AOPCharacter::SetUsing(bool b)
{
	if (HasAuthority()) bUsing = b;
	else ServerSetUsing(b);
}
void AOPCharacter::ServerSetUsing_Implementation(bool b) { bUsing = b && IsAlive(); }

void AOPCharacter::ClientFlash_Implementation(float Strength, float Duration)
{
	FlashStrength = FMath::Clamp(Strength, 0.f, 1.f);
	FlashDuration = FMath::Max(Duration, 0.05f);
	FlashStart = GetWorld()->GetTimeSeconds();
}

float AOPCharacter::GetFlashAlpha() const
{
	if (!GetWorld()) return 0.f;
	const float T = (GetWorld()->GetTimeSeconds() - FlashStart) / FlashDuration;
	if (T < 0.f || T >= 1.f) return 0.f;
	return FlashStrength * (T < 0.4f ? 1.f : 1.f - (T - 0.4f) / 0.6f);
}

void AOPCharacter::UpdateShapes(float HH)
{
	if (!BodyBrick || !HeadBrick) return;
	const FOPHitShapes S = FOPHitShapes::Make(HH);
	BodyBrick->SetRelativeLocation(S.BodyCenter);
	BodyBrick->SetRelativeScale3D(S.BodyExtent / 50.f);
	HeadBrick->SetRelativeLocation(S.HeadCenter);
	HeadBrick->SetRelativeScale3D(S.HeadExtent / 50.f);
	WeaponBrick->SetRelativeLocation(FVector(30, 20, S.BodyCenter.Z + S.BodyExtent.Z * 0.3f));
	LastShapeHH = HH;
}

void AOPCharacter::RefreshColors()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AOPPlayerState* LocalPS = PC ? PC->GetPlayerState<AOPPlayerState>() : nullptr;
	const EOPTeam View = LocalPS ? LocalPS->Team : EOPTeam::None;
	const EOPTeam My = GetTeam();
	if (bColorInit && View == CachedViewTeam && My == CachedMyTeam) return;
	bColorInit = true; CachedViewTeam = View; CachedMyTeam = My;
	const bool bEnemy = View != EOPTeam::None && My != EOPTeam::None && View != My;
	if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Color"), OPLinear(bEnemy ? OPColor::Enemy : OPColor::Ally));
}

void AOPCharacter::Tick(float DT)
{
	Super::Tick(DT);
	UCapsuleComponent* Cap = GetCapsuleComponent();
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	if (!bDeathStarted && FMath::Abs(HH - LastShapeHH) > 0.01f)
	{
		if (LastShapeHH > 0.f) CamSmooth += 2.f * (LastShapeHH - HH);
		UpdateShapes(HH);
	}
	if (GetNetMode() != NM_DedicatedServer) { RefreshColors(); if (!bDeathStarted && IsAlive()) TickFootSounds(DT); }

	if (!IsLocallyControlled() || !Camera) return;
	CamSmooth = FMath::FInterpTo(CamSmooth, 0.f, DT, 14.f);
	Camera->SetRelativeLocation(FVector(0, 0, HH - EyeBelowTop + CamSmooth));
	const bool bScoped = Weapon && Weapon->IsScoped();
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bScoped ? 40.f : 100.f, DT, 30.f));
	Camera->ClearAdditiveOffset();
	Camera->AddAdditiveOffset(FTransform(FRotator(ViewPunch.Y, ViewPunch.X, 0.f)), 0.f);

	// first-person gun bob
	const UCharacterMovementComponent* M = GetCharacterMovement();
	const float Spd = M && M->IsMovingOnGround() ? GetVelocity().Size2D() : 0.f;
	BobTime += DT * (Spd > 10.f ? 11.f : 0.f);
	const float Amp = FMath::Clamp(Spd / 600.f, 0.f, 1.f);
	FPRoot->SetRelativeLocation(FVector(0, FMath::Sin(BobTime * 0.5f) * 0.8f * Amp, FMath::Abs(FMath::Sin(BobTime * 0.5f)) * -0.8f * Amp));
	const bool bShowGun = IsAlive() && !bScoped;
	FPGun->SetVisibility(bShowGun);
	FPGrip->SetVisibility(bShowGun);
}
