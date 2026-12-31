#include "OPBotController.h"
#include "OPPath.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPMovementComponent.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "OPDeathmatch.h"
#include "OPMap.h"
#include "OPBomb.h"
#include "OPBreakable.h"
#include "OPGrenade.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Components/CapsuleComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"

int32 AOPBotController::DefaultLevel = 1;
bool AOPBotController::bStatsMode = false;
TWeakObjectPtr<const AController> AOPBotController::Idle;
static int32 GSideLevel[2] = { -1, -1 }; // dev: -OPBotLevelAtk= / -OPBotLevelDef=, a level per side (difficulty measurements)
static TArray<TWeakObjectPtr<AOPBotController>> GBots;

namespace
{
	struct FTimer { double T0; FTimer() : T0(FPlatformTime::Seconds()) {} ~FTimer() { if (FOPBotStats::bOn) FOPBotStats::AddBotMs((FPlatformTime::Seconds() - T0) * 1000.0); } };
	float MaxHear(EOPWeaponId Id) { return Id == EOPWeaponId::QuietRifle ? 2500.f : 7000.f; }
	static int32 GStuckLogged = 0, GUnreachableLogged = 0, GThrowLogged = 0;
	constexpr float CornerReach = 36.f;   // cm from a blocked cell at which the capsule (radius 34) starts to catch
	constexpr float StuckMove = 90.f;    // cm from the reference point that count as progress (walking does it in 0.35 s)
	constexpr float LookNear = 500.f;    // a Hold angle is only watched this close to the spot
}

void AOPBotController::InitFlags(const FString& Options)
{
	int32 L = 1;
	if (UGameplayStatics::HasOption(Options, TEXT("BotLevel"))) L = UGameplayStatics::GetIntOption(Options, TEXT("BotLevel"), 1);
	FParse::Value(FCommandLine::Get(), TEXT("OPBotLevel="), L);
	DefaultLevel = FMath::Clamp(L, 0, 2);
	GSideLevel[0] = GSideLevel[1] = -1;
	FParse::Value(FCommandLine::Get(), TEXT("OPBotLevelAtk="), GSideLevel[0]);
	FParse::Value(FCommandLine::Get(), TEXT("OPBotLevelDef="), GSideLevel[1]);
	int32 Rounds = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("OPBotStats="), Rounds) && Rounds > 0) { FOPBotStats::bOn = true; FOPBotStats::TargetRounds = Rounds; bStatsMode = true; }
	GStuckLogged = GUnreachableLogged = GThrowLogged = 0;
	FOPTeamBrain::ResetAll();
}

void AOPBotController::DumpState(double Now)
{
	FOPNav& Nav = FOPNav::Get();
	for (const TWeakObjectPtr<AOPBotController>& W : GBots)
	{
		AOPBotController* B = W.Get(); AOPCharacter* C = B ? Cast<AOPCharacter>(B->GetPawn()) : nullptr; if (!C) continue;
		const FVector P = C->GetActorLocation();
		UE_LOG(LogTemp, Display, TEXT("OPBOT dump t=%.0f %s team=%d hp=%d cell=%d,%d order=%d tag=%d dist=%.0f arrived=%d fight=%d vel=%.0f path=%d weapon=%d"), Now, *B->GetName(), (int32)C->GetTeam(), C->Health, Nav.CellOf(P) % Nav.W, Nav.CellOf(P) / Nav.W,
			(int32)B->Order.Kind, B->Order.Tag, FVector::Dist2D(P, B->Order.Pos), B->bArrived ? 1 : 0, B->bFightNow ? 1 : 0, C->GetVelocity().Size2D(), B->Path.Num(), C->Weapon ? (int32)C->Weapon->GetCurrent() : -1);
	}
}

AOPBotController::AOPBotController()
{
	bWantsPlayerState = true;
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(false);
	Rnd.GenerateNewSeed();
	Level = DefaultLevel;
}

void AOPBotController::BeginPlay() { Super::BeginPlay(); Level = DefaultLevel; GBots.AddUnique(this); }
void AOPBotController::EndPlay(const EEndPlayReason::Type Reason) { GBots.Remove(this); Super::EndPlay(Reason); }
void AOPBotController::UpdateControlRotation(float, bool) {}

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
	if (Ticket) { FOPNav::Get().Cancel(Ticket); Ticket = 0; }
}

void AOPBotController::ResetRound()
{
	bBought = false; BuyAt = 0; bHaveOrder = false; Order = FOPOrder(); NextThinkAt = 0; bArrived = false;
	if (Ticket) { FOPNav::Get().Cancel(Ticket); Ticket = 0; }
	Path.Reset(); PathIdx = 0; bPathFail = false; StuckSecs = 0; StuckStage = 0; StuckSince = 0; bStuckLogged = false; bRecover = false;
	StuckCycles = 0; GiveUps = 0; DetourUntil = 0; Detour.Reset(); ChargeUntil = 0; ChargesAtBreach = 0; Retreat.Reset(); CentreUntil = 0;
	NextThrowTry = 0; AvoidUntil = 0; LastWantMove = 0;
	Target = nullptr; bTargetVisible = false; bFightNow = false; LastSeenTime = -100; AlertUntil = 0; OnTargetTime = 0; LastEnemySeen = -100;
	BurstLeft = 0; PauseUntil = 0; bTriggerDown = false; NextShotAt = 0;
	ThrowState = 0; SharedTime = -100; HeardTime = -100; bBreachShooting = false; BreachStart = 0;
	GiveUntil = 0; NextGiveAt = 0; NextLineAt = 0;
	DmGoal.Reset(); StandWhy = EOPStand::MAX; bStandLogged = false; AirSince = 1e18;
}

void AOPBotController::TurnTo(AOPCharacter* Me, float Dt, const FRotator& Desired, float DegPerSec)
{
	FRotator Cur = GetControlRotation();
	const float Dy = FMath::FindDeltaAngleDegrees(Cur.Yaw, Desired.Yaw), Dp = FMath::FindDeltaAngleDegrees(Cur.Pitch, FMath::Clamp(Desired.Pitch, -85.f, 85.f));
	const float Dist = FMath::Sqrt(Dy * Dy + Dp * Dp);
	// full speed far away; close to the target the turn slows in proportion to what is left (floor of 10 deg/s so that it arrives)
	const float Ease = Dist * (1.f - FMath::Exp(-OPLevel(Level).AimEase * Dt));
	const float Step = FMath::Min3(Dist, DegPerSec * Dt, FMath::Max(Ease, 10.f * Dt));
	const float K = Dist > 0.001f ? Step / Dist : 0.f;
	FRotator N(Cur.Pitch + Dp * K, Cur.Yaw + Dy * K, 0.f);
	N.Pitch = FMath::Clamp(N.Pitch, -85.f, 85.f); N.Normalize();
	SetControlRotation(N);
	if (Me) Me->FaceRotation(N, Dt);
}

// ---------------------------------------------------------------- buying

void AOPBotController::DoBuy(AOPCharacter* Me, AOPPlayerState* PS, AOPGameState* GS, double Now)
{
	if (bBought) return;
	if (BuyAt <= 0) BuyAt = Now + Rnd.FRandRange(1.5f, 5.f);
	if (Now < BuyAt) return;
	bBought = true;
	AOPGameMode* GM = GetWorld()->GetAuthGameMode<AOPGameMode>();
	UOPWeaponComponent* W = Me->Weapon;
	if (!GM || !W) return;
	FOPTeamBrain& B = FOPTeamBrain::Get(PS->Team);
	const bool bAtk = PS->Team == EOPTeam::Attack;
	auto Buy = [&](EOPItem I) { return GM->TryBuy(this, I); };
	auto Money = [&]() { return PS->Money; };
	const FOPLevel& L = OPLevel(Level);
	switch (B.BuyType)
	{
	case EOPBuy::Pistol:
		if (Rnd.FRand() < 0.55f && Money() >= 600) Buy(EOPItem::HeavyPistol);
		if (Money() >= 200 && Rnd.FRand() < 0.8f) Buy(EOPItem::Flash);
		if (bAtk && Money() >= 300 && B.SmokesBought < 2 && Rnd.FRand() < 0.5f) { if (Buy(EOPItem::Smoke)) B.SmokesBought++; }
		break;
	case EOPBuy::Eco:
		if (W->Primary == EOPWeaponId::None && Money() >= 1000 && Rnd.FRand() < 0.4f) Buy(EOPItem::Flash);
		break;
	case EOPBuy::Half:
		if (W->Primary == EOPWeaponId::None) { if (Money() >= 1400) Buy(EOPItem::SMG); else if (Money() >= 600) Buy(EOPItem::HeavyPistol); }
		if (Money() >= 200) Buy(EOPItem::Flash);
		if (Money() >= 300 && B.SmokesBought < 2 && Rnd.FRand() < L.UtilChance) { if (Buy(EOPItem::Smoke)) B.SmokesBought++; }
		break;
	case EOPBuy::Full:
		if (W->Primary == EOPWeaponId::None)
		{
			if (Money() >= 4500 && B.SniperTaken == 0 && Rnd.FRand() < 0.4f) { if (Buy(EOPItem::Sniper)) B.SniperTaken++; }
			else if (Money() >= 2700) Buy(Rnd.FRand() < 0.5f ? EOPItem::QuietRifle : EOPItem::HeavyRifle);
			else if (Money() >= 1400) Buy(EOPItem::SMG);
		}
		if (Money() >= 300 && B.SmokesBought < (bAtk ? 3 : 2) && W->Smokes == 0 && Rnd.FRand() < 0.85f) { if (Buy(EOPItem::Smoke)) B.SmokesBought++; }
		for (int32 i = 0; i < 2; ++i) if (Money() >= 200 && W->Flashes < 2 && Rnd.FRand() < 0.8f) Buy(EOPItem::Flash);
		if (bAtk && B.ChargesBought == 0 && W->Charges == 0 && Money() >= 600 && Rnd.FRand() < 0.35f) { if (Buy(EOPItem::Charge)) B.ChargesBought++; }
		break;
	}
	W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
}

