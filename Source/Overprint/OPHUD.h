#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Fonts/SlateFontInfo.h"
#include "OPMenu.h"
#include "OPHUD.generated.h"
class AOPBomb; class AOPPlayerState; class AOPPlayerController;

/** Canvas HUD, no assets. */
UCLASS()
class OVERPRINT_API AOPHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	/** Esc menu (main page + settings), see OPMenu.h. */
	FOPMenu Menu;

protected:
	friend class FOPMenu;
	UPROPERTY() TObjectPtr<class UFont> UiFont;
	TMap<int32, FSlateFontInfo> Fonts;
	float S = 1.f, W = 0, H = 0;
	float Fps = 0.f;
	TWeakObjectPtr<AOPBomb> BombCache; double NextBombSearch = 0;
	AOPPlayerController* PC = nullptr;

	const FSlateFontInfo& Font(int32 Size);
	FVector2D Measure(const FString& T, int32 Size);
	void Text(const FString& T, float X, float Y, int32 Size, const FLinearColor& C, int32 Align = 0);
	void Box(float X, float Y, float Bw, float Bh, const FLinearColor& C) { DrawRect(C, X, Y, Bw, Bh); }
	void DrawCrosshair(class AOPCharacter* Ch);
	void DrawStatus(class AOPCharacter* Ch, class AOPPlayerState* PS);
	void DrawTop(class AOPPlayerState* PS);
	void DrawKillFeed(class AOPPlayerState* PS);
	void DrawHints(class AOPCharacter* Me, class AOPPlayerState* PS);
	void DrawNames(class AOPPlayerState* PS);
	void DrawBuy(class AOPPlayerState* PS);
	void DrawScoreboard(class AOPPlayerState* PS);
	void DrawNet(class AOPPlayerState* PS);
	void DrawSpectator(class AOPCharacter* View, class AOPCharacter* Own, class AOPPlayerState* PS);
	void DrawLoading();
	// building blocks of the shared look (OPUi.h)
	void Rect(float X, float Y, float Bw, float Bh, const FLinearColor& C);
	void PanelBox(float X, float Y, float Bw, float Bh, const FLinearColor& Bg, const FLinearColor* Top = nullptr);
	void TextBox(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align = 0);
	float TextW(const FString& T, int32 Size);
	void KeyCap(const FString& K, float X, float Y, float Hh, int32 Size, const FLinearColor& C, float* OutW = nullptr);
	float HudTime = 0.f;
};
