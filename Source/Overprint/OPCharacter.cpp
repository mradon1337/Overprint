#include "OPCharacter.h"
#include "OPReload.h"
#include "OPHeadModel.h"
#include "OPLight.h"
#include "OPSettings.h"
#include "OPFx.h"
#include "OPBotController.h"
#include "OPMovementComponent.h"
#include "OPWeaponComponent.h"
#include "OPLagCompComponent.h"
#include "OPGameState.h"
#include "OPDeathmatch.h"
#include "OPGameMode.h"
#include "OPBomb.h"
#include "OPMap.h"
#include "OPDress.h"
#include "EngineUtils.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "OPAnim.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkeletalMesh.h"
#include "SkeletalRenderPublic.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Camera/PlayerCameraManager.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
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

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FPCamera"));
	Camera->SetupAttachment(Cap);
	Camera->SetRelativeLocation(FVector(0, 0, 90.f - EyeBelowTop));
	Camera->bUsePawnControlRotation = true;
	Camera->FieldOfView = 100.f;
	// shared stylised look (fixed exposure, soft curve)
	OPApplyLook(Camera->PostProcessSettings);

	Weapon = CreateDefaultSubobject<UOPWeaponComponent>(TEXT("Weapon"));
	Weapon->SetIsReplicated(true);
	LagComp = CreateDefaultSubobject<UOPLagCompComponent>(TEXT("LagComp"));

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Cap);
	VisualRoot->SetUsingAbsoluteLocation(false);
	VisualRoot->SetUsingAbsoluteRotation(false);
	// ---- third person body: Epic mannequin, driven by UOPAnimInstance, follows VisualRoot (moved by OPLagComponent for remote players)
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Characters/Team/SKM_Char_Attack.SKM_Char_Attack"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMeshD(TEXT("/Game/Characters/Team/SKM_Char_Defend.SKM_Char_Defend"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ArmsMeshA(TEXT("/Game/Characters/Team/SKM_Arms_Attack.SKM_Arms_Attack"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ArmsMeshD(TEXT("/Game/Characters/Team/SKM_Arms_Defend.SKM_Arms_Defend"));
	if (BodyMesh.Succeeded()) BodyAtk = BodyMesh.Object;
	if (BodyMeshD.Succeeded()) BodyDef = BodyMeshD.Object;
	if (ArmsMeshA.Succeeded()) ArmsAtk = ArmsMeshA.Object;
	if (ArmsMeshD.Succeeded()) ArmsDef = ArmsMeshD.Object;
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetupAttachment(VisualRoot);
	Body->SetRelativeLocationAndRotation(FVector(0, 0, -90.f), FRotator(0, -90.f, 0));
	if (BodyMesh.Succeeded()) Body->SetSkeletalMesh(BodyMesh.Object);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UOPAnimInstance::StaticClass());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation; // invisible to its owner, still casts the shadow
	// no update rate optimisation: it draws a pose a few frames old on small (distant) characters, and the server rewinds the current one
	Body->bEnableUpdateRateOptimizations = false;
	// the animation state (smoothed speed and crouch, jump and landing times) runs also while unseen, as on the server: otherwise a player who
	// comes into view is drawn in a stale pose for a moment. Bones are still only evaluated when rendered.
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	Body->bCastDynamicShadow = true;

	// ---- first person arms (same mannequin, only arms visible), rendered with the first person FOV and depth scale
	FPArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPArms"));
	FPArms->SetupAttachment(Camera);
	if (ArmsMeshA.Succeeded()) FPArms->SetSkeletalMesh(ArmsMeshA.Object);
	FPArms->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	FPArms->SetAnimInstanceClass(UOPAnimInstance::StaticClass());
	FPArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FPArms->SetGenerateOverlapEvents(false);
	FPArms->SetOnlyOwnerSee(true);
	FPArms->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FPArms->SetCastShadow(false);
	FPArms->bEnableUpdateRateOptimizations = false;
	FPArms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	FPArms->SetRelativeRotation(FRotator(0, -90.f, 0));
	Camera->bEnableFirstPersonFieldOfView = true; Camera->FirstPersonFieldOfView = 80.f;
	Camera->bEnableFirstPersonScale = true; Camera->FirstPersonScale = 0.5f;

	TPModel = CreateDefaultSubobject<UOPWeaponModel>(TEXT("TPModel"));
	TPModel->SetupAttachment(Body, TEXT("HandGrip_R"));
	FPModel = CreateDefaultSubobject<UOPWeaponModel>(TEXT("FPModel"));
	FPModel->SetupAttachment(FPArms, TEXT("HandGrip_R"));
}

UOPMovementComponent* AOPCharacter::GetOPMove() const { return Cast<UOPMovementComponent>(GetCharacterMovement()); }

void AOPCharacter::ApplyTeamMeshes(EOPTeam T)
{
	if (T == EOPTeam::None) T = EOPTeam::Attack;
	if (T == MeshTeam) return;
	MeshTeam = T;
	static const TCHAR* Names[4] = { TEXT("Suit"), TEXT("Armor"), TEXT("Team"), TEXT("Visor") };
	auto Fill = [&](USkeletalMeshComponent* C, USkeletalMesh* M, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Out)
	{
		if (!C || !M) return;
		if (C->GetSkeletalMeshAsset() != M) C->SetSkeletalMesh(M);
		Out.Reset();
		for (int32 i = 0; i < C->GetNumMaterials() && i < 4; ++i)
		{
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/MI_Char_%s.MI_Char_%s"), Names[i], Names[i]), nullptr, LOAD_NoWarn | LOAD_Quiet);
			UMaterialInstanceDynamic* D = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
			Out.Add(D); if (D) C->SetMaterial(i, D);
			if (D)
			{
				D->SetScalarParameterValue(TEXT("Style"), (float)i);
			}
		}
	};
	Fill(GetMesh(), T == EOPTeam::Defend ? BodyDef.Get() : BodyAtk.Get(), BodyMats);
	Fill(FPArms, T == EOPTeam::Defend ? ArmsDef.Get() : ArmsAtk.Get(), ArmsMats);
	bColorInit = false;
}