// ---------------------------------------------------------------- senses

void AOPBotController::NotifyShot(AOPCharacter* Shooter, EOPWeaponId Id, const FVector& Pos)
{
	if (!Shooter) return;
	const bool bDm = OPIsDeathmatch(Shooter->GetWorld());
	const double Now = Shooter->GetWorld()->GetTimeSeconds();
	const float Max = MaxHear(Id);
	for (int32 i = GBots.Num() - 1; i >= 0; --i)
	{
		AOPBotController* B = GBots[i].Get(); if (!B) { GBots.RemoveAtSwap(i); continue; }
		AOPCharacter* Me = Cast<AOPCharacter>(B->GetPawn());
		if (!Me || !Me->IsAlive() || Me == Shooter || OPSameSide(Me->GetPlayerState(), Shooter->GetPlayerState())) continue;
		const float D = FVector::Dist(Me->GetActorLocation(), Pos);
		if (D > Max || Me->IsBlind()) continue;
		const FOPLevel& L = OPLevel(B->Level);
		if (B->Rnd.FRand() > L.HearChance * (1.f - 0.5f * D / Max) + 0.2f) continue;
		const float Err = 120.f + D * 0.12f;
		const FVector Est = Pos + FVector(B->Rnd.FRandRange(-Err, Err), B->Rnd.FRandRange(-Err, Err), 0);
		B->Heard = Est; B->HeardTime = Now;
		if (!bDm) FOPTeamBrain::Get(Me->GetTeam()).AddIntel(Est, Now, L.CallDelay, true, Shooter->GetUniqueID());
	}
}

void AOPBotController::Listen(AOPCharacter* Me, double Now)
{
	const FOPLevel& L = OPLevel(Level);
	if (Me->IsBlind()) return;
	for (auto& EW : Enemies)
	{
		AOPCharacter* E = EW.Get(); if (!E) continue;
		const FVector V = E->GetVelocity();
		UCharacterMovementComponent* M = E->GetCharacterMovement();
		if (!M || !M->IsMovingOnGround() || V.Size2D() < 400.f || E->bIsCrouched) continue; // walking and crouching are silent
		const float D = FVector::Dist(E->GetActorLocation(), Me->GetActorLocation());
		if (D > 1400.f) continue;
		float P = L.HearChance * (1.f - D / 1400.f) * 0.9f + 0.1f;
		if (!AOPSmoke::HasLineOfSight(GetWorld(), Me->GetEye(), E->GetEye(), true)) P *= 0.6f;
		if (Rnd.FRand() > P) continue;
		const float Err = 100.f + D * 0.2f;
		const FVector Est = E->GetActorLocation() + FVector(Rnd.FRandRange(-Err, Err), Rnd.FRandRange(-Err, Err), 0);
		Heard = Est; HeardTime = Now;
		if (!OPIsDeathmatch(GetWorld())) FOPTeamBrain::Get(Me->GetTeam()).AddIntel(Est, Now, L.CallDelay, true, E->GetUniqueID());
	}
}

void AOPBotController::Perceive(AOPCharacter* Me, AOPGameState* GS, double Now)
{
	Allies.Reset(); Enemies.Reset();
	const EOPTeam MyTeam = Me->GetTeam();
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPCharacter* C = P ? Cast<AOPCharacter>(P->GetPawn()) : nullptr;
		if (!C || C == Me || !C->IsAlive()) continue;
		if (OPSameSide(PlayerState, P)) Allies.Add(C); else if (OPIsEnemy(PlayerState, P)) Enemies.Add(C);
	}
	const FOPLevel& L = OPLevel(Level);
	if (Me->Health < LastHealth)
	{
		AlertUntil = Now + 2.0;
		float Best = FLT_MAX; AOPCharacter* BE = nullptr;
		// the hit came from somebody who can see us: the nearest of those (else the nearest at all, e.g. through a wall)
		for (auto& E : Enemies) if (E.IsValid()) { float D = FVector::Dist(E->GetActorLocation(), Me->GetActorLocation()); if (!AOPSmoke::HasLineOfSight(GetWorld(), E->GetEye(), Me->GetActorLocation(), true)) D += 100000.f; if (D < Best) { Best = D; BE = E.Get(); } }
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
			AOPCharacter* E = EW.Get(); if (!E || E->bProtected) continue;
			const FVector EEye = E->GetEye();
			const FVector To = EEye - Eye; const float D = To.Size();
			if (D < 1.f || D > 9500.f) continue;
			if (FVector::DotProduct(To / D, Fwd) < 0.5f) continue;   // 120 degree view
			if (D >= BestD) continue;
			const bool bHead = AOPSmoke::HasLineOfSight(GetWorld(), Eye, EEye);
			const bool bBody = bHead || AOPSmoke::HasLineOfSight(GetWorld(), Eye, E->GetActorLocation());
			if (!bBody) continue;
			Best = E; BestD = D; BestHead = bHead;
		}
	}
	if (Best)
	{
		if (Target.Get() != Best || !bTargetVisible)
		{
			const float Rt = Rnd.FRandRange(L.ReactMin, L.ReactMax) * (Now - LastSeenTime > 3.0 ? 1.f : 0.7f);
			ReactUntil = Now + Rt;
			OnTargetTime = 0; bAimHead = Rnd.FRand() < L.HeadChance; NextOffsetAt = 0;
			if (FOPBotStats::bOn) { FOPBotStats::SumReact += Rt; FOPBotStats::NReact++; }
		}
		Target = Best; bTargetVisible = true; bHeadVisible = BestHead;
		LastSeenPos = Best->GetActorLocation(); LastSeenTime = Now; LastEnemySeen = Now;
		if (!GS->bDeathmatch) FOPTeamBrain::Get(MyTeam).AddIntel(LastSeenPos, Now, L.CallDelay, false, Best->GetUniqueID(), Best->bHasBomb);
		for (auto& AW : Allies)
			if (AOPCharacter* A = AW.Get())
				if (AOPBotController* B = Cast<AOPBotController>(A->GetController()))
					if (B->SharedTime < Now - 0.2) { B->SharedPos = LastSeenPos; B->SharedTime = Now + L.CallDelay; }
	}
	else bTargetVisible = false;
}

// ---------------------------------------------------------------- throwing

bool AOPBotController::SolveThrow(AOPCharacter* Me, const FVector& Aim, FRotator& OutRot) const
{
	const FVector Eye = Me->GetEye(); const FVector D = Aim - Eye;
	const float Hd = FVector(D.X, D.Y, 0).Size(), Hh = D.Z;
	if (Hd < 150.f) return false;
	const float V = 1400.f, G = 980.f;
	const float Disc = V * V * V * V - G * (G * Hd * Hd + 2.f * Hh * V * V);
	if (Disc < 0.f) return false;
	const float TanT = (V * V - FMath::Sqrt(Disc)) / (G * Hd);
	const float Th = FMath::Atan(TanT);
	// control pitch p such that the spawned velocity direction (dir + 0.18 up) has angle Th
	float Lo = -1.2f, Hi = 1.45f;
	for (int32 i = 0; i < 24; ++i) { const float P = (Lo + Hi) * 0.5f; const float F = FMath::Sin(P) + 0.18f - TanT * FMath::Cos(P); if (F > 0) Hi = P; else Lo = P; }
	const float P = (Lo + Hi) * 0.5f;
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	OutRot = FRotator(FMath::RadiansToDegrees(P), Yaw, 0.f);
	// arc clearance
	const FVector Fl(D.X / Hd, D.Y / Hd, 0.f);
	const float T = Hd / (V * FMath::Cos(Th));
	FVector Prev = Eye; FHitResult H; FCollisionQueryParams Q(NAME_None, false, Me);
	for (float t = 0.06f; t < T * 0.92f; t += 0.06f)
	{
		const FVector Pt = Eye + Fl * (V * FMath::Cos(Th) * t) + FVector(0, 0, V * FMath::Sin(Th) * t - 0.5f * G * t * t);
		if (GetWorld()->LineTraceSingleByChannel(H, Prev, Pt, ECC_Visibility, Q)) return false;
		Prev = Pt;
	}
	return true;
}

// ---------------------------------------------------------------- maintenance

void AOPBotController::Maintain(AOPCharacter* Me, double Now)
{
	if (Now < NextMaintAt) return;
	NextMaintAt = Now + 0.3;
	UOPWeaponComponent* W = Me->Weapon;
	if (!W || ThrowState != 0 || bTriggerDown || bBreachShooting) return;
	const EOPSlot Want = W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol;
	const bool bFightRecent = (Now - LastSeenTime) < 2.0;
	if (!bFightRecent && W->GetSlot() != Want) W->SelectSlot(Want);
	if (!bFightRecent && !W->IsReloading() && W->GetCurrent() != EOPWeaponId::None)
	{
		const FOPWeaponStats& S = OPWeapon(W->GetCurrent());
		if (S.Mag > 0 && W->GetAmmo() < S.Mag * 0.4f && W->GetReserve() > 0) W->Reload();
	}
	if (W->IsScoped() && !bTargetVisible) W->SetScope(false);
}

