#include "OPGrenade.h"
#include "OPCharacter.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "OPView.h"
#include "OPFx.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

namespace
{
	TArray<TWeakObjectPtr<AOPSmoke>> GSmokes;

	void NoCollision(UPrimitiveComponent* C)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
	}
	/** Own item model (SM_W_<Name> from Scripts/make_weapons.py, real size in cm); false when it is missing. */
	bool SetupItemMesh(UStaticMeshComponent* C, const TCHAR* Name, const FLinearColor& Accent)
	{
		UStaticMesh* SM = OPWeaponMesh(Name);
		if (!SM) return false;
		C->SetStaticMesh(SM);
		C->SetRelativeScale3D(FVector(1.f));
		TArray<UMaterialInstanceDynamic*> Mats; OPWeaponMaterials(C, Accent, Mats);
		for (int32 i = 0; i < Mats.Num(); ++i) if (Mats[i]) C->SetMaterial(i, Mats[i]);
		return true;
	}
	void SetupVisual(UStaticMeshComponent* C, UStaticMesh* Mesh, const FLinearColor& Col)
	{
		C->SetStaticMesh(Mesh);
		C->SetMaterial(0, OPFlat(C, Col));
	}
	/** Squared distance from the origin to segment AB. */
	float SegDistSqOrigin(const FVector& A, const FVector& B)
	{
		const FVector D = B - A;
		const float L2 = D.SizeSquared();
		const float T = L2 > KINDA_SMALL_NUMBER ? FMath::Clamp(-FVector::DotProduct(A, D) / L2, 0.f, 1.f) : 0.f;
		return (A + D * T).SizeSquared();
	}
}

// ---------------------------------------------------------------- Grenade

AOPGrenade::AOPGrenade()
{
	bReplicates = true;
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetNetUpdateFrequency(60.f);

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	Sphere->InitSphereRadius(6.f);
	Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Sphere->SetCollisionObjectType(ECC_WorldDynamic);
	Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	Sphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Sphere->SetCastShadow(false);
	RootComponent = Sphere;

	Brick = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Brick"));
	Brick->SetupAttachment(Sphere);
	Brick->SetRelativeScale3D(FVector(0.12f));
	NoCollision(Brick);

	Pop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pop"));
	Pop->SetupAttachment(Sphere);
	NoCollision(Pop);
	Pop->SetVisibility(false);

	Move = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Move"));
	Move->UpdatedComponent = Sphere;
	Move->InitialSpeed = 0.f;
	Move->MaxSpeed = 3000.f;
	Move->bShouldBounce = true;
	Move->Bounciness = 0.35f;
	Move->Friction = 0.5f;
	Move->ProjectileGravityScale = 1.f;
	Move->bRotationFollowsVelocity = false;
	Move->BounceVelocityStopSimulatingThreshold = 40.f;
}

void AOPGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPGrenade, Item);
}

void AOPGrenade::ApplyLook()
{
	const bool bSmoke = Item == EOPItem::Smoke;
	if (!SetupItemMesh(Brick, bSmoke ? TEXT("smoke") : TEXT("flash"), bSmoke ? FLinearColor(1.f, 0.80f, 0.50f) : FLinearColor(1.f, 0.85f, 0.2f)))
		SetupVisual(Brick, bSmoke ? OPCube() : OPSphere(), bSmoke ? OPColor::Smoke : FLinearColor(1.f, 0.95f, 0.5f));
}

void AOPGrenade::OnRep_Item() { ApplyLook(); }

void AOPGrenade::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
	SetupVisual(Pop, OPSphere(), FLinearColor(1.f, 1.f, 1.f));
	if (HasAuthority())
	{
		Move->OnProjectileBounce.AddDynamic(this, &AOPGrenade::OnBounce);
		Move->OnProjectileStop.AddDynamic(this, &AOPGrenade::OnStop);
		GetWorldTimerManager().SetTimer(Timer, this, &AOPGrenade::Detonate, Item == EOPItem::Flash ? 1.6f : 6.f, false);
	}
}

