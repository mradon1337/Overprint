#include "OPPlayerController.h"
#include "OPView.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPMovementComponent.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "Components/InputComponent.h"
#include "OPHUD.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPSettings.h"
#include "OPSound.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/GameUserSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/GameViewportClient.h"
#include "Components/CapsuleComponent.h"
#include "OPLagCompComponent.h"
#include "OPLoading.h"
#include "OPBench.h"
#include "OPBomb.h"
#include "Overprint.h"

AOPPlayerController::AOPPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bAutoManageActiveCameraTarget = true;
	bShowMouseCursor = false;
	GConfig->GetString(TEXT("Overprint"), TEXT("LastIp"), IpText, GGameUserSettingsIni);
}

void AOPPlayerController::ApplyCVars()
{
	auto Set = [](const TCHAR* Name, int32 V)
	{
		if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(Name)) CV->Set(V, ECVF_SetByConsole);
	};
	Set(TEXT("r.MotionBlurQuality"), 0);
	Set(TEXT("r.LensFlareQuality"), 0);
	Set(TEXT("r.AmbientOcclusionLevels"), 0);
}

void AOPPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		static bool bDone = false;
		if (!bDone) { bDone = true; ApplyCVars(); }
		OPApplyAll(GetWorld());
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
		OPWarmUpSounds(); // build all sounds before the first shot
	}
}

void AOPPlayerController::TickSounds()
{
	const AOPGameState* G = GetWorld() ? GetWorld()->GetGameState<AOPGameState>() : nullptr;
	if (!G) return;
	const EOPRoundPhase P = G->Phase;
	if (!bSndInit) { bSndInit = true; SndPhase = P; return; } // joining: no sounds for the state that already exists
	if (P == SndPhase) return;
	const EOPRoundPhase Old = SndPhase;
	SndPhase = P;
	if (P == EOPRoundPhase::Live && Old == EOPRoundPhase::Buy) OPPlaySound2D(this, EOPSound::RoundStart);
	else if (P == EOPRoundPhase::Planted) OPPlaySound2D(this, EOPSound::BombPlanted);
	else if (P == EOPRoundPhase::RoundEnd)
	{
		if (Old == EOPRoundPhase::Planted && G->LastWinner == EOPTeam::Defend) OPPlaySound2D(this, EOPSound::Defused);
		const AOPPlayerState* PS = GetPlayerState<AOPPlayerState>();
		if (PS && PS->Team != EOPTeam::None) OPPlaySound2D(this, PS->Team == G->LastWinner ? EOPSound::RoundWin : EOPSound::RoundLose);
	}
}

void AOPPlayerController::PawnLeavingGame()
{
	if (UWorld* W = GetWorld())
		if (AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>()) GM->OnPawnLeaving(Cast<AOPCharacter>(GetPawn()));
	Super::PawnLeavingGame();
}

void AOPPlayerController::SaveSettings()
{
	GConfig->SetString(TEXT("Overprint"), TEXT("LastIp"), *IpText, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

AOPCharacter* AOPPlayerController::GetOPChar() const { return Cast<AOPCharacter>(GetPawn()); }

AOPCharacter* AOPPlayerController::GetViewChar() const
{
	if (AOPCharacter* C = Cast<AOPCharacter>(GetPawn())) { if (C->IsAlive()) return C; }
	return SpecTarget.Get() ? SpecTarget.Get() : GetOPChar();
}

void AOPPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindAxisKey(EKeys::MouseX, this, &AOPPlayerController::MouseX);
		InputComponent->BindAxisKey(EKeys::MouseY, this, &AOPPlayerController::MouseY);
	}
}

void AOPPlayerController::MouseX(float V)
{
	if (bMenu || V == 0.f || OPLoading::IsActive(GetWorld())) return;
	if (bBuyMenu) { Wheel.Move(V, 0.f); return; }   // the mouse steers the wheel, the view stays where it is
	AOPCharacter* C = GetOPChar();
	const float Mul = (C && C->Weapon && C->Weapon->IsScoped()) ? OPS().ScopeMul : 1.f;
	FRotator R = GetControlRotation();
	R.Yaw += V * 0.022f * OPS().Sens * Mul;
	SetControlRotation(R);
}

void AOPPlayerController::MouseY(float V)
{
	if (bMenu || V == 0.f || OPLoading::IsActive(GetWorld())) return;
	if (bBuyMenu) { Wheel.Move(0.f, V); return; }
	AOPCharacter* C = GetOPChar();
	const float Mul = (C && C->Weapon && C->Weapon->IsScoped()) ? OPS().ScopeMul : 1.f;
	FRotator R = GetControlRotation();
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + V * 0.022f * OPS().Sens * Mul * (OPS().bInvertY ? -1.f : 1.f), -89.f, 89.f);
	SetControlRotation(R);
}