// ---------------------------------------------------------------- combat

void AOPBotController::Fight(AOPCharacter* Me, float Dt, double Now)
{
	const FOPLevel& L = OPLevel(Level);
	AOPCharacter* Tgt = Target.Get();
	UOPWeaponComponent* W = Me->Weapon;
	if (!W) return;
	const bool bVis = bTargetVisible && Tgt;
	const float HH = (Tgt && Tgt->GetCapsuleComponent()) ? Tgt->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	FVector Pt = LastSeenPos;
	if (bVis) Pt = Tgt->GetActorLocation();
	const bool bHead = bAimHead && bHeadVisible && OnTargetTime > 0.15f;
	Pt.Z += bHead ? (HH - 13.f) : 12.f;
	const FVector Eye = Me->GetEye();
	const FVector ToT = Pt - Eye; const float Dist = FMath::Max(ToT.Size(), 1.f);

	// looking at him for seconds and never getting a shot off (a long way off the hand wanders wider than the man):
	// settle down, or two men stare at each other until the clock runs out
	if (!bVis || bTriggerDown || Now - FoughtAt > 0.5) StandoffSince = Now;
	FoughtAt = Now;

	if (Now >= NextOffsetAt)
	{
		const float Spd = Tgt ? Tgt->GetVelocity().Size2D() : 0.f;
		float Err = L.BaseErr + Dist * L.ErrPerDist + Spd * L.ErrPerSpeed;
		Err = FMath::Max(L.MinErr, Err / (1.f + OnTargetTime * L.ErrDecay));
		if (Now - StandoffSince > 3.0) Err *= 0.4f;
		AimOffset = FVector2D(Rnd.FRandRange(-Err, Err), Rnd.FRandRange(-Err, Err) * 0.8f);
		NextOffsetAt = Now + 0.2;
	}
	FVector2D Rc = W->GetRecoilOffset();
	FRotator Des = ToT.Rotation(); Des.Yaw += AimOffset.X - Rc.X * L.RecoilComp; Des.Pitch += AimOffset.Y - Rc.Y * L.RecoilComp;
	TurnTo(Me, Dt, Des, L.TurnSpeed * (bTriggerDown ? 0.7f : 1.f));

	const FVector Fwd = FRotator(GetControlRotation().Pitch + Rc.Y, GetControlRotation().Yaw + Rc.X, 0).Vector(); // where the bullet would go
	const float ErrDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Fwd, ToT / Dist), -1.f, 1.f)));
	const float Tol = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(26.f / Dist)), 0.9f, 7.f);
	if (bVis && ErrDeg < Tol * 2.2f) OnTargetTime += Dt; else OnTargetTime = FMath::Max(0.f, OnTargetTime - Dt * 2.f);

	EOPWeaponId Cur = W->GetCurrent();
	if (Cur == EOPWeaponId::None) { W->SetTrigger(false); bTriggerDown = false; W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol); return; }
	const FOPWeaponStats& S = OPWeapon(Cur);
	// sight is sampled every few hundred ms: before and while firing, look again that nothing came between
	if (bVis && Now >= NextLineAt && (bTriggerDown || (Now >= ReactUntil && ErrDeg < Tol * L.FireSlop)))
	{
		NextLineAt = Now + 0.1;
		if (!CheckLine(Me, Tgt))
		{
			bTargetVisible = false; LastSeenTime = Now; if (bTriggerDown) { W->SetTrigger(false); bTriggerDown = false; }
			if (FOPBotStats::bOn) FOPBotStats::HeldFire++;
			return;
		}
	}
	const int32 Ammo = W->GetAmmo();
	if (Ammo <= 0 && !W->IsReloading())
	{
		if (bTriggerDown) { W->SetTrigger(false); bTriggerDown = false; }
		if (W->GetSlot() == EOPSlot::Primary && W->GetReserve() <= 0) W->SelectSlot(EOPSlot::Pistol);
		else if (W->GetSlot() == EOPSlot::Primary && Dist < 1200.f) W->SelectSlot(EOPSlot::Pistol); else W->Reload();
		LastAmmo = Ammo; return;
	}

	const FVector Vel = Me->GetVelocity(); const float V2 = Vel.Size2D();
	const float StillNeeded = Dist < 450.f ? 200.f : (Level == 2 ? 45.f : (Level == 1 ? 65.f : 110.f));
	bool bCanFire = bVis && Now >= ReactUntil && ErrDeg < Tol * L.FireSlop && !W->IsReloading() && Ammo > 0 && !Me->IsBlind() && V2 < StillNeeded;
	if (S.bScope)
	{
		if (bVis && !W->IsScoped()) W->SetScope(true);
		bCanFire = bCanFire && W->IsScoped() && OnTargetTime > 0.25f;
	}
	const float Sc = L.BurstScale;
	if (S.bAuto)
	{
		if (bTriggerDown)
		{
			BurstLeft -= FMath::Max(0, LastAmmo - Ammo);
			if (BurstLeft <= 0 || !bVis || ErrDeg > Tol * 3.5f)
			{
				W->SetTrigger(false); bTriggerDown = false;
				PauseUntil = Now + Rnd.FRandRange(0.18f, 0.38f) * (Dist > 1500.f ? 1.3f : 1.f);
				if (Rnd.FRand() < L.StrafeChance) { StrafeDir = Rnd.FRand() < 0.5f ? -1.f : 1.f; StrafeUntil = PauseUntil; }
			}
		}
		else if (bCanFire && Now >= PauseUntil)
		{
			const float B = Dist < 500.f ? Rnd.FRandRange(5.f, 9.f) : (Dist < 1500.f ? Rnd.FRandRange(3.f, 5.f) : Rnd.FRandRange(1.f, 3.f));
			BurstLeft = FMath::Max(1, FMath::RoundToInt(B * Sc));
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
			NextShotAt = Now + Interval * 1.1f + Rnd.FRandRange(0.04f, 0.2f) + (S.bScope ? 0.4f : 0.f);
			if (Rnd.FRand() < L.StrafeChance * 0.7f) { StrafeDir = Rnd.FRand() < 0.5f ? -1.f : 1.f; StrafeUntil = Now + 0.3; }
		}
	}
	LastAmmo = Ammo;

	// counter-strafe: brake against the velocity before and while shooting
	if (bTriggerDown || (bVis && Now >= ReactUntil - 0.1 && V2 > StillNeeded * 0.5f && Dist > 450.f))
	{
		if (V2 > 40.f) Me->AddMovementInput(-Vel.GetSafeNormal2D(), 1.f);
	}
	else if (Now < StrafeUntil && !S.bScope)
	{
		const FVector Right = FRotationMatrix(FRotator(0, GetControlRotation().Yaw, 0)).GetScaledAxis(EAxis::Y);
		Me->AddMovementInput(Right * StrafeDir, 1.f);
	}
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(Dist < 1500.f && !bTriggerDown);
}

bool AOPBotController::CheckLine(AOPCharacter* Me, AOPCharacter* Tgt) const
{
	const FVector Eye = Me->GetEye();
	return AOPSmoke::HasLineOfSight(GetWorld(), Eye, Tgt->GetEye()) || AOPSmoke::HasLineOfSight(GetWorld(), Eye, Tgt->GetActorLocation());
}

// ---------------------------------------------------------------- movement

// a human walking into a bot (a doorway, a narrow lane) goes first: the bot steps aside, or on ahead of him
bool AOPBotController::TickGiveWay(AOPCharacter* Me, float Dt, double Now)
{
	static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("OPGiveWayTest")); // dev: the first bot of a team counts as a human
	if (Now >= NextGiveAt && !Me->bUsing)
	{
		NextGiveAt = Now + 0.1;
		const FVector Loc = Me->GetActorLocation();
		for (auto& AW : Allies)
		{
			AOPCharacter* A = AW.Get(); if (!A || !A->IsAlive()) continue;
			AOPBotController* AB = Cast<AOPBotController>(A->GetController());
			if (AB)
			{
				if (!bTest || AB->GetUniqueID() > GetUniqueID()) continue;
				bool bFirst = true; for (auto& OW : Allies) if (AOPCharacter* O = OW.Get()) if (Cast<AOPBotController>(O->GetController()) && O->GetController()->GetUniqueID() < AB->GetUniqueID()) bFirst = false;
				if (!bFirst) continue;
			}
			FVector D = Loc - A->GetActorLocation(); if (FMath::Abs(D.Z) > 150.f) continue; D.Z = 0;
			const float Len = D.Size(); if (Len > 140.f || Len < 1.f) continue;
			// where he wants to go: what he presses (also when he cannot move), else where he is moving
			FVector Want = A->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
			if (Want.IsNearlyZero() && A->GetVelocity().Size2D() > 100.f) Want = A->GetVelocity().GetSafeNormal2D();
			if (Want.IsNearlyZero() || FVector::DotProduct(Want, D / Len) < 0.6f) continue;
			const FOPNav& Nav = FOPNav::Get();
			auto Free = [&](const FVector& Dir) { return Nav.LineClear(FVector2D(Loc), FVector2D(Loc + Dir * 110.f)); };
			FVector Side(-Want.Y, Want.X, 0.f); if (FVector::DotProduct(Side, D) < 0) Side = -Side;
			GiveDir = Free(Side) ? Side : (Free(-Side) ? -Side : Want);
			if (Now >= GiveUntil)
			{
				if (FOPBotStats::bOn) FOPBotStats::GiveWays++;
				static int32 Logged = 0; if (Logged++ < 10) UE_LOG(LogTemp, Display, TEXT("OPBOT give way %s steps %s"), *GetName(), GiveDir.Equals(Want) ? TEXT("on ahead") : TEXT("aside"));
			}
			GiveUntil = Now + 0.5;
			break;
		}
	}
	if (Now >= GiveUntil || Me->bUsing) return false;
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(false);
	Me->AddMovementInput(GiveDir, 1.f);
	LastWantMove = 0; // the stuck watch starts over afterwards
	TurnTo(Me, Dt, ChooseLook(Me, Now), OPLevel(Level).TurnSpeed * 0.8f);
	return true;
}

