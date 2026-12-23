#include "OPCharacter.h"
#include "OPLight.h"
#include "OPSettings.h"
#include "OPFx.h"
#include "OPBotController.h"
#include "OPMovementComponent.h"
#include "OPWeaponComponent.h"
#include "OPLagCompComponent.h"
#include "OPGameState.h"
#include "OPGameMode.h"
#include "OPBomb.h"
#include "OPMap.h"
#include "EngineUtils.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "OPAnim.h"
#include "OPStyle.h"
#include "Engine/SkeletalMeshSocket.h"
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
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetupAttachment(VisualRoot);
	Body->SetRelativeLocationAndRotation(FVector(0, 0, -90.f), FRotator(0, -90.f, 0));
	if (BodyMesh.Succeeded()) Body->SetSkeletalMesh(BodyMesh.Object);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UOPAnimInstance::StaticClass());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation; // invisible to its owner, still casts the shadow
	Body->bEnableUpdateRateOptimizations = true;
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bCastDynamicShadow = true;

	// ---- first person arms (same mannequin, only arms visible), rendered with the first person FOV and depth scale
	FPArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPArms"));
	FPArms->SetupAttachment(Camera);
	if (BodyMesh.Succeeded()) FPArms->SetSkeletalMesh(BodyMesh.Object);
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