void AOPPlayerController::SetMenuOpen(bool bOpen)
{
	if (bMenu == bOpen) return;
	bMenu = bOpen;
	if (bOpen) SetBuyOpen(false);
	if (!bOpen) OPNetMessage().Empty(); // read and closed (also by joining or starting a game again)
	if (bOpen)
	{
		if (AOPCharacter* C = GetOPChar())
		{
			if (C->Weapon) { C->Weapon->SetTrigger(false); C->Weapon->SetScope(false); }
			C->SetUsing(false);
		}
		if (AOPHUD* Hd = Cast<AOPHUD>(GetHUD())) Hd->Menu.OnOpen(); else OPSetMenuOpen(true);
		bShowMouseCursor = true;
		FInputModeGameAndUI M;
		M.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		M.SetHideCursorDuringCapture(false);
		SetInputMode(M);
	}
	else
	{
		bIpFocus = false;
		if (AOPHUD* Hd = Cast<AOPHUD>(GetHUD())) Hd->Menu.OnClose(); else OPSetMenuOpen(false);
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
		SaveSettings();
	}
}

void AOPPlayerController::AddSensitivity(float Delta)
{
	OPS().Sens = FMath::Clamp(FMath::RoundToFloat((OPS().Sens + Delta) * 100.f) / 100.f, 0.05f, 20.f);
	OPSaveAll();
}

void AOPPlayerController::QuitGame() { ConsoleCommand(TEXT("quit")); }

void AOPPlayerController::PlayBots()
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, FString::Printf(TEXT("Bots=1?BotLevel=%d"), OPS().BotLevel));
}

void AOPPlayerController::HostGame(bool bBots)
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, FString::Printf(TEXT("listen?Bots=%d?BotLevel=%d"), bBots ? 1 : 0, OPS().BotLevel));
}

void AOPPlayerController::JoinGame(const FString& Ip)
{
	FString A = Ip.TrimStartAndEnd();
	if (A.IsEmpty()) return;
	IpText = A;
	SaveSettings();
	if (!A.Contains(TEXT(":"))) A += TEXT(":7777");
	SetMenuOpen(false);
	ClientTravel(A, TRAVEL_Absolute);
}

void AOPPlayerController::ServerBuy_Implementation(EOPItem Item)
{
	if (UWorld* W = GetWorld())
		if (AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>()) { if (GM->TryBuy(this, Item)) ClientBuyOk(); }
}

void AOPPlayerController::ClientBuyOk_Implementation()
{
	OPPlaySound2D(this, EOPSound::Buy);
}

void AOPPlayerController::SetBuyOpen(bool bOpen)
{
	if (bBuyMenu == bOpen) return;
	if (bOpen)
	{
		const AOPCharacter* C = GetOPChar();
		const AOPGameState* G = GetWorld()->GetGameState<AOPGameState>();
		if (!C || !C->IsAlive() || !G || !G->IsBuyTime()) return;
		// whatever was held for the weapon is let go; while the wheel is open the buttons belong to it
		if (C->Weapon) { C->Weapon->SetTrigger(false); C->Weapon->SetScope(false); }
		Wheel.Level(-1);
		Wheel.OpenedAt = GetWorld()->GetRealTimeSeconds();
		Wheel.Deny = nullptr;
	}
	bBuyMenu = bOpen;
}

void AOPPlayerController::WheelPick(int32 Sector)
{
	if (!bBuyMenu || Sector < 0 || Sector >= Wheel.Count()) return;
	if (Wheel.Cat < 0 && FOPBuyWheel::Items(Sector).Num() > 1) { Wheel.Level(Sector); return; }
	const int32 Cat = Wheel.Cat < 0 ? Sector : Wheel.Cat;
	const EOPItem Item = FOPBuyWheel::Items(Cat)[Wheel.Cat < 0 ? 0 : Sector];
	const AOPCharacter* C = GetOPChar();
	const AOPPlayerState* PS = GetPlayerState<AOPPlayerState>();
	if (!C || !PS) return;
	// the same rules as on the server, so that a refused pick says why at once
	int32 Max = 1;
	const AOPMap* Map = AOPMap::Get(GetWorld());
	const TCHAR* Deny = Map && !Map->IsInBuyZone(PS->Team, C->GetActorLocation()) ? TEXT("Jesteś poza strefą zakupów")
		: FOPBuyWheel::Unavailable(C->Weapon, Item) ? TEXT("Masz już ciężki pistolet")
		: FOPBuyWheel::Have(C->Weapon, Item, Max) >= Max ? TEXT("Już to masz")
		: PS->Money < OPItemPrice(Item) ? TEXT("Za mało pieniędzy") : nullptr;
	Wheel.Deny = Deny;
	if (Deny) { Wheel.DenyAt = GetWorld()->GetRealTimeSeconds(); OPPlaySound2D(this, EOPSound::DryFire); return; }
	ServerBuy(Item);
	// after a weapon back to the categories; grenades stay, so a second flash is one more press
	if (Wheel.Cat >= 0 && Item < EOPItem::Smoke) Wheel.Level(-1);
}