void AOPBotController::OnStuck(AOPCharacter* Me, const FOPOrder& O, double Now, float Secs)
{
	FOPNav& Nav = FOPNav::Get(); AOPMap* Map = AOPMap::Get(GetWorld());
	if (FOPBotStats::bOn) FOPBotStats::Stuck++;
	if (GStuckLogged++ < 40)
	{
		const FVector L = Me->GetActorLocation(); const int32 C = Nav.CellOf(L);
		int32 X = 0, Y = 0; if (Map) Map->WorldToCell(L, X, Y);
		const FVector Next = Path.IsValidIndex(PathIdx) ? Path[PathIdx] : O.Pos; const int32 NC = Nav.CellOf(Next);
		const FVector Dir = (Next - L).GetSafeNormal2D();
		FHitResult H; FCollisionQueryParams Q(NAME_None, false, Me);
		const bool bHit = GetWorld()->LineTraceSingleByChannel(H, L, L + Dir * 120.f, ECC_Visibility, Q);
		int32 NX = 0, NY = 0; if (Map) Map->WorldToCell(L + Dir * 100.f, NX, NY);
		{
			FHitResult SH; FCollisionQueryParams SQ(NAME_None, false, Me);
			const float HHc = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const bool bSw = GetWorld()->SweepSingleByChannel(SH, L, L + Dir * 60.f, FQuat::Identity, Me->GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(34.f, HHc - 2.f), SQ);
			UE_LOG(LogTemp, Display, TEXT("OPBOT stuck detail: floorZ here=%d next=%d nextWp=%.0f,%.0f,%.0f moveMode=%d vel=%.0f sweepBlock=%s n=%.2f,%.2f,%.2f edgeBits=%d"), C >= 0 ? (int32)Nav.Zc[C] : -1, NC >= 0 ? (int32)Nav.Zc[NC] : -1, Next.X, Next.Y, Next.Z,
				(int32)Me->GetCharacterMovement()->MovementMode, Me->GetVelocity().Size(), bSw ? *GetNameSafe(SH.GetComponent()) : TEXT("-"), SH.ImpactNormal.X, SH.ImpactNormal.Y, SH.ImpactNormal.Z, C >= 0 ? (int32)Nav.Edge[C] : -1);
		}
		UE_LOG(LogTemp, Display, TEXT("OPBOT stuck %.1fs air=%.1fs bot=%s team=%d kind=%d tag=%d pos=%.0f,%.0f,%.0f cell=%d,%d '%c' walk=%d nextcell '%c' nextwalk=%d path=%d idx=%d pathFail=%d dest=%.0f,%.0f dist=%.0f trace=%s brk=%d"),
			Secs, Me->GetCharacterMovement()->IsFalling() ? Now - AirSince : 0.0, *GetName(), (int32)Me->GetTeam(), (int32)O.Kind, O.Tag, L.X, L.Y, L.Z, X, Y, Map ? Map->GetCell(X, Y) : '?', C >= 0 ? Nav.Walk[C] : -1, Map ? Map->GetCell(NX, NY) : '?', NC >= 0 ? Nav.Walk[NC] : -1,
			Path.Num(), PathIdx, bPathFail ? 1 : 0, O.Pos.X, O.Pos.Y, FVector::Dist2D(L, O.Pos), bHit ? *GetNameSafe(H.GetComponent()) : TEXT("-"), (Map && Map->CellBreakable(NX, NY)) ? 1 : 0);
	}
}

// Angle, Fight, Use, Throw and Save are what a player does standing; the others mean that the bot has nothing to do
const TCHAR* OPStandName(EOPStand W)
{
	static const TCHAR* const N[] = { TEXT("holds an angle"), TEXT("fights"), TEXT("plants or defuses"), TEXT("throws"), TEXT("saves"), TEXT("waits for the team"), TEXT("holds, view blocked"), TEXT("no way / no path yet"), TEXT("no order"), TEXT("order done, no angle") };
	static_assert(UE_ARRAY_COUNT(N) == (int32)EOPStand::MAX);
	return W < EOPStand::MAX ? N[(int32)W] : TEXT("-");
}

EOPStand AOPBotController::StandReason(const AOPCharacter* Me) const
{
	if (bFightNow) return EOPStand::Fight;
	if (Me->bUsing) return EOPStand::Use;
	if (ThrowState) return EOPStand::Throw;
	if (!bHaveOrder) return EOPStand::NoOrder;
	if (!bArrived) return EOPStand::NoWay;
	if (Order.bSave) return EOPStand::Save;
	const bool bWait = Order.Kind == EOPOrderKind::Hold && Order.Tag >= 800 && Order.Tag <= 802;
	if (Order.Look.IsNearlyZero()) return bWait ? EOPStand::Wait : EOPStand::Done;
	const FOPNav& Nav = FOPNav::Get(); const int32 A = Nav.CellOf(Me->GetActorLocation()), B = Nav.CellOf(Order.Look);
	return A >= 0 && B >= 0 && Nav.GridLOS(A, B) ? EOPStand::Angle : (bWait ? EOPStand::Wait : EOPStand::Blind);
}

void AOPBotController::WatchStand(AOPCharacter* Me, double Now, float Dt)
{
	const FVector L = Me->GetActorLocation();
	const EOPStand Why = StandReason(Me);
	auto Busy = [](EOPStand S) { return S <= EOPStand::Save; };
	if (StandWhy == EOPStand::MAX || FVector::DistSquared2D(L, StandRef) > 60.f * 60.f || Busy(Why) != Busy(StandWhy) || StandSince > Now)
	{
		if (bStandLogged && !Busy(StandWhy)) UE_LOG(LogTemp, Display, TEXT("OPSTAND end %s after %.1f s"), *GetName(), Now - StandSince);
		StandRef = L; StandSince = Now; bStandLogged = false;
	}
	StandWhy = Why;
	if (Now - StandSince >= 6.0)
	{
		OPCountStand(Why, !bStandLogged, Dt);
		if (!bStandLogged && !Busy(Why))
			UE_LOG(LogTemp, Display, TEXT("OPSTAND idle %s team=%d %s kind=%d tag=%d at %.0f,%.0f to %.0f,%.0f path=%d fail=%d bomb=%d"), *GetName(), (int32)Me->GetTeam(), OPStandName(Why), (int32)Order.Kind, Order.Tag, L.X, L.Y, Order.Pos.X, Order.Pos.Y, Path.Num(), bPathFail ? 1 : 0, Me->bHasBomb ? 1 : 0);
		bStandLogged = true;
	}
	// in the air longer than any jump or drop of the map takes
	if (!Me->GetCharacterMovement()->IsFalling()) { AirSince = Now; bAirLogged = false; }
	else if (!bAirLogged && Now - AirSince > 2.0)
	{
		bAirLogged = true;
		FHitResult H; FCollisionQueryParams Q(NAME_None, false, Me);
		const float HH = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const bool bHit = GetWorld()->SweepSingleByChannel(H, L, L - FVector(0, 0, 400.f), FQuat::Identity, Me->GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(34.f, HH), Q);
		const FVector V = Me->GetVelocity();
		UE_LOG(LogTemp, Display, TEXT("OPFLOAT %s in the air %.1f s at %.0f,%.0f,%.0f vel=%.0f,%.0f,%.0f under=%s (%s) %.0f cm n.z=%.2f inside=%d %s"), *GetName(), Now - AirSince, L.X, L.Y, L.Z, V.X, V.Y, V.Z,
			bHit ? *GetNameSafe(H.GetActor()) : TEXT("-"), bHit ? *GetNameSafe(H.GetComponent()) : TEXT("-"), bHit ? H.Distance : -1.f, bHit ? H.ImpactNormal.Z : 0.f, bHit && H.bStartPenetrating ? 1 : 0, OPStandName(Why));
	}
}

void AOPBotController::EndStuckWatch(double Until)
{
	if (!bStuckLogged) return;
	const double Dur = Until - StuckSince;
	if (FOPBotStats::bOn) { FOPBotStats::StuckMax = FMath::Max<double>(FOPBotStats::StuckMax, Dur); if (Dur > 3.0) FOPBotStats::StuckOver3++; }
	bStuckLogged = false;
}

