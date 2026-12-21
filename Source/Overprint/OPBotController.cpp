#include "OPBotController.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPMovementComponent.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "OPMap.h"
#include "OPBomb.h"
#include "OPGrenade.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Components/CapsuleComponent.h"
#include "Algo/Sort.h"

// ---------------- difficulty block (medium-low) ----------------
namespace OPBotTune
{
	constexpr float ReactMin = 0.25f, ReactMax = 0.50f;   // s before first shot after spotting
	constexpr float BaseAimErr = 3.0f;                    // deg
	constexpr float ErrPerDist = 0.0008f;                 // deg per cm
	constexpr float ErrPerSpeed = 0.004f;                 // deg per cm/s of target speed
	constexpr float ErrDecay = 1.1f;                      // faster = error shrinks quicker on target
	constexpr float MinErr = 0.35f;
	constexpr float AimSpeed = 9.f;                       // RInterpTo speed
	constexpr float LookSpeed = 5.f;
	constexpr float HeadChance = 0.2f;
	constexpr float PerceiveInterval = 0.1f;
	constexpr float ViewHalfAngleCos = 0.57357f;          // cos(55 deg) -> 110 deg cone
	constexpr float NearSenseDist = 300.f;
	constexpr float ThrowChance = 0.6f;
}

AOPBotController::AOPBotController()
{
	bWantsPlayerState = true;
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(false);
	Rnd.GenerateNewSeed();
}

void AOPBotController::UpdateControlRotation(float, bool) {} // we set rotation ourselves

void AOPBotController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	ResetRound();
	LastHealth = 100;
	Rnd.GenerateNewSeed();
	NextPerceiveAt = GetWorld() ? GetWorld()->GetTimeSeconds() + Rnd.FRandRange(0.f, 0.1f) : 0;
	if (InPawn) SetControlRotation(InPawn->GetActorRotation());
}

void AOPBotController::OnUnPossess()
{
	Super::OnUnPossess();
	Target = nullptr; bTargetVisible = false; Path.Reset(); Allies.Reset(); Enemies.Reset();
}

void AOPBotController::ResetRound()
{
	bBought = false; BuyAt = 0; GoalRound = -999; bHolding = false; bUsingSet = false; GoalKind = 0; bArrived = false;
	Path.Reset(); PathIdx = 0; StuckTimer = 0; StuckStage = 0;
	Target = nullptr; bTargetVisible = false; LastSeenTime = -100; AlertUntil = 0; OnTargetTime = 0;
	BurstLeft = 0; PauseUntil = 0; bTriggerDown = false; bShootingNow = false; NextShotAt = 0;
	ThrowState = 0; bThrewSmoke = bThrewFlash = false; bWillThrow = Rnd.FRand() < OPBotTune::ThrowChance;
	SharedTime = -100; NextGoalAt = 0; RepickAt = 0;
}

FVector AOPBotController::RandomNear(const FVector& C, float RMin, float RMax)
{
	AOPMap* M = AOPMap::Get(GetWorld());
	for (int32 i = 0; i < 8; i++)
	{
		const float A = Rnd.FRandRange(0.f, 2.f * PI), R = Rnd.FRandRange(RMin, RMax);
		const FVector P(C.X + FMath::Cos(A) * R, C.Y + FMath::Sin(A) * R, 0.f);
		if (!M || M->IsWalkable(P)) return P;
	}
	return FVector(C.X, C.Y, 0.f);
}

int32 AOPBotController::TeamIndex(AOPPlayerState* PS, int32& TeamNum) const
{
	TArray<int32> Ids;
	AOPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOPGameState>() : nullptr;
	if (!GS || !PS) { TeamNum = 1; return 0; }
	for (APlayerState* P : GS->PlayerArray)
		if (AOPPlayerState* O = Cast<AOPPlayerState>(P))
			if (O->Team == PS->Team) Ids.Add(O->GetPlayerId());
	Ids.Sort();
	TeamNum = FMath::Max(1, Ids.Num());
	return FMath::Max(0, Ids.Find(PS->GetPlayerId()));
}

