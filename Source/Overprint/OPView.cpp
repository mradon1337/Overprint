#include "OPView.h"
#include "OPStyle.h"
#include "OPLight.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OPVisuals.h"
#include "OPFx.h"
#include "OPMap.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

EOPModel OPModelFor(EOPWeaponId Id) { return (EOPModel)(uint8)Id; }

bool OPLeftGrip(EOPModel M, FVector& Out)
{
	switch (M)
	{
	case EOPModel::SMG: Out = FVector(0, 24.f, 0.f); return true;
	case EOPModel::QuietRifle: Out = FVector(0, 27.f, -1.f); return true;
	case EOPModel::HeavyRifle: Out = FVector(0, 29.f, -2.f); return true;
	case EOPModel::Sniper: Out = FVector(0, 28.f, -1.f); return true;
	default: return false;
	}
}

static UMaterialInterface* OPFlashMaterial()
{
	static TWeakObjectPtr<UMaterialInterface> M;
	if (!M.IsValid()) { UMaterialInterface* L = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flash.M_Flash"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (L) { L->AddToRoot(); M = L; } }
	return M.Get();
}

UMaterialInstanceDynamic* OPPropMaterial(UObject* Outer, const FLinearColor& C, float Metal, float Rough, float Emissive, float Lift)
{
	static TWeakObjectPtr<UMaterialInterface> Base;
	if (!Base.IsValid())
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Prop.M_Prop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M) M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		M = OPStyleMaterial(M);
		M->AddToRoot();
		Base = M;
	}
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base.Get(), Outer);
	if (D)
	{
		OPLightBind(Outer ? Outer->GetWorld() : nullptr, D);
		D->SetVectorParameterValue(TEXT("Color"), OPLinear(C));
		D->SetScalarParameterValue(TEXT("Metallic"), Metal);
		D->SetScalarParameterValue(TEXT("Roughness"), Rough);
		D->SetScalarParameterValue(TEXT("Emissive"), Emissive);
		if (Lift >= 0.f) D->SetScalarParameterValue(TEXT("Lift"), Lift);
	}
	return D;
}

static UStaticMesh* LoadSM(const TCHAR* Path)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (M) M->AddToRoot();
	return M;
}
static UStaticMesh* OPPlane() { static UStaticMesh* M = LoadSM(TEXT("/Engine/BasicShapes/Plane.Plane")); return M; }
static UStaticMesh* RifleSM() { static UStaticMesh* M = LoadSM(TEXT("/Game/Weapons/Rifle/Meshes/SM_Rifle.SM_Rifle")); return M; }
static UStaticMesh* PistolSM() { static UStaticMesh* M = LoadSM(TEXT("/Game/Weapons/Pistol/Meshes/SM_Pistol.SM_Pistol")); return M; }

UOPWeaponModel::UOPWeaponModel()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UOPWeaponModel::ClearParts()
{
	for (UStaticMeshComponent* P : Parts) if (P) P->DestroyComponent();
	Parts.Reset(); FlashParts.Reset(); FlashScales.Reset(); FlashMats.Reset();
}

UStaticMeshComponent* UOPWeaponModel::AddPart(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Col, float Metal, float Rough, float Emissive, bool bFlash)
{
	if (!Mesh) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	C->SetStaticMesh(Mesh);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	if (bFlash && OPFlashMaterial()) C->SetMaterial(0, OPFlashMaterial()); else C->SetMaterial(0, OPPropMaterial(C, Col, Metal, Rough, Emissive, 1.25f));
	C->SetupAttachment(this);
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->SetRelativeScale3D(Scale);
	if (bFP)
	{
		C->SetCastShadow(false);
		C->SetOnlyOwnerSee(true);
		C->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	}
	else
	{
		C->SetCastShadow(!bFlash);
		C->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	}
	C->RegisterComponent();
	if (bFlash) { C->SetRelativeScale3D(FVector::ZeroVector); FlashScales.Add(Scale); C->SetHiddenInGame(true); FlashParts.Add(C); }
	Parts.Add(C);
	return C;
}

