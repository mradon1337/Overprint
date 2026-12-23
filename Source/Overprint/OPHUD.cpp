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
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/Paths.h"

using OPUi::A;
using OPUi::EFace;

namespace
{
	const FLinearColor White(1, 1, 1, 1);
	const TCHAR* TeamName(EOPTeam T) { return T == EOPTeam::Attack ? TEXT("Atak") : T == EOPTeam::Defend ? TEXT("Obrona") : TEXT("-"); }
	FString Money(int32 M) { return FString::Printf(TEXT("$%d"), M); }
}

const FSlateFontInfo& AOPHUD::Font(int32 Size, EFace Face)
{
	const int32 Key = Size | ((int32)Face << 12);
	if (FSlateFontInfo* F = Fonts.Find(Key)) return *F;
	// canvas text needs a UFont (a plain Slate font is skipped without any warning): one built at run time from the engine's Roboto files
	static const TCHAR* Faces[4] = { TEXT("Regular"), TEXT("Medium"), TEXT("Bold"), TEXT("BoldCondensed") };
	if (!UiFont)
	{
		UiFont = NewObject<UFont>(this);
		UiFont->FontCacheType = EFontCacheType::Runtime;
		FCompositeFont& Cf = UiFont->GetMutableInternalCompositeFont();
		const FString Dir = FPaths::EngineContentDir() / TEXT("Slate/Fonts/");
		for (const TCHAR* N : Faces)
			Cf.DefaultTypeface.AppendFont(N, Dir + TEXT("Roboto-") + N + TEXT(".ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	return Fonts.Add(Key, FSlateFontInfo(UiFont.Get(), Size * 0.75f, Faces[(int32)Face]));
}

FVector2D AOPHUD::Measure(const FString& T, int32 Size, EFace Face)
{
	// widths are asked for every frame and hardly ever change: remembered per text, size and face
	const TPair<int32, FString> Key(Size | ((int32)Face << 12), T);
	if (const FVector2D* Known = Widths.Find(Key)) return *Known;
	if (FSlateApplication::IsInitialized())
	{
		if (FSlateRenderer* R = FSlateApplication::Get().GetRenderer())
		{
			if (Widths.Num() > 600) Widths.Reset();
			return Widths.Add(Key, R->GetFontMeasureService()->Measure(T, Font(Size, Face)));
		}
	}
	return FVector2D(T.Len() * Size * 0.55f, Size);
}

void AOPHUD::Text(const FString& T, float X, float Y, int32 Size, const FLinearColor& C, int32 Align, EFace Face)
{
	if (T.IsEmpty() || !Canvas) return;
	Size = FMath::Max(8, FMath::RoundToInt(Size * S));
	if (Align != 0)
	{
		const float Wd = Measure(T, Size, Face).X;
		X -= (Align == 1) ? Wd * 0.5f : Wd;
	}
	FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(X), FMath::RoundToFloat(Y)), FText::AsCultureInvariant(T), Font(Size, Face), C);
	// dark text on amber needs no shadow; light text gets a soft one so that it reads over a bright lamp
	if (!bOnPlate && C.R + C.G + C.B > 0.25f) Item.EnableShadow(FLinearColor(0, 0, 0, 0.85f * C.A), FVector2D(1.f, 1.f));
	Canvas->DrawItem(Item);
}

// ---------------------------------------------------------------------------------------------------- building blocks

void AOPHUD::Rect(float X, float Y, float Bw, float Bh, const FLinearColor& C)
{
	DrawRect(C, FMath::RoundToFloat(X), FMath::RoundToFloat(Y), FMath::RoundToFloat(Bw), FMath::RoundToFloat(Bh));
}

void AOPHUD::Panel(float X, float Y, float Bw, float Bh, const FLinearColor& Fill, const FLinearColor& LineC)
{
	OPDraw::FTris T;
	OPDraw::Panel(T, X, Y, Bw, Bh, Fill, LineC, OPUi::Cut * S, 1.5f * S);
	OPDraw::Draw(Canvas, T);
}

void AOPHUD::Lantern(float X, float Y, float Height, const FLinearColor& C, bool bLit, float GlowAlpha)
{
	OPDraw::FTris T;
	OPDraw::Lantern(T, FVector2D(X, Y), Height, C, bLit, GlowAlpha);
	OPDraw::Draw(Canvas, T);
}

void AOPHUD::BombIcon(float X, float Y, float Size, const FLinearColor& C)
{
	// round charge with a short fuse and a spark
	OPDraw::FTris T;
	OPDraw::Ellipse(T, FVector2D(X - Size * 0.06f, Y + Size * 0.10f), Size * 0.34f, Size * 0.34f, C, 18);
	OPDraw::Line(T, FVector2D(X + Size * 0.14f, Y - Size * 0.14f), FVector2D(X + Size * 0.30f, Y - Size * 0.32f), Size * 0.13f, C);
	OPDraw::Ellipse(T, FVector2D(X + Size * 0.36f, Y - Size * 0.38f), Size * 0.09f, Size * 0.09f, OPUi::AmberHi, 10);
	OPDraw::Draw(Canvas, T);
}

float AOPHUD::TextW(const FString& T, int32 Size, EFace Face) { return Measure(T, FMath::Max(8, FMath::RoundToInt(Size * S)), Face).X; }

void AOPHUD::TextBox(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align, EFace Face)
{
	if (T.IsEmpty()) return;
	if (Bw > 0.f) while (Size > 11 && TextW(T, Size, Face) > Bw) --Size;
	const float Ax = Align == 0 ? X : (Align == 1 ? X + Bw * 0.5f : X + Bw);
	TGuardValue<bool> Plate(bOnPlate, true);
	Text(T, Ax, Y + Bh * 0.5f - Size * S * 0.60f, Size, C, Align, Face);
}

static int32 KeySize(int32 Size, float S) { return FMath::RoundToInt(Size * FMath::Clamp(0.9f / S, 1.f, 1.2f)); }

float AOPHUD::KeyCapW(const FString& K, float Hh, int32 Size) { return FMath::RoundToFloat(FMath::Max(Hh, TextW(K, KeySize(Size, S), EFace::Bold) + 14.f * S)); }

float AOPHUD::KeyCap(const FString& K, float X, float Y, float Hh, int32 Size, const FLinearColor& C)
{
	const float Wd = KeyCapW(K, Hh, Size);
	const float Th = FMath::Max(1.f, 2.f * S);
	Rect(X, Y, Wd, Hh, OPUi::Col(214, 200, 255, 0.11f));
	Rect(X, Y + Hh - Th, Wd, Th, A(OPUi::Brass, 0.8f));
	TextBox(K, X, Y, Wd, Hh - S, KeySize(Size, S), C, 1, EFace::Bold);
	return Wd;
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
		Rect(0, 0, L, H, Blk); Rect(W - L, 0, L, H, Blk);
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
	// the crosshair keeps its size whatever the interface scale says
	OPDrawCrosshair(this, Cx, Cy, FMath::Tan(FMath::DegreesToRadians(Spread)) * PxPerRad, S / OPS().UiScale);
}

// Drawn apart from the crosshair so that a scoped sniper shot shows it too.
void AOPHUD::DrawHitMarker(AOPCharacter* Ch)
{
	UOPWeaponComponent* Wp = Ch ? Ch->Weapon.Get() : nullptr;
	if (!Wp) return;
	const double Age = GetWorld()->GetTimeSeconds() - Wp->LastHitTime;
	const bool bKill = Wp->LastHitKind >= 2, bHead = !bKill && Wp->bLastHitHead;
	if (Age < 0 || Age >= (bKill ? 0.35 : 0.15)) return;
	// body: small white cross; head: longer yellow one with a square on each tip; kill: heavy white one inside an amber ring. Dark edge under all of them.
	const FVector2D C0(W * 0.5f, H * 0.5f);
	const FLinearColor Hc = bKill ? FLinearColor::White : (bHead ? FLinearColor(1.f, 0.83f, 0.05f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 1.f));
	const float In = (bKill ? 11.f : (bHead ? 10.f : 8.f)) * S, Out = (bKill ? 25.f : (bHead ? 22.f : 16.f)) * S;
	const float Th = FMath::Max(2.f, (bKill ? 4.5f : (bHead ? 3.f : 2.f)) * S), Edge = FMath::Max(1.5f, 1.5f * S);
	OPDraw::FTris T;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const float E = Pass == 0 ? Edge : 0.f;
		const FLinearColor Col = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.85f) : Hc;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D D((i & 1) ? 0.7071f : -0.7071f, (i & 2) ? 0.7071f : -0.7071f);
			OPDraw::Line(T, C0 + D * (In - E), C0 + D * (Out + E), Th + 2.f * E, Col);
			if (bHead)
			{
				const FVector2D Tip = C0 + D * (Out + 3.f * S);
				const float R = 3.5f * S + E;
				const FVector2D P[4] = { Tip + FVector2D(-R, 0), Tip + FVector2D(0, -R), Tip + FVector2D(R, 0), Tip + FVector2D(0, R) };
				OPDraw::Poly(T, P, 4, Col);
			}
		}
		if (bKill)
		{
			const float R = (34.f + float(Age) * 30.f) * S;
			for (int32 i = 0; i < 32; ++i)
			{
				const float A0 = 2.f * PI * i / 32.f, A1 = 2.f * PI * (i + 1) / 32.f;
				OPDraw::Line(T, C0 + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R, C0 + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R, 3.f * S + 3.f * E, Pass == 0 ? Col : OPUi::Amber);
			}
		}
	}
	OPDraw::Draw(Canvas, T);
}

