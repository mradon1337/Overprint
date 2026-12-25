// The deathmatch part of the HUD: place, own kills, leader and time on top, the sorted table, respawn and protection.
#include "OPHUD.h"
#include "OPDeathmatch.h"
#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPLoading.h"
#include "OPSettings.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using OPUi::A;
using OPUi::EFace;

void AOPHUD::DmTop(AOPGameState* GS, AOPPlayerState* PS)
{
	TArray<AOPPlayerState*> R;
	OPDmRanking(GS, R);
	const int32 Mine = R.IndexOfByKey(PS);
	// the one to beat: the leader, and for the leader the second
	const AOPPlayerState* Rival = R.Num() == 0 ? nullptr : (Mine == 0 ? (R.Num() > 1 ? R[1] : nullptr) : R[0]);
	const float Cx = W * 0.5f, Mid = 148.f * S, Wing = 236.f * S, Pw = Mid + 2.f * Wing, Ph = 72.f * S, X = Cx - Pw * 0.5f, Y = 12.f * S;
	const float Mx = Cx - Mid * 0.5f, Rx = Mx + Mid, Bar = FMath::Max(2.f, 3.f * S);
	Panel(X, Y, Pw, Ph, OPUi::HudPanel, OPUi::Brass);
	Rect(Mx, Y + 3.f * S, Mid, Ph - 3.f * S, A(OPUi::InkDeep, 0.70f));
	Rect(X, Y + Ph - Bar, Wing - 6.f * S, Bar, OPUi::Amber);
	Rect(Rx + 6.f * S, Y + Ph - Bar, Wing - 6.f * S - OPUi::Cut * S, Bar, OPUi::Enemy);
	const bool bLive = GS->Phase == EOPRoundPhase::Live, bEnd = GS->Phase == EOPRoundPhase::MatchEnd;
	const int32 T = FMath::Max(0, FMath::CeilToInt(GS->GetTimeLeft()));
	TextBox(FString::Printf(TEXT("%d:%02d"), T / 60, T % 60), Mx, Y + 2.f * S, Mid, 50.f * S, 50, bLive && T <= 30 ? OPUi::Danger : OPUi::Amber, 1, EFace::Cond);
	TextBox(bEnd ? FString(TEXT("NOWA GRA ZA")) : (bLive ? FString::Printf(TEXT("DO %d ZABÓJSTW"), OPDm::KillLimit) : FString(TEXT("ROZGRZEWKA"))), Mx, Y + 50.f * S, Mid, 18.f * S, OPUi::TCaption, OPUi::Muted, 1, EFace::Bold);
	if (Mine >= 0)
	{
		TextBox(FString::Printf(TEXT("%d"), PS->Kills), Mx - 76.f * S, Y, 68.f * S, Ph - Bar, 54, OPUi::Amber, 1, EFace::Cond);
		TextBox(FString::Printf(TEXT("%d. miejsce"), Mine + 1), X + 18.f * S, Y + 9.f * S, Wing - 96.f * S, 34.f * S, 28, Mine == 0 ? OPUi::AmberHi : OPUi::Text, 0, EFace::Cond);
		TextBox(TEXT("TWOJE ZABÓJSTWA"), X + 18.f * S, Y + 45.f * S, Wing - 96.f * S, 18.f * S, OPUi::TCaption, OPUi::Muted, 0, EFace::Bold);
	}
	if (Rival)
	{
		TextBox(FString::Printf(TEXT("%d"), Rival->Kills), Rx + 8.f * S, Y, 68.f * S, Ph - Bar, 54, OPUi::Enemy, 1, EFace::Cond);
		TextBox(Rival->GetPlayerName(), Rx + 80.f * S, Y + 9.f * S, Wing - 98.f * S, 34.f * S, 28, OPUi::Text, 2, EFace::Cond);
		TextBox(Mine == 0 ? TEXT("DRUGI") : TEXT("LIDER"), Rx + 80.f * S, Y + 45.f * S, Wing - 98.f * S, 18.f * S, OPUi::TCaption, OPUi::Muted, 2, EFace::Bold);
	}
}

