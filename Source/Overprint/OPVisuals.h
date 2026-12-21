#pragma once
#include "CoreMinimal.h"
class UStaticMesh; class UMaterialInstanceDynamic;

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
