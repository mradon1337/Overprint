#pragma once
#include "CoreMinimal.h"

/**
 * One design system for the menu, the HUD and the loading screen: "Noc lampionow" (lantern night).
 * Dark indigo panels, amber numbers and accents, thin brass lines, a paper lantern as the only motif.
 * Colour meaning (do not reuse for anything else): Enemy = magenta, Ally = cyan, Danger = red-orange (planted bomb, low health),
 * Amber = neutral / important. All values are given as seen on screen (sRGB) except the two team colours (linear, as the characters use them).
 * Sizes are in 1080p units; the HUD multiplies them by its scale.
 */
namespace OPUi
{
	inline FLinearColor Col(int32 R, int32 G, int32 B, float A = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor((uint8)R, (uint8)G, (uint8)B, 255)); C.A = A; return C;
	}
	inline FLinearColor A(const FLinearColor& C, float Alpha) { FLinearColor R = C; R.A *= Alpha; return R; }

	// ---- surfaces
	inline const FLinearColor Ink = Col(20, 17, 48), InkDeep = Col(11, 9, 30),
		Panel = Col(20, 17, 48, 0.97f),        // menu, sheets
		Sheet = Col(20, 17, 48, 0.975f),        // shop, scoreboard over the game
		HudPanel = Col(17, 14, 42, 0.86f),     // over the game picture; opaque enough for a bright lamp behind
		HudChip = Col(17, 14, 42, 0.78f),
		Row = Col(214, 200, 255, 0.055f), RowAlt = Col(214, 200, 255, 0.10f),
		Track = Col(214, 200, 255, 0.16f), Dim = Col(6, 4, 18, 0.66f);
	// ---- brass lines
	inline const FLinearColor Brass = Col(196, 154, 92, 0.85f), BrassDim = Col(196, 154, 92, 0.34f), BrassHi = Col(236, 196, 126);
	// ---- amber: neutral / important
	inline const FLinearColor Amber = Col(255, 178, 70), AmberHi = Col(255, 207, 130), AmberLo = Col(214, 140, 40),
		AmberDim = Col(255, 178, 70, 0.17f), OnAmber = Col(32, 18, 10);
	// ---- text
	inline const FLinearColor Text = Col(247, 240, 232), Muted = Col(178, 168, 204), Faint = Col(122, 113, 152);
	// ---- states of the game
	inline const FLinearColor Danger = Col(255, 80, 36), DangerDim = Col(255, 80, 36, 0.22f);
	inline const FLinearColor Ally(0.05f, 0.85f, 1.0f), Enemy(1.0f, 0.04f, 0.55f);

	// ---- type scale (1080p units)
	constexpr int32 TCaption = 15, TLabel = 18, TBody = 21, TTitle = 28, TDisplay = 40, THuge = 62;
	// ---- spacing
	constexpr float Sp1 = 4.f, Sp2 = 8.f, Sp3 = 12.f, Sp4 = 16.f, Sp5 = 24.f, Sp6 = 32.f;
	constexpr float Cut = 10.f;               // chamfer of panel corners
	constexpr float Margin = 24.f;            // HUD to screen edge

	enum class EFace : uint8 { Regular, Medium, Bold, Cond };

	/** Look of a clickable control. */
	struct FStyle { FLinearColor Fill, Line, Text; };
	struct FState { bool bHover = false, bPress = false, bSelected = false, bFocus = false, bError = false, bEnabled = true, bPrimary = false; };
	inline FStyle Control(const FState& S)
	{
		if (!S.bEnabled) return { Col(214, 200, 255, S.bSelected ? 0.14f : 0.03f), Col(196, 154, 92, 0.16f), Faint };
		if (S.bSelected || S.bPrimary) return { S.bPress ? AmberLo : (S.bHover ? AmberHi : Amber), S.bHover ? AmberHi : Amber, OnAmber };
		if (S.bError) return { DangerDim, Danger, Text };
		if (S.bFocus) return { AmberDim, Amber, Text };
		if (S.bPress) return { Col(255, 178, 70, 0.28f), Amber, AmberHi };
		if (S.bHover) return { Col(255, 178, 70, 0.14f), BrassHi, AmberHi };
		return { Col(214, 200, 255, 0.075f), BrassDim, Text };
	}
}