void AOPHUD::AddHurtMark(float WorldYaw)
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	for (FHurtMark& M : HurtMarks)
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(M.Yaw, WorldYaw)) < 35.f)
		{
			// several hits from about the same side are one mark, a bit heavier
			M.Yaw = WorldYaw; M.At = Now; M.Power = FMath::Min(1.45f, M.Power + 0.2f);
			return;
		}
	if (HurtMarks.Num() >= 6) HurtMarks.RemoveAt(0);
	HurtMarks.Add({ WorldYaw, Now, 1.f });
}

// short curved marks around the crosshair that point to where the shots came from; they turn with the view and fade in about a second
void AOPHUD::DrawHurtMarks(AOPCharacter* Own)
{
	HurtMarks.RemoveAll([this](const FHurtMark& M) { return HudTime - M.At > 1.1; });
	if (!Own || Own->Health <= 0 || !PC || HurtMarks.Num() == 0) return;
	const float View = PC->GetControlRotation().Yaw;
	const FVector2D C0(W * 0.5f, H * 0.5f);
	OPDraw::FTris T;
	for (const FHurtMark& M : HurtMarks)
	{
		const float Alpha = FMath::Clamp(float(1.1 - (HudTime - M.At)) / 0.5f, 0.f, 1.f);
		const float Mid = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(View, M.Yaw));
		const float Half = FMath::DegreesToRadians(24.f), R = 92.f * S, Thick = 11.f * S * M.Power;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const float E = Pass == 0 ? FMath::Max(1.5f, 1.5f * S) : 0.f;
			const FLinearColor Col = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.7f * Alpha) : A(OPUi::Danger, Alpha);
			FVector2D PrevIn, PrevOut;
			for (int32 i = 0; i <= 16; ++i)
			{
				const float U = i / 8.f - 1.f, An = Mid + U * (Half + E / R);
				const FVector2D D(FMath::Sin(An), -FMath::Cos(An));
				const float Wide = Thick * (1.f - 0.8f * U * U) * 0.5f + E;
				const FVector2D In = C0 + D * (R - Wide), Out = C0 + D * (R + Wide);
				if (i > 0)
				{
					OPDraw::Tri(T, PrevIn, PrevOut, Out, Col, Col, Col);
					OPDraw::Tri(T, PrevIn, Out, In, Col, Col, Col);
				}
				PrevIn = In; PrevOut = Out;
			}
		}
	}
	OPDraw::Draw(Canvas, T);
}

void AOPHUD::DrawMoney(AOPPlayerState* PS, float Bottom)
{
	if (!PS) return;
	const FString M = Money(PS->Money);
	const float Hh = 40.f * S, Wd = TextW(M, 32, EFace::Cond) + 32.f * S, X = OPUi::Margin * S;
	Panel(X, Bottom - Hh, Wd, Hh, OPUi::HudChip);
	TextBox(M, X, Bottom - Hh, Wd, Hh, 32, OPUi::Amber, 1, EFace::Cond);
}

