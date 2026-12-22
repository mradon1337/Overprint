#include "OPHUD.h"
#include "CanvasItem.h"
#include "Camera/PlayerCameraManager.h"
#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPGameState.h"
#include "OPBomb.h"
#include "OPGrenade.h"
#include "OPUi.h"
#include "OPLoading.h"
#include "OPSettings.h"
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
	const FLinearColor& cHudText = OPUi::Text;
	const FLinearColor White(1, 1, 1, 1);
	const TCHAR* TeamName(EOPTeam T) { return T == EOPTeam::Attack ? TEXT("Atak") : T == EOPTeam::Defend ? TEXT("Obrona") : TEXT("-"); }
	FLinearColor A(const FLinearColor& C, float Alpha) { FLinearColor R = C; R.A *= Alpha; return R; }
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


// ---------------------------------------------------------------------------------------------------- building blocks

void AOPHUD::Rect(float X, float Y, float Bw, float Bh, const FLinearColor& C)
{
	DrawRect(C, FMath::RoundToFloat(X), FMath::RoundToFloat(Y), FMath::RoundToFloat(Bw), FMath::RoundToFloat(Bh));
}

void AOPHUD::PanelBox(float X, float Y, float Bw, float Bh, const FLinearColor& Bg, const FLinearColor* Top)
{
	Rect(X, Y, Bw, Bh, Bg);
	if (Top) Rect(X, Y, Bw, FMath::Max(2.f, 3.f * S), *Top);
}

float AOPHUD::TextW(const FString& T, int32 Size) { return Measure(T, FMath::Max(8, FMath::RoundToInt(Size * S))).X; }

void AOPHUD::TextBox(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align)
{
	if (T.IsEmpty()) return;
	if (Bw > 0.f) while (Size > 11 && TextW(T, Size) > Bw) --Size;
	const float Ax = Align == 0 ? X : (Align == 1 ? X + Bw * 0.5f : X + Bw);
	Text(T, Ax, Y + Bh * 0.5f - Size * S * 0.60f, Size, C, Align);
}

void AOPHUD::KeyCap(const FString& K, float X, float Y, float Hh, int32 Size, const FLinearColor& C, float* OutW)
{
	const float Wd = FMath::Max(Hh, TextW(K, Size) + 14.f * S);
	Rect(X, Y, Wd, Hh, OPUi::Btn);
	Rect(X, Y + Hh - FMath::Max(1.f, S), Wd, FMath::Max(1.f, S), C);
	TextBox(K, X, Y, Wd, Hh, Size, C, 1);
	if (OutW) *OutW = Wd;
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
	OPDrawCrosshair(this, Cx, Cy, FMath::Tan(FMath::DegreesToRadians(Spread)) * PxPerRad, S);

	const double Age = GetWorld()->GetTimeSeconds() - Wp->LastHitTime;
	if (Age >= 0 && Age < (Wp->LastHitKind >= 2 ? 0.35 : 0.15))
	{
		// body: white, head: warm yellow, kill: larger gold marker that stays a bit longer (never red/blue = team colours)
		const bool bKill = Wp->LastHitKind >= 2;
		const FLinearColor Hc = bKill ? FLinearColor(1.f, 0.78f, 0.15f, 1.f) : (Wp->bLastHitHead ? FLinearColor(1.f, 0.9f, 0.3f, 1.f) : White);
		const float Grow = bKill ? 1.5f : (Wp->bLastHitHead ? 1.2f : 1.f);
		const float A = 6 * S * Grow, B = 14 * S * Grow, Th = FMath::Max(2.f, 2 * S) * (bKill ? 1.3f : 1.f);
		DrawLine(Cx - A, Cy - A, Cx - B, Cy - B, Hc, Th);
		DrawLine(Cx + A, Cy - A, Cx + B, Cy - B, Hc, Th);
		DrawLine(Cx - A, Cy + A, Cx - B, Cy + B, Hc, Th);
		DrawLine(Cx + A, Cy + A, Cx + B, Cy + B, Hc, Th);
	}
}