void AOPBotController::UpdateLook(AOPCharacter* Me, float Dt, const FRotator& Desired, float Speed)
{
	FRotator Cur = GetControlRotation();
	FRotator D = Desired; D.Pitch = FMath::Clamp(D.Pitch, -85.f, 85.f); D.Roll = 0;
	FRotator N = FMath::RInterpTo(Cur, D, Dt, Speed);
	N.Pitch = FMath::Clamp(N.Pitch, -85.f, 85.f); N.Roll = 0;
	SetControlRotation(N);
	if (Me) Me->FaceRotation(N, Dt);
}

// ---------------- buying ----------------
void AOPBotController::DoBuy(AOPCharacter* Me, AOPPlayerState* PS, AOPGameState* GS, double Now)
{
	if (bBought) return;
	if (BuyAt <= 0) BuyAt = Now + Rnd.FRandRange(1.f, 4.f);
	if (Now < BuyAt) return;
	bBought = true;
	AOPGameMode* GM = GetWorld()->GetAuthGameMode<AOPGameMode>();
	UOPWeaponComponent* W = Me->Weapon;
	if (!GM || !W) return;
	auto Buy = [&](EOPItem I) { return GM->TryBuy(this, I); };
	int32 M = PS->Money;
	if (W->Primary == EOPWeaponId::None)
	{
		if (M >= 4500 && Rnd.FRand() < 0.25f) Buy(EOPItem::Sniper);
		else if (M >= 2700) Buy(Rnd.FRand() < 0.5f ? EOPItem::QuietRifle : EOPItem::HeavyRifle);
		else if (M >= 1600) Buy(EOPItem::SMG);
		else if (M >= 600 && Rnd.FRand() < 0.4f) Buy(EOPItem::HeavyPistol);
	}
	if (PS->Money >= OPItemPrice(EOPItem::Smoke) && W->Smokes == 0 && Rnd.FRand() < 0.8f) Buy(EOPItem::Smoke);
	for (int32 i = 0; i < 2; i++)
		if (PS->Money >= OPItemPrice(EOPItem::Flash) && W->Flashes < 2 && Rnd.FRand() < 0.7f) Buy(EOPItem::Flash);
	if (PS->Team == EOPTeam::Attack && W->Charges == 0 && PS->Money >= OPItemPrice(EOPItem::Charge) && Rnd.FRand() < 0.3f) Buy(EOPItem::Charge);
	W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
}

// ---------------- perception ----------------
void AOPBotController::Perceive(AOPCharacter* Me, AOPGameState* GS, double Now)
{
	Allies.Reset(); Enemies.Reset();
	const EOPTeam MyTeam = Me->GetTeam();
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPCharacter* C = P ? Cast<AOPCharacter>(P->GetPawn()) : nullptr;
		if (!C || C == Me || !C->IsAlive()) continue;
		const EOPTeam T = C->GetTeam();
		if (T == MyTeam) Allies.Add(C); else if (T != EOPTeam::None) Enemies.Add(C);
	}
	// health drop -> alert towards nearest enemy, roughly
	if (Me->Health < LastHealth)
	{
		AlertUntil = Now + 2.0;
		float Best = FLT_MAX; AOPCharacter* BE = nullptr;
		for (auto& E : Enemies) if (E.IsValid()) { const float D = FVector::DistSquared(E->GetActorLocation(), Me->GetActorLocation()); if (D < Best) { Best = D; BE = E.Get(); } }
		if (BE) AlertPos = BE->GetActorLocation() + FVector(Rnd.FRandRange(-300, 300), Rnd.FRandRange(-300, 300), 0);
	}
	LastHealth = Me->Health;

	const bool bBlind = Me->IsBlind();
	const FVector Eye = Me->GetEye();
	const FVector Fwd = GetControlRotation().Vector();
	AOPCharacter* Best = nullptr; float BestD = FLT_MAX; bool BestHead = false;
	if (!bBlind)
	{
		for (auto& EW : Enemies)
		{
			AOPCharacter* E = EW.Get(); if (!E) continue;
			const FVector EEye = E->GetEye();
			const FVector To = EEye - Eye; const float D = To.Size();
			if (D < 1.f) continue;
			const bool bCone = FVector::DotProduct(To / D, Fwd) > OPBotTune::ViewHalfAngleCos;
			if (!bCone && D > OPBotTune::NearSenseDist && Now > AlertUntil) continue;
			if (D >= BestD) continue;
			bool bHead = AOPSmoke::HasLineOfSight(GetWorld(), Eye, EEye);
			bool bBody = bHead || AOPSmoke::HasLineOfSight(GetWorld(), Eye, E->GetActorLocation());
			if (!bBody) continue;
			Best = E; BestD = D; BestHead = bHead;
		}
	}
	if (Best)
	{
		if (Target.Get() != Best || !bTargetVisible)
		{
			ReactUntil = Now + Rnd.FRandRange(OPBotTune::ReactMin, OPBotTune::ReactMax);
			OnTargetTime = 0; bAimHead = Rnd.FRand() < OPBotTune::HeadChance;
			NextOffsetAt = 0;
		}
		Target = Best; bTargetVisible = true; bHeadVisible = BestHead;
		LastSeenPos = Best->GetActorLocation(); LastSeenTime = Now;
		// loose sharing
		for (auto& AW : Allies)
			if (AOPCharacter* A = AW.Get())
				if (AOPBotController* B = Cast<AOPBotController>(A->GetController())) { B->SharedPos = LastSeenPos; B->SharedTime = Now; }
	}
	else bTargetVisible = false;
}

