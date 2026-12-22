#include "OPVisuals.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "Engine/Scene.h"
#include "OPLight.h"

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
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Paint.M_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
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
	if (GAOTex.IsValid()) M->SetTextureParameterValue(TEXT("AOTex"), GAOTex.Get());
	OPLightBind(Outer ? Outer->GetWorld() : nullptr, M);
	return M;
}

void OPApplyLook(FPostProcessSettings& PP)
{
	PP.bOverride_AutoExposureMethod = true; PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true; PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = 0.f;
	PP.bOverride_BloomIntensity = true; PP.BloomIntensity = 0.f;
	PP.bOverride_ToneCurveAmount = true; PP.ToneCurveAmount = 1.f;
	PP.bOverride_FilmSlope = true; PP.FilmSlope = 0.80f;
	PP.bOverride_FilmToe = true; PP.FilmToe = 0.45f;
	PP.bOverride_FilmShoulder = true; PP.FilmShoulder = 0.30f;
	PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(1.10, 1.10, 1.10, 1.0);
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.f;
	PP.bOverride_MotionBlurAmount = true; PP.MotionBlurAmount = 0.f;
	PP.bOverride_AmbientOcclusionIntensity = true; PP.AmbientOcclusionIntensity = 0.f;
	PP.bOverride_LensFlareIntensity = true; PP.LensFlareIntensity = 0.f;
}