void AOPHUD::DmScoreboard(AOPGameState* GS, AOPPlayerState* PS)
{
	TArray<AOPPlayerState*> R;
	OPDmRanking(GS, R);
	const bool bEnd = GS->Phase == EOPRoundPhase::MatchEnd;
	const float Pw = 900.f * S, X = (W - Pw) * 0.5f, Rh = 42.f * S, Hh = 34.f * S, Title = (bEnd ? 104.f : 74.f) * S;
	const float Ph = Title + Hh + 6.f * S + R.Num() * Rh + 18.f * S;
	const float Y0 = FMath::Max(100.f * S, H * 0.5f - Ph * 0.5f);
	Panel(X, Y0, Pw, Ph, OPUi::Sheet, OPUi::Brass);
	const float Ix = X + 24.f * S, Iw = Pw - 48.f * S;
	Lantern(Ix + 16.f * S, Y0 + Title * 0.5f, 42.f * S, OPUi::Amber, true, 0.24f);
	if (bEnd && R.Num())
	{
		const bool bWon = R[0] == PS;
		TextBox(bWon ? FString(TEXT("WYGRYWASZ")) : FString::Printf(TEXT("WYGRYWA %s"), *R[0]->GetPlayerName().ToUpper()), Ix + 46.f * S, Y0 + 10.f * S, Iw - 46.f * S, 56.f * S, 48, bWon ? OPUi::Amber : OPUi::Enemy, 0, EFace::Cond);
		TextBox(FString::Printf(TEXT("%d zabójstw  ·  nowa gra za %d s"), R[0]->Kills, FMath::CeilToInt(GS->GetTimeLeft())), Ix + 46.f * S, Y0 + 66.f * S, Iw - 46.f * S, 26.f * S, OPUi::TBody, OPUi::Text);
	}
	else
	{
		TextBox(TEXT("DEATHMATCH"), Ix + 46.f * S, Y0 + 12.f * S, 340.f * S, 52.f * S, 34, OPUi::Text, 0, EFace::Cond);
		TextBox(FString::Printf(TEXT("do %d zabójstw"), OPDm::KillLimit), Ix, Y0 + 12.f * S, Iw, 52.f * S, OPUi::TBody, OPUi::Muted, 2);
	}
	float Y = Y0 + Title;
	const float ColK = Iw * 0.62f, ColD = Iw * 0.78f, ColP = Iw - 14.f * S;
	auto Head = [&](const TCHAR* N, float Right) { TextBox(N, Ix, Y, Right, Hh, OPUi::TCaption, OPUi::Muted, 2, EFace::Bold); };
	Head(TEXT("ZABÓJSTWA"), ColK); Head(TEXT("ŚMIERCI"), ColD); Head(TEXT("PING"), ColP);
	Y += Hh + 6.f * S;
	for (int32 i = 0; i < R.Num(); ++i)
	{
		const AOPPlayerState* O = R[i];
		const bool bMe = O == PS;
		const float Hr = Rh - 3.f * S;
		const FLinearColor C = bMe ? OPUi::AmberHi : (O->bAlive || bEnd ? OPUi::Text : OPUi::Faint);
		Rect(Ix, Y, Iw, Hr, bMe ? OPUi::AmberDim : ((i & 1) ? OPUi::Row : OPUi::RowAlt));
		TextBox(FString::Printf(TEXT("%d."), i + 1), Ix, Y, 44.f * S, Hr, 24, i == 0 ? OPUi::Amber : OPUi::Muted, 2, EFace::Cond);
		Lantern(Ix + 66.f * S, Y + Hr * 0.5f, 26.f * S, bMe ? OPUi::Amber : OPUi::Enemy, O->bAlive || bEnd, 0.f);
		TextBox(O->GetPlayerName(), Ix + 90.f * S, Y, Iw * 0.36f, Hr, OPUi::TBody, C, 0, EFace::Bold);
		auto Num = [&](int32 V, float Right, const FLinearColor& Nc) { TextBox(FString::Printf(TEXT("%d"), V), Ix, Y, Right, Hr, 26, Nc, 2, EFace::Cond); };
		Num(O->Kills, ColK, C); Num(O->Deaths, ColD, C);
		Num(FMath::RoundToInt(O->GetPingInMilliseconds()), ColP, OPUi::Muted);
		Y += Rh;
	}
}