void AOPHUD::DrawStatus(AOPCharacter* Ch, AOPPlayerState* PS)
{
	if (!Ch) return;
	const float M = OPUi::Margin * S, Pw = 300.f * S, Ph = 96.f * S;
	const float X = M, Y = H - M - Ph, Pad = 16.f * S;
	const int32 Hp = FMath::Max(0, Ch->Health);
	const bool bLow = Hp <= 30;
	const float Pulse = bLow ? FMath::Abs(FMath::Sin(HudTime * 4.f)) : 0.f;
	Panel(X, Y, Pw, Ph, OPUi::HudPanel, bLow ? OPUi::Danger : OPUi::Brass);
	if (bLow) Rect(X, Y + 10.f * S, Pw, Ph - 20.f * S, A(OPUi::Danger, 0.08f + 0.14f * Pulse));
	const FLinearColor Hc = bLow ? OPUi::Danger : OPUi::Amber;
	// cross
	const float Cx = X + Pad + 14.f * S, Cy = Y + 40.f * S, Arm = 13.f * S, Th = 9.f * S;
	Rect(Cx - Th * 0.5f, Cy - Arm, Th, 2.f * Arm, Hc);
	Rect(Cx - Arm, Cy - Th * 0.5f, 2.f * Arm, Th, Hc);
	TextBox(FString::Printf(TEXT("%d"), Hp), X + Pad + 40.f * S, Y + 4.f * S, 120.f * S, 72.f * S, 72, Hc, 0, EFace::Cond);
	TextBox(bLow ? TEXT("MAŁO ZDROWIA") : TEXT("ZDROWIE"), X, Y + 14.f * S, Pw - Pad, 20.f * S, OPUi::TCaption, bLow ? OPUi::Danger : OPUi::Muted, 2, EFace::Bold);
	const float By = Y + Ph - 18.f * S, Bw = Pw - 2.f * Pad, Sw = Bw / 10.f;
	for (int32 i = 0; i < 10; ++i)
	{
		const float F = FMath::Clamp(Hp / 10.f - i, 0.f, 1.f);
		Rect(X + Pad + i * Sw, By, Sw - 3.f * S, 7.f * S, OPUi::Track);
		if (F > 0.f) Rect(X + Pad + i * Sw, By, (Sw - 3.f * S) * F, 7.f * S, Hc);
	}
	if (!PC->bBuyMenu) DrawMoney(PS, Y - 8.f * S);
	if (Ch->bHasBomb && !PC->bBuyMenu)
	{
		const float Cw = TextW(TEXT("NOSISZ BOMBĘ"), 20, EFace::Bold) + 62.f * S, Hh = 40.f * S, Cyy = Y - 56.f * S - Hh;
		Panel(X, Cyy, Cw, Hh, OPUi::HudChip, OPUi::Amber);
		BombIcon(X + 24.f * S, Cyy + Hh * 0.5f, 28.f * S, OPUi::Amber);
		TextBox(TEXT("NOSISZ BOMBĘ"), X + 46.f * S, Cyy, Cw - 46.f * S, Hh, 20, OPUi::Amber, 0, EFace::Bold);
	}

	UOPWeaponComponent* Wp = Ch->Weapon.Get();
	if (!Wp) return;
	const float Rw = 320.f * S, Rx = W - M - Rw;
	const EOPWeaponId Cur = Wp->GetCurrent();
	const int32 Ammo = Cur != EOPWeaponId::None ? Wp->GetAmmo() : 0;
	const int32 Mag = Cur != EOPWeaponId::None ? FMath::Max(1, OPWeapon(Cur).Mag) : 1;
	const bool bFew = Cur != EOPWeaponId::None && Ammo * 4 <= Mag;
	Panel(Rx, Y, Rw, Ph, OPUi::HudPanel, bFew ? OPUi::Danger : OPUi::Brass);
	if (Cur != EOPWeaponId::None)
	{
		const FLinearColor Ac = bFew ? OPUi::Danger : OPUi::Amber;
		TextBox(OPWeapon(Cur).Name, Rx + Pad, Y + 14.f * S, 160.f * S, 20.f * S, OPUi::TLabel, OPUi::Muted, 0, EFace::Bold);
		const FString Res = FString::Printf(TEXT("/ %d"), Wp->GetReserve());
		const float Rsw = TextW(Res, 30, EFace::Cond);
		TextBox(Res, Rx, Y + 34.f * S, Rw - Pad, 34.f * S, 30, OPUi::Muted, 2, EFace::Cond);
		TextBox(FString::Printf(TEXT("%d"), Ammo), Rx, Y + 4.f * S, Rw - Pad - Rsw - 10.f * S, 72.f * S, 72, Ac, 2, EFace::Cond);
		if (Ammo == 0) TextBox(TEXT("PUSTY MAGAZYNEK"), Rx + Pad, Y + 44.f * S, 150.f * S, 20.f * S, OPUi::TCaption, OPUi::Danger, 0, EFace::Bold);
		const float Tw = Rw - 2.f * Pad, Ty = Y + Ph - 18.f * S;
		Rect(Rx + Pad, Ty, Tw, 7.f * S, OPUi::Track);
		Rect(Rx + Pad, Ty, Tw * FMath::Clamp((float)Ammo / Mag, 0.f, 1.f), 7.f * S, Ac);
		if (Wp->IsReloading())
		{
			const float Cw = TextW(TEXT("PRZEŁADOWANIE"), OPUi::TLabel, EFace::Bold) + 36.f * S;
			Panel(W * 0.5f - Cw * 0.5f, H * 0.5f + 92.f * S, Cw, 34.f * S, OPUi::HudChip);
			TextBox(TEXT("PRZEŁADOWANIE"), W * 0.5f - Cw * 0.5f, H * 0.5f + 92.f * S, Cw, 34.f * S, OPUi::TLabel, OPUi::Amber, 1, EFace::Bold);
		}
	}
	// utility (smoke, flash, charge): chips above the weapon panel, key bindings from the settings
	const EOPSlot Sl = Wp->GetSlot();
	float Cy2 = Y - 8.f * S - 38.f * S;
	auto Util = [&](const TCHAR* N, int32 Cnt, EOPSlot S2, EOPAction Act)
	{
		if (Cnt <= 0) return;
		const bool bSel = Sl == S2;
		const float Cw = 220.f * S, Chh = 38.f * S, Cl = Rx + Rw - Cw;
		Panel(Cl, Cy2, Cw, Chh, bSel ? OPUi::Col(70, 46, 44, 0.90f) : OPUi::HudChip, bSel ? OPUi::Amber : OPUi::BrassDim);
		const float Kw = KeyCap(OPKeyName(OPS().Keys[(int32)Act][0]), Cl + 8.f * S, Cy2 + 6.f * S, Chh - 12.f * S, 16, bSel ? OPUi::Amber : OPUi::Muted);
		const float Tx = Cl + 8.f * S + Kw + 10.f * S;
		TextBox(N, Tx, Cy2, Cl + Cw - 52.f * S - Tx, Chh, 20, bSel ? OPUi::AmberHi : OPUi::Text, 0, EFace::Bold);
		TextBox(FString::Printf(TEXT("×%d"), Cnt), Cl, Cy2, Cw - 12.f * S, Chh, 22, bSel ? OPUi::Amber : OPUi::Muted, 2, EFace::Cond);
		Cy2 -= Chh + 6.f * S;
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
	const float Pulse = bPlanted ? FMath::Abs(FMath::Sin(HudTime * 5.f)) : 0.f;
	const float Cx = W * 0.5f, Mid = 148.f * S, Wing = 236.f * S, Pw = Mid + 2.f * Wing, Ph = 72.f * S, X = Cx - Pw * 0.5f, Y = 12.f * S;
	Panel(X, Y, Pw, Ph, OPUi::HudPanel, bPlanted ? OPUi::Danger : OPUi::Brass);
	const float Mx = Cx - Mid * 0.5f;
	Rect(Mx, Y + 3.f * S, Mid, Ph - 3.f * S, bPlanted ? A(OPUi::Danger, 0.14f + 0.18f * Pulse) : A(OPUi::InkDeep, 0.70f));
	const float Bar = FMath::Max(2.f, 3.f * S);
	Rect(X, Y + Ph - Bar, Wing - 6.f * S, Bar, OPUi::Ally);
	Rect(X + Pw - Wing + 6.f * S, Y + Ph - Bar, Wing - 6.f * S - OPUi::Cut * S, Bar, OPUi::Enemy);

	const int32 T = FMath::Max(0, FMath::CeilToInt(GS->GetTimeLeft()));
	const bool bEnding = T <= 10 && GS->Phase == EOPRoundPhase::Live;
	TextBox(FString::Printf(TEXT("%d:%02d"), T / 60, T % 60), Mx, Y + 2.f * S, Mid, 50.f * S, 50,
		bPlanted || bEnding ? OPUi::Danger : OPUi::Amber, 1, EFace::Cond);
	TextBox(bPlanted ? FString(TEXT("DO WYBUCHU")) : (GS->Round > 0 ? FString::Printf(TEXT("RUNDA %d"), GS->Round) : FString()),
		Mx, Y + 50.f * S, Mid, 18.f * S, OPUi::TCaption, bPlanted ? OPUi::Text : OPUi::Muted, 1, EFace::Bold);
	TextBox(FString::Printf(TEXT("%d"), Own), Mx - 72.f * S, Y, 64.f * S, Ph - Bar, 54, OPUi::Ally, 1, EFace::Cond);
	TextBox(FString::Printf(TEXT("%d"), EnemyScore), Mx + Mid + 8.f * S, Y, 64.f * S, Ph - Bar, 54, OPUi::Enemy, 1, EFace::Cond);

	// players alive: one paper lantern each, lit while the player lives; the lit ones sit next to the score
	OPDraw::FTris& Ln = TopLanterns;
	const float LeftMid = X + (Wing - 72.f * S) * 0.5f + 2.f * S, RightMid = X + Pw - (LeftMid - X);
	const FIntVector4 LnKey(AliveOwn | (TotOwn << 8), AliveEnemy | (TotEnemy << 8), FMath::RoundToInt(W), FMath::RoundToInt(S * 1000.f));
	auto Row = [&](float Mc, int32 Alive, int32 Tot, const FLinearColor& C, bool bMirror)
	{
		const int32 N = FMath::Clamp(FMath::Max(5, Tot), 1, 8);
		const float Step = FMath::Min(30.f * S, 150.f * S / N);
		for (int32 i = 0; i < N; ++i)
		{
			const bool bLit = bMirror ? i < Alive : i >= N - Alive;
			OPDraw::Lantern(Ln, FVector2D(Mc + (i - (N - 1) * 0.5f) * Step, Y + 27.f * S), FMath::Max(32.f * S, FMath::Min(29.f, 36.f * S)), C, bLit, 0.20f);
		}
	};
	if (LnKey != TopLanternsKey)
	{
		TopLanternsKey = LnKey;
		Ln.Reset();
		Row(LeftMid, AliveOwn, TotOwn, OPUi::Ally, false);
		Row(RightMid, AliveEnemy, TotEnemy, OPUi::Enemy, true);
	}
	OPDraw::Draw(Canvas, Ln);
	TextBox(My == EOPTeam::None ? FString() : FString(TeamName(My)).ToUpper(), LeftMid - 80.f * S, Y + 48.f * S, 160.f * S, 18.f * S, OPUi::TCaption, OPUi::Muted, 1, EFace::Bold);
	TextBox(FString(TeamName(Other)).ToUpper(), RightMid - 80.f * S, Y + 48.f * S, 160.f * S, 18.f * S, OPUi::TCaption, OPUi::Muted, 1, EFace::Bold);

	const float Under = Y + Ph + 10.f * S;
	if (GS->Phase == EOPRoundPhase::Buy || GS->Phase == EOPRoundPhase::Warmup)
	{
		const TCHAR* Banner = GS->Phase == EOPRoundPhase::Buy ? TEXT("CZAS ZAKUPÓW") : TEXT("ROZGRZEWKA");
		const float Bw = TextW(Banner, 22, EFace::Bold) + 44.f * S, Bh = 38.f * S;
		Panel(Cx - Bw * 0.5f, Under, Bw, Bh, OPUi::HudChip);
		TextBox(Banner, Cx - Bw * 0.5f, Under, Bw, Bh, 22, GS->Phase == EOPRoundPhase::Buy ? OPUi::Amber : OPUi::Muted, 1, EFace::Bold);
	}
	else if (bPlanted)
	{
		// which site: from the bomb on the map
		FString Banner = TEXT("BOMBA PODŁOŻONA");
		if (AOPBomb* Bm = BombCache.Get())
			if (const AOPMap* Map = AOPMap::Get(GetWorld()))
			{
				const FString Area = Map->AreaName(Bm->GetActorLocation()).ToString();
				if (Area.StartsWith(TEXT("Site"), ESearchCase::IgnoreCase)) Banner += TEXT("  ·  ") + Area.ToUpper();
			}
		const float Bw = TextW(Banner, 24, EFace::Bold) + 74.f * S, Bh = 42.f * S, Bx = Cx - Bw * 0.5f;
		Panel(Bx, Under, Bw, Bh, OPUi::Col(70, 16, 26, 0.90f), OPUi::Danger);
		BombIcon(Bx + 26.f * S, Under + Bh * 0.5f, (28.f + 3.f * Pulse) * S, OPUi::Danger);
		TextBox(Banner, Bx + 46.f * S, Under, Bw - 54.f * S, Bh, 24, OPUi::Text, 1, EFace::Bold);
	}
	else if (GS->Phase == EOPRoundPhase::RoundEnd || GS->Phase == EOPRoundPhase::MatchEnd)
	{
		const bool bMatch = GS->Phase == EOPRoundPhase::MatchEnd;
		const bool bDraw = bMatch ? Own == EnemyScore : GS->LastWinner == EOPTeam::None;
		const bool bWin = bMatch ? Own > EnemyScore : GS->LastWinner == My;
		const FString Title = bDraw ? FString(TEXT("REMIS")) : bMatch ? FString(bWin ? TEXT("WYGRANY MECZ") : TEXT("PRZEGRANY MECZ")) : FString(bWin ? TEXT("WYGRANA RUNDA") : TEXT("PRZEGRANA RUNDA"));
		const FLinearColor Tc = bDraw ? OPUi::Amber : (bWin ? OPUi::Ally : OPUi::Enemy);
		const float Bw = 620.f * S, Bh = 118.f * S, Bx = Cx - Bw * 0.5f, By = Under + 16.f * S;
		Panel(Bx, By, Bw, Bh, OPUi::HudPanel, Tc);
		Lantern(Bx + 48.f * S, By + 56.f * S, 62.f * S, OPUi::Amber, true, 0.24f);
		Lantern(Bx + Bw - 48.f * S, By + 56.f * S, 62.f * S, OPUi::Amber, true, 0.24f);
		TextBox(Title, Bx + 90.f * S, By + 10.f * S, Bw - 180.f * S, 66.f * S, 58, Tc, 1, EFace::Cond);
		TextBox(FString::Printf(TEXT("Twoja drużyna  %d : %d  przeciwnik"), Own, EnemyScore), Bx + 90.f * S, By + 78.f * S, Bw - 180.f * S, 26.f * S, OPUi::TBody, OPUi::Text, 1);
	}
}

void AOPHUD::DrawKillFeed(AOPPlayerState* PS)
{
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const FString Me = PS ? PS->GetPlayerName() : FString();
	const EOPTeam MyTeam = PS ? PS->Team : EOPTeam::None;
	float Y = 16.f * S;
	const float Rh = 34.f * S, Rx = W - OPUi::Margin * S, Pad = 14.f * S;
	for (const FOPKill& K : GS->Kills)
	{
		const double Age = FMath::Max(0.0, Now - K.Time);
		if (Age > 6.0) continue;
		const float Al = Age > 5.0 ? float(6.0 - Age) : 1.f;
		auto Tc = [&](EOPTeam T) { return A(T == MyTeam ? OPUi::Ally : OPUi::Enemy, Al); };
		const FString Hd = TEXT("GŁOWA");
		const float Wk = TextW(K.Killer, 19, EFace::Bold), Ww = TextW(K.Weapon, 16), Wv = TextW(K.Victim, 19, EFace::Bold),
			Wh = K.bHead ? TextW(Hd, 14, EFace::Bold) + 14.f * S : 0.f, G = 12.f * S;
		const float Tot = Wk + G + Ww + G + Wv + (K.bHead ? G + Wh : 0.f) + 2.f * Pad;
		const float X = Rx - Tot;
		const bool bMine = K.Killer == Me, bDeath = K.Victim == Me;
		Panel(X, Y, Tot, Rh, A(bMine ? OPUi::Col(74, 48, 40, 0.90f) : OPUi::HudChip, Al), A(bMine ? OPUi::Amber : bDeath ? OPUi::Danger : OPUi::BrassDim, Al));
		float Px = X + Pad;
		TextBox(K.Killer, Px, Y, Wk + 2.f, Rh, 19, Tc(K.KillerTeam), 0, EFace::Bold); Px += Wk + G;
		TextBox(K.Weapon, Px, Y, Ww + 2.f, Rh, 16, A(OPUi::Muted, Al)); Px += Ww + G;
		TextBox(K.Victim, Px, Y, Wv + 2.f, Rh, 19, Tc(K.VictimTeam), 0, EFace::Bold); Px += Wv + G;
		if (K.bHead)
		{
			Rect(Px, Y + 7.f * S, Wh, Rh - 14.f * S, A(OPUi::Amber, Al));
			TextBox(Hd, Px, Y + 7.f * S, Wh, Rh - 14.f * S, 14, A(OPUi::OnAmber, Al), 1, EFace::Bold);
		}
		Y += Rh + 5.f * S;
	}
}

void AOPHUD::DrawHints(AOPCharacter* Me, AOPPlayerState* PS)
{
	if (!Me || !Me->IsAlive()) return;
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	AOPBomb* Bomb = BombCache.Get();
	FString Hint = DemoHint;
	const int32 UseMode = Me->UseModeHere();
	if (Hint.IsEmpty() && UseMode == 2) Hint = TEXT("aby rozbroić bombę");
	else if (Hint.IsEmpty() && UseMode == 1) Hint = TEXT("aby podłożyć bombę");
	const bool bUsing = Me->bWantsUse && GS->UsePlayer && PS && GS->UsePlayer == PS && GS->UseProgress > 0.f;
	if (!Hint.IsEmpty() && !bUsing)
	{
		const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Use][0]);
		const float Hh = 46.f * S, Kw = KeyCapW(Key, 30.f * S, 20), Pw = TextW(TEXT("Przytrzymaj"), 22), Tw = TextW(Hint, 22);
		const float Tot = Pw + Kw + Tw + 56.f * S, X = W * 0.5f - Tot * 0.5f, Y = H * 0.62f;
		Panel(X, Y, Tot, Hh, OPUi::HudChip, OPUi::Brass);
		TextBox(TEXT("Przytrzymaj"), X + 18.f * S, Y, Pw + 4.f, Hh, 22, OPUi::Text);
		KeyCap(Key, X + 28.f * S + Pw, Y + 8.f * S, 30.f * S, 20, OPUi::Amber);
		TextBox(Hint, X + 38.f * S + Pw + Kw, Y, Tw + 4.f, Hh, 22, OPUi::Text);
	}

	if (bUsing)
	{
		const float Bw = 380.f * S, Bh = 10.f * S, X = (W - Bw) * 0.5f, Y = H * 0.70f;
		const bool bDefuse = GS->Phase == EOPRoundPhase::Planted;
		const float P = FMath::Clamp(GS->UseProgress, 0.f, 1.f);
		Panel(X - 18.f * S, Y - 46.f * S, Bw + 36.f * S, Bh + 64.f * S, OPUi::HudPanel, OPUi::Brass);
		TextBox(bDefuse ? TEXT("ROZBRAJANIE") : TEXT("PODKŁADANIE"), X, Y - 40.f * S, Bw, 30.f * S, 22, OPUi::Text, 0, EFace::Bold);
		TextBox(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(P * 100.f)), X, Y - 40.f * S, Bw, 30.f * S, 26, OPUi::Amber, 2, EFace::Cond);
		Rect(X, Y, Bw, Bh, OPUi::Track);
		Rect(X, Y, Bw * P, Bh, OPUi::Amber);
		if (P > 0.02f) Lantern(X + Bw * P, Y + Bh * 0.5f, 26.f * S, OPUi::Amber, true, 0.35f);
	}
}

