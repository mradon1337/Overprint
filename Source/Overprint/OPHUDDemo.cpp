#include "OPHUD.h"

// Test pictures of the interface (not in Shipping).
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
	const TCHAR* GNames[] = { TEXT("hud"), TEXT("low_health"), TEXT("bomb_planted"), TEXT("defusing"), TEXT("buy"), TEXT("scoreboard"),
		TEXT("spectating"), TEXT("round_end_win"), TEXT("round_end_loss"), TEXT("loading") };
	constexpr int32 GNum = UE_ARRAY_COUNT(GNames);
	constexpr int32 GWarm = 240, GHold = 45;   // frames before the first picture and per picture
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
	const FString Name = GNames[FMath::Min(DemoShot, GNum - 1)];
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
	else if (Name == TEXT("buy")) { GS->Phase = EOPRoundPhase::Buy; GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + 9.0; PC->bBuyMenu = true; }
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
	if (Shot >= GNum) { if (F == 10) PC->ConsoleCommand(TEXT("quit")); return; }
	DemoShot = Shot;
	if (F == GHold - 6)
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/ui_%dx%d_%s.png"), (int32)W, (int32)H, GNames[Shot]), true, false);
}
#endif