/** Under the timer: how long nothing can hurt the player, and that the weapon can still be changed. */
void AOPHUD::DmStatus(AOPGameState* GS, AOPPlayerState* PS, AOPCharacter* Own)
{
	if (!GS || !GS->bDeathmatch || !PS || !Own || GS->Phase != EOPRoundPhase::Live) return;
	const double Since = GS->GetServerWorldTimeSeconds() - PS->SpawnedAt;
	const float Cx = W * 0.5f;
	float Y = 94.f * S;
	if (Own->bProtected)
	{
		const float Bw = 250.f * S, Bh = 40.f * S, F = FMath::Clamp(1.f - float(Since / OPDm::ProtectTime), 0.f, 1.f);
		Panel(Cx - Bw * 0.5f, Y, Bw, Bh, OPUi::HudChip, OPUi::Text);
		TextBox(TEXT("OCHRONA"), Cx - Bw * 0.5f, Y + 2.f * S, Bw, 30.f * S, 20, OPUi::Text, 1, EFace::Bold);
		Rect(Cx - Bw * 0.5f + 12.f * S, Y + Bh - 8.f * S, (Bw - 24.f * S) * F, 4.f * S, OPUi::Text);
		Y += Bh + 8.f * S;
	}
	if (GS->DmCanChangeNow(PS) && !PC->bBuyMenu)
	{
		const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Buy][0]), T = TEXT("zmień broń");
		const float Kh = 26.f * S, Kw = KeyCapW(Key, Kh, 17), Tw = TextW(T, 18), Bw = Kw + Tw + 38.f * S, Bh = 36.f * S, X = Cx - Bw * 0.5f;
		Panel(X, Y, Bw, Bh, OPUi::HudChip);
		KeyCap(Key, X + 14.f * S, Y + (Bh - Kh) * 0.5f, Kh, 17, OPUi::Amber);
		TextBox(T, X + 24.f * S + Kw, Y, Tw + 4.f, Bh, 18, OPUi::Text);
	}
}

/** Dead in the deathmatch: when it goes on. False in the bomb mode. */
bool AOPHUD::DmDead(AOPPlayerState* PS)
{
	const AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS || !GS->bDeathmatch) return false;
	if (!PS || PS->Team == EOPTeam::None || GS->Phase != EOPRoundPhase::Live) return true;
	const float Left = FMath::Max(0.f, float(PS->RespawnAt - GS->GetServerWorldTimeSeconds()));
	const FString T = Left > 0.05f ? FString::Printf(TEXT("Odrodzenie za %.1f s"), Left) : FString(TEXT("Odradzanie"));
	const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Buy][0]);
	const float Bw = 420.f * S, Bh = 84.f * S, X = (W - Bw) * 0.5f, Y = H - OPUi::Margin * S - Bh;
	Panel(X, Y, Bw, Bh, OPUi::HudPanel, OPUi::Brass);
	TextBox(T, X, Y + 6.f * S, Bw, 46.f * S, 38, OPUi::Amber, 1, EFace::Cond);
	TextBox(FString::Printf(TEXT("%s – wybierz broń na następne życie"), *Key), X, Y + 50.f * S, Bw, 26.f * S, OPUi::TLabel, OPUi::Muted, 1);
	return true;
}