void AOPHUD::DrawNames(AOPPlayerState* PS)
{
	if (!PS || !PC || !PC->PlayerCameraManager) return;
	AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	if (!GS) return;
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	TArray<FVector2D, TInlineAllocator<8>> Placed;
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
		for (int32 Try = 0; Try < 4; ++Try)
		{
			const FVector2D* Hit = Placed.FindByPredicate([&](const FVector2D& Q) { return FMath::Abs(Q.X - Sp.X) < 70.f * S && FMath::Abs(Q.Y - Sp.Y) < 34.f * S; });
			if (!Hit) break;
			Sp.Y = Hit->Y - 34.f * S;
		}
		Placed.Add(Sp);
		TextBox(O->GetPlayerName(), Sp.X - 150.f * S, Sp.Y - 40.f * S, 300.f * S, 24.f * S, bSeen ? 18 : 14, A(OPUi::Ally, bSeen ? 1.f : 0.5f), 1, EFace::Bold);
		const float D = (bSeen ? 6.f : 4.5f) * S, Dy = Sp.Y - 10.f * S;
		const FVector2D Dm[4] = { FVector2D(Sp.X, Dy - D), FVector2D(Sp.X + D, Dy), FVector2D(Sp.X, Dy + D), FVector2D(Sp.X - D, Dy) };
		OPDraw::FTris T;
		OPDraw::Poly(T, Dm, 4, A(OPUi::Ally, bSeen ? 1.f : 0.5f));
		OPDraw::Draw(Canvas, T);
	}
}