// the goal cannot be had from here: go somewhere else for a moment, then ask the brain again (which may name another spot)
void AOPBotController::GiveUpGoal(AOPCharacter* Me, double Now)
{
	++GiveUps;
	const FVector Loc = Me->GetActorLocation();
	FOPNav& Nav = FOPNav::Get();
	DetourIdx = 0;
	DetourUntil = Nav.PathAway(Loc, Loc, Rnd.FRandRange(300.f, 700.f), Rnd, Detour) ? Now + 2.5 : 0;
	Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; }
	PathAt = 0; bPathFail = false; bHaveOrder = false; NextThinkAt = 0; StuckCycles = 0; StuckStage = 0; bRecover = false;
	UE_LOG(LogTemp, Display, TEXT("OPBOT gave up a goal bot=%s count=%d pos=%.0f,%.0f"), *GetName(), GiveUps, Loc.X, Loc.Y);
}

// walks the cells of a short hand made path (detour, retreat); false at its end
bool AOPBotController::WalkCells(AOPCharacter* Me, const TArray<FVector>& Cells, int32& Idx)
{
	const FVector F(Me->GetActorLocation().X, Me->GetActorLocation().Y, 0.f);
	while (Idx < Cells.Num() && FVector::DistSquared2D(F, Cells[Idx]) < 60.f * 60.f) ++Idx;
	if (Idx >= Cells.Num()) return false;
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(false);
	MoveDir = (Cells[Idx] - F).GetSafeNormal2D();
	Me->AddMovementInput(MoveDir, 1.f);
	return true;
}

// walking is silent and slow: only where a player would do it
bool AOPBotController::ShouldWalk(AOPCharacter* Me, const FOPOrder& O, double Now) const
{
	if (Now < AlertUntil) return false; // shot at: run
	const FVector Loc = Me->GetActorLocation();
	const float Left = FVector::Dist2D(Loc, O.Pos);
	const FOPTeamBrain& Brain = FOPTeamBrain::Get(Me->GetTeam());
	if (O.bQuiet)
	{
		if (O.Kind == EOPOrderKind::Hold && Left < O.QuietDist) return true; // last metres to an angle
		if (Brain.ContactNear(Loc, Now, 1400.f, 4.0) || (Now - HeardTime < 3.0 && FVector::Dist2D(Loc, Heard) < 1400.f)) return true; // someone could hear the steps
	}
	// corners where somebody may be waiting
	if (O.bClear && Left > 600.f && PathIdx < Path.Num() - 1)
	{
		const FVector F(Loc.X, Loc.Y, 0.f);
		const FVector A = (Path[PathIdx] - F).GetSafeNormal2D(), B = (Path[PathIdx + 1] - Path[PathIdx]).GetSafeNormal2D();
		if (FVector::Dist2D(F, Path[PathIdx]) < 260.f && FVector::DotProduct(A, B) < 0.75f)
		{
			const FOPNav& Nav = FOPNav::Get(); const int32 C = Nav.CellOf(Loc);
			const bool bNearSite = Me->GetTeam() == EOPTeam::Attack && C >= 0 && Nav.DistSite[0].Num() && Nav.DistSite[1].Num() && FMath::Min(Nav.DistSite[0][C], Nav.DistSite[1][C]) < 22.f;
			if (bNearSite || Brain.ContactNear(Loc, Now, 2500.f, 8.0)) return true;
		}
	}
	return false;
}

bool AOPBotController::Follow(AOPCharacter* Me, const FOPOrder& O, float Dt, double Now)
{
	FOPNav& Nav = FOPNav::Get(); AOPMap* Map = AOPMap::Get(GetWorld());
	const FVector Loc = Me->GetActorLocation(); const EOPTeam Team = Me->GetTeam();
	const FVector Dest = O.Pos;
	if (FVector::Dist2D(Loc, Dest) < O.Radius) { Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; } return true; }
	if (Now - LastWantMove > 0.5)
	{
		EndStuckWatch(LastWantMove);
		StuckSecs = 0; StuckSince = Now; StuckRef = Loc; StuckStage = 0; StuckCycles = 0; StuckCheckAt = Now + 0.3;
	}
	LastWantMove = Now;
	// holding a spot that a mate is standing on: close enough counts as arrived (no endless pushing)
	if (O.Kind == EOPOrderKind::Hold && StuckSecs > 0.8f && FVector::Dist2D(Loc, Dest) < 260.f) { Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; } return true; }

	// ---- path requests (queued, answered within the frame budget); the old path stays in use meanwhile
	const bool bFar = FVector::Dist2D(PathDest, Dest) > 150.f;
	// at the end of a path to where the order was a moment ago: ask again now, do not circle the old end until the timer
	if (Path.Num() && FVector::DistSquared2D(Loc, Path.Last()) < 40.f * 40.f && FVector::DistSquared2D(PathDest, Dest) > 25.f * 25.f) PathAt = 0;
	if (Ticket == 0 && (Path.Num() == 0 || bFar || Now >= PathAt))
	{
		Ticket = Nav.Submit(Loc, Dest, (int32)Team, OPPF_CostMaps | (bRecover ? OPPF_Recover : 0));
		PathDest = Dest; PathAt = Now + Rnd.FRandRange(2.5f, 4.f); PathAskedAt = Now; bPathFail = false; bRecover = false;
		if (bFar) { Path.Reset(); PathIdx = 0; }
	}
	if (Ticket && Now - PathAskedAt > 2.0) { Nav.Cancel(Ticket); Ticket = 0; PathAt = 0; }   // never wait for an answer that does not come
	if (Ticket)
	{
		FOPPathResult R;
		if (Nav.Poll(Ticket, R))
		{
			Ticket = 0;
			if (R.bOk) { Path = R.Pts; PathIdx = 0; bPathFail = false; if (O.bCrowd) Nav.AddRouteCrowd((int32)Team, R.Cells, 0, 40); }
			else { bPathFail = true; Path.Reset(); PathAt = Now + 1.0; }
		}
	}
	if (Path.Num() == 0)
	{
		if (bPathFail)
		{
			if (GUnreachableLogged++ < 10) UE_LOG(LogTemp, Display, TEXT("OPBOT unreachable order kind=%d tag=%d from %.0f,%.0f to %.0f,%.0f"), (int32)O.Kind, O.Tag, Loc.X, Loc.Y, Dest.X, Dest.Y);
			if (O.Kind == EOPOrderKind::Plant || O.Kind == EOPOrderKind::Defuse || O.Kind == EOPOrderKind::Pick) { GiveUpGoal(Me, Now); return false; }
			return true; // a place to stand or walk to: this is as close as it gets
		}
		return false; // waiting for the first answer
	}
	const FVector F(Loc.X, Loc.Y, 0.f);
	// a waypoint is done when reached, or nearly reached with a free line to the next one (turning early there cuts the corner into a wall)
	while (PathIdx < Path.Num() - 1)
	{
		const float D2 = FVector::DistSquared2D(F, Path[PathIdx]);
		if (D2 >= 75.f * 75.f || (D2 >= 30.f * 30.f && !Nav.LineClear(FVector2D(F), FVector2D(Path[PathIdx + 1])))) break;
		PathIdx++;
	}
	FVector Dir = (Path[PathIdx] - F); Dir.Z = 0; Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero()) Dir = (Dest - Loc).GetSafeNormal2D();
	FVector Sep = FVector::ZeroVector;
	for (auto& AW : Allies)
		if (AOPCharacter* A = AW.Get())
		{
			FVector Dv = Loc - A->GetActorLocation(); Dv.Z = 0; const float Ln = Dv.Size();
			if (Ln > 1.f && Ln < 100.f && FMath::Abs(A->GetActorLocation().Z - Loc.Z) < 150.f) Sep += (Dv / Ln) * (1.f - Ln / 100.f);
		}
	// stuck beside a corner (a fight or a shove left us off the middle of the cell): back to the middle first
	bool bCentring = false;
	if (Now < CentreUntil)
	{
		int32 Cc = Nav.CellOf(Loc);
		if (Cc >= 0 && !Nav.IsWalk(Cc))
		{
			// pushed into a wall's cell: out to the nearest free cell beside it
			int32 Best = Cc; float BestD = 1e9f;
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				const int32 c = Cc + dy * Nav.W + dx;
				if (!Nav.IsWalk(c)) continue;
				const float d = FVector::DistSquared2D(Loc, Nav.CellPos(c));
				if (d < BestD) { BestD = d; Best = c; }
			}
			Cc = Best;
		}
		const FVector To = Cc >= 0 ? Nav.CellPos(Cc) - Loc : FVector::ZeroVector;
		if (To.Size2D() > 15.f) { Dir = To.GetSafeNormal2D(); Sep = FVector::ZeroVector; bCentring = true; }
		else CentreUntil = 0;
	}
	FVector Move = (Dir + Sep * 0.5f).GetSafeNormal2D();
	if (Move.IsNearlyZero()) Move = Dir;
	// stuck recovery: side step
	if (Now < AvoidUntil && !bCentring) { const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector); Move = (Dir * 0.4f + Side * (StuckStage % 2 ? 1.f : -1.f)).GetSafeNormal2D(); }
	// the capsule caught on the corner of a wall or crate the path only brushes: lean away from it
	const int32 At = Nav.CellOf(Loc);
	if (At >= 0 && Nav.IsWalk(At))
	{
		FVector Push = FVector::ZeroVector;
		for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
		{
			const int32 c = At + dy * Nav.W + dx;
			if ((!dx && !dy) || c < 0 || c >= Nav.N || (Nav.IsWalk(c) && Nav.Zc[c] - Nav.Zc[At] <= 45)) continue;
			const FVector Mid = Nav.CellPos(c);
			const FVector Gap(Loc.X - FMath::Clamp(Loc.X, Mid.X - Nav.Cs * 0.5f, Mid.X + Nav.Cs * 0.5f), Loc.Y - FMath::Clamp(Loc.Y, Mid.Y - Nav.Cs * 0.5f, Mid.Y + Nav.Cs * 0.5f), 0.f);
			const float Len = Gap.Size();
			if (Len > 1.f && Len < CornerReach) Push += Gap / Len;
		}
		if (!Push.IsNearlyZero()) Move = (Move + Push.GetSafeNormal2D()).GetSafeNormal2D();
	}
	MoveDir = Dir;
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(!O.bRun || ShouldWalk(Me, O, Now));
	Me->AddMovementInput(Move, 1.f);

	// ---- progress watch
	if (Now >= StuckCheckAt)
	{
		StuckCheckAt = Now + 0.3;
		if (FVector::Dist2D(Loc, StuckRef) > StuckMove)
		{
			EndStuckWatch(Now);
			StuckRef = Loc; StuckSince = Now; StuckStage = 0; StuckSecs = 0; StuckCycles = 0;
		}
		else StuckSecs = (float)(Now - StuckSince);
		if (StuckSecs > 0.8f && StuckStage == 0)
		{
			StuckStage = 1; Me->Jump(); AvoidUntil = Now + 0.5; CentreUntil = Now + 0.7;
		}
		else if (StuckSecs > 1.5f && StuckStage == 1)
		{
			StuckStage = 2;
			// make the cell ahead expensive and ask again
			const int32 Cc = Nav.CellOf(Loc + Dir * 100.f); if (Cc >= 0) Nav.AddDanger((int32)Team, Cc, 1, 255);
			Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; } PathAt = 0; AvoidUntil = Now + 0.5; bRecover = true;
		}
		else if (StuckSecs > 2.4f && StuckStage == 2)
		{
			StuckStage = 3; bStuckLogged = true;
			OnStuck(Me, O, Now, StuckSecs);
			{
				// only a real wall teaches the grid: the capsule is lifted over anything it can step on
				const float HHc = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				const float Step = Me->GetCharacterMovement()->MaxStepHeight;
				const FVector Up(0, 0, Step * 0.5f);
				FHitResult SH; FCollisionQueryParams SQ(NAME_None, false, Me);
				if (GetWorld()->SweepSingleByChannel(SH, Loc + Up, Loc + Up + Dir * 80.f, FQuat::Identity, Me->GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(34.f, HHc - Step * 0.5f), SQ))
				{
					if (Cast<AOPCharacter>(SH.GetActor())) AvoidUntil = Now + 0.8; // blocked by a mate: give way
					else if (!SH.bStartPenetrating && FMath::Abs(SH.ImpactNormal.Z) < 0.3f)
					{
						const int32 Bc = Nav.CellOf(SH.ImpactPoint - SH.ImpactNormal * 10.f);
						if (Bc != Nav.CellOf(Loc)) Nav.BlockCell(Bc);
					}
				}
				else AvoidUntil = Now + 0.8;
			}
			int32 NX = 0, NY = 0;
			if (Map && Map->WorldToCell(Loc + Dir * 100.f, NX, NY) && Map->CellBreakable(NX, NY)) { bBreachShooting = true; BreachStart = Now; }
			bHaveOrder = false; NextThinkAt = Now + 0.1; Path.Reset();
		}
		else if (StuckSecs > 4.0f && StuckStage == 3)
		{
			// all measures taken and still here: once more from the start, then another goal
			if (++StuckCycles >= 2) GiveUpGoal(Me, Now);
			else { StuckStage = 0; StuckSince = Now; StuckSecs = 0; StuckRef = Loc; }
		}
	}
	return false;
}