void UOPWeaponModel::SetModel(EOPModel M, bool bFirstPerson)
{
	if (M == Cur && bFirstPerson == bFP && Parts.Num() > 0) return;
	if (M == Cur && bFirstPerson == bFP && M == EOPModel::None) return;
	ClearParts();
	Cur = M; bFP = bFirstPerson;
#if !UE_BUILD_SHIPPING
	static bool bDumped = false;
	if (!bDumped && FParse::Param(FCommandLine::Get(), TEXT("OPDumpBones")))
	{
		bDumped = true;
		for (UStaticMesh* SM : { RifleSM(), PistolSM() })
			if (SM)
			{
				const FBoxSphereBounds B = SM->GetBounds();
				FString S; for (UStaticMeshSocket* So : SM->Sockets) S += FString::Printf(TEXT("[%s %s %s] "), *So->SocketName.ToString(), *So->RelativeLocation.ToString(), *So->RelativeRotation.ToString());
				UE_LOG(LogTemp, Display, TEXT("OPDUMP mesh %s origin %s ext %s sockets %s"), *SM->GetName(), *B.Origin.ToString(), *B.BoxExtent.ToString(), *S);
			}
	}
#endif
	UStaticMesh* Cube = OPCube(); UStaticMesh* Cyl = OPCylinder(); UStaticMesh* Sph = OPSphere();
	UStaticMesh* R = RifleSM(); UStaticMesh* P = PistolSM();
	const FRotator AlongY(0.f, 0.f, 90.f);          // engine cylinder axis Z -> Y (roll)
	auto Box = [&](FVector Loc, FVector Size, FLinearColor C, float Met = 0.2f, float Rg = 0.5f, float Em = 0.f) { AddPart(Cube, Loc, FRotator::ZeroRotator, Size / 100.f, C, Met, Rg, Em); };
	auto Tube = [&](FVector Loc, float Len, float Rad, FLinearColor C, float Met = 0.3f, float Rg = 0.4f, float Em = 0.f) { AddPart(Cyl, Loc, AlongY, FVector(Rad * 2.f, Rad * 2.f, Len) / 100.f, C, Met, Rg, Em); };

	const FLinearColor Steel(0.42f, 0.46f, 0.54f), Dark(0.20f, 0.22f, 0.27f), Teal(0.10f, 0.80f, 0.85f), Orange(1.f, 0.45f, 0.08f), Gold(0.95f, 0.72f, 0.2f), Olive(0.40f, 0.48f, 0.28f), Light(0.55f, 0.58f, 0.65f);

	switch (M)
	{
	case EOPModel::Pistol:
		AddPart(P, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), Steel, 0.5f, 0.35f, 0.f);
		Box(FVector(0, 6, 12.9f), FVector(1.2f, 14, 0.8f), Teal, 0.f, 0.3f, 0.8f);
		MuzzleLocal = FVector(0, 21.5f, 9.f);
		break;
	case EOPModel::HeavyPistol:
		AddPart(P, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.2f, 1.3f, 1.2f), Light, 0.85f, 0.25f, 0.f);
		Tube(FVector(0, 31.f, 11.f), 8.f, 1.7f, Dark, 0.7f, 0.3f);
		Box(FVector(0, 8, 15.7f), FVector(1.6f, 20, 1.f), Gold, 0.9f, 0.2f, 0.f);
		Box(FVector(0, 2, -2.f), FVector(4.f, 3.f, 3.f), Gold, 0.9f, 0.2f, 0.f);
		MuzzleLocal = FVector(0, 36.f, 11.f);
		break;
	case EOPModel::SMG:
		AddPart(P, FVector(0, 0, 0), FRotator::ZeroRotator, FVector(1.15f, 1.7f, 1.2f), Steel, 0.5f, 0.35f, 0.f);
		Box(FVector(0, 6, -13.f), FVector(3.6f, 6.f, 22.f), Dark, 0.4f, 0.5f);
		Box(FVector(0, 10, 15.f), FVector(1.6f, 28, 1.4f), Teal, 0.f, 0.3f, 0.6f);
		Tube(FVector(0, -12.f, 8.f), 14.f, 1.3f, Dark, 0.5f, 0.4f);
		Tube(FVector(0, 38.5f, 9.f), 8.f, 1.5f, Dark, 0.7f, 0.3f);
		Box(FVector(0, 24.f, 3.f), FVector(4.2f, 11.f, 9.f), Dark, 0.3f, 0.5f);   // foregrip for the left hand
		MuzzleLocal = FVector(0, 43.f, 9.f);
		break;
	case EOPModel::QuietRifle:
		AddPart(R, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), Steel, 0.5f, 0.4f, 0.f);
		Tube(FVector(0, 66.f, 8.f), 30.f, 3.4f, Dark, 0.6f, 0.35f);
		Tube(FVector(0, 56.f, 8.f), 2.f, 3.8f, Teal, 0.2f, 0.3f, 0.8f);
		Tube(FVector(0, 76.f, 8.f), 2.f, 3.8f, Teal, 0.2f, 0.3f, 0.8f);
		MuzzleLocal = FVector(0, 82.f, 8.f);
		break;
	case EOPModel::HeavyRifle:
		AddPart(R, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.35f, 1.05f, 1.25f), Olive, 0.35f, 0.5f, 0.f);
		Box(FVector(0, 12.f, -18.f), FVector(5.f, 10.f, 26.f), Orange, 0.3f, 0.45f);
		Box(FVector(0, 40.f, 7.f), FVector(8.f, 24.f, 7.f), Orange, 0.2f, 0.5f);
		Box(FVector(0, -24.f, 6.f), FVector(6.f, 16.f, 12.f), Orange, 0.2f, 0.5f);
		MuzzleLocal = FVector(0, 58.f, 10.f);
		break;
	case EOPModel::Sniper:
	{
		const FLinearColor ScopeCol(0.16f, 0.18f, 0.22f), Glass(0.1f, 0.55f, 0.9f);
		AddPart(R, FVector(0, -6.f, 0), FRotator::ZeroRotator, FVector(1.f, 1.18f, 1.05f), Olive, 0.4f, 0.45f, 0.f);
		Tube(FVector(0, 72.f, 8.f), 38.f, 1.2f, Dark, 0.8f, 0.3f);
		Tube(FVector(0, 12.f, 21.f), 26.f, 1.7f, ScopeCol, 0.6f, 0.35f);
		Tube(FVector(0, 25.f, 21.f), 8.f, 2.5f, ScopeCol, 0.6f, 0.35f);
		Tube(FVector(0, -2.f, 21.f), 5.f, 2.2f, ScopeCol, 0.6f, 0.35f);
		Tube(FVector(0, 29.2f, 21.f), 0.6f, 2.2f, Glass, 0.f, 0.05f, 1.2f);
		Tube(FVector(0, -4.7f, 21.f), 0.5f, 1.7f, Glass, 0.f, 0.05f, 0.8f);
		Box(FVector(0, 6.f, 16.f), FVector(1.6f, 3.f, 5.f), Dark, 0.5f, 0.4f);
		Box(FVector(0, 18.f, 16.f), FVector(1.6f, 3.f, 5.f), Dark, 0.5f, 0.4f);
		MuzzleLocal = FVector(0, 92.f, 8.f);
		break;
	}
	case EOPModel::Smoke:
		AddPart(Sph, FVector(0, 0, 0), FRotator::ZeroRotator, FVector(0.075f, 0.075f, 0.09f), FLinearColor(0.55f, 0.62f, 0.75f), 0.2f, 0.35f, 0.f);
		Tube(FVector(0, 0, 4.2f), 0.f + 3.f, 1.8f, Dark, 0.5f, 0.4f);
		MuzzleLocal = FVector::ZeroVector;
		break;
	case EOPModel::Flash:
		AddPart(Cyl, FVector(0, 0, 0), FRotator::ZeroRotator, FVector(0.065f, 0.065f, 0.11f), FLinearColor(0.95f, 0.85f, 0.25f), 0.2f, 0.35f, 0.15f);
		Tube(FVector(0, 0, 5.5f), 0.f + 2.f, 2.4f, Dark, 0.5f, 0.4f);
		MuzzleLocal = FVector::ZeroVector;
		break;
	case EOPModel::Charge:
		Box(FVector(0, 0, 0), FVector(14.f, 8.f, 9.f), FLinearColor(0.12f, 0.12f, 0.14f), 0.3f, 0.5f);
		Box(FVector(0, 0, 4.8f), FVector(10.f, 5.f, 1.2f), Orange, 0.f, 0.3f, 1.2f);
		Box(FVector(0, 4.2f, 0), FVector(8.f, 0.6f, 4.f), FLinearColor(0.1f, 0.9f, 0.4f), 0.f, 0.3f, 1.5f);
		MuzzleLocal = FVector::ZeroVector;
		break;
	default: break;
	}
	BuildMuzzleFlash(M);
}