void AOPPlayerController::WheelBack()
{
	if (Wheel.Cat >= 0) Wheel.Level(-1); else SetBuyOpen(false);
}

void AOPPlayerController::CycleSlot(int32 Dir)
{
	AOPCharacter* C = GetOPChar();
	if (!C || !C->Weapon || bMenu) return;
	UOPWeaponComponent* Wp = C->Weapon;
	auto Owned = [Wp](int32 I)
	{
		switch (static_cast<EOPSlot>(I))
		{
		case EOPSlot::Primary: return Wp->Primary != EOPWeaponId::None;
		case EOPSlot::Pistol: return true;
		case EOPSlot::Smoke: return Wp->Smokes > 0;
		case EOPSlot::Flash: return Wp->Flashes > 0;
		default: return Wp->Charges > 0;
		}
	};
	int32 Cur = static_cast<int32>(Wp->GetSlot());
	for (int32 i = 0; i < 5; ++i)
	{
		Cur = (Cur + Dir + 5) % 5;
		if (Owned(Cur)) { Wp->SelectSlot(static_cast<EOPSlot>(Cur)); return; }
	}
}

AOPCharacter* AOPPlayerController::NextMate(const AOPCharacter* After) const
{
	const AOPPlayerState* MyPS = GetPlayerState<AOPPlayerState>();
	const EOPTeam My = MyPS ? MyPS->Team : EOPTeam::None;
	AOPCharacter* First = nullptr; bool bPast = false;
	for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
	{
		AOPCharacter* C = *It;
		if (C == After) { bPast = true; continue; }
		if (!C->IsAlive() || C == GetPawn() || (My != EOPTeam::None && C->GetTeam() != My)) continue;
		if (bPast) return C;
		if (!First) First = C;
	}
	return First;
}

void AOPPlayerController::SpectateNext()
{
	if (AOPCharacter* Pick = NextMate(SpecTarget.Get())) { SpecTarget = Pick; SetViewTarget(Pick); }
}

void AOPPlayerController::UpdateSpectate(float DeltaTime)
{
	UWorld* W = GetWorld();
	AOPCharacter* Me = GetOPChar();
	if (Me && Me->IsAlive())
	{
		DeadTime = 0.f;
		SpecTarget = nullptr;
		if (GetViewTarget() != Me && !OPStudioActive()) SetViewTarget(Me);   // the studio drives its own camera
		return;
	}
	AOPGameState* GS = W->GetGameState<AOPGameState>();
	const bool bRunning = GS && (GS->Phase == EOPRoundPhase::Live || GS->Phase == EOPRoundPhase::Planted);
	if (!bRunning) return;
	DeadTime += DeltaTime;
	if (DeadTime < 1.5f) return;
	AOPCharacter* T = SpecTarget.Get();
	if (T && T->IsAlive() && GetViewTarget() == T) return;
	// only the own team; with nobody left stay where we are (the last teammate's body, or our own)
	if (AOPCharacter* Pick = NextMate(T)) { SpecTarget = Pick; SetViewTarget(Pick); }
}

#if !UE_BUILD_SHIPPING
// Unattended test: -OPShots=<seconds between screenshots> [-OPWatch] (die at round start and watch the bots)
void AOPPlayerController::TickDevTest(float DeltaTime)
{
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
#endif

#if !UE_BUILD_SHIPPING
// -OPNetLog / -OPAuto on the listen host: fps and how evenly remote human players move on this screen (frames without movement while they run).
static void TickHostStats(UWorld* W, float DeltaTime)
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

void AOPPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController()) return;
	OPLoading::Tick(this);
	// a failed join or a lost host: the engine has put us back in a local game, say why
	if (!bMenu && !OPNetMessage().IsEmpty() && !OPLoading::IsActive(GetWorld())) SetMenuOpen(true);
	UpdateSpectate(DeltaTime);
	TickSounds();