void AOPHUD::DrawBuy(AOPPlayerState* PS, AOPCharacter* Own)
{
	const float Pw = 540.f * S, Rh = 44.f * S, Gp = 6.f * S, X = OPUi::Margin * S;
	const float Head = 84.f * S, Sec = 32.f * S;
	const float Ph = Head + 2.f * Sec + 8 * (Rh + Gp) + 44.f * S;
	// stays clear of the money and health panels at any interface scale
	const float Y0 = FMath::Max(84.f * S, FMath::Min(H * 0.5f - Ph * 0.5f, H - 150.f * S - Ph));
	Panel(X, Y0, Pw, Ph, OPUi::Sheet, OPUi::Brass);
	const float Ix = X + 20.f * S, Iw = Pw - 40.f * S;
	const int32 MoneyNow = PS ? PS->Money : 0;
	Lantern(Ix + 14.f * S, Y0 + 40.f * S, 40.f * S, OPUi::Amber, true, 0.24f);
	TextBox(TEXT("SKLEP"), Ix + 40.f * S, Y0 + 14.f * S, 200.f * S, 56.f * S, OPUi::TDisplay, OPUi::Text, 0, EFace::Cond);
	TextBox(Money(MoneyNow), Ix, Y0 + 14.f * S, Iw, 56.f * S, 46, OPUi::Amber, 2, EFace::Cond);
	Rect(Ix, Y0 + Head - 8.f * S, Iw, FMath::Max(1.f, S), OPUi::BrassDim);
	const UOPWeaponComponent* Wp = Own ? Own->Weapon.Get() : nullptr;
	float Y = Y0 + Head;
	for (int32 i = 1; i <= 8; ++i)
	{
		if (i == 1 || i == 6)
		{
			TextBox(i == 1 ? TEXT("BROŃ") : TEXT("WYPOSAŻENIE"), Ix, Y - 4.f * S, Iw, Sec, OPUi::TCaption, OPUi::Muted, 0, EFace::Bold);
			Y += Sec;
		}
		const EOPItem It = static_cast<EOPItem>(static_cast<int32>(EOPItem::HeavyPistol) + i - 1);
		const int32 Price = OPItemPrice(It);
		// what the player already carries (1 smoke, 2 flash, 1 charge at most)
		int32 Have = 0, Max = 1;
		if (Wp)
		{
			if (It == EOPItem::Smoke) Have = Wp->Smokes;
			else if (It == EOPItem::Flash) { Have = Wp->Flashes; Max = 2; }
			else if (It == EOPItem::Charge) Have = Wp->Charges;
			else Have = ((uint8)Wp->Primary == (uint8)It || (uint8)Wp->Pistol == (uint8)It) ? 1 : 0;
		}
		const bool bFull = Have >= Max;
		const bool bOk = !bFull && MoneyNow >= Price;
		Rect(Ix, Y, Iw, Rh, bFull ? OPUi::AmberDim : (bOk ? OPUi::RowAlt : OPUi::Row));
		if (bFull) Rect(Ix, Y, 3.f * S, Rh, OPUi::Amber);
		KeyCap(FString::Printf(TEXT("%d"), i), Ix + 10.f * S, Y + 8.f * S, Rh - 16.f * S, 18, bOk ? OPUi::Amber : OPUi::Faint);
		TextBox(OPItemName(It), Ix + 52.f * S, Y, Iw - 200.f * S, Rh, OPUi::TBody, bOk || bFull ? OPUi::Text : OPUi::Faint, 0, EFace::Bold);
		if (Have > 0) TextBox(Max > 1 ? FString::Printf(TEXT("MASZ %d/%d"), Have, Max) : FString(TEXT("MASZ")), Ix, Y, Iw - 100.f * S, Rh, OPUi::TCaption, OPUi::Amber, 2, EFace::Bold);
		// too expensive: the price says so in the danger colour
		TextBox(Money(Price), Ix, Y, Iw - 14.f * S, Rh, 24, bFull ? OPUi::Faint : (bOk ? OPUi::Amber : A(OPUi::Danger, 0.9f)), 2, EFace::Cond);
		Y += Rh + Gp;
	}
	const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Buy][0]);
	TextBox(FString::Printf(TEXT("1–8 – kup   ·   %s – zamknij sklep"), *Key), Ix, Y + 4.f * S, Iw, 28.f * S, OPUi::TLabel, OPUi::Muted, 1);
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
	const float Pw = 1040.f * S, X = (W - Pw) * 0.5f, Rh = 38.f * S, Hh = 46.f * S, Title = 74.f * S;
	const float Ph = Title + 2 * (Hh + 14.f * S) + (L[0].Num() + L[1].Num()) * Rh + 14.f * S;
	const float Y0 = FMath::Max(96.f * S, H * 0.5f - Ph * 0.5f);
	Panel(X, Y0, Pw, Ph, OPUi::Sheet, OPUi::Brass);
	const float Ix = X + 24.f * S, Iw = Pw - 48.f * S;
	Lantern(Ix + 14.f * S, Y0 + 36.f * S, 38.f * S, OPUi::Amber, true, 0.24f);
	TextBox(TEXT("TABELA WYNIKÓW"), Ix + 40.f * S, Y0 + 12.f * S, 340.f * S, 52.f * S, 34, OPUi::Text, 0, EFace::Cond);
	TextBox(FString::Printf(TEXT("Runda %d"), GS->Round), Ix, Y0 + 12.f * S, Iw, 52.f * S, OPUi::TBody, OPUi::Muted, 2);
	float Y = Y0 + Title;
	// columns: name, kills, deaths, money, ping (right edges)
	const float ColK = Iw * 0.60f, ColD = Iw * 0.70f, ColM = Iw * 0.86f, ColP = Iw - 14.f * S;
	for (int32 t = 0; t < 2; ++t)
	{
		const EOPTeam T = Order[t];
		const bool bOwn = (T == My);
		const FLinearColor Hc = bOwn ? OPUi::Ally : OPUi::Enemy;
		const int32 Score = T == EOPTeam::Attack ? GS->ScoreAttack : GS->ScoreDefend;
		Rect(Ix, Y, Iw, Hh, A(Hc, 0.10f));
		Rect(Ix, Y, 4.f * S, Hh, Hc);
		TextBox(FString::Printf(TEXT("%d"), Score), Ix + 14.f * S, Y, 46.f * S, Hh, 38, Hc, 1, EFace::Cond);
		TextBox(FString(TeamName(T)).ToUpper() + (bOwn ? TEXT("  ·  Twoja drużyna") : TEXT("  ·  przeciwnik")), Ix + 70.f * S, Y, 340.f * S, Hh, 20, OPUi::Text, 0, EFace::Bold);
		auto Head = [&](const TCHAR* N, float Right) { TextBox(N, Ix, Y, Right, Hh, OPUi::TCaption, OPUi::Muted, 2, EFace::Bold); };
		Head(TEXT("ZABÓJSTWA"), ColK); Head(TEXT("ŚMIERCI"), ColD);
		if (bOwn) Head(TEXT("PIENIĄDZE"), ColM);
		Head(TEXT("PING"), ColP);
		Y += Hh + 4.f * S;
		int32 n = 0;
		for (AOPPlayerState* O : L[t])
		{
			const bool bMe = O == PS;
			const FLinearColor C = bMe ? OPUi::AmberHi : (O->bAlive ? OPUi::Text : OPUi::Faint);
			const float Hr = Rh - 3.f * S;
			Rect(Ix, Y, Iw, Hr, bMe ? OPUi::AmberDim : ((n++ & 1) ? OPUi::Row : OPUi::RowAlt));
			// alive or dead: the same lantern as in the top bar
			Lantern(Ix + 22.f * S, Y + Hr * 0.5f, 26.f * S, Hc, O->bAlive, 0.f);
			TextBox(O->GetPlayerName(), Ix + 44.f * S, Y, Iw * 0.40f, Hr, OPUi::TBody, C, 0, EFace::Bold);
			auto Num = [&](const FString& V, float Right, const FLinearColor& Nc) { TextBox(V, Ix, Y, Right, Hr, 24, Nc, 2, EFace::Cond); };
			Num(FString::Printf(TEXT("%d"), O->Kills), ColK, C);
			Num(FString::Printf(TEXT("%d"), O->Deaths), ColD, C);
			if (bOwn) Num(Money(O->Money), ColM, OPUi::Amber);
			Num(FString::Printf(TEXT("%d"), FMath::RoundToInt(O->GetPingInMilliseconds())), ColP, OPUi::Muted);
			Y += Rh;
		}
		Y += 10.f * S;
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
	const FString T = FString::Printf(TEXT("FPS %d   ·   ping %d ms   ·   straty %.0f%%"), FMath::RoundToInt(Fps), FMath::RoundToInt(Ping), Loss);
	const float Tw = TextW(T, OPUi::TCaption) + 22.f * S;
	Rect(12.f * S, 12.f * S, Tw, 26.f * S, OPUi::HudChip);
	TextBox(T, 12.f * S, 12.f * S, Tw, 26.f * S, OPUi::TCaption, OPUi::Muted, 1);
}