void AOPCharacter::BuildGear(bool bFirstPerson)
{
	USkeletalMeshComponent* SkM = bFirstPerson ? FPArms.Get() : GetMesh();
	if (!SkM || !SkM->GetSkeletalMeshAsset()) return;
	const FReferenceSkeleton& RS = SkM->GetSkeletalMeshAsset()->GetRefSkeleton();
	auto RefCS = [&](FName B, bool& bOk) -> FTransform
	{
		int32 I = RS.FindBoneIndex(B); bOk = I != INDEX_NONE;
		FTransform T = FTransform::Identity;
		while (I != INDEX_NONE) { T = T * RS.GetRefBonePose()[I]; I = RS.GetParentIndex(I); }
		return T;
	};
	// painted mid tones (sRGB as seen on screen): slate armour, warm tan pouches, dark-grey straps, team accent
	const FLinearColor Helm(0.34f, 0.38f, 0.43f), Vest(0.30f, 0.34f, 0.39f), Strap(0.20f, 0.22f, 0.26f), Tan(0.52f, 0.46f, 0.34f), Pad(0.40f, 0.44f, 0.50f), Glove(0.24f, 0.26f, 0.30f), Trim(0.55f, 0.59f, 0.64f);
	const FLinearColor White(1, 1, 1);
	// Part in mesh-space axes (X side, Y forward, Z up), centre given relative to the bone, optionally towards a child bone
	auto Add = [&](const TCHAR* Bone, const TCHAR* Child, float Along, FVector Off, FVector Size, UStaticMesh* Shape, FLinearColor Col, float Met, float Rg, bool bTeam, bool bShadow, FRotator Rot = FRotator::ZeroRotator) -> UStaticMeshComponent*
	{
		bool bOk, bOk2; const FTransform B = RefCS(FName(Bone), bOk); if (!bOk) return nullptr;
		FVector Centre = B.GetLocation() + Off;
		if (Child) { const FTransform Ch = RefCS(FName(Child), bOk2); if (bOk2) Centre += (Ch.GetLocation() - B.GetLocation()) * Along; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		C->SetStaticMesh(Shape); C->SetMobility(EComponentMobility::Movable); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false);
		UMaterialInstanceDynamic* M = OPPropMaterial(C, Col, Met, Rg, 0.f, 0.9f);
		if (bTeam) GearTeam.Add(M);
		C->SetMaterial(0, M);
		C->SetupAttachment(SkM, FName(Bone));
		C->SetRelativeLocationAndRotation(B.InverseTransformPosition(Centre), B.GetRotation().Inverse() * Rot.Quaternion());
		C->SetRelativeScale3D(Size / 100.f);
		if (bFirstPerson) { C->SetCastShadow(false); C->SetOnlyOwnerSee(true); C->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson); }
		else { C->SetCastShadow(bShadow); C->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation); }
		C->RegisterComponent();
		return C;
	};
	UStaticMesh* Cube = OPCube(); UStaticMesh* Sph = OPSphere(); UStaticMesh* Cyl = OPCylinder();
	// gloves (both views): small padded backs of the hands, not balls
	Add(TEXT("hand_l"), TEXT("middle_01_l"), 0.35f, FVector(0, 0, 0.8f), FVector(5.6f, 8.f, 3.6f), Cube, Glove, 0.f, 0.7f, false, false);
	Add(TEXT("hand_r"), TEXT("middle_01_r"), 0.35f, FVector(0, 0, 0.8f), FVector(5.6f, 8.f, 3.6f), Cube, Glove, 0.f, 0.7f, false, false);
	if (bFirstPerson) return;
	// style prototypes: a different head / shoulder silhouette, kept inside the head and body hit boxes
	if (OPStyle() == 1)
	{
		const FLinearColor Glaze(0.93f, 0.91f, 0.86f), Gold(0.86f, 0.66f, 0.26f), Cobalt(0.10f, 0.22f, 0.56f);
		HelmetComp = Add(TEXT("head"), nullptr, 0.f, FVector(0, 1.f, 9.5f), FVector(21.f, 23.f, 23.f), Sph, Glaze, 0.f, 0.12f, false, true);
		Add(TEXT("head"), nullptr, 0.f, FVector(0, 1.f, 9.f), FVector(22.f, 24.f, 2.2f), Sph, Gold, 0.9f, 0.25f, false, false);
		Add(TEXT("head"), nullptr, 0.f, FVector(0, 1.f, 19.f), FVector(8.f, 8.f, 8.f), Sph, White, 0.f, 0.2f, true, false);
		Add(TEXT("head"), nullptr, 0.f, FVector(0, 11.5f, 8.f), FVector(13.f, 2.f, 3.f), Sph, Cobalt, 0.f, 0.1f, false, false);
		for (int32 s = -1; s <= 1; s += 2)
		{
			const TCHAR* Up = s < 0 ? TEXT("upperarm_l") : TEXT("upperarm_r");
			Add(Up, nullptr, 0.f, FVector(s * 2.f, 0, 1.f), FVector(17.f, 17.f, 14.f), Sph, White, 0.f, 0.14f, true, true);
		}
		VestComp = Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 1.f, -4.f), FVector(33.f, 22.f, 32.f), Sph, Glaze, 0.f, 0.12f, false, true);
		Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 10.5f, -3.f), FVector(17.f, 4.f, 19.f), Sph, White, 0.f, 0.15f, true, false);
		Add(TEXT("pelvis"), nullptr, 0.f, FVector(0, 0, 8.f), FVector(32.f, 22.f, 7.f), Cyl, Gold, 0.9f, 0.25f, false, false);
		return;
	}
	if (OPStyle() == 2)
	{
		const FLinearColor Cloth(0.10f, 0.10f, 0.17f);
		auto Glow = [&](const TCHAR* Bone, FVector Off, FVector Size, UStaticMesh* Shape)
		{
			if (UStaticMeshComponent* C = Add(Bone, nullptr, 0.f, Off, Size, Shape, White, 0.f, 0.5f, true, false))
				if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0))) M->SetScalarParameterValue(TEXT("Emissive"), 3.2f);
		};
		// deep hood with a glowing face mask; glowing seams on chest, back, shoulders and shins
		HelmetComp = Add(TEXT("head"), nullptr, 0.f, FVector(0, -0.5f, 10.f), FVector(21.f, 23.f, 24.f), Sph, Cloth, 0.f, 0.9f, false, true);
		Glow(TEXT("head"), FVector(0, 11.2f, 7.5f), FVector(11.f, 1.8f, 3.4f), Cube);
		Glow(TEXT("head"), FVector(0, -0.5f, 21.8f), FVector(2.f, 13.f, 1.6f), Cube);
		VestComp = Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 0.5f, -4.f), FVector(31.f, 20.f, 28.f), Cube, Cloth, 0.f, 0.9f, false, true);
		Glow(TEXT("spine_04"), FVector(0, 10.8f, 1.f), FVector(12.f, 1.4f, 12.f), Cube);
		Glow(TEXT("spine_04"), FVector(0, -10.2f, 1.f), FVector(12.f, 1.4f, 16.f), Cube);
		Glow(TEXT("upperarm_l"), FVector(-6.f, 0, 1.f), FVector(3.f, 7.f, 7.f), Sph);
		Glow(TEXT("upperarm_r"), FVector(6.f, 0, 1.f), FVector(3.f, 7.f, 7.f), Sph);
		Glow(TEXT("calf_l"), FVector(0, 6.5f, -10.f), FVector(3.f, 2.f, 22.f), Cube);
		Glow(TEXT("calf_r"), FVector(0, 6.5f, -10.f), FVector(3.f, 2.f, 22.f), Cube);
		Add(TEXT("pelvis"), nullptr, 0.f, FVector(0, 0, 0.f), FVector(33.f, 23.f, 18.f), Cyl, Cloth, 0.f, 0.9f, false, false);
		return;
	}
	if (OPStyle() == 3)
	{
		const FLinearColor Paper(0.90f, 0.86f, 0.74f), Leather(0.34f, 0.22f, 0.20f);
		// flying cap with round goggles, a long scarf in team colour, satchel
		HelmetComp = Add(TEXT("head"), nullptr, 0.f, FVector(0, -0.5f, 12.f), FVector(20.f, 22.f, 19.f), Sph, Leather, 0.f, 0.9f, false, true);
		for (int32 s = -1; s <= 1; s += 2) Add(TEXT("head"), nullptr, 0.f, FVector(s * 4.6f, 10.6f, 9.5f), FVector(7.f, 3.f, 7.f), Sph, Paper, 0.f, 0.3f, false, false);
		Add(TEXT("spine_05"), nullptr, 0.f, FVector(0, 1.f, 4.f), FVector(25.f, 22.f, 9.f), Cyl, White, 0.f, 0.9f, true, true);
		Add(TEXT("spine_04"), nullptr, 0.f, FVector(7.f, -12.f, -8.f), FVector(9.f, 2.5f, 34.f), Cube, White, 0.f, 0.9f, true, true, FRotator(0.f, 0.f, -12.f));
		VestComp = Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 0.5f, -5.f), FVector(31.f, 20.f, 24.f), Cube, Paper, 0.f, 0.9f, false, true);
		Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 10.3f, -2.f), FVector(13.f, 1.4f, 13.f), Cube, White, 0.f, 0.9f, true, false, FRotator(45.f, 0.f, 0.f));
		Add(TEXT("pelvis"), nullptr, 0.f, FVector(14.f, 0, 2.f), FVector(8.f, 16.f, 16.f), Cube, Leather, 0.f, 0.8f, false, false);
		Add(TEXT("foot_l"), TEXT("ball_l"), 0.4f, FVector(0, 0, 3.f), FVector(11.f, 24.f, 12.f), Cube, Leather, 0.f, 0.8f, false, false);
		Add(TEXT("foot_r"), TEXT("ball_r"), 0.4f, FVector(0, 0, 3.f), FVector(11.f, 24.f, 12.f), Cube, Leather, 0.f, 0.8f, false, false);
		return;
	}
	// helmet: small shell hugging the skull, side plates and a team stripe on top (no brim)
	HelmetComp = Add(TEXT("head"), nullptr, 0.f, FVector(0, 0.5f, 9.5f), FVector(17.5f, 21.f, 15.f), Sph, Helm, 0.15f, 0.55f, false, true);
	Add(TEXT("head"), nullptr, 0.f, FVector(0, 0.5f, 16.8f), FVector(3.2f, 17.f, 2.f), Cube, White, 0.f, 0.4f, true, false);
	Add(TEXT("head"), nullptr, 0.f, FVector(-8.2f, 0.5f, 9.f), FVector(1.6f, 9.f, 5.5f), Cube, White, 0.f, 0.4f, true, false);
	Add(TEXT("head"), nullptr, 0.f, FVector(8.2f, 0.5f, 9.f), FVector(1.6f, 9.f, 5.5f), Cube, White, 0.f, 0.4f, true, false);
	Add(TEXT("head"), nullptr, 0.f, FVector(0, 8.5f, 6.2f), FVector(12.f, 3.f, 3.2f), Cube, Strap, 0.2f, 0.4f, false, false);   // visor strip
	// vest: shell, shoulder straps, team chest plate, pouches, belt
	VestComp = Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 0.5f, -3.f), FVector(32.f, 19.f, 25.f), Cube, Vest, 0.1f, 0.65f, false, true);
	Add(TEXT("spine_04"), nullptr, 0.f, FVector(-9.f, 0.5f, 10.5f), FVector(7.f, 15.f, 3.f), Cube, Pad, 0.1f, 0.6f, false, false);
	Add(TEXT("spine_04"), nullptr, 0.f, FVector(9.f, 0.5f, 10.5f), FVector(7.f, 15.f, 3.f), Cube, Pad, 0.1f, 0.6f, false, false);
	Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 10.2f, 1.f), FVector(15.f, 1.6f, 10.f), Cube, White, 0.f, 0.4f, true, false);
	Add(TEXT("spine_04"), nullptr, 0.f, FVector(0, 10.4f, -8.5f), FVector(26.f, 1.4f, 1.6f), Cube, Trim, 0.2f, 0.4f, false, false);
	Add(TEXT("spine_02"), nullptr, 0.f, FVector(-9.f, 10.f, -1.f), FVector(8.f, 4.f, 9.f), Cube, Tan, 0.1f, 0.7f, false, false);
	Add(TEXT("spine_02"), nullptr, 0.f, FVector(0.f, 10.f, -1.f), FVector(8.f, 4.f, 9.f), Cube, Tan, 0.1f, 0.7f, false, false);
	Add(TEXT("spine_02"), nullptr, 0.f, FVector(9.f, 10.f, -1.f), FVector(8.f, 4.f, 9.f), Cube, Tan, 0.1f, 0.7f, false, false);
	Add(TEXT("pelvis"), nullptr, 0.f, FVector(0, 0, 8.f), FVector(31.f, 20.f, 4.5f), Cube, Strap, 0.1f, 0.6f, false, false);
	Add(TEXT("pelvis"), nullptr, 0.f, FVector(0, 10.2f, 8.f), FVector(5.f, 1.6f, 4.f), Cube, Trim, 0.5f, 0.3f, false, false);
	Add(TEXT("thigh_l"), TEXT("calf_l"), 0.35f, FVector(-6.5f, 0, 0), FVector(4.5f, 8.f, 12.f), Cube, Tan, 0.1f, 0.7f, false, false);
	Add(TEXT("thigh_r"), TEXT("calf_r"), 0.35f, FVector(6.5f, 0, 0), FVector(4.5f, 8.f, 12.f), Cube, Tan, 0.1f, 0.7f, false, false);
	Add(TEXT("calf_l"), nullptr, 0.f, FVector(0, 5.5f, 1.f), FVector(9.f, 6.f, 10.f), Sph, Pad, 0.1f, 0.6f, false, false);
	Add(TEXT("calf_r"), nullptr, 0.f, FVector(0, 5.5f, 1.f), FVector(9.f, 6.f, 10.f), Sph, Pad, 0.1f, 0.6f, false, false);
	Add(TEXT("foot_l"), TEXT("ball_l"), 0.4f, FVector(0, 0, 3.f), FVector(10.f, 24.f, 11.f), Cube, Strap, 0.1f, 0.6f, false, false);
	Add(TEXT("foot_r"), TEXT("ball_r"), 0.4f, FVector(0, 0, 3.f), FVector(10.f, 24.f, 11.f), Cube, Strap, 0.1f, 0.6f, false, false);
	(void)Cyl;
}

