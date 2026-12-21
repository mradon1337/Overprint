#include "OPHUD.h"
#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPGameState.h"
#include "OPBomb.h"
#include "OPMap.h"
#include "OPTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Engine/NetConnection.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerState.h"
#include "Styling/CoreStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

namespace
{
	const FLinearColor White(1, 1, 1, 1), Red(1.f, 0.25f, 0.25f, 1), Grey(0.5f, 0.5f, 0.5f, 1), Yellow(1.f, 0.85f, 0.2f, 1), Green(0.4f, 1.f, 0.5f, 1);
	const FLinearColor Panel(0.f, 0.f, 0.f, 0.6f);
	const TCHAR* TeamName(EOPTeam T) { return T == EOPTeam::Attack ? TEXT("Atak") : T == EOPTeam::Defend ? TEXT("Obrona") : TEXT("-"); }
}

const FSlateFontInfo& AOPHUD::Font(int32 Size)
{
	if (FSlateFontInfo* F = Fonts.Find(Size)) return *F;
	// canvas text needs a UFont; a plain Slate font is skipped without any warning
	if (!UiFont) UiFont = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	return Fonts.Add(Size, FSlateFontInfo(UiFont.Get(), Size * 0.75f, TEXT("Bold")));
}

FVector2D AOPHUD::Measure(const FString& T, int32 Size)
{
	if (FSlateApplication::IsInitialized())
	{
		if (FSlateRenderer* R = FSlateApplication::Get().GetRenderer())
			return R->GetFontMeasureService()->Measure(T, Font(Size));
	}
	return FVector2D(T.Len() * Size * 0.55f, Size);
}

void AOPHUD::Text(const FString& T, float X, float Y, int32 Size, const FLinearColor& C, int32 Align)
{
	if (T.IsEmpty() || !Canvas) return;
	Size = FMath::Max(8, FMath::RoundToInt(Size * S));
	if (Align != 0)
	{
		const float Wd = Measure(T, Size).X;
		X -= (Align == 1) ? Wd * 0.5f : Wd;
	}
	FCanvasTextItem Item(FVector2D(X, Y), FText::AsCultureInvariant(T), Font(Size), C);
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.9f), FVector2D(1.f, 1.f));
	Canvas->DrawItem(Item);
}

bool AOPHUD::HandleMenuClick(const FVector2D& Pos)
{
	AOPPlayerController* P = Cast<AOPPlayerController>(GetOwningPlayerController());
	if (!P) return false;
	bool bHitField = false;
	for (const FBtn& B : Btns)
	{
		if (Pos.X < B.X || Pos.X > B.X + B.W || Pos.Y < B.Y || Pos.Y > B.Y + B.H) continue;
		switch (B.Id)
		{
		case 0: P->PlayBots(); break;
		case 1: P->HostGame(true); break;
		case 2: P->JoinGame(P->IpText); break;
		case 3: P->AddSensitivity(-0.1f); break;
		case 4: P->AddSensitivity(0.1f); break;
		case 5: P->QuitGame(); break;
		case 6: bHitField = true; break;
		case 7: P->SetMenuOpen(false); break;
		}
		P->bIpFocus = bHitField;
		return true;
	}
	P->bIpFocus = false;
	return false;
}

void AOPHUD::Button(const FString& Label, float X, float Y, float Bw, float Bh, int32 Id)
{
	float Mx = -1, My = -1;
	if (PC) PC->GetMousePosition(Mx, My);
	const bool bHover = Mx >= X && Mx <= X + Bw && My >= Y && My <= Y + Bh;
	Box(X, Y, Bw, Bh, bHover ? FLinearColor(0.25f, 0.35f, 0.6f, 0.95f) : FLinearColor(0.12f, 0.12f, 0.15f, 0.95f));
	Text(Label, X + Bw * 0.5f, Y + Bh * 0.5f - 11 * S, 22, White, 1);
	Btns.Add({ X, Y, Bw, Bh, Id });
}