void AOPHUD::DrawArea(const AOPCharacter* At)
{
	const AOPMap* Map = At ? AOPMap::Get(GetWorld()) : nullptr;
	if (!Map) return;
	const FName Area = Map->AreaName(At->GetActorLocation());
	if (Area.IsNone()) return;
	FString T = Area.ToString(); // FName keeps the case of the first name registered anywhere in the engine
	if (T.Len() > 0) T[0] = FChar::ToUpper(T[0]);
	const float Tw = TextW(T, 22, EFace::Bold) + 36.f * S, Ay = 44.f * S, Hh = 36.f * S;
	Panel(12.f * S, Ay, Tw, Hh, OPUi::HudChip);
	TextBox(T, 12.f * S, Ay, Tw, Hh, 22, OPUi::Text, 1, EFace::Bold);
}

void AOPHUD::DrawSpectator(AOPCharacter* View, AOPCharacter* Own, AOPPlayerState* PS)
{
	DrawMoney(PS, H - OPUi::Margin * S);   // the money stays, like in the living state

	const bool bSpec = View && View != Own;
	const float Hh = 80.f * S, Y = H - OPUi::Margin * S - Hh;
	if (!bSpec)
	{
		const float Tot = TextW(TEXT("NIE ŻYJESZ"), 40, EFace::Cond) + 80.f * S, X = W * 0.5f - Tot * 0.5f;
		Panel(X, Y, Tot, Hh, OPUi::HudPanel, OPUi::Danger);
		TextBox(TEXT("NIE ŻYJESZ"), X, Y, Tot, Hh, 40, OPUi::Danger, 1, EFace::Cond);
		return;
	}
	const FString Name = View->GetPlayerState() ? View->GetPlayerState()->GetPlayerName() : FString();
	const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Fire][0]);
	const float Kw = KeyCapW(Key, 28.f * S, 17), Nx = TextW(TEXT("następny"), OPUi::TLabel);
	const float Nw = FMath::Max3(TextW(Name, 34, EFace::Cond), TextW(TEXT("OBSERWUJESZ"), OPUi::TCaption, EFace::Bold), 150.f * S);
	const float Tot = 24.f * S + Nw + 30.f * S + 90.f * S + 30.f * S + Kw + 8.f * S + Nx + 24.f * S;
	const float X = W * 0.5f - Tot * 0.5f;
	Panel(X, Y, Tot, Hh, OPUi::HudPanel, OPUi::Brass);
	TextBox(TEXT("OBSERWUJESZ"), X + 24.f * S, Y + 12.f * S, Nw + 4.f, 18.f * S, OPUi::TCaption, OPUi::Amber, 0, EFace::Bold);
	TextBox(Name, X + 24.f * S, Y + 32.f * S, Nw + 4.f, 38.f * S, 34, OPUi::Ally, 0, EFace::Cond);
	const float Hx = X + 24.f * S + Nw + 30.f * S;
	const int32 Hp = FMath::Max(0, View->Health);
	Rect(Hx - 15.f * S, Y + 16.f * S, FMath::Max(1.f, S), Hh - 32.f * S, OPUi::BrassDim);
	TextBox(FString::Printf(TEXT("%d"), Hp), Hx, Y + 10.f * S, 90.f * S, 44.f * S, 44, Hp <= 30 ? OPUi::Danger : OPUi::Amber, 1, EFace::Cond);
	TextBox(TEXT("ZDROWIE"), Hx, Y + 54.f * S, 90.f * S, 18.f * S, OPUi::TCaption, OPUi::Muted, 1, EFace::Bold);
	const float Kx = Hx + 90.f * S + 30.f * S;
	Rect(Kx - 15.f * S, Y + 16.f * S, FMath::Max(1.f, S), Hh - 32.f * S, OPUi::BrassDim);
	KeyCap(Key, Kx, Y + (Hh - 28.f * S) * 0.5f, 28.f * S, 17, OPUi::Amber);
	TextBox(TEXT("następny"), Kx + Kw + 8.f * S, Y, Nx + 4.f, Hh, OPUi::TLabel, OPUi::Muted);
}

