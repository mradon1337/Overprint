#include "OPHUD.h"

// Test pictures of the interface (not in Shipping).
// -OPHitShots               real shots in a live match: the player hits a bot (body, head, kill) and bots hit the player (Saved/Shots/hit_*.png)
// -OPXhSheet                crosshair at several thicknesses over an amber and an indigo patch (Saved/Shots/xh_<W>x<H>.png)
// -OPLevelTest              starts further matches from the menu functions with other bot levels (check OPBOTLEVEL in the log)
// -OPUiBg=<a.png;b.png;...>  paints a picture over the game world (night background while the town still has its day look)
// -OPUiShots                 walks through every HUD state, takes a screenshot of each (Saved/Shots/ui_<W>x<H>_<name>.png) and quits.
// The fake state exists only while the HUD draws one frame and is put back right after, so the match itself never sees it.
#if !UE_BUILD_SHIPPING
#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPGameState.h"
#include "OPLoading.h"
#include "OPSettings.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

void OPDrawCrosshair(AOPHUD* Hud, float Cx, float Cy, float SpreadPx, float Scale);
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "CanvasItem.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* GNames[] = { TEXT("hud"), TEXT("low_health"), TEXT("bomb_planted"), TEXT("defusing"), TEXT("wheel_categories"), TEXT("scoreboard"),
		TEXT("spectating"), TEXT("round_end_win"), TEXT("round_end_loss"), TEXT("loading"),
		TEXT("wheel_hover_rifles"), TEXT("wheel_hover_smg"), TEXT("wheel_pistols"), TEXT("wheel_rifles"), TEXT("wheel_grenades"), TEXT("wheel_expensive"), TEXT("wheel_owned") };
	constexpr int32 GNum = UE_ARRAY_COUNT(GNames);
	constexpr int32 GWarm = 240, GHold = 45;   // frames before the first picture and per picture
	/** -OPUiOnly=<part of a name>: only those pictures. */
	const TArray<int32>& Wanted()
	{
		static TArray<int32> L;
		if (L.Num() == 0)
		{
			FString Only;
			FParse::Value(FCommandLine::Get(), TEXT("OPUiOnly="), Only);
			for (int32 i = 0; i < GNum; ++i) if (Only.IsEmpty() || FString(GNames[i]).Contains(Only)) L.Add(i);
		}
		return L;
	}
}

void AOPHUD::DemoXhSheet()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPXhSheet"));
	static int32 Frame = 0;
	if (!bOn || !PC || OPLoading::IsActive(GetWorld())) return;
	const float Thick[5] = { 1.f, 2.f, 3.f, 4.f, 6.f };
	const float Saved = OPS().XhThick;
	for (int32 Row = 0; Row < 2; ++Row)
		for (int32 i = 0; i < 5; ++i)
		{
			const float Cw = 90.f, X0 = W * 0.5f - 225.f + i * Cw, Y0 = H * 0.5f - 90.f + Row * 90.f;
			DrawRect(Row == 0 ? FLinearColor(FColor(255, 186, 80)) : FLinearColor(FColor(30, 24, 70)), X0, Y0, Cw, 90.f);
			OPS().XhThick = Thick[i];
			OPDrawCrosshair(this, X0 + Cw * 0.5f, Y0 + 45.f, 0.f, S / OPS().UiScale);
		}
	OPS().XhThick = Saved;
	++Frame;
	if (Frame == 200) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/xh_%dx%d.png"), (int32)W, (int32)H), true, false);
	if (Frame == 230) PC->ConsoleCommand(TEXT("quit"));
}