void AOPGrenade::OnBounce(const FHitResult& Hit, const FVector& Velocity)
{
	if (Item == EOPItem::Smoke && !bGroundTimer && Hit.ImpactNormal.Z > 0.7f)
	{
		bGroundTimer = true;
		GetWorldTimerManager().SetTimer(Timer, this, &AOPGrenade::Detonate, 2.5f, false);
	}
}

void AOPGrenade::OnStop(const FHitResult& Hit)
{
	if (Item == EOPItem::Smoke) Detonate();
}

void AOPGrenade::Detonate()
{
	if (bDetonated) return;
	bDetonated = true;
	GetWorldTimerManager().ClearTimer(Timer);
	if (Item == EOPItem::Smoke) DoSmoke(); else DoFlash();
}

void AOPGrenade::DoSmoke()
{
	UWorld* W = GetWorld();
	FVector Loc = GetActorLocation() - FVector(0, 0, 6.f);
	FHitResult H;
	if (W->LineTraceSingleByChannel(H, GetActorLocation(), GetActorLocation() - FVector(0, 0, 40.f), ECC_Visibility))
		Loc = H.ImpactPoint;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), Loc, FRotator::ZeroRotator, P);
	Destroy();
}

void AOPGrenade::DoFlash()
{
	UWorld* W = GetWorld();
	const FVector Loc = GetActorLocation();
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* C = *It;
		if (!C->IsAlive()) continue;
		const FVector Eye = C->GetEye();
		const float Dist = FVector::Dist(Loc, Eye);
		const float DistF = 1.f - FMath::Clamp((Dist - 400.f) / 2400.f, 0.f, 1.f);
		if (DistF <= 0.f) continue;
		if (!AOPSmoke::HasLineOfSight(W, Loc, Eye)) continue;
		const FVector Look = C->GetBaseAimRotation().Vector();
		const float Dot = FVector::DotProduct(Look, (Loc - Eye).GetSafeNormal());
		const float AngF = FMath::GetMappedRangeValueClamped(FVector2D(-1.f, 1.f), FVector2D(0.15f, 1.f), Dot);
		const float Strength = DistF * AngF;
		if (Strength < 0.03f) continue;
		const float Duration = 3.5f * Strength;
		AController* Ctl = C->GetController();
		if (Ctl && Ctl->IsPlayerController()) C->ClientFlash(Strength, Duration, FVector_NetQuantize(Loc));
		else C->ServerSetBlind(Duration);
	}
	MulticastPop();
	Brick->SetVisibility(false);
	SetLifeSpan(0.6f);
}

void AOPGrenade::MulticastPop_Implementation()
{
	PopStart = -1;
	OPPlaySound(this, EOPSound::FlashPop, GetActorLocation());
	Brick->SetVisibility(false);
	Pop->SetVisibility(false);
	OPFx::FlashPop(GetWorld(), GetActorLocation());
}

void AOPGrenade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PopStart < 0) return;
	const float T = float(GetWorld()->GetTimeSeconds() - PopStart);
	if (T >= 0.1f) { Pop->SetVisibility(false); SetActorTickEnabled(false); return; }
	Pop->SetRelativeScale3D(FVector(FMath::Lerp(0.1f, 10.f, T / 0.1f)));
}

void AOPGrenade::ServerThrow(AOPCharacter* Thrower, EOPItem InItem, const FVector& Eye, const FVector& Dir)
{
	if (!Thrower || (InItem != EOPItem::Smoke && InItem != EOPItem::Flash)) return;
	UWorld* W = Thrower->GetWorld();
	const FVector D = Dir.GetSafeNormal();
	FVector Start = Eye + D * 40.f;
	FHitResult H;
	FCollisionQueryParams Q(NAME_None, false, Thrower);
	if (W->SweepSingleByChannel(H, Eye, Start, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.f), Q))
		Start = Eye + (Start - Eye).GetSafeNormal() * FMath::Max(0.f, H.Distance - 1.f);
	const FVector Vel = (D + FVector(0, 0, 0.18f)).GetSafeNormal() * 1400.f + Thrower->GetVelocity() * 0.5f;
	FTransform T(FRotator::ZeroRotator, Start);
	AOPGrenade* G = W->SpawnActorDeferred<AOPGrenade>(AOPGrenade::StaticClass(), T, Thrower, Thrower, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!G) return;
	G->Item = InItem;
	G->Move->Velocity = Vel;
	G->FinishSpawning(T);
}