void AOPCharacter::BeginPlay()
{
	Super::BeginPlay();
	// one frame, in order: controller input (already before movement), movement, weapon (fires from the new position and aim), then this
	// actor, which puts the view punch on the camera
	Weapon->AddTickPrerequisiteComponent(GetCharacterMovement());
	AddTickPrerequisiteComponent(Weapon);
	USkeletalMeshComponent* Body = GetMesh();
	static UMaterialInterface* SuitBase = nullptr;
	if (!SuitBase)
	{
		SuitBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Suit.M_Suit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		SuitBase = OPStyleMaterial(SuitBase);
		if (SuitBase) SuitBase->AddToRoot();
	}
	if (SuitBase)
	{
		SuitMat = UMaterialInstanceDynamic::Create(SuitBase, this);
		ArmsMat = UMaterialInstanceDynamic::Create(SuitBase, this);
		OPLightBind(GetWorld(), SuitMat); OPLightBind(GetWorld(), ArmsMat);
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i) Body->SetMaterial(i, SuitMat);
		for (int32 i = 0; i < FPArms->GetNumMaterials(); ++i) FPArms->SetMaterial(i, ArmsMat);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		Body->SetComponentTickEnabled(false); FPArms->SetComponentTickEnabled(false);
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
		TPModel->SetComponentTickEnabled(false);
	}
	else
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoGear"))) { BuildGear(false); BuildGear(true); }
		if (ArmsMat) ArmsMat->SetScalarParameterValue(TEXT("AllTeam"), 1.f);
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
	P.bAlive = IsAlive();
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
	const bool bSelf = From && From->GetPawn() == this;
	if (From && !bSelf) FOPBotStats::OnHit(From, Amount);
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
	const float HH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Yaw = VisualRoot->GetComponentRotation().Yaw;
	const FVector V2(VisVel.X, VisVel.Y, 0.f);
	Out.Speed = bFP ? 0.f : V2.Size();
	const FRotator YR(0, Yaw, 0);
	Out.MoveAngle = Out.Speed > 5.f ? FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(V2, YR.RotateVector(FVector(0, 1, 0))), FVector::DotProduct(V2, YR.RotateVector(FVector(1, 0, 0))))) : 0.f;
	Out.AimPitch = FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
	Out.CrouchDrop = bFP ? 0.f : FMath::Max(0.f, 90.f - HH) * 1.15f;
	const UCharacterMovementComponent* M = GetCharacterMovement();
	Out.bFalling = M && M->IsFalling();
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
		Out.CrouchDrop = (Dbg.bCrouch && !bFP) ? 29.f : 0.f; Out.bDead = Dbg.bDead; Out.DeathVariant = Dbg.Variant; Out.bReloading = Dbg.bReload; Out.bFalling = false;
	}