// ---------------------------------------------------------------- main tick

// planting / defusing that would not get a second try: stay on it whatever shows up
bool AOPBotController::MustFinishUse(AOPCharacter* Me, AOPGameState* GS, const AOPBomb* Bomb) const
{
	if (!bHaveOrder || !bArrived) return false;
	float Dur = 0.f; double Left = 0.0;
	if (Order.Kind == EOPOrderKind::Defuse && GS->Phase == EOPRoundPhase::Planted && Bomb) { Dur = OPBotDefuseTime; Left = Bomb->ExplodeAt - GS->GetServerWorldTimeSeconds(); }
	else if (Order.Kind == EOPOrderKind::Plant && GS->Phase == EOPRoundPhase::Live && Me->bHasBomb) { Dur = OPBotPlantTime; Left = GS->GetTimeLeft(); }
	else return false;
	const float Need = GS->UsePlayer == PlayerState ? (1.f - GS->UseProgress) * Dur : Dur;
	return Left >= Need && Left < Dur + 1.5f;
}

void AOPBotController::Sense(AOPCharacter* Me, AOPGameState* GS, double Now)
{
	const FOPLevel& L = OPLevel(Level);
	if (Now >= NextPerceiveAt)
	{
		NextPerceiveAt = Now + L.PerceiveEvery + Rnd.FRandRange(-0.01f, 0.02f);
		Perceive(Me, GS, Now);
		if (Now >= NextListenAt) { NextListenAt = Now + 0.25; Listen(Me, Now); }
	}
	Maintain(Me, Now);
	bFightNow = Target.IsValid() && Target->IsAlive() && (bTargetVisible || (Now - LastSeenTime) < 0.3) && !Me->IsBlind();
}

void AOPBotController::UpdateOrder(AOPCharacter* Me, double Now)
{
	if (bHaveOrder && Now < NextThinkAt) return;
	NextThinkAt = Now + 0.25 + Rnd.FRandRange(0.f, 0.1f);
	const bool bDm = OPIsDeathmatch(GetWorld());
	if (bDm && !DmGoal) DmGoal = MakeShared<FOPDmGoal>();
	FOPOrder N = bDm ? AOPDeathmatchMode::BotOrder(this, Me, *DmGoal, Rnd, Now) : FOPTeamBrain::Get(Me->GetTeam()).Think(this, Me, Now);
	if (N.Kind == EOPOrderKind::None) { bHaveOrder = false; return; }
	if (!bDm && !OPBotOff(65536)) FixLook(Me, N);
	const bool bNew = !bHaveOrder || N.Kind != Order.Kind || N.Tag != Order.Tag || FVector::DistSquared2D(N.Pos, Order.Pos) > 60.f * 60.f;
	StartThrow(Me, N, Now);
	Order = N; bHaveOrder = true;
	if (bNew) { bArrived = false; bPreAimRoll = Rnd.FRand() < OPLevel(Level).PreAim; }
}

void AOPBotController::FixLook(const AOPCharacter* Me, FOPOrder& O)
{
	if (O.Kind != EOPOrderKind::Hold || O.Radius > 1000.f || O.Look.IsNearlyZero()) return;
	const FOPNav& Nav = FOPNav::Get();
	const int32 Post = Nav.CellOf(O.Pos), Ask = Nav.CellOf(O.Look), Here = Nav.CellOf(Me->GetActorLocation());
	if (Post < 0 || Ask < 0 || !Nav.IsWalk(Post)) return;
	if (Post != LookPost || Ask != LookAsked)
	{
		// once per post: of the points seen from it, 4 to 25 m away, the one nearest to what was asked for
		LookPost = Post; LookAsked = Ask; LookFixed = O.Look;
		if (!Nav.GridLOS(Post, Ask))
		{
			const int32 Px = Post % Nav.W, Py = Post / Nav.W; float Best = 1e18f;
			for (int32 dy = -24; dy <= 24; dy += 2) for (int32 dx = -24; dx <= 24; dx += 2)
			{
				const int32 x = Px + dx, y = Py + dy, d2 = dx * dx + dy * dy;
				if (d2 < 16 || d2 > 625 || x < 0 || y < 0 || x >= Nav.W || (y * Nav.W + x) >= Nav.N) continue;
				const int32 c = y * Nav.W + x; if (!Nav.IsWalk(c)) continue;
				const float D = FVector::DistSquared2D(Nav.CellPos(c), O.Look);
				if (D < Best && Nav.GridLOS(Post, c)) { Best = D; LookFixed = Nav.CellPos(c); }
			}
		}
	}
	O.Look = LookFixed;
	if (Here >= 0 && Here != Post && !Nav.GridLOS(Here, Nav.CellOf(O.Look))) O.Radius = FMath::Min(O.Radius, 30.f);
}

// ---------------------------------------------------------------- throwing sequence (aim, draw, release)

// the lane counts as covered from the moment the order is taken, so that no mate throws the same
void AOPBotController::ReserveThrow(bool bOn)
{
	if (ThrowLane < 0 || ThrowLane >= 4 || ThrowSite < 0 || ThrowSite >= 2) return;
	FOPTeamBrain& TB = FOPTeamBrain::Get(ThrowTeam);
	(ThrowItem == EOPItem::Smoke ? TB.bLaneSmoked : TB.bFlashed)[ThrowSite][ThrowLane] = bOn;
}

