#include "OPRange.h"
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPHUD.h"
#include "OPKit.h"
#include "OPLoading.h"
#include "OPPlayerController.h"
#include "OPRecoil.h"
#include "OPSettings.h"
#include "OPSound.h"
#include "OPVisuals.h"
#include "OPWeaponComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	TWeakObjectPtr<AOPRange> GRange;
	const FVector RangeBase(0.0, 0.0, 9000.0);        // the shooter's feet
	constexpr double HeadZ = 160.0;                   // middle of the head of a standing man above his floor
	constexpr double WallHalf = 600.0, WallTop = 680.0;

	/** A paper lantern of the map (its paper glows, the bloom does the rest), hung at P. Not through FOPKitPlacer: those are static and this wall moves. */
	void RangeLantern(AActor* A, USceneComponent* Parent, const FVector& P, double Scale, const TCHAR* Piece, const TCHAR* Paper)
	{
		const FOPKitPiece* K = FOPKit::Find(FName(Piece));
		UStaticMesh* Mesh = K ? FOPKit::LoadMesh(*K) : nullptr;
		if (!Mesh) return;
		UInstancedStaticMeshComponent* S = NewObject<UInstancedStaticMeshComponent>(A);
		S->SetupAttachment(Parent);
		S->SetStaticMesh(Mesh);
		S->SetMaterial(1, FOPKit::Material(FName(Paper)));
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		S->SetCastShadow(false);
		S->NumCustomDataFloats = 3;
		S->RegisterComponent();
		S->AddInstance(FTransform(FRotator::ZeroRotator, P, FVector(Scale)));
		const float White[3] = { 1.f, 1.f, 1.f };
		S->SetCustomData(0, MakeArrayView(White, 3), true);
	}

	UStaticMeshComponent* RangeBlock(AActor* A, USceneComponent* Parent, const FVector& P, const FVector& Size, UMaterialInterface* M, bool bSolid, UStaticMesh* Mesh = nullptr)
	{
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(A);
		S->SetupAttachment(Parent);
		S->SetStaticMesh(Mesh ? Mesh : OPCube());
		S->SetRelativeLocation(P); S->SetRelativeScale3D(Size / 100.0);
		S->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		S->SetCollisionResponseToAllChannels(bSolid ? ECR_Block : ECR_Ignore);
		S->SetCastShadow(false);
		S->RegisterComponent();
		if (M) S->SetMaterial(0, M);
		return S;
	}
	UInstancedStaticMeshComponent* RangeDots(AActor* A, USceneComponent* Parent, const FLinearColor& C, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* S = NewObject<UInstancedStaticMeshComponent>(A);
		S->SetupAttachment(Parent);
		S->SetStaticMesh(Mesh);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		S->SetCastShadow(false);
		S->RegisterComponent();
		S->SetMaterial(0, OPFlat(S, C));
		return S;
	}
}

AOPRange::AOPRange()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AOPRange* AOPRange::Get(const UWorld* W) { AOPRange* R = GRange.Get(); return R && R->GetWorld() == W ? R : nullptr; }
bool AOPRange::IsOn() { return GRange.IsValid(); }

void AOPRange::EndPlay(const EEndPlayReason::Type Why)
{
	if (GRange.Get() == this) GRange = nullptr;
	Super::EndPlay(Why);
}