void AOPCharacter::BeginPlay()
{
	Super::BeginPlay();
	// one frame, in order: controller input (already before movement), movement, weapon (fires from the new position and aim), then this
	// actor, which puts the view punch on the camera
	Weapon->AddTickPrerequisiteComponent(GetCharacterMovement());
	AddTickPrerequisiteComponent(Weapon);
	USkeletalMeshComponent* Body = GetMesh();
	if (GetNetMode() != NM_DedicatedServer) ApplyTeamMeshes(GetTeam());
	if (GetNetMode() == NM_DedicatedServer)
	{
		Body->SetComponentTickEnabled(false); FPArms->SetComponentTickEnabled(false);
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
		TPModel->SetComponentTickEnabled(false);
	}
	else
	{
		if (UOPAnimInstance* AI = Cast<UOPAnimInstance>(FPArms->GetAnimInstance())) AI->bFirstPerson = true;
	}
	bColorInit = false;
#if !UE_BUILD_SHIPPING
	{
		FString S;
		if (FParse::Value(FCommandLine::Get(), TEXT("OPGunRot="), S)) { TArray<FString> P; S.ParseIntoArray(P, TEXT(",")); if (P.Num() == 3) { const FRotator R(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])); TPModel->SetRelativeRotation(R); FPModel->SetRelativeRotation(R); } }
		if (FParse::Value(FCommandLine::Get(), TEXT("OPGunLoc="), S)) { TArray<FString> P; S.ParseIntoArray(P, TEXT(",")); if (P.Num() == 3) { const FVector L(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])); TPModel->SetRelativeLocation(L); FPModel->SetRelativeLocation(L); } }
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("OPDumpBones")) && Body->GetSkeletalMeshAsset())
	{
		FString S; for (const FName& N : Body->GetAllSocketNames()) S += N.ToString() + TEXT(" ");
		UE_LOG(LogTemp, Display, TEXT("OPDUMP sockets: %s"), *S);
		for (const TCHAR* SN : { TEXT("HandGrip_R"), TEXT("HandGrip_L"), TEXT("weapon_r_muzzle") })
			if (const USkeletalMeshSocket* So = Body->GetSocketByName(FName(SN)))
				UE_LOG(LogTemp, Display, TEXT("OPDUMP socket %s bone %s loc %s rot %s scale %s"), SN, *So->BoneName.ToString(), *So->RelativeLocation.ToString(), *So->RelativeRotation.ToString(), *So->RelativeScale.ToString());
		const FReferenceSkeleton& RS = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		for (int32 i = 0; i < RS.GetNum(); ++i)
			UE_LOG(LogTemp, Display, TEXT("OPDUMP bone %d %s parent %d z %.1f"), i, *RS.GetBoneName(i).ToString(), RS.GetParentIndex(i), RS.GetRefBonePose()[i].GetLocation().Z);
	}
#endif
	if (Health <= 0) StartDeath();
}

void AOPCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPCharacter, Health);
	DOREPLIFETIME(AOPCharacter, bHasBomb);
	DOREPLIFETIME(AOPCharacter, bUsing);
	DOREPLIFETIME(AOPCharacter, bProtected);
	DOREPLIFETIME(AOPCharacter, DeathVariant);
}

bool AOPCharacter::CanJumpInternal_Implementation() const
{
	if (const UOPMovementComponent* M = Cast<UOPMovementComponent>(GetCharacterMovement())) if (!M->MayMove()) return false;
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

// The camera eases over a crouch from where the eye was. On the ground the capsule keeps its base, so the eye moves by twice the
// half height change; in the air it shrinks around its centre and the eye moves by the change once.
void AOPCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	const UCharacterMovementComponent* M = GetCharacterMovement();
	CamSmooth += ScaledHalfHeightAdjust * (M && M->bCrouchMaintainsBaseLocation ? 2.f : 1.f);
}

void AOPCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	const UCharacterMovementComponent* M = GetCharacterMovement();
	CamSmooth -= ScaledHalfHeightAdjust * (M && M->bCrouchMaintainsBaseLocation ? 2.f : 1.f);
}

FOPHitPose AOPCharacter::GetHitPose() const
{
	FOPHitPose P;
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	P.Time = GS ? GS->GetServerWorldTimeSeconds() : 0.0;
	P.Location = GetCapsuleComponent()->GetComponentLocation();
	P.Yaw = GetActorRotation().Yaw;
	P.HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	P.Pitch = FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
	P.Speed = GetVelocity().Size2D();
	P.bAlive = IsAlive();
	P.AnimSet = (uint8)OPAnimSetFor(Weapon ? Weapon->GetCurrent() : EOPWeaponId::None);
	P.bAir = GetCharacterMovement() && GetCharacterMovement()->IsFalling();
	return P;
}