// ---------------- goals ----------------
void AOPBotController::PickGoal(AOPCharacter* Me, AOPGameState* GS, AOPPlayerState* PS, double Now)
{
	AOPMap* Map = AOPMap::Get(GetWorld());
	AOPGameMode* GM = GetWorld()->GetAuthGameMode<AOPGameMode>();
	if (!Map) return;
	const EOPRoundPhase Ph = GS->Phase;
	const EOPTeam Team = PS->Team;
	AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const bool bPlanted = Bomb && Bomb->bPlanted;
	const bool bDirty = GoalRound != GS->Round || GoalPhase != Ph;
	const FVector MyLoc = Me->GetActorLocation();

	if (bDirty)
	{
		GoalRound = GS->Round; GoalPhase = Ph; bHolding = false; bUsingSet = false; Path.Reset();
		int32 N = 1; const int32 Idx = TeamIndex(PS, N);
		if (Team == EOPTeam::Attack)
		{
			const int32 Main = (int32)(((uint32)GS->Round * 2654435761u) >> 16) & 1;
			const bool bLurk = (N >= 3 && Idx == 1 && !Me->bHasBomb);
			MySite = bLurk ? 1 - Main : Main;
			HoldCenter = Map->GetBombsiteCenter(MySite);
			if (Me->bHasBomb) { GoalKind = 1; GoalPos = HoldCenter + FVector(Rnd.FRandRange(-120, 120), Rnd.FRandRange(-120, 120), 0); GoalPos.Z = 0; }
			else { GoalKind = 0; GoalPos = RandomNear(HoldCenter, 200.f, 700.f); }
		}
		else
		{
			const int32 Slot = Idx % 5;
			GoalKind = 0;
			if (Slot <= 1) { MySite = 0; HoldCenter = Map->GetBombsiteCenter(0); }
			else if (Slot <= 3) { MySite = 1; HoldCenter = Map->GetBombsiteCenter(1); }
			else { MySite = 0; HoldCenter = (Map->GetBombsiteCenter(0) + Map->GetBombsiteCenter(1)) * 0.5f; }
			GoalPos = RandomNear(HoldCenter, 250.f, 800.f);
		}
		if (Ph == EOPRoundPhase::Planted && Bomb && bPlanted)
		{
			HoldCenter = Bomb->GetActorLocation();
			GoalPos = RandomNear(HoldCenter, 450.f, 900.f); GoalKind = 0;
		}
		const FTransform Sp = Map->GetSpawn(Team == EOPTeam::Attack ? EOPTeam::Defend : EOPTeam::Attack, 0);
		HoldLookPos = Sp.GetLocation() + FVector(Rnd.FRandRange(-500, 500), Rnd.FRandRange(-500, 500), 0);
		RepickAt = Now + Rnd.FRandRange(8.f, 15.f);
	}
	else if (Now >= RepickAt && bHolding && GoalKind == 0)
	{
		RepickAt = Now + Rnd.FRandRange(8.f, 15.f);
		if (Rnd.FRand() < 0.5f) { GoalPos = RandomNear(HoldCenter, 200.f, 800.f); bHolding = false; }
	}

	// dynamic overrides
	if (Team == EOPTeam::Attack)
	{
		if (!Me->bHasBomb && Bomb && !bPlanted && (Ph == EOPRoundPhase::Live))
		{
			const FVector BL = Bomb->GetActorLocation();
			const float MyD = FVector::DistSquared2D(MyLoc, BL);
			bool bNearest = true;
			for (auto& AW : Allies) if (AOPCharacter* A = AW.Get()) if (FVector::DistSquared2D(A->GetActorLocation(), BL) < MyD) { bNearest = false; break; }
			if (bNearest) { GoalPos = FVector(BL.X, BL.Y, 0); GoalKind = 0; bHolding = false; }
		}
		else if (Me->bHasBomb && GoalKind != 1 && Ph == EOPRoundPhase::Live)
		{
			GoalKind = 1; HoldCenter = Map->GetBombsiteCenter(MySite);
			GoalPos = FVector(HoldCenter.X + Rnd.FRandRange(-120, 120), HoldCenter.Y + Rnd.FRandRange(-120, 120), 0);
		}
		if (Ph == EOPRoundPhase::Planted) GoalKind = 0;
	}
	else if (Team == EOPTeam::Defend && Ph == EOPRoundPhase::Planted && Bomb && bPlanted)
	{
		const FVector BL = Bomb->GetActorLocation();
		const float MyD = FVector::DistSquared2D(MyLoc, BL);
		bool bNearest = true;
		for (auto& AW : Allies) if (AOPCharacter* A = AW.Get()) if (FVector::DistSquared2D(A->GetActorLocation(), BL) < MyD) { bNearest = false; break; }
		if (bNearest) { GoalKind = 2; GoalPos = FVector(BL.X, BL.Y, 0); }
		else if (GoalKind == 2) { GoalKind = 0; GoalPos = RandomNear(BL, 450.f, 900.f); bHolding = false; }
	}
	// rush when time is short and nothing is planted (attackers)
	if (Team == EOPTeam::Attack && Ph == EOPRoundPhase::Live && GS->GetTimeLeft() < 25.f && GoalKind == 0 && !Bomb)
		if (FVector::DistSquared2D(GoalPos, HoldCenter) > 1.f && false) {}
}

