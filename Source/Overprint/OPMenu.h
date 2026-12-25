#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "OPSettings.h"
#include "OPUi.h"

class AOPHUD; class AOPPlayerController;

/** Crosshair drawing shared by the HUD and the menu preview. SpreadPx is the gap that the weapon spread asks for (dynamic crosshair). */
void OPDrawCrosshair(AOPHUD* Hud, float Cx, float Cy, float SpreadPx, float Scale);

/** Esc menu: main page and settings (tabs). Immediate mode on the HUD canvas; no Tick, it only does work while the HUD draws it. */
class FOPMenu
{
public:
	void Draw(AOPHUD* InHud);
	bool MouseDown(const FVector2D& Pos);     // left button; true when consumed
	void MouseUp();
	bool MouseRight(const FVector2D& Pos);    // right button: clears a key binding
	/** Other mouse buttons (also bindable). */
	bool OtherMouse(const FKey& K);
	bool Key(const FKey& K, EInputEvent E, bool bShift);   // typed text / key capture; true when consumed
	bool Escape();                            // true when Esc was used inside the menu (cancel / back)
	void OnOpen();
	void OnClose();
	bool IsSettings() const { return Page == 1; }

#if !UE_BUILD_SHIPPING
	bool TestRunning();
	bool TestClick(FName Name) { FHit* H1 = Find(Name); if (!H1) return false; const FVector2D P(H1->X + H1->W * 0.5f, H1->Y + H1->H * 0.5f); MouseDown(P); MouseUp(); return true; }
	void TestTick(AOPHUD* InHud);
#endif

private:
	struct FHit
	{
		float X = 0, Y = 0, W = 0, H = 0; FName Name; int32 Kind = 0;   // 0 click, 1 slider (Fn gets 0..1), 2 edit box (Fn gets the value)
		TFunction<void(float)> Fn; TFunction<void()> OnRight;
		float Min = 0, Max = 1; int32 Dec = 2; float Val = 0;
	};
	TArray<FHit> Hits;
	AOPHUD* Hud = nullptr; AOPPlayerController* PC = nullptr;
	float S = 1.f, W = 0, H = 0;
	FVector2D Mouse = FVector2D(-1, -1);
	bool bLmb = false; FName PressName, DragName;
	int32 Page = 0, Tab = 0;
	bool bDirty = false;

	// layout cursor
	float Cx = 0, Cy = 0, Cw = 0;
	float ColX[2] = { 0, 0 }, ColWd = 0, TopY = 0; bool bBlock = false;
	void SetCol(int32 C) { Cx = ColX[C]; Cw = ColWd; Cy = TopY; }
	void FinishCapture(const FKey& K);

	// display tab: values not applied yet
	int32 PendMode = 1; FIntPoint PendRes = FIntPoint(1920, 1080); bool bOwnFps = false;
	bool bConfirm = false; double ConfirmEnd = 0; int32 OldMode = 1; FIntPoint OldRes = FIntPoint(1920, 1080);
	bool bPendInit = false;

	// key capture / typed edit
	bool bCapture = false; int32 CapAction = 0, CapSlot = 0;
	FName EditName; FString EditText; TFunction<void(float)> EditSet; float EditMin = 0, EditMax = 1; int32 EditDec = 2;
	FString Toast; double ToastUntil = 0;

	float Now() const;
	bool Over(float x, float y, float w, float h) const { return !bBlock && Mouse.X >= x && Mouse.X <= x + w && Mouse.Y >= y && Mouse.Y <= y + h; }
	void Rect(float x, float y, float w, float h, const FLinearColor& C);
	void Frame(float x, float y, float w, float h, const FLinearColor& C, float Th);
	void Txt(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align = 0, OPUi::EFace Face = OPUi::EFace::Medium);
	void Plate(float x, float y, float w, float h, const OPUi::FStyle& St);
	/** A row of options of which one is selected. */
	void Segments(FName Name, const TArray<FString>& Opts, int32 Cur, float x, float y, float w, float h, int32 Size, TFunction<void(int32)> Set, bool bEnabled = true);
	FHit& Add(float x, float y, float w, float h, FName Name, int32 Kind, TFunction<void(float)> Fn);
	FHit* Find(FName Name);
	void DragTo(const FVector2D& Pos);
	void SetToast(const FString& T);
	void Changed();
	void GfxChanged(bool bPreset = false);
	void Commit();
	void EditCommit();
	void EditCancel();

	// widgets: all use the cursor (Cx, Cy, Cw)
	struct FRowRect { float X, Y, W, H; };
	FRowRect Row(const FString& Label, float LabelShare = 0.40f);
	void Section(const FString& Title);
	void Note(const FString& Text);
	void Button(FName Name, const FString& Label, float x, float y, float w, float h, TFunction<void(float)> Fn, bool bPrimary = false, bool bEnabled = true);
	void Toggle(FName Name, const FString& Label, bool bOn, TFunction<void(bool)> Set);
	void Choice(FName Name, const FString& Label, const TArray<FString>& Opts, int32 Cur, TFunction<void(int32)> Set, bool bEnabled = true);
	void Slider(FName Name, const FString& Label, TFunction<float()> Get, TFunction<void(float)> Set, float Min, float Max, float Step, int32 Dec, const FString& Suffix = FString());
	void Swatches();
	void KeyRows(int32 From, int32 To);

	void DrawMain();
	void DrawSettings();
	void TabDisplay();
	void TabGraphics();
	void TabMouse();
	void TabAudio();
	void TabControls();
	void DrawConfirm();
	void BeginConfirm(int32 PrevMode, FIntPoint PrevRes);
	void EndConfirm(bool bKeep);
	void ResetTab();
	void SyncPending();

#if !UE_BUILD_SHIPPING
	bool bTest = false, bTestInit = false;
	struct FStep { int32 Wait; TFunction<void()> Fn; };
	TArray<FStep> Steps; int32 StepIdx = 0, Countdown = 0;
	FVector2D FakeMouse = FVector2D(-1, -1);
	void Check(const TCHAR* Name, bool bOk, const FString& Info = FString());
	void ClickHit(const TCHAR* Name, float Frac = 0.5f);
	void Shot(const FString& Name);
	FString ResTag; bool TestBool = false;
#endif
};