// ---------------------------------------------------------------- Smoke

AOPSmoke::AOPSmoke()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // after the camera update: the fog bubble sits where the frame is drawn from
	SetNetUpdateFrequency(2.f);
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Inst = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Puffs"));
	Inst->SetupAttachment(Body);
	NoCollision(Inst);
	Fog = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	NoCollision(Fog);
	Fog->SetVisibility(false);
	Fog->SetUsingAbsoluteLocation(true);
	Fog->SetUsingAbsoluteRotation(true);
	Fog->SetUsingAbsoluteScale(true);
	Fog->SetCastShadow(false);
}

/** 16 spheres: flat-bottomed cauliflower dome about 5.7 m wide and 3.9 m high. Pure function of the seed. */
void AOPSmoke::BuildLayout(int32 Seed, FSphere* Out)
{
	FRandomStream R(Seed * 7919 + 13);
	int32 n = 0;
	Out[n++] = { FVector((float)R.FRandRange(-12, 12), (float)R.FRandRange(-12, 12), 28.f), 195.f + (float)R.FRandRange(-6, 6) };
	const float Ph = R.FRandRange(0.f, 45.f);
	for (int32 k = 0; k < 8; ++k)
	{
		const float A = FMath::DegreesToRadians(Ph + k * 45.f + R.FRandRange(-8.f, 8.f));
		const float D = 125.f + R.FRandRange(-14.f, 14.f);
		Out[n++] = { FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 24.f + (float)R.FRandRange(-6.f, 6.f)), 172.f + (float)R.FRandRange(-8.f, 8.f) };
	}
	const float Ph2 = R.FRandRange(0.f, 72.f);
	for (int32 k = 0; k < 5; ++k)
	{
		const float A = FMath::DegreesToRadians(Ph2 + k * 72.f + R.FRandRange(-10.f, 10.f));
		const float D = 85.f + R.FRandRange(-14.f, 14.f);
		Out[n++] = { FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 190.f + (float)R.FRandRange(-18.f, 18.f)), 135.f + (float)R.FRandRange(-8.f, 8.f) };
	}
	Out[n++] = { FVector((float)R.FRandRange(-20, 20), (float)R.FRandRange(-20, 20), 245.f), 148.f };
	const float Ab = FMath::DegreesToRadians(R.FRandRange(0.f, 360.f));
	Out[n++] = { FVector(FMath::Cos(Ab) * 170.f, FMath::Sin(Ab) * 170.f, 130.f), 100.f };
}

void AOPSmoke::SetupLayout()
{
	if (bLayoutReady) return;
	bLayoutReady = true;
	BuildLayout(LayoutSeed, Spheres);
	BoundC = FVector(0, 0, 150.f);
	BoundR = 0.f;
	for (const FSphere& S : Spheres) BoundR = FMath::Max(BoundR, FVector::Dist(S.C, BoundC) + S.R);
}

bool AOPSmoke::BlocksSegment(const FVector& A, const FVector& B) const
{
	const float G = GetGrowth();
	if (G < 0.05f || !bLayoutReady) return false;
	const FVector O = GetActorLocation();
	{	// bounding sphere first
		const FVector PA = A - (O + BoundC * G), PB = B - (O + BoundC * G);
		const float Rb = BoundR * G;
		if (SegDistSqOrigin(PA, PB) >= Rb * Rb) return false;
	}
	for (const FSphere& S : Spheres)
	{
		const FVector C = O + S.C * G;
		const float R = S.R * G;
		if (SegDistSqOrigin(A - C, B - C) < R * R) return true;
	}
	return false;
}

bool AOPSmoke::ContainsPoint(const FVector& P) const
{
	const float G = GetGrowth();
	if (G < 0.05f || !bLayoutReady) return false;
	const FVector O = GetActorLocation();
	for (const FSphere& S : Spheres)
		if (FVector::DistSquared(P, O + S.C * G) < FMath::Square(S.R * G)) return true;
	return false;
}