// ---------------- movement ----------------
bool AOPBotController::WalkTo(AOPCharacter* Me, const FVector& Dest, float Dt, double Now, float ArriveR)
{
	const FVector Loc = Me->GetActorLocation();
	const FVector F(Loc.X, Loc.Y, 0.f), D2(Dest.X, Dest.Y, 0.f);
	if (FVector::Dist2D(F, D2) < ArriveR) { Path.Reset(); StuckTimer = 0; return true; }
	if (Now - StuckLastCall > 0.25) { StuckTimer = 0; StuckRef = Loc; StuckStage = 0; }
	StuckLastCall = Now;

	const bool bNeed = Path.Num() == 0 || FVector::DistSquared2D(PathDest, D2) > 150.f * 150.f || Now >= RepathAt;
	if (bNeed)
	{
		Path.Reset();
		AOPMap* M = AOPMap::Get(GetWorld());
		if (!M || !M->FindPath(F, D2, Path) || Path.Num() == 0) { Path.Reset(); Path.Add(D2); }
		PathIdx = 0; PathDest = D2; RepathAt = Now + Rnd.FRandRange(1.f, 2.f);
	}
	while (PathIdx < Path.Num() - 1 && FVector::DistSquared2D(F, Path[PathIdx]) < 70.f * 70.f) PathIdx++;
	PathIdx = FMath::Clamp(PathIdx, 0, Path.Num() - 1);
	FVector Dir = (Path[PathIdx] - F).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = (D2 - F).GetSafeNormal2D();
	// separation
	FVector Sep = FVector::ZeroVector;
	for (auto& AW : Allies)
		if (AOPCharacter* A = AW.Get())
		{
			FVector Dv = Loc - A->GetActorLocation(); Dv.Z = 0; const float L = Dv.Size();
			if (L > 1.f && L < 110.f) Sep += (Dv / L) * (1.f - L / 110.f);
		}
	FVector Move = (Dir + Sep * 0.6f).GetSafeNormal2D();
	if (Move.IsNearlyZero()) Move = Dir;
	MoveDir = Dir;
	Me->AddMovementInput(Move, 1.f);

	// stuck handling
	StuckTimer += Dt;
	if (FVector::DistSquared2D(Loc, StuckRef) > 30.f * 30.f) { StuckRef = Loc; StuckTimer = 0; StuckStage = 0; }
	else if (StuckTimer > 0.7f)
	{
		StuckTimer = 0;
		if (StuckStage == 0) { Me->Jump(); StuckStage = 1; }
		else
		{
			StuckStage = 0;
			const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector) * (Rnd.FRand() < 0.5f ? -120.f : 120.f);
			FVector Mid = F + Side;
			TArray<FVector> P2; AOPMap* M = AOPMap::Get(GetWorld());
			Path.Reset(); Path.Add(Mid);
			if (M && M->IsWalkable(Mid) && M->FindPath(Mid, D2, P2)) Path.Append(P2); else { Path.Reset(); if (M) M->FindPath(F, D2, Path); if (Path.Num() == 0) Path.Add(D2); }
			PathIdx = 0; PathDest = D2; RepathAt = Now + 1.5;
		}
	}
	return false;
}