/** Muzzle flash per weapon class: a star facing the shooter plus two crossed jets along the barrel (shapes vary every shot, 30..50 ms). */
void UOPWeaponModel::BuildMuzzleFlash(EOPModel M)
{
	FlashMats.Reset();
	if (M < EOPModel::Pistol || M > EOPModel::Sniper) return;
	float Star = 0.2f, JX = 0.15f, JY = 0.3f, Peak = 1.f; FlashDur = 0.045f;
	switch (M)
	{
	case EOPModel::Pistol: Star = 0.13f; JX = 0.09f; JY = 0.22f; Peak = 0.9f; FlashDur = 0.035f; break;
	case EOPModel::HeavyPistol: Star = 0.19f; JX = 0.13f; JY = 0.30f; FlashDur = 0.045f; break;
	case EOPModel::SMG: Star = 0.16f; JX = 0.11f; JY = 0.26f; Peak = 0.95f; FlashDur = 0.032f; break;
	case EOPModel::QuietRifle: Star = 0.05f; JX = 0.f; JY = 0.f; Peak = 0.35f; FlashDur = 0.03f; break;
	case EOPModel::HeavyRifle: Star = 0.26f; JX = 0.17f; JY = 0.46f; FlashDur = 0.04f; break;
	case EOPModel::Sniper: Star = 0.32f; JX = 0.20f; JY = 0.62f; FlashDur = 0.05f; break;
	default: break;
	}
	FlashPeak = Peak;
	UStaticMesh* Pl = OPPlane();
	UMaterialInterface* Base = OPFx::MuzzleMaterial();
	auto Add = [&](const FVector& Loc, const FRotator& Rot, const FVector& Sc, float Shape)
	{
		UStaticMeshComponent* C = AddPart(Pl, Loc, Rot, Sc, FLinearColor(1.f, 0.8f, 0.35f), 0.f, 1.f, 3.f, true);
		if (C && Base)
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, C);
			D->SetScalarParameterValue(TEXT("Shape"), Shape);
			D->SetScalarParameterValue(TEXT("Fade"), 0.f);
			D->SetVectorParameterValue(TEXT("Color"), OPLinear(FLinearColor(1.f, 0.78f, 0.30f)));
			C->SetMaterial(0, D);
			FlashMats.Add(D);
		}
		else FlashMats.Add(nullptr);
	};
	Add(MuzzleLocal + FVector(0, 1.f, 0), FRotator(0, 0, 90), FVector(Star, Star, 1.f), 0.f);
	if (JX > 0.f)
	{
		Add(MuzzleLocal + FVector(0, 8.f, 0), FRotator(90, 0, 0), FVector(JX, JY, 1.f), 1.f);
		Add(MuzzleLocal + FVector(0, 8.f, 0), FRotator(0, 0, 0), FVector(JX, JY, 1.f), 1.f);
	}
}