void AOPBotController::StartThrow(AOPCharacter* Me, const FOPOrder& N, double Now)
{
	UOPWeaponComponent* W = Me->Weapon;
	if (!N.ThrowItem || ThrowState != 0 || Now < NextThrowTry || !W || !((N.ThrowItem == 1 && W->Smokes > 0) || (N.ThrowItem == 2 && W->Flashes > 0))) return;
	ThrowItem = N.ThrowItem == 1 ? EOPItem::Smoke : EOPItem::Flash; ThrowState = 1; ThrowAt = Now; ThrowRot = FRotator::ZeroRotator; ThrowGiveUp = Now + 3.5;
	ThrowAimW = N.ThrowAim; ThrowLane = N.ThrowLane; ThrowSite = N.ThrowSite; ThrowTeam = Me->GetTeam();
	ReserveThrow(true);
}

void AOPBotController::AbortThrow()
{
	if (ThrowState == 0) return;
	if (ThrowState < 3) ReserveThrow(false);
	ThrowState = 0;
}

/** true while the bot is busy throwing */
bool AOPBotController::TickThrow(AOPCharacter* Me, float Dt, double Now)
{
	UOPWeaponComponent* W = Me->Weapon;
	if (ThrowState == 0 || !W) return false;
	const EOPSlot Gun = W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol;
	if (bFightNow || Now > ThrowGiveUp) { if (ThrowState == 2) W->SetTrigger(false); AbortThrow(); W->SelectSlot(Gun); return false; }
	if (ThrowState == 1)
	{
		FRotator R = FRotator::ZeroRotator;
		bool bOk = false; const FVector E0 = Me->GetEye();
		for (float F : { 1.f, 0.85f, 0.7f, 0.55f, 0.4f })
		{
			const FVector A = E0 + (ThrowAimW - E0) * FVector(F, F, 1.f);
			if (SolveThrow(Me, A, R)) { bOk = true; break; }
		}
		if (!bOk && GThrowLogged++ < 12) UE_LOG(LogTemp, Display, TEXT("OPBOT throw impossible item=%d from %.0f,%.0f to %.0f,%.0f"), (int32)ThrowItem, Me->GetActorLocation().X, Me->GetActorLocation().Y, ThrowAimW.X, ThrowAimW.Y);
		if (!bOk) { AbortThrow(); NextThrowTry = Now + 0.9; return false; }
		ThrowRot = R; W->SelectSlot(ThrowItem == EOPItem::Smoke ? EOPSlot::Smoke : EOPSlot::Flash); ThrowState = 2; ThrowAt = Now + 0.7;
	}
	if (ThrowState == 2)
	{
		TurnTo(Me, Dt, ThrowRot, 600.f);
		const float Er = FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw, ThrowRot.Yaw)) + FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Pitch, ThrowRot.Pitch));
		if (Now >= ThrowAt && Er < 2.5f && Me->GetVelocity().Size2D() < 60.f) { W->SetTrigger(true); ThrowState = 3; ThrowAt = Now + 0.15; }
		else Me->AddMovementInput(-Me->GetVelocity().GetSafeNormal2D(), 1.f);
	}
	else if (ThrowState == 3 && Now >= ThrowAt)
	{
		W->SetTrigger(false); ThrowState = 0;
		FOPTeamBrain& TB = FOPTeamBrain::Get(ThrowTeam);
		if (ThrowLane >= 0 && ThrowSite >= 0) TB.PushAt = FMath::Max(TB.PushAt, Now + (ThrowItem == EOPItem::Smoke ? 1.0 : 2.2));
		if (FOPBotStats::bOn) { if (ThrowItem == EOPItem::Smoke) FOPBotStats::SmokesThrown++; else FOPBotStats::FlashesThrown++; }
		if (ThrowTeam == EOPTeam::Defend && ThrowLane == 3)
		{
			UE_LOG(LogTemp, Display, TEXT("OPBOT retake %s thrown by %s"), ThrowItem == EOPItem::Smoke ? TEXT("smoke") : TEXT("flash"), *GetName());
			if (FOPBotStats::bOn) { if (ThrowItem == EOPItem::Smoke) FOPBotStats::RetakeSmokes++; else FOPBotStats::RetakeFlashes++; }
		}
		W->SelectSlot(Gun);
	}
	return ThrowState != 0;
}

// ---------------------------------------------------------------- breaching

/** Running from the own charge until it went off. */
bool AOPBotController::TickRetreat(AOPCharacter* Me, float Dt, double Now)
{
	if (Now >= ChargeUntil) return false;
	const bool bRunning = WalkCells(Me, Retreat, RetreatIdx);
	const bool bSafe = FVector::Dist2D(Me->GetActorLocation(), ChargePos) > 350.f;
	if (bFightNow && (bSafe || !bRunning)) { Fight(Me, Dt, Now); return true; }
	TurnTo(Me, Dt, (ChargePos - Me->GetEye()).Rotation(), OPLevel(Level).TurnSpeed);
	return true;
}

/** At the wall of a shortcut: a charge (then away from it) or bullets. */
void AOPBotController::TickBreach(AOPCharacter* Me, float Dt, double Now)
{
	UOPWeaponComponent* W = Me->Weapon;
	if (!bBreachShooting) { bBreachShooting = true; BreachStart = Now; ChargesAtBreach = W->Charges; if (FOPBotStats::bOn) FOPBotStats::Breaches++; }
	const FRotator R = (Order.Look - Me->GetEye()).Rotation(); TurnTo(Me, Dt, R, OPLevel(Level).TurnSpeed);
	const float Er = FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw, R.Yaw)) + FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Pitch, R.Pitch));
	if (W->Charges < ChargesAtBreach)
	{
		// it is on the wall: get out of its reach (300 cm) for the 2.5 s of the fuse
		ChargesAtBreach = W->Charges; bBreachShooting = false; W->SetTrigger(false); bTriggerDown = false;
		ChargePos = Order.Look; ChargeUntil = Now + 2.8; RetreatIdx = 0;
		FOPNav::Get().PathAway(Me->GetActorLocation(), ChargePos, 420.f, Rnd, Retreat);
		UE_LOG(LogTemp, Display, TEXT("OPBOT charge placed bot=%s retreatCells=%d"), *GetName(), Retreat.Num());
	}
	else if (W->Charges > 0 && Now - BreachStart < 4.0)
	{
		if (W->GetSlot() != EOPSlot::Charge) W->SelectSlot(EOPSlot::Charge);
		else if (Er < 3.f && Now - BreachStart > 1.0) { W->SetTrigger(true); bTriggerDown = true; }
	}
	else if (W->GetSlot() != EOPSlot::Primary && W->GetSlot() != EOPSlot::Pistol)
	{
		// the charge did not stick: take the gun out and shoot the wall open
		W->SetTrigger(false); bTriggerDown = false; W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
	}
	else if (Er < 3.f)
	{
		const bool bOn = FMath::Fmod(Now - BreachStart, 1.2) < 0.6; W->SetTrigger(bOn); bTriggerDown = bOn;
		if (W->GetAmmo() <= 0) W->Reload();
	}
}

// a breakable the bot got stuck against is shot open (started by the stuck watch)
void AOPBotController::TickStuckShooting(AOPCharacter* Me, double Now)
{
	if (!bBreachShooting) return;
	UOPWeaponComponent* W = Me->Weapon;
	if (W && Now - BreachStart < 3.0) { W->SetTrigger(FMath::Fmod(Now - BreachStart, 1.0) < 0.5); bTriggerDown = true; return; }
	bBreachShooting = false; if (W) { W->SetTrigger(false); bTriggerDown = false; }
}

// ---------------------------------------------------------------- look and use

FRotator AOPBotController::ChooseLook(AOPCharacter* Me, double Now) const
{
	const FVector Eye = Me->GetEye(), Loc = Me->GetActorLocation();
	const bool bThere = bArrived || (Order.Kind == EOPOrderKind::Hold && FVector::Dist2D(Loc, Order.Pos) < LookNear);
	auto At = [&](const FVector& P) { return (FVector(P.X, P.Y, P.Z + 150.f) - Eye).Rotation(); };
	const bool bHeard = Now - HeardTime < 2.5, bCalled = Now >= SharedTime && Now < SharedTime + 2.0;
	if (bThere)
	{
		if (bHeard) return At(Heard);
		if (bCalled) return At(SharedPos);
		// the ordered angle, unless a wall is in the way (a bot told to wait where it stands would stare into it)
		const FOPNav& N = FOPNav::Get(); const int32 A = N.CellOf(Loc), B = N.CellOf(Order.Look);
		if (!Order.Look.IsNearlyZero() && (Order.Kind != EOPOrderKind::Hold || Order.Radius < 3000.f || (A >= 0 && B >= 0 && N.GridLOS(A, B)))) return At(Order.Look);
	}
	if (Now < AlertUntil) { FRotator R = (AlertPos - Eye).Rotation(); R.Pitch = 0; return R; }
	FRotator Fwd = MoveDir.Rotation(); Fwd.Pitch = 0;
	if (bThere) return Fwd;
	// on the way: a noise close by, then the angle that can already be seen (skill), else where the feet go
	if (bHeard && FVector::Dist2D(Loc, Heard) < 1400.f) return At(Heard);
	if (bPreAimRoll && !Order.Look.IsNearlyZero() && FVector::Dist2D(Loc, Order.Look) < 2600.f)
	{
		const FOPNav& Nav = FOPNav::Get(); const int32 A = Nav.CellOf(Loc), B = Nav.CellOf(Order.Look);
		if (A >= 0 && B >= 0 && Nav.GridLOS(A, B)) return At(Order.Look);
	}
	if (Path.Num() == 0) return Fwd;
	int32 K = FMath::Min(PathIdx, Path.Num() - 1);
	if (K < Path.Num() - 1 && FVector::Dist2D(Loc, Path[K]) < 300.f) ++K;
	FRotator R = At(Path[K]); R.Pitch = FMath::Clamp(R.Pitch, -20.f, 20.f);
	return R;
}