// ---------------- weapon upkeep ----------------
void AOPBotController::Maintain(AOPCharacter* Me, double Now)
{
	if (Now < NextMaintAt) return;
	NextMaintAt = Now + 0.3;
	UOPWeaponComponent* W = Me->Weapon;
	if (!W || ThrowState != 0 || bTriggerDown) return;
	const EOPSlot Want = W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol;
	if (W->GetSlot() != Want && W->GetCurrent() != EOPWeaponId::None && W->GetSlot() != Want) { /* pistol switch in fight is handled elsewhere */ }
	const bool bFightRecent = (Now - LastSeenTime) < 2.0;
	if (!bFightRecent && W->GetSlot() != Want) W->SelectSlot(Want);
	if (!bFightRecent && !W->IsReloading() && W->GetCurrent() != EOPWeaponId::None)
	{
		const FOPWeaponStats& S = OPWeapon(W->GetCurrent());
		if (S.Mag > 0 && W->GetAmmo() < S.Mag * 0.4f && W->GetReserve() > 0) W->Reload();
	}
	if (W->IsScoped() && !bTargetVisible) W->SetScope(false);
}

// ---------------- combat ----------------
void AOPBotController::Fight(AOPCharacter* Me, float Dt, double Now)
{
	AOPCharacter* Tgt = Target.Get();
	UOPWeaponComponent* W = Me->Weapon;
	if (!W) return;
	const bool bVis = bTargetVisible && Tgt;
	const float HH = (Tgt && Tgt->GetCapsuleComponent()) ? Tgt->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	FVector Pt = LastSeenPos;
	if (Tgt) Pt = Tgt->GetActorLocation();
	const bool bHead = bAimHead && bHeadVisible;
	Pt.Z += bHead ? (HH - 13.f) : 15.f;
	const FVector Eye = Me->GetEye();
	const FVector ToT = Pt - Eye; const float Dist = FMath::Max(ToT.Size(), 1.f);

	// aim error
	if (Now >= NextOffsetAt)
	{
		const float Spd = Tgt ? Tgt->GetVelocity().Size2D() : 0.f;
		float Err = OPBotTune::BaseAimErr + Dist * OPBotTune::ErrPerDist + Spd * OPBotTune::ErrPerSpeed;
		Err = FMath::Max(OPBotTune::MinErr, Err / (1.f + OnTargetTime * OPBotTune::ErrDecay));
		AimOffset = FVector2D(Rnd.FRandRange(-Err, Err), Rnd.FRandRange(-Err, Err));
		NextOffsetAt = Now + 0.25;
	}
	FRotator Des = ToT.Rotation(); Des.Yaw += AimOffset.X; Des.Pitch += AimOffset.Y;
	UpdateLook(Me, Dt, Des, OPBotTune::AimSpeed);

	const FVector Fwd = GetControlRotation().Vector();
	const float ErrDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Fwd, ToT / Dist), -1.f, 1.f)));
	const float Tol = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(30.f / Dist)), 1.2f, 8.f);
	if (bVis && ErrDeg < Tol * 2.f) OnTargetTime += Dt; else OnTargetTime = FMath::Max(0.f, OnTargetTime - Dt * 2.f);

	EOPWeaponId Cur = W->GetCurrent();
	if (Cur == EOPWeaponId::None) { W->SetTrigger(false); bTriggerDown = false; W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol); return; }
	const FOPWeaponStats& S = OPWeapon(Cur);
	const int32 Ammo = W->GetAmmo();

	// out of ammo in a fight -> pistol, else reload
	if (Ammo <= 0 && !W->IsReloading())
	{
		if (bTriggerDown) { W->SetTrigger(false); bTriggerDown = false; }
		if (W->GetSlot() == EOPSlot::Primary) W->SelectSlot(EOPSlot::Pistol); else W->Reload();
		LastAmmo = Ammo; return;
	}

	bool bCanFire = bVis && Now >= ReactUntil && ErrDeg < Tol && !W->IsReloading() && Ammo > 0 && !Me->IsBlind();
	if (S.bScope)
	{
		if (bVis && !W->IsScoped()) W->SetScope(true);
		bCanFire = bCanFire && W->IsScoped() && OnTargetTime > 0.25f;
	}

	if (S.bAuto)
	{
		if (bTriggerDown)
		{
			const int32 Shots = FMath::Max(0, LastAmmo - Ammo);
			BurstLeft -= Shots;
			if (BurstLeft <= 0 || !bVis || ErrDeg > Tol * 3.f)
			{
				W->SetTrigger(false); bTriggerDown = false;
				PauseUntil = Now + Rnd.FRandRange(0.2f, 0.4f) + (Dist > 1500.f ? 0.1f : 0.f);
				if (Rnd.FRand() < 0.4f) { StrafeDir = Rnd.FRand() < 0.5f ? -1.f : 1.f; StrafeUntil = PauseUntil; }
			}
		}
		else if (bCanFire && Now >= PauseUntil)
		{
			BurstLeft = Dist < 500.f ? Rnd.RandRange(4, 6) : (Dist < 1500.f ? Rnd.RandRange(3, 5) : Rnd.RandRange(2, 3));
			W->SetTrigger(true); bTriggerDown = true;
		}
	}
	else
	{
		if (bTriggerDown) { W->SetTrigger(false); bTriggerDown = false; }
		else if (bCanFire && Now >= NextShotAt && Now >= PauseUntil)
		{
			W->SetTrigger(true); bTriggerDown = true;
			const float Interval = S.RPM > 0.f ? 60.f / S.RPM : 0.3f;
			NextShotAt = Now + Interval * 1.1f + Rnd.FRandRange(0.05f, 0.25f) + (S.bScope ? 0.4f : 0.f);
			if (Rnd.FRand() < 0.3f) { StrafeDir = Rnd.FRand() < 0.5f ? -1.f : 1.f; StrafeUntil = Now + 0.3; }
		}
	}
	LastAmmo = Ammo;
	bShootingNow = bTriggerDown;

	// movement while fighting: counter-strafe when shooting, strafe between bursts
	const FVector Vel = Me->GetVelocity(); const float V2 = Vel.Size2D();
	if (bTriggerDown || (bCanFire && V2 > 60.f))
	{
		if (V2 > 100.f) Me->AddMovementInput(-Vel.GetSafeNormal2D(), 1.f);
	}
	else if (Now < StrafeUntil && !S.bScope)
	{
		const FVector Right = FRotationMatrix(FRotator(0, GetControlRotation().Yaw, 0)).GetScaledAxis(EAxis::Y);
		Me->AddMovementInput(Right * StrafeDir, 1.f);
	}
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(Dist < 1500.f && !bTriggerDown);
}

