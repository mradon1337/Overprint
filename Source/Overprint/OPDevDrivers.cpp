// Unattended drivers of the local player, not part of the game (dev builds only): -OPQuitAfter, -OPShots / -OPWatch, -OPKillProbe,
// -OPAuto (plays by itself, logs OPNET), -OPUseTest, and the host side of -OPNetLog.
#include "OPPlayerController.h"

#if !UE_BUILD_SHIPPING
#include "OPBomb.h"
#include "OPBreakable.h"
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPLagCompComponent.h"
#include "OPMap.h"
#include "OPMovementComponent.h"
#include "OPWeaponComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void OPRangeTestTick(AOPPlayerController* PC);   // OPRangeTest.cpp
void OPRecoilWallTick(AOPPlayerController* PC);   // OPRecoilDev.cpp

// Unattended test: -OPShots=<seconds between screenshots> [-OPWatch] (die at round start and watch the bots)
void AOPPlayerController::TickDevTest(float DeltaTime)
{
	OPRecoilWallTick(this);
	OPRangeTestTick(this);
	{
		static float QuitAfter = -1.f; static double Start = 0; static bool bDone = false;
		if (QuitAfter < 0.f) { QuitAfter = 0.f; FParse::Value(FCommandLine::Get(), TEXT("OPQuitAfter="), QuitAfter); Start = FPlatformTime::Seconds(); }
		if (QuitAfter > 0.f && !bDone && FPlatformTime::Seconds() - Start > QuitAfter) { bDone = true; UE_LOG(LogTemp, Display, TEXT("OPTEST quitting")); ConsoleCommand(TEXT("quit")); }
	}
	static float Every = -1.f; static bool bWatch = false; static double Next = 0; static int32 N = 0;
	if (Every < 0.f) { Every = 0.f; FParse::Value(FCommandLine::Get(), TEXT("OPShots="), Every); bWatch = FParse::Param(FCommandLine::Get(), TEXT("OPWatch")); }
	if (Every <= 0.f) return;
	const double T = FPlatformTime::Seconds();
	if (Next == 0) Next = T + Every;
	AOPCharacter* Me = GetOPChar();
	const AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (bWatch && HasAuthority() && Me && Me->IsAlive() && GS && GS->Phase == EOPRoundPhase::Live) Me->ServerDamage(1000.f, nullptr, EOPWeaponId::None, false);
	{	// -OPKillProbe: kill bots at fixed times after the live phase starts and log markers (to match them with new PSO lines)
		static double Live0 = 0; static int32 Step = 0; static const bool bProbe = FParse::Param(FCommandLine::Get(), TEXT("OPKillProbe"));
		if (bProbe && HasAuthority() && GS && GS->Phase == EOPRoundPhase::Live)
		{
			if (Live0 == 0) Live0 = T;
			static const float At[] = { 6.f, 14.f, 20.f };
			if (Step < 3 && T - Live0 > At[Step])
			{
				AOPCharacter* Victim = nullptr; AOPCharacter* Killer = nullptr;
				for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
					if (*It != Me && It->IsAlive()) { if (!Victim) Victim = *It; else if (!Killer && It->GetTeam() != Victim->GetTeam()) Killer = *It; }
				if (Victim) { UE_LOG(LogTemp, Display, TEXT("OPPROBE kill %d (%s) killer %d"), Step, Step == 1 ? TEXT("head") : TEXT("body"), Killer ? 1 : 0); Victim->ServerDamage(1000.f, Killer ? Killer->GetController() : nullptr, Step == 1 ? EOPWeaponId::Sniper : EOPWeaponId::HeavyRifle, Step == 1); }
				++Step;
			}
		}
	}
	if (T < Next) return;
	Next = T + Every;
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/%s_%03d.png"), GetNetMode() == NM_Client ? TEXT("client") : TEXT("host"), N++), true, false);
	UE_LOG(LogTemp, Display, TEXT("OPTEST shot %d phase %d round %d score %d:%d left %.0f dt %.2f ms chars %d"), N - 1, GS ? (int32)GS->Phase : -1, GS ? GS->Round : -1,
		GS ? GS->ScoreAttack : 0, GS ? GS->ScoreDefend : 0, GS ? GS->GetTimeLeft() : 0.f, DeltaTime * 1000.f, GS ? GS->PlayerArray.Num() : 0);
}