FVector UOPWeaponModel::GetMuzzleWorld() const { return GetComponentTransform().TransformPosition(MuzzleLocal); }

void UOPWeaponModel::FlashMuzzle()
{
	if (FlashParts.Num() == 0 || !GetWorld()) return;
	FlashStart = GetWorld()->GetTimeSeconds();
	FlashEnd = FlashStart + FlashDur;
	const float Seed = FMath::FRand();
	for (int32 i = 0; i < FlashParts.Num(); ++i)
		if (FlashParts[i])
		{
			const float J = FMath::FRandRange(0.85f, 1.15f);
			FlashParts[i]->SetHiddenInGame(false);
			FlashParts[i]->SetRelativeScale3D(FlashScales[i] * J);
			if (FlashMats.IsValidIndex(i) && FlashMats[i]) { FlashMats[i]->SetScalarParameterValue(TEXT("Seed"), FMath::Frac(Seed + i * 0.37f)); FlashMats[i]->SetScalarParameterValue(TEXT("Fade"), FlashPeak); }
		}
	SetComponentTickEnabled(true);
}

void UOPWeaponModel::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetWorld()) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= FlashEnd)
	{
		for (UStaticMeshComponent* P : FlashParts) if (P) { P->SetHiddenInGame(true); P->SetRelativeScale3D(FVector::ZeroVector); }
		SetComponentTickEnabled(false);
		return;
	}
	const float A = FMath::Clamp((float)((Now - FlashStart) / FlashDur), 0.f, 1.f);
	const float Fade = FlashPeak * FMath::Pow(1.f - A, 1.5f);
	for (int32 i = 0; i < FlashParts.Num(); ++i)
		if (FlashMats.IsValidIndex(i) && FlashMats[i]) FlashMats[i]->SetScalarParameterValue(TEXT("Fade"), Fade);
}

// ================================================================ test studio

#if !UE_BUILD_SHIPPING
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

bool OPStudioActive() { static int32 V = -1; if (V < 0) V = (FParse::Param(FCommandLine::Get(), TEXT("OPModelShots")) || FParse::Param(FCommandLine::Get(), TEXT("OPMapShots"))) ? 1 : 0; return V == 1; }


namespace
{
	struct FStep { FString Name; TFunction<void(AOPCharacter*)> Do; float Wait; bool bShot = true; };
	TArray<FStep> Steps; int32 StepIdx = -1; double StepAt = 0, T0 = -1; int32 ShotNo = 0;
	TWeakObjectPtr<AOPCharacter> StudioDummy; TWeakObjectPtr<ACameraActor> CamActor;
	FVector DummyPos = FVector::ZeroVector; float DummyYaw = 0.f;

