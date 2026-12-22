#include "OPBotController.h"
#include "OPPath.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPMovementComponent.h"
#include "OPGameMode.h"
#include "OPGameState.h"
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
static TArray<TWeakObjectPtr<AOPBotController>> GBots;

namespace
{
	struct FTimer { double T0; FTimer() : T0(FPlatformTime::Seconds()) {} ~FTimer() { if (FOPBotStats::bOn) FOPBotStats::AddBotMs((FPlatformTime::Seconds() - T0) * 1000.0); } };
	float MaxHear(EOPWeaponId Id) { return Id == EOPWeaponId::QuietRifle ? 2500.f : 7000.f; }
	static int32 GStuckLogged = 0;
}

void AOPBotController::InitFlags(const FString& Options)
{
	int32 L = 1;
	if (UGameplayStatics::HasOption(Options, TEXT("BotLevel"))) L = UGameplayStatics::GetIntOption(Options, TEXT("BotLevel"), 1);
	FParse::Value(FCommandLine::Get(), TEXT("OPBotLevel="), L);
	DefaultLevel = FMath::Clamp(L, 0, 2);
	int32 Rounds = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("OPBotStats="), Rounds) && Rounds > 0) { FOPBotStats::bOn = true; FOPBotStats::TargetRounds = Rounds; bStatsMode = true; }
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
	bBought = false; BuyAt = 0; bHaveOrder = false; Order = FOPOrder(); NextThinkAt = 0; bArrived = false; bGateWait = false;
	if (Ticket) { FOPNav::Get().Cancel(Ticket); Ticket = 0; }
	Path.Reset(); PathIdx = 0; StuckSecs = 0; StuckStage = 0; StuckSince = 0; bStuckLogged = false;
	Target = nullptr; bTargetVisible = false; bFightNow = false; LastSeenTime = -100; AlertUntil = 0; OnTargetTime = 0; LastEnemySeen = -100;
	BurstLeft = 0; PauseUntil = 0; bTriggerDown = false; NextShotAt = 0;
	ThrowState = 0; SharedTime = -100; HeardTime = -100; bBreachShooting = false; BreachStart = 0;
}