void AOPRange::BeginPlay()
{
	Super::BeginPlay();
	GRange = this;
	SetActorLocation(RangeBase);
	auto Paint = [this](EOPPaint St, const FLinearColor& A, const FLinearColor& B, float Scale)
	{
		FOPPaintSpec S; S.Style = St; S.C1 = A; S.C2 = B; S.Scale = Scale; S.Seed = 3.f; return OPPaint(this, S);
	};
	UMaterialInterface* Stone = Paint(EOPPaint::Stone, FLinearColor(0.34f, 0.36f, 0.47f), FLinearColor(0.24f, 0.25f, 0.35f), 1.f);
	UMaterialInterface* Wood = Paint(EOPPaint::Wood, FLinearColor(0.42f, 0.27f, 0.20f), FLinearColor(0.28f, 0.17f, 0.15f), 1.f);
	UMaterialInterface* Brass = OPFlat(this, FLinearColor(0.77f, 0.60f, 0.36f));
	UMaterialInterface* Lamp = OPFlat(this, FLinearColor(1.f, 0.72f, 0.32f));

	// the floor up to the farthest wall, a line to stand at, and rails nobody can leave (they let bullets through)
	RangeBlock(this, RootComponent, FVector(1180.0, 0.0, -20.0), FVector(2760.0, 2.0 * WallHalf, 40.0), Stone, true);
	RangeBlock(this, RootComponent, FVector(62.0, 0.0, 0.5), FVector(5.0, 440.0, 1.0), Brass, false);
	const FVector Rails[4][2] = { { FVector(80, 0, 150), FVector(20, 480, 500) }, { FVector(-160, 0, 150), FVector(20, 480, 500) }, { FVector(-40, 230, 150), FVector(260, 20, 500) }, { FVector(-40, -230, 150), FVector(260, 20, 500) } };
	for (const FVector (&R)[2] : Rails)
	{
		UStaticMeshComponent* S = RangeBlock(this, RootComponent, R[0], R[1], nullptr, true);
		S->SetVisibility(false);
		S->SetCollisionResponseToAllChannels(ECR_Ignore);
		S->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); S->SetCollisionResponseToChannel(OP_PAWN_ATTACK, ECR_Block); S->SetCollisionResponseToChannel(OP_PAWN_DEFEND, ECR_Block);
	}
	for (const double Y : { -225.0, 225.0 })
	{
		RangeBlock(this, RootComponent, FVector(62.0, Y, 45.0), FVector(8.0, 8.0, 90.0), Wood, false);
		RangeLantern(this, RootComponent, FVector(62.0, Y, 137.0), 0.6, TEXT("lan_box"), TEXT("PaperCream"));
	}

	// ---- the wall: everything hangs on one component that moves with the distance
	Wall = NewObject<USceneComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->RegisterComponent();
	RangeBlock(this, Wall, FVector(20.0, 0.0, WallTop * 0.5), FVector(40.0, 2.0 * WallHalf, WallTop), OPFlat(this, FLinearColor(0.28f, 0.29f, 0.39f)), true);
	for (const double Y : { -WallHalf - 12.0, WallHalf + 12.0 })
	{
		RangeBlock(this, Wall, FVector(10.0, Y, WallTop * 0.5 + 10.0), FVector(60.0, 24.0, WallTop + 20.0), Wood, false);
		RangeLantern(this, Wall, FVector(-46.0, Y, WallTop + 2.0), 1.15, TEXT("lan_round"), TEXT("PaperAmber"));
		RangeBlock(this, Wall, FVector(-32.0, Y, WallTop + 4.0), FVector(40.0, 8.0, 8.0), Wood, false);
	}
	RangeBlock(this, Wall, FVector(10.0, 0.0, WallTop + 10.0), FVector(64.0, 2.0 * WallHalf + 48.0, 22.0), Wood, false);
	UInstancedStaticMeshComponent* Grid = RangeDots(this, Wall, FLinearColor(0.38f, 0.40f, 0.52f), OPCube());
	for (int32 i = -5; i <= 5; ++i) Grid->AddInstance(FTransform(FQuat::Identity, FVector(-0.2, i * 100.0, WallTop * 0.5), FVector(0.004, 0.012, WallTop / 100.0)));
	for (int32 i = 1; i <= 6; ++i) Grid->AddInstance(FTransform(FQuat::Identity, FVector(-0.2, 0.0, i * 100.0), FVector(0.004, 2.0 * WallHalf / 100.0, 0.012)));
	// the man: exactly the hit boxes of a standing player seen from the front, with a thin brass edge
	UMaterialInterface* Dark = OPFlat(this, FLinearColor(0.11f, 0.11f, 0.19f));
	const FVector Body(0.0, 54.0, 154.0), Head(0.0, 28.0, 30.0);
	RangeBlock(this, Wall, FVector(-0.4, 0.0, 77.0), FVector(0.4, Body.Y + 3.0, Body.Z + 3.0), Brass, false);
	RangeBlock(this, Wall, FVector(-0.5, 0.0, HeadZ), FVector(0.4, Head.Y + 3.0, Head.Z + 3.0), Brass, false);
	RangeBlock(this, Wall, FVector(-0.8, 0.0, 77.0), FVector(0.4, Body.Y, Body.Z), Dark, false);
	RangeBlock(this, Wall, FVector(-0.9, 0.0, HeadZ), FVector(0.4, Head.Y, Head.Z), OPFlat(this, FLinearColor(0.17f, 0.16f, 0.29f)), false);

	HitsIn = RangeDots(this, Wall, FLinearColor(1.f, 0.80f, 0.35f), OPSphere());
	HitsOut = RangeDots(this, Wall, FLinearColor(1.f, 0.42f, 0.10f), OPSphere());
	IdealLines = RangeDots(this, Wall, FLinearColor(0.50f, 0.52f, 0.66f), OPCube());
	HandLines = RangeDots(this, Wall, FLinearColor(0.42f, 0.41f, 0.56f), OPCube());
	IdealDots = RangeDots(this, Wall, FLinearColor(0.97f, 0.94f, 0.88f), OPSphere());
	HandDots = RangeDots(this, Wall, FLinearColor(0.70f, 0.67f, 0.86f), OPSphere());
	Guide = RangeBlock(this, Wall, FVector::ZeroVector, FVector(10.0), Lamp, false, OPSphere());
	SetDistance(0);
}