void AOPHUD::DrawStatus(AOPCharacter* Ch, AOPPlayerState* PS)
{
	if (!Ch) return;
	const float M = 28.f * S, Pw = 340.f * S, Ph = 120.f * S;
	const float X = M, Y = H - M - Ph, Pad = 18.f * S;
	const int32 Hp = FMath::Max(0, Ch->Health);
	const FLinearColor Hc = Hp > 50 ? cHudText : (Hp > 30 ? OPUi::Warn : OPUi::Danger);
	PanelBox(X, Y, Pw, Ph, OPUi::HudPanel, &OPUi::Accent);
	Text(TEXT("ZDROWIE"), X + Pad, Y + 14.f * S, 16, OPUi::Muted);
	Text(FString::Printf(TEXT("%d"), Hp), X + Pad, Y + 30.f * S, 58, Hc);
	const float By = Y + Ph - 24.f * S, Bw = Pw - 2.f * Pad;
	Rect(X + Pad, By, Bw, 8.f * S, OPUi::Track);
	Rect(X + Pad, By, Bw * FMath::Clamp(Hp / 100.f, 0.f, 1.f), 8.f * S, Hp > 50 ? OPUi::Accent : Hc);
	if (PS)
	{
		TextBox(TEXT("KASA"), X + Pad, Y + 12.f * S, Pw - 2.f * Pad, 20.f * S, 16, OPUi::Muted, 2);
		TextBox(FString::Printf(TEXT("$%d"), PS->Money), X + Pad, Y + 32.f * S, Pw - 2.f * Pad, 40.f * S, 34, OPUi::Accent, 2);
	}
	if (Ch->bHasBomb)
	{
		const float Cw = TextW(TEXT("NOSISZ BOMBĘ"), 20) + 28.f * S, Cy = Y - 46.f * S;
		PanelBox(X, Cy, Cw, 38.f * S, OPUi::HudChip, nullptr);
		Rect(X, Cy, 4.f * S, 38.f * S, OPUi::Warn);
		TextBox(TEXT("NOSISZ BOMBĘ"), X + 4.f * S, Cy, Cw - 4.f * S, 38.f * S, 20, OPUi::Warn, 1);
	}

	UOPWeaponComponent* Wp = Ch->Weapon.Get();
	if (!Wp) return;
	const float Rw = 360.f * S, Rx = W - M - Rw;
	const EOPWeaponId Cur = Wp->GetCurrent();
	PanelBox(Rx, Y, Rw, Ph, OPUi::HudPanel, &OPUi::Accent);
	if (Cur != EOPWeaponId::None)
	{
		const int32 Ammo = Wp->GetAmmo();
		const int32 Mag = FMath::Max(1, OPWeapon(Cur).Mag);
		const FLinearColor Ac = Ammo == 0 ? OPUi::Danger : (Ammo * 4 <= Mag ? OPUi::Warn : cHudText);
		TextBox(OPWeapon(Cur).Name, Rx + Pad, Y + 10.f * S, Rw - 2.f * Pad, 26.f * S, 20, OPUi::Muted);
		const FString Big = FString::Printf(TEXT("%d"), Ammo);
		Text(Big, Rx + Pad, Y + 30.f * S, 56, Ac);
		Text(FString::Printf(TEXT("/ %d"), Wp->GetReserve()), Rx + Pad + TextW(Big, 56) + 14.f * S, Y + 58.f * S, 30, OPUi::Muted);
		const float Tw = Rw - 2.f * Pad, Ty = Y + Ph - 24.f * S;
		Rect(Rx + Pad, Ty, Tw, 8.f * S, OPUi::Track);
		Rect(Rx + Pad, Ty, Tw * FMath::Clamp((float)Ammo / Mag, 0.f, 1.f), 8.f * S, Ammo == 0 ? OPUi::Danger : (Ammo * 4 <= Mag ? OPUi::Warn : OPUi::Accent));
		if (Wp->IsReloading())
		{
			const float Cw = TextW(TEXT("PRZEŁADOWANIE"), 22) + 36.f * S;
			PanelBox(W * 0.5f - Cw * 0.5f, H * 0.5f + 70.f * S, Cw, 40.f * S, OPUi::HudChip, nullptr);
			TextBox(TEXT("PRZEŁADOWANIE"), W * 0.5f - Cw * 0.5f, H * 0.5f + 70.f * S, Cw, 40.f * S, 22, OPUi::Warn, 1);
		}
	}
	// utility (smoke, flash, charge): chips above the weapon panel
	const EOPSlot Sl = Wp->GetSlot();
	float Cy = Y - 46.f * S;
	auto Util = [&](const TCHAR* N, int32 Cnt, EOPSlot S2, EOPAction Act)
	{
		if (Cnt <= 0) return;
		const bool bSel = Sl == S2;
		const float Cw = 250.f * S, Chh = 38.f * S, Cl = Rx + Rw - Cw;
		PanelBox(Cl, Cy, Cw, Chh, OPUi::HudChip, nullptr);
		if (bSel) Rect(Cl, Cy, 4.f * S, Chh, OPUi::Accent);
		float Kw = 0.f;
		KeyCap(OPKeyName(OPS().Keys[(int32)Act][0]), Cl + 12.f * S, Cy + 5.f * S, Chh - 10.f * S, 17, bSel ? OPUi::Accent : OPUi::Muted, &Kw);
		const float Tx = Cl + 12.f * S + Kw + 10.f * S;
		TextBox(N, Tx, Cy, Cl + Cw - 60.f * S - Tx, Chh, 19, bSel ? OPUi::Accent : cHudText, 0);
		TextBox(FString::Printf(TEXT("×%d"), Cnt), Cl + Cw - 14.f * S - 40.f * S, Cy, 40.f * S, Chh, 19, bSel ? OPUi::Accent : OPUi::Muted, 2);
		Cy -= Chh + 6.f * S;
	};
	Util(TEXT("Ładunek"), Wp->Charges, EOPSlot::Charge, EOPAction::Slot5);
	Util(TEXT("Błysk"), Wp->Flashes, EOPSlot::Flash, EOPAction::Slot4);
	Util(TEXT("Dym"), Wp->Smokes, EOPSlot::Smoke, EOPAction::Slot3);
}