void AOPBotController::TurnTo(AOPCharacter* Me, float Dt, const FRotator& Desired, float DegPerSec)
{
	FRotator Cur = GetControlRotation();
	const float Dy = FMath::FindDeltaAngleDegrees(Cur.Yaw, Desired.Yaw), Dp = FMath::FindDeltaAngleDegrees(Cur.Pitch, FMath::Clamp(Desired.Pitch, -85.f, 85.f));
	const float Dist = FMath::Sqrt(Dy * Dy + Dp * Dp);
	// proportional far away, a little slower very close (no snapping), never faster than the cap
	const float Max = DegPerSec * Dt;
	float Step = FMath::Min(Dist, FMath::Max(Dist * FMath::Min(1.f, Dt * 16.f), FMath::Min(Max, Dist)) );
	Step = FMath::Min(Step, Max);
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
	const EOPTeam ST = Shooter->GetTeam();
	const double Now = Shooter->GetWorld()->GetTimeSeconds();
	const float Max = MaxHear(Id);
	for (int32 i = GBots.Num() - 1; i >= 0; --i)
	{
		AOPBotController* B = GBots[i].Get(); if (!B) { GBots.RemoveAtSwap(i); continue; }
		AOPCharacter* Me = Cast<AOPCharacter>(B->GetPawn());
		if (!Me || !Me->IsAlive() || Me->GetTeam() == ST || Me == Shooter) continue;
		const float D = FVector::Dist(Me->GetActorLocation(), Pos);
		if (D > Max || Me->IsBlind()) continue;
		const FOPLevel& L = OPLevel(B->Level);
		if (B->Rnd.FRand() > L.HearChance * (1.f - 0.5f * D / Max) + 0.2f) continue;
		const float Err = 120.f + D * 0.12f;
		const FVector Est = Pos + FVector(B->Rnd.FRandRange(-Err, Err), B->Rnd.FRandRange(-Err, Err), 0);
		B->Heard = Est; B->HeardTime = Now;
		FOPTeamBrain::Get(Me->GetTeam()).AddIntel(Est, Now, L.CallDelay, true, Shooter->GetUniqueID());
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
		FOPTeamBrain::Get(Me->GetTeam()).AddIntel(Est, Now, L.CallDelay, true, E->GetUniqueID());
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
		const EOPTeam T = C->GetTeam();
		if (T == MyTeam) Allies.Add(C); else if (T != EOPTeam::None) Enemies.Add(C);
	}
	const FOPLevel& L = OPLevel(Level);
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
			ReactUntil = Now + Rt; SeenFirstAt = Now;
			OnTargetTime = 0; bAimHead = Rnd.FRand() < L.HeadChance; NextOffsetAt = 0;
			if (FOPBotStats::bOn) { FOPBotStats::SumReact += Rt; FOPBotStats::NReact++; }
		}
		Target = Best; bTargetVisible = true; bHeadVisible = BestHead;
		LastSeenPos = Best->GetActorLocation(); LastSeenTime = Now; LastEnemySeen = Now; LastEnemyPos = LastSeenPos;
		FOPTeamBrain::Get(MyTeam).AddIntel(LastSeenPos, Now, L.CallDelay, false, Best->GetUniqueID());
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
	if (Tgt) Pt = Tgt->GetActorLocation();
	const bool bHead = bAimHead && bHeadVisible && OnTargetTime > 0.15f;
	Pt.Z += bHead ? (HH - 13.f) : 12.f;
	const FVector Eye = Me->GetEye();
	const FVector ToT = Pt - Eye; const float Dist = FMath::Max(ToT.Size(), 1.f);

	if (Now >= NextOffsetAt)
	{
		const float Spd = Tgt ? Tgt->GetVelocity().Size2D() : 0.f;
		float Err = L.BaseErr + Dist * L.ErrPerDist + Spd * L.ErrPerSpeed;
		Err = FMath::Max(L.MinErr, Err / (1.f + OnTargetTime * L.ErrDecay));
		AimOffset = FVector2D(Rnd.FRandRange(-Err, Err), Rnd.FRandRange(-Err, Err) * 0.8f);
		NextOffsetAt = Now + 0.2;
	}
	FVector2D Rc = W->GetRecoilOffset();
	FRotator Des = ToT.Rotation(); Des.Yaw += AimOffset.X - Rc.X * L.RecoilComp; Des.Pitch += AimOffset.Y - Rc.Y * L.RecoilComp;
	TurnTo(Me, Dt, Des, L.TurnSpeed * (bTriggerDown ? 0.7f : 1.f));

	const FRotator True = ToT.Rotation();
	const FVector Fwd = FRotator(GetControlRotation().Pitch + Rc.Y, GetControlRotation().Yaw + Rc.X, 0).Vector(); // where the bullet would go
	const float ErrDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Fwd, ToT / Dist), -1.f, 1.f)));
	const float Tol = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(26.f / Dist)), 0.9f, 7.f);
	if (bVis && ErrDeg < Tol * 2.2f) OnTargetTime += Dt; else OnTargetTime = FMath::Max(0.f, OnTargetTime - Dt * 2.f);
	(void)True;

	EOPWeaponId Cur = W->GetCurrent();
	if (Cur == EOPWeaponId::None) { W->SetTrigger(false); bTriggerDown = false; W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol); return; }
	const FOPWeaponStats& S = OPWeapon(Cur);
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
	bool bCanFire = bVis && Now >= ReactUntil && ErrDeg < Tol && !W->IsReloading() && Ammo > 0 && !Me->IsBlind() && V2 < StillNeeded;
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
			if (SeenFirstAt > 0) { SeenFirstAt = 0; }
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

// ---------------------------------------------------------------- movement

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
		UE_LOG(LogTemp, Display, TEXT("OPBOT stuck %.1fs bot=%s team=%d kind=%d tag=%d pos=%.0f,%.0f,%.0f cell=%d,%d '%c' walk=%d nextcell '%c' nextwalk=%d path=%d idx=%d pathFail=%d dest=%.0f,%.0f dist=%.0f trace=%s brk=%d"),
			Secs, *GetName(), (int32)Me->GetTeam(), (int32)O.Kind, O.Tag, L.X, L.Y, L.Z, X, Y, Map ? Map->GetCell(X, Y) : '?', C >= 0 ? Nav.Walk[C] : -1, Map ? Map->GetCell(NX, NY) : '?', NC >= 0 ? Nav.Walk[NC] : -1,
			Path.Num(), PathIdx, bPathFail ? 1 : 0, O.Pos.X, O.Pos.Y, FVector::Dist2D(L, O.Pos), bHit ? *GetNameSafe(H.GetComponent()) : TEXT("-"), (Map && Map->CellBreakable(NX, NY)) ? 1 : 0);
	}
}