FVector AOPRange::OnWall(double Right, double Up, double Out) const { return FVector(-Out, Right, HeadZ + Up); }

FVector2D AOPRange::Cm(const FVector2D& Deg) const
{
	return FVector2D(FMath::Tan(FMath::DegreesToRadians(Deg.X)), FMath::Tan(FMath::DegreesToRadians(Deg.Y))) * (GetDistance() * 100.0);
}

/** The path the mouse has to take: the pattern upside down, so it starts high and goes down to the height of the head. */
FVector AOPRange::HandPoint(float Idx) const
{
	const FOPWeaponStats& W = OPWeapon(Shown);
	double Top = 0; for (const FVector2D& P : W.Recoil) Top = FMath::Max(Top, P.Y);
	const FVector2D P = OPRecoil::At(W, Idx), C = Cm(FVector2D(-P.X, Top - P.Y));
	return OnWall(Side() + C.X, C.Y, 1.5);
}

FVector AOPRange::IdealPoint(int32 i) const
{
	const FVector2D C = Cm(OPRecoil::At(OPWeapon(Shown), (float)i));
	return Wall->GetComponentTransform().TransformPosition(OnWall(C.X - Side(), C.Y, 1.5));
}

void AOPRange::Link(UInstancedStaticMeshComponent* To, const FVector& A, const FVector& B) const
{
	const FVector D = B - A;
	const double Th = (0.3 + 0.1 * GetDistance()) / 100.0;
	To->AddInstance(FTransform(FRotationMatrix::MakeFromXY(D.GetSafeNormal(), FVector::ForwardVector).ToQuat(), (A + B) * 0.5 + FVector(0.7, 0.0, 0.0), FVector(D.Size() / 100.0, 0.004, Th)));
}

void AOPRange::DrawPattern()
{
	IdealDots->ClearInstances(); HandDots->ClearInstances(); IdealLines->ClearInstances(); HandLines->ClearInstances();
	const FOPWeaponStats& W = OPWeapon(Shown);
	const double R = 0.5 * GetDistance() + 0.3;
	if (Shown == EOPWeaponId::None) return;
	for (int32 i = 0; i < W.Mag; ++i)
	{
		const FVector2D C = Cm(W.Recoil[i]);
		if (bIdeal) IdealDots->AddInstance(FTransform(FQuat::Identity, OnWall(C.X - Side(), C.Y, 1.5), FVector(0.006, R / 100.0, R / 100.0)));
		if (bIdeal && i > 0) { const FVector2D B = Cm(W.Recoil[i - 1]); Link(IdealLines, OnWall(B.X - Side(), B.Y, 1.5), OnWall(C.X - Side(), C.Y, 1.5)); }
		if (bHand && i > 0) Link(HandLines, HandPoint((float)(i - 1)), HandPoint((float)i));
		if (bHand) HandDots->AddInstance(FTransform(FQuat::Identity, HandPoint((float)i), FVector(0.006, R / 100.0, R / 100.0)));
	}
	Guide->SetRelativeScale3D(FVector(0.01, R * 2.4 / 100.0, R * 2.4 / 100.0));
	Guide->SetVisibility(bHand);
}