// The whole path is the real one: trigger, server trace, ClientHitConfirm; a bot's ServerDamage, ClientHurtFrom. Only the positions are staged.
void AOPHUD::DemoHits()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPHitShots"));
	if (!bOn || !PC || OPLoading::IsActive(GetWorld())) return;
	static int32 Stage = 0, Frame = 0;
	static TWeakObjectPtr<AOPCharacter> Foe[3];
	static double Seen = -10;
	static bool bShot = false;
	const AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	AOPCharacter* Me = Cast<AOPCharacter>(PC->GetPawn());
	if (!GS || !Me || !Me->Weapon || GS->Phase != EOPRoundPhase::Live) return;
	if (!Foe[0].IsValid())
	{
		int32 N = 0;
		for (TActorIterator<AOPCharacter> It(GetWorld()); It && N < 3; ++It)
			if (*It != Me && It->IsAlive() && It->GetTeam() != Me->GetTeam()) Foe[N++] = *It;
		if (N < 3) return;
	}
	Me->Health = 100;
	static int32 Warm = 0;
	if (++Warm < 900) return;
	auto Shot = [this](const TCHAR* Name)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/hit_%dx%d_%s.png"), (int32)W, (int32)H, Name), true, false);
		UE_LOG(LogTemp, Display, TEXT("OPHITSHOT %s marks %d"), Name, HurtMarks.Num());
	};
	auto Place = [&](int32 i, float AngleDeg, float Dist)
	{
		AOPCharacter* F = Foe[i].Get();
		if (!F) return;
		if (F->GetController()) { F->GetController()->SetActorTickEnabled(false); F->GetController()->StopMovement(); }
		F->Weapon->SetTrigger(false);
		F->SetActorLocation(Me->GetActorLocation() + FRotator(0, PC->GetControlRotation().Yaw + AngleDeg, 0).Vector() * Dist, false, nullptr, ETeleportType::TeleportPhysics);
	};
	++Frame;
	static const TCHAR* Names[3] = { TEXT("body"), TEXT("head"), TEXT("kill") };
	if (Stage < 3)
	{
		AOPCharacter* F = Foe[0].Get();
		if (!F) return;
		if (Frame < 420)
		{
			Place(0, 0.f, 380.f);
			Place(1, 150.f, 900.f); Place(2, -150.f, 900.f);
			const FVector To = F->GetActorLocation() + FVector(0, 0, Stage == 1 ? 68.f : 15.f) - Me->GetEye();
			PC->SetControlRotation(To.Rotation());
			if (Frame == 360) { F->Health = Stage == 2 ? 1 : 100; Seen = Me->Weapon->LastHitTime; bShot = false; Me->Weapon->SetTrigger(true); }
			if (Frame == 363) Me->Weapon->SetTrigger(false);
			if (Frame > 360 && !bShot && Me->Weapon->LastHitTime > Seen) { bShot = true; Shot(Names[Stage]); }
		}
		else { Frame = 0; ++Stage; if (!bShot) UE_LOG(LogTemp, Display, TEXT("OPHITSHOT missed %s"), Names[Stage - 1]); }
		return;
	}
	// being shot: from the right, twice from about the left (merged), from behind; then the view turns
	auto Hit = [&](int32 i, float Angle, float Dmg)
	{
		Place(i, Angle, 500.f);
		if (Foe[i].IsValid()) Me->ServerDamage(Dmg, Foe[i]->GetController(), EOPWeaponId::HeavyRifle, false);
	};
	if (Frame == 30) Hit(1, 90.f, 5.f);
	if (Frame == 34) Shot(TEXT("from_right"));
	if (Frame == 200) { Hit(1, -100.f, 5.f); }
	if (Frame == 204) { Hit(1, -80.f, 5.f); Hit(2, 180.f, 5.f); }
	if (Frame == 210) Shot(TEXT("left_and_behind"));
	if (Frame == 214) PC->SetControlRotation(PC->GetControlRotation() + FRotator(0, -90.f, 0));
	if (Frame == 218) Shot(TEXT("turned_left"));
	if (Frame == 300) PC->ConsoleCommand(TEXT("quit"));
}

// every new world is a new HUD, so the state is static
void AOPHUD::DemoLevels()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPLevelTest"));
	if (!bOn || !PC || OPLoading::IsActive(GetWorld()) || GetWorld()->GetTimeSeconds() < 10.f) return;
	static TWeakObjectPtr<UWorld> Done;
	static int32 Stage = 0;
	if (Done.Get() == GetWorld()) return;
	Done = GetWorld();
	const int32 Before = OPS().BotLevel;
	static const int32 Levels[3] = { 2, 0, 1 };
	static int32 Saved = -1;
	if (Saved < 0) Saved = Before;
	if (Stage >= 3) { OPS().BotLevel = Saved; UE_LOG(LogTemp, Display, TEXT("OPLEVELTEST done")); PC->ConsoleCommand(TEXT("quit")); return; }
	OPS().BotLevel = Levels[Stage];
	UE_LOG(LogTemp, Display, TEXT("OPLEVELTEST match %d: %s with level %d"), Stage + 2, Stage == 1 ? TEXT("host") : TEXT("play"), Levels[Stage]);
	if (Stage++ == 1) PC->HostGame(true); else PC->PlayBots();
}