void AOPCharacter::ServerDamage(float Amount, AController* From, EOPWeaponId WeaponId, bool bHead)
{
	if (!HasAuthority() || Health <= 0) return;
#if !UE_BUILD_SHIPPING
	if (OPStudioActive()) return;
#endif
	if (const AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>())
		if (GS->Phase == EOPRoundPhase::MatchEnd) return;
	if (bProtected && From) return;
	const bool bSelf = From && From->GetPawn() == this;
	if (From && !bSelf) FOPBotStats::OnHit(From, Amount);
	if (From && !bSelf)
	{
		if (OPSameSide(From->PlayerState, GetPlayerState())) return;
	}
	Health = FMath::Max(0, Health - FMath::CeilToInt(Amount));
	if (From && !bSelf && WeaponId != EOPWeaponId::None && From->GetPawn() && IsPlayerControlled()) ClientHurtFrom(FRotator::CompressAxisToByte((From->GetPawn()->GetActorLocation() - GetActorLocation()).Rotation().Yaw));
	if (OPIsLocalPlayerPawn(this)) OPPlaySound2D(this, EOPSound::HitBody, 0.5f); // victim on the listen host (no OnRep there)
	if (Health > 0) return;
	if (AOPPlayerState* PS = GetPlayerState<AOPPlayerState>()) PS->bAlive = false;
	bUsing = false;
	{
		// pick the death clip from where the shot came from
		const AActor* Src = From && From->GetPawn() && From->GetPawn() != this ? From->GetPawn() : nullptr;
		uint8 V = (uint8)FMath::RandRange(0, 2);
		if (Src)
		{
			const FVector Dir = (Src->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			const FVector F = GetActorForwardVector(), R = GetActorRightVector();
			const float Fw = FVector::DotProduct(F, Dir), Rt = FVector::DotProduct(R, Dir);
			if (FMath::Abs(Rt) > FMath::Abs(Fw)) V = Rt > 0 ? 4 : 5; else if (Fw > 0) V = 3;
		}
		DeathVariant = V;
	}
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

	auto Play = [&](bool bLand)
	{
		FOPStep St; St.bLand = bLand; St.bLeft = (++StepCount & 1) != 0;
		St.Take = StepTake += (FMath::FRand() < 0.3f ? 2 : 1);   // never the same take twice in a row, and no fixed round
		if (const AOPMap* Map = AOPMap::Get(GetWorld()))
		{
			int32 X, Y;
			// planks inside the houses, and whatever stands on the ground and can be walked on (crates, carts)
			St.Surface = OPDress::StepFloor(Map->AreaKey(Foot));
			if (Map->WorldToCell(Foot, X, Y) && !Map->IsRampCell(X, Y) && Foot.Z > Map->FloorZ(X, Y) + 30.f) St.Surface = 2;
		}
		OPPlayStep(this, St, Foot, bOwn, bOwn ? (bLand ? 0.6f : 0.45f) : 1.f);
	};
	if (bFalling) { AirTime += DT; StepDist = 0.f; }
	else
	{
		if (bStepWasFalling && AirTime > 0.3f) // real jump or fall, not a small step
			Play(true);
		AirTime = 0.f;
		// walking (max 312 cm/s with every weapon) and crouching are silent, running (min 500 cm/s) is not
		if (StepSpeed > 400.f)
		{
			StepDist += Dist2D;
			if (StepDist >= 190.f)
			{
				StepDist -= 190.f;
				Play(false);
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
	bWantsUse = false;
	if (Weapon) Weapon->OnOwnerDied();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->StopMovementImmediately();
		M->DisableMovement();
	}
	if (FPArms) FPArms->SetVisibility(false, true);
	// the body stays (death clip holds its last frame) until the round restarts and the pawn is replaced
}

int32 AOPCharacter::UseModeHere() const
{
	UWorld* W = GetWorld();
	const AOPGameState* GS = W ? W->GetGameState<AOPGameState>() : nullptr;
	if (!GS || !IsAlive()) return 0;
	if (GS->Phase == EOPRoundPhase::Live)
	{
		const AOPMap* Map = AOPMap::Get(W);
		return GetTeam() == EOPTeam::Attack && bHasBomb && Map && Map->GetBombsite(GetActorLocation()) >= 0 ? 1 : 0;
	}
	if (GS->Phase != EOPRoundPhase::Planted || GetTeam() != EOPTeam::Defend) return 0;
	const float Feet = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	for (TActorIterator<AOPBomb> It(W); It; ++It)
	{
		const AOPBomb* B = *It;
		const FVector L = B->GetActorLocation();
		if (!B->bPlanted || FVector::Dist2D(GetActorLocation(), L) > 150.f || FMath::Abs(Feet - L.Z) > 100.f) continue;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(OPUseLos), false, this);
		Q.AddIgnoredActor(B);
		FHitResult H;
		if (!W->LineTraceSingleByChannel(H, GetEye(), L + FVector(0, 0, 20.f), ECC_Visibility, Q)) return 2;
	}
	return 0;
}

void AOPCharacter::SetUsing(bool b)
{
	bWantsUse = b;
	if (HasAuthority()) bUsing = b;
	else ServerSetUsing(b);
}
void AOPCharacter::ServerSetUsing_Implementation(bool b) { bUsing = b && IsAlive(); }

void AOPCharacter::ClientFlash_Implementation(float Strength, float Duration, FVector_NetQuantize Pos)
{
	FlashStrength = FMath::Clamp(Strength, 0.f, 1.f);
	FlashDuration = FMath::Max(Duration, 0.05f);
	FlashStart = GetWorld()->GetTimeSeconds();
	FlashPos = Pos;
}

// white-out: hold at full for a third of the time (shorter for weak flashes), then an eased fade; strength scales the peak
float AOPCharacter::GetFlashAlpha() const
{
	if (!GetWorld()) return 0.f;
	const float T = (GetWorld()->GetTimeSeconds() - FlashStart) / FlashDuration;
	if (T < 0.f || T >= 1.f) return 0.f;
	const float Peak = FMath::Clamp(FlashStrength * 1.5f, 0.f, 1.f);
	const float Hold = 0.12f + 0.25f * FlashStrength;
	if (T < Hold) return Peak;
	const float X = (T - Hold) / (1.f - Hold);
	return Peak * FMath::Square(1.f - X);
}

float AOPCharacter::GetAfterImage(FVector& OutWorldPos) const
{
	if (!GetWorld()) return 0.f;
	const float T = (GetWorld()->GetTimeSeconds() - FlashStart) / FlashDuration;
	if (T < 0.15f || T >= 1.9f) return 0.f;
	OutWorldPos = FlashPos;
	const float In = FMath::Clamp((T - 0.15f) / 0.3f, 0.f, 1.f);
	const float Out = 1.f - FMath::Clamp((T - 0.9f) / 1.0f, 0.f, 1.f);
	return FlashStrength * In * Out * 0.6f;
}

// ---------------------------------------------------------------- visuals

static bool GShowHit() { static int32 V = -1; if (V < 0) V = FParse::Param(FCommandLine::Get(), TEXT("OPShowHit")) ? 1 : 0; return V == 1; }
static float GFPScale() { static float V = -1.f; if (V < 0) { V = 0.74f; FParse::Value(FCommandLine::Get(), TEXT("OPFPScale="), V); } return V; }
static FVector GFPRot()
{
	static bool bInit = false; static FVector V(0, 0, 0);
	if (!bInit) { bInit = true; FString S; if (FParse::Value(FCommandLine::Get(), TEXT("OPFPRot="), S)) { TArray<FString> P; S.ParseIntoArray(P, TEXT(",")); if (P.Num() == 3) V = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])); } }
	return V;
}
static FVector GFPOff()
{
	static bool bInit = false; static FVector V(36.f, 17.f, -21.f);
	if (!bInit) { bInit = true; FString S; if (FParse::Value(FCommandLine::Get(), TEXT("OPFPOff="), S)) { TArray<FString> P; S.ParseIntoArray(P, TEXT(",")); if (P.Num() == 3) V = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])); } }
	return V;
}

EOPModel AOPCharacter::CurrentModel() const
{
#if !UE_BUILD_SHIPPING
	if (Dbg.bOn)
	{
		switch (Dbg.Item) { case EOPItem::Smoke: return EOPModel::Smoke; case EOPItem::Flash: return EOPModel::Flash; case EOPItem::Charge: return EOPModel::Charge; default: break; }
		return OPModelFor(Dbg.W);
	}
#endif
	if (!Weapon) return EOPModel::None;
	switch (Weapon->GetSlot())
	{
	case EOPSlot::Smoke: return EOPModel::Smoke;
	case EOPSlot::Flash: return EOPModel::Flash;
	case EOPSlot::Charge: return EOPModel::Charge;
	default: return OPModelFor(Weapon->GetCurrent());
	}
}

void AOPCharacter::UpdateVisualVelocity()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (VisStamp == Now) return;
	VisStamp = Now;
	const FVector Loc = VisualRoot->GetComponentLocation();
	if (VisPrevTime < 0) { VisPrevLoc = Loc; VisPrevTime = Now; return; }
	const double Dt = Now - VisPrevTime;
	if (Dt < 1e-4) return;
	FVector Raw = (Loc - VisPrevLoc) / Dt;
	if (Raw.SizeSquared() > 3000.0 * 3000.0) Raw = FVector::ZeroVector;
	VisVel = FMath::Lerp(VisVel, Raw, 1.f - FMath::Exp(-(float)Dt * 40.f));
	VisPrevLoc = Loc; VisPrevTime = Now;
}

void AOPCharacter::FillAnimInput(FOPAnimInput& Out, bool bFP, float Dt)
{
	UpdateVisualVelocity();
	Out.bFirstPerson = bFP;
	const bool bSim = GetLocalRole() == ROLE_SimulatedProxy && bVisState;   // remote player: crouch and pitch of the render time, not the newest replicated ones
	const float HH = bSim ? VisHalfHeight : GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Yaw = VisualRoot->GetComponentRotation().Yaw;
	const FVector V2(VisVel.X, VisVel.Y, 0.f);
	Out.Speed = bFP ? 0.f : V2.Size();
	const FRotator YR(0, Yaw, 0);
	Out.MoveAngle = Out.Speed > 5.f ? FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(V2, YR.RotateVector(FVector(0, 1, 0))), FVector::DotProduct(V2, YR.RotateVector(FVector(1, 0, 0))))) : 0.f;
	Out.AimPitch = bSim ? VisAimPitch : FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
	Out.CrouchDrop = bFP ? 0.f : OPHead::DropOf(HH);
	const UCharacterMovementComponent* M = GetCharacterMovement();
	Out.bFalling = bSim ? bVisAir : (M && M->IsFalling());
	Out.bDead = !IsAlive();
	Out.DeathVariant = DeathVariant;
	Out.EquipCounter = EquipCounter; Out.FireCounter = FireCounter;
	EOPWeaponId Id = Weapon ? Weapon->GetCurrent() : EOPWeaponId::None;
	Out.bReloading = Weapon && Weapon->IsReloading();
	Out.DrawTime = (Weapon && Weapon->GetSlot() == EOPSlot::Primary) ? 0.4f : 0.25f;