void AOPHUD::DrawTop(AOPPlayerState* PS)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const EOPTeam My = PS ? PS->Team : EOPTeam::None;
	const EOPTeam Other = (My == EOPTeam::Defend) ? EOPTeam::Attack : EOPTeam::Defend;
	const int32 Own = (My == EOPTeam::Defend) ? GS->ScoreDefend : GS->ScoreAttack;
	const int32 EnemyScore = (My == EOPTeam::Defend) ? GS->ScoreAttack : GS->ScoreDefend;
	int32 AliveOwn = 0, AliveEnemy = 0, TotOwn = 0, TotEnemy = 0;
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* O = Cast<AOPPlayerState>(P);
		if (!O || O->Team == EOPTeam::None) continue;
		if (O->Team == My) { ++TotOwn; if (O->bAlive) ++AliveOwn; } else { ++TotEnemy; if (O->bAlive) ++AliveEnemy; }
	}
	const bool bPlanted = GS->Phase == EOPRoundPhase::Planted;
	const float Cx = W * 0.5f, Pw = 440.f * S, Ph = 66.f * S, X = Cx - Pw * 0.5f, Y = 14.f * S;
	PanelBox(X, Y, Pw, Ph, OPUi::HudPanel, nullptr);
	const float Pulse = bPlanted ? 0.55f + 0.45f * FMath::Abs(FMath::Sin(HudTime * 5.f)) : 1.f;
	const float Bar = FMath::Max(2.f, 3.f * S);
	Rect(X, Y, Pw * 0.5f, Bar, OPUi::Ally);
	Rect(X + Pw * 0.5f, Y, Pw * 0.5f, Bar, bPlanted ? A(OPUi::Danger, Pulse) : OPUi::Enemy);
	TextBox(FString::Printf(TEXT("%d"), Own), X, Y + 6.f * S, Pw * 0.34f, 40.f * S, 40, OPUi::Ally, 1);
	TextBox(FString::Printf(TEXT("%d"), EnemyScore), X + Pw * 0.66f, Y + 6.f * S, Pw * 0.34f, 40.f * S, 40, OPUi::Enemy, 1);
	TextBox(TeamName(My), X, Y + 42.f * S, Pw * 0.34f, 20.f * S, 16, OPUi::Muted, 1);
	TextBox(TeamName(Other), X + Pw * 0.66f, Y + 42.f * S, Pw * 0.34f, 20.f * S, 16, OPUi::Muted, 1);
	const int32 T = FMath::Max(0, FMath::CeilToInt(GS->GetTimeLeft()));
	TextBox(FString::Printf(TEXT("%d:%02d"), T / 60, T % 60), X + Pw * 0.34f, Y + 6.f * S, Pw * 0.32f, 40.f * S, 40,
		bPlanted ? A(OPUi::Danger, 0.7f + 0.3f * Pulse) : (T <= 10 && GS->Phase == EOPRoundPhase::Live ? OPUi::Warn : cHudText), 1);
	TextBox(bPlanted ? FString(TEXT("BOMBA")) : (GS->Round > 0 ? FString::Printf(TEXT("RUNDA %d"), GS->Round) : FString()), X + Pw * 0.34f, Y + 42.f * S, Pw * 0.32f, 20.f * S, 16, bPlanted ? OPUi::Danger : OPUi::Muted, 1);

	// players alive: one pip per player
	auto Pips = [&](float Mid, int32 Alive, int32 Tot, const FLinearColor& C)
	{
		const int32 N = FMath::Max(5, Tot);
		const float Pw2 = 20.f * S, Gap = 5.f * S, Ph2 = 7.f * S, Tw = N * Pw2 + (N - 1) * Gap;
		for (int32 i = 0; i < N; ++i) Rect(Mid - Tw * 0.5f + i * (Pw2 + Gap), Y + Ph + 7.f * S, Pw2, Ph2, i < Alive ? C : OPUi::Track);
	};
	Pips(X + Pw * 0.17f, AliveOwn, TotOwn, OPUi::Ally);
	Pips(X + Pw * 0.83f, AliveEnemy, TotEnemy, OPUi::Enemy);

	const TCHAR* Banner = nullptr; FLinearColor Bc = cHudText; FString Tmp;
	switch (GS->Phase)
	{
	case EOPRoundPhase::Buy: Banner = TEXT("CZAS ZAKUPÓW"); Bc = OPUi::Warn; break;
	case EOPRoundPhase::Warmup: Banner = TEXT("ROZGRZEWKA"); Bc = OPUi::Muted; break;
	case EOPRoundPhase::Planted: Banner = TEXT("BOMBA PODŁOŻONA"); Bc = OPUi::Danger; break;
	case EOPRoundPhase::RoundEnd:
	case EOPRoundPhase::MatchEnd:
		Tmp = (GS->Phase == EOPRoundPhase::MatchEnd ? TEXT("KONIEC MECZU – ") : TEXT("")) + FString(GS->LastWinner == My ? TEXT("WYGRANA RUNDA") : GS->LastWinner == EOPTeam::None ? TEXT("REMIS") : TEXT("PRZEGRANA RUNDA"));
		Banner = *Tmp; Bc = (GS->LastWinner == My) ? OPUi::Accent : OPUi::Danger; break;
	default: break;
	}
	if (Banner)
	{
		const float Bw = TextW(Banner, 26) + 48.f * S, Bh = 44.f * S, By = Y + Ph + 24.f * S;
		PanelBox(Cx - Bw * 0.5f, By, Bw, Bh, OPUi::HudChip, nullptr);
		Rect(Cx - Bw * 0.5f, By + Bh - Bar, Bw, Bar, Bc);
		TextBox(Banner, Cx - Bw * 0.5f, By, Bw, Bh - Bar, 26, Bc, 1);
	}
}