bool AOPHUD::DemoActive()
{
	static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPUiShots"));
	return b;
}

void AOPHUD::DemoBackground()
{
	static TArray<FString> Files;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		FString List;
		if (FParse::Value(FCommandLine::Get(), TEXT("OPUiBg="), List, false)) List.ParseIntoArray(Files, TEXT(";"));
	}
	if (Files.Num() == 0) return;
	if (DemoBg.Num() == 0)
		for (const FString& F : Files)
		{
			UTexture2D* Tx = FImageUtils::ImportFileAsTexture2D(F);
			if (Tx) { Tx->AddToRoot(); DemoBg.Add(Tx); }
		}
	if (DemoBg.Num() == 0) return;
	UTexture2D* T = DemoBg[FMath::Max(0, DemoShot) % DemoBg.Num()];
	if (!T || !T->GetResource()) return;
	FCanvasTileItem Item(FVector2D::ZeroVector, T->GetResource(), FVector2D(W, H), FLinearColor::White);
	Item.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Item);
}

void AOPHUD::DemoApply(AOPCharacter*& Own, AOPCharacter*& View, AOPPlayerState* PS, bool& bAlive)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS || !PS || !Own || !Own->Weapon || DemoFrame < GWarm) return;
	if (Wanted().Num() == 0) return;
	const FString Name = GNames[Wanted()[FMath::Min(DemoShot, Wanted().Num() - 1)]];
	auto Keep = [this](auto& Ref, auto Value)
	{
		auto Old = Ref;
		DemoUndo.Add([&Ref, Old]() { Ref = Old; });
		Ref = Value;
	};
	// a match in the middle: score, round, money, kill list, two dead players on each side
	Keep(GS->Round, 7); Keep(GS->ScoreAttack, 4); Keep(GS->ScoreDefend, 2);
	Keep(GS->Phase, EOPRoundPhase::Live);
	Keep(GS->PhaseEnd, (double)GS->GetServerWorldTimeSeconds() + 67.0);
	Keep(PS->Money, 3450); Keep(PS->bAlive, true);
	Keep(Own->Health, 100);
	bAlive = true; View = Own;
	int32 DeadOwn = 0, DeadOther = 0;
	TArray<FString> Mates, Foes;
	int32 i = 0;
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* O = Cast<AOPPlayerState>(P);
		if (!O || O == PS) continue;
		const bool bMate = O->Team == PS->Team;
		(bMate ? Mates : Foes).Add(O->GetPlayerName());
		Keep(O->bAlive, bMate ? ++DeadOwn > 1 : ++DeadOther > 2);
		Keep(O->Kills, (i * 7 + 3) % 11); Keep(O->Deaths, (i * 5 + 1) % 7); Keep(O->Money, 800 + (i * 1300) % 5200); ++i;
	}
	Keep(PS->Kills, 9); Keep(PS->Deaths, 3);
	{
		TArray<FOPKill> Old = GS->Kills;
		DemoUndo.Add([GS, Old]() { GS->Kills = Old; });
		GS->Kills.Reset();
		const double Now = GetWorld()->GetTimeSeconds();
		const EOPTeam My = PS->Team, En = My == EOPTeam::Attack ? EOPTeam::Defend : EOPTeam::Attack;
		if (Foes.Num() > 1 && Mates.Num() > 0)
		{
			GS->Kills.Add({ PS->GetPlayerName(), Foes[0], TEXT("Karabin ciężki"), My, En, true, Now - 1.0 });
			GS->Kills.Add({ Foes[1], Mates[0], TEXT("Snajperka"), En, My, false, Now - 0.5 });
			GS->Kills.Add({ Mates.Last(), Foes.Last(), TEXT("Pistolet maszynowy"), My, En, false, Now });
		}
	}
	UOPWeaponComponent* Wp = Own->Weapon;
	Keep(Wp->Smokes, (uint8)1); Keep(Wp->Flashes, (uint8)2); Keep(Wp->Charges, (uint8)0);
	Keep(Own->bHasBomb, false); Keep(Own->bWantsUse, false);
	Keep(PC->bBuyMenu, false); Keep(PC->bScoreboard, false);
	DemoHint.Reset();
	bDemoLoading = Name == TEXT("loading");

	if (Name == TEXT("hud")) { Own->bHasBomb = true; }
	else if (Name == TEXT("low_health")) { Own->Health = 18; HurtPawn = Own; LastHp = 18; }
	else if (Name == TEXT("bomb_planted")) { GS->Phase = EOPRoundPhase::Planted; GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + 26.0; }
	else if (Name == TEXT("defusing"))
	{
		GS->Phase = EOPRoundPhase::Planted; GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + 9.0;
		Keep(GS->UseProgress, 0.58f); Keep(GS->UsePlayer, TObjectPtr<APlayerState>(PS));
		Own->bWantsUse = true; DemoHint = TEXT("aby rozbroić bombę");
	}
	else if (Name.StartsWith(TEXT("wheel_")))
	{
		GS->Phase = EOPRoundPhase::Buy; GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + 9.0; PC->bBuyMenu = true;
		Keep(PC->Wheel, FOPBuyWheel());
		Keep(Wp->Primary, EOPWeaponId::None); Keep(Wp->Pistol, EOPWeaponId::Pistol);
		auto Point = [this](int32 Cat, int32 Sector)
		{
			PC->Wheel.Cat = Cat;
			if (Sector >= 0)
			{
				const float Ang = FMath::DegreesToRadians(FOPBuyWheel::Angle(Sector, PC->Wheel.Count()));
				PC->Wheel.Ptr = FVector2D(FMath::Sin(Ang), -FMath::Cos(Ang)) * 80.f;
			}
		};
		if (Name == TEXT("wheel_categories")) { Wp->Flashes = 1; }
		else if (Name == TEXT("wheel_hover_rifles")) Point(-1, 2);
		else if (Name == TEXT("wheel_hover_smg")) Point(-1, 1);
		else if (Name == TEXT("wheel_pistols")) Point(0, 1);
		else if (Name == TEXT("wheel_rifles")) Point(2, 1);
		else if (Name == TEXT("wheel_grenades")) { Wp->Flashes = 1; Point(3, 1); }
		else if (Name == TEXT("wheel_expensive")) { PS->Money = 800; Point(2, 2); PC->Wheel.Deny = TEXT("Za mało pieniędzy"); PC->Wheel.DenyAt = GetWorld()->GetRealTimeSeconds(); }
		else if (Name == TEXT("wheel_owned")) { Wp->Pistol = EOPWeaponId::HeavyPistol; Point(0, 0); }
	}
	else if (Name == TEXT("scoreboard")) { PC->bScoreboard = true; }
	else if (Name == TEXT("spectating"))
	{
		PS->bAlive = false; bAlive = false;
		for (APlayerState* P : GS->PlayerArray)
		{
			AOPPlayerState* O = Cast<AOPPlayerState>(P);
			if (O && O != PS && O->Team == PS->Team && O->bAlive)
				if (AOPCharacter* C = Cast<AOPCharacter>(O->GetPawn())) { View = C; Keep(C->Health, 64); break; }
		}
	}
	else if (Name == TEXT("round_end_win") || Name == TEXT("round_end_loss"))
	{
		GS->Phase = EOPRoundPhase::RoundEnd;
		Keep(GS->LastWinner, Name == TEXT("round_end_win") ? PS->Team : (PS->Team == EOPTeam::Attack ? EOPTeam::Defend : EOPTeam::Attack));
	}
}

void AOPHUD::DemoRestore(AOPCharacter* Own)
{
	for (int32 i = DemoUndo.Num() - 1; i >= 0; --i) DemoUndo[i]();
	DemoUndo.Reset();
	DemoHint.Reset();
	// the damage flash must not fire from the health put back
	if (Own) { HurtPawn = Own; LastHp = Own->Health; }
}

void AOPHUD::DemoStep()
{
	if (!PC || OPLoading::IsActive(GetWorld())) return;
	++DemoFrame;
	if (DemoFrame < GWarm) return;
	const int32 F = (DemoFrame - GWarm) % GHold;
	const int32 Shot = (DemoFrame - GWarm) / GHold;
	if (Shot >= Wanted().Num()) { if (F == 10) PC->ConsoleCommand(TEXT("quit")); return; }
	DemoShot = Shot;
	if (F == GHold - 6)
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/ui_%dx%d_%s.png"), (int32)W, (int32)H, GNames[Wanted()[Shot]]), true, false);
}
#endif
