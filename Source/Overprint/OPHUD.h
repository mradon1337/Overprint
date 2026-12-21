#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Fonts/SlateFontInfo.h"
#include "OPHUD.generated.h"
class AOPBomb; class AOPPlayerState; class AOPPlayerController;

/** Canvas HUD, no assets. */
UCLASS()
class OVERPRINT_API AOPHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	/** Called by the controller on left click in the menu. Returns true when consumed. */
	bool HandleMenuClick(const FVector2D& Pos);

protected:
	UPROPERTY() TObjectPtr<class UFont> UiFont;
	struct FBtn { float X, Y, W, H; int32 Id; };
	TArray<FBtn> Btns;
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
	void DrawKillFeed();
	void DrawHints(class AOPCharacter* Me, class AOPPlayerState* PS);
	void DrawNames(class AOPPlayerState* PS);
	void DrawBuy(class AOPPlayerState* PS);
	void DrawScoreboard(class AOPPlayerState* PS);
	void DrawNet(class AOPPlayerState* PS);
	void DrawMenu();
	void Button(const FString& Label, float X, float Y, float Bw, float Bh, int32 Id);
};