void AOPHUD::DrawMenu()
{
	Btns.Reset();
	Box(0, 0, W, H, FLinearColor(0, 0, 0, 0.55f));
	const float Pw = 520 * S, Bh = 52 * S, Gap = 12 * S;
	const float X = (W - Pw) * 0.5f;
	float Y = H * 0.5f - 270 * S;
	Text(TEXT("OVERPRINT"), W * 0.5f, Y, 48, White, 1);
	Y += 80 * S;
	Button(TEXT("Graj z botami"), X, Y, Pw, Bh, 0); Y += Bh + Gap;
	Button(TEXT("Hostuj grę (z botami)"), X, Y, Pw, Bh, 1); Y += Bh + Gap;
	// IP field
	const bool bFocus = PC && PC->bIpFocus;
	Box(X, Y, Pw * 0.68f, Bh, bFocus ? FLinearColor(0.2f, 0.2f, 0.28f, 0.95f) : FLinearColor(0.1f, 0.1f, 0.12f, 0.95f));
	Btns.Add({ X, Y, Pw * 0.68f, Bh, 6 });
	FString Ip = PC ? PC->IpText : FString();
	if (bFocus && FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.f) < 0.5f) Ip += TEXT("|");
	Text(Ip.IsEmpty() && !bFocus ? FString(TEXT("adres IP (np. 192.168.0.5)")) : Ip, X + 12 * S, Y + Bh * 0.5f - 11 * S, 22, Ip.IsEmpty() ? Grey : White);
	Button(TEXT("Dołącz po IP"), X + Pw * 0.7f, Y, Pw * 0.3f, Bh, 2); Y += Bh + Gap;
	// sensitivity
	const float Sw = Bh;
	Button(TEXT("-"), X, Y, Sw, Bh, 3);
	Box(X + Sw + Gap, Y, Pw - 2 * Sw - 2 * Gap, Bh, FLinearColor(0.1f, 0.1f, 0.12f, 0.95f));
	Text(FString::Printf(TEXT("Czułość: %.2f"), PC ? PC->Sensitivity : 1.f), X + Pw * 0.5f, Y + Bh * 0.5f - 11 * S, 22, White, 1);
	Button(TEXT("+"), X + Pw - Sw, Y, Sw, Bh, 4); Y += Bh + Gap;
	Button(TEXT("Wyjdź"), X, Y, Pw, Bh, 5); Y += Bh + Gap;
	Text(TEXT("Esc / F1 – zamknij menu"), W * 0.5f, Y, 18, Grey, 1);
}

void AOPHUD::DrawCrosshair(AOPCharacter* Ch)
{
	UOPWeaponComponent* Wp = Ch ? Ch->Weapon.Get() : nullptr;
	if (!Wp) return;
	const float Cx = W * 0.5f, Cy = H * 0.5f;
	const bool bSniper = Wp->GetCurrent() == EOPWeaponId::Sniper;
	if (bSniper && Wp->IsScoped())
	{
		const float Side = H;
		const float L = (W - Side) * 0.5f;
		const FLinearColor Blk(0, 0, 0, 1);
		Box(0, 0, L, H, Blk); Box(W - L, 0, L, H, Blk);
		DrawLine(L, Cy, W - L, Cy, Blk, FMath::Max(1.f, S));
		DrawLine(Cx, 0, Cx, H, Blk, FMath::Max(1.f, S));
		return;
	}
	if (bSniper) return;
	if (Wp->GetCurrent() == EOPWeaponId::None) return;
	float Fov = 90.f;
	if (PC && PC->PlayerCameraManager) Fov = PC->PlayerCameraManager->GetFOVAngle();
	const float Spread = Wp->GetSpread();
	const float PxPerRad = (W * 0.5f) / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f));
	const float Gap = FMath::Max(3.f * S, FMath::Tan(FMath::DegreesToRadians(Spread)) * PxPerRad);
	const float Len = 9 * S, T = FMath::Max(2.f, 2 * S);
	const FLinearColor Blk(0, 0, 0, 0.9f), Col(0.2f, 1.f, 0.4f, 1.f);
	auto Bar = [&](float X, float Y, float Bw, float Bh)
	{
		Box(X - 1, Y - 1, Bw + 2, Bh + 2, Blk);
		Box(X, Y, Bw, Bh, Col);
	};
	Bar(Cx - T * 0.5f, Cy - Gap - Len, T, Len);
	Bar(Cx - T * 0.5f, Cy + Gap, T, Len);
	Bar(Cx - Gap - Len, Cy - T * 0.5f, Len, T);
	Bar(Cx + Gap, Cy - T * 0.5f, Len, T);

	const double Age = GetWorld()->GetTimeSeconds() - Wp->LastHitTime;
	if (Age >= 0 && Age < 0.15)
	{
		const FLinearColor Hc = Wp->bLastHitHead ? FLinearColor(1.f, 0.2f, 0.2f, 1.f) : White;
		const float A = 6 * S, B = 14 * S, Th = FMath::Max(2.f, 2 * S);
		DrawLine(Cx - A, Cy - A, Cx - B, Cy - B, Hc, Th);
		DrawLine(Cx + A, Cy - A, Cx + B, Cy - B, Hc, Th);
		DrawLine(Cx - A, Cy + A, Cx - B, Cy + B, Hc, Th);
		DrawLine(Cx + A, Cy + A, Cx + B, Cy + B, Hc, Th);
	}
}

