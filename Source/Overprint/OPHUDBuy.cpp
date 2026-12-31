// The buy wheel. Drawn only while it is open; nothing of it runs otherwise.
#include "OPHUD.h"
#include "OPBuyWheel.h"
#include "OPPlayerController.h"
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"

using OPUi::A;
using OPUi::EFace;

namespace
{
	const TCHAR* const GIconNames[] = { TEXT("pistol"), TEXT("heavypistol"), TEXT("smg"), TEXT("quietrifle"), TEXT("heavyrifle"), TEXT("sniper"), TEXT("smoke"), TEXT("flash"), TEXT("charge") };

	FVector2D WheelDir(float Deg) { const float R = FMath::DegreesToRadians(Deg); return FVector2D(FMath::Sin(R), -FMath::Cos(R)); }

	/** Part of a ring between two angles, with a gap of the same width in pixels along both sides; Fringe softens the two arcs. */
	void WheelRing(OPDraw::FTris& T, const FVector2D& C, float R0, float R1, float A0, float A1, float Gap, const FLinearColor& In, const FLinearColor& Out, float Fringe = 1.2f)
	{
		const float G0 = Gap > 0.f ? FMath::RadiansToDegrees(Gap * 0.5f / R0) : 0.f, G1 = Gap > 0.f ? FMath::RadiansToDegrees(Gap * 0.5f / R1) : 0.f;
		const int32 N = FMath::Max(2, FMath::CeilToInt((A1 - A0) / 4.f));
		FLinearColor InZ = In, OutZ = Out; InZ.A = 0.f; OutZ.A = 0.f;
		FVector2D P0, P1, Q0, Q1;
		for (int32 i = 0; i <= N; ++i)
		{
			const float U = (float)i / N;
			const FVector2D D0 = WheelDir(FMath::Lerp(A0 + G0, A1 - G0, U)), D1 = WheelDir(FMath::Lerp(A0 + G1, A1 - G1, U));
			const FVector2D In0 = C + D0 * R0, Out0 = C + D1 * R1, InF = C + D0 * (R0 - Fringe), OutF = C + D1 * (R1 + Fringe);
			if (i > 0)
			{
				OPDraw::Tri(T, P0, P1, Out0, In, Out, Out); OPDraw::Tri(T, P0, Out0, In0, In, Out, In);
				OPDraw::Tri(T, P1, Q1, OutF, Out, OutZ, OutZ); OPDraw::Tri(T, P1, OutF, Out0, Out, OutZ, Out);
				OPDraw::Tri(T, P0, Q0, InF, In, InZ, InZ); OPDraw::Tri(T, P0, InF, In0, In, InZ, In);
			}
			P0 = In0; P1 = Out0; Q0 = InF; Q1 = OutF;
		}
	}
}

void AOPHUD::LoadBuyIcons()
{
	for (const TCHAR* N : GIconNames)
		BuyIcons.Add(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/T_Icon_%s.T_Icon_%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet));
}

