#include "OPHUD.h"

// -OPWheelTest: drives the buy wheel with the same key and mouse events the window would deliver (through the game viewport)
// and checks what came of them; lines "OPWHEEL ok/fail <name>", at the end "OPWHEEL done fails=N" and quit. Not in Shipping.
#if !UE_BUILD_SHIPPING
#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPGameState.h"
#include "OPLoading.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	void Send(const FKey& Key, EInputEvent Event, float Amount = 1.f)
	{
		UGameViewportClient* V = GEngine ? GEngine->GameViewport.Get() : nullptr;
		if (!V) return;
		FInputKeyEventArgs E = FInputKeyEventArgs::CreateSimulated(Key, Event, Amount, Event == IE_Axis ? 1 : -1);
		E.InputDevice = FInputDeviceId::CreateFromInternalId(0);
		E.Viewport = V->Viewport;
		if (Event == IE_Axis) V->InputAxis(E); else V->InputKey(E);
	}
	void Down(const FKey& K) { Send(K, IE_Pressed); }
	void Up(const FKey& K) { Send(K, IE_Released, 0.f); }
	void Tap(const FKey& K) { Down(K); Up(K); }
}

void AOPHUD::DemoWheel()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPWheelTest"));
	if (!bOn || !PC || OPLoading::IsActive(GetWorld())) return;
	static int32 Step = 0, Fails = 0, Ammo = 0, SlotWas = 0;
	static double Next = 0;
	static FRotator View;
	static FVector Pos;
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	AOPPlayerState* PS = PC->GetPlayerState<AOPPlayerState>();
	AOPCharacter* Me = Cast<AOPCharacter>(PC->GetPawn());
	if (!GS || !PS || !Me || !Me->Weapon || HudTime < Next) return;
	UOPWeaponComponent* Wc = Me->Weapon;
	if (Step == 0 && GS->Phase != EOPRoundPhase::Buy) return;
	Next = HudTime + 0.6;
	auto Check = [&](bool bOk, const TCHAR* Name)
	{
		if (!bOk) ++Fails;
		UE_LOG(LogTemp, Display, TEXT("OPWHEEL %s %s (open %d cat %d money %d primary %d pistol %d smoke %d flash %d ammo %d view %.3f %.3f)"), bOk ? TEXT("ok") : TEXT("fail"), Name,
			PC->bBuyMenu ? 1 : 0, PC->Wheel.Cat, PS->Money, (int32)Wc->Primary, (int32)Wc->Pistol, Wc->Smokes, Wc->Flashes, Wc->GetAmmo(), PC->GetControlRotation().Yaw, PC->GetControlRotation().Pitch);
	};
	auto Same = [&]() { return PC->GetControlRotation().Equals(View, 0.001f); };
	const FKey Buy = EKeys::B;
	switch (Step++)
	{
	case 0:
		for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
			if (*It != Me && It->GetController()) { It->GetController()->SetActorTickEnabled(false); It->GetController()->StopMovement(); if (It->Weapon) It->Weapon->SetTrigger(false); }
		GS->Phase = EOPRoundPhase::Live; GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + AOPGameState::LiveTime + 600.0; PS->Money = 12000;
		Ammo = Wc->GetAmmo(); Down(EKeys::LeftMouseButton); break;
	case 1: Up(EKeys::LeftMouseButton); Check(Wc->GetAmmo() < Ammo, TEXT("control: a click without the wheel does fire")); View = PC->GetControlRotation(); SlotWas = (int32)Wc->GetSlot(); Tap(Buy); break;
	case 2: Check(PC->bBuyMenu && PC->Wheel.Cat == -1, TEXT("B opens the categories")); Tap(EKeys::Three); break;
	case 3: Check(PC->Wheel.Cat == 2 && (int32)Wc->GetSlot() == SlotWas, TEXT("3 opens rifles, no weapon switch")); Tap(EKeys::One); break;
	case 4: Check(Wc->Primary == EOPWeaponId::QuietRifle && PC->Wheel.Cat == -1 && PC->bBuyMenu, TEXT("B-3-1 buys the quiet rifle, back to categories")); Ammo = Wc->GetAmmo(); Tap(EKeys::One); break;
	case 5: Check(PC->Wheel.Cat == 0 && PC->Wheel.Hover() == -1, TEXT("1 opens pistols, nothing hovered")); Send(EKeys::MouseX, IE_Axis, 90.f); break;
	case 6: Check(PC->Wheel.Hover() == 1 && Same(), TEXT("mouse right hovers the heavy pistol, view still")); Tap(EKeys::LeftMouseButton); break;
	case 7: Check(Wc->Pistol == EOPWeaponId::HeavyPistol && PC->Wheel.Cat == -1, TEXT("click buys the heavy pistol")); Tap(EKeys::Four); break;
	case 8: Check(PC->Wheel.Cat == 3, TEXT("4 opens grenades")); Tap(EKeys::Two); break;
	case 9: Tap(EKeys::Two); break;
	case 10: Check(Wc->Flashes == 2 && PC->Wheel.Cat == 3, TEXT("two flashes, stays in grenades")); Tap(EKeys::One); break;
	case 11: Check(Wc->Smokes == 1, TEXT("smoke bought")); Tap(EKeys::RightMouseButton); break;
	case 12: Check(PC->bBuyMenu && PC->Wheel.Cat == -1, TEXT("right button goes back")); Tap(EKeys::RightMouseButton); break;
	case 13: Check(!PC->bBuyMenu, TEXT("right button on categories closes")); Tap(Buy); break;
	case 14: Tap(EKeys::Escape); break;
	case 15: Check(!PC->bBuyMenu && !PC->bMenu, TEXT("Esc closes the wheel, no menu")); Tap(Buy); break;
	case 16: Tap(EKeys::Five); break;
	case 17: Check(Wc->Charges == 1 && PC->bBuyMenu, TEXT("5 buys the charge directly")); Tap(Buy); break;
	case 18: Check(!PC->bBuyMenu && Same() && Wc->GetAmmo() == Ammo && (int32)Wc->Primary == 4, TEXT("B closes, view identical, nothing fired")); Tap(Buy); break;
	// the button held while the wheel closes, three ways
	case 19: Down(EKeys::LeftMouseButton); break;
	case 20: Tap(Buy); break;
	case 21: break;
	case 22: Check(!PC->bBuyMenu && Wc->GetAmmo() == Ammo, TEXT("button held across closing with B: no shot")); Up(EKeys::LeftMouseButton); break;
	case 23: Tap(Buy); break;
	case 24: Down(EKeys::LeftMouseButton); break;
	case 25: GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + AOPGameState::LiveTime - 120.0; break;
	case 26: break;
	case 27: Check(!PC->bBuyMenu && Wc->GetAmmo() == Ammo, TEXT("buy time ends with the button held: closed, no shot")); Up(EKeys::LeftMouseButton); break;
	case 28: Check(Wc->GetAmmo() == Ammo && Same(), TEXT("release after that: no shot, view identical")); Send(EKeys::MouseX, IE_Axis, 100.f); break;
	case 29: Check(!Same(), TEXT("closed: the mouse turns the view again")); View = PC->GetControlRotation(); Tap(Buy); break;
	case 30: Check(!PC->bBuyMenu, TEXT("after buy time B does not open")); GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + AOPGameState::LiveTime + 600.0; break;
	case 31: Tap(Buy); Pos = Me->GetActorLocation(); Down(EKeys::W); break;
	case 32: Up(EKeys::W); UE_LOG(LogTemp, Display, TEXT("OPWHEEL walked %.0f cm with the wheel open"), FVector::Dist2D(Pos, Me->GetActorLocation())); Check(PC->bBuyMenu, TEXT("walking keeps the wheel open")); break;
	case 33: Tap(Buy); break;
	case 34: Pos = Me->GetActorLocation(); Down(EKeys::S); break;
	case 35: Up(EKeys::S); UE_LOG(LogTemp, Display, TEXT("OPWHEEL walked %.0f cm with the wheel closed"), FVector::Dist2D(Pos, Me->GetActorLocation())); break;
	// and a press after all this fires as usual
	case 36: Ammo = Wc->GetAmmo(); Down(EKeys::LeftMouseButton); break;
	case 37: Up(EKeys::LeftMouseButton); break;
	case 38: Check(Wc->GetAmmo() < Ammo, TEXT("after all that a click fires again")); break;
	default:
		UE_LOG(LogTemp, Display, TEXT("OPWHEEL done fails=%d"), Fails);
		PC->ConsoleCommand(TEXT("quit"));
		Next = HudTime + 100.0;
	}
}
#endif
