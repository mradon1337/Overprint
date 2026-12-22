// Art-direction prototypes (branch styl). Everything here is inert with OPStyle() == 0.
#include "OPStyle.h"
#include "OPMap.h"
#include "OPLight.h"
#include "OPVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Scene.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectIterator.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

int32 OPStyle()
{
	static const int32 N = []() { int32 V = 0; FParse::Value(FCommandLine::Get(), TEXT("-OPStyle="), V); return FMath::Clamp(V, 0, 3); }();
	return N;
}

FLinearColor OPStyleEnemy()
{
	switch (OPStyle())
	{
	case 1: return FLinearColor(1.00f, 0.13f, 0.06f);   // vermilion glaze (roofs are cobalt, nothing else is red)
	case 2: return FLinearColor(1.00f, 0.04f, 0.55f);   // magenta glow
	case 3: return FLinearColor(0.96f, 0.08f, 0.12f);   // red ink
	default: return OPColor::Enemy;
	}
}
FLinearColor OPStyleAlly()
{
	switch (OPStyle())
	{
	case 1: return FLinearColor(0.00f, 0.66f, 0.42f);   // jade
	case 2: return FLinearColor(0.05f, 0.85f, 1.00f);   // cyan glow
	case 3: return FLinearColor(0.06f, 0.30f, 0.95f);   // ultramarine
	default: return OPColor::Ally;
	}
}

UMaterialInterface* OPStyleMaterial(UMaterialInterface* Base)
{
	if (!Base || OPStyle() == 0 || Base->IsA<UMaterialInstanceDynamic>()) return Base;
	static TMap<FName, TWeakObjectPtr<UMaterialInterface>> Cache;
	const FString Pkg = Base->GetOutermost()->GetName();
	if (!Pkg.StartsWith(TEXT("/Game/")) || Pkg.StartsWith(TEXT("/Game/Style/"))) return Base;
	if (TWeakObjectPtr<UMaterialInterface>* F = Cache.Find(Base->GetFName())) return F->IsValid() ? F->Get() : Base;
	const FString Name = Base->GetName();
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Style/S%d/%s.%s"), OPStyle(), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (M) M->AddToRoot();
	Cache.Add(Base->GetFName(), M);
	return M ? M : Base;
}

void OPStyleSweep(UWorld* World)
{
	if (OPStyle() == 0 || !World) return;
	int32 N = 0;
	for (TObjectIterator<UMeshComponent> It; It; ++It)
	{
		if (It->GetWorld() != World) continue;
		for (int32 i = 0; i < It->GetNumMaterials(); ++i)
		{
			UMaterialInterface* M = It->GetMaterial(i), * S = OPStyleMaterial(M);
			if (S != M) { It->SetMaterial(i, S); ++N; }
		}
	}
	UE_LOG(LogTemp, Display, TEXT("OPSTYLE %d swapped %d material slots"), OPStyle(), N);
}

FOPStyleSun OPStyleSun(const FOPStyleSun& D)
{
	switch (OPStyle())
	{
	case 1: return { FRotator(-52.f, 35.f, 0.f), FLinearColor(1.00f, 0.94f, 0.84f), 7.2f };
	case 2: return { FRotator(-42.f, 35.f, 0.f), FLinearColor(0.50f, 0.62f, 1.00f), 2.4f };   // moon
	case 3: return { FRotator(-50.f, 35.f, 0.f), FLinearColor(1.00f, 0.90f, 0.74f), 8.0f };
	default: return D;
	}
}

void OPStyleFog(UExponentialHeightFogComponent* Fog)
{
	if (!Fog || OPStyle() == 0) return;
	if (OPStyle() == 1) { Fog->SetFogInscatteringColor(FLinearColor(0.62f, 0.74f, 0.76f)); Fog->SetDirectionalInscatteringColor(FLinearColor(0.95f, 0.88f, 0.72f)); Fog->SetStartDistance(2500.f); }
	else if (OPStyle() == 2)
	{
		Fog->SetFogInscatteringColor(FLinearColor(0.045f, 0.040f, 0.13f)); Fog->SetDirectionalInscatteringColor(FLinearColor(0.20f, 0.07f, 0.16f));
		Fog->SetFogDensity(0.006f); Fog->SetStartDistance(1500.f); Fog->SetFogMaxOpacity(0.7f);
	}
	else { Fog->SetFogInscatteringColor(FLinearColor(0.72f, 0.70f, 0.66f)); Fog->SetDirectionalInscatteringColor(FLinearColor(0.85f, 0.70f, 0.52f)); Fog->SetStartDistance(2500.f); }
}