void AOPHUD::DrawStatus(AOPCharacter* Ch, AOPPlayerState* PS)
{
	if (!Ch) return;
	const float M = 30 * S;
	const int32 Hp = FMath::Max(0, Ch->Health);
	Text(FString::Printf(TEXT("%d"), Hp), M, H - 100 * S, 60, Hp > 30 ? White : Red);
	Text(TEXT("HP"), M + 120 * S, H - 70 * S, 24, Grey);
	if (PS) Text(FString::Printf(TEXT("$%d"), PS->Money), M, H - 150 * S, 32, Green);
	if (Ch->bHasBomb) Text(TEXT("[ BOMBA ]"), M, H - 185 * S, 26, Yellow);

	UOPWeaponComponent* Wp = Ch->Weapon.Get();
	if (!Wp) return;
	const float Rx = W - M;
	const EOPWeaponId Cur = Wp->GetCurrent();
	if (Cur != EOPWeaponId::None)
	{
		Text(FString::Printf(TEXT("%d / %d"), Wp->GetAmmo(), Wp->GetReserve()), Rx, H - 100 * S, 52, Wp->GetAmmo() == 0 ? Red : White, 2);
		Text(OPWeapon(Cur).Name, Rx, H - 135 * S, 26, Grey, 2);
		if (Wp->IsReloading()) Text(TEXT("PRZEŁADOWANIE"), W * 0.5f, H * 0.5f + 60 * S, 26, Yellow, 1);
	}
	// utility, right side
	const EOPSlot Sl = Wp->GetSlot();
	float Y = H - 250 * S;
	auto Util = [&](const TCHAR* N, int32 Cnt, EOPSlot S2)
	{
		if (Cnt <= 0) return;
		Text(FString::Printf(TEXT("%s x%d"), N, Cnt), Rx, Y, 24, Sl == S2 ? Yellow : Grey, 2);
		Y -= 30 * S;
	};
	Util(TEXT("Ładunek [5]"), Wp->Charges, EOPSlot::Charge);
	Util(TEXT("Błysk [4]"), Wp->Flashes, EOPSlot::Flash);
	Util(TEXT("Dym [3]"), Wp->Smokes, EOPSlot::Smoke);
}

void AOPHUD::DrawTop(AOPPlayerState* PS)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const EOPTeam My = PS ? PS->Team : EOPTeam::None;
	const int32 Own = (My == EOPTeam::Defend) ? GS->ScoreDefend : GS->ScoreAttack;
	const int32 Enemy = (My == EOPTeam::Defend) ? GS->ScoreAttack : GS->ScoreDefend;
	int32 AliveOwn = 0, AliveEnemy = 0;
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* O = Cast<AOPPlayerState>(P);
		if (!O || !O->bAlive || O->Team == EOPTeam::None) continue;
		if (O->Team == My) ++AliveOwn; else ++AliveEnemy;
	}
	const float Cx = W * 0.5f;
	Box(Cx - 150 * S, 0, 300 * S, 70 * S, Panel);
	Text(FString::Printf(TEXT("%d"), Own), Cx - 110 * S, 8 * S, 34, FLinearColor(0.3f, 0.6f, 1.f), 1);
	Text(FString::Printf(TEXT("%d"), Enemy), Cx + 110 * S, 8 * S, 34, FLinearColor(1.f, 0.3f, 0.4f), 1);
	if (GS->Phase == EOPRoundPhase::Planted)
	{
		// too wide for the space between the scores, so the clock place only says BOMBA and the full text is the banner below
		Text(TEXT("BOMBA"), Cx, 10 * S, 28, Red, 1);
		Text(TEXT("BOMBA PODŁOŻONA"), Cx, 90 * S, 36, Red, 1);
	}
	else
	{
		const int32 T = FMath::Max(0, FMath::CeilToInt(GS->GetTimeLeft()));
		Text(FString::Printf(TEXT("%d:%02d"), T / 60, T % 60), Cx, 8 * S, 34, White, 1);
	}
	Text(FString::Printf(TEXT("żywi %d – %d"), AliveOwn, AliveEnemy), Cx, 46 * S, 18, Grey, 1);

	const TCHAR* Banner = nullptr; FLinearColor Bc = White; FString Tmp;
	switch (GS->Phase)
	{
	case EOPRoundPhase::Buy: Banner = TEXT("CZAS ZAKUPÓW"); Bc = Yellow; break;
	case EOPRoundPhase::Warmup: Banner = TEXT("ROZGRZEWKA"); Bc = Grey; break;
	case EOPRoundPhase::RoundEnd:
	case EOPRoundPhase::MatchEnd:
		Tmp = (GS->Phase == EOPRoundPhase::MatchEnd ? TEXT("KONIEC MECZU – ") : TEXT("")) + FString(GS->LastWinner == My ? TEXT("WYGRANA RUNDA") : GS->LastWinner == EOPTeam::None ? TEXT("REMIS") : TEXT("PRZEGRANA RUNDA"));
		Banner = *Tmp; Bc = (GS->LastWinner == My) ? Green : Red; break;
	default: break;
	}
	if (Banner) Text(Banner, Cx, 90 * S, 36, Bc, 1);
}