void AOPHUD::DrawKillFeed(AOPPlayerState* PS)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const FString Me = PS ? PS->GetPlayerName() : FString();
	const EOPTeam MyTeam = PS ? PS->Team : EOPTeam::None;
	float Y = 20.f * S;
	const float Rh = 38.f * S, Rx = W - 24.f * S, Pad = 14.f * S;
	for (const FOPKill& K : GS->Kills)
	{
		const double Age = FMath::Max(0.0, Now - K.Time);
		if (Age > 6.0) continue;
		{ static int32 N = 0; if (N < 3) { ++N; UE_LOG(LogTemp, Display, TEXT("OPFXEV killfeed #%d head=%d"), N, K.bHead ? 1 : 0); } }
		const float Al = Age > 5.0 ? float(6.0 - Age) : 1.f;
		auto Tc = [&](EOPTeam T) { return A(T == MyTeam ? OPUi::Ally : OPUi::Enemy, Al); };
		const FString Wn = K.Weapon, Hd = K.bHead ? TEXT("GŁOWA") : TEXT("");
		const int32 Sz = 20;
		const float Wk = TextW(K.Killer, Sz), Ww = TextW(Wn, 18), Wv = TextW(K.Victim, Sz), Wh = K.bHead ? TextW(Hd, 16) + 20.f * S : 0.f, G = 12.f * S;
		const float Tot = Wk + G + Ww + G + Wv + (K.bHead ? G + Wh : 0.f) + 2.f * Pad;
		const float X = Rx - Tot;
		PanelBox(X, Y, Tot, Rh, A(OPUi::HudChip, Al), nullptr);
		if (K.Killer == Me) Rect(X, Y, 4.f * S, Rh, A(OPUi::Accent, Al));
		else if (K.Victim == Me) Rect(X, Y, 4.f * S, Rh, A(OPUi::Danger, Al));
		float Px = X + Pad;
		TextBox(K.Killer, Px, Y, Wk + 2.f, Rh, Sz, Tc(K.KillerTeam)); Px += Wk + G;
		TextBox(Wn, Px, Y, Ww + 2.f, Rh, 18, A(OPUi::Muted, Al)); Px += Ww + G;
		TextBox(K.Victim, Px, Y, Wv + 2.f, Rh, Sz, Tc(K.VictimTeam)); Px += Wv + G;
		if (K.bHead)
		{
			Rect(Px, Y + 8.f * S, Wh, Rh - 16.f * S, A(OPUi::Danger, 0.28f * Al));
			TextBox(Hd, Px, Y + 8.f * S, Wh, Rh - 16.f * S, 16, A(OPUi::Danger, Al), 1);
		}
		Y += Rh + 6.f * S;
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
			Hint = TEXT("Przytrzymaj, aby rozbroić");
	}
	else if (Me->bHasBomb && GS->Phase == EOPRoundPhase::Live)
	{
		if (AOPMap* Map = AOPMap::Get(Wd))
			if (Map->GetBombsite(Me->GetActorLocation()) >= 0) Hint = TEXT("Przytrzymaj, aby podłożyć");
	}
	const float Bar = FMath::Max(2.f, 3.f * S);
	if (!Hint.IsEmpty())
	{
		const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Use][0]);
		const float Hh = 46.f * S, Kw = FMath::Max(Hh - 10.f * S, TextW(Key, 22) + 16.f * S), Tw = TextW(Hint, 24);
		const float Tot = Kw + Tw + 54.f * S, X = W * 0.5f - Tot * 0.5f, Y = H * 0.62f;
		PanelBox(X, Y, Tot, Hh, OPUi::HudChip, nullptr);
		Rect(X, Y + Hh - Bar, Tot, Bar, OPUi::Warn);
		Rect(X + 14.f * S, Y + 5.f * S, Kw, Hh - 13.f * S, OPUi::Btn);
		TextBox(Key, X + 14.f * S, Y + 5.f * S, Kw, Hh - 13.f * S, 22, OPUi::Warn, 1);
		TextBox(Hint, X + 28.f * S + Kw, Y, Tw + 4.f, Hh - Bar, 24, cHudText);
	}

	if (GS->UsePlayer && PS && GS->UsePlayer == PS && GS->UseProgress > 0.f)
	{
		const float Bw = 380.f * S, Bh = 12.f * S, X = (W - Bw) * 0.5f, Y = H * 0.70f;
		PanelBox(X - 16.f * S, Y - 46.f * S, Bw + 32.f * S, Bh + 66.f * S, OPUi::HudChip, nullptr);
		TextBox(Bomb && Bomb->bPlanted ? TEXT("Rozbrajanie…") : TEXT("Podkładanie…"), X, Y - 42.f * S, Bw, 30.f * S, 22, cHudText, 1);
		Rect(X, Y, Bw, Bh, OPUi::Track);
		Rect(X, Y, Bw * FMath::Clamp(GS->UseProgress, 0.f, 1.f), Bh, OPUi::Warn);
	}
}