#if !UE_BUILD_SHIPPING
	if (Dbg.bOn)
	{
		Id = Dbg.Item == EOPItem::None ? Dbg.W : EOPWeaponId::None;
		Out.Speed = bFP ? 0.f : Dbg.Speed; Out.MoveAngle = Dbg.Angle; Out.AimPitch = Dbg.Pitch;
		Out.CrouchDrop = (Dbg.bCrouch && !bFP) ? 29.f : 0.f; Out.bDead = Dbg.bDead; Out.DeathVariant = Dbg.Variant; Out.bReloading = Dbg.bReload; Out.bFalling = Dbg.bAir;
	}
#endif
	Out.Set = OPAnimSetFor(Id);
	{
		FVector G; Out.bLeftIK = false;
		const USkeletalMeshComponent* M2 = bFP ? FPArms.Get() : GetMesh();
		// view model: during a reload the left hand leaves the gun and carries the magazine (pistols too, they have no grip point)
		const float RU = (bFP && Out.bReloading) ? FMath::Max(ReloadU, 0.f) : -1.f;
		const float HandW = RU >= 0.f ? OPReload::Window(RU, 0.02f, 0.14f, 0.74f, 0.90f) : 0.f;
		G = FVector::ZeroVector;
		const bool bGrip = OPLeftGrip(OPModelFor(Id), G);
		if ((bGrip || HandW > 0.f) && !Out.bDead && M2 && M2->GetSkeletalMeshAsset())
		{
			if (!bGripInit) { if (const USkeletalMeshSocket* So = M2->GetSkeletalMeshAsset()->FindSocket(TEXT("HandGrip_R"))) { GripSocketRel = So->GetSocketLocalTransform(); bGripInit = true; } }
			if (!bLGripInit) { bLGripInit = true; if (const USkeletalMeshSocket* SL = M2->GetSkeletalMeshAsset()->FindSocket(TEXT("HandGrip_L"))) GripSocketL = SL->GetSocketLocalTransform(); else GripSocketL = FTransform(FRotator(0, 90, 180), FVector(7.52, -2.53, 0)); }
			Out.bLeftRot = true;
			Out.LeftRot = GripSocketRel.GetRotation() * FQuat(FVector(0, 1, 0), FMath::DegreesToRadians(OPLeftRoll(OPModelFor(Id))));
			Out.LeftSockInv = GripSocketL.Inverse();
			Out.bLeftIK = bGripInit;
			if (HandW > 0.f && FPModel) { const FVector MagPt = OPReload::Cant(RU).RotateVector(FPModel->ReloadHandPoint(RU)); G = bGrip ? FMath::Lerp(G, MagPt, HandW) : MagPt; }
			Out.LeftGrip = GripSocketRel.TransformPosition(G);
			Out.LeftIKW = (!bFP && (Out.bReloading || GetWorld()->GetTimeSeconds() - LastEquipVisual < 0.5)) ? 0.f : (bGrip ? 1.f : HandW);
		}
	}
	Out.ReloadTime = Id != EOPWeaponId::None ? OPWeapon(Id).ReloadTime : 2.2f;
}

void AOPCharacter::OnShotVisual()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	++FireCounter;
	LastShotVisual = GetWorld()->GetTimeSeconds();
	{	// half of the kick is there at once, the rest comes in the next hundredths of a second; every weapon has its own size and speed
		EOPWeaponId Id = Weapon ? Weapon->GetCurrent() : EOPWeaponId::None;
#if !UE_BUILD_SHIPPING
		if (Dbg.bOn) Id = Dbg.W;
#endif
		const FOPWeaponStats& St = OPWeapon(Id);
		KickSpeed = St.HandSpeed;
		auto Hit = [&St](OPRecoil::FSpring& S, float A) { S.X += 0.5f * A; S.V += 1.7f * A * St.HandSpeed; };
		Hit(KickBack, St.HandBack); Hit(KickUp, St.HandUp); Hit(KickRoll, (FireCounter & 1) ? St.HandRoll : -St.HandRoll);
	}
	if (TPModel) TPModel->FlashMuzzle();
	if (FPModel) FPModel->FlashMuzzle();
	OPFx::MuzzleGlow(GetWorld(), GetMuzzleWorld(), IsLocallyControlled() && IsPlayerControlled());
}

FVector AOPCharacter::GetMuzzleWorld() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const bool bViewed = PC && PC->GetViewTarget() == this && FPModel && FPModel->GetModel() != EOPModel::None;
	if (bViewed) return FPModel->GetMuzzleWorld();
	if (TPModel && TPModel->GetModel() != EOPModel::None) return TPModel->GetMuzzleWorld();
	return GetEye();
}

void AOPCharacter::UpdateModels()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bViewed = PC && PC->GetViewTarget() == this && IsAlive();
	const EOPModel M = CurrentModel();
	if ((uint8)M != ModelShown) { ModelReloadAge = 0.f;   // another weapon: its reload (if any) starts from the beginning
		if (ModelShown != 255) { ++EquipCounter; LastEquipVisual = GetWorld()->GetTimeSeconds(); } ModelShown = (uint8)M; }
	TPModel->SetModel(M, false);
	FPModel->SetModel(bViewed ? M : EOPModel::None, true);
	{
		bool bRel = Weapon && Weapon->IsReloading();
		float Len = Weapon ? FMath::Max(0.5f, OPWeapon(Weapon->GetCurrent()).ReloadTime) : 1.5f;
#if !UE_BUILD_SHIPPING
		if (Dbg.bOn) { bRel = Dbg.bReload; Len = FMath::Max(0.5f, OPWeapon(Dbg.W).ReloadTime); }
#endif
		ModelReloadAge = bRel ? ModelReloadAge + GetWorld()->GetDeltaSeconds() : 0.f;
		const float U = bRel ? FMath::Clamp(ModelReloadAge / Len, 0.f, 1.f) : -1.f;
		ReloadU = U;
		TPModel->SetAnimState(U); FPModel->SetAnimState(U);
		const FQuat Ct = OPReload::Cant(U);
		if (!FPModel->GetRelativeRotation().Quaternion().Equals(Ct, 1e-4f) && (U >= 0.f || bCanted)) { FPModel->SetRelativeRotation(Ct); bCanted = U >= 0.f; }
	}
	const bool bScoped = Weapon && Weapon->IsScoped();
	const bool bShowArms = bViewed && !bScoped;
	if (FPArms->IsVisible() != bShowArms) FPArms->SetVisibility(bShowArms, true);
	if (FPArms->IsComponentTickEnabled() != bViewed) FPArms->SetComponentTickEnabled(bViewed);
}