#if !UE_BUILD_SHIPPING
	{
		static float QuitAfter = -1.f; static double Start = 0; static bool bDone = false;
		if (QuitAfter < 0.f) { QuitAfter = 0.f; FParse::Value(FCommandLine::Get(), TEXT("OPQuitAfter="), QuitAfter); Start = FPlatformTime::Seconds(); }
		if (QuitAfter > 0.f && !bDone && FPlatformTime::Seconds() - Start > QuitAfter) { bDone = true; UE_LOG(LogTemp, Display, TEXT("OPTEST quitting")); ConsoleCommand(TEXT("quit")); }
	}
	TickDevTest(DeltaTime);
	TickAuto(DeltaTime);
	TickHostStats(GetWorld(), DeltaTime);
	OPBenchTick(this, DeltaTime);
#endif

	AOPCharacter* C = GetOPChar();
	// the shop closes by itself when buying ends (also at round end, so never open in a new round) and on death; digits switch weapons again
	if (bBuyMenu)
	{
		const AOPGameState* G = GetWorld()->GetGameState<AOPGameState>();
		if (!C || !C->IsAlive() || !G || !G->IsBuyTime()) SetBuyOpen(false);
	}
	if (!C || !C->IsAlive() || bMenu || OPLoading::IsActive(GetWorld())) return;

#if !UE_BUILD_SHIPPING
	if (bAutoOn)
	{
		if (!AutoMove.IsNearlyZero()) C->AddMovementInput(AutoMove, 1.f);
		if (bAutoJump) C->Jump(); else C->StopJumping();
		if (bAutoCrouch && !C->bIsCrouched) C->Crouch();
		else if (!bAutoCrouch) C->UnCrouch();
		if (UOPMovementComponent* Mv = C->GetOPMove()) Mv->SetWalk(false);
		return;
	}
#endif
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	const FRotationMatrix M(Yaw);
	const FOPSettings& Cfg = OPS();
	const float F = (Cfg.ActionDown(this, EOPAction::Forward) ? 1.f : 0.f) - (Cfg.ActionDown(this, EOPAction::Back) ? 1.f : 0.f);
	const float R = (Cfg.ActionDown(this, EOPAction::Right) ? 1.f : 0.f) - (Cfg.ActionDown(this, EOPAction::Left) ? 1.f : 0.f);
	if (F != 0.f) C->AddMovementInput(M.GetUnitAxis(EAxis::X), F);
	if (R != 0.f) C->AddMovementInput(M.GetUnitAxis(EAxis::Y), R);

	if (Cfg.ActionDown(this, EOPAction::Jump)) C->Jump(); else C->StopJumping();
	const bool bCrouch = Cfg.ActionDown(this, EOPAction::Crouch);
	if (bCrouch && !C->bIsCrouched) C->Crouch();
	else if (!bCrouch) C->UnCrouch();
	if (UOPMovementComponent* Mv = C->GetOPMove()) Mv->SetWalk(Cfg.ActionDown(this, EOPAction::Walk));
}

