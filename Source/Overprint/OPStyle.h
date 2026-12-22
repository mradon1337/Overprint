#pragma once
#include "CoreMinimal.h"

/** Art-direction prototypes (branch styl): -OPStyle=1 porcelain, 2 lantern night, 3 drawn album. 0 = the present look. */
class UMaterialInterface; class AActor; class USceneComponent; class AOPMap; class UWorld;
struct FPostProcessSettings;
struct FOPLightParams;

OVERPRINT_API int32 OPStyle();

/** Team colours of the active style, as seen on screen (sRGB). The enemy colour is used for enemies only. */
OVERPRINT_API FLinearColor OPStyleEnemy();
OVERPRINT_API FLinearColor OPStyleAlly();

/** Material to use instead of Base: the variant /Game/Style/S<n>/<same asset name> when it exists, otherwise Base. */
OVERPRINT_API UMaterialInterface* OPStyleMaterial(UMaterialInterface* Base);

/** Swaps every mesh material of the world that has a style variant (mesh assets carry their own materials). */
OVERPRINT_API void OPStyleSweep(UWorld* World);

/** Sun, sky light, fog and bake parameters of the style. */
struct FOPStyleSun { FRotator Rot; FLinearColor Color; float Lux; };
OVERPRINT_API FOPStyleSun OPStyleSun(const FOPStyleSun& Default);
OVERPRINT_API void OPStyleFog(class UExponentialHeightFogComponent* Fog);
OVERPRINT_API void OPStyleLight(FOPLightParams& P, AOPMap* Map);
OVERPRINT_API void OPStylePost(FPostProcessSettings& PP);

/** Props that only exist in one style (vases, lanterns, airships). */
OVERPRINT_API void OPStyleBuildProps(AActor* Owner, USceneComponent* Root, AOPMap* Map);