#endif
	Out.Set = OPAnimSetFor(Id);
	{
		FVector G; Out.bLeftIK = false;
		const USkeletalMeshComponent* M2 = bFP ? FPArms.Get() : GetMesh();
		if (OPLeftGrip(OPModelFor(Id), G) && !Out.bDead && M2 && M2->GetSkeletalMeshAsset())
		{
			if (!bGripInit) { if (const USkeletalMeshSocket* So = M2->GetSkeletalMeshAsset()->FindSocket(TEXT("HandGrip_R"))) { GripSocketRel = So->GetSocketLocalTransform(); bGripInit = true; } }
			Out.bLeftIK = bGripInit;
			Out.LeftGrip = GripSocketRel.TransformPosition(G);
			Out.LeftExtra = bFP ? GripSocketRel.TransformVector(FPLeftExtra) : FVector::ZeroVector;
			Out.LeftIKW = (!bFP && (Out.bReloading || GetWorld()->GetTimeSeconds() - LastEquipVisual < 0.5)) ? 0.f : 1.f;
		}
	}
	Out.ReloadTime = Id != EOPWeaponId::None ? OPWeapon(Id).ReloadTime : 2.2f;
}

void AOPCharacter::OnShotVisual()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	++FireCounter;
	LastShotVisual = GetWorld()->GetTimeSeconds();
	KickVel -= 55.f;
	if (TPModel) TPModel->FlashMuzzle();
	if (FPModel) FPModel->FlashMuzzle();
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
	if ((uint8)M != ModelShown) { if (ModelShown != 255) { ++EquipCounter; LastEquipVisual = GetWorld()->GetTimeSeconds(); } ModelShown = (uint8)M; }
	TPModel->SetModel(M, false);
	FPModel->SetModel(bViewed ? M : EOPModel::None, true);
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
	Sway = FMath::Vector2DInterpTo(Sway + D * 0.12f, FVector2D::ZeroVector, DT, 9.f);
	// kick spring (visual only)
	KickVel += (-Kick * 420.f - KickVel * 22.f) * DT;
	Kick += KickVel * DT;
	// jump / land dip
	const UCharacterMovementComponent* M = GetCharacterMovement();
	const float VZ = VisVel.Z;
	const float DipTarget = FMath::Clamp(-VZ * 0.004f, -2.5f, 2.5f);
	DipVel += ((DipTarget - DipZ) * 260.f - DipVel * 20.f) * DT; DipZ += DipVel * DT;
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
	const FVector Target = GFPOff() + (bPistol ? FVector(-6.f, -4.f, 8.f) : FVector::ZeroVector);
	// weapon frame -> camera frame: weapon +Y (muzzle) = camera forward, plus a slight turn toward the centre
	const FQuat Wanted = FRotator(GFPRot().X - Sway.Y * 0.3f, -90.f + GFPRot().Y + Sway.X * 0.5f, GFPRot().Z).Quaternion();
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
	const float RelLen = FMath::Max(0.5f, Weapon ? OPWeapon(Weapon->GetCurrent()).ReloadTime : 1.5f);
	FPReloadAge = bRel ? FPReloadAge + DT : 0.f;