static bool KeyToChar(const FKey& Key, bool bShift, TCHAR& Out)
{
	const FString N = Key.GetFName().ToString();
	static const TCHAR* Digits[] = { TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine") };
	for (int32 i = 0; i < 10; ++i)
	{
		if (N == Digits[i]) { Out = TEXT('0') + i; return true; }
		if (N == FString(TEXT("NumPad")) + Digits[i]) { Out = TEXT('0') + i; return true; }
	}
	if (N == TEXT("Period") || N == TEXT("Decimal")) { Out = TEXT('.'); return true; }
	if (N == TEXT("Colon") || (N == TEXT("Semicolon") && bShift)) { Out = TEXT(':'); return true; }
	if (N == TEXT("Hyphen") || N == TEXT("Subtract")) { Out = TEXT('-'); return true; }
	if (N.Len() == 1 && FChar::IsAlpha(N[0])) { Out = FChar::ToLower(N[0]); return true; }
	return false;
}

bool AOPPlayerController::InputKey(const FInputKeyEventArgs& P)
{
	const FKey K = P.Key;
	const bool bDown = (P.Event == IE_Pressed || P.Event == IE_DoubleClick);
	const bool bRep = (P.Event == IE_Repeat);
	const bool bUp = (P.Event == IE_Released);

	// menu toggle
	AOPHUD* Hud = Cast<AOPHUD>(GetHUD());
	if (bDown && K == EKeys::Escape && bMenu && Hud && Hud->Menu.Escape()) return true;
	if (bDown && K == EKeys::Escape && bBuyMenu && !bMenu) { SetBuyOpen(false); return true; }
	if (bDown && (K == EKeys::Escape || K == EKeys::F1)) { SetMenuOpen(!bMenu); return true; }

	if (bMenu)
	{
		if (K == EKeys::LeftMouseButton)
		{
			if (Hud)
			{
				float X = 0, Y = 0;
				if (bDown && GetMousePosition(X, Y)) Hud->Menu.MouseDown(FVector2D(X, Y));
				else if (bUp) Hud->Menu.MouseUp();
			}
			return true;
		}
		if (K.IsMouseButton())
		{
			if (Hud && bDown)
			{
				float X = 0, Y = 0;
				if (K == EKeys::RightMouseButton && GetMousePosition(X, Y)) Hud->Menu.MouseRight(FVector2D(X, Y));
				else Hud->Menu.OtherMouse(K);
			}
			return true;
		}
		if (Hud && Hud->Menu.Key(K, P.Event, IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift))) return true;
		if (bIpFocus)
		{
			if (bDown || bRep)
			{
				if (K == EKeys::BackSpace) { if (!IpText.IsEmpty()) IpText.LeftChopInline(1); }
				else if (K == EKeys::Enter || K == EKeys::Virtual_Gamepad_Accept.GetVirtualKey()) { JoinGame(IpText); }
				else
				{
					TCHAR Ch;
					const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
					if (KeyToChar(K, bShift, Ch) && IpText.Len() < 48) IpText.AppendChar(Ch);
				}
			}
			if (!K.IsGamepadKey()) return true;
		}
		// menu open without typing: movement keys still reach IsInputKeyDown, nothing else
		return Super::InputKey(P);
	}

	if (OPLoading::IsActive(GetWorld())) return true;   // shader warm-up screen: only the menu (above) works

	AOPCharacter* C = GetOPChar();
	UOPWeaponComponent* Wp = C ? C->Weapon.Get() : nullptr;
	const bool bAlive = C && C->IsAlive();

	const FOPSettings& Cfg = OPS();
	const EOPAction A = Cfg.ActionOf(K);
	static const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };

	// The open wheel owns the mouse buttons, the digits (fixed, whatever the slot keys are) and the weapon keys;
	// everything else (walking, jumping, crouching) goes on as always. A press used here never reaches the weapon.
	if (bBuyMenu)
	{
		for (int32 i = 0; i < 9; ++i)
			if (K == Nums[i]) { if (bDown) WheelPick(i); return true; }
		if (K == EKeys::LeftMouseButton || A == EOPAction::Fire) { if (bDown) WheelPick(Wheel.Hover()); return true; }
		if (K == EKeys::RightMouseButton || A == EOPAction::Scope) { if (bDown) WheelBack(); return true; }
		if (K == EKeys::MouseScrollUp || K == EKeys::MouseScrollDown || (A >= EOPAction::Slot1 && A <= EOPAction::Slot5)) return true;
	}

	if (A == EOPAction::Fire)
	{
		if (bDown) { if (bAlive && Wp) Wp->SetTrigger(true); else SpectateNext(); }
		else if (bUp && Wp) Wp->SetTrigger(false);
		return true;
	}
	if (A == EOPAction::Scope)
	{
		if (Wp && (bDown || bUp)) Wp->SetScope(bDown);
		return true;
	}
	if (K == EKeys::MouseScrollUp || K == EKeys::MouseScrollDown)
	{
		if (bDown && bAlive) CycleSlot(K == EKeys::MouseScrollUp ? -1 : 1);
		return true;
	}
	if (A == EOPAction::Use)
	{
		if (C && (bDown || bUp)) C->SetUsing(bDown);
		return Super::InputKey(P);
	}
	if (A == EOPAction::Reload) { if (bDown && bAlive && Wp) Wp->Reload(); return true; }
	if (A == EOPAction::Buy) { if (bDown) SetBuyOpen(!bBuyMenu); return true; }
	if (A == EOPAction::Scoreboard) { if (bDown) bScoreboard = true; else if (bUp) bScoreboard = false; return true; }
	if (A >= EOPAction::Slot1 && A <= EOPAction::Slot5)
	{
		if (bDown && bAlive && Wp) Wp->SelectSlot(static_cast<EOPSlot>((int32)A - (int32)EOPAction::Slot1));
		return true;
	}
	return Super::InputKey(P);
}
