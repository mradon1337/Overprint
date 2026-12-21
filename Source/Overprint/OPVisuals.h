#pragma once
#include "CoreMinimal.h"
class UStaticMesh; class UMaterialInstanceDynamic;

/** Flat colour palette. Enemy colour is reserved for enemies only. */
namespace OPColor
{
	inline const FLinearColor Enemy(1.f, 0.05f, 0.25f), Ally(0.05f, 0.45f, 1.f), Floor(0.62f, 0.6f, 0.52f), Wall(0.85f, 0.82f, 0.72f),
		Breakable(0.95f, 0.65f, 0.15f), Crate(0.35f, 0.5f, 0.42f), Smoke(0.75f, 0.77f, 0.8f), Bomb(0.1f, 0.1f, 0.1f), Weapon(0.12f, 0.13f, 0.16f);
}
OVERPRINT_API UStaticMesh* OPCube();     // 100 cm engine cube, centred
OVERPRINT_API UStaticMesh* OPSphere();   // 100 cm engine sphere
OVERPRINT_API UStaticMesh* OPCylinder();
/** /Game/Materials/M_Flat (unlit, vector param "Color"); falls back to the engine basic shape material. */
OVERPRINT_API UMaterialInstanceDynamic* OPFlat(UObject* Outer, const FLinearColor& Color);