#if !UE_BUILD_SHIPPING
	const float RelLenUse = Dbg.bOn ? 1.0f : RelLen;
#else
	const float RelLenUse = RelLen;
#endif
	const float Ru = FMath::Clamp(FPReloadAge / RelLenUse, 0.f, 1.f);
	const float RelW = bRel ? FMath::SmoothStep(0.f, 0.15f, Ru) * (1.f - FMath::SmoothStep(0.85f, 1.f, Ru)) : 0.f;
	const float DrawLen = 0.35f;
	const float DrawAge = FMath::Clamp((float)(GetWorld()->GetTimeSeconds() - LastEquipVisual) / DrawLen, 0.f, 1.f);
	const float DrawW = 1.f - FMath::SmoothStep(0.f, 1.f, DrawAge);
	FPLeftExtra = FVector(0, -15.f, -13.f) * RelW;
	// reload / draw tilt is a rotation about the CAMERA (not about the hand): the torso of the arms mesh stays behind the near plane
	const FQuat Qrel = FRotator(-12.f * DrawW + 5.f * RelW, 0.f, 18.f * RelW + 10.f * DrawW).Quaternion();
	const FQuat Wanted2 = Qrel * Wanted;
	const FVector Aim = Qrel.RotateVector(Target + FVector(0, 0, -6.f * RelW - 12.f * DrawW)) + FVector(Kick, FMath::Sin(BobTime) * 0.7f * Amp + Sway.X * -0.4f, FMath::Abs(FMath::Sin(BobTime)) * -0.9f * Amp + Breath + DipZ - Sway.Y * 0.4f);
	const FQuat Rf = Wanted2;
	FPArms->SetRelativeLocationAndRotation(Aim - Rf.RotateVector(Hand), Rf.Rotator());
}