void AOPCharacter::UpdateFirstPerson(float DT)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || PC->GetViewTarget() != this || !FPArms->IsVisible()) return;
	// mouse sway: the arms lag behind the view, then spring back
	const FRotator Ctrl = GetControlRotation();
	const FVector2D Look(Ctrl.Yaw, Ctrl.Pitch);
	FVector2D D(FMath::FindDeltaAngleDegrees(PrevLook.X, Look.X), FMath::FindDeltaAngleDegrees(PrevLook.Y, Look.Y));
	PrevLook = Look;
	if (DT > 1e-4f) D = D.ClampAxes(-12.f, 12.f);
	Sway = FMath::Vector2DInterpTo(Sway + D * 0.05f, FVector2D::ZeroVector, DT, 16.f);   // small fast-settling sway; arms hang on the camera which takes the control rotation in the same frame
	// kick spring (visual only)
	const float SpringDT = FMath::Min(DT, 1.f / 30.f);   // a long frame must not blow the springs up (the arms flew off for a frame)
	KickBack.Step(KickSpeed, DT); KickUp.Step(KickSpeed, DT); KickRoll.Step(KickSpeed, DT);
	// jump / land dip
	const UCharacterMovementComponent* M = GetCharacterMovement();
	const float VZ = VisVel.Z;
	const float DipTarget = FMath::Clamp(-VZ * 0.004f, -2.5f, 2.5f);
	DipVel += ((DipTarget - DipZ) * 260.f - DipVel * 20.f) * SpringDT; DipZ += DipVel * SpringDT;
	// bob
	const float Spd = (M && M->IsMovingOnGround()) ? VisVel.Size2D() : 0.f;
	BobTime += DT * (Spd > 10.f ? 7.f + Spd * 0.006f : 0.f);
	const float Amp = FMath::Clamp(Spd / 500.f, 0.f, 1.f);
	const float Breath = FMath::Sin((float)GetWorld()->GetTimeSeconds() * 1.7f) * 0.18f;
	// anchor: put the right hand (weapon grip) at a fixed spot in front of the camera whatever the clip does to the body
	const FQuat MeshRot = FPArms->GetRelativeRotation().Quaternion();
	if (FPArms->DoesSocketExist(TEXT("HandGrip_R")))
	{
		const bool bIdle = !(Weapon && Weapon->IsReloading()) && FPModel->GetModel() != EOPModel::None && (GetWorld()->GetTimeSeconds() - LastShotVisual) > 0.45 && (GetWorld()->GetTimeSeconds() - LastEquipVisual) > 0.7
#if !UE_BUILD_SHIPPING
			&& !Dbg.bReload
#endif
			;
		if (bIdle) { const FTransform ST = FPArms->GetSocketTransform(TEXT("HandGrip_R"), RTS_Component); AnchorHand = ST.GetLocation(); AnchorRot = ST.GetRotation(); bAnchor = true; }
	}
	const bool bPistol = FPModel->GetModel() == EOPModel::Pistol || FPModel->GetModel() == EOPModel::HeavyPistol;
	const EOPModel Held = FPModel->GetModel();
	const bool bSmallItem = Held == EOPModel::Smoke || Held == EOPModel::Flash || Held == EOPModel::Charge;   // tiny: at the rifle grip they would sit below the screen
	const FVector Target = GFPOff() + (bPistol ? FVector(-6.f, -4.f, 8.f) : bSmallItem ? FVector(-2.f, -3.f, 12.f) : FVector::ZeroVector);
	// weapon frame -> camera frame: weapon +Y (muzzle) = camera forward, plus a slight turn toward the centre
	const FQuat Wanted = FRotator(KickUp.X, 0.f, KickRoll.X).Quaternion() * FRotator(GFPRot().X - Sway.Y * 0.3f, -90.f + GFPRot().Y + Sway.X * 0.5f, GFPRot().Z).Quaternion();
	const FQuat Rm = Wanted;
	const float FPS = GFPScale();
	const FVector Hand = (bAnchor ? AnchorHand : FVector(0, 30, 130)) * FPS;
	if (FMath::Abs(FPArms->GetRelativeScale3D().X - FPS) > 0.001f) FPArms->SetRelativeScale3D(FVector(FPS));
	// procedural reload / draw (view model only; no clips, so the arms can never tear or swing through the camera)
	const bool bRel = (Weapon && Weapon->IsReloading())
#if !UE_BUILD_SHIPPING
		|| Dbg.bReload
#endif
		;
	// phase of the reload, the same one the magazine uses (UpdateModels)
	const float Ru = bRel ? FMath::Max(ReloadU, 0.f) : 0.f;
	const float RelW = OPReload::Window(Ru, 0.f, 0.14f, 0.84f, 1.f);
	const float DrawLen = 0.35f;
	const float DrawAge = FMath::Clamp((float)(GetWorld()->GetTimeSeconds() - LastEquipVisual) / DrawLen, 0.f, 1.f);
	const float DrawW = 1.f - FMath::SmoothStep(0.f, 1.f, DrawAge);
	// reload: the gun comes up and toward the middle of the lower half (never near the crosshair); it is canted inside the hand (UpdateModels), the arms
	// themselves only move. The draw tilt is a rotation about the CAMERA (not about the hand): the torso of the arms mesh stays behind the near plane
	const FQuat Qrel = FRotator(-12.f * DrawW, 0.f, 10.f * DrawW).Quaternion();
	const FVector RelPos = FVector(7.f, -4.f, bPistol ? 3.f : 6.f) * RelW + FVector(-1.f, 0.f, 1.6f) * (bRel ? OPReload::Click(Ru) : 0.f);
	const FQuat Wanted2 = Qrel * Wanted;
	const FVector Aim = Qrel.RotateVector(Target + FVector(0, 0, -12.f * DrawW)) + RelPos + FVector(-KickBack.X, FMath::Sin(BobTime) * 0.7f * Amp + Sway.X * -0.4f, FMath::Abs(FMath::Sin(BobTime)) * -0.9f * Amp + Breath + DipZ - Sway.Y * 0.4f);
	const FQuat Rf = Wanted2;
	FPArms->SetRelativeLocationAndRotation(Aim - Rf.RotateVector(Hand), Rf.Rotator());
}

void AOPCharacter::UpdateTeamCollision()
{
	const EOPTeam My = GetTeam();
	const bool bDm = OPIsDeathmatch(GetWorld());   // nobody walks through anybody there
	if (My == CachedMyTeam && bDm == bCachedDm) return;
	CachedMyTeam = My; bCachedDm = bDm;
	UCapsuleComponent* Cap = GetCapsuleComponent();
	Cap->SetCollisionObjectType(My == EOPTeam::Attack ? OP_PAWN_ATTACK : (My == EOPTeam::Defend ? OP_PAWN_DEFEND : ECC_Pawn));
	Cap->SetCollisionResponseToChannel(OP_PAWN_ATTACK, My == EOPTeam::Attack && !bDm ? ECR_Ignore : ECR_Block);
	Cap->SetCollisionResponseToChannel(OP_PAWN_DEFEND, My == EOPTeam::Defend && !bDm ? ECR_Ignore : ECR_Block);
}

// Team glow strength (the colours are OPNight::EnemyLin / AllyLin). Gains stay under the bloom threshold, so nothing bleeds round cover.
namespace
{
	constexpr float EnemyGlow = 1.55f, AllyGlow = 0.95f;
	constexpr float EnemyRim = 0.70f, AllyRim = 0.38f;
	enum : uint8 { LookAlly, LookEnemy, LookOwn, LookProtected, LookBody };
	constexpr float OwnArmsGlow = 0.13f, OwnArmsRim = 0.10f;
}