// ---------------- main tick ----------------
void AOPBotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	if (!World || DeltaSeconds <= 0.f) return;
	AOPCharacter* Me = Cast<AOPCharacter>(GetPawn());
	AOPGameState* GS = World->GetGameState<AOPGameState>();
	AOPPlayerState* PS = GetPlayerState<AOPPlayerState>();
	if (!Me || !GS || !PS || Me->IsActorBeingDestroyed()) return;
	if (!Me->IsAlive()) { if (Me->Weapon && bTriggerDown) { Me->Weapon->SetTrigger(false); bTriggerDown = false; } return; }
	const double Now = World->GetTimeSeconds();
	const EOPRoundPhase Ph = GS->Phase;

	if (Ph != LastPhase)
	{
		if (Ph == EOPRoundPhase::Buy) ResetRound();
		if (Ph == EOPRoundPhase::Live || Ph == EOPRoundPhase::Planted) { LastHealth = Me->Health; }
		LastPhase = Ph;
	}
	if (Ph == EOPRoundPhase::Warmup) { if (Me->Weapon && Me->Weapon->GetCurrent() == EOPWeaponId::None) Me->Weapon->SelectSlot(EOPSlot::Pistol); }
	if (Ph == EOPRoundPhase::Buy) { DoBuy(Me, PS, GS, Now); Maintain(Me, Now); return; }
	if (Ph == EOPRoundPhase::RoundEnd || Ph == EOPRoundPhase::MatchEnd)
	{
		if (bTriggerDown && Me->Weapon) { Me->Weapon->SetTrigger(false); bTriggerDown = false; }
		if (bUsingSet) { Me->SetUsing(false); bUsingSet = false; }
		return;
	}

	// perception (staggered)
	if (Now >= NextPerceiveAt)
	{
		NextPerceiveAt = Now + OPBotTune::PerceiveInterval + Rnd.FRandRange(-0.01f, 0.02f);
		Perceive(Me, GS, Now);
	}
	if (Now >= NextGoalAt || GoalRound != GS->Round || GoalPhase != Ph)
	{
		NextGoalAt = Now + 0.25;
		PickGoal(Me, GS, PS, Now);
	}
	Maintain(Me, Now);

	const bool bFight = Target.IsValid() && Target->IsAlive() && (bTargetVisible || (Now - LastSeenTime) < 0.35) && !Me->IsBlind();
	AOPGameMode* GM = World->GetAuthGameMode<AOPGameMode>();
	AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const bool bBombPlanted = Bomb && Bomb->bPlanted;

	// ---- utility throw sequence ----
	UOPWeaponComponent* W = Me->Weapon;
	if (ThrowState != 0 && W)
	{
		if (bFight || !Me->IsAlive()) { if (ThrowState == 2) W->SetTrigger(false); ThrowState = 0; W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol); }
		else
		{
			FRotator R = FRotator(ThrowItem == EOPItem::Smoke ? 22.f : 12.f, ThrowDir.Rotation().Yaw, 0);
			UpdateLook(Me, DeltaSeconds, R, 12.f);
			if (ThrowState == 1 && Now >= ThrowAt) { W->SetTrigger(true); ThrowState = 2; ThrowAt = Now + 0.12; }
			else if (ThrowState == 2 && Now >= ThrowAt)
			{
				W->SetTrigger(false); ThrowState = 0;
				W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
			}
			return;
		}
	}

	if (bFight)
	{
		if (bUsingSet)
		{
			const bool bKeepDefuse = GoalKind == 2 && bBombPlanted && Bomb && (Bomb->ExplodeAt - Now) < 12.0;
			if (!bKeepDefuse) { Me->SetUsing(false); bUsingSet = false; }
		}
		Fight(Me, DeltaSeconds, Now);
		return;
	}
	// left a fight
	if (bTriggerDown && W) { W->SetTrigger(false); bTriggerDown = false; }
	if (W && W->IsScoped() && !bTargetVisible) W->SetScope(false);
	if (Target.IsValid() && !Target->IsAlive()) Target = nullptr;

	// ---- utility start (attackers approaching site) ----
	if (W && bWillThrow && PS->Team == EOPTeam::Attack && Ph == EOPRoundPhase::Live && ThrowState == 0 && !Me->bHasBomb)
	{
		AOPMap* Map = AOPMap::Get(World);
		if (Map && ((W->Smokes > 0 && !bThrewSmoke) || (W->Flashes > 0 && !bThrewFlash)))
		{
			const FVector C = Map->GetBombsiteCenter(MySite);
			const float D = FVector::Dist2D(C, Me->GetActorLocation());
			if (D < 1500.f && D > 900.f && AOPSmoke::HasLineOfSight(World, Me->GetEye(), C + FVector(0, 0, 350)))
			{
				if (W->Smokes > 0 && !bThrewSmoke) { ThrowItem = EOPItem::Smoke; bThrewSmoke = true; W->SelectSlot(EOPSlot::Smoke); }
				else { ThrowItem = EOPItem::Flash; bThrewFlash = true; W->SelectSlot(EOPSlot::Flash); }
				ThrowDir = C - Me->GetEye(); ThrowAt = Now + 0.5; ThrowState = 1;
				return;
			}
		}
	}

	// ---- movement toward the goal ----
	const bool bRecentSight = (Now - LastSeenTime) < 1.2;
	FRotator LookRot = GetControlRotation();
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(bRecentSight || (bHolding));
	if (bRecentSight)
	{
		LookRot = (LastSeenPos - Me->GetEye()).Rotation(); LookRot.Pitch = 0;   // hold angle where we saw him
		const FVector V = Me->GetVelocity(); if (V.Size2D() > 100.f) Me->AddMovementInput(-V.GetSafeNormal2D(), 1.f);
	}
	else
	{
		const FVector Dest = GoalPos;
		float R = 90.f; if (GoalKind != 0) R = 100.f;
		const bool bArr = WalkTo(Me, Dest, DeltaSeconds, Now, R);
		bArrived = bArr; bHolding = bArr;
		if (bArr)
		{
			FVector LookAt = HoldLookPos;
			if (Now - SharedTime < 3.0) LookAt = SharedPos;
			LookRot = (LookAt - Me->GetEye()).Rotation(); LookRot.Pitch = 0;
		}
		else if (Now < AlertUntil) { LookRot = (AlertPos - Me->GetEye()).Rotation(); LookRot.Pitch = 0; }
		else { LookRot = MoveDir.Rotation(); LookRot.Pitch = 0; }
		// use bomb actions
		bool bWantUse = false;
		if (bArr && GoalKind == 1 && Me->bHasBomb && Ph == EOPRoundPhase::Live) bWantUse = true;
		if (bArr && GoalKind == 2 && bBombPlanted && Bomb) bWantUse = true; // no visible enemy here (we are not in a fight)
		if (bWantUse != bUsingSet) { Me->SetUsing(bWantUse); bUsingSet = bWantUse; }
		if (!bArr && bUsingSet) { Me->SetUsing(false); bUsingSet = false; }
	}
	if (Ph == EOPRoundPhase::Planted && GoalKind == 1 && bUsingSet) { Me->SetUsing(false); bUsingSet = false; }
	UpdateLook(Me, DeltaSeconds, LookRot, OPBotTune::LookSpeed);
}