void AOPCharacter::UpdateTeamCollision()
{
	const EOPTeam My = GetTeam();
	if (My == CachedMyTeam) return;
	CachedMyTeam = My;
	UCapsuleComponent* Cap = GetCapsuleComponent();
	Cap->SetCollisionObjectType(My == EOPTeam::Attack ? OP_PAWN_ATTACK : (My == EOPTeam::Defend ? OP_PAWN_DEFEND : ECC_Pawn));
	Cap->SetCollisionResponseToChannel(OP_PAWN_ATTACK, My == EOPTeam::Attack ? ECR_Ignore : ECR_Block);
	Cap->SetCollisionResponseToChannel(OP_PAWN_DEFEND, My == EOPTeam::Defend ? ECR_Ignore : ECR_Block);
}

void AOPCharacter::RefreshColors()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AOPPlayerState* LocalPS = PC ? PC->GetPlayerState<AOPPlayerState>() : nullptr;
	const EOPTeam View = LocalPS ? LocalPS->Team : EOPTeam::None;
	const EOPTeam My = GetTeam();
	bool bEnemy = View != EOPTeam::None && My != EOPTeam::None && View != My;
#if !UE_BUILD_SHIPPING
	if (Dbg.bOn) bEnemy = Dbg.bEnemy;
#endif
	const float HH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bDirty = !bColorInit || bEnemy != bLastEnemy;
	if (bDirty)
	{
		bColorInit = true; bLastEnemy = bEnemy;
		const FLinearColor Team = bEnemy ? OPStyleEnemy() : OPStyleAlly();
		const FLinearColor Rim = OPStyle() ? FMath::Lerp(Team, FLinearColor::White, 0.2f) : (bEnemy ? FLinearColor(1.f, 0.2f, 0.35f) : FLinearColor(0.35f, 0.75f, 1.f));
		for (UMaterialInstanceDynamic* Mat : { SuitMat.Get(), ArmsMat.Get() })
		{
			if (!Mat) continue;
			Mat->SetVectorParameterValue(TEXT("TeamColor"), OPLinear(Team));
			Mat->SetVectorParameterValue(TEXT("RimColor"), OPLinear(Rim));
			Mat->SetScalarParameterValue(TEXT("RimStrength"), bEnemy ? 0.7f : 0.25f);
		}
		for (UMaterialInstanceDynamic* G : GearTeam) if (G) G->SetVectorParameterValue(TEXT("Color"), OPLinear(Team));
	}
	if (SuitMat) SuitMat->SetScalarParameterValue(TEXT("BaseZ"), GetMesh()->GetComponentLocation().Z);
	if (ArmsMat) ArmsMat->SetScalarParameterValue(TEXT("BaseZ"), FPArms->GetComponentLocation().Z);
	if (SuitMat && FMath::Abs(HH - LastHH) > 0.01f) { LastHH = HH; SuitMat->SetScalarParameterValue(TEXT("Drop"), FMath::Max(0.f, 90.f - HH) * 1.15f); }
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
	Camera->SetRelativeLocation(FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - EyeBelowTop));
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