// -OPAuto: unattended player for network tests. Same input path as the keyboard: AddMovementInput / Jump / Crouch, SetTrigger, ServerBuy.
void AOPPlayerController::TickAuto(float DeltaTime)
{
	static int32 Flag = -1;
	if (Flag < 0) Flag = FParse::Param(FCommandLine::Get(), TEXT("OPAuto")) ? 1 : 0;
	bAutoOn = (Flag == 1);
	if (!bAutoOn) return;
	UWorld* W = GetWorld();
	const double Now = W->GetTimeSeconds();
	AOPCharacter* Me = GetOPChar();
	AOPGameState* GS = W->GetGameState<AOPGameState>();
	AOPPlayerState* MyPS = GetPlayerState<AOPPlayerState>();
	AutoMove = FVector::ZeroVector; bAutoJump = false; bAutoCrouch = false;

	// ---- jitter of remote players (rendered mesh root, frame to frame)
	++AutoFrames; AutoMaxDt = FMath::Max(AutoMaxDt, DeltaTime);
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* C = *It;
		if (C == Me || !C->IsAlive() || !C->VisualRoot) continue;
		// sampled like a 60 Hz display: movement per 1/60 s window, jitter = change of that movement between windows (real motion changes it by < 1 cm)
		FAutoJit& J = AutoJit.FindOrAdd(C);
		const FVector P = C->VisualRoot->GetComponentLocation();
		if (!J.bInit) { J.Prev = P; J.bInit = true; J.Acc = 0.f; J.bHaveDisp = false; continue; }
		J.Acc += AutoPrevDt; // positions are written after this tick (post physics): they belong to the previous frame
		if (J.Acc < 1.f / 60.f) continue;
		const float Win = J.Acc; J.Acc = 0.f;
		const float Disp = (float)FVector::Dist(P, J.Prev) * (1.f / 60.f) / Win; // normalised to a 1/60 s window
		const bool bTele = FVector::Dist(P, J.Prev) > 150.f;
		J.Prev = P;
		if (bTele || Win > 0.03f) { J.bHaveDisp = false; continue; }   // frame hitches (screenshots, loading) are not network jitter
		AutoJitJump = FMath::Max(AutoJitJump, Disp - 650.f / 60.f);
		if (J.bHaveDisp) AutoJitDev = FMath::Max(AutoJitDev, FMath::Abs(Disp - J.PrevDisp));
		if (J.bHaveDisp && Disp < 0.05f && J.PrevDisp > 3.f) ++AutoStalls;
		{
			static const bool bJL = FParse::Param(FCommandLine::Get(), TEXT("OPJitLog"));
			if (bJL && (Disp > 0.5f || J.PrevDisp > 0.5f)) UE_LOG(LogTemp, Display, TEXT("OPNET jit %s t=%.3f win=%.1fms disp=%.2f prev=%.2f"), *C->GetName(), Now, Win * 1000.f, Disp, J.PrevDisp);
		}
		J.PrevDisp = Disp; J.bHaveDisp = true;
	}

	AutoPrevDt = DeltaTime;

	// ---- 1 Hz stats
	if (Now - AutoStatT >= 1.0)
	{
		AutoStatT = Now;
		int32 Corr = 0; float MaxCorr = 0.f;
		if (Me) if (UOPMovementComponent* Mv = Me->GetOPMove()) { Corr = Mv->DbgCorrections; MaxCorr = Mv->DbgMaxCorr; Mv->DbgCorrections = 0; Mv->DbgMaxCorr = 0.f; }
		UE_LOG(LogTemp, Display, TEXT("OPNET stats snapGapAvg=%.1f snapGapMax=%.0f t=%.1f ping=%.0f corr=%d maxCorr=%.1f jitJump=%.1f jitDev=%.1f stalls=%d fps=%.0f maxDtMs=%.0f phase=%d round=%d money=%d alive=%d"),
			UOPLagCompComponent::DbgGapN ? UOPLagCompComponent::DbgGapSum / UOPLagCompComponent::DbgGapN : 0.0, UOPLagCompComponent::DbgGapMax, Now, MyPS ? MyPS->GetPingInMilliseconds() : -1.f, Corr, MaxCorr, FMath::Max(0.f, AutoJitJump), AutoJitDev, AutoStalls,
			AutoFrames / FMath::Max(0.001, 1.0), AutoMaxDt * 1000.f, GS ? (int32)GS->Phase : -1, GS ? GS->Round : -1, MyPS ? MyPS->Money : -1, Me && Me->IsAlive() ? 1 : 0);
		UOPLagCompComponent::DbgGapSum = 0; UOPLagCompComponent::DbgGapMax = 0; UOPLagCompComponent::DbgGapN = 0;
		AutoJitJump = 0.f; AutoJitDev = 0.f; AutoStalls = 0; AutoFrames = 0; AutoMaxDt = 0.f;
	}

	if (!Me || !Me->IsAlive() || !GS || !MyPS || bMenu || !Me->Weapon)
	{
		if (Me && Me->Weapon) Me->Weapon->SetTrigger(false);
		return;
	}
	UOPWeaponComponent* Wp = Me->Weapon;

	// ---- buy
	if ((GS->Phase == EOPRoundPhase::Buy || GS->Phase == EOPRoundPhase::Live) && Wp->Primary == EOPWeaponId::None && Now >= AutoBuyAt)
	{
		AutoBuyAt = Now + 0.5;
		if (MyPS->Money >= OPItemPrice(EOPItem::HeavyRifle)) ServerBuy(EOPItem::HeavyRifle);
		else if (MyPS->Money >= OPItemPrice(EOPItem::SMG)) ServerBuy(EOPItem::SMG);
	}

	// ---- target: nearest living enemy (rendered position), and nearest visible one for aiming
	const EOPTeam MyTeam = MyPS->Team;
	const FVector Eye = Me->GetEye();
	AOPCharacter* Near = nullptr; float NearD = BIG_NUMBER;
	AOPCharacter* Vis = nullptr; float VisD = BIG_NUMBER; FVector VisPos = FVector::ZeroVector;
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* C = *It;
		if (C == Me || !C->IsAlive() || !C->VisualRoot || MyTeam == EOPTeam::None || C->GetTeam() == MyTeam || C->GetTeam() == EOPTeam::None) continue;
		const float HH = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Centre = C->VisualRoot->GetComponentLocation() + C->VisualRoot->GetComponentRotation().RotateVector(FOPHitShapes::Make(HH).BodyCenter);
		const float D = (float)FVector::Dist(Eye, Centre);
		if (D < NearD) { NearD = D; Near = C; }
		if (D < VisD)
		{
			FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(OPAutoLos), true, Me);
			bool bBlocked = W->LineTraceSingleByChannel(H, Eye, Centre, OP_TRACE_SHOT, Q);
			if (!bBlocked)
				if (const AOPMap* Map = AOPMap::Get(W))
					for (AOPBreakable* B : Map->GetBreakables()) { FVector Hit; if (B && B->LineHit(Eye, Centre, 0.0, Hit)) { bBlocked = true; break; } }
			if (!bBlocked) { VisD = D; Vis = C; VisPos = Centre; }
		}
	}

	// -OPUseTest: go to the bomb site (with the bomb) or to the planted bomb, holding the use key all the way (must not stop us), then
	// hold, let go for half a second and hold again, pushing sideways and clicking all the time (must not move or shoot while holding)
	if (FParse::Param(FCommandLine::Get(), TEXT("OPUseTest")))
	{
		static double Arrived = -1, NextLog = 0, NextClick = 0;
		const int32 Mode = Me->UseModeHere();
		bool bHold = true;
		if (Mode == 0)
		{
			Arrived = -1;
			AOPMap* M = AOPMap::Get(W);
			FVector Goal = Me->GetActorLocation();
			if (M && Me->bHasBomb && GS->Phase == EOPRoundPhase::Live) Goal = M->GetBombsiteCenter(0);
			else if (MyPS->Team == EOPTeam::Defend && GS->Phase == EOPRoundPhase::Planted)
				for (TActorIterator<AOPBomb> It(W); It; ++It) Goal = It->GetActorLocation();
			const FVector From(Me->GetActorLocation().X, Me->GetActorLocation().Y, 0.f), To(Goal.X, Goal.Y, 0.f);
			if (M && FVector::Dist2D(From, To) > 60.f)
			{
				if (AutoPath.Num() == 0 || Now >= AutoRepathAt)
				{
					AutoPath.Reset();
					if (!M->FindPath(From, To, AutoPath) || AutoPath.Num() == 0) { AutoPath.Reset(); AutoPath.Add(To); }
					AutoPathIdx = 0; AutoRepathAt = Now + 1.0;
				}
				while (AutoPathIdx < AutoPath.Num() - 1 && FVector::DistSquared2D(From, AutoPath[AutoPathIdx]) < 70.f * 70.f) ++AutoPathIdx;
				AutoMove = (AutoPath[AutoPathIdx] - From).GetSafeNormal2D();
			}
		}
		else
		{
			if (Arrived < 0) Arrived = Now;
			const double T = Now - Arrived;
			bHold = !(T > 1.5 && T < 2.0);
			AutoMove = FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y) * ((int32)(T * 2.0) % 2 ? 0.3f : -0.3f);
			if (Now >= NextClick) { NextClick = Now + 0.3; Wp->SetTrigger(true); Wp->SetTrigger(false); }
		}
		if (bHold != Me->bWantsUse) Me->SetUsing(bHold);
		if (Now >= NextLog)
		{
			NextLog = Now + 0.25;
			UE_LOG(LogTemp, Display, TEXT("OPUSETEST t=%.2f mode=%d key=%d stand=%d speed=%.0f ammo=%d progress=%.2f"), Now, Mode, Me->bWantsUse ? 1 : 0, Me->GetOPMove()->bUseHold ? 1 : 0,
				Me->GetVelocity().Size2D(), Wp->GetAmmo(), GS->UseProgress);
		}
		return;
	}

	// ---- aim and fire
	if (Vis)
	{
		SetControlRotation((VisPos - Eye).Rotation());
		Wp->SetTrigger(true);
	}
	else Wp->SetTrigger(false);

	// ---- movement
	const FVector Loc = Me->GetActorLocation();
	const FRotator YawR(0.f, GetControlRotation().Yaw, 0.f);
	if (Vis)
	{
		if (Now >= AutoStrafeUntil)
		{
			AutoStrafeUntil = Now + 0.5;
			const float R = FMath::FRand();
			AutoStrafe = R < 0.15f ? 0.f : (AutoStrafe >= 0.f ? -1.f : 1.f);
		}
		const FVector Fwd = YawR.Vector(), Right = FRotationMatrix(YawR).GetUnitAxis(EAxis::Y);
		AutoMove = Right * AutoStrafe + (VisD > 1200.f ? Fwd : FVector::ZeroVector);
		if (Now >= AutoCrouchAt) { AutoCrouchAt = Now + FMath::FRandRange(6.f, 10.f); AutoCrouchUntil = Now + 1.2; }
	}
	else if (Near)
	{
		const FVector F(Loc.X, Loc.Y, 0.f), T(Near->GetActorLocation().X, Near->GetActorLocation().Y, 0.f);
		AOPMap* M = AOPMap::Get(W);
		if (AutoPath.Num() == 0 || Now >= AutoRepathAt)
		{
			AutoPath.Reset();
			if (!M || !M->FindPath(F, T, AutoPath) || AutoPath.Num() == 0) { AutoPath.Reset(); AutoPath.Add(T); }
			AutoPathIdx = 0; AutoRepathAt = Now + 1.0;
		}
		while (AutoPathIdx < AutoPath.Num() - 1 && FVector::DistSquared2D(F, AutoPath[AutoPathIdx]) < 70.f * 70.f) ++AutoPathIdx;
		AutoMove = (AutoPath[AutoPathIdx] - F).GetSafeNormal2D();
		// stuck: jump
		if (FVector::DistSquared2D(Loc, AutoStuckRef) > 30.f * 30.f) { AutoStuckRef = Loc; AutoStuckT = Now; }
		else if (Now - AutoStuckT > 0.7) { AutoStuckT = Now; AutoJumpUntil = Now + 0.15; }
	}
	if (Now >= AutoJumpAt) { AutoJumpAt = Now + FMath::FRandRange(3.f, 6.f); AutoJumpUntil = Now + 0.15; }
	bAutoJump = Now < AutoJumpUntil;
	bAutoCrouch = Now < AutoCrouchUntil;
}

