// -OPRangeTest: opens the recoil practice from the menu, drives it with the keys and the mouse button of the window, checks what came of it
// ("OPRANGETEST ok/fail <name>", at the end "OPRANGETEST done fails=N"), saves pictures in Saved/Range and goes back to a normal match.
#include "OPRange.h"

#if !UE_BUILD_SHIPPING
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPHUD.h"
#include "OPLoading.h"
#include "OPPlayerController.h"
#include "OPDeathmatch.h"
#include "OPSettings.h"
#include "Kismet/GameplayStatics.h"
#include "OPWeaponComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	int32 RtStep = 0, RtFails = 0, RtWeapon = 1, RtOut = 0; double RtNext = 0, RtT0 = 0, RtSum = 0; int32 RtFrames = 0; bool RtPull = false; int32 RtMode = 0;
	bool RtOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPRangeTest")); return b; }
	void RtSend(const FKey& Key, bool bDown)
	{
		UGameViewportClient* V = GEngine ? GEngine->GameViewport.Get() : nullptr;
		if (!V) return;
		FInputKeyEventArgs E = FInputKeyEventArgs::CreateSimulated(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, -1);
		E.InputDevice = FInputDeviceId::CreateFromInternalId(0);
		E.Viewport = V->Viewport;
		V->InputKey(E);
	}
	void RtTap(const FKey& K) { RtSend(K, true); RtSend(K, false); }
	void RtCheck(bool bOk, const TCHAR* Name) { if (!bOk) ++RtFails; UE_LOG(LogTemp, Display, TEXT("OPRANGETEST %s %s"), bOk ? TEXT("ok") : TEXT("fail"), Name); }
	void RtShot(const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Range/%s.png"), Name), true, false); }
}

/** The parts outside the range: the way in through the menu and the way back. */
void OPRangeTestTick(AOPPlayerController* PC)
{
	static const bool bMenuShot = FParse::Param(FCommandLine::Get(), TEXT("OPMenuShot"));   // -OPMenuShot: only a picture of the main menu, then quit
	if (bMenuShot && !OPLoading::IsActive(PC->GetWorld()))
	{
		static int32 N = 0; ++N;
		if (N == 100) PC->SetMenuOpen(true);
		if (N == 160) { int32 X = 0, Y = 0; PC->GetViewportSize(X, Y); RtShot(*FString::Printf(TEXT("menu_%dx%d"), X, Y)); }
		if (N == 260) PC->ConsoleCommand(TEXT("quit"));
		return;
	}
	if (!RtOn() || AOPRange::Get(PC->GetWorld()) || OPLoading::IsActive(PC->GetWorld())) return;
	const double Now = FPlatformTime::Seconds();
	AOPHUD* Hud = Cast<AOPHUD>(PC->GetHUD());
	if (Now < RtNext || !Hud) return;
	RtNext = Now + 1.0;
	if (RtStep == 0) { PC->SetMenuOpen(true); ++RtStep; }
	else if (RtStep == 1) { RtShot(TEXT("menu")); ++RtStep; }
	else if (RtStep == 2) { RtMode = OPS().GameType; OPS().GameType = 1; RtCheck(Hud->Menu.TestClick(TEXT("main.range")), TEXT("button in the main menu")); ++RtStep; RtNext = Now + 3.0; }
	else if (RtStep >= 100)
	{
		// 100 deathmatch, (101 the range again), 102 bomb, 103 hosting with the range in the address, 104 deathmatch with the range in the address
		static int32 Tries = 0;
		const AOPGameState* G = PC->GetWorld()->GetGameState<AOPGameState>();
		int32 N = 0; for (TActorIterator<AOPCharacter> It(PC->GetWorld()); It; ++It) ++N;
		const bool bBots = RtStep == 100 || RtStep == 102;
		if (!G || (bBots && N < 10 && ++Tries < 40)) return;   // the bots come with the first round
		Tries = 0;
		RtCheck(!AOPRange::IsOn() && OPItemPrice(EOPItem::HeavyRifle) == 2700, *FString::Printf(TEXT("step %d: no range, normal prices"), RtStep));
		if (bBots) RtCheck(N == 10, *FString::Printf(TEXT("step %d: ten characters"), RtStep));
		RtCheck(G->bDeathmatch == (RtStep == 100 || RtStep == 104), *FString::Printf(TEXT("step %d: the right mode"), RtStep));
		RtNext = Now + 3.0;
		const FName Map(TEXT("/Engine/Maps/Entry"));
		if (RtStep == 100) { RtStep = 101; PC->PlayRange(); }
		else if (RtStep == 102) { RtStep = 103; UGameplayStatics::OpenLevel(PC, Map, true, TEXT("listen?Bots=0?Cwiczenie=1")); }
		else if (RtStep == 103) { RtCheck(PC->GetNetMode() == NM_ListenServer, TEXT("step 103: really hosting")); RtStep = 104; UGameplayStatics::OpenLevel(PC, Map, true, FString::Printf(TEXT("Bots=0?Cwiczenie=1?game=%s"), OPDm::ModeUrl)); }
		else { OPS().GameType = RtMode; UE_LOG(LogTemp, Display, TEXT("OPRANGETEST done fails=%d"), RtFails); PC->ConsoleCommand(TEXT("quit")); RtNext = Now + 100.0; }
	}
}