void AOPHUD::DrawNames(AOPPlayerState* PS)
{
	if (!PS || !PC || !PC->PlayerCameraManager) return;
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* O = Cast<AOPPlayerState>(P);
		if (!O || O == PS || O->Team != PS->Team || !O->bAlive) continue;
		APawn* Pw = O->GetPawn();
		if (!Pw || Pw == PC->GetViewTarget()) continue;
		FVector2D Sp;
		const FVector Head = Pw->GetActorLocation() + FVector(0, 0, 115.f);
		if (!PC->ProjectWorldLocationToScreen(Head, Sp, false)) continue;
		// through walls the name stays, but smaller and faded
		const bool bSeen = AOPSmoke::HasLineOfSight(GetWorld(), Cam, Head, true);
		TextBox(O->GetPlayerName(), Sp.X - 150.f * S, Sp.Y - 36.f * S, 300.f * S, 24.f * S, bSeen ? 19 : 15, A(OPUi::Ally, bSeen ? 1.f : 0.45f), 1);
	}
}

void AOPHUD::DrawBuy(AOPPlayerState* PS)
{
	const float Pw = 520.f * S, Rh = 44.f * S, Gp = 6.f * S, X = 40.f * S;
	const float Ph = 70.f * S + 8 * (Rh + Gp) + 64.f * S, Y0 = H * 0.5f - Ph * 0.5f;
	PanelBox(X, Y0, Pw, Ph, A(OPUi::Panel, 0.92f), &OPUi::Accent);
	const float Ix = X + 22.f * S, Iw = Pw - 44.f * S;
	TextBox(TEXT("SKLEP"), Ix, Y0 + 16.f * S, Iw, 30.f * S, 22, OPUi::Accent);
	TextBox(FString::Printf(TEXT("%s – zamknij"), *OPKeyName(OPS().Keys[(int32)EOPAction::Buy][0])), Ix, Y0 + 16.f * S, Iw, 30.f * S, 17, OPUi::Muted, 2);
	Rect(Ix, Y0 + 52.f * S, Iw, FMath::Max(1.f, S), OPUi::Line);
	const int32 Money = PS ? PS->Money : 0;
	for (int32 i = 1; i <= 8; ++i)
	{
		const EOPItem It = static_cast<EOPItem>(static_cast<int32>(EOPItem::HeavyPistol) + i - 1);
		const int32 Price = OPItemPrice(It);
		const bool bOk = Money >= Price;
		const float Y = Y0 + 64.f * S + (i - 1) * (Rh + Gp);
		Rect(Ix, Y, Iw, Rh, OPUi::Row);
		Rect(Ix + 8.f * S, Y + 7.f * S, Rh - 14.f * S, Rh - 14.f * S, bOk ? OPUi::AccentDim : OPUi::Btn);
		TextBox(FString::Printf(TEXT("%d"), i), Ix + 8.f * S, Y + 7.f * S, Rh - 14.f * S, Rh - 14.f * S, 20, bOk ? OPUi::Accent : OPUi::Muted, 1);
		TextBox(OPItemName(It), Ix + Rh + 12.f * S, Y, Iw - Rh - 140.f * S, Rh, 21, bOk ? cHudText : OPUi::Muted);
		TextBox(FString::Printf(TEXT("$%d"), Price), Ix, Y, Iw - 16.f * S, Rh, 21, bOk ? OPUi::Accent : OPUi::Muted, 2);
	}
	const float Fy = Y0 + Ph - 52.f * S;
	Rect(Ix, Fy - 6.f * S, Iw, FMath::Max(1.f, S), OPUi::Line);
	TextBox(TEXT("Masz"), Ix, Fy, Iw, 44.f * S, 19, OPUi::Muted);
	TextBox(FString::Printf(TEXT("$%d"), Money), Ix, Fy, Iw - 16.f * S, 44.f * S, 28, OPUi::Accent, 2);
}