void AOPRange::ClearShots()
{
	HitsIn->ClearInstances(); HitsOut->ClearInstances();
	Hits.Reset(); Shots = InBody = InHead = 0;
	bDone = true;
}

void AOPRange::SetDistance(int32 Idx)
{
	DistIdx = Idx;
	Wall->SetRelativeLocation(FVector(GetDistance() * 100.0, 0.0, 0.0));
	ClearShots();
	bHasResult = false;
	DrawPattern();
}

void AOPRange::OnShot(const FVector& P, bool bHit, EOPWeaponId Id)
{
	if (bDone) { ClearShots(); bDone = false; }
	++Shots;
	LastShot = GetWorld()->GetTimeSeconds();
	const FVector L = Wall->GetComponentTransform().InverseTransformPosition(P);
	if (bHit && L.X < 5.0 && L.X > -5.0 && FMath::Abs(L.Y) <= WallHalf && L.Z >= 0.0 && L.Z <= WallTop)
	{
		const bool bH = FMath::Abs(L.Y) <= 14.0 && FMath::Abs(L.Z - HeadZ) <= 15.0, bB = bH || (FMath::Abs(L.Y) <= 27.0 && L.Z <= 154.0);
		Hits.Add(FVector2D(L.Y, L.Z - HeadZ));
		InBody += bB ? 1 : 0; InHead += bH ? 1 : 0;
		const double R = (2.0 + 0.44 * GetDistance()) / 100.0;
		(bB ? HitsIn : HitsOut)->AddInstance(FTransform(FQuat::Identity, FVector(-2.5 - 0.02 * Shots, L.Y, L.Z), FVector(0.01, R, R)));
	}
	const AOPCharacter* C = Cast<AOPCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
	if (C && C->Weapon && C->Weapon->GetAmmo() <= 0) Finish();
}

void AOPRange::Finish()
{
	bDone = true;
	if (Shots < 3) return;   // a single test shot is not a try
	FOPRangeResult R;
	R.Shots = Shots;
	double D2 = 0;
	for (int32 i = 0; i < Hits.Num(); ++i) for (int32 j = i + 1; j < Hits.Num(); ++j) D2 = FMath::Max(D2, FVector2D::DistSquared(Hits[i], Hits[j]));
	R.Group = (float)FMath::Sqrt(D2); R.Body = 100.f * InBody / Shots; R.Head = 100.f * InHead / Shots;
	const FOPRangeResult* Old = Last.Find(ResultKey());
	bHasPrev = Old != nullptr;
	if (Old) Prev = *Old;
	Result = R; bHasResult = true;
	Last.Add(ResultKey(), R);
	UE_LOG(LogTemp, Display, TEXT("OPRANGE result weapon=%d dist=%d shots=%d group=%.1f body=%.0f head=%.0f prev=%.1f"), (int32)Shown, GetDistance(), R.Shots, R.Group, R.Body, R.Head, bHasPrev ? Prev.Group : -1.f);
}

const TCHAR* AOPRange::Pick(AOPCharacter* C, EOPItem Item)
{
	if (!C || !C->Weapon) return nullptr;
	if (Item < EOPItem::Pistol || Item > EOPItem::Sniper) return TEXT("Tutaj ćwiczysz tylko broń");
	C->Weapon->PracticeTake((EOPWeaponId)(uint8)Item);
	return nullptr;
}

FKey AOPRange::KeyFor(EKey K)
{
	const FKey Want[NumKeys] = { EKeys::T, EKeys::G, EKeys::V, EKeys::X }, Else[NumKeys] = { EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5 };
	return OPS().ActionOf(Want[K]) == EOPAction::Count ? Want[K] : Else[K];
}