void AOPHUD::DrawKillFeed()
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const double Now = GetWorld()->GetTimeSeconds();
	float Y = 20 * S;
	for (const FOPKill& K : GS->Kills)
	{
		const double Age = FMath::Max(0.0, Now - K.Time);
		if (Age > 6.0) continue;
		const float A = Age > 5.0 ? float(6.0 - Age) : 1.f;
		const FLinearColor Kc = K.KillerTeam == EOPTeam::Attack ? FLinearColor(1.f, 0.8f, 0.3f, A) : FLinearColor(0.4f, 0.7f, 1.f, A);
		const FLinearColor Vc = K.VictimTeam == EOPTeam::Attack ? FLinearColor(1.f, 0.8f, 0.3f, A) : FLinearColor(0.4f, 0.7f, 1.f, A);
		const float Rx = W - 20 * S;
		float X = Rx;
		const int32 Sz = 20;
		const FString V = K.Victim, Wn = FString::Printf(TEXT(" [%s] "), *K.Weapon);
		const FString Hd = K.bHead ? TEXT(" GŁOWA") : TEXT("");
		const float Sc = Sz * S;
		const float Wv = Measure(V, FMath::RoundToInt(Sc)).X, Ww = Measure(Wn, FMath::RoundToInt(Sc)).X, Wh = Measure(Hd, FMath::RoundToInt(Sc)).X;
		Box(Rx - (Wv + Ww + Wh + Measure(K.Killer, FMath::RoundToInt(Sc)).X) - 8 * S, Y - 2 * S, (Wv + Ww + Wh + Measure(K.Killer, FMath::RoundToInt(Sc)).X) + 14 * S, Sc + 8 * S, FLinearColor(0, 0, 0, 0.45f * A));
		if (K.bHead) { Text(Hd, X, Y, Sz, FLinearColor(1.f, 0.3f, 0.3f, A), 2); X -= Wh; }
		Text(V, X, Y, Sz, Vc, 2); X -= Wv;
		Text(Wn, X, Y, Sz, FLinearColor(0.8f, 0.8f, 0.8f, A), 2); X -= Ww;
		Text(K.Killer, X, Y, Sz, Kc, 2);
		Y += 30 * S;
	}
}