void AOPHUD::DrawHurt(AOPCharacter* Own)
{
	// health lost since the last frame: the edges flash; low health keeps a thin warm edge. The centre of the screen stays untouched.
	if (!Own) return;
	const int32 Hp = Own->Health;
	if (HurtPawn.Get() != Own) { HurtPawn = Own; LastHp = Hp; HurtAt = -10; HurtMarks.Reset(); }
	if (Hp < LastHp) { HurtAt = HudTime; HurtAmount = FMath::Clamp((LastHp - Hp) / 60.f, 0.25f, 1.f); }
	LastHp = Hp;
	const float Fl = FMath::Clamp(1.f - float(HudTime - HurtAt) / 0.5f, 0.f, 1.f) * HurtAmount;
	const float Low = Hp > 0 && Hp <= 30 ? 0.20f : 0.f;
	const float Alpha = FMath::Max(Fl * 0.65f, Low);
	if (Alpha <= 0.01f) return;
	const float Dx = H * 0.16f, Dy = H * 0.12f;
	const FLinearColor C = A(OPUi::Danger, Alpha), Z = A(OPUi::Danger, 0.f);
	OPDraw::FTris T;
	OPDraw::Quad(T, 0, 0, Dx, H, C, Z, Z, C);
	OPDraw::Quad(T, W - Dx, 0, Dx, H, Z, C, C, Z);
	OPDraw::Quad(T, 0, 0, W, Dy, C, C, Z, Z);
	OPDraw::Quad(T, 0, H - Dy, W, Dy, Z, Z, C, C);
	OPDraw::Draw(Canvas, T);
}