// ------------------------------------------------------------------------------------------------ lantern layout (style 2)
namespace
{
	struct FString3 { FVector A, B; };
	void LanternLayout(AOPMap* Map, TArray<FString3>& Strings, TArray<FVector>& WallLamps)
	{
		auto Wall = [&](int32 x, int32 y) { return Map->GetCell(x, y) == '#'; };
		auto Open = [&](int32 x, int32 y) { const char C = Map->GetCell(x, y); return C == '.' || C == 'A' || C == 'B' || C == 'T' || C == 'D'; };
		TArray<FVector> Used;
		auto Far = [&](const FVector& P, float D) { for (const FVector& U : Used) if (FVector::Dist2D(U, P) < D) return false; return true; };
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			if (!Open(x, y)) continue;
			const FVector C = Map->CellCenter(x, y);
			if (!Far(C, 620.f)) continue;
			for (int32 Ax = 0; Ax < 2; ++Ax)
			{
				const int32 dx = Ax == 0 ? 1 : 0, dy = Ax == 1 ? 1 : 0;
				int32 a = 1, b = 1;
				while (a < 10 && !Wall(x - dx * a, y - dy * a)) ++a;
				while (b < 10 && !Wall(x + dx * b, y + dy * b)) ++b;
				if (a >= 10 || b >= 10 || a + b - 1 < 2 || a + b - 1 > 10) continue;
				const FVector D(dx, dy, 0);
				const FVector P0 = C - D * (a * 100.f - 50.f), P1 = C + D * (b * 100.f - 50.f);
				Strings.Add({ P0 + FVector(0, 0, 370.f), P1 + FVector(0, 0, 370.f) });
				Used.Add(C);
				break;
			}
		}
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			if (!Open(x, y)) continue;
			const FVector C = Map->CellCenter(x, y);
			if (!Far(C, 750.f)) continue;
			static const int32 D4[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
			for (auto& d : D4) if (Wall(x + d[0], y + d[1])) { WallLamps.Add(C + FVector(d[0] * 25.f, d[1] * 25.f, 285.f)); Used.Add(C); break; }
		}
	}
}

void OPStyleLight(FOPLightParams& P, AOPMap* Map)
{
	switch (OPStyle())
	{
	case 1: P.SkyZenith = FLinearColor(0.34f, 0.52f, 0.86f); P.SkyHorizon = FLinearColor(0.58f, 0.66f, 0.70f); P.Gain = 1.05f; break;
	case 2:
	{
		P.SkyZenith = FLinearColor(0.085f, 0.11f, 0.34f); P.SkyHorizon = FLinearColor(0.34f, 0.16f, 0.34f); P.Gain = 1.7f;
		TArray<FString3> S; TArray<FVector> W; LanternLayout(Map, S, W);
		for (const FString3& L : S) P.Lamps.Add(FVector3f((L.A + L.B) * 0.5f - FVector(0, 0, 45.f)));
		for (const FVector& L : W) P.Lamps.Add(FVector3f(L));
		P.LampColor = FLinearColor(5.6f, 2.6f, 0.8f);
		break;
	}
	case 3: P.SkyZenith = FLinearColor(0.34f, 0.30f, 0.82f); P.SkyHorizon = FLinearColor(0.56f, 0.46f, 0.74f); P.Gain = 1.25f; break;
	default: break;
	}
}