void AOPCharacter::RefreshColors()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AOPPlayerState* LocalPS = PC ? PC->GetPlayerState<AOPPlayerState>() : nullptr;
	EOPTeam My = GetTeam();
	const bool bDm = OPIsDeathmatch(GetWorld());
	if (bDm && My == EOPTeam::None && !IsAlive() && bColorInit && LastLook == LookBody) return;   // a body whose player is already back: stays as it is
	bool bEnemy = OPIsEnemy(LocalPS, GetPlayerState());
#if !UE_BUILD_SHIPPING
	if (Dbg.bOn) { bEnemy = Dbg.bEnemy; My = Dbg.bDefend ? EOPTeam::Defend : EOPTeam::Attack; }
#endif
	ApplyTeamMeshes(My);
	uint8 Look = bEnemy ? LookEnemy : LookAlly;
	if (bDm) Look = !IsAlive() ? LookBody : (LocalPS && LocalPS == GetPlayerState() ? LookOwn : (bProtected ? LookProtected : LookEnemy));
	const bool bDirty = !bColorInit || Look != LastLook;
	if (bDirty)
	{
		bColorInit = true; LastLook = Look;
		if (bDm) bEnemy = Look != LookOwn;
		// the enemy / ally glow is the viewer's: panels on chest, head and limbs plus a rim around the whole body
		const FLinearColor Team = Look == LookOwn ? OPDm::OwnGlow : (Look == LookProtected ? OPDm::ProtectGlow : (bEnemy ? OPNight::EnemyLin : OPNight::AllyLin));
		auto Apply = [&](const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Arr, float Glow, float Rim, float Key)
		{
			for (UMaterialInstanceDynamic* Mat : Arr)
			{
				if (!Mat) continue;
				Mat->SetVectorParameterValue(TEXT("TeamColor"), Team);
				Mat->SetScalarParameterValue(TEXT("Glow"), Glow);
				Mat->SetScalarParameterValue(TEXT("RimStrength"), Rim);
				Mat->SetScalarParameterValue(TEXT("Key"), Key);
			}
		};
		if (Look == LookBody) Apply(BodyMats, 0.25f, 0.12f, 0.f);                  // no target any more
		else if (Look == LookProtected) Apply(BodyMats, EnemyGlow, 1.6f, 0.f);
		else Apply(BodyMats, bEnemy ? EnemyGlow : AllyGlow, bEnemy ? EnemyRim : AllyRim, 0.f);
		Apply(ArmsMats, OwnArmsGlow, OwnArmsRim, 1.f);
	}
	// a team mate (no collision between mates) closer than 60 cm to the camera must not show the inside of its mesh
	if (PC && PC->PlayerCameraManager && PC->GetViewTarget() != this)
	{
		const FVector CamP = PC->PlayerCameraManager->GetCameraLocation();
		const bool bNear = FVector::DistSquared2D(CamP, GetActorLocation()) < FMath::Square(60.f) && FMath::Abs(CamP.Z - GetActorLocation().Z) < 100.f;
		if (bNear != bMateHidden) { bMateHidden = bNear; GetMesh()->SetVisibility(!bNear, true); TPModel->SetVisibility(!bNear, true); }
	}
}

// The spectator sees what the body does: on the drawn (interpolated) body, at its standing or crouched eye height, with the pitch
// the player aims with (a pawn without a local controller would otherwise give the camera no pitch at all).
bool AOPCharacter::UpdateSpectatorCamera()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bWatched = Camera && PC && PC->IsLocalController() && PC->GetViewTarget() == this && PC->GetPawn() != this;
	if (!bWatched)
	{
		if (bSpectatorCam)
		{
			bSpectatorCam = false;
			Camera->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
			Camera->SetUsingAbsoluteRotation(false);
			Camera->bUsePawnControlRotation = true;
		}
		return false;
	}
	if (!bSpectatorCam)
	{
		bSpectatorCam = true;
		Camera->bUsePawnControlRotation = false;
		Camera->SetUsingAbsoluteRotation(true);
		Camera->AttachToComponent(VisualRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Camera->ClearAdditiveOffset();
		Camera->SetFieldOfView(OPFov(false));
		Camera->SetWorldRotation(FRotator(0.f, VisualRoot->GetComponentRotation().Yaw, 0.f));
	}
	if (!IsAlive()) return true;   // keep looking from where he fell
	Camera->SetRelativeLocation(FVector(0, 0, (bVisState ? VisHalfHeight : GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) - EyeBelowTop));
	const float Pitch = FRotator::NormalizeAxis(Controller ? Controller->GetControlRotation().Pitch : GetBaseAimRotation().Pitch);
	Camera->SetWorldRotation(FRotator(Pitch, VisualRoot->GetComponentRotation().Yaw, 0.f));
	return true;
}

void AOPCharacter::Tick(float DT)
{
	Super::Tick(DT);
	UpdateTeamCollision();
	UCapsuleComponent* Cap = GetCapsuleComponent();
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	if (GetNetMode() != NM_DedicatedServer)
	{
#if !UE_BUILD_SHIPPING
		if (OPStudioActive() && IsLocallyControlled()) OPStudioTick(this);
#endif
		UpdateVisualVelocity();
		UpdateCorpse(DT);
#if !UE_BUILD_SHIPPING
		{
			static const bool bLive = FParse::Param(FCommandLine::Get(), TEXT("OPMeasureLive"));
			if (bLive && IsAlive() && GetController() != GetWorld()->GetFirstPlayerController())
			{
				LiveMeasT += DT;
				if (LiveMeasT > 0.7f)
				{
					LiveMeasT = 0.f;
					const FVector V = GetVelocity();
					LogVisible(FString::Printf(TEXT("LIVE %s spd %.0f crouch %d pitch %.0f"), *GetName(), V.Size2D(), (int32)(GetCapsuleComponent()->GetScaledCapsuleHalfHeight() < 80.f), FRotator::NormalizeAxis(GetBaseAimRotation().Pitch)));
				}
			}
		}
#endif
		RefreshColors();
		UpdateModels();
		UpdateFirstPerson(DT);
#if !UE_BUILD_SHIPPING
		if (GShowHit() && IsAlive() && !IsLocallyControlled() && !(GetWorld()->GetFirstPlayerController() && GetWorld()->GetFirstPlayerController()->GetViewTarget() == this))
		{
			const FOPHitShapes S = FOPHitShapes::Make(HH);
			const FQuat Q(FRotator(0.f, GetActorRotation().Yaw, 0.f));
			const FVector C = Cap->GetComponentLocation();
			DrawDebugBox(GetWorld(), C + Q.RotateVector(S.BodyCenter), S.BodyExtent, Q, FColor::Green, false, -1.f, SDPG_Foreground, 0.6f);
			DrawDebugBox(GetWorld(), C + Q.RotateVector(S.HeadCenter), S.HeadExtent, Q, FColor::Yellow, false, -1.f, SDPG_Foreground, 0.6f);
		}
#endif
	}
	if (GetNetMode() != NM_DedicatedServer && !bDeathStarted && IsAlive()) TickFootSounds(DT);

	if (GetNetMode() != NM_DedicatedServer && UpdateSpectatorCamera()) return;
	if (!IsLocallyControlled() || !Camera) return;
	Camera->SetRelativeLocation(FVector(0, 0, HH - EyeBelowTop + CamSmooth));
	const bool bScoped = Weapon && Weapon->IsScoped();
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, OPFov(bScoped), DT, 30.f));
	Camera->ClearAdditiveOffset();
	{ const FRotator Sh = OPFx::GetShake(GetWorld(), Camera->GetComponentLocation()); Camera->AddAdditiveOffset(FTransform(FRotator(ViewPunch.Y + Sh.Pitch, ViewPunch.X + Sh.Yaw, Sh.Roll)), 0.f); }
}