// -OPNetLog / -OPAuto on the listen host: fps and how evenly remote human players move on this screen (frames without movement while they run).
void OPTickHostStats(UWorld* W, float DeltaTime)
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPNetLog")) || FParse::Param(FCommandLine::Get(), TEXT("OPAuto"));
	if (!bOn || !W || W->GetNetMode() != NM_ListenServer) return;
	static TMap<TWeakObjectPtr<AOPCharacter>, FVector> Prev;
	static double Next = 0, T = 0; static int32 Frames = 0, Moving = 0, Still = 0; static float MaxStep = 0.f;
	++Frames; T += DeltaTime;
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* C = *It;
		if (C->IsLocallyControlled() || C->GetRemoteRole() != ROLE_AutonomousProxy || !C->IsAlive() || !C->VisualRoot) continue;
		const FVector P = C->VisualRoot->GetComponentLocation();
		if (const FVector* Old = Prev.Find(C))
		{
			const float Speed = (float)C->GetVelocity().Size2D(), D = (float)FVector::Dist2D(P, *Old);
			if (Speed > 300.f && D < 150.f) { ++Moving; if (D < 0.01f) ++Still; MaxStep = FMath::Max(MaxStep, D / FMath::Max(1.f, Speed * DeltaTime)); }
		}
		Prev.Add(C, P);
	}
	if (W->GetTimeSeconds() >= Next)
	{
		Next = W->GetTimeSeconds() + 1.0;
		UE_LOG(LogTemp, Display, TEXT("OPNET host fps=%.0f remoteMovingFrames=%d still=%d maxStepRatio=%.1f"), T > 0 ? Frames / T : 0.0, Moving, Still, MaxStep);
		T = 0; Frames = Moving = Still = 0; MaxStep = 0.f;
	}
}
#endif
