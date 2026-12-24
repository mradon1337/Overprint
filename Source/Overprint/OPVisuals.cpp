#include "OPVisuals.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "Engine/Scene.h"
#include "OPLight.h"
#include "OPSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

UStaticMesh* OPCube() { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")); }
UStaticMesh* OPSphere() { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")); }
UStaticMesh* OPCylinder() { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); }

FLinearColor OPLinear(const FLinearColor& C)
{
	return FLinearColor(FMath::Pow(C.R, 2.2f), FMath::Pow(C.G, 2.2f), FMath::Pow(C.B, 2.2f), C.A);
}

UMaterialInstanceDynamic* OPFlat(UObject* Outer, const FLinearColor& Color)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flat.M_Flat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Outer);
	if (M) M->SetVectorParameterValue(TEXT("Color"), OPLinear(Color));
	return M;
}

static TWeakObjectPtr<UTexture> GAOTex;
void OPSetAOTexture(UTexture* Tex) { GAOTex = Tex; }

UMaterialInstanceDynamic* OPPaint(UObject* Outer, const FOPPaintSpec& S)
{
	// one master per style (each compiles only its own branch): /Game/Materials/M_Paint_S<n>
	const int32 StyleId = (int32)(uint8)S.Style;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/M_Paint_S%d.M_Paint_S%d"), StyleId, StyleId), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base) return OPFlat(Outer, S.C1);
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Outer);
	if (!M) return nullptr;
	M->SetVectorParameterValue(TEXT("C1"), OPLinear(S.C1));
	M->SetVectorParameterValue(TEXT("C2"), OPLinear(S.C2));
	M->SetScalarParameterValue(TEXT("Style"), (float)(uint8)S.Style);
	M->SetScalarParameterValue(TEXT("Seed"), S.Seed);
	M->SetScalarParameterValue(TEXT("Wear"), S.Wear);
	M->SetScalarParameterValue(TEXT("Scale"), S.Scale);
	M->SetScalarParameterValue(TEXT("Alt"), S.Alt);
	M->SetScalarParameterValue(TEXT("EdgeAmt"), S.Edge);
	M->SetScalarParameterValue(TEXT("Emis"), S.Emis);
	M->SetScalarParameterValue(TEXT("Detail"), OPLookLevel() >= 1 ? 1.f : 0.f);   // Low: no medium / close wall and floor detail
	if (GAOTex.IsValid()) M->SetTextureParameterValue(TEXT("AOTex"), GAOTex.Get());
	OPLightBind(Outer ? Outer->GetWorld() : nullptr, M);
	return M;
}

int32 OPLookLevel()
{
	static int32 Dev = -2;   // dev override: -OPLook=N (otherwise the "Efekty obrazu" setting decides)
	if (Dev == -2) { Dev = -1; FParse::Value(FCommandLine::Get(), TEXT("-OPLook="), Dev); }
	return Dev >= 0 ? FMath::Clamp(Dev, 0, 2) : FMath::Clamp(OPS().PostFx, 0, 2);
}

void OPApplyLook(FPostProcessSettings& PP)
{
	const int32 Lv = OPLookLevel(); // 0 plain, 1 grading + bloom, 2 + contact AO (heavier extras)
	PP.bOverride_AutoExposureMethod = true; PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true; PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = 0.25f;
	PP.bOverride_BloomIntensity = true; PP.BloomIntensity = Lv >= 1 ? 0.55f : 0.f;   // the glow of the lanterns
	PP.bOverride_BloomThreshold = true; PP.BloomThreshold = 0.75f;
	PP.bOverride_ToneCurveAmount = true; PP.ToneCurveAmount = 1.f;
	PP.bOverride_FilmSlope = true; PP.FilmSlope = 0.86f;
	PP.bOverride_FilmToe = true; PP.FilmToe = 0.45f;   // open shadows: nobody may hide in black
	PP.bOverride_FilmShoulder = true; PP.FilmShoulder = 0.28f;
	PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1.0);
	if (Lv >= 1)
	{
		// warm highlights, cool shadows (split toning)
		PP.bOverride_ColorGainHighlights = true; PP.ColorGainHighlights = FVector4(1.04, 1.0, 0.95, 1.0);
		PP.bOverride_ColorGainShadows = true; PP.ColorGainShadows = FVector4(0.98, 0.99, 1.05, 1.0);
	}
	if (Lv >= 1 && !FParse::Param(FCommandLine::Get(), TEXT("OPOldGrade")))
	{
		// deeper curve and a glow that belongs to the lamps only (threshold above the lit walls); toe stays open enough to see players
		PP.BloomIntensity = 0.85f; PP.BloomThreshold = 1.0f;
		PP.FilmSlope = 0.92f; PP.FilmToe = 0.49f; PP.FilmShoulder = 0.24f;
		PP.ColorSaturation = FVector4(1.05, 1.05, 1.05, 1.0);
		// the very bottom goes to navy, never to black (part of the grading table, no extra cost); contact shadows keep their steps
		PP.bOverride_ColorOffsetShadows = true; PP.ColorOffsetShadows = FVector4(0.0029, 0.0055, 0.0150, 0.0);
	}
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = Lv >= 1 ? 0.28f : 0.f;
	PP.bOverride_MotionBlurAmount = true; PP.MotionBlurAmount = 0.f;
	PP.bOverride_AmbientOcclusionIntensity = true; PP.AmbientOcclusionIntensity = 0.f;   // screen AO did nothing in forward; contact darkening comes from the light volume
	PP.bOverride_LensFlareIntensity = true; PP.LensFlareIntensity = 0.f;
}
