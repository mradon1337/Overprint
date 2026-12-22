#pragma once
#include "CoreMinimal.h"

/** Shared look of the menu, the HUD and the loading screen (colours as seen on screen, sRGB). */
namespace OPUi
{
	inline FLinearColor Col(int32 R, int32 G, int32 B, float A = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor((uint8)R, (uint8)G, (uint8)B, 255)); C.A = A; return C;
	}
	inline const FLinearColor Panel = Col(13, 16, 22, 0.94f), Row = Col(255, 255, 255, 0.045f), Hover = Col(255, 255, 255, 0.11f), Btn = Col(255, 255, 255, 0.08f),
		Accent = Col(46, 226, 196), AccentHi = Col(110, 244, 222), AccentLo = Col(30, 170, 148), Text = Col(236, 240, 246), Muted = Col(139, 150, 165),
		Track = Col(255, 255, 255, 0.14f), Dark = Col(8, 14, 16), Line = Col(255, 255, 255, 0.09f), Warn = Col(255, 190, 70), AccentDim = Col(46, 226, 196, 0.22f),
		Danger = Col(255, 90, 96), Ally = Col(88, 170, 255), Enemy = Col(255, 84, 112);
	/** Panels on the game picture: darker than the menu so they read on a bright sky as well. */
	inline const FLinearColor HudPanel = Col(10, 13, 19, 0.80f), HudChip = Col(10, 13, 19, 0.70f);
}