void AOPHUD::DrawHints(AOPCharacter* Me, AOPPlayerState* PS)
{
	if (!Me || !Me->IsAlive()) return;
	UWorld* Wd = GetWorld();
	AOPGameState* GS = Wd->GetGameState<AOPGameState>();
	if (!GS) return;
	const double Now = Wd->GetTimeSeconds();
	if (Now >= NextBombSearch)
	{
		NextBombSearch = Now + 0.5;
		BombCache = nullptr;
		for (TActorIterator<AOPBomb> It(Wd); It; ++It) { BombCache = *It; break; }
	}
	FString Hint;
	AOPBomb* Bomb = BombCache.Get();
	if (Bomb && Bomb->bPlanted)
	{
		if (PS && PS->Team == EOPTeam::Defend && FVector::DistSquared(Bomb->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(250.f))
			Hint = TEXT("Przytrzymaj E, aby rozbroić");
	}
	else if (Me->bHasBomb && GS->Phase == EOPRoundPhase::Live)
	{
		if (AOPMap* Map = AOPMap::Get(Wd))
			if (Map->GetBombsite(Me->GetActorLocation()) >= 0) Hint = TEXT("Przytrzymaj E, aby podłożyć");
	}
	if (!Hint.IsEmpty()) Text(Hint, W * 0.5f, H * 0.62f, 28, Yellow, 1);

	if (GS->UsePlayer && PS && GS->UsePlayer == PS && GS->UseProgress > 0.f)
	{
		const float Bw = 360 * S, Bh = 18 * S, X = (W - Bw) * 0.5f, Y = H * 0.68f;
		Box(X - 2, Y - 2, Bw + 4, Bh + 4, FLinearColor(0, 0, 0, 0.8f));
		Box(X, Y, Bw * FMath::Clamp(GS->UseProgress, 0.f, 1.f), Bh, Yellow);
		Text(Bomb && Bomb->bPlanted ? TEXT("Rozbrajanie...") : TEXT("Podkładanie..."), W * 0.5f, Y - 32 * S, 22, White, 1);
	}
}

void AOPHUD::DrawNames(AOPPlayerState* PS)
{
	if (!PS || !PC) return;
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* O = Cast<AOPPlayerState>(P);
		if (!O || O == PS || O->Team != PS->Team || !O->bAlive) continue;
		APawn* Pw = O->GetPawn();
		if (!Pw || Pw == PC->GetViewTarget()) continue;
		FVector2D Sp;
		if (PC->ProjectWorldLocationToScreen(Pw->GetActorLocation() + FVector(0, 0, 115.f), Sp, false))
			Text(O->GetPlayerName(), Sp.X, Sp.Y - 14 * S, 18, FLinearColor(0.3f, 0.65f, 1.f), 1);
	}
}

void AOPHUD::DrawBuy(AOPPlayerState* PS)
{
	const float Pw = 460 * S, X = 40 * S, Y0 = H * 0.5f - 200 * S;
	Box(X, Y0, Pw, 400 * S, FLinearColor(0, 0, 0, 0.7f));
	Text(TEXT("SKLEP  (B – zamknij)"), X + 16 * S, Y0 + 10 * S, 26, Yellow);
	const int32 Money = PS ? PS->Money : 0;
	for (int32 i = 1; i <= 8; ++i)
	{
		const EOPItem It = static_cast<EOPItem>(static_cast<int32>(EOPItem::HeavyPistol) + i - 1);
		const int32 Price = OPItemPrice(It);
		const FLinearColor C = Money >= Price ? White : Grey;
		const float Y = Y0 + 55 * S + (i - 1) * 40 * S;
		Text(FString::Printf(TEXT("[%d]  %s"), i, *OPItemName(It)), X + 16 * S, Y, 24, C);
		Text(FString::Printf(TEXT("$%d"), Price), X + Pw - 16 * S, Y, 24, Money >= Price ? Green : Grey, 2);
	}
	Text(FString::Printf(TEXT("Masz: $%d"), Money), X + 16 * S, Y0 + 370 * S - 10 * S, 22, Green);
}