void AOPSmoke::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPSmoke, StartTime);
	DOREPLIFETIME(AOPSmoke, LayoutSeed);
}

double AOPSmoke::Now() const
{
	const UWorld* W = GetWorld();
	const AGameStateBase* GS = W ? W->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : (W ? W->GetTimeSeconds() : 0.0);
}

float AOPSmoke::GetGrowth() const
{
	const float E = float(Now() - StartTime);
	const float Up = FMath::Clamp(E / 0.9f, 0.f, 1.f);
	const float Down = FMath::Clamp((Lifetime - E) / 1.2f, 0.f, 1.f);
	return FMath::InterpEaseOut(0.f, 1.f, FMath::Min(Up, Down), 2.f);
}

void AOPSmoke::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		static int32 Counter = 0;
		StartTime = Now();
		LayoutSeed = (++Counter * 2654435) ^ int32(GetTypeHash(GetActorLocation().GridSnap(1.f)) & 0x7fffffff);
		SetLifeSpan(Lifetime);
	}
	SetupLayout();
	GSmokes.Add(this);
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	if (Now() - StartTime < 1.0) OPPlaySound(this, EOPSound::SmokePop, GetCenter()); // not for a smoke that was already there when we joined
	if (Now() - StartTime < 1.0) OPFx::SmokePop(GetWorld(), GetActorLocation() + FVector(0, 0, 20.f));
	Inst->SetStaticMesh(OPSphere());
	Fog->SetStaticMesh(OPSphere());
	UMaterialInterface* Base = OPFx::SmokeMaterial();
	if (Base)
	{
		ShellMat = UMaterialInstanceDynamic::Create(Base, this);
		Inst->SetMaterial(0, ShellMat);
	}
	else Inst->SetMaterial(0, OPFlat(this, OPColor::Smoke));
	if (UMaterialInterface* FB = OPFx::SmokeFogMaterial()) { FogMat = UMaterialInstanceDynamic::Create(FB, this); Fog->SetMaterial(0, FogMat); }
	for (const FSphere& S : Spheres)
		Inst->AddInstance(FTransform(FQuat::Identity, S.C, FVector(S.R * 2.02f / 100.f)), false);   // +1 % for the polygonal sphere
	Inst->SetBoundsScale(1.5f);
	// the same 16 spheres go to both materials (the shader smooths the normals between them, the fog test uses them as well)
	auto Feed = [this](UMaterialInstanceDynamic* M)
	{
		if (!M) return;
		const FVector O = GetActorLocation();
		M->SetVectorParameterValue(TEXT("Origin"), FLinearColor(O.X, O.Y, O.Z, 0.f));
		for (int32 i = 0; i < NumSpheres; ++i)
			M->SetVectorParameterValue(*FString::Printf(TEXT("S%d"), i), FLinearColor(Spheres[i].C.X, Spheres[i].C.Y, Spheres[i].C.Z, 0.f));
		for (int32 q = 0; q < 6; ++q)
		{
			auto Rr = [&](int32 k) { return k < NumSpheres ? Spheres[k].R : 0.f; };
			M->SetVectorParameterValue(*FString::Printf(TEXT("R%d"), q), FLinearColor(Rr(q * 3), Rr(q * 3 + 1), Rr(q * 3 + 2), 0.f));
		}
	};
	Feed(ShellMat); Feed(FogMat);
	if (ShellMat)
	{
		ShellMat->SetScalarParameterValue(TEXT("Seed"), float(LayoutSeed & 1023) * 0.37f);
		FVector Sun(-0.4f, -0.3f, 0.8f);
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { Sun = -It->GetActorForwardVector(); break; }
		ShellMat->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(Sun.X, Sun.Y, Sun.Z, 0.f));
	}
	UpdateScale();
}

void AOPSmoke::EndPlay(const EEndPlayReason::Type Reason)
{
	GSmokes.RemoveAll([this](const TWeakObjectPtr<AOPSmoke>& P) { return P.Get() == this || !P.IsValid(); });
	Super::EndPlay(Reason);
}

