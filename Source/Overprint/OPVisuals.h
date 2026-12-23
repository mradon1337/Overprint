#pragma once
#include "CoreMinimal.h"
class UStaticMesh; class UMaterialInstanceDynamic; struct FPostProcessSettings;

/** Shared constants of the night look (LINEAR values, agreed between the branches). Magenta is for enemies only, cyan for allies only. */
namespace OPNight
{
	inline const FLinearColor EnemyLin(1.0f, 0.04f, 0.55f), AllyLin(0.05f, 0.85f, 1.0f), AmberLin(1.0f, 0.68f, 0.26f), SkyLin(0.06f, 0.08f, 0.21f);
}
/** Flat colour palette, written as seen on screen (sRGB; OPFlat / OPLinear convert). Enemy / Ally / Amber / NightSky convert to the OPNight values. */
namespace OPColor
{
	inline const FLinearColor Enemy(1.f, 0.2316f, 0.7620f), Ally(0.2563f, 0.9288f, 1.f), Amber(1.f, 0.8393f, 0.5423f), NightSky(0.2786f, 0.3171f, 0.4920f, 0.f),
		Floor(0.42f, 0.44f, 0.56f), Wall(0.56f, 0.54f, 0.70f), Breakable(0.80f, 0.56f, 0.24f), Crate(0.30f, 0.44f, 0.42f), Smoke(0.46f, 0.49f, 0.60f),
		Bomb(0.1f, 0.1f, 0.1f), Weapon(0.2f, 0.21f, 0.26f, 0.5f);
}
OVERPRINT_API UStaticMesh* OPCube();     // 100 cm engine cube, centred
OVERPRINT_API UStaticMesh* OPSphere();   // 100 cm engine sphere
OVERPRINT_API UStaticMesh* OPCylinder();
/** The palette is written as seen on screen (sRGB); materials need linear values. Use for every SetVectorParameterValue("Color"). */
OVERPRINT_API FLinearColor OPLinear(const FLinearColor& C);
/** Alpha: 1 = shading + dots, 0.5 = shading only, 0 = one flat colour (sky). */
/** /Game/Materials/M_Flat (unlit, vector param "Color"); falls back to the engine basic shape material. */
OVERPRINT_API UMaterialInstanceDynamic* OPFlat(UObject* Outer, const FLinearColor& Color);

/** Style ids of /Game/Materials/M_Paint. */
enum class EOPPaint : uint8 { Plaster = 0, Stone = 1, Tile = 2, Wood = 3, Metal = 4, Fabric = 5, Breakable = 6, Flat = 7, Glass = 8 };
struct FOPPaintSpec
{
	EOPPaint Style = EOPPaint::Plaster; FLinearColor C1 = FLinearColor(0.8f, 0.7f, 0.55f), C2 = FLinearColor(0.5f, 0.35f, 0.25f);
	float Seed = 0.f, Wear = 1.f, Scale = 1.f, Alt = 0.f, Edge = 1.f, Emis = 0.f;
};
/** Lit stylised material instance (colours given as seen on screen, sRGB). Falls back to OPFlat if the asset is missing. */
OVERPRINT_API UMaterialInstanceDynamic* OPPaint(UObject* Outer, const FOPPaintSpec& Spec);
/** Texture (R = 1 free floor ... 0 at walls) used by floor materials for contact shadow; set once by the environment. */
OVERPRINT_API void OPSetAOTexture(class UTexture* Tex);

/** Fixed exposure, soft tone curve, slight saturation: same look for the player camera, the spectator and the post process volume. */
OVERPRINT_API void OPApplyLook(FPostProcessSettings& PP);
/** 0 plain, 1 grading + bloom + split toning, 2 + contact AO + cloud shadows + light shafts. Dev: -OPLook=N (to be wired to the settings menu). */
OVERPRINT_API int32 OPLookLevel();