void AOPHUD::DrawScoreboard(AOPPlayerState* PS)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const EOPTeam My = PS ? PS->Team : EOPTeam::Attack;
	const EOPTeam Order[2] = { My == EOPTeam::None ? EOPTeam::Attack : My, (My == EOPTeam::Defend) ? EOPTeam::Attack : EOPTeam::Defend };
	TArray<AOPPlayerState*> L[2];
	for (int32 t = 0; t < 2; ++t)
	{
		for (APlayerState* P : GS->PlayerArray)
			if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team == Order[t]) L[t].Add(O);
		L[t].Sort([](const AOPPlayerState& P1, const AOPPlayerState& P2) { return P1.Kills > P2.Kills; });
	}
	const float Pw = 1040.f * S, X = (W - Pw) * 0.5f, Rh = 38.f * S, Hh = 46.f * S;
	const float Ph = 28.f * S + 2 * (Hh + 22.f * S) + (L[0].Num() + L[1].Num()) * Rh + 24.f * S;
	const float Y0 = FMath::Max(10.f * S, H * 0.5f - Ph * 0.5f);
	PanelBox(X, Y0, Pw, Ph, A(OPUi::Panel, 0.92f), &OPUi::Accent);
	float Y = Y0 + 22.f * S;
	const float Ix = X + 26.f * S, Iw = Pw - 52.f * S;
	for (int32 t = 0; t < 2; ++t)
	{
		const EOPTeam T = Order[t];
		const bool bOwn = (T == My);
		const FLinearColor Hc = bOwn ? OPUi::Ally : OPUi::Enemy;
		Rect(Ix, Y, 5.f * S, Hh, Hc);
		TextBox(FString::Printf(TEXT("%s%s"), TeamName(T), bOwn ? TEXT("  ·  Twoja drużyna") : TEXT("")), Ix + 18.f * S, Y, Iw * 0.5f, Hh, 24, Hc);
		TextBox(TEXT("Zab."), Ix + Iw * 0.52f, Y, 80.f * S, Hh, 17, OPUi::Muted, 2);
		TextBox(TEXT("Śm."), Ix + Iw * 0.62f, Y, 80.f * S, Hh, 17, OPUi::Muted, 2);
		if (bOwn) TextBox(TEXT("Kasa"), Ix + Iw * 0.80f, Y, 100.f * S, Hh, 17, OPUi::Muted, 2);
		TextBox(TEXT("Ping"), Ix, Y, Iw - 10.f * S, Hh, 17, OPUi::Muted, 2);
		Y += Hh + 4.f * S;
		int32 n = 0;
		for (AOPPlayerState* O : L[t])
		{
			const bool bMe = O == PS;
			const FLinearColor C = bMe ? OPUi::Accent : (O->bAlive ? cHudText : OPUi::Muted);
			Rect(Ix, Y, Iw, Rh - 3.f * S, bMe ? OPUi::AccentDim : ((n++ & 1) ? OPUi::Row : A(OPUi::Row, 0.5f)));
			TextBox(O->GetPlayerName(), Ix + 18.f * S, Y, Iw * 0.45f, Rh - 3.f * S, 21, C);
			TextBox(FString::Printf(TEXT("%d"), O->Kills), Ix + Iw * 0.52f, Y, 80.f * S, Rh - 3.f * S, 21, C, 2);
			TextBox(FString::Printf(TEXT("%d"), O->Deaths), Ix + Iw * 0.62f, Y, 80.f * S, Rh - 3.f * S, 21, C, 2);
			if (bOwn) TextBox(FString::Printf(TEXT("$%d"), O->Money), Ix + Iw * 0.80f, Y, 100.f * S, Rh - 3.f * S, 21, OPUi::Accent, 2);
			TextBox(FString::Printf(TEXT("%d"), FMath::RoundToInt(O->GetPingInMilliseconds())), Ix, Y, Iw - 10.f * S, Rh - 3.f * S, 21, C, 2);
			Y += Rh;
		}
		Y += 18.f * S;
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
	const FString T = FString::Printf(TEXT("FPS %d  ·  ping %d ms  ·  strata %.0f%%"), FMath::RoundToInt(Fps), FMath::RoundToInt(Ping), Loss);
	const float Tw = TextW(T, 16) + 24.f * S;
	PanelBox(12.f * S, 12.f * S, Tw, 30.f * S, OPUi::HudChip, nullptr);
	TextBox(T, 12.f * S, 12.f * S, Tw, 30.f * S, 16, OPUi::Muted, 1);
}

