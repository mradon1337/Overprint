#include "OPMenu.h"
#include "OPMapEdit.h"
#include "OPMapEditor.h"
#include "Overprint.h"
#include "OPHUD.h"
#include "OPPlayerController.h"
#include "OPSettings.h"
#include "OPGfxAuto.h"
#include "OPUi.h"
#include "OPUiDraw.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"

namespace
{
	using OPUi::Col;

	bool KeyChar(const FKey& Key, bool bShift, TCHAR& Out)
	{
		const FString N = Key.GetFName().ToString();
		static const TCHAR* Digits[] = { TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine") };
		for (int32 i = 0; i < 10; ++i)
		{
			if (N == Digits[i]) { Out = TEXT('0') + i; return true; }
			if (N == FString(TEXT("NumPad")) + Digits[i]) { Out = TEXT('0') + i; return true; }
		}
		if (N == TEXT("Period") || N == TEXT("Decimal") || N == TEXT("Comma")) { Out = TEXT('.'); return true; }
		(void)bShift;
		return false;
	}
}

// ---------------------------------------------------------------------------------------------------- crosshair

void OPDrawCrosshair(AOPHUD* Hud, float Cx, float Cy, float SpreadPx, float Scale)
{
	const FOPSettings& X = OPS();
	const float Gap = X.bXhDynamic ? FMath::Max(X.XhGap * Scale, SpreadPx) : X.XhGap * Scale;
	const float Len = X.XhLen * Scale;
	const float T = FMath::Max(1.f, FMath::RoundToFloat(X.XhThick * Scale));
	const float O = FMath::Max(1.f, FMath::CeilToFloat(Scale - 0.1f));
	FLinearColor Col = FLinearColor::FromSRGBColor(X.XhColor); Col.A = X.XhOpacity;
	const FLinearColor Blk(0.f, 0.f, 0.f, X.XhOpacity);
	const float Ox = FMath::RoundToFloat(Cx), Oy = FMath::RoundToFloat(Cy);
	auto Bar = [&](float x, float y, float w, float h)
	{
		if (X.bXhOutline) Hud->DrawRect(Blk, x - O, y - O, w + 2 * O, h + 2 * O);
	};
	auto Fill = [&](float x, float y, float w, float h) { Hud->DrawRect(Col, x, y, w, h); };
	const float Half = FMath::RoundToFloat(T * 0.5f);
	if (Len > 0.f)
	{
		Bar(Ox - Half, Oy - Gap - Len, T, Len); Bar(Ox - Half, Oy + Gap, T, Len);
		Bar(Ox - Gap - Len, Oy - Half, Len, T); Bar(Ox + Gap, Oy - Half, Len, T);
		Fill(Ox - Half, Oy - Gap - Len, T, Len); Fill(Ox - Half, Oy + Gap, T, Len);
		Fill(Ox - Gap - Len, Oy - Half, Len, T); Fill(Ox + Gap, Oy - Half, Len, T);
	}
	if (X.bXhDot) { Bar(Ox - Half, Oy - Half, T, T); Fill(Ox - Half, Oy - Half, T, T); }
}

// ---------------------------------------------------------------------------------------------------- basics

float FOPMenu::Now() const { return PC && PC->GetWorld() ? PC->GetWorld()->GetRealTimeSeconds() : 0.f; }

void FOPMenu::Rect(float x, float y, float w, float h, const FLinearColor& C)
{
	Hud->DrawRect(C, FMath::RoundToFloat(x), FMath::RoundToFloat(y), FMath::RoundToFloat(w), FMath::RoundToFloat(h));
}
void FOPMenu::Frame(float x, float y, float w, float h, const FLinearColor& C, float Th)
{
	Th = FMath::Max(1.f, FMath::RoundToFloat(Th));
	Rect(x, y, w, Th, C); Rect(x, y + h - Th, w, Th, C); Rect(x, y + Th, Th, h - 2 * Th, C); Rect(x + w - Th, y + Th, Th, h - 2 * Th, C);
}

void FOPMenu::Txt(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align, OPUi::EFace Face)
{
	Hud->TextBox(T, X, Y, Bw, Bh, Size, C, Align, Face);
}

FOPMenu::FHit& FOPMenu::Add(float x, float y, float w, float h, FName Name, int32 Kind, TFunction<void(float)> Fn)
{
	FHit& Hh = Hits.AddDefaulted_GetRef();
	Hh.X = x; Hh.Y = y; Hh.W = w; Hh.H = h; Hh.Name = Name; Hh.Kind = Kind; Hh.Fn = MoveTemp(Fn);
	return Hh;
}

FOPMenu::FHit* FOPMenu::Find(FName Name)
{
	for (FHit& Ht : Hits) if (Ht.Name == Name) return &Ht;
	return nullptr;
}

void FOPMenu::SetToast(const FString& T) { Toast = T; ToastUntil = Now() + 4.0; }
void FOPMenu::Changed() { bDirty = true; }
void FOPMenu::GfxChanged(bool bPreset)
{
	OPS().GfxAuto = 0;   // the player's own choice from now on
	if (!bPreset) OPS().DetectPreset();
	UWorld* Wd = PC ? PC->GetWorld() : nullptr;
	OPApplyGraphics(Wd); OPApplyWorld(Wd);
	bDirty = true;
}
void FOPMenu::Commit() { if (bDirty) { bDirty = false; OPS().Clamp(); OPSaveAll(); } }

void FOPMenu::OnOpen()
{
	Page = 0; bLmb = false; PressName = DragName = NAME_None; bCapture = false; EditName = NAME_None; bConfirm = false; bPendInit = false;
	OPSetMenuOpen(true);
}

void FOPMenu::OnClose()
{
	EditCancel();
	bCapture = false;
	if (bConfirm) EndConfirm(false);
	Commit();
	bLmb = false; PressName = DragName = NAME_None;
	OPSetMenuOpen(false);
}

void FOPMenu::SyncPending()
{
	const FOPDisplayState D = OPGetDisplay();
	PendMode = D.Mode; PendRes = D.Res; bPendInit = true;
}

// ---------------------------------------------------------------------------------------------------- input

void FOPMenu::DragTo(const FVector2D& Pos)
{
	FHit* Ht = Find(DragName);
	if (!Ht || Ht->Kind != 1) return;
	const float F = FMath::Clamp((float)((Pos.X - Ht->X) / FMath::Max(1.f, Ht->W)), 0.f, 1.f);
	TFunction<void(float)> Fn = Ht->Fn;
	if (Fn) Fn(F);
}

bool FOPMenu::MouseDown(const FVector2D& Pos)
{
	bLmb = true;
	if (PC) PC->bIpFocus = false;
	if (bCapture) bCapture = false;
	const FHit* Found = nullptr;
	for (int32 i = Hits.Num() - 1; i >= 0; --i)
	{
		const FHit& Ht = Hits[i];
		if (Pos.X >= Ht.X && Pos.X <= Ht.X + Ht.W && Pos.Y >= Ht.Y && Pos.Y <= Ht.Y + Ht.H) { Found = &Ht; break; }
	}
	if (EditName != NAME_None && (!Found || Found->Name != EditName)) EditCommit();
	if (!Found) return false;
	const FHit Ht = *Found; // the callbacks can rebuild the list
	PressName = Ht.Name;
	if (Ht.Kind == 0) { if (Ht.Fn) Ht.Fn(0.f); }
	else if (Ht.Kind == 1)
	{
		DragName = Ht.Name;
		if (Ht.Fn) Ht.Fn(FMath::Clamp((float)((Pos.X - Ht.X) / FMath::Max(1.f, Ht.W)), 0.f, 1.f));
	}
	else if (Ht.Kind == 2)
	{
		EditName = Ht.Name; EditText.Reset(); EditSet = Ht.Fn; EditMin = Ht.Min; EditMax = Ht.Max; EditDec = Ht.Dec;
	}
	return true;
}

void FOPMenu::MouseUp()
{
	bLmb = false; PressName = NAME_None; DragName = NAME_None;
	Commit();
}

bool FOPMenu::MouseRight(const FVector2D& Pos)
{
	if (bCapture) { FinishCapture(EKeys::RightMouseButton); return true; }
	for (int32 i = Hits.Num() - 1; i >= 0; --i)
	{
		const FHit& Ht = Hits[i];
		if (Pos.X >= Ht.X && Pos.X <= Ht.X + Ht.W && Pos.Y >= Ht.Y && Pos.Y <= Ht.Y + Ht.H)
		{
			if (Ht.OnRight) { TFunction<void()> F = Ht.OnRight; F(); Commit(); return true; }
			break;
		}
	}
	return false;
}

bool FOPMenu::OtherMouse(const FKey& K)
{
	if (bCapture && FOPSettings::CanBind(K)) { FinishCapture(K); return true; }
	return false;
}

void FOPMenu::FinishCapture(const FKey& K)
{
	if (!bCapture) return;
	bCapture = false;
	if (!FOPSettings::CanBind(K)) return;
	const FString Lost = OPS().Bind((EOPAction)CapAction, CapSlot, K);
	bDirty = true;
	SetToast(Lost.IsEmpty() ? FString::Printf(TEXT("%s: %s"), *OPActionName((EOPAction)CapAction), *OPKeyName(K))
		: FString::Printf(TEXT("Klawisz %s przeniesiony z akcji „%s”"), *OPKeyName(K), *Lost));
	Commit();
}

void FOPMenu::EditCommit()
{
	if (EditName == NAME_None) return;
	if (!EditText.IsEmpty() && EditSet)
	{
		const float V = FMath::Clamp(FCString::Atof(*EditText), EditMin, EditMax);
		EditSet(V);
		bDirty = true;
	}
	EditName = NAME_None; EditText.Reset(); EditSet = nullptr;
	Commit();
}
void FOPMenu::EditCancel() { EditName = NAME_None; EditText.Reset(); EditSet = nullptr; }

bool FOPMenu::Key(const FKey& K, EInputEvent E, bool bShift)
{
	const bool bDown = (E == IE_Pressed || E == IE_Repeat || E == IE_DoubleClick);
	if (bCapture)
	{
		if (bDown && E != IE_Repeat)
		{
			if (K == EKeys::Escape) bCapture = false; else FinishCapture(K);
		}
		return true;
	}
	if (EditName != NAME_None)
	{
		if (bDown)
		{
			if (K == EKeys::BackSpace) { if (!EditText.IsEmpty()) EditText.LeftChopInline(1); }
			else if (K == EKeys::Enter || K == EKeys::SpaceBar) EditCommit();
			else if (K == EKeys::Escape) EditCancel();
			else
			{
				TCHAR Ch;
				if (KeyChar(K, bShift, Ch) && EditText.Len() < 8 && !(Ch == TEXT('.') && EditText.Contains(TEXT(".")))) EditText.AppendChar(Ch);
			}
		}
		return !K.IsGamepadKey();
	}
	return false;
}

bool FOPMenu::Escape()
{
	if (bConfirm) { EndConfirm(false); return true; }
	if (bCapture) { bCapture = false; return true; }
	if (EditName != NAME_None) { EditCancel(); return true; }
	if (Page == 1) { Commit(); Page = 0; return true; }
	return false;
}

// ---------------------------------------------------------------------------------------------------- widgets

/** Background and brass edge of a control, the same for every widget (states in OPUi::Control). */
void FOPMenu::Plate(float x, float y, float w, float h, const OPUi::FStyle& St)
{
	Rect(x, y, w, h, St.Fill);
	Frame(x, y, w, h, St.Line, S);
}

FOPMenu::FRowRect FOPMenu::Row(const FString& Label, float Share)
{
	const float y = Cy, rh = 46.f * S;
	Rect(Cx, y, Cw, rh, OPUi::Row);
	Txt(Label, Cx + 16.f * S, y, Cw * Share - 20.f * S, rh, 20, OPUi::Text);
	Cy += 52.f * S;
	return { Cx + Cw * Share, y + 6.f * S, Cw * (1.f - Share) - 10.f * S, rh - 12.f * S };
}

void FOPMenu::Section(const FString& Title)
{
	Txt(FText::FromString(Title).ToUpper().ToString(), Cx + 2.f * S, Cy, Cw, 28.f * S, 18, OPUi::Amber, 0, OPUi::EFace::Bold);
	Rect(Cx, Cy + 31.f * S, Cw, FMath::Max(1.f, S), OPUi::BrassDim);
	Cy += 42.f * S;
}

/** Explanation text, wrapped to the column. */
void FOPMenu::Note(const FString& T)
{
	TArray<FString> Words;
	T.ParseIntoArray(Words, TEXT(" "));
	const float Max = Cw - 12.f * S;
	FString Line;
	auto Flush = [&]()
	{
		Txt(Line, Cx + 6.f * S, Cy, 0.f, 24.f * S, 17, OPUi::Muted, 0, OPUi::EFace::Regular);
		Cy += 24.f * S;
	};
	for (const FString& Wd : Words)
	{
		const FString Next = Line.IsEmpty() ? Wd : Line + TEXT(" ") + Wd;
		if (!Line.IsEmpty() && Hud->Measure(Next, FMath::Max(8, FMath::RoundToInt(17 * S)), OPUi::EFace::Regular).X > Max) { Flush(); Line = Wd; }
		else Line = Next;
	}
	if (!Line.IsEmpty()) Flush();
	Cy += 6.f * S;
}

void FOPMenu::Button(FName Name, const FString& Label, float x, float y, float w, float h, TFunction<void(float)> Fn, bool bPrimary, bool bEnabled)
{
	OPUi::FState St;
	St.bEnabled = bEnabled; St.bPrimary = bPrimary && bEnabled;
	St.bHover = bEnabled && Over(x, y, w, h); St.bPress = bEnabled && PressName == Name && bLmb;
	const OPUi::FStyle L = OPUi::Control(St);
	Hud->Panel(x, y, w, h, L.Fill, L.Line);
	Txt(Label, x + 8.f * S, y, w - 16.f * S, h, 22, L.Text, 1, OPUi::EFace::Bold);
	if (bEnabled) Add(x, y, w, h, Name, 0, MoveTemp(Fn));
}

void FOPMenu::Toggle(FName Name, const FString& Label, bool bOn, TFunction<void(bool)> Set)
{
	const FRowRect R = Row(Label);
	const float pw = 60.f * S, ph = 28.f * S, py = R.Y + (R.H - ph) * 0.5f;
	const bool bHover = Over(R.X, R.Y, R.W, R.H);
	Rect(R.X, py, pw, ph, bOn ? (bHover ? OPUi::AmberHi : OPUi::Amber) : OPUi::Track);
	Frame(R.X, py, pw, ph, bHover ? OPUi::BrassHi : OPUi::BrassDim, S);
	const float kn = ph - 8.f * S;
	Rect(bOn ? R.X + pw - kn - 4.f * S : R.X + 4.f * S, py + 4.f * S, kn, kn, bOn ? OPUi::OnAmber : OPUi::Muted);
	Txt(bOn ? TEXT("Włączone") : TEXT("Wyłączone"), R.X + pw + 14.f * S, R.Y, R.W - pw - 14.f * S, R.H, 19, bOn ? OPUi::Text : OPUi::Muted);
	Add(R.X, R.Y, R.W, R.H, Name, 0, [this, bOn, Set](float) { Set(!bOn); Changed(); });
}

void FOPMenu::Segments(FName Name, const TArray<FString>& Opts, int32 Cur, float x0, float y, float w, float h, int32 Size, TFunction<void(int32)> Set, bool bEnabled)
{
	const int32 N = Opts.Num();
	const float Sw = w / FMath::Max(1, N), Gap = FMath::Max(1.f, 2.f * S);
	for (int32 i = 0; i < N; ++i)
	{
		const float x = x0 + i * Sw, wd = Sw - (i + 1 < N ? Gap : 0.f);
		const FName Id(*FString::Printf(TEXT("%s.%d"), *Name.ToString(), i));
		OPUi::FState St;
		St.bEnabled = bEnabled; St.bSelected = i == Cur;
		St.bHover = bEnabled && Over(x, y, wd, h); St.bPress = bEnabled && PressName == Id && bLmb;
		const OPUi::FStyle L = OPUi::Control(St);
		Plate(x, y, wd, h, L);
		Txt(Opts[i], x + 4.f * S, y, wd - 8.f * S, h, Size, (!bEnabled && i == Cur) ? OPUi::Muted : L.Text, 1, i == Cur ? OPUi::EFace::Bold : OPUi::EFace::Medium);
		if (bEnabled) Add(x, y, wd, h, Id, 0, [this, Set, i](float) { Set(i); Changed(); });
	}
}

void FOPMenu::Choice(FName Name, const FString& Label, const TArray<FString>& Opts, int32 Cur, TFunction<void(int32)> Set, bool bEnabled)
{
	const FRowRect R = Row(Label, Opts.Num() > 4 ? 0.36f : 0.40f);
	const int32 N = Opts.Num();
	if (N == 0) return;
	Cur = FMath::Clamp(Cur, 0, N - 1);
	if (N <= 5) { Segments(Name, Opts, Cur, R.X, R.Y, R.W, R.H, 19, Set, bEnabled); return; }
	const float Aw = R.H;
	for (int32 d = 0; d < 2; ++d)
	{
		const float x = d == 0 ? R.X : R.X + R.W - Aw;
		const FName Id(*FString::Printf(TEXT("%s.%s"), *Name.ToString(), d == 0 ? TEXT("l") : TEXT("r")));
		OPUi::FState St;
		St.bEnabled = bEnabled; St.bHover = bEnabled && Over(x, R.Y, Aw, R.H); St.bPress = bEnabled && PressName == Id && bLmb;
		const OPUi::FStyle L = OPUi::Control(St);
		Plate(x, R.Y, Aw, R.H, L);
		Txt(d == 0 ? TEXT("<") : TEXT(">"), x, R.Y, Aw, R.H, 24, L.Text, 1, OPUi::EFace::Bold);
		if (bEnabled) Add(x, R.Y, Aw, R.H, Id, 0, [this, Set, Cur, N, d](float) { Set((Cur + (d == 0 ? -1 : 1) + N) % N); Changed(); });
	}
	Rect(R.X + Aw + 2.f * S, R.Y, R.W - 2.f * Aw - 4.f * S, R.H, OPUi::Row);
	Txt(Opts[Cur], R.X + Aw, R.Y, R.W - 2.f * Aw, R.H, 20, bEnabled ? OPUi::Text : OPUi::Faint, 1, OPUi::EFace::Bold);
}

void FOPMenu::Slider(FName Name, const FString& Label, TFunction<float()> Get, TFunction<void(float)> Set, float Min, float Max, float Step, int32 Dec, const FString& Suffix)
{
	const FRowRect R = Row(Label, 0.36f);
	const float Bw = 100.f * S, Gp = 14.f * S, Tw = R.W - Bw - Gp;
	const float V = FMath::Clamp(Get(), Min, Max);
	const float F = (V - Min) / FMath::Max(1e-6f, Max - Min);
	const bool bDrag = DragName == Name;
	const bool bHover = Over(R.X, R.Y, Tw, R.H) || bDrag;
	const float ty = R.Y + R.H * 0.5f - 3.f * S;
	Rect(R.X, ty, Tw, 6.f * S, OPUi::Track);
	Rect(R.X, ty, Tw * F, 6.f * S, bHover ? OPUi::AmberHi : OPUi::Amber);
	const float hw = 12.f * S, hh = 26.f * S;
	Rect(R.X + Tw * F - hw * 0.5f, R.Y + R.H * 0.5f - hh * 0.5f, hw, hh, bDrag ? OPUi::AmberHi : (bHover ? OPUi::Col(255, 255, 255) : OPUi::Text));
	Add(R.X, R.Y, Tw, R.H, Name, 1, [this, Set, Min, Max, Step](float Fr)
	{
		float X = Min + Fr * (Max - Min);
		if (Step > 0.f) X = Min + FMath::RoundToFloat((X - Min) / Step) * Step;
		Set(FMath::Clamp(X, Min, Max)); Changed();
	});
	// value box (click and type)
	const FName VId(*(Name.ToString() + TEXT(".v")));
	const bool bEdit = EditName == VId;
	const float Vx = R.X + Tw + Gp;
	OPUi::FState St;
	St.bFocus = bEdit; St.bHover = Over(Vx, R.Y, Bw, R.H);
	const OPUi::FStyle L = OPUi::Control(St);
	Plate(Vx, R.Y, Bw, R.H, L);
	FString Shown = FString::Printf(TEXT("%.*f%s"), Dec, V, *Suffix);
	FLinearColor Tc = OPUi::AmberHi;
	if (bEdit)
	{
		const bool bCaret = FMath::Fmod(Now(), 1.0) < 0.5;
		Shown = EditText.IsEmpty() ? FString(bCaret ? TEXT("|") : TEXT("")) : EditText + (bCaret ? TEXT("|") : TEXT(""));
		if (EditText.IsEmpty()) Tc = OPUi::Muted;
	}
	Txt(Shown, Vx, R.Y, Bw, R.H, 21, Tc, 1, OPUi::EFace::Bold);
	FHit& Hv = Add(Vx, R.Y, Bw, R.H, VId, 2, [Set](float X) { Set(X); });
	Hv.Min = Min; Hv.Max = Max; Hv.Dec = Dec; Hv.Val = V;
}

void FOPMenu::Swatches()
{
	static const FColor Cols[8] = { FColor(51, 255, 102), FColor(255, 255, 255), FColor(255, 235, 50), FColor(0, 230, 255), FColor(255, 90, 200), FColor(255, 60, 60), FColor(255, 150, 40), FColor(90, 140, 255) };
	const FRowRect R = Row(TEXT("Kolor"));
	const float Gp = 8.f * S, Sw = FMath::Min(R.H, (R.W - 7 * Gp) / 8.f);
	for (int32 i = 0; i < 8; ++i)
	{
		const float x = R.X + i * (Sw + Gp), y = R.Y + (R.H - Sw) * 0.5f;
		const FColor C = Cols[i];
		const bool bSel = OPS().XhColor == C, bHover = Over(x, y, Sw, Sw);
		if (bSel) Rect(x - 3.f * S, y - 3.f * S, Sw + 6.f * S, Sw + 6.f * S, OPUi::Amber);
		else if (bHover) Rect(x - 2.f * S, y - 2.f * S, Sw + 4.f * S, Sw + 4.f * S, OPUi::BrassHi);
		Rect(x, y, Sw, Sw, FLinearColor::FromSRGBColor(C));
		Add(x, y, Sw, Sw, FName(*FString::Printf(TEXT("xh.col.%d"), i)), 0, [this, C](float) { OPS().XhColor = C; Changed(); });
	}
}

void FOPMenu::KeyRows(int32 From, int32 To)
{
	for (int32 a = From; a < To; ++a)
	{
		const FRowRect R = Row(OPActionName((EOPAction)a), 0.32f);
		const float Gp = 8.f * S, Bw = (R.W - Gp) * 0.5f;
		for (int32 s = 0; s < 2; ++s)
		{
			const float x = R.X + s * (Bw + Gp);
			const FName Id(*FString::Printf(TEXT("key.%d.%d"), a, s));
			const bool bCap = bCapture && CapAction == a && CapSlot == s;
			OPUi::FState St;
			St.bFocus = bCap; St.bHover = Over(x, R.Y, Bw, R.H); St.bPress = PressName == Id && bLmb;
			const OPUi::FStyle L = OPUi::Control(St);
			Plate(x, R.Y, Bw, R.H, L);
			const FKey K = OPS().Keys[a][s];
			Txt(bCap ? FString(TEXT("Naciśnij klawisz…")) : OPKeyName(K), x, R.Y, Bw, R.H, 19, bCap ? OPUi::Amber : (K.IsValid() ? OPUi::Text : OPUi::Faint), 1, OPUi::EFace::Bold);
			FHit& Hk = Add(x, R.Y, Bw, R.H, Id, 0, [this, a, s](float) { bCapture = true; CapAction = a; CapSlot = s; });
			Hk.OnRight = [this, a, s]() { OPS().Keys[a][s] = FKey(); bDirty = true; SetToast(FString::Printf(TEXT("Usunięto klawisz akcji „%s”"), *OPActionName((EOPAction)a))); };
		}
	}
}

// ---------------------------------------------------------------------------------------------------- pages

void FOPMenu::BeginConfirm(int32 PrevMode, FIntPoint PrevRes)
{
	OldMode = PrevMode; OldRes = PrevRes; bConfirm = true; ConfirmEnd = Now() + 10.0;
}

void FOPMenu::EndConfirm(bool bKeep)
{
	bConfirm = false;
	if (bKeep) { OPConfirmDisplay(); SyncPending(); }
	else { OPSetDisplayMode(OldMode, OldRes); PendMode = OldMode; PendRes = OldRes; SetToast(TEXT("Przywrócono poprzednie ustawienia obrazu")); }
}

void FOPMenu::DrawConfirm()
{
	bBlock = false;
	Rect(0, 0, W, H, OPUi::Dim);
	const float Pw = 660.f * S, Ph = 270.f * S, X = (W - Pw) * 0.5f, Y = (H - Ph) * 0.5f;
	Hud->Panel(X, Y, Pw, Ph, OPUi::Panel, OPUi::Amber);
	Txt(TEXT("Zachować te ustawienia obrazu?"), X, Y + 28.f * S, Pw, 50.f * S, 34, OPUi::Text, 1, OPUi::EFace::Cond);
	const int32 Left = FMath::Max(0, FMath::CeilToInt((float)(ConfirmEnd - Now())));
	Txt(FString::Printf(TEXT("Za %d s wrócą poprzednie ustawienia."), Left), X, Y + 88.f * S, Pw, 40.f * S, 22, OPUi::Muted, 1);
	const float Bw = 250.f * S, Bh = 54.f * S, By = Y + Ph - Bh - 34.f * S;
	Button(TEXT("confirm.keep"), TEXT("Zachowaj"), X + 60.f * S, By, Bw, Bh, [this](float) { EndConfirm(true); }, true);
	Button(TEXT("confirm.revert"), TEXT("Cofnij"), X + Pw - Bw - 60.f * S, By, Bw, Bh, [this](float) { EndConfirm(false); });
}

void FOPMenu::DrawMain()
{
	// the night town with the menu as a column on its calm left side
	OPDraw::Backdrop(Hud->Canvas, W, H, Now());
	const float Cwd = 540.f * S, X = 110.f * S, Bh = 58.f * S, Gp = 12.f * S;
	const bool bError = !OPNetMessage().IsEmpty();
	float y = FMath::Max(16.f * S, (H - 994.f * S) * 0.5f);
	Hud->Lantern(X + 24.f * S, y + 40.f * S, 62.f * S, OPUi::Amber, true, 0.30f);
	y += 76.f * S;
	Txt(TEXT("OVERPRINT"), X, y, Cwd, 100.f * S, 100, OPUi::Text, 0, OPUi::EFace::Cond);
	y += 98.f * S;
	const bool bDm = OPS().GameType == 1;
	Txt(bDm ? TEXT("każdy na każdego · deathmatch") : TEXT("5 na 5 · bomba"), X + 2.f * S, y, Cwd, 30.f * S, 22, OPUi::Amber, 0, OPUi::EFace::Bold);
	y += 52.f * S;

	Hud->Panel(X - 28.f * S, y - 18.f * S, Cwd + 56.f * S, (bError ? 750.f : 698.f) * S, OPUi::Col(14, 11, 36, 0.88f), OPUi::BrassDim);

	// what the next match is
	Txt(TEXT("TRYB GRY"), X + 2.f * S, y, Cwd, 24.f * S, 17, OPUi::Muted, 0, OPUi::EFace::Bold);
	y += 30.f * S;
	Segments(TEXT("main.mode"), { TEXT("Bomba 5 na 5"), TEXT("Deathmatch") }, OPS().GameType, X, y, Cwd, 46.f * S, 22, [this](int32 i) { OPS().GameType = i; bDirty = true; });
	y += 56.f * S;
	// difficulty of the bots of the next match
	Txt(TEXT("TRUDNOŚĆ BOTÓW"), X + 2.f * S, y, Cwd, 24.f * S, 17, OPUi::Muted, 0, OPUi::EFace::Bold);
	y += 30.f * S;
	const int32 Lv = OPS().BotLevel;
	Segments(TEXT("main.bot"), { TEXT("Łatwy"), TEXT("Normalny"), TEXT("Trudny") }, Lv, X, y, Cwd, 46.f * S, 22, [this](int32 i) { OPS().BotLevel = i; bDirty = true; });
	y += 54.f * S;
	static const TCHAR* Says[3] = { TEXT("Reagują wolno i często pudłują. Na rozgrzewkę i naukę mapy."),
		TEXT("Przeciętny przeciwnik: reaguje w ćwierć sekundy, używa granatów."),
		TEXT("Szybkie reakcje, częste strzały w głowę i zgrana drużyna.") };
	static const TCHAR* DmSays[3] = { Says[0], TEXT("Przeciętny przeciwnik: reaguje w ćwierć sekundy."), TEXT("Szybkie reakcje i częste strzały w głowę.") };   // no grenades, no team
	Txt((OPS().GameType == 1 ? DmSays : Says)[FMath::Clamp(Lv, 0, 2)], X + 2.f * S, y, Cwd, 26.f * S, 18, OPUi::Text, 0, OPUi::EFace::Regular);
	y += 44.f * S;

	Button(TEXT("main.bots"), TEXT("Graj z botami"), X, y, Cwd, Bh, [this](float) { PC->PlayBots(); }, true); y += Bh + Gp;
	Button(TEXT("main.host"), TEXT("Hostuj grę z botami"), X, y, Cwd, Bh, [this](float) { PC->HostGame(true); }); y += Bh + Gp;
	Button(TEXT("main.range"), TEXT("Ćwiczenie odrzutu"), X, y, Cwd, 50.f * S, [this](float) { PC->PlayRange(); }); y += 50.f * S + Gp;
	// IP field
	const bool bFocus = PC && PC->bIpFocus;
	const float Fw = Cwd * 0.66f;
	OPUi::FState Fs;
	Fs.bFocus = bFocus; Fs.bError = bError && !bFocus; Fs.bHover = Over(X, y, Fw, Bh);
	const OPUi::FStyle L = OPUi::Control(Fs);
	Plate(X, y, Fw, Bh, L);
	Add(X, y, Fw, Bh, TEXT("main.ip"), 0, [this](float) { PC->bIpFocus = true; });
	FString Ip = PC ? PC->IpText : FString();
	if (bFocus && FMath::Fmod(Now(), 1.0) < 0.5) Ip += TEXT("|");
	Txt(Ip.IsEmpty() && !bFocus ? FString(TEXT("Adres IP hosta")) : Ip, X + 18.f * S, y, Fw - 28.f * S, Bh, 22, Ip.IsEmpty() ? OPUi::Muted : OPUi::Text);
	Button(TEXT("main.join"), TEXT("Dołącz"), X + Fw + Gp, y, Cwd - Fw - Gp, Bh, [this](float) { PC->JoinGame(PC->IpText); }); y += Bh + Gp;
	if (bError)
	{
		// why the last join or host failed, right under the field
		Hud->Panel(X, y, Cwd, 40.f * S, OPUi::DangerDim, OPUi::Danger);
		Txt(OPNetMessage(), X + 12.f * S, y, Cwd - 24.f * S, 40.f * S, 18, OPUi::Text, 1);
		y += 40.f * S + Gp;
	}
	y += 22.f * S;
	Rect(X, y - 12.f * S, Cwd, FMath::Max(1.f, S), OPUi::BrassDim);
	const float Sh = 50.f * S;
	const float Half = (Cwd - Gp) * 0.5f;
	const bool bInEditor = FOPMapEditor::Get(PC->GetWorld()) != nullptr;
	Button(TEXT("main.settings"), TEXT("Ustawienia"), X, y, Half, Sh, [this](float) { Page = 1; Tab = 0; SyncPending(); });
	Button(TEXT("main.editor"), TEXT("Edytor mapy"), X + Half + Gp, y, Half, Sh, [this](float) { PC->OpenMapEditor(); }, false, !bInEditor); y += Sh + Gp;
	Button(TEXT("main.resume"), bInEditor ? TEXT("Wróć do edytora") : TEXT("Wróć do gry"), X, y, Half, Sh, [this](float) { PC->SetMenuOpen(false); });
	Button(TEXT("main.quit"), TEXT("Wyjdź z gry"), X + Half + Gp, y, Half, Sh, [this](float) { PC->QuitGame(); });
	y += Sh + 18.f * S;
	Txt(TEXT("Esc / F1 – wróć do gry"), X + 2.f * S, y, Cwd, 26.f * S, 17, OPUi::Muted);
}

void FOPMenu::ResetTab()
{
	FOPSettings& O = OPS();
	switch (Tab)
	{
	case 0:
		O.ResetVideo(); OPSetFpsLimit(0.f, false); OPSetVSync(false); bOwnFps = false; OPApplyAll(PC->GetWorld());
		break;
	case 1: O.ResetGraphics(); GfxChanged(true); break;
	case 2: O.ResetMouse(); O.ResetCrosshair(); break;
	case 3: O.ResetAudio(); break;
	default: O.ResetKeys(); break;
	}
	bDirty = true; Commit();
	SetToast(TEXT("Przywrócono domyślne ustawienia tej karty"));
}

void FOPMenu::DrawSettings()
{
	if (!bPendInit) SyncPending();
	const float Pw = 1500.f * S, Ph = 940.f * S, X0 = (W - Pw) * 0.5f, Y0 = (H - Ph) * 0.5f;
	Hud->Panel(X0, Y0, Pw, Ph, OPUi::Panel, OPUi::Brass);
	Hud->Lantern(X0 + 54.f * S, Y0 + 44.f * S, 42.f * S, OPUi::Amber, true, 0.26f);
	Txt(TEXT("USTAWIENIA"), X0 + 82.f * S, Y0 + 18.f * S, 400.f * S, 54.f * S, 40, OPUi::Text, 0, OPUi::EFace::Cond);
	static const TCHAR* Tabs[5] = { TEXT("Obraz"), TEXT("Grafika"), TEXT("Mysz i celownik"), TEXT("Dźwięk"), TEXT("Sterowanie") };
	float tx = X0 + 40.f * S;
	const float Th = 50.f * S, Ty = Y0 + 86.f * S;
	for (int32 i = 0; i < 5; ++i)
	{
		const float Tw = (i == 2 ? 250.f : 190.f) * S;
		const bool bSel = Tab == i, bHover = Over(tx, Ty, Tw, Th);
		if (bSel) Rect(tx, Ty, Tw, Th, OPUi::AmberDim); else if (bHover) Rect(tx, Ty, Tw, Th, OPUi::Row);
		Txt(Tabs[i], tx, Ty, Tw, Th, 22, bSel ? OPUi::AmberHi : (bHover ? OPUi::Text : OPUi::Muted), 1, OPUi::EFace::Bold);
		if (bSel) Rect(tx, Ty + Th - 3.f * S, Tw, 3.f * S, OPUi::Amber);
		Add(tx, Ty, Tw, Th, FName(*FString::Printf(TEXT("tab.%d"), i)), 0, [this, i](float) { Commit(); Tab = i; bCapture = false; EditCancel(); });
		tx += Tw + 6.f * S;
	}
	Rect(X0 + 40.f * S, Ty + Th, Pw - 80.f * S, FMath::Max(1.f, S), OPUi::BrassDim);
	ColWd = 690.f * S; ColX[0] = X0 + 40.f * S; ColX[1] = X0 + Pw - 40.f * S - ColWd; TopY = Y0 + 160.f * S;
	switch (Tab) { case 0: TabDisplay(); break; case 1: TabGraphics(); break; case 2: TabMouse(); break; case 3: TabAudio(); break; default: TabControls(); break; }

	// footer
	const float Fy = Y0 + Ph - 74.f * S, Fh = 50.f * S;
	Rect(X0 + 40.f * S, Fy - 14.f * S, Pw - 80.f * S, FMath::Max(1.f, S), OPUi::BrassDim);
	Button(TEXT("back"), TEXT("Wróć"), X0 + 40.f * S, Fy, 200.f * S, Fh, [this](float) { Commit(); Page = 0; }, true);
	Button(TEXT("reset"), TEXT("Przywróć domyślne"), X0 + 256.f * S, Fy, 290.f * S, Fh, [this](float) { ResetTab(); });
	if (Now() < ToastUntil) Txt(Toast, X0 + 570.f * S, Fy, Pw - 610.f * S, Fh, 20, OPUi::Amber, 2);
}

static FString ResStr(FIntPoint R) { return FString::Printf(TEXT("%d × %d"), R.X, R.Y); }

void FOPMenu::TabDisplay()
{
	FOPSettings& O = OPS();
	const FOPDisplayState D = OPGetDisplay();
	SetCol(0);
	Section(TEXT("Okno i rozdzielczość"));
	Choice(TEXT("mode"), TEXT("Tryb okna"), { TEXT("Pełny ekran"), TEXT("Bez ramki"), TEXT("Okno") }, PendMode, [this](int32 i) { PendMode = i; });
	TArray<FIntPoint> Res = OPResolutions();
	TArray<FString> RS; int32 RI = 0;
	if (PendMode == 1) RS.Add(FString::Printf(TEXT("Pulpit %s"), *ResStr(D.Res)));
	else
	{
		Res.AddUnique(PendRes); Res.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		for (int32 i = 0; i < Res.Num(); ++i) { RS.Add(ResStr(Res[i])); if (Res[i] == PendRes) RI = i; }
	}
	Choice(TEXT("res"), TEXT("Rozdzielczość"), RS, RI, [this, Res](int32 i) { if (Res.IsValidIndex(i)) PendRes = Res[i]; }, PendMode != 1);
	const bool bDiff = PendMode != D.Mode || (PendMode != 1 && PendRes != D.Res);
	Button(TEXT("apply"), bDiff ? TEXT("Zastosuj tryb i rozdzielczość") : TEXT("Tryb i rozdzielczość: bez zmian"), Cx, Cy, Cw, 46.f * S,
		[this](float) { const FOPDisplayState P = OPGetDisplay(); OPSetDisplayMode(PendMode, PendRes); BeginConfirm(P.Mode, P.Res); }, bDiff, bDiff);
	Cy += 62.f * S;
	Section(TEXT("Limit klatek"));
	static const int32 Lim[7] = { 0, 60, 120, 144, 165, 240, 360 };
	TArray<FString> LS; int32 LI = 7;
	for (int32 i = 0; i < 7; ++i) { LS.Add(Lim[i] == 0 ? FString(TEXT("Bez limitu")) : FString::Printf(TEXT("%d"), Lim[i])); if (!bOwnFps && FMath::RoundToInt(D.FpsLimit) == Lim[i]) LI = i; }
	LS.Add(TEXT("Własny"));
	Choice(TEXT("fps"), TEXT("Limit FPS w grze"), LS, LI, [this, D](int32 i)
	{
		if (i == 7) { bOwnFps = true; if (D.FpsLimit <= 0.f) OPSetFpsLimit(200.f, false); }
		else { bOwnFps = false; OPSetFpsLimit((float)Lim[i], false); }
	});
	if (LI == 7)
		Slider(TEXT("fps.own"), TEXT("Własny limit"), [D]() { return D.FpsLimit; }, [](float V) { OPSetFpsLimit(FMath::RoundToFloat(V), false); }, 30.f, 1000.f, 1.f, 0, TEXT(" FPS"));
	static const int32 MLim[7] = { 30, 60, 90, 120, 144, 240, 0 };
	TArray<FString> MS; int32 MI = 3;
	for (int32 i = 0; i < 7; ++i) { MS.Add(MLim[i] == 0 ? FString(TEXT("Bez limitu")) : FString::Printf(TEXT("%d"), MLim[i])); if (O.MenuFps == MLim[i]) MI = i; }
	Choice(TEXT("menufps"), TEXT("Limit w menu i w tle"), MS, MI, [this](int32 i) { OPS().MenuFps = MLim[i]; OPApplyFpsLimit(); });
	Toggle(TEXT("vsync"), TEXT("V-Sync (synchronizacja)"), D.bVSync, [](bool b) { OPSetVSync(b); });

	SetCol(1);
	Section(TEXT("Obraz"));
	Slider(TEXT("fov"), TEXT("Pole widzenia (FOV)"), []() { return OPS().Fov; }, [](float V) { OPS().Fov = V; }, 80.f, 110.f, 1.f, 0, TEXT("°"));
	Slider(TEXT("gamma"), TEXT("Jasność (gamma)"), []() { return OPS().Gamma; }, [this](float V) { OPS().Gamma = V; OPApplyGraphics(PC->GetWorld()); }, 1.6f, 2.8f, 0.05f, 2);
	Note(TEXT("FOV jest liczone dla ekranu 16:9; na szerszych ekranach widać więcej po bokach."));
	Cy += 8.f * S;
	Section(TEXT("Inne"));
	Slider(TEXT("uiscale"), TEXT("Skala interfejsu"), []() { return OPS().UiScale * 100.f; }, [](float V) { OPS().UiScale = V / 100.f; }, 80.f, 120.f, 5.f, 0, TEXT(" %"));
	if (OPMapEdit::HasSave()) Toggle(TEXT("mapedits"), TEXT("Moja wersja mapy (z edytora)"), O.bMapEdits, [this](bool b) { OPS().bMapEdits = b; SetToast(TEXT("Zadziała od następnego meczu")); });
	Toggle(TEXT("stats"), TEXT("Licznik FPS i pingu"), O.bShowStats, [](bool b) { OPS().bShowStats = b; });
	Toggle(TEXT("lowlat"), TEXT("Niskie opóźnienie (Reflex)"), O.bLowLatency, [this](bool b) { OPS().bLowLatency = b; OPApplyLowLatency(PC->GetWorld()); });
	Note(TEXT("Na kartach NVIDIA włącza Reflex, na innych skraca kolejkę klatek."));
}

void FOPMenu::TabGraphics()
{
	FOPSettings& O = OPS();
	SetCol(0);
	Section(TEXT("Jakość obrazu"));
	Choice(TEXT("preset"), TEXT("Ustawienie"), { TEXT("Niskie"), TEXT("Średnie"), TEXT("Wysokie"), TEXT("Ultra"), TEXT("Własne") }, (int32)O.Preset,
		[this](int32 i) { if (i < 4) OPS().ApplyPreset((EOPGfxPreset)i); else OPS().Preset = EOPGfxPreset::Custom; GfxChanged(true); });
	Slider(TEXT("scale"), TEXT("Skala renderowania"), []() { return (float)OPS().RenderScale; }, [this](float V) { OPS().RenderScale = FMath::RoundToInt(V); GfxChanged(); }, 50.f, 150.f, 5.f, 0, TEXT(" %"));
	Choice(TEXT("aa"), TEXT("Antyaliasing"), { TEXT("Wył."), TEXT("FXAA"), TEXT("MSAA 2x"), TEXT("MSAA 4x") }, O.AA, [this](int32 i) { OPS().AA = i; GfxChanged(); });
	Choice(TEXT("shadows"), TEXT("Cienie"), { TEXT("Wył."), TEXT("Niskie"), TEXT("Średnie"), TEXT("Wysokie") }, O.Shadows, [this](int32 i) { OPS().Shadows = i; GfxChanged(); });
	Choice(TEXT("decor"), TEXT("Szczegóły otoczenia"), { TEXT("Niskie"), TEXT("Średnie"), TEXT("Wysokie") }, O.Decor, [this](int32 i) { OPS().Decor = i; GfxChanged(); });
	Choice(TEXT("effects"), TEXT("Efekty (dym, iskry)"), { TEXT("Niskie"), TEXT("Średnie"), TEXT("Wysokie") }, O.Effects, [this](int32 i) { OPS().Effects = i; GfxChanged(); });
	Choice(TEXT("postfx"), TEXT("Efekty obrazu"), { TEXT("Niskie"), TEXT("Średnie"), TEXT("Wysokie") }, O.PostFx, [this](int32 i) { OPS().PostFx = i; GfxChanged(); });
	Toggle(TEXT("camshake"), TEXT("Wstrząsy kamery"), O.bCamShake, [](bool b) { OPS().bCamShake = b; });
	Cy += 14.f * S;
	Button(TEXT("gfxauto"), TEXT("Dobierz automatycznie"), Cx, Cy, Cw, 46.f * S, [this](float) { AOPPlayerController* P = PC; P->SetMenuOpen(false); OPGfxAuto::Request(P); });
	Cy += 56.f * S;
	Note(O.GfxAuto == 2 ? TEXT("Ustawienie zostało dobrane automatycznie do tego komputera.") : TEXT("Mierzy ten komputer i wybiera Niskie, Średnie albo Wysokie; ekran ładowania zasłoni grę na kilka sekund."));

	SetCol(1);
	Section(TEXT("Co zmienia każda opcja"));
	Note(TEXT("Skala renderowania – rozdzielczość obrazu 3D (interfejs zostaje ostry)."));
	Note(TEXT("Antyaliasing – wygładzanie krawędzi (MSAA albo FXAA)."));
	Note(TEXT("Cienie – rozdzielczość, zasięg i kaskady cienia słońca."));
	Note(TEXT("Szczegóły otoczenia – drobne dodatki na fasadach i ulicach oraz panorama za murami. Osłony i orientacja zostają zawsze."));
	Note(TEXT("Efekty – ilość dymu, iskier i odłamków. Granat dymny zasłania zawsze tak samo."));
	Note(TEXT("Efekty obrazu – niskie: czysty obraz; średnie: bloom, krzywa filmowa, ciepłe światła i chłodne cienie; wysokie: dodatkowo cienie chmur i promienie słońca."));
	Cy += 14.f * S;
	Section(TEXT("Uczciwa gra"));
	Note(TEXT("Żadne z tych ustawień nie usuwa dymu, ścian ani graczy."));
	Note(TEXT("Cienie wyłączone = brak cieni także postaci (dla każdego tak samo)."));
}

void FOPMenu::TabMouse()
{
	FOPSettings& O = OPS();
	SetCol(0);
	Section(TEXT("Mysz"));
	Slider(TEXT("sens"), TEXT("Czułość"), []() { return OPS().Sens; }, [](float V) { OPS().Sens = V; }, 0.05f, 5.f, 0.01f, 2);
	Slider(TEXT("scope"), TEXT("Mnożnik czułości lunety"), []() { return OPS().ScopeMul; }, [](float V) { OPS().ScopeMul = V; }, 0.1f, 2.f, 0.01f, 2);
	Toggle(TEXT("invy"), TEXT("Odwróć oś Y"), O.bInvertY, [](bool b) { OPS().bInvertY = b; });
	Cy += 4.f * S;
	Section(TEXT("Celownik"));
	Swatches();
	Slider(TEXT("xh.len"), TEXT("Długość"), []() { return OPS().XhLen; }, [](float V) { OPS().XhLen = V; }, 0.f, 40.f, 1.f, 0);
	Slider(TEXT("xh.gap"), TEXT("Przerwa"), []() { return OPS().XhGap; }, [](float V) { OPS().XhGap = V; }, 0.f, 30.f, 1.f, 0);
	Slider(TEXT("xh.thick"), TEXT("Grubość"), []() { return OPS().XhThick; }, [](float V) { OPS().XhThick = V; }, 1.f, 8.f, 0.5f, 1);
	Slider(TEXT("xh.opac"), TEXT("Krycie"), []() { return OPS().XhOpacity * 100.f; }, [](float V) { OPS().XhOpacity = V / 100.f; }, 10.f, 100.f, 5.f, 0, TEXT(" %"));
	Toggle(TEXT("xh.dot"), TEXT("Kropka w środku"), O.bXhDot, [](bool b) { OPS().bXhDot = b; });
	Toggle(TEXT("xh.out"), TEXT("Obrys"), O.bXhOutline, [](bool b) { OPS().bXhOutline = b; });
	Toggle(TEXT("xh.dyn"), TEXT("Rośnie przy ruchu i strzale"), O.bXhDynamic, [](bool b) { OPS().bXhDynamic = b; });

	SetCol(1);
	Section(TEXT("Podgląd celownika"));
	// the two hardest backgrounds of the night town: a bright lamp and a dark street
	const float Ph = 280.f * S;
	for (int32 k = 0; k < 2; ++k)
	{
		const float y = Cy + k * (Ph + 16.f * S);
		const bool bLight = k == 0;
		Rect(Cx, y, Cw, Ph, bLight ? Col(255, 196, 104) : Col(36, 28, 76));
		for (int32 j = 0; j < 12; ++j) Rect(Cx + j * Cw / 12.f, y, Cw / 24.f, Ph, bLight ? Col(255, 224, 156) : Col(52, 42, 100));
		Rect(Cx, y + Ph * 0.62f, Cw, Ph * 0.38f, bLight ? Col(236, 164, 90) : Col(16, 12, 40));
		Frame(Cx, y, Cw, Ph, OPUi::BrassDim, S);
		const float cy = y + Ph * 0.5f;
		OPDrawCrosshair(Hud, Cx + Cw * 0.27f, cy, 0.f, S);
		OPDrawCrosshair(Hud, Cx + Cw * 0.73f, cy, 18.f * S, S);
		const FLinearColor Lc = bLight ? Col(60, 34, 14) : OPUi::Muted;
		Txt(TEXT("w miejscu"), Cx + Cw * 0.27f - 80.f * S, y + Ph - 38.f * S, 160.f * S, 30.f * S, 17, Lc, 1);
		Txt(TEXT("w ruchu"), Cx + Cw * 0.73f - 80.f * S, y + Ph - 38.f * S, 160.f * S, 30.f * S, 17, Lc, 1);
	}
}

void FOPMenu::TabAudio()
{
	SetCol(0);
	Section(TEXT("Głośność"));
	auto Vol = [this](const TCHAR* Id, const TCHAR* Label, float FOPSettings::* P)
	{
		Slider(Id, Label, [P]() { return OPS().*P * 100.f; }, [P](float V) { OPS().*P = V / 100.f; }, 0.f, 100.f, 1.f, 0, TEXT(" %"));
	};
	Vol(TEXT("vol.master"), TEXT("Główna"), &FOPSettings::VolMaster);
	Vol(TEXT("vol.fx"), TEXT("Strzały i efekty"), &FOPSettings::VolEffects);
	Vol(TEXT("vol.steps"), TEXT("Kroki"), &FOPSettings::VolSteps);
	Vol(TEXT("vol.ui"), TEXT("Trafienia i interfejs"), &FOPSettings::VolUI);
	SetCol(1);
	Section(TEXT("Uwagi"));
	Note(TEXT("Głośność główna mnoży pozostałe suwaki."));
	Note(TEXT("„Trafienia i interfejs” to dźwięki trafień, zabójstw, zakupów i rundy."));
}

void FOPMenu::TabControls()
{
	SetCol(0);
	Section(TEXT("Klawisz 1  ·  Klawisz 2"));
	KeyRows(0, 9);
	SetCol(1);
	Section(TEXT("Klawisz 1  ·  Klawisz 2"));
	KeyRows(9, (int32)EOPAction::Count);
	Cy += 8.f * S;
	Note(TEXT("Kliknij pole i naciśnij klawisz lub przycisk myszy. Prawy przycisk myszy na polu usuwa klawisz."));
	Note(TEXT("Na stałe: Esc / F1 – menu, kółko myszy – zmiana broni, cyfry w sklepie – wybór."));
}

// ---------------------------------------------------------------------------------------------------- draw

void FOPMenu::Draw(AOPHUD* InHud)
{
	Hud = InHud; PC = Hud->PC; W = Hud->W; H = Hud->H;
	if (!PC) return;
	const float OldS = Hud->S;
	S = FMath::Min(H / 1080.f, W / 1700.f);
	Hud->S = S;
	float Mx = -1, My = -1;
	Mouse = FVector2D(-1, -1);
	if (PC->GetMousePosition(Mx, My)) Mouse = FVector2D(Mx, My);
#if !UE_BUILD_SHIPPING
	if (FakeMouse.X >= 0) Mouse = FakeMouse;
#endif
	if (bLmb && DragName != NAME_None) DragTo(Mouse);
	if (bConfirm && Now() >= ConfirmEnd) EndConfirm(false);
	Hits.Reset();
	bBlock = bConfirm;
	if (Page == 0) DrawMain();
	else { Rect(0, 0, W, H, OPUi::Dim); DrawSettings(); }
	if (bConfirm) { Hits.Reset(); DrawConfirm(); }
	bBlock = false;
	Hud->S = OldS;
}