bool AOPBotController::Follow(AOPCharacter* Me, const FOPOrder& O, float Dt, double Now)
{
	FOPNav& Nav = FOPNav::Get(); AOPMap* Map = AOPMap::Get(GetWorld());
	const FVector Loc = Me->GetActorLocation(); const EOPTeam Team = Me->GetTeam();
	const FVector Dest = O.Pos;
	if (FVector::Dist2D(Loc, Dest) < O.Radius) { Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; } return true; }
	if (Now - LastWantMove > 0.5)
	{
		if (bStuckLogged) { const double Dur = LastWantMove - StuckSince; if (FOPBotStats::bOn) { FOPBotStats::StuckMax = FMath::Max<double>(FOPBotStats::StuckMax, Dur); if (Dur > 3.0) FOPBotStats::StuckOver3++; } bStuckLogged = false; }
		StuckSecs = 0; StuckSince = Now; StuckRef = Loc; StuckStage = 0; StuckCheckAt = Now + 0.3;
	}
	LastWantMove = Now;
	// holding a spot that a mate is standing on: close enough counts as arrived (no endless pushing)
	if (O.Kind == EOPOrderKind::Hold && StuckSecs > 0.8f && FVector::Dist2D(Loc, Dest) < 260.f) { Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; } return true; }

	// ---- path requests (queued, answered within the frame budget); the old path stays in use meanwhile
	const bool bFar = FVector::Dist2D(PathDest, Dest) > 150.f;
	if (Ticket == 0 && (Path.Num() == 0 || bFar || Now >= PathAt))
	{
		Ticket = Nav.Submit(Loc, Dest, (int32)Team, O.bCrowd ? (OPPF_CostMaps) : (OPPF_CostMaps));
		PathDest = Dest; PathAt = Now + Rnd.FRandRange(2.5f, 4.f); PathAskedAt = Now;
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
		if (bPathFail) { static int32 NLog = 0; if (NLog++ < 10) UE_LOG(LogTemp, Display, TEXT("OPBOT unreachable order kind=%d tag=%d from %.0f,%.0f to %.0f,%.0f"), (int32)O.Kind, O.Tag, Loc.X, Loc.Y, Dest.X, Dest.Y); return true; }
		return false; // waiting for the first answer
	}
	const FVector F(Loc.X, Loc.Y, 0.f);
	while (PathIdx < Path.Num() - 1 && FVector::DistSquared2D(F, Path[PathIdx]) < 75.f * 75.f) PathIdx++;
	FVector Dir = (Path[PathIdx] - F); Dir.Z = 0; Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero()) Dir = (Dest - Loc).GetSafeNormal2D();
	FVector Sep = FVector::ZeroVector;
	for (auto& AW : Allies)
		if (AOPCharacter* A = AW.Get())
		{
			FVector Dv = Loc - A->GetActorLocation(); Dv.Z = 0; const float Ln = Dv.Size();
			if (Ln > 1.f && Ln < 100.f && FMath::Abs(A->GetActorLocation().Z - Loc.Z) < 150.f) Sep += (Dv / Ln) * (1.f - Ln / 100.f);
		}
	FVector Move = (Dir + Sep * 0.5f).GetSafeNormal2D();
	if (Move.IsNearlyZero()) Move = Dir;
	// stuck recovery: side step
	if (Now < AvoidUntil) { const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector); Move = (Dir * 0.4f + Side * (StuckStage % 2 ? 1.f : -1.f)).GetSafeNormal2D(); }
	MoveDir = Dir;
	// corners: walk silently when a turn is close and the plan asks for clearing
	bool bWalk = false;
	if (O.bClear && PathIdx < Path.Num() - 1 && Now - LastEnemySeen > 0.f)
	{
		const FVector A = (Path[PathIdx] - F).GetSafeNormal2D(), B = (Path[PathIdx + 1] - Path[PathIdx]).GetSafeNormal2D();
		if (FVector::Dist2D(F, Path[PathIdx]) < 260.f && FVector::DotProduct(A, B) < 0.75f && FVector::Dist2D(Loc, Dest) > 600.f) bWalk = true;
	}
	if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(bWalk || !O.bRun);
	Me->AddMovementInput(Move, 1.f);

	// ---- progress watch
	if (Now >= StuckCheckAt)
	{
		StuckCheckAt = Now + 0.3;
		if (FVector::Dist2D(Loc, StuckRef) > 30.f)
		{
			if (bStuckLogged) { const double Dur = Now - StuckSince; if (FOPBotStats::bOn) { FOPBotStats::StuckMax = FMath::Max<double>(FOPBotStats::StuckMax, Dur); if (Dur > 3.0) FOPBotStats::StuckOver3++; } bStuckLogged = false; }
			StuckRef = Loc; StuckSince = Now; StuckStage = 0; StuckSecs = 0;
		}
		else StuckSecs = (float)(Now - StuckSince);
		if (StuckSecs > 0.8f && StuckStage == 0)
		{
			StuckStage = 1; Me->Jump(); AvoidUntil = Now + 0.5;
		}
		else if (StuckSecs > 1.5f && StuckStage == 1)
		{
			StuckStage = 2;
			// make the cell ahead expensive and ask again
			const int32 Cc = Nav.CellOf(Loc + Dir * 100.f); if (Cc >= 0) Nav.AddDanger((int32)Team, Cc, 1, 255);
			Path.Reset(); if (Ticket) { Nav.Cancel(Ticket); Ticket = 0; } PathAt = 0; AvoidUntil = Now + 0.5;
		}
		else if (StuckSecs > 2.4f && StuckStage == 2)
		{
			StuckStage = 3; bStuckLogged = true;
			OnStuck(Me, O, Now, StuckSecs);
			{
				FHitResult SH; FCollisionQueryParams SQ(NAME_None, false, Me);
				const float HHc = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				if (GetWorld()->SweepSingleByChannel(SH, Loc, Loc + Dir * 80.f, FQuat::Identity, Me->GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(34.f, HHc - 2.f), SQ) && !Cast<AOPCharacter>(SH.GetActor()))
				{
					Nav.BlockCell(Nav.CellOf(SH.ImpactPoint + Dir * 40.f));
					int32 Self = Nav.CellOf(Loc); if (Self >= 0 && (Nav.Walk[Self] & 1)) { /* keep own cell */ }
				}
				else AvoidUntil = Now + 0.8; // blocked by a mate: give way
			}
			int32 NX = 0, NY = 0;
			if (Map && Map->WorldToCell(Loc + Dir * 100.f, NX, NY) && Map->CellBreakable(NX, NY)) { bBreachShooting = true; BreachStart = Now; }
			bHaveOrder = false; NextThinkAt = Now + 0.1; Path.Reset();
		}
	}
	return false;
}