	AOPCharacter* GetDummy(AOPCharacter* Local)
	{
		if (StudioDummy.IsValid()) return StudioDummy.Get();
		UWorld* W = Local->GetWorld();
		FTransform T(FRotator(0, DummyYaw, 0), DummyPos);
		AOPCharacter* D = W->SpawnActorDeferred<AOPCharacter>(AOPCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (D) { D->AutoPossessAI = EAutoPossessAI::Disabled; D->bUseControllerRotationYaw = false; D->Dbg.bOn = true; D->FinishSpawning(T); D->SetActorRotation(FRotator(0, DummyYaw, 0)); }
		StudioDummy = D;
		return D;
	}
	void Cam(AOPCharacter* Local, float Deg, float Dist = 460.f, float Height = 125.f, float Fov = 52.f)
	{
		UWorld* W = Local->GetWorld();
		if (!CamActor.IsValid()) CamActor = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		const FVector Target = DummyPos + FVector(0, 0, 12.f);   // chest height of the 180 cm mannequin (DummyPos is the capsule centre)
		const FRotator R(0, DummyYaw + Deg, 0);
		const FVector P = DummyPos + R.Vector() * Dist + FVector(0, 0, Height - 90.f);
		CamActor->SetActorLocation(P);
		CamActor->SetActorRotation((Target - P).Rotation());
		CamActor->GetCameraComponent()->SetFieldOfView(Fov);
		if (APlayerController* PC = W->GetFirstPlayerController()) PC->SetViewTarget(CamActor.Get());
	}
	void FPView(AOPCharacter* Local) { Local->SetActorHiddenInGame(false); if (APlayerController* PC = Local->GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(Local); }

	void BuildMap(AOPCharacter* Local)
	{
		UWorld* W = Local->GetWorld(); AOPMap* Map = AOPMap::Get(W); if (!Map) return;
		FVector SunDir(-0.4f, -0.3f, -0.8f);
		for (TObjectIterator<UDirectionalLightComponent> It; It; ++It) if (It->GetWorld() == W && It->GetForwardVector().Z < -0.1f) { SunDir = It->GetForwardVector(); break; }
		struct FSpot { FVector P, Dir; bool bSun; };
		TArray<FSpot> Sun, Shade;
		const FVector Dirs[4] = { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0) };
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			const FVector P = AOPMap::GetCellCenter(x, y);
			if (!Map->IsWalkable(P)) continue;
			for (const FVector& Dv : Dirs)
			{
				bool bFree = true;
				for (int32 d = 1; d <= 36 && bFree; ++d) bFree = Map->IsWalkable(P + Dv * (d * 100.f));
				if (!bFree) continue;
				FHitResult H; const bool bBlocked = W->LineTraceSingleByChannel(H, P + FVector(0, 0, 150), P + FVector(0, 0, 150) - SunDir * 4000.f, ECC_Visibility);
				TArray<FSpot>& L = bBlocked ? Shade : Sun;
				bool bFar = true; for (const FSpot& S : L) if (FVector::Dist2D(S.P, P) < 1500.f) bFar = false;
				if (bFar && L.Num() < 2) L.Add({ P, Dv, !bBlocked });
				break;
			}
		}
		UE_LOG(LogTemp, Display, TEXT("OPMODEL map spots sun=%d shade=%d"), Sun.Num(), Shade.Num());
		TArray<FSpot> All = Sun; All.Append(Shade);
		for (const FSpot& S : All)
			for (int32 Dist : { 5, 15, 35 })
				for (int32 En = 0; En < 2; ++En)
				{
					const FSpot Sc = S;
					Steps.Add({ FString::Printf(TEXT("MAP %s %dm %s (%.0f,%.0f)"), Sc.bSun ? TEXT("sun") : TEXT("shade"), Dist, En ? TEXT("enemy") : TEXT("ally"), Sc.P.X, Sc.P.Y), [Sc, Dist, En](AOPCharacter* L)
					{
						L->SetActorHiddenInGame(true);
						DummyPos = Sc.P + FVector(0, 0, 90.f); DummyYaw = Sc.Dir.Rotation().Yaw;
						AOPCharacter* D = GetDummy(L); if (!D) return;
						D->SetActorLocationAndRotation(DummyPos, FRotator(0, DummyYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
						D->Dbg.bOn = true; D->Dbg.W = EOPWeaponId::HeavyRifle; D->Dbg.bEnemy = En == 1; D->Dbg.bCrouch = false; D->Dbg.bDead = false; D->Dbg.Speed = 0; D->Dbg.Pitch = 0; D->Dbg.Angle = 0;
						Cam(L, 0.f, Dist * 100.f, 160.f, 90.f);
					}, 1.4f });
				}
	}

	// -OPStudioPerf=N: N running / standing dummies in front of the camera, frame times sampled (compare with N=0)
	int32 PerfN() { int32 N = -1; FParse::Value(FCommandLine::Get(), TEXT("OPStudioPerf="), N); return N; }
	TArray<float> PDt, PGame, PRender, PGpu; double PStart = 0; bool PDone = false;
	void SpawnCrowd(AOPCharacter* Local, int32 N)
	{
		UWorld* W = Local->GetWorld();
		const EOPWeaponId Ws[6] = { EOPWeaponId::Pistol, EOPWeaponId::HeavyPistol, EOPWeaponId::SMG, EOPWeaponId::QuietRifle, EOPWeaponId::HeavyRifle, EOPWeaponId::Sniper };
		for (int32 i = 0; i < N; ++i)
		{
			const FVector P(-200.f - 130.f * (i / 5), -480.f + 240.f * (i % 5), 8000.f + 90.f);
			FTransform T(FRotator(0, 180.f, 0), P);
			AOPCharacter* D = W->SpawnActorDeferred<AOPCharacter>(AOPCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!D) continue;
			D->AutoPossessAI = EAutoPossessAI::Disabled; D->bUseControllerRotationYaw = false; D->Dbg.bOn = true; D->FinishSpawning(T); D->SetActorRotation(FRotator(0, 180.f, 0));
			D->Dbg.W = Ws[i % 6]; D->Dbg.bEnemy = (i & 1) != 0; D->Dbg.Speed = (i % 3 == 0) ? 0.f : (i % 3 == 1 ? 312.f : 600.f); D->Dbg.Angle = 0.f; D->Dbg.bCrouch = false; D->Dbg.Pitch = 0.f;
			D->Dbg.bOn = true;
		}
	}
	void PerfTick(AOPCharacter* Local, float Dt)
	{
		if (PDone) return;
		const double Now = FPlatformTime::Seconds();
		if (PStart == 0) { PStart = Now; if (GEngine) GEngine->Exec(Local->GetWorld(), TEXT("stat unit")); }
		if (Now - PStart < 12.0) return;
		PDt.Add(Dt * 1000.f);
		if (GEngine && GEngine->GameViewport) if (const FStatUnitData* D = GEngine->GameViewport->GetStatUnitData()) { PGame.Add(D->RawGameThreadTime); PRender.Add(D->RawRenderThreadTime); PGpu.Add(D->RawGPUFrameTime[0]); }
		if (Now - PStart > 24.0)
		{
			PDone = true;
			auto Avg = [](const TArray<float>& A) { double S = 0; for (float V : A) S += V; return A.Num() ? S / A.Num() : 0.0; };
			UE_LOG(LogTemp, Display, TEXT("OPSTUDIOPERF n=%d frames=%d frame %.2f ms | game %.2f render %.2f gpu %.2f"), PerfN(), PDt.Num(), Avg(PDt), Avg(PGame), Avg(PRender), Avg(PGpu));
		}
	}

	void Build()
	{
		if (PerfN() >= 0) { Steps.Add({ TEXT("perf"), [](AOPCharacter* L) { FPView(L); L->Dbg.bOn = true; L->Dbg.W = EOPWeaponId::HeavyRifle; if (PerfN() > 0) SpawnCrowd(L, PerfN()); }, 100000.f, false }); return; }
		const bool bFPOnly = FParse::Param(FCommandLine::Get(), TEXT("OPStudioFP"));
		const EOPWeaponId Ws[6] = { EOPWeaponId::Pistol, EOPWeaponId::HeavyPistol, EOPWeaponId::SMG, EOPWeaponId::QuietRifle, EOPWeaponId::HeavyRifle, EOPWeaponId::Sniper };
		const TCHAR* Names[6] = { TEXT("pistol"), TEXT("heavypistol"), TEXT("smg"), TEXT("quietrifle"), TEXT("heavyrifle"), TEXT("sniper") };
		if (FParse::Param(FCommandLine::Get(), TEXT("OPStudioSeries")))
		{
			// draw and reload of every item, one picture every 0.1 s
			struct FIt { const TCHAR* N; EOPWeaponId W; EOPItem It; };
			const FIt Its[] = { { TEXT("pistol"), EOPWeaponId::Pistol, EOPItem::None }, { TEXT("heavypistol"), EOPWeaponId::HeavyPistol, EOPItem::None }, { TEXT("smg"), EOPWeaponId::SMG, EOPItem::None }, { TEXT("quietrifle"), EOPWeaponId::QuietRifle, EOPItem::None }, { TEXT("heavyrifle"), EOPWeaponId::HeavyRifle, EOPItem::None }, { TEXT("sniper"), EOPWeaponId::Sniper, EOPItem::None }, { TEXT("smoke"), EOPWeaponId::HeavyRifle, EOPItem::Smoke }, { TEXT("flash"), EOPWeaponId::HeavyRifle, EOPItem::Flash }, { TEXT("charge"), EOPWeaponId::HeavyRifle, EOPItem::Charge } };
			for (const FIt& I : Its)
			{
				const FIt Ic = I;
				Steps.Add({ TEXT("settle"), [Ic](AOPCharacter* L) { FPView(L); L->Dbg.bOn = true; L->Dbg.bReload = false; L->Dbg.Speed = 0; L->Dbg.W = EOPWeaponId::Pistol; L->Dbg.Item = EOPItem::None; }, 1.2f, false });
				Steps.Add({ FString::Printf(TEXT("SER %s draw 0"), Ic.N), [Ic](AOPCharacter* L) { L->Dbg.W = Ic.W; L->Dbg.Item = Ic.It; }, 0.1f });
				for (int32 k = 1; k < 8; ++k) Steps.Add({ FString::Printf(TEXT("SER %s draw %d"), Ic.N, k), [](AOPCharacter*) {}, 0.1f });
				Steps.Add({ TEXT("settle"), [](AOPCharacter*) {}, 1.0f, false });
				Steps.Add({ FString::Printf(TEXT("SER %s reload 0"), Ic.N), [](AOPCharacter* L) { L->Dbg.bReload = true; }, 0.1f });
				for (int32 k = 1; k < 11; ++k) Steps.Add({ FString::Printf(TEXT("SER %s reload %d"), Ic.N, k), [](AOPCharacter*) {}, 0.1f });
			}
			return;
		}
		const bool bNoFP = FParse::Param(FCommandLine::Get(), TEXT("OPStudioNoFP"));
		for (int32 i = 0; i < 6 && !bNoFP; ++i)
		{
			const EOPWeaponId W = Ws[i];
			Steps.Add({ FString::Printf(TEXT("FP %s idle"), Names[i]), [W](AOPCharacter* L) { FPView(L); L->Dbg.bOn = true; L->Dbg.W = W; L->Dbg.Item = EOPItem::None; L->Dbg.bReload = false; L->Dbg.Speed = 0; }, 1.6f });
			Steps.Add({ FString::Printf(TEXT("FP %s fire"), Names[i]), [](AOPCharacter* L) { L->OnShotVisual(); }, 0.03f });
			Steps.Add({ FString::Printf(TEXT("FP %s reload"), Names[i]), [](AOPCharacter* L) { L->Dbg.bReload = true; }, 1.0f });
			Steps.Add({ TEXT("settle"), [](AOPCharacter* L) { L->Dbg.bReload = false; }, 0.6f, false });
		}
		if (!bNoFP) {
		Steps.Add({ TEXT("FP smoke"), [](AOPCharacter* L) { L->Dbg.Item = EOPItem::Smoke; }, 1.6f });
		Steps.Add({ TEXT("FP charge"), [](AOPCharacter* L) { L->Dbg.Item = EOPItem::Charge; }, 1.6f });
		Steps.Add({ TEXT("FP run rifle"), [](AOPCharacter* L) { L->Dbg.Item = EOPItem::None; L->Dbg.W = EOPWeaponId::HeavyRifle; }, 1.0f });
		}
		if (bFPOnly) return;
		struct FPose { const TCHAR* N; EOPWeaponId W; bool bEnemy, bCrouch, bDead; float Speed, Pitch, Angle; int32 Var; };
		const FPose Poses[] = {
			{ TEXT("idle ally rifle"), EOPWeaponId::HeavyRifle, false, false, false, 0, 0, 0, 0 },
			{ TEXT("idle ally smg"), EOPWeaponId::SMG, false, false, false, 0, 0, 0, 0 },
			{ TEXT("idle enemy pistol"), EOPWeaponId::Pistol, true, false, false, 0, 0, 0, 0 },
			{ TEXT("idle ally sniper"), EOPWeaponId::Sniper, false, false, false, 0, 0, 0, 0 },
			{ TEXT("run enemy rifle"), EOPWeaponId::QuietRifle, true, false, false, 600, 0, 0, 0 },
			{ TEXT("crouch ally rifle"), EOPWeaponId::HeavyRifle, false, true, false, 0, 0, 0, 0 },
			{ TEXT("aimup enemy sniper"), EOPWeaponId::Sniper, true, false, false, 0, 60, 0, 0 },
			{ TEXT("aimdown ally rifle"), EOPWeaponId::HeavyRifle, false, false, false, 0, -50, 0, 0 },
			{ TEXT("strafe ally smg"), EOPWeaponId::SMG, false, false, false, 312, 0, 90, 0 },
			{ TEXT("crouch-walk enemy pistol"), EOPWeaponId::HeavyPistol, true, true, false, 204, 0, 0, 0 },
			{ TEXT("walk enemy smg"), EOPWeaponId::SMG, true, false, false, 250, 0, 0, 0 },
			{ TEXT("run ally smg"), EOPWeaponId::SMG, false, false, false, 600, 0, 0, 0 },
			{ TEXT("dead enemy front"), EOPWeaponId::HeavyRifle, true, false, true, 0, 0, 0, 0 },
			{ TEXT("dead ally back"), EOPWeaponId::Pistol, false, false, true, 0, 0, 0, 3 },
			{ TEXT("dead enemy left"), EOPWeaponId::SMG, true, false, true, 0, 0, 0, 4 },
		};
		const float Views[3] = { 0.f, 90.f, 180.f };
		const TCHAR* VN[3] = { TEXT("front"), TEXT("side"), TEXT("back") };
		for (const FPose& P : Poses)
			for (int32 v = 0; v < 3; ++v)
			{
				const FPose Pc = P; const float Vd = Views[v];
				Steps.Add({ FString::Printf(TEXT("TP %s %s"), P.N, VN[v]), [Pc, Vd](AOPCharacter* L)
				{
					L->SetActorHiddenInGame(true); AOPCharacter* D = GetDummy(L); if (!D) return;
					D->Dbg.bOn = true; D->Dbg.W = Pc.W; D->Dbg.bEnemy = Pc.bEnemy; D->Dbg.bCrouch = Pc.bCrouch; D->Dbg.bDead = Pc.bDead; D->Dbg.Speed = Pc.Speed; D->Dbg.Pitch = Pc.Pitch; D->Dbg.Angle = Pc.Angle; D->Dbg.Variant = Pc.Var;
					if (Pc.bCrouch) D->GetCharacterMovement()->Crouch(true); else D->GetCharacterMovement()->UnCrouch(true);
					Cam(L, Vd);
				}, Pc.bDead ? 2.0f : 1.5f });
			}
	}
}

void OPStudioTick(AOPCharacter* Local)
{
	UWorld* W = Local->GetWorld();
	const double Now = FPlatformTime::Seconds();
	if (T0 < 0) { T0 = Now; UE_LOG(LogTemp, Display, TEXT("OPMODEL studio start")); }
	if (Now - T0 < 7.0) return;
	if (!Local->IsAlive()) return;
	if (StepIdx < 0)
	{
		// own platform high above the map: floor, four walls, sky around
		const bool bMapMode = FParse::Param(FCommandLine::Get(), TEXT("OPMapShots"));
		const float Z0 = 8000.f;
		auto Slab = [&](FVector Centre, FVector Size, FLinearColor Col)
		{
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(OPCube());
			A->SetActorScale3D(Size / 100.f);
			A->GetStaticMeshComponent()->SetMaterial(0, OPPropMaterial(A, Col, 0.f, 0.8f, 0.f));
		};
		if (!bMapMode && FParse::Param(FCommandLine::Get(), TEXT("OPStudioShade"))) Slab(FVector(-700, 0, Z0 + 330.f), FVector(900, 900, 20), FLinearColor(0.5f, 0.5f, 0.5f));
		if (!bMapMode) {
		Slab(FVector(0, 0, Z0 - 50.f), FVector(6000, 6000, 100), FLinearColor(0.62f, 0.60f, 0.55f));
		Slab(FVector(1800, 0, Z0 + 300.f), FVector(100, 4000, 600), FLinearColor(0.85f, 0.80f, 0.70f));
		Slab(FVector(-1800, 0, Z0 + 300.f), FVector(100, 4000, 600), FLinearColor(0.80f, 0.82f, 0.88f));
		Slab(FVector(0, 1800, Z0 + 300.f), FVector(4000, 100, 600), FLinearColor(0.78f, 0.74f, 0.66f));
		Slab(FVector(0, -1800, Z0 + 300.f), FVector(4000, 100, 600), FLinearColor(0.78f, 0.80f, 0.74f));
		}
		if (!bMapMode) Local->SetActorLocationAndRotation(FVector(-700, 0, Z0 + 92.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = Local->GetController()) C->SetControlRotation(FRotator::ZeroRotator);
		DummyPos = FVector(-300, 0, Z0 + 90.f); DummyYaw = 180.f;
		if (bMapMode) BuildMap(Local); else Build();
		StepIdx = 0; StepAt = Now;
		Steps[0].Do(Local);
		return;
	}
	if (StepIdx >= Steps.Num()) return;
	if (PerfN() >= 0) PerfTick(Local, W->GetDeltaSeconds());
	if (Now < StepAt + Steps[StepIdx].Wait) return;
	if (Steps[StepIdx].bShot)
	{
		if (Steps[StepIdx].Name.StartsWith(TEXT("SER"))) Local->LogFPNear(Steps[StepIdx].Name);
		if (FParse::Param(FCommandLine::Get(), TEXT("OPMeasure")) && StudioDummy.IsValid() && Steps[StepIdx].Name.StartsWith(TEXT("TP"))) StudioDummy->LogVisible(Steps[StepIdx].Name);
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/model_%03d.png"), ShotNo), true, false);
		UE_LOG(LogTemp, Display, TEXT("OPMODEL shot %d: %s"), ShotNo, *Steps[StepIdx].Name);
		++ShotNo;
	}
	++StepIdx; StepAt = Now;
	if (StepIdx < Steps.Num()) Steps[StepIdx].Do(Local);
	else UE_LOG(LogTemp, Display, TEXT("OPMODEL done"));
}
#endif