void AOPHUD::DrawScoreboard(AOPPlayerState* PS)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const float Pw = 900 * S, X = (W - Pw) * 0.5f;
	Box(X, 120 * S, Pw, H - 240 * S, FLinearColor(0, 0, 0, 0.75f));
	float Y = 135 * S;
	const EOPTeam My = PS ? PS->Team : EOPTeam::Attack;
	const EOPTeam Order[2] = { My == EOPTeam::None ? EOPTeam::Attack : My, (My == EOPTeam::Defend) ? EOPTeam::Attack : EOPTeam::Defend };
	for (EOPTeam T : Order)
	{
		TArray<AOPPlayerState*> L;
		for (APlayerState* P : GS->PlayerArray)
			if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team == T) L.Add(O);
		L.Sort([](const AOPPlayerState& A, const AOPPlayerState& B) { return A.Kills > B.Kills; });
		const bool bOwn = (T == My);
		const FLinearColor Hc = bOwn ? FLinearColor(0.3f, 0.65f, 1.f) : FLinearColor(1.f, 0.3f, 0.4f);
		Text(FString::Printf(TEXT("%s%s"), TeamName(T), bOwn ? TEXT(" (Twoja drużyna)") : TEXT("")), X + 16 * S, Y, 24, Hc);
		Text(TEXT("Zab."), X + Pw * 0.55f, Y, 20, Grey, 2);
		Text(TEXT("Śm."), X + Pw * 0.65f, Y, 20, Grey, 2);
		if (bOwn) Text(TEXT("Kasa"), X + Pw * 0.8f, Y, 20, Grey, 2);
		Text(TEXT("Ping"), X + Pw - 16 * S, Y, 20, Grey, 2);
		Y += 34 * S;
		for (AOPPlayerState* O : L)
		{
			const FLinearColor C = O == PS ? Yellow : (O->bAlive ? White : Grey);
			Text(O->GetPlayerName(), X + 16 * S, Y, 20, C);
			Text(FString::Printf(TEXT("%d"), O->Kills), X + Pw * 0.55f, Y, 20, C, 2);
			Text(FString::Printf(TEXT("%d"), O->Deaths), X + Pw * 0.65f, Y, 20, C, 2);
			if (bOwn) Text(FString::Printf(TEXT("$%d"), O->Money), X + Pw * 0.8f, Y, 20, Green, 2);
			Text(FString::Printf(TEXT("%d"), FMath::RoundToInt(O->GetPingInMilliseconds())), X + Pw - 16 * S, Y, 20, C, 2);
			Y += 28 * S;
		}
		Y += 24 * S;
	}
}

void AOPHUD::DrawNet(AOPPlayerState* PS)
{
	const float Dt = FApp::GetDeltaTime();
	if (Dt > 0.f) Fps = Fps <= 0.f ? 1.f / Dt : FMath::Lerp(Fps, 1.f / Dt, 0.05f);
	const float Ping = PS ? PS->GetPingInMilliseconds() : 0.f;
	float Loss = 0.f;
	if (PC)
		if (UNetConnection* Conn = PC->GetNetConnection())
			Loss = FMath::Max(Conn->GetInLossPercentage().GetLossPercentage(), Conn->GetOutLossPercentage().GetLossPercentage()) * 100.f;
	Text(FString::Printf(TEXT("FPS %d   ping %d ms   strata %.0f%%"), FMath::RoundToInt(Fps), FMath::RoundToInt(Ping), Loss), 12 * S, 8 * S, 16, FLinearColor(0.8f, 0.8f, 0.8f, 0.8f));
}

void AOPHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	PC = Cast<AOPPlayerController>(GetOwningPlayerController());
	if (!PC) return;
	W = Canvas->ClipX; H = Canvas->ClipY; S = H / 1080.f;
	AOPPlayerState* PS = PC->GetPlayerState<AOPPlayerState>();
	AOPCharacter* Own = Cast<AOPCharacter>(PC->GetPawn());
	AOPCharacter* View = PC->GetViewChar();
	const bool bAlive = Own && Own->IsAlive();

	DrawTop(PS);
	DrawKillFeed();
	DrawNet(PS);
	DrawNames(PS);
	if (View) { DrawCrosshair(View); }
	if (bAlive) { DrawStatus(Own, PS); DrawHints(Own, PS); }
	else
	{
		if (PS) Text(FString::Printf(TEXT("$%d"), PS->Money), 30 * S, H - 100 * S, 36, Green);
		if (View && View != Own) Text(FString::Printf(TEXT("Obserwujesz: %s  (LPM – następny)"), View->GetPlayerState() ? *View->GetPlayerState()->GetPlayerName() : TEXT("?")), W * 0.5f, H - 120 * S, 26, White, 1);
		else Text(TEXT("Nie żyjesz"), W * 0.5f, H - 120 * S, 26, Red, 1);
	}
	if (PC->bBuyMenu && !PC->bMenu) DrawBuy(PS);
	if (PC->bScoreboard && !PC->bMenu) DrawScoreboard(PS);

	if (Own && Own->IsAlive())
	{
		const float Fa = Own->GetFlashAlpha();
		if (Fa > 0.f) Box(0, 0, W, H, FLinearColor(1, 1, 1, FMath::Clamp(Fa, 0.f, 1.f)));
	}
	if (PC->bMenu) DrawMenu();
}