// ---------------------------------------------------------------- main tick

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
	if (!Me->IsAlive()) { if (Me->Weapon && bTriggerDown) { Me->Weapon->SetTrigger(false); bTriggerDown = false; } return; }
	const EOPRoundPhase Ph = GS->Phase;
	const EOPTeam MyTeam = PS->Team;
	FOPTeamBrain& Brain = FOPTeamBrain::Get(MyTeam);
	Brain.Update(World, GS, Now);
	Nav.PumpOncePerFrame(0.0002);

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
		if (bTriggerDown && Me->Weapon) { Me->Weapon->SetTrigger(false); bTriggerDown = false; }
		Me->SetUsing(false);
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
	const FOPLevel& L = OPLevel(Level);
	UOPWeaponComponent* W = Me->Weapon;

	if (Now >= NextPerceiveAt)
	{
		NextPerceiveAt = Now + L.PerceiveEvery + Rnd.FRandRange(-0.01f, 0.02f);
		Perceive(Me, GS, Now);
		if (Now >= NextListenAt) { NextListenAt = Now + 0.25; Listen(Me, Now); }
	}
	Maintain(Me, Now);

	bFightNow = Target.IsValid() && Target->IsAlive() && (bTargetVisible || (Now - LastSeenTime) < 0.3) && !Me->IsBlind();

	// ---- order
	if (!bHaveOrder || Now >= NextThinkAt)
	{
		NextThinkAt = Now + 0.25 + Rnd.FRandRange(0.f, 0.1f);
		FOPOrder N = Brain.Think(this, Me, Now);
		if (N.Kind == EOPOrderKind::None) { bHaveOrder = false; }
		else
		{
			const bool bNew = !bHaveOrder || N.Kind != Order.Kind || N.Tag != Order.Tag || FVector::DistSquared2D(N.Pos, Order.Pos) > 60.f * 60.f;
			if (N.ThrowItem && ThrowState == 0 && Now >= NextThrowTry && W && ((N.ThrowItem == 1 && W->Smokes > 0) || (N.ThrowItem == 2 && W->Flashes > 0)))
			{
				ThrowItem = N.ThrowItem == 1 ? EOPItem::Smoke : EOPItem::Flash; ThrowState = 1; ThrowAt = Now; ThrowRot = FRotator::ZeroRotator; ThrowGiveUp = Now + 3.5;
				ThrowAimW = N.ThrowAim; ThrowLane = N.ThrowLane; ThrowSite = N.ThrowSite;
			}
			Order = N; bHaveOrder = true; if (bNew) { OrderSince = Now; bArrived = false; }
		}
	}

	// ---- throwing sequence (aim, draw, release)
	if (ThrowState != 0 && W)
	{
		if (bFightNow || Now > ThrowGiveUp) { if (ThrowState == 2) W->SetTrigger(false); ThrowState = 0; W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol); }
		else
		{
			FRotator R;
			if (ThrowState == 1)
			{
				bool bOk = false; const FVector E0 = Me->GetEye();
				for (float F : { 1.f, 0.85f, 0.7f, 0.55f, 0.4f })
				{
					const FVector A = E0 + (ThrowAimW - E0) * FVector(F, F, 1.f);
					if (SolveThrow(Me, A, R)) { bOk = true; break; }
				}
				static int32 NTh = 0; if (!bOk && NTh++ < 12) UE_LOG(LogTemp, Display, TEXT("OPBOT throw impossible item=%d from %.0f,%.0f to %.0f,%.0f"), (int32)ThrowItem, Me->GetActorLocation().X, Me->GetActorLocation().Y, ThrowAimW.X, ThrowAimW.Y);
				if (!bOk) { ThrowState = 0; NextThrowTry = Now + 0.9; }
				else { ThrowRot = R; W->SelectSlot(ThrowItem == EOPItem::Smoke ? EOPSlot::Smoke : EOPSlot::Flash); ThrowState = 2; ThrowAt = Now + 0.7; }
			}
			if (ThrowState == 2)
			{
				TurnTo(Me, DeltaSeconds, ThrowRot, 600.f);
				const float Er = FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw, ThrowRot.Yaw)) + FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Pitch, ThrowRot.Pitch));
				if (Now >= ThrowAt && Er < 2.5f && Me->GetVelocity().Size2D() < 60.f) { W->SetTrigger(true); ThrowState = 3; ThrowAt = Now + 0.15; }
				else Me->AddMovementInput(-Me->GetVelocity().GetSafeNormal2D(), 1.f);
			}
			else if (ThrowState == 3 && Now >= ThrowAt)
			{
				W->SetTrigger(false); ThrowState = 0;
				{ FOPTeamBrain& TB = FOPTeamBrain::Get(MyTeam); if (ThrowLane >= 0 && ThrowSite >= 0 && ThrowSite < 2 && ThrowLane < 4) { (ThrowItem == EOPItem::Smoke ? TB.bLaneSmoked : TB.bFlashed)[ThrowSite][ThrowLane] = true; TB.PushAt = FMath::Max(TB.PushAt, Now + (ThrowItem == EOPItem::Smoke ? 1.0 : 2.2)); } }
				if (FOPBotStats::bOn) { if (ThrowItem == EOPItem::Smoke) FOPBotStats::SmokesThrown++; else FOPBotStats::FlashesThrown++; }
				W->SelectSlot(W->Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
			}
			if (ThrowState != 0) return;
		}
	}

	if (bFightNow)
	{
		if (UseSet) { const bool bKeep = Order.Kind == EOPOrderKind::Defuse && Ph == EOPRoundPhase::Planted && false; if (!bKeep) { Me->SetUsing(false); UseSet = false; } }
		bBreachShooting = false;
		Fight(Me, DeltaSeconds, Now);
		return;
	}
	if (bTriggerDown && W && !bBreachShooting) { W->SetTrigger(false); bTriggerDown = false; }
	if (W && W->IsScoped() && !bTargetVisible) W->SetScope(false);
	if (Target.IsValid() && !Target->IsAlive()) Target = nullptr;

	// ---- moving and holding
	FRotator LookRot = GetControlRotation();
	const FVector Eye = Me->GetEye();
	AOPGameMode* GM = World->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	bool bWantUse = false;
	if (!bHaveOrder)
	{
		if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(true);
	}
	else
	{
		const bool bArr = Follow(Me, Order, DeltaSeconds, Now);
		if (bArr && !bArrived) { bArrived = true; ArrivedAt = Now; }
		if (!bArr) bArrived = false;
		if (Order.Kind == EOPOrderKind::Hold || bArr)
		{
			if (UOPMovementComponent* MC = Me->GetOPMove()) MC->SetWalk(true);
			if (!bArr && Order.Radius > 3000.f) { const FVector V = Me->GetVelocity(); if (V.Size2D() > 60.f) Me->AddMovementInput(-V.GetSafeNormal2D(), 1.f); }
		}
		// where to look
		FVector LookAt = FVector::ZeroVector;
		if (Now - HeardTime < 2.5 && (bArr || Order.Kind == EOPOrderKind::Hold)) LookAt = Heard;
		else if (Now < SharedTime + 2.0 && Now >= SharedTime && (bArr || Order.Kind == EOPOrderKind::Hold)) LookAt = SharedPos;
		else if (!Order.Look.IsNearlyZero() && (bArr || Order.Kind == EOPOrderKind::Hold || FVector::Dist2D(Me->GetActorLocation(), Order.Look) < 2600.f)) LookAt = Order.Look;
		if (!LookAt.IsNearlyZero())
		{
			const FVector P(LookAt.X, LookAt.Y, LookAt.Z + 150.f);
			LookRot = (P - Eye).Rotation();
		}
		else if (Now < AlertUntil) { LookRot = (AlertPos - Eye).Rotation(); LookRot.Pitch = 0; }
		else if (Path.Num() > 0)
		{
			const int32 K = FMath::Min(PathIdx + 1, Path.Num() - 1);
			const FVector P(Path[K].X, Path[K].Y, Path[K].Z + 150.f);
			LookRot = (P - Eye).Rotation(); LookRot.Pitch = FMath::Clamp(LookRot.Pitch, -20.f, 20.f);
		}
		else { LookRot = MoveDir.Rotation(); LookRot.Pitch = 0; }

		if (bArr && Order.Kind == EOPOrderKind::Plant && Me->bHasBomb && Ph == EOPRoundPhase::Live) bWantUse = true;
		if (bArr && Order.Kind == EOPOrderKind::Defuse && Ph == EOPRoundPhase::Planted && Bomb)
		{
			const bool bCritical = (Bomb->ExplodeAt - GS->GetServerWorldTimeSeconds()) < 8.5;
			bWantUse = bCritical || Now - LastEnemySeen > 1.3;
		}
		// shortcut: open a breakable wall with a charge or by shooting it
		if (bArr && Order.Kind == EOPOrderKind::Breach && W)
		{
			if (!bBreachShooting) { bBreachShooting = true; BreachStart = Now; if (FOPBotStats::bOn) FOPBotStats::Breaches++; }
			const FRotator R = (Order.Look - Eye).Rotation(); TurnTo(Me, DeltaSeconds, R, L.TurnSpeed);
			LookRot = GetControlRotation();
			const float Er = FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw, R.Yaw)) + FMath::Abs(FMath::FindDeltaAngleDegrees(GetControlRotation().Pitch, R.Pitch));
			if (W->Charges > 0)
			{
				if (W->GetSlot() != EOPSlot::Charge) W->SelectSlot(EOPSlot::Charge);
				else if (Er < 3.f && Now - BreachStart > 1.0) { W->SetTrigger(true); bTriggerDown = true; }
			}
			else if (Er < 3.f && W->GetCurrent() != EOPWeaponId::None)
			{
				const bool bOn = FMath::Fmod(Now - BreachStart, 1.2) < 0.6; W->SetTrigger(bOn); bTriggerDown = bOn;
				if (W->GetAmmo() <= 0) W->Reload();
			}
			return;
		}
		else if (bBreachShooting && Order.Kind != EOPOrderKind::Breach) { bBreachShooting = false; if (bTriggerDown && W) { W->SetTrigger(false); bTriggerDown = false; } }
		if (bBreachShooting && Order.Kind != EOPOrderKind::Breach && Now - BreachStart < 3.0 && W)
		{
			// stuck against a breakable: shoot it
			W->SetTrigger(FMath::Fmod(Now - BreachStart, 1.0) < 0.5); bTriggerDown = true;
		}
		else if (bBreachShooting && Order.Kind != EOPOrderKind::Breach) { bBreachShooting = false; if (W) { W->SetTrigger(false); bTriggerDown = false; } }
	}
	if (bWantUse != UseSet) { Me->SetUsing(bWantUse); UseSet = bWantUse; }
	if (Ph == EOPRoundPhase::Planted && Order.Kind == EOPOrderKind::Plant) { Me->SetUsing(false); UseSet = false; }

	TurnTo(Me, DeltaSeconds, LookRot, L.TurnSpeed * 0.8f);
}