void AOPHUD::DmShots()
{
#if !UE_BUILD_SHIPPING
	// -OPDmShots: pictures of a running deathmatch (Saved/Shots/dm_*.png): HUD, protected enemy, table, wheel, death, end of the match, menu
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPDmShots"));
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!bOn || !PC || !GS || !GS->bDeathmatch || OPLoading::IsActive(GetWorld())) return;
	static double T0 = -1e9; static int32 Step = 0; static bool bDead = false, bProt = false, bEnd = false; static double EndAt = 0;
	auto Shot = [&](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/dm_%s.png"), N), true, false); UE_LOG(LogTemp, Display, TEXT("OPDMSHOT %s"), N); };
	if (GS->Phase == EOPRoundPhase::MatchEnd && !bEnd && GS->GetTimeLeft() < 7.f) { bEnd = true; EndAt = HudTime; Shot(TEXT("end")); return; }
	if (bEnd)
	{
		if (HudTime > EndAt + 1.0 && Step < 100) { Step = 100; PC->SetMenuOpen(true); OPS().GameType = 1; }
		else if (HudTime > EndAt + 2.0 && Step == 100) { Step = 101; Shot(TEXT("menu")); }
		else if (HudTime > EndAt + 3.0 && Step == 101) { Step = 102; PC->ConsoleCommand(TEXT("quit")); }
		return;
	}
	if (GS->Phase != EOPRoundPhase::Live) return;
	if (T0 < -1e8) T0 = HudTime;
	const double T = HudTime - T0;
	AOPCharacter* Own = Cast<AOPCharacter>(PC->GetPawn());
	const bool bAlive = Own && Own->IsAlive();
	if (!bDead && T > 20.0 && Own && !bAlive) { bDead = true; Shot(TEXT("dead")); return; }
	if (Step == 0 && T > 1.0 && bAlive) { Step = 1; Shot(TEXT("spawn")); }
	else if (Step == 1 && T > 25.0 && bAlive) { Step = 2; Shot(TEXT("hud")); }
	else if (Step == 2 && T > 27.0) { Step = 3; PC->bScoreboard = true; }
	else if (Step == 3 && T > 28.0) { Step = 4; Shot(TEXT("table")); }
	else if (Step == 4 && T > 29.0) { Step = 5; PC->bScoreboard = false; }
	else if (Step == 5 && T > 30.0) { Step = 6; PC->SetBuyOpen(true); }
	else if (Step == 6 && T > 31.0) { Step = 7; Shot(TEXT("wheel")); }
	else if (Step == 7 && T > 32.0) { Step = 8; PC->Wheel.Level(2); PC->Wheel.Ptr = FVector2D(80.f, 40.f); }
	else if (Step == 8 && T > 33.0) { Step = 9; Shot(TEXT("wheel_rifles")); }
	else if (Step == 9 && T > 34.0) { Step = 10; PC->SetBuyOpen(false); }
	else if (Step == 10 && T > 36.0 && !bProt && bAlive && PC->HasAuthority())
	{
		// two bots side by side in front of the player: protected and not
		int32 N = 0;
		for (TActorIterator<AOPCharacter> It(GetWorld()); It && N < 2; ++It)
		{
			if (*It == Own || !It->IsAlive()) continue;
			if (AController* C = It->GetController()) C->SetActorTickEnabled(false);
			const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
			It->SetActorLocation(Own->GetActorLocation() + Yaw.Vector() * 420.f + FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y) * (N ? 80.f : -80.f), false, nullptr, ETeleportType::TeleportPhysics);
			It->bProtected = N == 0;
			if (AOPPlayerState* P = It->GetPlayerState<AOPPlayerState>()) if (N == 0) P->SpawnedAt = GS->GetServerWorldTimeSeconds() + 5.0;
			++N;
		}
		Own->bProtected = true; bProt = true; if (AOPPlayerState* P = Own->GetPlayerState<AOPPlayerState>()) P->SpawnedAt = GS->GetServerWorldTimeSeconds(); T0 = HudTime - 100.0;
		PC->SetControlRotation(FRotator(0.f, PC->GetControlRotation().Yaw, 0.f));
	}
	else if (bProt && Step == 10 && T > 100.4) { Step = 11; Shot(TEXT("protected")); }
	else if (Step == 11 && T > 102.0)
	{
		Step = 12;
		for (TActorIterator<AController> It(GetWorld()); It; ++It) It->SetActorTickEnabled(true);
		TArray<AOPPlayerState*> R; OPDmRanking(GS, R);
		if (bAlive && PC->HasAuthority()) Own->bProtected = false;
	}
	else if (Step == 12 && T > 130.0) { Step = 13; TArray<AOPPlayerState*> R; OPDmRanking(GS, R); if (PC->HasAuthority() && R.Num()) R[0]->Kills = OPDm::KillLimit; }   // straight to the end
#endif
}