void OPStylePost(FPostProcessSettings& PP)
{
	switch (OPStyle())
	{
	case 1:
		PP.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1.0);
		PP.ColorGainHighlights = FVector4(1.0, 1.0, 1.01, 1.0); PP.ColorGainShadows = FVector4(0.90, 0.99, 1.12, 1.0);
		PP.FilmSlope = 0.92f; PP.FilmToe = 0.55f; PP.BloomIntensity = 0.30f; PP.BloomThreshold = 1.0f; PP.VignetteIntensity = 0.2f;
		PP.AutoExposureBias = -0.15f;
		break;
	case 2:
		PP.ColorSaturation = FVector4(1.12, 1.12, 1.12, 1.0);
		PP.ColorGainHighlights = FVector4(1.04, 1.0, 0.96, 1.0); PP.ColorGainShadows = FVector4(0.94, 0.96, 1.10, 1.0);
		PP.FilmSlope = 0.84f; PP.FilmToe = 0.45f; PP.BloomIntensity = 0.75f; PP.BloomThreshold = 0.55f; PP.VignetteIntensity = 0.35f;
		PP.AutoExposureBias = 0.35f;
		break;
	case 3:
	{
		PP.ColorSaturation = FVector4(1.20, 1.20, 1.20, 1.0);
		PP.FilmSlope = 0.82f; PP.FilmToe = 0.40f; PP.BloomIntensity = 0.10f; PP.VignetteIntensity = 0.0f;
		PP.ColorGainHighlights = FVector4(1.02, 1.0, 0.95, 1.0); PP.ColorGainShadows = FVector4(1.0, 0.95, 1.10, 1.0);
		static UMaterialInterface* Ink = nullptr;
		if (!Ink) { Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Style/S3/M_InkPost.M_InkPost"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (Ink) Ink->AddToRoot(); }
		if (Ink) { PP.WeightedBlendables.Array.Reset(); PP.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, Ink)); }
		break;
	}
	default: break;
	}
}