void AOPSmoke::UpdateScale()
{
	const float G = GetGrowth();
	Body->SetVisibility(G > 0.001f, false);
	Body->SetRelativeScale3D(FVector(FMath::Max(G, 0.001f)));
	if (ShellMat)
	{
		// dithered dissolve only while it grows or shrinks; steady state is fully closed
		const float Diss = G >= 0.995f ? 0.f : FMath::Pow(1.f - G, 1.5f) * 0.8f;
		if (Diss != LastDissolve && (Diss == 0.f || !FMath::IsNearlyEqual(Diss, LastDissolve, 0.004f))) { LastDissolve = Diss; ShellMat->SetScalarParameterValue(TEXT("Dissolve"), Diss); }
	}
	if (G != LastG)
	{
		LastG = G;
		if (ShellMat) ShellMat->SetScalarParameterValue(TEXT("G"), G);
		if (FogMat) FogMat->SetScalarParameterValue(TEXT("G"), G);
	}
	// the viewer's camera (players and spectators alike): a full-screen fog fades in from 70 cm outside the smoke and is complete
	// 20 cm outside, before the near plane (up to ~18 cm at the screen corners) can cut a hole into the shell. With the fog
	// complete the shell of this smoke is not drawn at all, so from inside there is no polygon and no clipped edge to see.
	float Amt = 0.f; FVector Cam = FVector::ZeroVector;
	if (FogMat && G > 0.05f)
	{
		const UWorld* W = GetWorld();
		const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (PC && PC->PlayerCameraManager)
		{
			Cam = PC->PlayerCameraManager->GetCameraLocation();
			const FVector O = GetActorLocation();
			float Depth = -1e9f;   // how far inside the union the camera is (negative: outside)
			for (const FSphere& S : Spheres) Depth = FMath::Max(Depth, S.R * G - (float)FVector::Dist(Cam, O + S.C * G));
			Amt = FMath::Clamp((Depth + 70.f) / 50.f, 0.f, 1.f);
		}
	}
	const bool bFog = Amt > 0.002f;
	if (bFog)
	{
		Fog->SetWorldLocationAndRotation(Cam, FQuat::Identity); Fog->SetWorldScale3D(FVector(1.2f));
		FogMat->SetScalarParameterValue(TEXT("Amt"), Amt);
	}
	if (Fog->IsVisible() != bFog) Fog->SetVisibility(bFog);
	const bool bShell = G > 0.001f && Amt < 0.999f;
	if (Inst->IsVisible() != bShell) Inst->SetVisibility(bShell);
}

void AOPSmoke::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateScale();
}

bool AOPSmoke::HasLineOfSight(const UWorld* World, const FVector& A, const FVector& B, bool bIgnoreSmoke)
{
	if (!World) return true;
	FHitResult H;
	if (World->LineTraceSingleByChannel(H, A, B, ECC_Visibility)) return false;
	if (bIgnoreSmoke) return true;
	for (int32 i = GSmokes.Num() - 1; i >= 0; --i)
	{
		const AOPSmoke* S = GSmokes[i].Get();
		if (!S) { GSmokes.RemoveAtSwap(i); continue; }
		if (S->GetWorld() != World) continue;
		if (S->BlocksSegment(A, B)) return false;
	}
	return true;
}

// ---------------------------------------------------------------- Charge

AOPCharge::AOPCharge()
{
	bReplicates = true;
	SetReplicateMovement(false);
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(5.f);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Brick = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Brick"));
	Brick->SetupAttachment(Root);
	Brick->SetRelativeScale3D(FVector(0.16f, 0.16f, 0.07f));
	NoCollision(Brick);
	Blast = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blast"));
	Blast->SetupAttachment(Root);
	NoCollision(Blast);
	Blast->SetVisibility(false);
}

void AOPCharge::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (!SetupItemMesh(Brick, TEXT("charge"), FLinearColor(1.f, 0.45f, 0.08f)))
		{
			Brick->SetStaticMesh(OPCube());
			BrickMat = OPFlat(this, OPColor::Breakable);
			Brick->SetMaterial(0, BrickMat);
		}
		SetupVisual(Blast, OPSphere(), FLinearColor(1.f, 0.45f, 0.05f));
	}
	else SetActorTickEnabled(false);
	if (HasAuthority())
		GetWorldTimerManager().SetTimer(Timer, this, &AOPCharge::Explode, 2.5f, false);
}