/** Icon = position in GIconNames; centred on (X, Y), Wd wide. */
void AOPHUD::BuyIcon(int32 Icon, float X, float Y, float Wd, const FLinearColor& C)
{
	if (!BuyIcons.IsValidIndex(Icon) || !BuyIcons[Icon] || !BuyIcons[Icon]->GetResource()) return;
	const float Hh = Wd / 2.4f;
	FCanvasTileItem Item(FVector2D(FMath::RoundToFloat(X - Wd * 0.5f), FMath::RoundToFloat(Y - Hh * 0.5f)), BuyIcons[Icon]->GetResource(), FVector2D(Wd, Hh), C);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AOPHUD::DrawBuy(AOPPlayerState* PS, AOPCharacter* Own)
{
#if !UE_BUILD_SHIPPING
	// -OPHudCost: what the open wheel costs on the game thread (median of 200 frames)
	struct FCost { double T0 = FPlatformTime::Seconds(); ~FCost() { static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("OPHudCost")); static TArray<double> All; if (!bLog) return; All.Add((FPlatformTime::Seconds() - T0) * 1000.0); if (All.Num() >= 200) { All.Sort(); UE_LOG(LogTemp, Display, TEXT("OPWHEELCOST median %.3f ms"), All[100]); All.Reset(); } } } Cost;
#endif
	const UOPWeaponComponent* Wp = Own ? Own->Weapon.Get() : nullptr;
	const FOPBuyWheel& Wh = PC->Wheel;
	const bool bDm = Wh.bDm;
	const AOPGameState* GS = GetWorld()->GetGameState<AOPGameState>();
	const bool bNow = bDm && GS && GS->DmCanChangeNow(PS);   // the pick comes at once, else with the next respawn
	const int32 Money = bDm ? MAX_int32 : (PS ? PS->Money : 0);
	auto Carried = [&](EOPItem It, int32& Max)
	{
		if (!bDm) return FOPBuyWheel::Have(Wp, It, Max);
		Max = 1;
		return PS && ((EOPItem)(uint8)PS->DmPrimary == It || (EOPItem)(uint8)PS->DmPistol == It) ? 1 : 0;
	};
	const bool bRange = AOPRange::IsOn();
	auto Refused = [&](EOPItem It) { return bDm ? It >= EOPItem::Smoke : FOPBuyWheel::Unavailable(Wp, It); };
	auto Cash = [bRange](int32 M) { return bRange ? FString(TEXT("za darmo")) : FString::Printf(TEXT("$%d"), M); };
	auto Purse = [&]() { return bRange ? FString() : Cash(Money); };
	auto Icon = [](EOPItem It) { return (int32)It - (int32)EOPItem::Pistol; };

	// size: as large as the screen allows below the round timer, whatever the interface scale says
	const float HudS = S;
	const float Cx = W * 0.5f, Cy = H * 0.5f;
	const float Ws = FMath::Min(HudS, (H * 0.5f - 138.f * HudS) / 380.f);
	S = Ws;
	const float Open = FMath::Clamp(float(HudTime - Wh.OpenedAt) / 0.08f, 0.f, 1.f);
	const float Grow = 0.92f + 0.08f * Open, Al = 0.4f + 0.6f * Open;
	const float Ro = 380.f * S * Grow, Ri = 144.f * S * Grow, Gap = FMath::Max(3.f, 9.f * S);
	const FVector2D C(Cx, Cy);
	const int32 N = Wh.Count(), Hov = Wh.Hover();

	// only a light shade behind the wheel, the rest of the view stays
	OPDraw::FTris T;
	WheelRing(T, C, Ri * 0.2f, Ro + 8.f * S, 0.f, 360.f, 0.f, FLinearColor(0.f, 0.f, 0.f, 0.30f * Al), FLinearColor(0.f, 0.f, 0.f, 0.30f * Al), 26.f * S);
	for (int32 i = 0; i < N; ++i)
	{
		const float Mid = FOPBuyWheel::Angle(i, N), A0 = Mid - 180.f / N, A1 = Mid + 180.f / N;
		const bool bHov = i == Hov;
		// dark lacquer, brass rim; the chosen sector glows amber from the outside in
		WheelRing(T, C, Ri, Ro, A0, A1, Gap, A(bHov ? OPUi::Col(52, 34, 58) : OPUi::Col(14, 11, 36), 0.95f * Al), A(bHov ? OPUi::Col(132, 80, 40) : OPUi::Col(36, 30, 74), 0.95f * Al));
		const float Th = FMath::Max(1.5f, (bHov ? 5.f : 2.f) * S);
		WheelRing(T, C, Ro - Th, Ro, A0, A1, Gap, A(bHov ? OPUi::AmberHi : OPUi::Brass, Al), A(bHov ? OPUi::AmberHi : OPUi::Brass, Al));
		WheelRing(T, C, Ri, Ri + FMath::Max(1.f, 2.f * S), A0, A1, Gap, A(OPUi::Brass, 0.75f * Al), A(OPUi::Brass, 0.75f * Al));
		if (bHov) WheelRing(T, C, Ro + 3.f * S, Ro + 22.f * S, A0, A1, Gap, A(OPUi::Amber, 0.55f * Al), A(OPUi::Amber, 0.f));
	}
	// centre: a lacquered disc
	WheelRing(T, C, 1.f, Ri - 12.f * S, 0.f, 360.f, 0.f, A(OPUi::Col(26, 21, 58), 0.97f * Al), A(OPUi::Col(14, 11, 36), 0.97f * Al));
	WheelRing(T, C, Ri - 14.f * S, Ri - 12.f * S, 0.f, 360.f, 0.f, A(OPUi::Brass, Al), A(OPUi::Brass, Al));
	// where the mouse points
	if (Wh.Ptr.Size() >= FOPBuyWheel::Dead)
	{
		const FVector2D D = Wh.Ptr.GetSafeNormal(), Nr(-D.Y, D.X), Tip = C + D * (Ri - 1.f * S), Back = C + D * (Ri - 12.f * S);
		const FVector2D P[3] = { Tip, Back + Nr * 9.f * S, Back - Nr * 9.f * S };
		OPDraw::Poly(T, P, 3, OPUi::AmberHi);
	}
	OPDraw::Draw(Canvas, T);

	// ---- sectors
	for (int32 i = 0; i < N; ++i)
	{
		const float Mid = FOPBuyWheel::Angle(i, N);
		const FVector2D D = WheelDir(Mid);
		const FVector2D P = C + D * (Ri + (Ro - Ri) * 0.56f);
		const float Bw = 210.f * S, X0 = P.X - Bw * 0.5f;
		const bool bHov = i == Hov;
		const TArray<EOPItem, TInlineAllocator<3>> Its = FOPBuyWheel::Items(Wh.Cat < 0 ? i : Wh.Cat);
		const bool bDirect = Wh.Cat < 0 && Its.Num() == 1, bItem = Wh.Cat >= 0 || bDirect;
		const EOPItem It = Its[Wh.Cat < 0 ? 0 : i];

		int32 Max = 1;
		const int32 Have = bItem ? Carried(It, Max) : 0;
		const bool bOwned = bItem && Have >= Max, bNo = bItem ? Refused(It) : Refused(Its[0]) && Refused(Its.Last());
		const bool bPoor = bItem && !bOwned && !bNo && Money < OPItemPrice(It);
		const FLinearColor Ic = (bPoor || bNo) ? FLinearColor(0.34f, 0.30f, 0.46f, 1.f) : (bHov ? OPUi::AmberHi : (bOwned ? OPUi::Amber : OPUi::Text));
		const FLinearColor Nc = (bPoor || bNo) ? OPUi::Faint : OPUi::Text;

		if (!bItem && i == 3) { BuyIcon(Icon(EOPItem::Smoke), P.X - 30.f * S, P.Y - 28.f * S, 130.f * S, Ic); BuyIcon(Icon(EOPItem::Flash), P.X + 30.f * S, P.Y - 28.f * S, 130.f * S, Ic); }
		else if (!bItem) BuyIcon(Icon(i == 2 ? EOPItem::HeavyRifle : It), P.X, P.Y - 28.f * S, 176.f * S, Ic);
		else BuyIcon(Icon(It), P.X, P.Y - 28.f * S, (It >= EOPItem::Smoke ? 150.f : 176.f) * S, Ic);

		FString Name = bItem ? OPItemName(It) : FString(FOPBuyWheel::CatName(i));
		if (It == EOPItem::Charge) Name = TEXT("Ładunek");
		TextBox(Name, X0, P.Y + 10.f * S, Bw, 28.f * S, 23, Nc, 1, EFace::Bold);
		const float Ly = P.Y + 38.f * S;
		if (!bItem) TextBox(bNo ? TEXT("NIEDOSTĘPNE") : i == 3 ? TEXT("dymny i błyskowy") : (i == 0 ? TEXT("2 bronie") : TEXT("3 bronie")), X0, Ly, Bw, 24.f * S, 17, OPUi::Muted, 1);
		else if (bNo) TextBox(TEXT("NIEDOSTĘPNY"), X0, Ly, Bw, 24.f * S, 17, OPUi::Muted, 1, EFace::Bold);
		else if (bOwned) TextBox(Max > 1 ? FString::Printf(TEXT("MASZ %d/%d"), Have, Max) : FString(bDm ? TEXT("WYBRANA") : TEXT("MASZ")), X0, Ly, Bw, 24.f * S, 19, OPUi::Amber, 1, EFace::Bold);
		else
		{
			const FString Price = It == EOPItem::Pistol || bDm ? FString(TEXT("za darmo")) : Cash(OPItemPrice(It));
			TextBox(Have > 0 ? FString::Printf(TEXT("%s  ·  masz %d/%d"), *Price, Have, Max) : Price, X0, Ly, Bw, 26.f * S, 24, bPoor ? OPUi::Danger : OPUi::Amber, 1, EFace::Cond);
		}
		// the number of the sector, on top of its block so that it never sits on a name
		const float Kh = 28.f * S;
		const FString Num = FString::Printf(TEXT("%d"), i + 1);
		KeyCap(Num, P.X - KeyCapW(Num, Kh, 18) * 0.5f, P.Y - 92.f * S, Kh, 18, bHov ? OPUi::AmberHi : OPUi::Muted);
	}

	// ---- centre
	const float Mw = 200.f * S, Mx = Cx - Mw * 0.5f;
	auto Line = [&](const FString& Txt, float Dy, float Hh, int32 Size, const FLinearColor& Col, EFace Face) { TextBox(Txt, Mx, Cy + Dy * S, Mw, Hh * S, Size, Col, 1, Face); };
	const TArray<EOPItem, TInlineAllocator<3>> CatIts = FOPBuyWheel::Items(Wh.Cat >= 0 ? Wh.Cat : (Hov >= 0 ? Hov : 0));
	const bool bDetail = Hov >= 0 && (Wh.Cat >= 0 || CatIts.Num() == 1);
	if (bDetail)
	{
		const EOPItem It = CatIts[Wh.Cat >= 0 ? Hov : 0];
		int32 Max = 1;
		const int32 Have = Carried(It, Max), Price = OPItemPrice(It);
		if (!bDm) Line(Purse(), -112.f, 24.f, 20, OPUi::Amber, EFace::Cond);
		Line(It == EOPItem::Charge ? FString(TEXT("Ładunek")) : OPItemName(It), -84.f, 28.f, 22, OPUi::Text, EFace::Bold);
		if (bDm) Line(TEXT("za darmo"), -54.f, 30.f, 24, OPUi::Amber, EFace::Cond);
		else Line(Cash(Price), -56.f, 36.f, 36, Money >= Price || Have >= Max ? OPUi::Amber : OPUi::Danger, EFace::Cond);
		if (bDm) Line(Have >= Max ? TEXT("wybrana") : (bNow ? TEXT("od razu") : TEXT("po odrodzeniu")), -18.f, 22.f, 16, Have >= Max ? OPUi::Amber : OPUi::Muted, EFace::Bold);
		else if (Refused(It)) Line(bRange ? TEXT("tutaj tylko broń") : TEXT("masz ciężki pistolet"), -18.f, 22.f, 16, OPUi::Muted, EFace::Medium);
		else if (Have >= Max) Line(TEXT("już masz"), -18.f, 22.f, 16, OPUi::Amber, EFace::Bold);
		else if (Money < Price) Line(FString::Printf(TEXT("brakuje %s"), *Cash(Price - Money)), -18.f, 22.f, 16, OPUi::Danger, EFace::Bold);
		else Line(bRange ? FString(TEXT("weź do ręki")) : FString::Printf(TEXT("zostanie %s"), *Cash(Money - Price)), -18.f, 22.f, 16, OPUi::Muted, EFace::Medium);
		if (It < EOPItem::Smoke)
		{
			const FOPWeaponStats& St = OPWeapon((EOPWeaponId)(uint8)It);
			const TCHAR* Lab[3] = { TEXT("obrażenia"), TEXT("strz./min"), TEXT("magazynek") };
			const float Val[3] = { St.BodyDamage, St.RPM, (float)St.Mag }, Top[3] = { 115.f, 900.f, 30.f };
			for (int32 i = 0; i < 3; ++i)
			{
				const float Y = Cy + (12.f + i * 26.f) * S, Lw = 188.f * S, Lx = Cx - Lw * 0.5f;
				TextBox(Lab[i], Lx, Y, 80.f * S, 20.f * S, 15, OPUi::Muted, 0, EFace::Medium);
				const float Bx = Lx + 86.f * S, Bw = Lw - 86.f * S - 38.f * S;
				Rect(Bx, Y + 7.f * S, Bw, 6.f * S, OPUi::Track);
				Rect(Bx, Y + 7.f * S, Bw * FMath::Clamp(Val[i] / Top[i], 0.04f, 1.f), 6.f * S, OPUi::Amber);
				TextBox(FString::Printf(TEXT("%d"), FMath::RoundToInt(Val[i])), Lx, Y, Lw, 20.f * S, 18, OPUi::Text, 2, EFace::Cond);
			}
		}
		else
		{
			const bool bSm = It == EOPItem::Smoke, bFl = It == EOPItem::Flash;
			Line(bSm ? TEXT("zasłania widok") : (bFl ? TEXT("oślepia patrzących") : TEXT("przyklejasz do ściany")), 16.f, 22.f, 16, OPUi::Text, EFace::Medium);
			Line(bSm ? TEXT("przez ok. 18 s") : (bFl ? TEXT("można mieć dwa") : TEXT("i odpalasz")), 40.f, 22.f, 16, OPUi::Muted, EFace::Medium);
		}
	}
	else if (Hov >= 0)
	{
		if (!bDm) Line(Purse(), -96.f, 24.f, 20, OPUi::Amber, EFace::Cond);
		Line(FOPBuyWheel::CatName(Hov), -62.f, 34.f, 28, OPUi::Text, EFace::Bold);
		for (int32 i = 0; i < CatIts.Num(); ++i)
			Line(bDm ? OPItemName(CatIts[i]) : FString::Printf(TEXT("%s  %s"), *OPItemName(CatIts[i]), *Cash(OPItemPrice(CatIts[i]))), -16.f + i * 26.f, 24.f, 16, Money >= OPItemPrice(CatIts[i]) ? OPUi::Muted : A(OPUi::Danger, 0.9f), EFace::Medium);
	}
	else
	{
		Lantern(Cx, Cy - 66.f * S, 62.f * S, OPUi::Amber, true, 0.28f);
		Line(Wh.Cat < 0 ? FString(bRange ? TEXT("Wybór broni") : (bDm ? TEXT("Broń") : TEXT("Sklep"))) : FString(FOPBuyWheel::CatName(Wh.Cat)), -24.f, 30.f, 24, OPUi::Text, EFace::Bold);
		if (bDm) Line(bNow ? TEXT("od razu") : TEXT("po odrodzeniu"), 14.f, 30.f, 22, OPUi::Amber, EFace::Bold);
		else Line(Cash(Money), 10.f, 56.f, 52, OPUi::Amber, EFace::Cond);
	}

	// ---- how to use it, keys from the settings
	S = FMath::Max(Ws, 0.75f * HudS);
	const FString Key = OPKeyName(OPS().Keys[(int32)EOPAction::Buy][0]);
	FString Hint = Wh.Cat < 0 ? FString::Printf(TEXT("1–%d – kategoria   ·   LPM – wybierz   ·   PPM, %s, Esc – zamknij"), N, *Key)
		: FString::Printf(TEXT("1–%d – kup   ·   LPM – kup wskazane   ·   PPM – wróć   ·   %s, Esc – zamknij"), N, *Key);
	if (bDm && Wh.Cat >= 0) Hint = FString::Printf(TEXT("1–%d – weź   ·   LPM – weź wskazaną   ·   PPM – wróć   ·   %s, Esc – zamknij"), N, *Key);
	// a refused pick answers here for a moment
	const bool bDeny = Wh.Deny && GetWorld()->GetRealTimeSeconds() - Wh.DenyAt < 1.5;
	if (bDeny) Hint = Wh.Deny;
	const float Hw = TextW(Hint, OPUi::TLabel, EFace::Medium) + 36.f * S, Hh = 34.f * S, Hy = Cy + 380.f * Ws + 10.f * S;
	Panel(Cx - Hw * 0.5f, Hy, Hw, Hh, OPUi::HudChip, bDeny ? OPUi::Danger : OPUi::BrassDim);
	TextBox(Hint, Cx - Hw * 0.5f, Hy, Hw, Hh, OPUi::TLabel, bDeny ? OPUi::Danger : OPUi::Muted, 1);
	S = HudS;
}