bool AOPRange::Key(const FKey& K)
{
	if (K == KeyFor(Distance)) SetDistance((DistIdx + 1) % UE_ARRAY_COUNT(Dists));
	else if (K == KeyFor(Ideal)) { bIdeal = !bIdeal; DrawPattern(); }
	else if (K == KeyFor(Hand)) { bHand = !bHand; DrawPattern(); }
	else if (K == KeyFor(Clear))
	{
		// everything from the start: marks, the result and what it is compared with, and a full magazine
		ClearShots(); bHasResult = bHasPrev = false; Last.Remove(ResultKey());
		const AOPCharacter* C = Cast<AOPCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
		if (C && C->Weapon) C->Weapon->ServerRefill();
	}
	else return false;
	return true;
}

void AOPRange::TickGuide(double Now)
{
	const FOPWeaponStats& W = OPWeapon(Shown);
	const double Step = 60.0 / FMath::Max(1.f, W.RPM);
	float Idx = 0.f;
	if (Now - LastShot < 1.5)
	{
		// while firing: glides to where the hand has to be for the next shot
		const AOPCharacter* C = Cast<AOPCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
		const float At = C && C->Weapon ? C->Weapon->GetRecoilIndex() : 0.f;
		Idx = FMath::Max(0.f, At - 1.f + (float)FMath::Clamp((Now - LastShot) / Step, 0.0, 1.0));
	}
	else
	{
		// at rest: shows the whole magazine at the speed of the weapon, over and over
		const double Len = W.Mag * Step + 1.2;
		Idx = (float)FMath::Min(FMath::Fmod(Now, Len) / Step, (double)W.Mag - 1.0);
	}
	Guide->SetRelativeLocation(HandPoint(Idx) - FVector(2.0, 0.0, 0.0));
}

void AOPRange::Tick(float Dt)
{
	Super::Tick(Dt);
	AOPPlayerController* PC = Cast<AOPPlayerController>(GetWorld()->GetFirstPlayerController());
	AOPCharacter* Me = PC ? Cast<AOPCharacter>(PC->GetPawn()) : nullptr;
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!Me || !Me->Weapon || !GS) return;
	const double Now = GetWorld()->GetTimeSeconds();
	// no rounds: always "live", with the shop open
	GS->Phase = EOPRoundPhase::Live;
	GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + AOPGameState::LiveTime;
	const FVector D = Me->GetActorLocation() - RangeBase;
	if (!bPlaced || FMath::Abs(D.X) > 400.0 || FMath::Abs(D.Y) > 400.0 || D.Z < -100.0)
	{
		Me->SetActorLocation(RangeBase + FVector(0.0, 0.0, 92.0), false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator::ZeroRotator);
		Me->bHasBomb = false;
		if (AOPPlayerState* PS = PC->GetPlayerState<AOPPlayerState>()) PS->Money = 0;
		if (!bPlaced) Me->Weapon->PracticeTake(EOPWeaponId::HeavyRifle);
		bPlaced = true;
	}
	Me->Weapon->PracticeReserve();
	const EOPWeaponId Cur = Me->Weapon->GetCurrent();
	if (Cur != Shown && Cur != EOPWeaponId::None)
	{
		Shown = Cur;
		ClearShots(); bHasResult = false;
		DrawPattern();
	}
	if (!bDone && Me->Weapon->IsReloading()) Finish();
	if (bHand) TickGuide(Now);
#if !UE_BUILD_SHIPPING
	TickTest(PC, Me);
#endif
}

// ---------------------------------------------------------------- HUD