void AOPCharge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	if (BlastStart >= 0)
	{
		const float T = float(Now - BlastStart);
		if (T >= 0.2f) { Blast->SetVisibility(false); BlastStart = -1; SetActorTickEnabled(false); return; }
		Blast->SetRelativeScale3D(FVector(FMath::Lerp(0.5f, 6.f, T / 0.2f)));
		return;
	}
	if (BrickMat)
	{
		const int32 BeepIdx = (int32)FMath::FloorToInt(Now / 0.4);
		if (BeepIdx != LastBeep) { LastBeep = BeepIdx; OPPlaySound(this, EOPSound::ChargeBeep, GetActorLocation()); }
		const bool bOn = FMath::Fmod(Now, 0.4) < 0.2;
		BrickMat->SetVectorParameterValue(TEXT("Color"), OPLinear(bOn ? FLinearColor(1.f, 0.1f, 0.05f) : OPColor::Bomb));
	}
}

void AOPCharge::Explode()
{
	UWorld* W = GetWorld();
	const FVector Loc = GetActorLocation();
	if (AOPMap* Map = AOPMap::Get(W))
	{
		for (AOPBreakable* B : Map->GetBreakables())
		{
			if (!B) continue;
			const FVector Half = B->GetSize() * 0.5f;
			const FVector C = B->GetActorLocation();
			const FVector Closest(FMath::Clamp(Loc.X, C.X - Half.X, C.X + Half.X), FMath::Clamp(Loc.Y, C.Y - Half.Y, C.Y + Half.Y), FMath::Clamp(Loc.Z, C.Z - Half.Z, C.Z + Half.Z));
			const float D = FVector::Dist(Closest, Loc);
			if (D <= 160.f) B->ServerBreak(Closest, FMath::Lerp(160.f, 110.f, D / 160.f));
		}
	}
	AController* From = OwnerController.Get();
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* C = *It;
		if (!C->IsAlive()) continue;
		const FVector Target = C->GetActorLocation();
		const float D = FVector::Dist(Target, Loc);
		if (D > 300.f) continue;
		float Dmg = 110.f * (1.f - D / 300.f);
		if (!AOPSmoke::HasLineOfSight(W, Loc + GetActorUpVector() * 10.f, Target, true)) Dmg *= 0.4f;
		if (Dmg >= 1.f) C->ServerDamage(Dmg, From, EOPWeaponId::None, false);
	}
	MulticastExplode();
	SetLifeSpan(0.6f);
}

void AOPCharge::MulticastExplode_Implementation()
{
	BlastStart = GetWorld()->GetTimeSeconds();
	OPPlaySound(this, EOPSound::Explosion, GetActorLocation());
	Brick->SetVisibility(false);
	Blast->SetVisibility(false);
	if (GetNetMode() != NM_DedicatedServer) { OPFx::ChargeBlast(GetWorld(), GetActorLocation(), GetActorUpVector()); BlastStart = -1; }
}

bool AOPCharge::ServerPlace(AOPCharacter* Owner, const FVector& Eye, const FVector& Dir)
{
	if (!Owner) return false;
	UWorld* W = Owner->GetWorld();
	FHitResult H;
	FCollisionQueryParams Q(NAME_None, false, Owner);
	if (!W->LineTraceSingleByChannel(H, Eye, Eye + Dir.GetSafeNormal() * 200.f, ECC_Visibility, Q)) return false;
	const FVector N = H.ImpactNormal.GetSafeNormal();
	FTransform T(FRotationMatrix::MakeFromZ(N).Rotator(), H.ImpactPoint + N * 3.f);
	AOPCharge* C = W->SpawnActorDeferred<AOPCharge>(AOPCharge::StaticClass(), T, Owner, Owner, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!C) return false;
	C->OwnerController = Owner->GetController();
	C->FinishSpawning(T);
	return true;
}