// ------------------------------------------------------------------------------------------------ props
void OPStyleBuildProps(AActor* Owner, USceneComponent* Root, AOPMap* Map)
{
	const int32 St = OPStyle();
	if (St == 0 || !Owner || !Map) return;
	auto Load = [](const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Style/Props/%s.%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	auto MatOf = [](const TCHAR* N) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Style/Props/%s.%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	auto Make = [&](UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow) -> UInstancedStaticMeshComponent*
	{
		if (!Mesh) return nullptr;
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Owner);
		I->SetStaticMesh(Mesh);
		if (Mat) for (int32 s = 0; s < Mesh->GetStaticMaterials().Num(); ++s) I->SetMaterial(s, Mat);
		I->SetMobility(EComponentMobility::Static);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->bDisableCollision = true;
		I->SetCastShadow(bShadow); I->SetCanEverAffectNavigation(false);
		I->NumCustomDataFloats = 3;
		I->SetupAttachment(Root); I->RegisterComponent();
		return I;
	};
	auto Add = [](UInstancedStaticMeshComponent* I, const FVector& P, float Yaw, const FVector& S, const FLinearColor& Col = FLinearColor::White)
	{
		if (!I) return;
		const int32 Id = I->AddInstance(FTransform(FRotator(0, Yaw, 0), P, S), true);
		const FLinearColor L = OPLinear(Col); const float D[3] = { L.R, L.G, L.B };
		I->SetCustomData(Id, MakeArrayView(D, 3), true);
	};
	FRandomStream R(1234);
	auto Wall = [&](int32 x, int32 y) { return Map->GetCell(x, y) == '#'; };
	auto Open = [&](int32 x, int32 y) { const char C = Map->GetCell(x, y); return C == '.' || C == 'A' || C == 'B' || C == 'T' || C == 'D'; };

	if (St == 1)
	{
		// porcelain vessels: big jars standing on the roofs along the streets, colossal ones on the horizon
		UInstancedStaticMeshComponent* Vase = Make(Load(TEXT("SM_Vase")), MatOf(TEXT("M_Glaze")), true);
		UInstancedStaticMeshComponent* Jar = Make(Load(TEXT("SM_Jar")), MatOf(TEXT("M_Glaze")), true);
		UInstancedStaticMeshComponent* Pot = Make(Load(TEXT("SM_Teapot")), MatOf(TEXT("M_Glaze")), false);
		TArray<FVector> Used;
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			const int32 H = Map->BuildingHeightM(x, y);
			if (!Wall(x, y) || H <= 0) continue;
			static const int32 D4[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
			for (auto& d : D4)
			{
				if (!Open(x + d[0], y + d[1])) continue;
				const FVector P = Map->CellCenter(x + d[0], y + d[1]) + FVector(-d[0] * 130.f, -d[1] * 130.f, H * 100.f + 20.f);
				bool bFar = true; for (const FVector& U : Used) if (FVector::Dist2D(U, P) < 800.f) bFar = false;
				if (!bFar) continue;
				Used.Add(P);
				const float S = R.FRandRange(0.8f, 1.35f);
				Add(R.FRand() < 0.55f ? Vase : Jar, P, R.FRandRange(0.f, 360.f), FVector(S));
				break;
			}
		}
		for (int32 i = 0; i < 18; ++i)
		{
			const float A = i / 18.f * 2.f * PI + R.FRandRange(-0.10f, 0.10f), D = R.FRandRange(9500.f, 14500.f), S = R.FRandRange(17.f, 30.f);
			const FVector P(FMath::Cos(A) * D, FMath::Sin(A) * D, 500.f);
			UInstancedStaticMeshComponent* I = i % 7 == 3 ? Pot : (i % 2 ? Vase : Jar);
			Add(I, P, R.FRandRange(0.f, 360.f), FVector(S));
		}
	}
	else if (St == 2)
	{
		UInstancedStaticMeshComponent* Lan = Make(Load(TEXT("SM_Lantern")), MatOf(TEXT("M_Lantern")), false);
		UInstancedStaticMeshComponent* Cord = Make(OPCube(), OPFlat(Owner, FLinearColor(0.07f, 0.06f, 0.10f, 0.f)), false);
		UInstancedStaticMeshComponent* Sky = Make(Load(TEXT("SM_Lantern")), MatOf(TEXT("M_Lantern")), false);
		TArray<FString3> Strings; TArray<FVector> Walls; LanternLayout(Map, Strings, Walls);
		const FLinearColor Cols[4] = { FLinearColor(1.0f, 0.66f, 0.22f), FLinearColor(1.0f, 0.78f, 0.45f), FLinearColor(0.30f, 0.92f, 0.70f), FLinearColor(1.0f, 0.56f, 0.20f) };
		for (const FString3& S : Strings)
		{
			const FVector D = S.B - S.A; const float Len = D.Size(); const int32 N = FMath::Max(1, FMath::FloorToInt(Len / 130.f));
			FVector Prev = S.A;
			for (int32 i = 1; i <= N + 1; ++i)
			{
				const float T = (float)i / (N + 1); const FVector P = S.A + D * T - FVector(0, 0, 45.f * 4.f * T * (1.f - T));
				const FVector Seg = P - Prev;
				if (Cord) Cord->AddInstance(FTransform(FRotationMatrix::MakeFromX(Seg.GetSafeNormal()).ToQuat(), (P + Prev) * 0.5f, FVector(Seg.Size() / 100.f, 0.012f, 0.012f)), true);
				if (i <= N) Add(Lan, P - FVector(0, 0, 30.f), R.FRandRange(0.f, 360.f), FVector(R.FRandRange(0.8f, 1.1f)), Cols[R.RandRange(0, 3)]);
				Prev = P;
			}
		}
		for (const FVector& P : Walls) Add(Lan, P, 0.f, FVector(1.15f), Cols[R.RandRange(0, 1)]);
		// thousands of sky lanterns drifting over the town (static, far)
		for (int32 i = 0; i < 1100; ++i)
		{
			const float A = R.FRandRange(0.f, 2.f * PI), D = 2500.f + FMath::Sqrt(R.FRand()) * 22000.f;
			const float Z = 1700.f + FMath::Pow(R.FRand(), 1.4f) * 7000.f + D * 0.08f;
			Add(Sky, FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, Z), R.FRandRange(0.f, 360.f), FVector(R.FRandRange(1.0f, 1.8f)), Cols[R.RandRange(0, 1)]);
		}
	}
	else
	{
		// airships over the town
		UInstancedStaticMeshComponent* Ship = Make(Load(TEXT("SM_Airship")), MatOf(TEXT("M_Ship")), false);
		const FLinearColor Cols[4] = { FLinearColor(0.93f, 0.89f, 0.78f), FLinearColor(0.78f, 0.45f, 0.34f), FLinearColor(0.42f, 0.66f, 0.68f), FLinearColor(0.86f, 0.70f, 0.66f) };
		for (int32 i = 0; i < 11; ++i)
		{
			const float A = i / 11.f * 2.f * PI + R.FRandRange(-0.2f, 0.2f), D = R.FRandRange(4200.f, 10000.f);
			const float S = R.FRandRange(1.4f, 2.6f);
			Add(Ship, FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, R.FRandRange(2500.f, 5200.f)), R.FRandRange(-30.f, 30.f), FVector(S), Cols[i % 4]);
		}
		Add(Ship, FVector(1800.f, -600.f, 2500.f), 15.f, FVector(1.5f), Cols[1]);
	}
}
