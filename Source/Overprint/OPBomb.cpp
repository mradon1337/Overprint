#include "OPBomb.h"
#include "OPView.h"
#include "OPFx.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"

AOPBomb::AOPBomb()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(OPCube());
	Body->SetRelativeScale3D(FVector(0.35f, 0.22f, 0.12f));
	Body->SetRelativeLocation(FVector(0, 0, 6.f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(false);

	Light = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetStaticMesh(OPCube());
	Light->SetRelativeScale3D(FVector(0.07f, 0.07f, 0.05f));
	Light->SetRelativeLocation(FVector(0, 0, 14.f));
	Light->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Light->SetCastShadow(false);
}

void AOPBomb::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPBomb, bPlanted);
	DOREPLIFETIME(AOPBomb, Site);
	DOREPLIFETIME(AOPBomb, ExplodeAt);
}

void AOPBomb::BeginPlay()
{
	Super::BeginPlay();
	if (Body)
	{
		if (UStaticMesh* SM = OPWeaponMesh(TEXT("bomb")))
		{
			Body->SetStaticMesh(SM); Body->SetRelativeScale3D(FVector(1.f)); Body->SetRelativeLocation(FVector(0, 0, 5.5f));
			TArray<UMaterialInstanceDynamic*> Mats; OPWeaponMaterials(this, FLinearColor(1.f, 0.55f, 0.15f), Mats);
			for (int32 i = 0; i < Mats.Num(); ++i) if (Mats[i]) Body->SetMaterial(i, Mats[i]);
			if (Light) { Light->SetRelativeScale3D(FVector(0.05f, 0.03f, 0.05f)); Light->SetRelativeLocation(FVector(10.f, 9.6f, 3.f)); }
		}
		else Body->SetMaterial(0, OPFlat(this, OPColor::Bomb));
	}
	LightMat = OPFlat(this, FLinearColor(0.25f, 0.02f, 0.02f));
	if (Light && LightMat) Light->SetMaterial(0, LightMat);
}

void AOPBomb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();

	if (bExploded)
	{
		if (Blast)
		{
			const float T = (float)(Now - ExplodeTime);
			const float A = FMath::Clamp(T / 0.5f, 0.f, 1.f);
			const float Ease = 1.f - FMath::Square(1.f - A);
			Blast->SetWorldScale3D(FVector(FMath::Max(0.1f, Ease * 14.f)));
			if (T > 0.8f) Blast->SetVisibility(false);
		}
		return;
	}

	bool bOn = false;
	if (bPlanted)
	{
		const AGameStateBase* GS = GetWorld()->GetGameState();
		const double Server = GS ? GS->GetServerWorldTimeSeconds() : Now;
		const double Left = FMath::Max(0.0, ExplodeAt - Server);
		const float Urgency = 1.f - FMath::Clamp((float)(Left / 35.0), 0.f, 1.f);
		const float Freq = FMath::Lerp(1.5f, 12.f, Urgency);
		bOn = FMath::Frac((float)(Now * Freq)) < 0.5f;
		if (Now >= NextBeep)
		{
			// beep interval shrinks from 1 s to 0.12 s over the 35 s
			NextBeep = Now + FMath::Lerp(1.0, 0.12, (double)Urgency);
			OPPlaySound(this, EOPSound::BombBeep, GetActorLocation());
		}
	}
	if (bOn != bLightOn)
	{
		bLightOn = bOn;
		if (bOn && bPlanted)
		{
			const AGameStateBase* GS2 = GetWorld()->GetGameState();
			const double Left2 = FMath::Max(0.0, ExplodeAt - (GS2 ? GS2->GetServerWorldTimeSeconds() : Now));
			OPFx::BombPulse(GetWorld(), GetActorLocation(), 1.f - FMath::Clamp((float)(Left2 / 35.0), 0.f, 1.f));
		}
		if (LightMat) LightMat->SetVectorParameterValue(TEXT("Color"), OPLinear(bOn ? FLinearColor(1.f, 0.08f, 0.05f) : FLinearColor(0.25f, 0.02f, 0.02f)));
	}
}

void AOPBomb::MulticastExplode_Implementation()
{
	if (bExploded) return;
	bExploded = true;
	ExplodeTime = GetWorld()->GetTimeSeconds();
	OPPlaySound(this, EOPSound::Explosion, GetActorLocation());
	if (Body) Body->SetVisibility(false);
	if (Light) Light->SetVisibility(false);

	OPFx::BombBlast(GetWorld(), GetActorLocation());
	if (UOPDebrisSubsystem* Sub = GetWorld()->GetSubsystem<UOPDebrisSubsystem>()) Sub->Burst(GetActorLocation() + FVector(0, 0, 30), GetActorLocation() - FVector(0, 0, 60), 40);
}