// Corpse: once the fall animation has settled, put the lowest visible vertex on the floor (the gear is thicker than the bare mannequin the clip
// was tuned for) and drop the weapon next to the body, lying flat.
void AOPCharacter::UpdateCorpse(float DT)
{
	bool bDeadNow = !IsAlive();
#if !UE_BUILD_SHIPPING
	if (Dbg.bOn && Dbg.bDead) bDeadNow = true;
#endif
	if (!bDeadNow) { CorpseT = 0.f; bCorpseDone = false;
		if (bCorpseInit) { bCorpseInit = false; GetMesh()->SetRelativeLocationAndRotation(CorpseMeshRel0, CorpseMeshRot0); }
		if (bWeaponDropped)
		{
			bWeaponDropped = false;
			if (TPModel) { TPModel->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("HandGrip_R")); TPModel->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator); }
		}
		return; }
	CorpseT += DT;
	USkeletalMeshComponent* M = GetMesh(); UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!bCorpseInit && M)
	{
		// The body falls in a direction fixed by the death variant (back for 0-3, right for 4, left for 5). Next to a wall that would put it inside the wall: turn the whole body by a multiple of
		// 90 degrees to the first direction with room (short traces against the static map at 40 and 100 cm, 190 cm long; the same on every client, no physics). If every side is blocked,
		// take the roomiest one and slide the body away from the wall.
		bCorpseInit = true; CorpseMeshRel0 = M->GetRelativeLocation(); CorpseMeshRot0 = M->GetRelativeRotation(); CorpseYaw = 0.f;
#if !UE_BUILD_SHIPPING
		const int32 V = FMath::Clamp(Dbg.bOn ? Dbg.Variant : DeathVariant, 0, 5);
#else
		const int32 V = FMath::Clamp(DeathVariant, 0, 5);
#endif
		const FVector Base = V <= 3 ? FVector(-1, 0, 0) : (V == 4 ? FVector(0, 1, 0) : FVector(0, -1, 0));
		const float Yaw0 = VisualRoot ? VisualRoot->GetComponentRotation().Yaw : GetActorRotation().Yaw;
		const FVector O = Cap->GetComponentLocation(); const double FloorZ = O.Z - Cap->GetScaledCapsuleHalfHeight();
		FCollisionQueryParams QP(SCENE_QUERY_STAT(CorpseRoom), false, this);
		// the laid out body is centred on the hips: the head reaches ~100 cm in the fall direction, the feet ~105 cm the other way. Both have to be free.
		constexpr float Ahead = 100.f, Behind = 105.f;
		auto Free = [&](const FVector& D, float Len) -> float
		{
			float Best = Len;
			for (float H : { 40.f, 100.f })
			{
				FHitResult Hit; const FVector A(O.X, O.Y, FloorZ + H);
				if (GetWorld()->LineTraceSingleByChannel(Hit, A, A + D * Len, ECC_WorldStatic, QP)) Best = FMath::Min(Best, Hit.Distance);
			}
			return Best;
		};
		const float Tries[4] = { 0.f, 90.f, -90.f, 180.f };
		float BestMargin = -1e9f, Shift = 0.f;
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector D = FRotator(0, Yaw0 + Tries[k], 0).RotateVector(Base);
			const float F = Free(D, Ahead), B = Free(-D, Behind);
			const float Margin = FMath::Min(F - Ahead, B - Behind);
			if (Margin > BestMargin) { BestMargin = Margin; CorpseYaw = Tries[k]; Shift = (F < Ahead) ? -(Ahead - F) : (Behind - B); }
			if (Margin >= -1.f) break;
		}
		if (BestMargin < -1.f) M->AddWorldOffset(FRotator(0, Yaw0 + CorpseYaw, 0).RotateVector(Base) * FMath::Clamp(Shift, -100.f, 100.f));   // boxed in: slide off the nearer wall
		if (CorpseYaw != 0.f) M->SetRelativeRotation(FRotator(CorpseMeshRot0.Pitch, CorpseMeshRot0.Yaw + CorpseYaw, CorpseMeshRot0.Roll));
		// killed in mid-jump: the capsule stays where it was (movement is off), so the drawn body has to fall by itself
		CorpseDrop = 0.f; CorpseFallen = 0.f;
		FHitResult Under;
		if (GetWorld()->LineTraceSingleByChannel(Under, O, FVector(O.X, O.Y, FloorZ - 400.0), ECC_WorldStatic, QP)) CorpseDrop = FMath::Max(0.f, (float)(FloorZ - Under.ImpactPoint.Z));
	}
	if (M && CorpseFallen < CorpseDrop)
	{
		const float Want = FMath::Min(CorpseDrop, 490.f * CorpseT * CorpseT);
		M->AddWorldOffset(FVector(0, 0, CorpseFallen - Want));
		CorpseFallen = Want;
	}
	if (bCorpseDone || CorpseT < 1.1f || !M || !M->GetSkeletalMeshRenderData() || !TPModel) return;
	const FSkeletalMeshLODRenderData& LOD = M->GetSkeletalMeshRenderData()->LODRenderData[0];
	const FSkinWeightVertexBuffer* SW = M->GetSkinWeightBuffer(0);
	if (!SW) return;
	M->RefreshBoneTransforms();
	const TArray<FTransform>& CS = M->GetComponentSpaceTransforms();
	const TArray<FMatrix44f>& Inv = M->GetSkeletalMeshAsset()->GetRefBasesInvMatrix();
	TArray<FMatrix> Skin; Skin.SetNum(CS.Num());
	for (int32 b = 0; b < CS.Num() && b < Inv.Num(); ++b) Skin[b] = FMatrix(Inv[b]) * CS[b].ToMatrixWithScale();
	const FTransform MT = M->GetComponentTransform();
	double MinZ = 1e18;
	for (const FSkelMeshRenderSection& Sec : LOD.RenderSections)
		for (uint32 k = 0; k < Sec.NumVertices; k += 2)
		{
			const uint32 i = Sec.BaseVertexIndex + k;
			const FVector Rest(LOD.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(i));
			// the pack on the back does not hold the body up (it lay hovering 10 cm over the floor): it goes under, out of sight, and the back rests on the floor
			if (FMath::Abs(Rest.X) > 24.0 || (Rest.Y < -15.8 && Rest.Z > 98.0 && Rest.Z < 147.0)) continue;   // nor do the elbows
			FVector Pos = FVector::ZeroVector;
			for (int32 w = 0; w < MAX_TOTAL_INFLUENCES; ++w)
			{
				const float Wt = SW->GetBoneWeight(i, w) / 65535.f;
				if (Wt <= 0.f) continue;
				Pos += Skin[Sec.BoneMap[SW->GetBoneIndex(i, w)]].TransformPosition(Rest) * Wt;
			}
			MinZ = FMath::Min(MinZ, MT.TransformPosition(Pos).Z);
		}
	const double Floor = Cap->GetComponentLocation().Z - Cap->GetScaledCapsuleHalfHeight() - CorpseDrop;
	M->AddWorldOffset(FVector(0, 0, Floor + 0.5 - MinZ));
	// weapon beside the body, flat, grip on the floor
	const FVector Right = FRotator(0, GetActorRotation().Yaw + CorpseYaw, 0).RotateVector(FVector(0, 1, 0));
	TPModel->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	TPModel->SetWorldLocationAndRotation(FVector(Cap->GetComponentLocation().X, Cap->GetComponentLocation().Y, Floor + 5.f) + Right * 48.f - FRotator(0, GetActorRotation().Yaw, 0).RotateVector(FVector(0, 1, 0)) * 0.f,
		FRotator(0.f, GetActorRotation().Yaw - 90.f + 30.f, 0.f));
	bCorpseDone = true; bWeaponDropped = true;
}

