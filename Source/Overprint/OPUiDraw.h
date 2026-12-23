#pragma once
#include "CoreMinimal.h"
#include "CanvasItem.h"

class UCanvas;

/**
 * Small vector shapes on the canvas (no textures, no assets). Shapes are appended to a triangle list and drawn with one call,
 * so a whole panel or the whole night backdrop costs one batched canvas item. Edges get a soft 1 px fringe (the canvas has no MSAA).
 */
namespace OPDraw
{
	using FTris = TArray<FCanvasUVTri>;

	void Tri(FTris& T, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc);
	/** Rectangle with its own colour per corner: top left, top right, bottom right, bottom left. */
	void Quad(FTris& T, float X, float Y, float W, float H, const FLinearColor& Tl, const FLinearColor& Tr, const FLinearColor& Br, const FLinearColor& Bl);
	void VGrad(FTris& T, float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bottom);
	/** Convex polygon (points in order, any winding) with an anti-aliasing fringe. */
	void Poly(FTris& T, const FVector2D* P, int32 N, const FLinearColor& C, float Fringe = 1.f);
	void Ellipse(FTris& T, const FVector2D& Center, float Rx, float Ry, const FLinearColor& C, int32 Seg = 24);
	/** Soft light: colour in the middle, transparent at the rim. */
	void Glow(FTris& T, const FVector2D& Center, float Rx, float Ry, const FLinearColor& C, int32 Seg = 28);
	void Line(FTris& T, const FVector2D& A, const FVector2D& B, float Th, const FLinearColor& C);
	/** Panel: fill, brass hairline on top, two opposite corners cut off. */
	void Panel(FTris& T, float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Top, float Cut, float LineTh);
	/** Paper lantern of height H centred at Center. Lit = filled with Body colour, unlit = faint outline. */
	void Lantern(FTris& T, const FVector2D& Center, float H, const FLinearColor& Body, bool bLit, float GlowAlpha = 0.28f);
	void Draw(UCanvas* Canvas, const FTris& T);

	/** The night town behind the menu and the loading screen. The still part is built once per screen size. */
	void Backdrop(UCanvas* Canvas, float W, float H, float Time);
}
