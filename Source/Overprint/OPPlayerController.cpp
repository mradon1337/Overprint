#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPMovementComponent.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "Components/InputComponent.h"
#include "OPHUD.h"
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
	Set(TEXT("r.Tonemapper.Quality"), 0);
	Set(TEXT("r.LensFlareQuality"), 0);
	Set(TEXT("r.BloomQuality"), 0);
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
	if (bMenu || V == 0.f) return;
	AOPCharacter* C = GetOPChar();
	const float Mul = (C && C->Weapon && C->Weapon->IsScoped()) ? OPS().ScopeMul : 1.f;
	FRotator R = GetControlRotation();
	R.Yaw += V * 0.022f * OPS().Sens * Mul;
	SetControlRotation(R);
}

void AOPPlayerController::MouseY(float V)
{
	if (bMenu || V == 0.f) return;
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
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, TEXT("Bots=1"));
}

void AOPPlayerController::HostGame(bool bBots)
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, bBots ? TEXT("listen?Bots=1") : TEXT("listen?Bots=0"));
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

void AOPPlayerController::BuyKey(int32 Num)
{
	if (Num < 1 || Num > 8) return;
	ServerBuy(static_cast<EOPItem>(static_cast<int32>(EOPItem::HeavyPistol) + Num - 1));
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

void AOPPlayerController::SpectateNext()
{
	AOPCharacter* Cur = SpecTarget.Get();
	AOPCharacter* First = nullptr; AOPCharacter* Next = nullptr; bool bPast = (Cur == nullptr);
	for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
	{
		AOPCharacter* C = *It;
		if (!C->IsAlive() || C == GetPawn()) continue;
		if (!First) First = C;
		if (bPast && !Next) Next = C;
		if (C == Cur) bPast = true;
	}
	AOPCharacter* Pick = Next ? Next : First;
	if (Pick && Pick != Cur) { SpecTarget = Pick; SetViewTarget(Pick); }
}

void AOPPlayerController::UpdateSpectate(float DeltaTime)
{
	UWorld* W = GetWorld();
	AOPCharacter* Me = GetOPChar();
	if (Me && Me->IsAlive())
	{
		DeadTime = 0.f;
		SpecTarget = nullptr;
		if (GetViewTarget() != Me) SetViewTarget(Me);
		return;
	}
	AOPGameState* GS = W->GetGameState<AOPGameState>();
	const bool bRunning = GS && (GS->Phase == EOPRoundPhase::Live || GS->Phase == EOPRoundPhase::Planted);
	if (!bRunning) return;
	DeadTime += DeltaTime;
	if (DeadTime < 1.5f) return;
	AOPCharacter* T = SpecTarget.Get();
	if (T && T->IsAlive() && GetViewTarget() == T) return;
	// choose: living teammate first, then anybody
	AOPPlayerState* MyPS = GetPlayerState<AOPPlayerState>();
	AOPCharacter* Any = nullptr; AOPCharacter* Mate = nullptr;
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* C = *It;
		if (!C->IsAlive() || C == Me) continue;
		if (!Any) Any = C;
		if (!Mate && MyPS && C->GetTeam() == MyPS->Team) Mate = C;
	}
	AOPCharacter* Pick = Mate ? Mate : Any;
	if (Pick) { SpecTarget = Pick; SetViewTarget(Pick); }
	else SpecTarget = nullptr;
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
	if (T < Next) return;
	Next = T + Every;
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/%s_%03d.png"), GetNetMode() == NM_Client ? TEXT("client") : TEXT("host"), N++), true, false);
	UE_LOG(LogTemp, Display, TEXT("OPTEST shot %d phase %d round %d score %d:%d left %.0f dt %.2f ms chars %d"), N - 1, GS ? (int32)GS->Phase : -1, GS ? GS->Round : -1,
		GS ? GS->ScoreAttack : 0, GS ? GS->ScoreDefend : 0, GS ? GS->GetTimeLeft() : 0.f, DeltaTime * 1000.f, GS ? GS->PlayerArray.Num() : 0);
}
#endif

void AOPPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController()) return;
	UpdateSpectate(DeltaTime);
	TickSounds();
#if !UE_BUILD_SHIPPING
	TickDevTest(DeltaTime);
#endif

	AOPCharacter* C = GetOPChar();
	if (!C || !C->IsAlive() || bMenu) return;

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

	AOPCharacter* C = GetOPChar();
	UOPWeaponComponent* Wp = C ? C->Weapon.Get() : nullptr;
	const bool bAlive = C && C->IsAlive();

	const FOPSettings& Cfg = OPS();
	const EOPAction A = Cfg.ActionOf(K);
	static const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };

	// digits buy while the shop is open (fixed, whatever the slot keys are)
	if (bDown && bBuyMenu)
		for (int32 i = 0; i < 9; ++i)
			if (K == Nums[i]) { BuyKey(i + 1); return true; }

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
	if (A == EOPAction::Buy) { if (bDown) bBuyMenu = !bBuyMenu; return true; }
	if (A == EOPAction::Scoreboard) { if (bDown) bScoreboard = true; else if (bUp) bScoreboard = false; return true; }
	if (A >= EOPAction::Slot1 && A <= EOPAction::Slot5)
	{
		if (bDown && bAlive && Wp) Wp->SelectSlot(static_cast<EOPSlot>((int32)A - (int32)EOPAction::Slot1));
		return true;
	}
	return Super::InputKey(P);
}