#if !UE_BUILD_SHIPPING
void AOPCharacter::LogVisible(const FString& Tag)
{
	USkeletalMeshComponent* M = GetMesh(); UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!M || !HelmetComp) return;
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	const FTransform CT(FRotator(0.f, GetActorRotation().Yaw, 0.f), Cap->GetComponentLocation());
	auto L = [&](const TCHAR* B) { return CT.InverseTransformPosition(M->GetBoneLocation(FName(B))); };
	// tight local AABB of a scaled unit mesh (sphere or cube of 100 cm): support function of its oriented box
	auto Ext = [&](UStaticMeshComponent* C, FVector& Mn, FVector& Mx)
	{
		const FVector Sc = C->GetComponentScale() * 50.f; const FQuat Q = C->GetComponentQuat();
		const FVector Ax[3] = { Q.GetAxisX(), Q.GetAxisY(), Q.GetAxisZ() };
		FVector E = FVector::ZeroVector;
		for (int32 a = 0; a < 3; ++a) { double Sum = 0; for (int32 j = 0; j < 3; ++j) { const FVector Lj = CT.InverseTransformVectorNoScale(Ax[j]); Sum += FMath::Square(Lj[a] * Sc[j]); } E[a] = FMath::Sqrt(Sum); }
		const FVector Ct = CT.InverseTransformPosition(C->GetComponentLocation()); Mn = Ct - E; Mx = Ct + E;
	};
	FVector HMn0, HMx0; Ext(HelmetComp, HMn0, HMx0);
	FVector Mn(1e9, 1e9, 1e9), Mx(-1e9, -1e9, -1e9);
	if (VestComp) Ext(VestComp, Mn, Mx);
	for (const TCHAR* B : { TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r") })
	{ const FVector P = L(B); Mn = Mn.ComponentMin(P - FVector(5, 5, 0)); Mx = Mx.ComponentMax(P + FVector(5, 5, 0)); }
	const FOPHitShapes S = FOPHitShapes::Make(HH);
	const FVector BMn = S.BodyCenter - S.BodyExtent, BMx = S.BodyCenter + S.BodyExtent, HMn = S.HeadCenter - S.HeadExtent, HMx = S.HeadCenter + S.HeadExtent;
	UE_LOG(LogTemp, Display, TEXT("OPMEAS %s HH=%.0f | head vis X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] box X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] | torso vis X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] box X[%.0f..%.0f] Y[%.0f..%.0f] Z[%.0f..%.0f] | headbone %s"),
		*Tag, HH, HMn0.X, HMx0.X, HMn0.Y, HMx0.Y, HMn0.Z, HMx0.Z, HMn.X, HMx.X, HMn.Y, HMx.Y, HMn.Z, HMx.Z,
		Mn.X, Mx.X, Mn.Y, Mx.Y, Mn.Z, Mx.Z, BMn.X, BMx.X, BMn.Y, BMx.Y, BMn.Z, BMx.Z, *L(TEXT("head")).ToString());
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