void AOPHUD::DrawRange(AOPRange* R, AOPCharacter* Own)
{
	using OPUi::EFace;
	if (OPS().bShowStats) DrawNet(nullptr);
	if (!Own || !Own->IsAlive()) return;
	DrawCrosshair(Own);
	DrawStatus(Own, nullptr);
	const FOPWeaponStats& St = OPWeapon(R->Shown);

	// every fifth shot of the ideal pattern gets its number
	if (R->bIdeal && !Own->Weapon->IsScoped() && !PC->bBuyMenu)
	{
		// each number stands on the side of its point with the most room
		TArray<FVector2D, TInlineAllocator<32>> At;
		for (int32 i = 0; i < St.Mag; ++i) { FVector2D Sp; if (!PC->ProjectWorldLocationToScreen(R->IdealPoint(i), Sp, false)) break; At.Add(Sp); }
		TArray<FVector2D, TInlineAllocator<8>> Used;
		for (int32 i = 0; i < At.Num() && At.Num() == St.Mag; ++i)
		{
			if (i > 0 && (i + 1) % 5 != 0) continue;
			const double Out = R->GetDistance() >= 25 ? 25.0 : 20.0;   // far away the dots are close together: bigger numbers, further out
			FVector2D P = At[i]; double Best = -1.0;
			for (int32 d = 0; d < 12; ++d)
			{
				const FVector2D Q = At[i] + FVector2D(Out, 0.0).GetRotated(d * 30.0) * S;
				double Room = 1e9;
				for (const FVector2D& O : At) Room = FMath::Min(Room, FVector2D::Distance(Q, O));
				for (const FVector2D& O : Used) Room = FMath::Min(Room, FVector2D::Distance(Q, O) * 0.7);
				if (Room > Best) { Best = Room; P = Q; }
			}
			if (Best < 0.55 * Out * S) continue;
			Used.Add(P);
			TextBox(FString::Printf(TEXT("%d"), i + 1), P.X - 20.f * S, P.Y - 12.f * S, 40.f * S, 24.f * S, R->GetDistance() >= 25 ? 20 : 16, OPUi::Text, 1, EFace::Bold);
		}
	}

	const float X = OPUi::Margin * S, Pw = 372.f * S, Pad = 18.f * S, In = Pw - 2.f * Pad;
	float Y = 54.f * S;
	// ---- result
	const float Rh = 236.f * S;
	Panel(X, Y, Pw, Rh, OPUi::HudPanel, OPUi::Brass);
	TextBox(TEXT("ĆWICZENIE ODRZUTU"), X + Pad, Y + 10.f * S, In, 24.f * S, OPUi::TLabel, OPUi::Amber, 0, EFace::Bold);
	TextBox(St.Name, X + Pad, Y + 36.f * S, In * 0.72f, 32.f * S, 24, OPUi::Text, 0, EFace::Bold);
	TextBox(FString::Printf(TEXT("%d m"), R->GetDistance()), X + Pad, Y + 36.f * S, In, 32.f * S, 26, OPUi::Text, 2, EFace::Cond);
	Rect(X + Pad, Y + 74.f * S, In, FMath::Max(1.f, S), OPUi::BrassDim);
	const bool bFiring = !R->bDone;
	if (bFiring || !R->bHasResult)
	{
		if (bFiring)
		{
			TextBox(TEXT("Strzał"), X + Pad, Y + 92.f * S, In, 40.f * S, OPUi::TBody, OPUi::Muted, 0);
			TextBox(FString::Printf(TEXT("%d / %d"), R->Shots, St.Mag), X + Pad, Y + 92.f * S, In, 40.f * S, 36, OPUi::Amber, 2, EFace::Cond);
		}
		else TextBox(TEXT("Celuj w głowę i wystrzelaj magazynek."), X + Pad, Y + 92.f * S, In, 40.f * S, OPUi::TLabel, OPUi::Text, 0);
		TextBox(TEXT("Wynik pojawi się po ostatnim naboju"), X + Pad, Y + 138.f * S, In, 24.f * S, 17, OPUi::Muted, 0);
		TextBox(TEXT("albo po przeładowaniu."), X + Pad, Y + 162.f * S, In, 24.f * S, 17, OPUi::Muted, 0);
	}
	else
	{
		const FOPRangeResult& A = R->Result; const FOPRangeResult& B = R->Prev;
		const bool bCmp = R->bHasPrev && A.Shots == B.Shots;   // a burst of five says nothing about a whole magazine
		auto Row = [&](int32 i, const TCHAR* Name, float V, float Old, const TCHAR* Unit, bool bLess)
		{
			const float Ry = Y + (82.f + i * 36.f) * S, Dl = FMath::RoundToFloat(V) - FMath::RoundToFloat(Old);
			TextBox(Name, X + Pad, Ry, In, 32.f * S, OPUi::TBody, OPUi::Muted, 0);
			TextBox(FString::Printf(TEXT("%.0f%s"), V, Unit), X + Pad, Ry, In - 96.f * S, 32.f * S, 30, OPUi::Text, 2, EFace::Cond);
			if (!bCmp) return;
			const bool bBetter = bLess ? Dl < 0.f : Dl > 0.f;
			TextBox(Dl == 0.f ? FString(TEXT("bez zmian")) : FString::Printf(TEXT("%s%.0f"), Dl > 0.f ? TEXT("+") : TEXT("\u2212"), FMath::Abs(Dl)), X + Pad, Ry, In, 32.f * S, Dl == 0.f ? 15 : 24,
				Dl == 0.f ? OPUi::Faint : (bBetter ? OPUi::AmberHi : OPUi::Danger), 2, Dl == 0.f ? EFace::Medium : EFace::Cond);
		};
		Row(0, TEXT("Skupienie"), A.Group, B.Group, TEXT(" cm"), true);
		Row(1, TEXT("W sylwetkę"), A.Body, B.Body, TEXT("%"), false);
		Row(2, TEXT("W głowę"), A.Head, B.Head, TEXT("%"), false);
		const FString Foot = bCmp ? FString::Printf(TEXT("Poprzednio: %.0f cm, sylwetka %.0f%%"), B.Group, B.Body)
			: R->bHasPrev ? FString::Printf(TEXT("Poprzednia próba miała inną liczbę strzałów (%d)"), B.Shots) : FString(TEXT("Pierwsza próba z tą bronią i odległością"));
		TextBox(FString::Printf(TEXT("Strzały: %d"), A.Shots), X + Pad, Y + 190.f * S, In, 20.f * S, 16, OPUi::Muted, 0);
		TextBox(Foot, X + Pad, Y + 210.f * S, In, 20.f * S, 16, OPUi::Muted, 0);
	}
	Y += Rh + 10.f * S;

	// ---- keys
	struct FLine { FKey K; FString T, V; };
	auto Act = [](EOPAction A) { return OPS().Keys[(int32)A][0]; };
	const FLine Lines[] = {
		{ Act(EOPAction::Buy), TEXT("Wybór broni"), FString() },
		{ AOPRange::KeyFor(AOPRange::Distance), TEXT("Odległość"), FString::Printf(TEXT("%d m"), R->GetDistance()) },
		{ AOPRange::KeyFor(AOPRange::Ideal), TEXT("Idealny wzór (po lewej)"), R->bIdeal ? TEXT("wł.") : TEXT("wył.") },
		{ AOPRange::KeyFor(AOPRange::Hand), TEXT("Ruch myszy (po prawej)"), R->bHand ? TEXT("wł.") : TEXT("wył.") },
		{ AOPRange::KeyFor(AOPRange::Clear), TEXT("Zacznij od nowa"), FString() },
		{ Act(EOPAction::Reload), TEXT("Przeładuj"), FString() },
		{ EKeys::Escape, TEXT("Menu"), FString() } };
	const float Lh = 34.f * S, Kh = 26.f * S;
	Panel(X, Y, Pw, Lh * UE_ARRAY_COUNT(Lines) + 20.f * S, OPUi::HudPanel, OPUi::BrassDim);
	Y += 10.f * S;
	for (const FLine& L : Lines)
	{
		KeyCap(OPKeyName(L.K), X + Pad, Y + (Lh - Kh) * 0.5f, Kh, 16, OPUi::Text);
		TextBox(L.T, X + Pad + 62.f * S, Y, In - 62.f * S - 56.f * S, Lh, OPUi::TLabel, OPUi::Text, 0);
		if (!L.V.IsEmpty()) TextBox(L.V, X + Pad, Y, In, Lh, OPUi::TLabel, OPUi::Amber, 2, EFace::Bold);
		Y += Lh;
	}
	if (PC->bBuyMenu && !PC->bMenu) DrawBuy(PC->GetPlayerState<AOPPlayerState>(), Own);
}