/** E held: only standing still and not shooting (the server cancels it otherwise). */
void AOPBotController::UpdateUse(AOPCharacter* Me, bool bWant)
{
	if (bWant)
	{
		if (bTriggerDown && Me->Weapon) { Me->Weapon->SetTrigger(false); bTriggerDown = false; }
		bBreachShooting = false;
		if (!Me->bUsing)
		{
			const FVector V = Me->GetVelocity();
			if (V.Size2D() > 20.f) { if (V.Size2D() > 120.f) Me->AddMovementInput(-V.GetSafeNormal2D(), 1.f); return; }
		}
	}
	if (bWant != Me->bUsing) Me->SetUsing(bWant);
}

/** Following the order: move, then open the wall / plant / defuse, and look around. */
void AOPBotController::TickOrder(AOPCharacter* Me, AOPGameState* GS, const AOPBomb* Bomb, float Dt, double Now)
{
	const float Turn = OPLevel(Level).TurnSpeed * 0.8f;
	if (Now < DetourUntil && WalkCells(Me, Detour, DetourIdx))
	{
		UpdateUse(Me, false);
		FRotator R = MoveDir.Rotation(); R.Pitch = 0;
		TurnTo(Me, Dt, R, Turn);
		return;
	}
	if (!bHaveOrder)
	{
		if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(true);
		UpdateUse(Me, false);
		return;
	}
	const bool bArr = Follow(Me, Order, Dt, Now);
	bArrived = bArr;
	if (!bHaveOrder && Now < DetourUntil) return; // the goal was just given up
	if (bArr) if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(true);

	if (bArr && Order.Kind == EOPOrderKind::Breach && Me->Weapon) { UpdateUse(Me, false); TickBreach(Me, Dt, Now); return; }
	if (Order.Kind != EOPOrderKind::Breach) TickStuckShooting(Me, Now);

	bool bUse = false;
	if (bArr && Order.Kind == EOPOrderKind::Plant && Me->bHasBomb && GS->Phase == EOPRoundPhase::Live) bUse = true;
	if (bArr && Order.Kind == EOPOrderKind::Defuse && GS->Phase == EOPRoundPhase::Planted && Bomb)
	{
		const bool bCritical = (Bomb->ExplodeAt - GS->GetServerWorldTimeSeconds()) < 8.5;
		bUse = bCritical || Now - LastEnemySeen > 1.3 || Me->bUsing; // once on it, only a visible enemy makes it let go
	}
	UpdateUse(Me, bUse);
	TurnTo(Me, Dt, ChooseLook(Me, Now), Turn);
}

void AOPBotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	if (!World || DeltaSeconds <= 0.f) return;
	FTimer Timing;
	AOPCharacter* Me = Cast<AOPCharacter>(GetPawn());
	AOPGameState* GS = World->GetGameState<AOPGameState>();
	AOPPlayerState* PS = GetPlayerState<AOPPlayerState>();
	if (!Me || !GS || !PS || Me->IsActorBeingDestroyed()) return;
	const double Now = World->GetTimeSeconds();
	FOPNav& Nav = FOPNav::Get();
	if (AOPMap* Map = AOPMap::Get(World)) Nav.EnsureCurrent(Map);
	static uint64 StatFrame = ~0ull;
	if (StatFrame != GFrameCounter) { StatFrame = GFrameCounter; FOPBotStats::Tick(World, GS, Now); }
	if (!Me->IsAlive()) { if (Me->Weapon && bTriggerDown) { Me->Weapon->SetTrigger(false); bTriggerDown = false; } AbortThrow(); return; }
	const EOPRoundPhase Ph = GS->Phase;
	if (PS->Team != EOPTeam::None) { const int32 Side = GSideLevel[PS->Team == EOPTeam::Attack ? 0 : 1]; if (Side >= 0) Level = FMath::Min(Side, 2); }
	if (!GS->bDeathmatch) FOPTeamBrain::Get(PS->Team).Update(World, GS, Now);
	Nav.PumpOncePerFrame(0.0002);
	if (IsIdleHuman(this)) return;

	if (Ph != LastPhase)
	{
		if (Ph == EOPRoundPhase::Buy) ResetRound();
		if (Ph == EOPRoundPhase::Live) { LastHealth = Me->Health; RoundStartAt = Now; }
		LastPhase = Ph;
	}
	if (Ph == EOPRoundPhase::Warmup) { if (Me->Weapon && Me->Weapon->GetCurrent() == EOPWeaponId::None) Me->Weapon->SelectSlot(EOPSlot::Pistol); return; }
	if (Ph == EOPRoundPhase::Buy) { DoBuy(Me, PS, GS, Now); Maintain(Me, Now); return; }
	if (Ph == EOPRoundPhase::RoundEnd || Ph == EOPRoundPhase::MatchEnd)
	{
		if (Me->Weapon)
		{
			if (bTriggerDown) { Me->Weapon->SetTrigger(false); bTriggerDown = false; }
			if (Me->Weapon->IsScoped()) Me->Weapon->SetScope(false);
		}
		UpdateUse(Me, false);
		return;
	}
#if !UE_BUILD_SHIPPING
	{
		// -OPHeadDrill: a test script instead of the AI, so that crouching, looking up and down, jumping, stopping and running in all eight directions are all covered
		static const bool bDrill = FParse::Param(FCommandLine::Get(), TEXT("OPHeadDrill"));
		if (bDrill && Ph == EOPRoundPhase::Live)
		{
			const int32 Id = (int32)(Me->GetUniqueID() % 8u);
			const double T = Now - RoundStartAt;
			const int32 Seg = (int32)(T / 3.0), Kind = Seg % 8;
			const double Lt = T - Seg * 3.0;
			const float H = FRotator::NormalizeAxis(45.f * ((Seg / 8) * 3 + Id));   // facing for this stretch
			const int32 K = (Seg * 3 + Id) % 8;                                      // movement direction against the facing, in 45 degree steps
			const FVector Dir = FRotator(0.f, H + K * 45.f, 0.f).Vector();
			float Pitch = 0.f, Scale = 0.f; bool bCrouch = false;
			switch (Kind)
			{
			case 0: Scale = 1.f; break;
			case 1: Scale = 0.45f; break;
			case 2: Scale = 1.f; Pitch = 60.f * FMath::Sin(Lt * 3.f); break;
			case 3: Pitch = 70.f * FMath::Sin(Lt * 4.f); break;
			case 4: bCrouch = true; Scale = Lt > 1.5 ? 0.4f : 0.f; break;
			case 5: bCrouch = FMath::Frac(Lt * 0.5) < 0.5; Scale = 0.5f; break;
			case 6: Scale = 1.f; if (Lt < 0.1 && Me->GetCharacterMovement()->IsMovingOnGround()) Me->Jump(); break;
			default: Scale = FMath::Frac(Lt * 2.0) < 0.5 ? 1.f : 0.f; break;
			}
			if (bCrouch) Me->Crouch(); else Me->UnCrouch();   // the real input path (ACharacter::Crouch sets bWantsToCrouch), not the movement component directly
			// turns like a player (540 deg/s) instead of jumping to the new heading in one frame
			const float Yaw = GetControlRotation().Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw, H), -540.f * DeltaSeconds, 540.f * DeltaSeconds);
			const FRotator N(Pitch, Yaw, 0.f);
			SetControlRotation(N); Me->FaceRotation(N, DeltaSeconds);
			if (Scale > 0.f) Me->AddMovementInput(Dir, Scale);
			return;
		}
	}
#endif

	Sense(Me, GS, Now);
	UpdateOrder(Me, Now);
	WatchStand(Me, Now, DeltaSeconds);
	if (TickRetreat(Me, DeltaSeconds, Now)) return;
	if (TickThrow(Me, DeltaSeconds, Now)) return;

	AOPGameMode* GM = World->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	UOPWeaponComponent* W = Me->Weapon;
	// saving: only a close enemy or a hit stops the run
	const bool bRunOn = bHaveOrder && Order.bSave && Now >= AlertUntil && Target.IsValid() && FVector::Dist2D(Target->GetActorLocation(), Me->GetActorLocation()) > 1500.f;
	if (bFightNow && !bRunOn && !MustFinishUse(Me, GS, Bomb))
	{
		UpdateUse(Me, false);
		bBreachShooting = false;
		Fight(Me, DeltaSeconds, Now);
		LastWantMove = 0; // fighting on the spot is not being stuck: the watch starts over afterwards
		return;
	}
	if (bTriggerDown && W && !bBreachShooting) { W->SetTrigger(false); bTriggerDown = false; }
	if (W && W->IsScoped() && !bTargetVisible) W->SetScope(false);
	if (Target.IsValid() && !Target->IsAlive()) Target = nullptr;
	if (!MustFinishUse(Me, GS, Bomb) && TickGiveWay(Me, DeltaSeconds, Now)) return;
	TickOrder(Me, GS, Bomb, DeltaSeconds, Now);
}