void AOPRange::TickTest(AOPPlayerController* PC, AOPCharacter* Me)
{
	if (!RtOn() || OPLoading::IsActive(GetWorld())) return;
	const double Now = GetWorld()->GetTimeSeconds();
	UOPWeaponComponent* W = Me->Weapon;
	RtSum += FApp::GetDeltaTime(); ++RtFrames;
	const FRotator OnHead = (GetActorLocation() + FVector(GetDistance() * 100.0, 0.0, 160.0) - Me->GetEye()).Rotation();
	const FVector2D Off = W->GetRecoilOffset();
	if (RtPull) PC->SetControlRotation(OnHead + FRotator(-Off.Y, -Off.X, 0.0));
	if (RtStep == 101)   // came here out of a deathmatch
	{
		static double T0 = Now;
		if (Now - T0 < 1.5) return;
		int32 N = 0; for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It) ++N;
		RtCheck(N == 1 && bPlaced && W->GetCurrent() == EOPWeaponId::HeavyRifle && !GetWorld()->GetGameState<AOPGameState>()->bDeathmatch, TEXT("back in the range after a deathmatch"));
		OPS().GameType = 0; RtStep = 102; RtNext = FPlatformTime::Seconds() + 2.0; PC->PlayBots();
		return;
	}
	static bool bBegun = false;   // from here on the clock is the one of this world
	if (!bBegun) { bBegun = true; RtStep = 3; RtNext = Now + 1.5; }
	if (Now < RtNext) return;
	auto Wait = [&](double S) { RtNext = Now + S; ++RtStep; };
	auto Fire = [&](bool bPull) { RtPull = bPull; if (!bPull) PC->SetControlRotation(OnHead); RtSend(EKeys::LeftMouseButton, true); };
	switch (RtStep)
	{
	case 3:
	{
		int32 N = 0; for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It) ++N;
		RtCheck(N == 1, TEXT("alone, no bots"));
		RtCheck(OPS().GameType == 1 && !GetWorld()->GetGameState<AOPGameState>()->bDeathmatch, TEXT("deathmatch chosen in the menu does not change the range"));
		RtCheck(Shown == EOPWeaponId::HeavyRifle && GetDistance() == 10, TEXT("starts with the heavy rifle at 10 m"));
		RtCheck(FMath::Abs(Me->GetActorLocation().Z - GetActorLocation().Z - 90.0) < 5.0, TEXT("stands on the floor"));
		RtShot(TEXT("start")); Wait(0.5); break;
	}
	case 4: Fire(false); Wait(1.0); break;
	case 5: RtCheck(Shots > 5 && !bDone, TEXT("counts while firing")); Wait(2.05); break;
	case 6:   // magazine empty, the held trigger starts the reload
		RtCheck(bHasResult && Result.Shots == 30 && Hits.Num() == 30, TEXT("whole magazine on the wall, result shown"));
		RtCheck(!bHasPrev, TEXT("first try has nothing to compare with"));
		RtCheck(HitsIn->GetInstanceCount() + HitsOut->GetInstanceCount() == 30, TEXT("30 marks"));
		{
			double Err = 0; for (int32 i = 0; i < Hits.Num(); ++i) Err = FMath::Max(Err, FVector2D::Distance(Hits[i], Cm(OPWeapon(Shown).Recoil[i])));
			UE_LOG(LogTemp, Display, TEXT("OPRANGETEST largest distance of a hit from the ideal pattern %.1f cm"), Err);
			RtCheck(Err < 12.0, TEXT("hits follow the ideal pattern"));
		}
		RtSend(EKeys::LeftMouseButton, false); RtCheck(W->IsReloading(), TEXT("normal reload after the last round")); RtT0 = Now; ++RtStep; break;
	case 7: if (W->IsReloading()) { if (Now - RtT0 > 5.0) { RtCheck(false, TEXT("reload ends")); ++RtStep; } return; }
		UE_LOG(LogTemp, Display, TEXT("OPRANGETEST reload seen for %.2f s"), Now - RtT0);
		RtCheck(W->GetAmmo() == 30 && Now - RtT0 > 1.8 && Now - RtT0 < 2.7, TEXT("full magazine after the normal time")); PC->SetControlRotation(OnHead); Wait(0.3); break;
	case 8: RtShot(TEXT("ciezki_10m_bez")); Wait(0.5); break;
	case 9: Fire(true); Wait(3.05); break;
	case 10: RtSend(EKeys::LeftMouseButton, false); RtPull = false; RtCheck(W->GetReserve() == 90, TEXT("reserve never runs out"));
		RtCheck(bHasPrev && Result.Group < Prev.Group && Result.Body > 95.f, TEXT("pulled magazine is better than the one before")); Wait(3.0); break;
	case 11: PC->SetControlRotation(OnHead); Wait(0.2); break;
	case 12: RtShot(TEXT("ciezki_10m_sciaganie")); Wait(0.5); break;
	case 13: RtTap(KeyFor(Ideal)); RtCheck(!bIdeal && IdealDots->GetInstanceCount() == 0, TEXT("ideal pattern off")); RtTap(KeyFor(Ideal)); RtCheck(bIdeal && IdealDots->GetInstanceCount() == 30, TEXT("ideal pattern on")); RtTap(KeyFor(Hand)); RtCheck(bHand && Guide->IsVisible(), TEXT("hand path on")); Wait(0.3); break;
	case 14: RtTap(KeyFor(Distance)); RtCheck(GetDistance() == 15 && !bHasResult, TEXT("15 m")); Wait(0.8); break;
	case 15: PC->SetControlRotation(OnHead); RtShot(TEXT("ruch_myszy_15m")); Wait(0.5); break;
	case 16: RtTap(KeyFor(Distance)); RtCheck(GetDistance() == 25, TEXT("25 m")); Fire(true); Wait(1.6); break;
	case 17: RtShot(TEXT("ciezki_25m_w_trakcie")); Wait(4.5); break;
	case 18: RtSend(EKeys::LeftMouseButton, false); RtPull = false; Wait(3.0); break;
	case 19: RtTap(KeyFor(Clear)); RtCheck(!bHasResult && Shots == 0 && HitsIn->GetInstanceCount() == 0 && W->GetAmmo() == 30, TEXT("one key clears everything")); RtTap(EKeys::B); Wait(0.5); break;
	case 20: RtCheck(PC->bBuyMenu, TEXT("B opens the wheel")); RtShot(TEXT("kolo")); Wait(0.4); break;
	case 21: RtTap(EKeys::Four); RtTap(EKeys::One); RtCheck(W->Smokes == 0 && PC->Wheel.Deny, TEXT("no grenades here")); RtTap(EKeys::B); RtTap(EKeys::B); Wait(0.3); break;
	case 22: RtTap(EKeys::Three); RtTap(EKeys::One); Wait(0.3); break;
	case 23: RtCheck(W->GetCurrent() == EOPWeaponId::QuietRifle && !PC->bBuyMenu, TEXT("quiet rifle for free, wheel closes")); RtTap(EKeys::B); RtTap(EKeys::One); RtTap(EKeys::Two); Wait(0.3); break;
	case 24: RtCheck(W->GetCurrent() == EOPWeaponId::HeavyPistol, TEXT("heavy pistol")); RtTap(EKeys::B); RtTap(EKeys::One); RtTap(EKeys::One); Wait(0.3); break;
	case 25: RtCheck(W->GetCurrent() == EOPWeaponId::Pistol && Shown == EOPWeaponId::Pistol, TEXT("and back to the pistol")); Wait(0.3); break;
	// every weapon at the farthest wall, nothing pulled: all shots must land on it
	case 26: Pick(Me, (EOPItem)RtWeapon); Wait(0.7); break;
	case 27: if (Shown == EOPWeaponId::Sniper && !W->IsScoped()) W->SetScope(true); RtPull = false; PC->SetControlRotation(OnHead); RtT0 = Now; ++RtStep; break;
	case 28:
		if (Shots < OPWeapon(Shown).Mag && Now - RtT0 < 14.0)
		{
			if (OPWeapon(Shown).bAuto) W->SetTrigger(true); else { W->SetTrigger(true); W->SetTrigger(false); }
			RtNext = Now + 0.02; return;
		}
		W->SetTrigger(false);
		RtOut += Shots - Hits.Num();
		UE_LOG(LogTemp, Display, TEXT("OPRANGETEST weapon %d: %d shots, %d on the wall, result %d, group %.0f cm, body %.0f%%"), RtWeapon, Shots, Hits.Num(), Result.Shots, Result.Group, Result.Body);
		if (Hits.Num() != OPWeapon(Shown).Mag) ++RtFails;
		RtShot(*FString::Printf(TEXT("bron%d_25m"), RtWeapon));
		if (++RtWeapon < (int32)EOPWeaponId::MAX) { RtStep = 26; RtNext = Now + 0.6; } else Wait(0.6);
		break;
	case 29: RtSend(EKeys::D, true); RtSend(EKeys::W, true); Wait(3.0); break;
	case 30: RtSend(EKeys::D, false); RtSend(EKeys::W, false);
		{ const FVector D = Me->GetActorLocation() - GetActorLocation(); RtCheck(D.X < 80.0 && FMath::Abs(D.Y) < 230.0 && D.Z > 80.0, TEXT("cannot leave the shooting place")); }
		UE_LOG(LogTemp, Display, TEXT("OPRANGETEST average frame %.2f ms over %d frames"), 1000.0 * RtSum / RtFrames, RtFrames);
		RtStep = 100; RtNext = FPlatformTime::Seconds() + 2.0; PC->PlayBots(); break;
	default: break;
	}
}
#endif
