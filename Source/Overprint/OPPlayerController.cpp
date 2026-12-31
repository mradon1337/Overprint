#include "OPPlayerController.h"
#include "OPMapEditor.h"
#include "OPRange.h"
#include "OPView.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPMovementComponent.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "OPDeathmatch.h"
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
#include "OPGfxAuto.h"
#include "OPReport.h"
#include "OPBench.h"
#include "OPBomb.h"
#include "Overprint.h"

#if !UE_BUILD_SHIPPING
void OPTickHostStats(UWorld* W, float DeltaTime);   // OPDevDrivers.cpp
#endif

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
	// rubbish is collected while everybody is buying, not by the engine's own timer in the middle of a fight (8-22 ms in one frame)
	if (P == EOPRoundPhase::Buy) CollectAt = GetWorld()->GetTimeSeconds() + 2.0;
	if (G->bDeathmatch)
	{
		if (P == EOPRoundPhase::Live) { bScoreboard = false; OPPlaySound2D(this, EOPSound::RoundStart); }
		if (P == EOPRoundPhase::MatchEnd)
		{
			CollectAt = GetWorld()->GetTimeSeconds() + 2.0;
			TArray<AOPPlayerState*> R; OPDmRanking(G, R);
			OPPlaySound2D(this, R.Num() && R[0] == PlayerState ? EOPSound::RoundWin : EOPSound::RoundLose);
		}
		return;
	}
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
	if (FOPMapEditor* Ed = FOPMapEditor::Get(GetWorld())) { Ed->Look(V, 0.f); return; }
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
	if (FOPMapEditor* Ed = FOPMapEditor::Get(GetWorld())) { Ed->Look(0.f, V); return; }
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

static FString DmOption() { return OPS().GameType == 1 ? FString(TEXT("?game=")) + OPDm::ModeUrl : FString(); }

void AOPPlayerController::PlayBots()
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, FString::Printf(TEXT("Bots=1?BotLevel=%d%s"), OPS().BotLevel, *DmOption()));
}

void AOPPlayerController::PlayRange()
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, FString::Printf(TEXT("Bots=0?%s=1"), AOPRange::Url));
}

void AOPPlayerController::OpenMapEditor()
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, TEXT("Bots=0?Edit=1"));
}

void AOPPlayerController::HostGame(bool bBots)
{
	SetMenuOpen(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, FString::Printf(TEXT("listen?Bots=%d?BotLevel=%d%s"), bBots ? 1 : 0, OPS().BotLevel, *DmOption()));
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

void AOPPlayerController::ServerWorldReady_Implementation() { bWorldReady = true; }

bool AOPPlayerController::CanOpenBuy() const
{
	const AOPGameState* G = GetWorld()->GetGameState<AOPGameState>();
	if (!G) return false;
	if (G->bDeathmatch) return G->Phase == EOPRoundPhase::Live;   // also while dead: the choice is for the next life
	const AOPCharacter* C = GetOPChar();
	return C && C->IsAlive() && G->IsBuyTime();
}

void AOPPlayerController::ClientBombIdle_Implementation() { if (GetWorld()) BombIdleUntil = GetWorld()->GetRealTimeSeconds() + 20.0; }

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
		if (!CanOpenBuy()) return;
		Wheel.bDm = OPIsDeathmatch(GetWorld());
		// whatever was held for the weapon is let go; while the wheel is open the buttons belong to it
		if (C && C->Weapon) { C->Weapon->SetTrigger(false); C->Weapon->SetScope(false); }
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
	if (AOPRange* Range = AOPRange::Get(GetWorld()))
	{
		Wheel.Deny = Range->Pick(GetOPChar(), Item);
		if (Wheel.Deny) { Wheel.DenyAt = GetWorld()->GetRealTimeSeconds(); OPPlaySound2D(this, EOPSound::DryFire); return; }
		OPPlaySound2D(this, EOPSound::Buy);
		SetBuyOpen(false);
		return;
	}
	const AOPCharacter* C = GetOPChar();
	const AOPPlayerState* PS = GetPlayerState<AOPPlayerState>();
	if (Wheel.bDm)
	{
		// free, and one pick is all there is to do
		if (PS && (Item == (EOPItem)(uint8)PS->DmPrimary || Item == (EOPItem)(uint8)PS->DmPistol)) { SetBuyOpen(false); return; }
		ServerBuy(Item);
		SetBuyOpen(false);
		return;
	}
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
	const EOPTeam My = MyPS ? MyPS->Team : EOPTeam::None;   // without a team everybody can be watched
	AOPCharacter* First = nullptr; bool bPast = false;
	for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
	{
		AOPCharacter* C = *It;
		if (C == After) { bPast = true; continue; }
		if (!C->IsAlive() || C == GetPawn() || (My != EOPTeam::None && !OPSameSide(MyPS, C->GetPlayerState()))) continue;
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
		bool bStudio = false;
#if !UE_BUILD_SHIPPING
		bStudio = OPStudioActive();   // the studio drives its own camera
#endif
		if (GetViewTarget() != Me && !bStudio && !OPGfxAuto::Measuring() && !OPReport::HoldsView()) SetViewTarget(Me);
		return;
	}
	AOPGameState* GS = W->GetGameState<AOPGameState>();
	const bool bRunning = GS && (GS->Phase == EOPRoundPhase::Live || GS->Phase == EOPRoundPhase::Planted);
	if (!bRunning) return;
	// deathmatch: rubbish is collected while this player is dead anyway, at most once a minute
	if (DeadTime == 0.f && GS->bDeathmatch && W->GetTimeSeconds() - DmCollectedAt > 60.0) { DmCollectedAt = W->GetTimeSeconds(); CollectAt = DmCollectedAt + 0.4; }
	DeadTime += DeltaTime;
	if (DeadTime < 1.5f) return;
	AOPCharacter* T = SpecTarget.Get();
	if (T && T->IsAlive() && GetViewTarget() == T) return;
	// only the own team; with nobody left stay where we are (the last teammate's body, or our own)
	if (AOPCharacter* Pick = NextMate(T)) { SpecTarget = Pick; SetViewTarget(Pick); }
}

void AOPPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController()) return;
	OPLoading::Tick(this);
	if (!bWorldReadySent && !OPLoading::IsActive(GetWorld())) { bWorldReadySent = true; ServerWorldReady(); UE_LOG(LogTemp, Display, TEXT("OPREADY client=%d deathmatch=%d"), GetNetMode() == NM_Client ? 1 : 0, OPIsDeathmatch(GetWorld()) ? 1 : 0); }
	// a failed join or a lost host: the engine has put us back in a local game, say why
	if (!bMenu && !OPNetMessage().IsEmpty() && !OPLoading::IsActive(GetWorld())) SetMenuOpen(true);
	if (FOPMapEditor* Ed = FOPMapEditor::Get(GetWorld())) { Ed->Tick(this, DeltaTime); return; }
	OPReport::DevTick(this);
	UpdateSpectate(DeltaTime);
	TickSounds();
	if (CollectAt > 0 && GetWorld()->GetTimeSeconds() >= CollectAt) { CollectAt = 0; if (GEngine) GEngine->ForceGarbageCollection(false); }
#if !UE_BUILD_SHIPPING
	TickDevTest(DeltaTime);
	TickAuto(DeltaTime);
	OPTickHostStats(GetWorld(), DeltaTime);
	OPBenchTick(this, DeltaTime);
#endif

	AOPCharacter* C = GetOPChar();
	// the shop closes by itself when buying ends (also at round end, so never open in a new round) and on death; digits switch weapons again
	if (bBuyMenu)
	{
		if (!CanOpenBuy()) SetBuyOpen(false);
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
	if (FOPMapEditor* Ed = bMenu ? nullptr : FOPMapEditor::Get(GetWorld())) if (bDown && K == EKeys::Escape && Ed->Escape()) return true;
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

	if (FOPMapEditor* Ed = FOPMapEditor::Get(GetWorld())) { if (!OPLoading::IsActive(GetWorld())) Ed->Key(K, P.Event); return Super::InputKey(P); }
	if (OPLoading::IsActive(GetWorld())) return true;   // shader warm-up screen: only the menu (above) works

	AOPCharacter* C = GetOPChar();
	UOPWeaponComponent* Wp = C ? C->Weapon.Get() : nullptr;
	const bool bAlive = C && C->IsAlive();

	const FOPSettings& Cfg = OPS();
	const EOPAction A = Cfg.ActionOf(K);
	static const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };

	// a picture and a line about what is on screen; the game goes on (not in the menu or while typing: those return above)
	if (A == EOPAction::Report) { if (bDown) OPReport::Save(this); return true; }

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

	if (bDown) if (AOPRange* Range = AOPRange::Get(GetWorld())) if (Range->Key(K)) return true;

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