#if !UE_BUILD_SHIPPING
void AOPCharacter::LogHeadTable(const FString& Tag)
{
	USkeletalMeshComponent* M = GetMesh();
	if (!M) return;
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	M->RefreshBoneTransforms();
	const FTransform CT(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetCapsuleComponent()->GetComponentLocation());
	const FVector P = CT.InverseTransformPosition(M->GetSocketTransform(TEXT("head")).TransformPosition(OPHead::BoneLocal()));
	float AirT = 0.f, LandT = 99.f;
	if (UOPAnimInstance* AI = Cast<UOPAnimInstance>(M->GetAnimInstance())) AI->GetAirLand(AirT, LandT);
	UE_LOG(LogTemp, Display, TEXT("OPHT %s | %.2f %.2f %.2f | %.4f %.4f"), *Tag, P.X, P.Y, P.Z, AirT, LandT);
}

void AOPCharacter::LogVisible(const FString& Tag)
{
	USkeletalMeshComponent* M = GetMesh(); UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!M || !M->GetSkeletalMeshRenderData()) { UE_LOG(LogTemp, Display, TEXT("OPMEAS no render data %s"), *Tag); return; }
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	const FTransform CT(FRotator(0.f, GetActorRotation().Yaw, 0.f), Cap->GetComponentLocation());
	// real skinned vertices, region id in the vertex colour alpha: 0.2 head, 0.6 torso (pelvis, spine, clavicles), 1 rest
	// own CPU skinning from the current component-space bone transforms (GetCPUSkinnedVertices returned a stale pose)
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	M->RefreshBoneTransforms();
	const FSkeletalMeshLODRenderData& LOD = M->GetSkeletalMeshRenderData()->LODRenderData[0];
	const FColorVertexBuffer& Col = LOD.StaticVertexBuffers.ColorVertexBuffer;
	const TArray<FTransform>& CS = M->GetComponentSpaceTransforms();
	const TArray<FMatrix44f>& Inv = M->GetSkeletalMeshAsset()->GetRefBasesInvMatrix();
	const FSkinWeightVertexBuffer* SW = M->GetSkinWeightBuffer(0);
	FVector HMn(1e9, 1e9, 1e9), HMx(-1e9, -1e9, -1e9), TMn = HMn, TMx = HMx;
	const bool bCol = SW && Col.GetNumVertices() == LOD.GetNumVertices();
	if (bCol)
	{
		TArray<FMatrix> Skin; Skin.SetNum(CS.Num());
		for (int32 b = 0; b < CS.Num() && b < Inv.Num(); ++b) Skin[b] = FMatrix(Inv[b]) * CS[b].ToMatrixWithScale();
		for (const FSkelMeshRenderSection& Sec : LOD.RenderSections)
			for (uint32 k = 0; k < Sec.NumVertices; ++k)
			{
				const uint32 i = Sec.BaseVertexIndex + k;
				const FVector Rest(LOD.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(i));
				FVector Pos = FVector::ZeroVector;
				for (int32 w = 0; w < MAX_TOTAL_INFLUENCES; ++w)
				{
					const float Wt = SW->GetBoneWeight(i, w) / 65535.f;
					if (Wt <= 0.f) continue;
					const int32 Bone = Sec.BoneMap[SW->GetBoneIndex(i, w)];
					Pos += Skin[Bone].TransformPosition(Rest) * Wt;
				}
				const uint8 A = Col.VertexColor(i).A;
				const FVector P = CT.InverseTransformPosition(M->GetComponentTransform().TransformPosition(Pos));
				if (A < 80) { HMn = HMn.ComponentMin(P); HMx = HMx.ComponentMax(P); }
				else if (A < 180) { TMn = TMn.ComponentMin(P); TMx = TMx.ComponentMax(P); }
			}
	}
	{
		FVector G; const EOPModel Mo = TPModel->GetModel();
		if (TPModel && OPLeftGrip(Mo, G))
		{
			const FVector GW = TPModel->GetComponentTransform().TransformPosition(G);
			const FVector HL = M->GetBoneLocation(TEXT("hand_l"));
			UE_LOG(LogTemp, Display, TEXT("OPLHAND %s dist %.1f delta(local to weapon) %s"), *Tag, FVector::Dist(GW, HL), *TPModel->GetComponentTransform().InverseTransformPosition(HL).ToString());
		}
	}
	const FOPHitShapes S = FOPHitShapes::Make(HH, Dbg.bOn ? Dbg.Pitch : FRotator::NormalizeAxis(GetBaseAimRotation().Pitch), Dbg.bOn ? Dbg.Speed : GetVelocity().Size2D());
	const FVector BMn = S.BodyCenter - S.BodyExtent, BMx = S.BodyCenter + S.BodyExtent, BHMn = S.HeadCenter - S.HeadExtent, BHMx = S.HeadCenter + S.HeadExtent;
	UE_LOG(LogTemp, Display, TEXT("OPMEAS %s HH=%.0f col=%d | head vis X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] box X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] | torso vis X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] box X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f]"),
		*Tag, HH, bCol, HMn.X, HMx.X, HMn.Y, HMx.Y, HMn.Z, HMx.Z, BHMn.X, BHMx.X, BHMn.Y, BHMx.Y, BHMn.Z, BHMx.Z,
		TMn.X, TMx.X, TMn.Y, TMx.Y, TMn.Z, TMx.Z, BMn.X, BMx.X, BMn.Y, BMx.Y, BMn.Z, BMx.Z);
}
#endif

#if !UE_BUILD_SHIPPING
void AOPCharacter::LogFPNear(const FString& Tag)
{
	if (!FPArms || !Camera) return;
	const FTransform CT = Camera->GetComponentTransform();
	float MinX = 1e9f; FString Who; float MaxAbsY = 0.f;
	for (const TCHAR* B : { TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"), TEXT("hand_r"), TEXT("spine_05"), TEXT("neck_01") })
	{
		const FVector P = CT.InverseTransformPosition(FPArms->GetBoneLocation(FName(B)));
		if (P.X < MinX) { MinX = P.X; Who = B; }
	}
	// the draw is scaled about the camera by FirstPersonScale (0.5): visual distance = 0.5 * X
	UE_LOG(LogTemp, Display, TEXT("OPFPNEAR %s minfwd %.1f (visual %.1f) bone %s"), *Tag, MinX, MinX * 0.5f, *Who);
}
#endif
