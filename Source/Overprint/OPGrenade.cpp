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
	if (!SetupItemMesh(Brick, bSmoke ? TEXT("smoke") : TEXT("flash"), bSmoke ? FLinearColor(0.55f, 0.75f, 1.f) : FLinearColor(1.f, 0.85f, 0.2f)))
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
	SetNetUpdateFrequency(2.f);
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeLocation(FVector(0, 0, 120.f));

	Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));
	Shell->SetupAttachment(Body);
	// visible volume == blocking volume (see HasLineOfSight): horizontal Radius*0.85, vertical 200*0.85, +1 % for the polygonal sphere
	Shell->SetRelativeScale3D(FVector(Radius * 2.f * BlockFactor * 1.01f / 100.f, Radius * 2.f * BlockFactor * 1.01f / 100.f, 400.f * BlockFactor * 1.01f / 100.f));
	NoCollision(Shell);
}

void AOPSmoke::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPSmoke, StartTime);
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
		StartTime = Now();
		SetLifeSpan(Lifetime);
	}
	GSmokes.Add(this);
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	if (Now() - StartTime < 1.0) OPPlaySound(this, EOPSound::SmokePop, GetCenter()); // not for a smoke that was already there when we joined
	if (Now() - StartTime < 1.0) OPFx::SmokePop(GetWorld(), GetCenter() - FVector(0, 0, 100.f));
	Shell->SetStaticMesh(OPSphere());
	if (UMaterialInterface* Base = OPFx::SmokeMaterial())
	{
		ShellMat = UMaterialInstanceDynamic::Create(Base, this);
		const FVector L = GetActorLocation();
		ShellMat->SetScalarParameterValue(TEXT("Seed"), FMath::Frac(FMath::Abs(L.X * 0.0137f + L.Y * 0.0291f)) * 5.f);
		ShellMat->SetVectorParameterValue(TEXT("Center"), FLinearColor(GetCenter().X, GetCenter().Y, GetCenter().Z, 0.f));
		Shell->SetMaterial(0, ShellMat);
	}
	else SetupVisual(Shell, OPSphere(), OPColor::Smoke);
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
	Body->SetVisibility(G > 0.001f, true);
	Body->SetRelativeScale3D(FVector(FMath::Max(G, 0.001f)));
	if (ShellMat)
	{
		// dithered dissolve only while it grows or shrinks; steady state is fully closed
		const float Diss = G >= 0.995f ? 0.f : FMath::Pow(1.f - G, 1.5f) * 0.8f;
		if (Diss != LastDissolve && (Diss == 0.f || !FMath::IsNearlyEqual(Diss, LastDissolve, 0.004f))) { LastDissolve = Diss; ShellMat->SetScalarParameterValue(TEXT("Dissolve"), Diss); }
	}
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
	constexpr float ZSquash = Radius / 200.f; // vertical half-extent 200 vs horizontal radius
	for (int32 i = GSmokes.Num() - 1; i >= 0; --i)
	{
		const AOPSmoke* S = GSmokes[i].Get();
		if (!S) { GSmokes.RemoveAtSwap(i); continue; }
		if (S->GetWorld() != World) continue;
		const float G = S->GetGrowth();
		if (G < 0.05f) continue;
		const float R = Radius * G * BlockFactor;
		const FVector C = S->GetCenter();
		FVector PA = A - C, PB = B - C;
		PA.Z *= ZSquash; PB.Z *= ZSquash;
		if (SegDistSqOrigin(PA, PB) < R * R) return false;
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