void AOPHUD::DrawSpectator(AOPCharacter* View, AOPCharacter* Own, AOPPlayerState* PS)
{
	// the money panel stays, like in the living state
	const float M = 28.f * S, Pw = 240.f * S, Ph = 72.f * S;
	PanelBox(M, H - M - Ph, Pw, Ph, OPUi::HudPanel, &OPUi::Accent);
	TextBox(TEXT("KASA"), M + 18.f * S, H - M - Ph + 8.f * S, Pw - 36.f * S, 22.f * S, 16, OPUi::Muted);
	if (PS) TextBox(FString::Printf(TEXT("$%d"), PS->Money), M + 18.f * S, H - M - Ph + 28.f * S, Pw - 36.f * S, 38.f * S, 30, OPUi::Accent);

	const bool bSpec = View && View != Own;
	const FString Name = bSpec && View->GetPlayerState() ? View->GetPlayerState()->GetPlayerName() : FString();
	const FString Hint = bSpec ? FString::Printf(TEXT("%s – następny"), *OPKeyName(OPS().Keys[(int32)EOPAction::Fire][0])) : FString();
	const FString Title = bSpec ? FString(TEXT("OBSERWUJESZ")) : FString(TEXT("NIE ŻYJESZ"));
	const float Nw = FMath::Max(TextW(Name, 30), TextW(Title, bSpec ? 17 : 28)), Hw = bSpec ? TextW(Hint, 19) : 0.f;
	const float Tot = Nw + (bSpec ? Hw + 60.f * S : 0.f) + 56.f * S, Hh = 70.f * S;
	const float X = W * 0.5f - Tot * 0.5f, Y = H - 40.f * S - Hh;
	PanelBox(X, Y, Tot, Hh, OPUi::HudPanel, bSpec ? &OPUi::Accent : &OPUi::Danger);
	if (bSpec) TextBox(Title, X + 28.f * S, Y + 10.f * S, Nw + 4.f, 22.f * S, 16, OPUi::Accent);
	else TextBox(Title, X, Y, Tot, Hh, 28, OPUi::Danger, 1);
	if (bSpec)
	{
		TextBox(Name, X + 28.f * S, Y + 30.f * S, Nw + 4.f, 36.f * S, 30, cHudText);
		TextBox(Hint, X + Tot - 28.f * S - Hw - 4.f, Y + 3.f * S, Hw + 4.f, Hh, 19, OPUi::Muted);
	}
}

void AOPHUD::DrawLoading()
{
	const FOPLoadInfo& I = OPLoading::Info();
	// opaque: nothing of the (black or half built) world and no HUD shows through
	Rect(0, 0, W, H, OPUi::Col(9, 12, 17));
	Rect(0, H * 0.55f, W, H * 0.45f, OPUi::Col(12, 16, 23));
	const float Cx = W * 0.5f, Cy = H * 0.5f;
	Rect(Cx - 60.f * S, Cy - 150.f * S, 120.f * S, 4.f * S, OPUi::Accent);
	TextBox(TEXT("OVERPRINT"), Cx - 400.f * S, Cy - 140.f * S, 800.f * S, 100.f * S, 78, cHudText, 1);
	TextBox(TEXT("5 na 5 · bomba"), Cx - 400.f * S, Cy - 50.f * S, 800.f * S, 34.f * S, 22, OPUi::Muted, 1);
	const int32 Dots = 1 + (int32)(HudTime * 2.f) % 3;
	const FString Head = FString(TEXT("Przygotowywanie grafiki")) + FString::ChrN(Dots, TEXT('.'));
	TextBox(Head, Cx - 400.f * S, Cy + 30.f * S, 800.f * S, 40.f * S, 30, cHudText, 1);
	const float Bw = 560.f * S, Bh = 8.f * S, X = Cx - Bw * 0.5f, Y = Cy + 90.f * S;
	const float Pr = FMath::Clamp(I.Progress, 0.f, 1.f);
	Rect(X, Y, Bw, Bh, OPUi::Track);
	Rect(X, Y, Bw * Pr, Bh, OPUi::Accent);
	// moving highlight: the screen is alive even when the numbers stand still
	const float Hw = 90.f * S, Hx = X + (Bw - Hw) * FMath::Fmod(HudTime * 0.7f, 1.f);
	const float Hend = FMath::Min(Hx + Hw, X + Bw * Pr);
	if (Hend > Hx) Rect(Hx, Y, Hend - Hx, Bh, A(OPUi::AccentHi, 0.9f));
	FString St;
	switch (I.Stage)
	{
	case 0: St = TEXT("Wczytywanie świata"); break;
	case 1: St = FString::Printf(TEXT("Kompilowanie grafiki: zostało %d"), I.Pending); break;
	default: St = TEXT("Sprawdzanie, czy wszystko gotowe"); break;
	}
	TextBox(St, Cx - 400.f * S, Y + 22.f * S, 800.f * S, 30.f * S, 20, OPUi::Muted, 1);
	TextBox(FString::Printf(TEXT("%d s"), (int32)I.Elapsed), Cx - 400.f * S, Y + 52.f * S, 800.f * S, 30.f * S, 18, OPUi::Muted, 1);
	TextBox(TEXT("Dzieje się to przy pierwszym uruchomieniu po aktualizacji. Kolejne starty są szybsze."), Cx - 600.f * S, H - 110.f * S, 1200.f * S, 30.f * S, 19, OPUi::Muted, 1);
	TextBox(TEXT("Esc – menu (wyjście z gry)"), Cx - 600.f * S, H - 78.f * S, 1200.f * S, 30.f * S, 17, A(OPUi::Muted, 0.8f), 1);
}

void AOPHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	PC = Cast<AOPPlayerController>(GetOwningPlayerController());
	if (!PC) return;
	W = Canvas->ClipX; H = Canvas->ClipY; S = FMath::Max(H / 1080.f, 0.75f);
	HudTime = GetWorld()->GetRealTimeSeconds();
#if !UE_BUILD_SHIPPING
	const double T0 = FPlatformTime::Seconds();
#endif
	if (OPLoading::IsActive(GetWorld()))
	{
		DrawLoading();
		if (PC->bMenu) Menu.Draw(this);
		return;
	}
	AOPPlayerState* PS = PC->GetPlayerState<AOPPlayerState>();
	AOPCharacter* Own = Cast<AOPCharacter>(PC->GetPawn());
	AOPCharacter* View = PC->GetViewChar();
	const bool bAlive = Own && Own->IsAlive();
#if !UE_BUILD_SHIPPING
	{
		// -OPHudDemo: shows every panel in turn (test pictures): utility chips, shop, scoreboard
		static const bool bDemo = FParse::Param(FCommandLine::Get(), TEXT("OPHudDemo"));
		if (bDemo)
		{
			const double T = HudTime;
			PC->bBuyMenu = T >= 8.0 && T < 11.0; PC->bScoreboard = T >= 11.0 && T < 14.0;
			if (Own && Own->Weapon && T < 11.0) { Own->Weapon->Smokes = 1; Own->Weapon->Flashes = 2; Own->Weapon->Charges = 1; }
		}
	}
#endif

	DrawTop(PS);
	DrawKillFeed(PS);
	if (OPS().bShowStats) DrawNet(PS);
	// callout of the place where the viewed player stands
	if (const AOPCharacter* At = bAlive ? Own : View)
		if (const AOPMap* Map = AOPMap::Get(GetWorld()))
		{
			const FName Area = Map->AreaName(At->GetActorLocation());
			if (!Area.IsNone())
			{
				FString T = Area.ToString(); // FName keeps the case of the first name registered anywhere in the engine
				if (T.Len() > 0) T[0] = FChar::ToUpper(T[0]);
				const float Tw = TextW(T, 24) + 36.f * S, Ay = 52.f * S;
				PanelBox(12.f * S, Ay, Tw, 40.f * S, OPUi::HudChip, nullptr);
				TextBox(T, 12.f * S, Ay, Tw, 40.f * S, 24, OPUi::Text, 1);
			}
		}
	DrawNames(PS);
	if (View) { DrawCrosshair(View); }
	if (bAlive) { DrawStatus(Own, PS); DrawHints(Own, PS); }
	else DrawSpectator(View, Own, PS);
	if (PC->bBuyMenu && !PC->bMenu) DrawBuy(PS);
	if (PC->bScoreboard && !PC->bMenu) DrawScoreboard(PS);

	if (Own && Own->IsAlive())
	{
		FVector AiPos; const float Ai = Own->GetAfterImage(AiPos);
		if (Ai > 0.01f && Canvas && PC)
		{
			// after-image: dark soft blob where the flash was, fixed to the world direction
			FVector2D Sp; const FVector Dir = AiPos - Own->GetEye();
			if (FVector::DotProduct(Dir, PC->PlayerCameraManager->GetActorForwardVector()) > 0.f && PC->ProjectWorldLocationToScreen(AiPos, Sp, false))
				for (int32 k = 0; k < 7; ++k)
				{
					const float R = (0.55f - k * 0.07f) * H * 0.5f;
					FCanvasNGonItem Item(Sp, FVector2D(R, R), 28, GWhiteTexture, FLinearColor(0.04f, 0.10f, 0.09f, Ai * 0.20f));
					Item.BlendMode = SE_BLEND_Translucent;
					Canvas->DrawItem(Item);
				}
		}
		const float Fa = Own->GetFlashAlpha();
		if (Fa > 0.f) Rect(0, 0, W, H, FLinearColor(1, 1, 1, FMath::Clamp(Fa, 0.f, 1.f)));
	}
#if !UE_BUILD_SHIPPING
	{
		// cost of the HUD on the game thread (-OPHudCost): average over 5 s
		static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("OPHudCost"));
		static double Acc = 0, Max = 0, Next = 0; static int32 N = 0;
		if (bLog)
		{
			const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
			Acc += Ms; Max = FMath::Max(Max, Ms); ++N;
			if (T0 >= Next && N > 0) { if (Next > 0) UE_LOG(LogTemp, Display, TEXT("OPHUDCOST %dx%d avg %.3f ms max %.3f ms frames %d"), (int32)W, (int32)H, Acc / N, Max, N); Next = T0 + 5.0; Acc = 0; Max = 0; N = 0; }
		}
	}
#endif
	if (PC->bMenu) Menu.Draw(this);
#if !UE_BUILD_SHIPPING
	if (Menu.TestRunning()) Menu.TestTick(this);
#endif
}
