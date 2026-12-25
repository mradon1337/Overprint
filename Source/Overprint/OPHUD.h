#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Fonts/SlateFontInfo.h"
#include "OPMenu.h"
#include "OPUi.h"
#include "OPUiDraw.h"
#include "OPHUD.generated.h"
class AOPBomb; class AOPPlayerState; class AOPPlayerController;
struct FOPLoadInfo;

/** Canvas HUD, no assets. */
UCLASS()
class OVERPRINT_API AOPHUD : public AHUD
{
	GENERATED_BODY()
public:
	void AddHurtMark(float WorldYaw);
	virtual void DrawHUD() override;
	/** Esc menu (main page + settings), see OPMenu.h. */
	FOPMenu Menu;

protected:
	friend class FOPMenu;
	friend class FOPMapEditor;
	UPROPERTY() TObjectPtr<class UFont> UiFont;
	TMap<int32, FSlateFontInfo> Fonts;
	TMap<TPair<int32, FString>, FVector2D> Widths;
	bool bOnPlate = false;
	OPDraw::FTris TopLanterns; FIntVector4 TopLanternsKey = FIntVector4(-1, -1, -1, -1);
	float S = 1.f, W = 0, H = 0;
	float Fps = 0.f;
	TWeakObjectPtr<AOPBomb> BombCache; double NextBombSearch = 0;
	AOPPlayerController* PC = nullptr;
	// damage feedback: the last seen health of the own pawn
	TWeakObjectPtr<class AOPCharacter> HurtPawn; int32 LastHp = 100; double HurtAt = -10; float HurtAmount = 0.f;

	const FSlateFontInfo& Font(int32 Size, OPUi::EFace Face = OPUi::EFace::Medium);
	FVector2D Measure(const FString& T, int32 Size, OPUi::EFace Face = OPUi::EFace::Medium);
	void Text(const FString& T, float X, float Y, int32 Size, const FLinearColor& C, int32 Align = 0, OPUi::EFace Face = OPUi::EFace::Medium);
	void DrawCrosshair(class AOPCharacter* Ch);
	void DrawStatus(class AOPCharacter* Ch, class AOPPlayerState* PS);
	void DrawMoney(class AOPPlayerState* PS, float Bottom);
	void DrawTop(class AOPPlayerState* PS);
	// deathmatch, OPHUDDm.cpp
	void DmTop(class AOPGameState* GS, class AOPPlayerState* PS);
	void DmScoreboard(class AOPGameState* GS, class AOPPlayerState* PS);
	void DmStatus(class AOPGameState* GS, class AOPPlayerState* PS, class AOPCharacter* Own);
	bool DmDead(class AOPPlayerState* PS);
	void DmShots();
	void DrawKillFeed(class AOPPlayerState* PS);
	void DrawHints(class AOPCharacter* Me, class AOPPlayerState* PS);
	void DrawNames(class AOPPlayerState* PS);
	void DrawBuy(class AOPPlayerState* PS, class AOPCharacter* Own);   // OPHUDBuy.cpp
	void DrawRange(class AOPRange* R, class AOPCharacter* Own);        // OPRange.cpp
	UPROPERTY() TArray<TObjectPtr<class UTexture2D>> BuyIcons;
	void LoadBuyIcons();
	void BuyIcon(int32 Icon, float X, float Y, float Wd, const FLinearColor& C);
	virtual void BeginPlay() override;
	void DrawScoreboard(class AOPPlayerState* PS);
	void DrawNet(class AOPPlayerState* PS);
	void DrawArea(const class AOPCharacter* At);
	void DrawSpectator(class AOPCharacter* View, class AOPCharacter* Own, class AOPPlayerState* PS);
	void DrawHurt(class AOPCharacter* Own);
	void DrawHurtMarks(class AOPCharacter* Own);
	void DrawHitMarker(class AOPCharacter* Ch);
	// where the last shots came from: world yaw, time (real seconds), strength of merged hits
	struct FHurtMark { float Yaw; double At; float Power; };
	TArray<FHurtMark, TInlineAllocator<6>> HurtMarks;
	void DrawLoading(const FOPLoadInfo& I);
	// building blocks of the shared look (OPUi.h)
	void Rect(float X, float Y, float Bw, float Bh, const FLinearColor& C);
	/** Panel with cut corners and a brass hairline; LineC with alpha 0 gives no line. */
	void Panel(float X, float Y, float Bw, float Bh, const FLinearColor& Fill, const FLinearColor& LineC = OPUi::BrassDim);
	void Lantern(float X, float Y, float Height, const FLinearColor& C, bool bLit, float GlowAlpha = 0.22f);
	void BombIcon(float X, float Y, float Size, const FLinearColor& C);
	/** Text centred vertically in a box; shrinks to fit the width (Bw > 0). Size in 1080p units. */
	void TextBox(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align = 0, OPUi::EFace Face = OPUi::EFace::Medium);
	float TextW(const FString& T, int32 Size, OPUi::EFace Face = OPUi::EFace::Medium);
	/** Key cap; returns its width. */
	float KeyCap(const FString& K, float X, float Y, float Hh, int32 Size, const FLinearColor& C);
	float KeyCapW(const FString& K, float Hh, int32 Size);
	float HudTime = 0.f;
	/** Forced hint of the screenshot script (empty = the real one). */
	FString DemoHint;

#if !UE_BUILD_SHIPPING
	/** -OPUiShots / -OPUiBg=<png;png>: test pictures of every interface state, see OPHUDDemo.cpp. */
	bool DemoActive();
	void DemoBackground();
	/** Sets the fake state of the current picture (undone after the frame). */
	void DemoApply(class AOPCharacter*& Own, class AOPCharacter*& View, class AOPPlayerState* PS, bool& bAlive);
	void DemoRestore(class AOPCharacter* Own);
	void DemoStep();
	void DemoLevels();
	void DemoWheel();
	void DemoHits();
	void DemoXhSheet();
	TArray<TFunction<void()>> DemoUndo;
	int32 DemoShot = 0, DemoFrame = 0;
	TArray<class UTexture2D*> DemoBg;   // rooted: a UPROPERTY cannot be dev-only
	bool bDemoLoading = false;
#endif
};
