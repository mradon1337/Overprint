#pragma once
#include "CoreMinimal.h"
class UStaticMesh; class UMaterialInstanceDynamic; struct FPostProcessSettings;

/** Flat colour palette. Enemy colour is reserved for enemies only. */
namespace OPColor
{
	inline const FLinearColor Enemy(1.f, 0.05f, 0.25f), Ally(0.05f, 0.45f, 1.f), Floor(0.60f, 0.57f, 0.50f), Wall(0.90f, 0.86f, 0.76f),
		Breakable(0.95f, 0.65f, 0.15f), Crate(0.35f, 0.5f, 0.42f), Smoke(0.75f, 0.77f, 0.8f), Bomb(0.1f, 0.1f, 0.1f), Weapon(0.2f, 0.21f, 0.26f, 0.5f), Sky(0.55f, 0.75f, 0.9f, 0.f);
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