void AOPHUD::DrawLoading(const FOPLoadInfo& I)
{
	// opaque: nothing of the (black or half built) world and no HUD shows through
	Rect(0, 0, W, H, OPUi::InkDeep);
	OPDraw::Backdrop(Canvas, W, H, HudTime);
	const float Lx = 110.f * S, Cw = 620.f * S, Cy = H * 0.5f;
	Lantern(Lx + 30.f * S, Cy - 172.f * S, 76.f * S, OPUi::Amber, true, 0.30f);
	TextBox(TEXT("OVERPRINT"), Lx, Cy - 122.f * S, Cw, 108.f * S, 108, OPUi::Text, 0, EFace::Cond);
	TextBox(TEXT("5 na 5 · bomba"), Lx + 2.f * S, Cy - 14.f * S, Cw, 34.f * S, 22, OPUi::Amber, 0, EFace::Bold);
	TextBox(TEXT("Przygotowywanie grafiki"), Lx, Cy + 54.f * S, Cw, 40.f * S, OPUi::TTitle, OPUi::Text, 0, EFace::Bold);
	const float Bw = 560.f * S, Bh = 6.f * S, Y = Cy + 112.f * S;
	const float Pr = FMath::Clamp(I.Progress, 0.f, 1.f);
	Rect(Lx, Y, Bw, Bh, OPUi::Track);
	Rect(Lx, Y, Bw * Pr, Bh, OPUi::Amber);
	// moving highlight: the screen is alive even when the numbers stand still
	const float Hw = 90.f * S, Hx = Lx + (Bw - Hw) * FMath::Fmod(HudTime * 0.7f, 1.f);
	const float Hend = FMath::Min(Hx + Hw, Lx + Bw * Pr);
	if (Hend > Hx) Rect(Hx, Y, Hend - Hx, Bh, OPUi::AmberHi);
	Lantern(Lx + Bw * Pr, Y + Bh * 0.5f, 30.f * S, OPUi::Amber, true, 0.40f);
	FString St;
	switch (I.Stage)
	{
	case 0: St = TEXT("Wczytywanie świata"); break;
	case 1: St = FString::Printf(TEXT("Kompilowanie grafiki: zostało %d"), I.Pending); break;
	default: St = TEXT("Sprawdzanie, czy wszystko gotowe"); break;
	}
	TextBox(St, Lx, Y + 22.f * S, Bw, 30.f * S, OPUi::TBody, OPUi::Muted);
	TextBox(FString::Printf(TEXT("%d s"), (int32)I.Elapsed), Lx, Y + 22.f * S, Bw, 30.f * S, OPUi::TBody, OPUi::Muted, 2);
	TextBox(TEXT("Dzieje się to przy pierwszym uruchomieniu po aktualizacji. Kolejne starty są szybsze."), Lx, H - 112.f * S, W - 2.f * Lx, 30.f * S, OPUi::TLabel, OPUi::Muted);
	TextBox(TEXT("Esc – menu i wyjście z gry"), Lx, H - 82.f * S, Cw, 30.f * S, OPUi::TLabel, A(OPUi::Muted, 0.75f));
}

// declared in OPCharacter.h; here because only the HUD cares
void AOPCharacter::ClientHurtFrom_Implementation(uint8 Yaw)
{
	const APlayerController* P = Cast<APlayerController>(GetController());
#if !UE_BUILD_SHIPPING
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("OPNetLog"));
	if (bLog) UE_LOG(LogTemp, Display, TEXT("OPHURTFROM yaw %.0f"), FRotator::DecompressAxisFromByte(Yaw));
#endif
	if (P && P->IsLocalController()) if (AOPHUD* Hud = P->GetHUD<AOPHUD>()) Hud->AddHurtMark(FRotator::DecompressAxisFromByte(Yaw));
}

void AOPHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	PC = Cast<AOPPlayerController>(GetOwningPlayerController());
	if (!PC) return;
	W = Canvas->ClipX; H = Canvas->ClipY; S = FMath::Max(H / 1080.f, 0.75f) * OPS().UiScale;
	HudTime = GetWorld()->GetRealTimeSeconds();
#if !UE_BUILD_SHIPPING
	const double T0 = FPlatformTime::Seconds();
	DemoBackground();
#endif
	if (OPLoading::IsActive(GetWorld()))
	{
		DrawLoading(OPLoading::Info());
		if (PC->bMenu) Menu.Draw(this);
		return;
	}
	AOPPlayerState* PS = PC->GetPlayerState<AOPPlayerState>();
	AOPCharacter* Own = Cast<AOPCharacter>(PC->GetPawn());
	AOPCharacter* View = PC->GetViewChar();
	bool bAlive = Own && Own->IsAlive();
	// the planted bomb (banner with the site)
	{
		UWorld* Wd = GetWorld();
		const double Now = Wd->GetTimeSeconds();
		if (Now >= NextBombSearch)
		{
			NextBombSearch = Now + 0.5;
			BombCache = nullptr;
			for (TActorIterator<AOPBomb> It(Wd); It; ++It) { BombCache = *It; break; }
		}
	}
#if !UE_BUILD_SHIPPING
	{
		// -OPHudDemo: shows every panel in turn (cost measurement): utility chips, shop, scoreboard
		static const bool bDemo = FParse::Param(FCommandLine::Get(), TEXT("OPHudDemo"));
		if (bDemo)
		{
			const double T = HudTime;
			PC->bBuyMenu = T >= 8.0 && T < 11.0; PC->bScoreboard = T >= 11.0 && T < 14.0;
			if (Own && Own->Weapon && T < 11.0) { Own->Weapon->Smokes = 1; Own->Weapon->Flashes = 2; Own->Weapon->Charges = 1; }
		}
	}
	const bool bDemoShots = DemoActive();
	if (bDemoShots) DemoApply(Own, View, PS, bAlive);
	if (bDemoLoading)
	{
		FOPLoadInfo Fake; Fake.Stage = 1; Fake.Pending = 214; Fake.Progress = 0.62f; Fake.Elapsed = 14.0;
		DrawLoading(Fake);
		DemoRestore(Own);
		DemoStep();
		return;
	}
#endif

	// the main menu covers the game; the settings pages keep it visible so that changes of the picture can be seen
	if (!PC->bMenu || Menu.IsSettings())
	{
		DrawHurt(Own);
		DrawTop(PS);
		DrawKillFeed(PS);
		if (OPS().bShowStats) DrawNet(PS);
		DrawArea(bAlive ? Own : View);    // callout of the place where the viewed player stands
		DrawNames(PS);
		if (View) { DrawCrosshair(View); DrawHitMarker(View); }
		if (bAlive) DrawHurtMarks(Own);
		if (bAlive) { DrawStatus(Own, PS); DrawHints(Own, PS); }
		else DrawSpectator(View, Own, PS);
		// shop and scoreboard shrink as a whole when a small screen and a large interface scale leave too little height
		const float HudS = S;
		if (PC->bBuyMenu && !PC->bMenu) { S = FMath::Min(HudS, H / 880.f); DrawBuy(PS, Own); S = HudS; }
		if (PC->bScoreboard && !PC->bMenu) { S = FMath::Min(HudS, H / 880.f); DrawScoreboard(PS); S = HudS; }
	}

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
		static double Acc = 0, Max = 0, Next = 0; static int32 N = 0; static TArray<double> All;
		if (bLog)
		{
			const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
			Acc += Ms; Max = FMath::Max(Max, Ms); ++N; All.Add(Ms);
			if (T0 >= Next && N > 0) { if (Next > 0) All.Sort(); UE_LOG(LogTemp, Display, TEXT("OPHUDMED %.3f"), All[All.Num() / 2]); All.Reset(); UE_LOG(LogTemp, Display, TEXT("OPHUDCOST %dx%d avg %.3f ms max %.3f ms frames %d"), (int32)W, (int32)H, Acc / N, Max, N); Next = T0 + 5.0; Acc = 0; Max = 0; N = 0; }
		}
	}
#endif
	if (PC->bMenu) Menu.Draw(this);
#if !UE_BUILD_SHIPPING
	if (Menu.TestRunning()) Menu.TestTick(this);
	DemoLevels();
	DemoHits();
	DemoXhSheet();
	if (bDemoShots) { DemoRestore(Own); DemoStep(); }
#endif
}
