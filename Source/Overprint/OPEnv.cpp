#include "OPEnv.h"
#include "OPSettings.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "OPLight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "TimerManager.h"
#include "ShaderCompiler.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Components/SceneComponent.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"

AOPEnv::AOPEnv()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;
	SetCanBeDamaged(false);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;
}

namespace
{
	struct FLook
	{
		FLinearColor Wall, Worn, Wall2, Trim, TrimDark, Acc1, Acc2, FloorA, FloorB;
		EOPPaint WallStyle; float FloorScale;
	};
	// Areas: 0 attack spawn, 1 defend spawn, 2 mid/connectors, 3 side lanes, 4 site A, 5 site B, 6 pockets
	const FLook& LookOf(int32 A)
	{
		static const FLook L[7] = {
			{ {0.95f,0.64f,0.44f}, {0.80f,0.42f,0.30f}, {0.97f,0.70f,0.50f}, {0.93f,0.86f,0.74f}, {0.60f,0.40f,0.30f}, {0.10f,0.58f,0.62f}, {0.98f,0.92f,0.80f}, {0.80f,0.50f,0.36f}, {0.70f,0.43f,0.32f}, EOPPaint::Plaster, 1.f },
			{ {0.96f,0.86f,0.64f}, {0.82f,0.62f,0.42f}, {0.98f,0.90f,0.70f}, {0.93f,0.88f,0.78f}, {0.55f,0.45f,0.35f}, {0.14f,0.38f,0.74f}, {0.96f,0.96f,0.92f}, {0.84f,0.74f,0.56f}, {0.76f,0.66f,0.50f}, EOPPaint::Plaster, 1.f },
			{ {0.95f,0.78f,0.50f}, {0.80f,0.55f,0.36f}, {0.97f,0.83f,0.58f}, {0.92f,0.86f,0.75f}, {0.58f,0.44f,0.32f}, {0.12f,0.55f,0.50f}, {0.80f,0.54f,0.30f}, {0.86f,0.79f,0.66f}, {0.77f,0.69f,0.56f}, EOPPaint::Plaster, 2.f },
			{ {0.90f,0.67f,0.56f}, {0.72f,0.46f,0.36f}, {0.93f,0.72f,0.60f}, {0.93f,0.88f,0.80f}, {0.55f,0.38f,0.34f}, {0.10f,0.42f,0.58f}, {0.98f,0.82f,0.40f}, {0.80f,0.68f,0.58f}, {0.72f,0.60f,0.52f}, EOPPaint::Plaster, 1.f },
			{ {0.98f,0.88f,0.58f}, {0.84f,0.62f,0.36f}, {1.00f,0.92f,0.66f}, {0.94f,0.88f,0.76f}, {0.58f,0.46f,0.30f}, {0.16f,0.40f,0.78f}, {0.82f,0.56f,0.28f}, {0.92f,0.82f,0.56f}, {0.46f,0.60f,0.62f}, EOPPaint::Plaster, 1.f },
			{ {0.60f,0.82f,0.84f}, {0.40f,0.62f,0.68f}, {0.68f,0.88f,0.88f}, {0.94f,0.90f,0.82f}, {0.40f,0.46f,0.50f}, {0.88f,0.62f,0.26f}, {0.98f,0.96f,0.90f}, {0.84f,0.90f,0.90f}, {0.46f,0.66f,0.78f}, EOPPaint::Plaster, 1.f },
			{ {0.84f,0.72f,0.58f}, {0.66f,0.52f,0.40f}, {0.78f,0.66f,0.52f}, {0.92f,0.86f,0.74f}, {0.50f,0.40f,0.32f}, {0.12f,0.50f,0.52f}, {0.95f,0.70f,0.30f}, {0.78f,0.70f,0.60f}, {0.68f,0.60f,0.50f}, EOPPaint::Stone, 1.f },
		};
		return L[FMath::Clamp(A, 0, 6)];
	}

	float HashF(uint32 A, uint32 B = 0, uint32 C = 0)
	{
		uint32 H = A * 73856093u ^ B * 19349663u ^ C * 83492791u; H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return (H & 0xFFFFFF) / 16777216.f;
	}
}

int32 AOPEnv::AreaOf(int32 X, int32 Y)
{
	if (X <= 10) return 0;
	if (X >= 49) return 1;
	const int32 Ym = FMath::Min(Y, AOPMap::GH - 1 - Y);
	if (X >= 37 && Ym <= 14) return Y < AOPMap::GH / 2 ? 4 : 5;
	if (X >= 27 && X <= 36 && Ym >= 9 && Ym <= 20) return 6;
	if (Ym <= 10 && X < 37) return 3;
	return 2;
}

void AOPEnv::Prepare(AOPMap* InMap)
{
	Map = InMap;
	Map->EnsureGrid();
	BuildAOTexture();
	BuildLighting();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTour")) || FParse::Param(FCommandLine::Get(), TEXT("OPPerf"))) SetActorTickEnabled(true);
#endif
}

void AOPEnv::BuildAOTexture()
{
	constexpr int32 TW = 240, TH = 192; // 25 cm per texel over the 60 x 48 m map
	UTexture2D* T = UTexture2D::CreateTransient(TW, TH, PF_B8G8R8A8);
	if (!T) return;
	T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp;
	T->LODGroup = TEXTUREGROUP_Pixels2D;
	uint8* Data = (uint8*)T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	auto Solid = [this](int32 X, int32 Y) { const char C = Map->GetCell(X, Y); return C == '#' || C == 'c' || C == 'C' || C == 'w' || C == 'k'; };
	for (int32 j = 0; j < TH; ++j)
		for (int32 i = 0; i < TW; ++i)
		{
			const float WX = -3000.f + (i + 0.5f) * 25.f, WY = -2400.f + (j + 0.5f) * 25.f;
			const int32 CX = FMath::FloorToInt(WX / 100.f + 30.f), CY = FMath::FloorToInt(WY / 100.f + 24.f);
			float D = 200.f;
			for (int32 dy = -3; dy <= 3; ++dy)
				for (int32 dx = -3; dx <= 3; ++dx)
				{
					if (!Solid(CX + dx, CY + dy)) continue;
					const float MinX = (CX + dx - 30) * 100.f, MinY = (CY + dy - 24) * 100.f;
					const float DX = FMath::Max(MinX - WX, FMath::Max(0.f, WX - (MinX + 100.f))), DY = FMath::Max(MinY - WY, FMath::Max(0.f, WY - (MinY + 100.f)));
					D = FMath::Min(D, FMath::Sqrt(DX * DX + DY * DY));
				}
			const float V = FMath::Pow(FMath::SmoothStep(0.f, 130.f, D), 0.8f);
			const uint8 B = (uint8)FMath::Clamp(FMath::RoundToInt(V * 255.f), 0, 255);
			uint8* Px = Data + ((int64)j * TW + i) * 4;
			Px[0] = B; Px[1] = B; Px[2] = B; Px[3] = 255;
		}
	T->GetPlatformData()->Mips[0].BulkData.Unlock();
	T->UpdateResource();
	AOTex = T;
	OPSetAOTexture(T);
}

void AOPEnv::BuildLighting()
{
	// sun: warm, cascaded shadows fitted to the 60 x 48 m map
	const FRotator SunRot(-50.f, 35.f, 0.f);
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetWorldRotation(SunRot);
	Sun->SetIntensity(SunLux);
	Sun->SetLightColor(FLinearColor(1.0f, 0.88f, 0.68f));
	Sun->SetCastShadows(true);
	Sun->DynamicShadowDistanceMovableLight = 3800.f;
	Sun->DynamicShadowCascades = 3;
	Sun->CascadeDistributionExponent = 3.2f;
	Sun->CascadeTransitionFraction = 0.12f;
	Sun->ShadowDistanceFadeoutFraction = 0.2f;
	Sun->LightSourceAngle = 1.2f;
	if (OPLookLevel() >= 2)
	{
		// slowly moving soft cloud shadows (light function) and cheap sun shafts
		if (UMaterialInterface* Cl = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Cloud.M_Cloud"), nullptr, LOAD_NoWarn | LOAD_Quiet)) Sun->SetLightFunctionMaterial(Cl);
		Sun->bEnableLightShaftBloom = true; Sun->BloomScale = 0.07f; Sun->BloomThreshold = 0.f; Sun->BloomTint = FColor(255, 224, 170);
	}
	Sun->RegisterComponent();
	Keep.Add(Sun);

	// sky dome
	UStaticMeshComponent* Dome = NewObject<UStaticMeshComponent>(this, TEXT("SkyDome"));
	Dome->SetStaticMesh(OPSphere());
	Dome->SetMobility(EComponentMobility::Static);
	Dome->SetupAttachment(Root);
	Dome->SetWorldScale3D(FVector(1200.f));
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->SetCastShadow(false);
	Dome->SetCanEverAffectNavigation(false);
	UMaterialInterface* SkyBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Sky.M_Sky"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (SkyBase)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(SkyBase, this);
		const FVector ToSun = -SunRot.Vector();
		M->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(ToSun.X, ToSun.Y, ToSun.Z, 0));
		Dome->SetMaterial(0, M);
	}
	Dome->RegisterComponent();
	Keep.Add(Dome);

	// ambient: with the baked volume the SkyLight stays off (it has no occlusion and would double the ambient). -OPSkyOn / -OPSky=cube|boost: dev tests.
	FString SkyMode; FParse::Value(FCommandLine::Get(), TEXT("-OPSky="), SkyMode); // dev: "cube" = engine cubemap, "boost" = captured x10
	if (FParse::Param(FCommandLine::Get(), TEXT("OPSkyOn")) || !SkyMode.IsEmpty())
	{
	USkyLightComponent* Sky = NewObject<USkyLightComponent>(this, TEXT("SkyLight"));
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SetupAttachment(Root);
	Sky->SourceType = SLS_CapturedScene;
	Sky->bCaptureEmissiveOnly = true;
	Sky->bLowerHemisphereIsBlack = false;
	Sky->SetLowerHemisphereColor(FLinearColor(0.42f, 0.34f, 0.28f));
	Sky->SetIntensity(SkyLux);
	Sky->SetLightColor(FLinearColor(0.78f, 0.88f, 1.0f));
	Sky->SetCastShadows(false);
	if (!FParse::Param(FCommandLine::Get(), TEXT("OPSkyOldThreshold"))) Sky->SkyDistanceThreshold = 20000.f; // the dome is 600 m away: nearer than the default 1.5 km it counted as geometry, not sky -> black capture
	{
		if (SkyMode == TEXT("cube")) { Sky->SourceType = SLS_SpecifiedCubemap; Sky->Cubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")); }
		if (SkyMode == TEXT("boost")) Sky->SetIntensity(SkyLux * 10.f);
	}
	Sky->RegisterComponent();
	Sky->RecaptureSky();
	Keep.Add(Sky);
	SkyLightComp = Sky;
	GetWorldTimerManager().SetTimer(SkyTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (SkyLightComp) SkyLightComp->RecaptureSky();
		if (++SkyCaptures >= 4) GetWorldTimerManager().ClearTimer(SkyTimer);
	}), 1.5f, true);

	}

	// baked irradiance volume (own bounce light); the sun above stays dynamic
	if (UOPLightSubsystem* LS = UOPLightSubsystem::Get(GetWorld()))
	{
		FOPLightParams LP;
		LP.ToSun = -SunRot.Vector();
		LP.SunRadiometry = FLinearColor(1.0f, 0.88f, 0.68f) * SunLux;
		AOPMap* M = Map;
		LS->Build(M, LP, [M](int32 X, int32 Y, EOPSurf K) -> FLinearColor
		{
			const FLook& Lk = LookOf(AreaOf(X, Y));
			switch (K)
			{
			case EOPSurf::Floor: return (Lk.FloorA + Lk.FloorB) * 0.5f;
			case EOPSurf::Crate: return FLinearColor(0.74f, 0.52f, 0.30f);
			case EOPSurf::Breakable: return OPColor::Breakable;
			default:
			{
				FLinearColor Acc(0, 0, 0, 0); int32 N = 0;
				static const int32 D[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
				for (auto& d : D) { if (M->GetCell(X + d[0], Y + d[1]) != '#') { Acc += LookOf(AreaOf(X + d[0], Y + d[1])).Wall; ++N; } }
				return N ? Acc * (1.f / N) : Lk.Wall;
			}
			}
		});
	}

	// light distance haze
	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this, TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.004f);
	Fog->SetFogHeightFalloff(0.08f);
	Fog->SetFogInscatteringColor(FLinearColor(0.66f, 0.78f, 0.95f));
	Fog->SetStartDistance(1800.f);
	Fog->SetFogMaxOpacity(0.75f);
	Fog->SetFogCutoffDistance(30000.f);
	Fog->SetVolumetricFog(false);
	Fog->SetDirectionalInscatteringColor(FLinearColor(1.0f, 0.78f, 0.5f)); Fog->SetDirectionalInscatteringExponent(10.f); Fog->SetDirectionalInscatteringStartDistance(1500.f);
	Fog->RegisterComponent();
	Keep.Add(Fog);

	// same look for every camera (menu, spectator, tour)
	APostProcessVolume* PPV = GetWorld()->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (PPV) { PPV->bUnbound = true; PPV->BlendWeight = 1.f; OPApplyLook(PPV->Settings); }
}

void AOPEnv::Decorate()
{
	UWorld* W = GetWorld();
	if (!W || !Map) return;
	const bool bSky = true; (void)bSky;
	UStaticMesh* Meshes[5] = { OPCube(), nullptr, OPCylinder(), OPSphere(), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")) };
	Meshes[1] = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LevelPrototyping/Meshes/SM_ChamferCube.SM_ChamferCube"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Meshes[1]) Meshes[1] = Meshes[0];
	enum { MCube = 0, MCham = 1, MCyl = 2, MSph = 3, MCone = 4 };

	TArray<UMaterialInstanceDynamic*> Mats; TMap<FString, int32> MatIds;
	auto Mat = [&](EOPPaint St, const FLinearColor& C1, const FLinearColor& C2, float Seed = 0.f, float Wear = 1.f, float Scale = 1.f, float Alt = 0.f, float Edge = 1.f, float Emis = 0.f) -> int32
	{
		const FString Key = FString::Printf(TEXT("%d|%s|%s|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f"), (int32)St, *C1.ToString(), *C2.ToString(), Seed, Wear, Scale, Alt, Edge, Emis);
		if (int32* F = MatIds.Find(Key)) return *F;
		FOPPaintSpec S; S.Style = St; S.C1 = C1; S.C2 = C2; S.Seed = Seed; S.Wear = Wear; S.Scale = Scale; S.Alt = Alt; S.Edge = Edge; S.Emis = Emis;
		Mats.Add(OPPaint(this, S));
		return MatIds.Add(Key, Mats.Num() - 1);
	};
	TMap<int64, TArray<FTransform>> Buckets;
	int32 DecorClass = 0; // 0 essential (floor, crates, wall skin, floor paint), 1 facade details, 2 skyline outside the map
	auto Put = [&](int32 Mesh, int32 M, bool bShadow, const FVector& C, const FQuat& R, const FVector& Size)
	{
		Buckets.FindOrAdd((int64)Mesh | ((int64)M << 8) | ((int64)(bShadow ? 1 : 0) << 40) | ((int64)DecorClass << 41)).Add(FTransform(R, C, Size / 100.f));
	};
	auto Yaw = [](float Deg) { return FQuat(FRotator(0.f, Deg, 0.f)); };

	// ------------------------------------------------------------ floor
	auto Open = [&](int32 x, int32 y) { return Map->GetCell(x, y) != '#'; };
	for (int32 A = 0; A < 7; ++A)
	{
		const FLook& L = LookOf(A);
		const int32 FM = Mat(EOPPaint::Tile, L.FloorA, L.FloorB, A * 1.f, 1.f, L.FloorScale, 0.f, 0.f);
		TArray<uint8> Used; Used.Init(0, AOPMap::GW * AOPMap::GH);
		auto In = [&](int32 x, int32 y) { return x >= 0 && y >= 0 && x < AOPMap::GW && y < AOPMap::GH && !Used[y * AOPMap::GW + x] && Open(x, y) && AreaOf(x, y) == A; };
		for (int32 y = 0; y < AOPMap::GH; ++y)
			for (int32 x = 0; x < AOPMap::GW; ++x)
			{
				if (!In(x, y)) continue;
				int32 Wd = 1; while (In(x + Wd, y)) ++Wd;
				int32 Ht = 1;
				for (; ; ++Ht) { bool bOk = true; for (int32 i = 0; i < Wd; ++i) if (!In(x + i, y + Ht)) { bOk = false; break; } if (!bOk) break; }
				for (int32 j = 0; j < Ht; ++j) for (int32 i = 0; i < Wd; ++i) Used[(y + j) * AOPMap::GW + x + i] = 1;
				const FVector P0 = AOPMap::GetCellCenter(x, y), P1 = AOPMap::GetCellCenter(x + Wd - 1, y + Ht - 1);
				Put(MCube, FM, false, FVector((P0.X + P1.X) * 0.5f, (P0.Y + P1.Y) * 0.5f, -10.f), FQuat::Identity, FVector(Wd * 100.f, Ht * 100.f, 20.f));
			}
	}

	// ------------------------------------------------------------ crates
	{
		const FLinearColor WoodA(0.82f, 0.58f, 0.34f), WoodB(0.60f, 0.38f, 0.22f), Dark(0.38f, 0.24f, 0.15f);
		for (int32 y = 0; y < AOPMap::GH; ++y)
			for (int32 x = 0; x < AOPMap::GW; ++x)
			{
				const char Ch = Map->GetCell(x, y);
				if (Ch != 'c' && Ch != 'C') continue;
				const FVector C = AOPMap::GetCellCenter(x, y);
				const int32 N = Ch == 'C' ? 2 : 1;
				for (int32 k = 0; k < N; ++k)
				{
					const float Z0 = k * 100.f;
					const float Sd = HashF(x, y, k);
					const int32 Body = Mat(EOPPaint::Wood, Sd < 0.5f ? WoodA : FLinearColor(0.74f, 0.52f, 0.30f), WoodB, Sd * 5.f, 1.f, 1.f, 1.f, 0.f);
					const int32 Fr = Mat(EOPPaint::Wood, WoodB, Dark, 7.f, 1.f, 1.f, 0.f, 1.f);
					Put(MCube, Body, true, C + FVector(0, 0, Z0 + 50.f), FQuat::Identity, FVector(100.f, 100.f, 100.f));
					Put(MCham, Fr, true, C + FVector(0, 0, Z0 + 98.f), FQuat::Identity, FVector(104.f, 104.f, 5.f));
					Put(MCham, Fr, true, C + FVector(0, 0, Z0 + 2.5f), FQuat::Identity, FVector(104.f, 104.f, 5.f));
					for (int32 sx = -1; sx <= 1; sx += 2) for (int32 sy = -1; sy <= 1; sy += 2)
						Put(MCham, Fr, true, C + FVector(sx * 46.f, sy * 46.f, Z0 + 50.f), FQuat::Identity, FVector(9.f, 9.f, 100.f));
				}
			}
	}

	// painted letters / arrows helpers (flat, no collision)
	const int32 LetW = Mat(EOPPaint::Flat, FLinearColor(0.98f, 0.96f, 0.90f), FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f);
	const int32 LetD = Mat(EOPPaint::Flat, FLinearColor(0.16f, 0.20f, 0.28f), FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f);
	auto Bar = [&](const FVector& O, const FVector& U, const FVector& V, const FVector& Nrm, float u0, float v0, float u1, float v1, float w, float off, float h, int32 M)
	{
		const FVector a = O + U * u0 + V * v0, b = O + U * u1 + V * v1; const FVector D = b - a; const float Ln = D.Size(); if (Ln < 1.f) return;
		const FQuat R = FRotationMatrix::MakeFromXZ(D / Ln, Nrm).ToQuat();
		Put(MCube, M, false, (a + b) * 0.5f + Nrm * (off + h * 0.5f), R, FVector(Ln + w, w, h));
	};
	auto Glyph = [&](TCHAR Ch, const FVector& O, const FVector& U, const FVector& V, const FVector& Nrm, float Sc)
	{
		TArray<FVector4> S; // u0 v0 u1 v1
		auto Sg = [&S](float a, float b, float c2, float d) { S.Add(FVector4(a, b, c2, d)); };
		if (Ch == TEXT('A')) { Sg(-80,-150,0,150); Sg(80,-150,0,150); Sg(-45,-40,45,-40); }
		else { Sg(-70,-150,-70,150); Sg(-70,150,30,150); Sg(-70,0,35,0); Sg(-70,-150,35,-150); Sg(55,130,55,20); Sg(60,-20,60,-130); }
		for (int32 Pass = 0; Pass < 2; ++Pass)
			for (const FVector4& s : S)
				Bar(O, U, V, Nrm, s.X * Sc, s.Y * Sc, s.Z * Sc, s.W * Sc, (Pass == 0 ? 58.f : 40.f) * Sc, Pass == 0 ? 0.f : 0.5f, 0.6f * (Pass == 0 ? 1.f : 1.f), Pass == 0 ? LetD : LetW);
	};

	// ------------------------------------------------------------ facades
	// exposed wall faces, merged into runs of equal area; every run gets plaster skin, plinth, cornice, pilasters and slot features
	struct FRun { int32 Dir, Line, Start, Count, Area; };
	TArray<FRun> Runs;
	{
		static const int32 DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
		for (int32 D = 0; D < 4; ++D)
		{
			const bool bAlongY = D < 2; // faces looking +-x run along y
			const int32 NL = bAlongY ? AOPMap::GW : AOPMap::GH, NS = bAlongY ? AOPMap::GH : AOPMap::GW;
			for (int32 L = 0; L < NL; ++L)
			{
				int32 S = 0;
				while (S < NS)
				{
					auto Face = [&](int32 s) -> int32
					{
						const int32 x = bAlongY ? L : s, y = bAlongY ? s : L;
						if (Map->GetCell(x, y) != '#') return -1;
						const int32 nx = x + DX[D], ny = y + DY[D];
						if (nx < 1 || ny < 1 || nx >= AOPMap::GW - 1 || ny >= AOPMap::GH - 1 || Map->GetCell(nx, ny) == '#') return -1;
						return AreaOf(nx, ny);
					};
					const int32 A = Face(S);
					if (A < 0) { ++S; continue; }
					int32 E = S + 1; while (E < NS && Face(E) == A) ++E;
					Runs.Add({ D, L, S, E - S, A });
					S = E;
				}
			}
		}
	}
	for (const FRun& R : Runs)
	{
		DecorClass = 0;
		static const int32 DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
		const FLook& Lk = LookOf(R.Area);
		const bool bAlongY = R.Dir < 2;
		const FVector N(DX[R.Dir], DY[R.Dir], 0);
		const FVector Tn(-N.Y == 0 ? 0.f : -N.Y, N.X, 0); // tangent along the run, local X
		const float Th = FMath::RadiansToDegrees(FMath::Atan2(-N.X, N.Y));
		const FQuat Q = Yaw(Th);
		const FVector Tx = Q.RotateVector(FVector::XAxisVector);
		const int32 S0 = R.Start, S1 = R.Start + R.Count - 1;
		const FVector C0 = bAlongY ? AOPMap::GetCellCenter(R.Line, S0) : AOPMap::GetCellCenter(S0, R.Line);
		const FVector C1 = bAlongY ? AOPMap::GetCellCenter(R.Line, S1) : AOPMap::GetCellCenter(S1, R.Line);
		const FVector Mid = (C0 + C1) * 0.5f + N * 50.f; // on the wall plane, floor level
		const float Len = R.Count * 100.f;
		const float Hs = HashF(R.Dir, R.Line, R.Start);
		// place a box in wall space: t along the run, d = centre depth from wall plane, z = centre height
		auto B = [&](int32 Mesh, int32 M, bool bShadow, float t, float d, float z, float st, float sd, float sz)
		{
			Put(Mesh, M, bShadow, Mid + Tx * t + N * d + FVector(0, 0, z), Q, FVector(st, sd, sz));
		};
		const bool bStone = Lk.WallStyle == EOPPaint::Stone;
		const int32 Skin = Mat(Lk.WallStyle, Hs < 0.5f ? Lk.Wall : Lk.Wall2, Lk.Worn, R.Area * 3.f + (Hs < 0.5f ? 0.f : 1.f), 0.5f, 1.f, 0.f, 0.f);
		const int32 Trim = Mat(EOPPaint::Stone, Lk.Trim, Lk.TrimDark, R.Area * 1.f + 20.f, 1.f, 1.f, 0.f, 1.f);
		const int32 TrimFlat = Mat(EOPPaint::Plaster, Lk.Trim, Lk.TrimDark, 5.f, 0.3f, 1.f, 0.f, 1.f);
		const int32 Roof = Mat(EOPPaint::Fabric, FLinearColor(0.70f, 0.42f, 0.30f), FLinearColor(0.56f, 0.34f, 0.25f), 1.f, 1.f, 1.f, 1.f, 0.f);
		const int32 Acc1 = Mat(EOPPaint::Wood, Lk.Acc1, Lk.Acc1 * 0.7f, R.Area * 1.f, 1.f, 1.f, 0.f, 1.f);
		const int32 AccFlat = Mat(EOPPaint::Flat, Lk.Acc1, Lk.Acc1, 0.f, 1.f, 1.f, 0.f, 1.f);
		const int32 Acc2Flat = Mat(EOPPaint::Flat, Lk.Acc2, Lk.Acc2, 0.f, 1.f, 1.f, 0.f, 1.f);
		const int32 Glass = Mat(EOPPaint::Glass, FLinearColor(0.10f, 0.20f, 0.28f), FLinearColor(0.35f, 0.62f, 0.78f), 0.f, 1.f, 1.f, 0.f, 0.f);
		const int32 DoorWood = Mat(EOPPaint::Wood, FLinearColor(0.55f, 0.32f, 0.18f), FLinearColor(0.42f, 0.24f, 0.14f), 3.f, 1.f, 1.f, 0.f, 1.f);
		const int32 Iron = Mat(EOPPaint::Metal, FLinearColor(0.18f, 0.19f, 0.22f), FLinearColor(0.1f, 0.1f, 0.12f), 0.f, 1.f, 1.f, 0.f, 0.f);

		B(MCube, Skin, false, 0, 1.f, 200.f, Len, 2.f, 400.f);
		DecorClass = 1;

		// choose slot features first so that plinth and band can stop at doors
		struct FSlot { float t; float F; };
		TArray<FSlot> Slots;
		const float Usable = Len - 90.f;
		const int32 NSlot = FMath::Max(0, FMath::FloorToInt(Usable / 190.f));
		const float SW = NSlot > 0 ? Usable / NSlot : 0.f;
		TArray<float> Pil;
		if (R.Dir < 2) { Pil.Add(-Len * 0.5f + 20.f); Pil.Add(Len * 0.5f - 20.f); }
		for (float t = -Len * 0.5f + 400.f; t < Len * 0.5f - 90.f; t += 400.f) Pil.Add(t);
		const bool bSign = R.Area == 2 && R.Dir < 2 && (R.Line == 39 || R.Line == 44) && Len >= 300.f;
		const float SignY = Mid.Y;
		for (int32 s = 0; s < NSlot; ++s)
		{
			const float t = -Usable * 0.5f + (s + 0.5f) * SW;
			bool bSkip = bSign && FMath::Abs(t) < 170.f;
			for (float p : Pil) if (FMath::Abs(p - t) < 50.f) bSkip = true;
			const FVector WP = Mid + Tx * t;
			if ((R.Area == 4 || R.Area == 5) && R.Dir == 1 && R.Line > 52 && FMath::Abs(WP.Y - Map->GetBombsiteCenter(R.Area == 5 ? 1 : 0).Y) < 330.f) bSkip = true;
			if (!bSkip) Slots.Add({ t, HashF(R.Dir * 131 + R.Line, R.Start + s, 7) });
		}
		TArray<FVector2D> DoorSp, BandSp;
		for (const FSlot& S : Slots)
		{
			if (S.F >= 0.34f && S.F < 0.60f) { DoorSp.Add(FVector2D(S.t - 72.f, S.t + 72.f)); BandSp.Add(FVector2D(S.t - 72.f, S.t + 72.f)); }
			else if (S.F >= 0.60f && S.F < 0.72f) BandSp.Add(FVector2D(S.t - 60.f, S.t + 60.f));
			else if (S.F >= 0.72f && S.F < 0.84f) BandSp.Add(FVector2D(S.t - 66.f, S.t + 66.f));
		}
		if (bSign) BandSp.Add(FVector2D(-150.f, 150.f));
		auto Segments = [&](TArray<FVector2D> Sp, TFunctionRef<void(float, float)> Fn)
		{
			Sp.Sort([](const FVector2D& A, const FVector2D& B2) { return A.X < B2.X; });
			float Cur = -Len * 0.5f;
			for (const FVector2D& S : Sp) { if (S.X - Cur > 6.f) Fn(Cur, S.X); Cur = FMath::Max(Cur, S.Y); }
			if (Len * 0.5f - Cur > 6.f) Fn(Cur, Len * 0.5f);
		};
		Segments(DoorSp, [&](float t0, float t1)
		{
			B(MCham, Trim, false, (t0 + t1) * 0.5f, 3.f, 35.f, t1 - t0, 6.f, 70.f);              // plinth
			B(MCube, Trim, false, (t0 + t1) * 0.5f, 4.f, 73.f, t1 - t0, 8.f, 6.f);               // plinth cap
		});
		Segments(BandSp, [&](float t0, float t1) { B(MCube, AccFlat, false, (t0 + t1) * 0.5f, 2.6f, 108.f, t1 - t0, 1.2f, 12.f); }); // painted band
		B(MCham, Trim, false, 0, 7.f, 386.f, Len, 14.f, 28.f);       // cornice
		B(MCham, Roof, false, 0, 13.f, 402.f, Len + 6.f, 26.f, 12.f);     // tile roof lip

		for (float t : Pil)
		{
			B(MCham, Trim, false, t, 4.f, 208.f, 32.f, 8.f, 264.f);
			B(MCham, Trim, false, t, 7.f, 358.f, 42.f, 14.f, 24.f);
		}

		if (bSign)
		{
			const bool bSiteA = SignY < 0.f;
			const FVector Dsite(0, bSiteA ? -1.f : 1.f, 0);
			const float Sg = FVector::DotProduct(Dsite, Tx) > 0.f ? 1.f : -1.f;
			const FVector O = Mid + N * 2.f;
			Glyph(bSiteA ? TEXT('A') : TEXT('B'), O + FVector(0, 0, 260.f), Tx, FVector::ZAxisVector, N, 0.5f);
			const int32 AM = Mat(EOPPaint::Flat, Lk.Acc2, Lk.Acc2, 0.f, 1.f, 1.f, 0.f, 0.f);
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const float W2 = Pass == 0 ? 34.f : 20.f; const float Off = Pass == 0 ? 0.f : 0.5f; const int32 M2 = Pass == 0 ? LetD : AM;
				const FVector OA = O + FVector(0, 0, 145.f);
				Bar(OA, Tx, FVector::ZAxisVector, N, -70.f * Sg, 0, 70.f * Sg, 0, W2, Off, 0.6f, M2);
				Bar(OA, Tx, FVector::ZAxisVector, N, 70.f * Sg, 0, 25.f * Sg, 42.f, W2, Off, 0.6f, M2);
				Bar(OA, Tx, FVector::ZAxisVector, N, 70.f * Sg, 0, 25.f * Sg, -42.f, W2, Off, 0.6f, M2);
			}
		}

		for (const FSlot& Sl : Slots)
		{
			const float t = Sl.t;
			const float F = Sl.F;
			if (F < 0.34f)
			{
				// window with shutters, sill and flower box
				B(MCham, Trim, false, t, 4.f, 311.f, 84.f, 8.f, 108.f);
				B(MCube, Glass, false, t, 8.2f, 311.f, 64.f, 1.6f, 90.f);
				B(MCube, Trim, false, t, 8.5f, 311.f, 4.f, 1.6f, 90.f);
				B(MCube, Trim, false, t, 8.5f, 311.f, 64.f, 1.6f, 4.f);
				B(MCham, Trim, false, t, 9.f, 253.f, 100.f, 18.f, 8.f);
				B(MCube, Acc1, false, t - 61.f, 4.5f, 311.f, 36.f, 5.f, 112.f);
				B(MCube, Acc1, false, t + 61.f, 4.5f, 311.f, 36.f, 5.f, 112.f);
				const int32 Pot = Mat(EOPPaint::Wood, FLinearColor(0.62f, 0.36f, 0.22f), FLinearColor(0.45f, 0.26f, 0.16f), 2.f, 1.f, 1.f, 1.f, 1.f);
				B(MCube, Pot, false, t, 12.f, 241.f, 80.f, 22.f, 16.f);
				const int32 Leaf = Mat(EOPPaint::Flat, FLinearColor(0.28f, 0.62f, 0.30f), FLinearColor(0.3f, 0.6f, 0.3f), 1.f, 1.f, 1.f, 0.f, 0.f);
				const int32 Leaf2 = Mat(EOPPaint::Flat, FLinearColor(0.36f, 0.72f, 0.34f), FLinearColor(0.3f, 0.6f, 0.3f), 2.f, 1.f, 1.f, 0.f, 0.f);
				const int32 Fl = Mat(EOPPaint::Flat, Hs < 0.5f ? FLinearColor(0.95f, 0.35f, 0.45f) : FLinearColor(0.98f, 0.85f, 0.35f), FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f);
				for (int32 k = -1; k <= 1; ++k) { B(MSph, k == 0 ? Leaf2 : Leaf, false, t + k * 26.f, 12.f, 256.f, 30.f, 22.f, 22.f); B(MSph, Fl, false, t + k * 26.f + 6.f, 22.f, 262.f, 7.f, 7.f, 7.f); }
			}
			else if (F < 0.48f)
			{
				// arched door
				B(MCham, Trim, false, t, 2.5f, 118.f, 124.f, 5.f, 236.f);
				const FQuat QC = FRotationMatrix::MakeFromZ(N).ToQuat();
				Put(MCyl, Trim, false, Mid + Tx * t + N * 2.5f + FVector(0, 0, 236.f), QC, FVector(124.f, 124.f, 5.f));
				B(MCube, DoorWood, false, t, 3.f, 112.f, 100.f, 6.f, 224.f);
				Put(MCyl, DoorWood, false, Mid + Tx * t + N * 3.f + FVector(0, 0, 224.f), QC, FVector(100.f, 100.f, 6.f));
				B(MCube, Iron, false, t, 3.3f, 60.f, 100.f, 6.6f, 8.f);
				B(MCube, Iron, false, t, 3.3f, 165.f, 100.f, 6.6f, 8.f);
				B(MSph, Iron, false, t + 34.f, 6.f, 108.f, 4.f, 4.f, 4.f);
			}
			else if (F < 0.60f)
			{
				// door under a striped awning
				B(MCham, Trim, false, t, 2.5f, 112.f, 116.f, 5.f, 224.f);
				B(MCube, DoorWood, false, t, 3.f, 107.f, 94.f, 6.f, 214.f);
				B(MCube, Iron, false, t, 3.3f, 60.f, 94.f, 6.6f, 8.f);
				B(MSph, Iron, false, t + 32.f, 6.f, 105.f, 4.f, 4.f, 4.f);
				const int32 Aw = Mat(EOPPaint::Fabric, Lk.Acc2, Lk.Acc1, 0.f, 1.f, 1.f, 0.f, 0.f);
				const FQuat QA = Q * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-24.f));
				Put(MCube, Aw, true, Mid + Tx * t + N * 46.f + FVector(0, 0, 282.f), QA, FVector(132.f, 96.f, 4.f));
				B(MCube, Aw, true, t, 90.f, 256.f, 132.f, 3.f, 22.f);
			}
			else if (F < 0.72f)
			{
				// barred low window
				B(MCham, Trim, false, t, 3.f, 140.f, 100.f, 6.f, 96.f);
				B(MCube, Glass, false, t, 6.4f, 140.f, 76.f, 1.5f, 72.f);
				for (int32 k = -2; k <= 2; ++k) B(MCube, Iron, false, t + k * 15.f, 7.4f, 140.f, 3.f, 3.f, 76.f);
				B(MCham, Trim, false, t, 5.f, 98.f, 108.f, 10.f, 7.f);
			}
			else if (F < 0.84f)
			{
				// wall lamp over a painted panel
				B(MCube, Iron, false, t, 9.f, 280.f, 6.f, 18.f, 4.f);
				const int32 Lamp = Mat(EOPPaint::Flat, FLinearColor(1.f, 0.82f, 0.45f), FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f, 2.2f);
				Put(MCyl, Lamp, false, Mid + Tx * t + N * 20.f + FVector(0, 0, 268.f), FQuat::Identity, FVector(13.f, 13.f, 22.f));
				B(MCube, AccFlat, false, t, 2.4f, 165.f, 120.f, 0.9f, 110.f);
				B(MCube, Acc2Flat, false, t, 3.0f, 165.f, 104.f, 0.9f, 94.f);
			}
			else
			{
				// sign / mural panel
				B(MCube, Trim, false, t, 2.8f, 168.f, 130.f, 1.6f, 90.f);
				B(MCube, F < 0.92f ? AccFlat : Acc2Flat, false, t, 3.8f, 168.f, 118.f, 1.2f, 78.f);
				Put(MCyl, F < 0.92f ? Acc2Flat : AccFlat, false, Mid + Tx * t + N * 5.f + FVector(0, 0, 168.f), FRotationMatrix::MakeFromZ(N).ToQuat(), FVector(46.f, 46.f, 1.0f));
			}
		}
	}
	// ------------------------------------------------------------ painted letters and arrows on the floor / wall (flat, no collision)
	DecorClass = 0;
	{
		for (int32 Site = 0; Site < 2; ++Site)
		{
			const FVector SC = Map->GetBombsiteCenter(Site);
			Glyph(Site == 0 ? TEXT('A') : TEXT('B'), FVector(SC.X, SC.Y, 1.f), FVector::YAxisVector, FVector::XAxisVector, FVector::ZAxisVector, 1.f);
			Glyph(Site == 0 ? TEXT('A') : TEXT('B'), FVector(2400.f, SC.Y, 255.f), FVector::YAxisVector, FVector::ZAxisVector, -FVector::XAxisVector, 0.85f);
			// arrow on the connector floor pointing at the site
			const float Dir = Site == 0 ? -1.f : 1.f;
			const FVector AO = AOPMap::GetCellCenter(41, Site == 0 ? 17 : 30) + FVector(50.f, 0, 1.f);
			const int32 AM = Mat(EOPPaint::Flat, LookOf(Site == 0 ? 4 : 5).Acc2, FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f);
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const float W2 = Pass == 0 ? 40.f : 24.f; const float Off = Pass == 0 ? 0.f : 0.5f; const int32 M2 = Pass == 0 ? LetD : AM;
				const FVector V(0, Dir, 0), U(1, 0, 0);
				Bar(AO, U, V, FVector::ZAxisVector, 0, -70, 0, 60, W2, Off, 0.6f, M2);
				Bar(AO, U, V, FVector::ZAxisVector, 0, 110, -60, 40, W2, Off, 0.6f, M2);
				Bar(AO, U, V, FVector::ZAxisVector, 0, 110, 60, 40, W2, Off, 0.6f, M2);
			}
		}
	}

	// ------------------------------------------------------------ skyline: simple town beyond the outer walls, hills far away
	DecorClass = 2;
	{
		FRandomStream Rnd(4711);
		const FLinearColor Pale[5] = { {0.96f,0.88f,0.74f}, {0.94f,0.76f,0.62f}, {0.98f,0.93f,0.84f}, {0.86f,0.80f,0.70f}, {0.92f,0.70f,0.58f} };
		const int32 RoofM = Mat(EOPPaint::Fabric, FLinearColor(0.68f, 0.40f, 0.30f), FLinearColor(0.55f, 0.33f, 0.25f), 2.f, 1.f, 1.f, 1.f, 0.f);
		const int32 WinM = Mat(EOPPaint::Glass, FLinearColor(0.12f, 0.22f, 0.30f), FLinearColor(0.30f, 0.55f, 0.70f), 0.f, 1.f, 1.f, 0.f, 0.f);
		const int32 ShutM = Mat(EOPPaint::Flat, FLinearColor(0.16f, 0.52f, 0.56f), FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f);
		const int32 CapM = Mat(EOPPaint::Fabric, FLinearColor(0.14f, 0.52f, 0.58f), FLinearColor(0.1f, 0.4f, 0.46f), 4.f, 1.f, 1.f, 1.f, 0.f);
		int32 Idx = 0;
		for (float X = -9000.f; X <= 9000.f; X += 800.f)
			for (float Y = -8000.f; Y <= 8000.f; Y += 800.f)
			{
				if (FMath::Abs(X) < 3350.f && FMath::Abs(Y) < 2850.f) continue;
				++Idx;
				const float Px = X + Rnd.FRandRange(-220.f, 220.f), Py = Y + Rnd.FRandRange(-220.f, 220.f);
				if (FMath::Abs(Px) < 3250.f && FMath::Abs(Py) < 2750.f) continue;
				const float Wd = Rnd.FRandRange(450.f, 700.f), Dp = Rnd.FRandRange(450.f, 700.f);
				const float Dist = FVector2D(Px, Py).Size();
				const float H = Rnd.FRandRange(800.f, 1500.f) + FMath::Min(Dist - 3500.f, 5000.f) * 0.18f;
				const int32 BM = Mat(EOPPaint::Plaster, Pale[Rnd.RandRange(0, 4)], FLinearColor(0.7f, 0.5f, 0.4f), (float)(Idx % 7), 0.5f, 1.f, 0.f, 0.f);
				Put(MCube, BM, false, FVector(Px, Py, H * 0.5f - 2.f), FQuat::Identity, FVector(Wd, Dp, H));
				Put(MCube, RoofM, false, FVector(Px, Py, H + 12.f), FQuat::Identity, FVector(Wd + 50.f, Dp + 50.f, 24.f));
				if (Dist < 7200.f)
				{
					const bool bX = FMath::Abs(Px) / 3000.f > FMath::Abs(Py) / 2400.f;
					const FVector Nf = bX ? FVector(-FMath::Sign(Px), 0, 0) : FVector(0, -FMath::Sign(Py), 0);
					const float Half = (bX ? Wd : Dp) * 0.5f, Span = (bX ? Dp : Wd);
					const FVector Face = FVector(Px, Py, 0) + Nf * Half;
					const FVector Tg = bX ? FVector(0, 1, 0) : FVector(1, 0, 0);
					const FQuat Rq = FRotationMatrix::MakeFromXZ(Tg, FVector::ZAxisVector).ToQuat();
					for (float Zw = 380.f; Zw < H - 200.f; Zw += 330.f)
						for (float t = -Span * 0.3f; t <= Span * 0.31f; t += Span * 0.3f)
						{
							Put(MCube, WinM, false, Face + Tg * t + FVector(0, 0, Zw) + Nf * 3.f, Rq, FVector(90.f, 6.f, 140.f));
							Put(MCube, ShutM, false, Face + Tg * (t + 70.f) + FVector(0, 0, Zw) + Nf * 3.f, Rq, FVector(40.f, 6.f, 150.f));
							Put(MCube, ShutM, false, Face + Tg * (t - 70.f) + FVector(0, 0, Zw) + Nf * 3.f, Rq, FVector(40.f, 6.f, 150.f));
						}
				}
				if (Idx % 11 == 0)
				{
					// tower with a cone cap
					Put(MCyl, BM, false, FVector(Px + Wd * 0.2f, Py, H + 700.f), FQuat::Identity, FVector(220.f, 220.f, 1400.f));
					Put(MCone, CapM, false, FVector(Px + Wd * 0.2f, Py, H + 1650.f), FQuat::Identity, FVector(300.f, 300.f, 500.f));
				}
				else if (Idx % 7 == 0)
				{
					Put(MSph, CapM, false, FVector(Px, Py, H + 20.f), FQuat::Identity, FVector(FMath::Min(Wd, Dp) * 0.8f, FMath::Min(Wd, Dp) * 0.8f, FMath::Min(Wd, Dp) * 0.8f));
				}
			}
		const int32 HillM = Mat(EOPPaint::Flat, FLinearColor(0.55f, 0.66f, 0.62f), FLinearColor(1, 1, 1), 0.f, 1.f, 1.f, 0.f, 0.f);
		for (int32 i = 0; i < 14; ++i)
		{
			const float Ang = i * (2.f * PI / 14.f) + Rnd.FRandRange(-0.1f, 0.1f), R = Rnd.FRandRange(19000.f, 24000.f);
			Put(MSph, HillM, false, FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, -1200.f), FQuat::Identity, FVector(Rnd.FRandRange(7000.f, 11000.f), Rnd.FRandRange(7000.f, 11000.f), Rnd.FRandRange(4500.f, 7500.f)));
		}
	}


	// ------------------------------------------------------------ flush buckets into instanced meshes
	for (auto& KV : Buckets)
	{
		const int32 Mesh = (int32)(KV.Key & 0xFF), M = (int32)((KV.Key >> 8) & 0xFFFFFF); const bool bShadow = ((KV.Key >> 40) & 1) != 0; const int32 Cls = (int32)((KV.Key >> 41) & 3);
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetStaticMesh(Meshes[Mesh]);
		I->SetMaterial(0, Mats[M]);
		I->SetMobility(EComponentMobility::Static);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->bDisableCollision = true;
		I->SetGenerateOverlapEvents(false);
		I->SetCastShadow(bShadow);
		I->SetCanEverAffectNavigation(false);
		I->bFillCollisionUnderneathForNavmesh = false;
		I->SetupAttachment(Root);
		I->RegisterComponent();
		I->AddInstances(KV.Value, false, true, false);
		Keep.Add(I);
		if (Cls == 1) DecorDetail.Add(I); else if (Cls == 2) DecorSky.Add(I);
	}
	OPApplyWorld(GetWorld());
}

int32 AOPEnv::CountVisibleDecor() const
{
	int32 N = 0;
	for (const UPrimitiveComponent* C : DecorDetail) if (C && C->IsVisible()) ++N;
	for (const UPrimitiveComponent* C : DecorSky) if (C && C->IsVisible()) ++N;
	return N;
}

void AOPEnv::SetDecorLevel(int32 Level)
{
	// 2 full, 1 no facade details, 0 also no skyline. Gameplay geometry (floor, crates, wall skin) is never touched.
	for (UPrimitiveComponent* C : DecorDetail) if (C) C->SetVisibility(Level >= 2);
	for (UPrimitiveComponent* C : DecorSky) if (C) C->SetVisibility(Level >= 1);
}
void AOPEnv::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPPerf"))) TickPerf(DeltaSeconds);
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTour"))) TickTour(DeltaSeconds);
#endif
}

#if !UE_BUILD_SHIPPING
void AOPEnv::TickPerf(float Dt)
{
	if (bPerfDone) return;
	const double Now = FPlatformTime::Seconds();
	if (PerfStart == 0) { PerfStart = Now; if (GEngine) GEngine->Exec(GetWorld(), TEXT("stat unit")); }
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { PerfStart = Now; return; }
	if (Now - PerfStart < 15.0) return; // warm up: shaders, spawn
	Dts.Add(Dt * 1000.f);
	if (GEngine && GEngine->GameViewport) { if (const FStatUnitData* D = GEngine->GameViewport->GetStatUnitData()) Gpus.Add(D->RawGPUFrameTime[0]); }
	if (Now - PerfStart > 25.0)
	{
		bPerfDone = true;
		float GMedian = 0, Med1 = 0;
		auto Stat = [&GMedian](TArray<float>& A, float& Avg, float& Min, float& P95)
		{
			A.Sort(); GMedian = A.Num() ? A[A.Num() / 2] : 0.f; Avg = 0; for (float V : A) Avg += V; Avg /= FMath::Max(1, A.Num()); Min = A.Num() ? A[0] : 0; P95 = A.Num() ? A[(int32)(A.Num() * 0.95f)] : 0;
		};
		float A1, M1, P1, A2, M2, P2; Stat(Dts, A1, M1, P1); Med1 = GMedian; Stat(Gpus, A2, M2, P2);
		UE_LOG(LogTemp, Display, TEXT("OPPERF frames %d  frame dt ms avg %.2f med %.2f min %.2f p95 %.2f | gpu ms avg %.2f med %.2f min %.2f p95 %.2f"), Dts.Num(), A1, Med1, M1, P1, A2, GMedian, M2, P2);
	}
}

void AOPEnv::TickTour(float Dt)
{
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || !Map) return;
	struct FView { float X, Y, Yaw, Pitch; const TCHAR* Name; };
	static const FView Views[] = {
		{ 4.5f, 23.5f, 0.f, -2.f, TEXT("spawnT") },
		{ 55.f, 23.5f, 180.f, -2.f, TEXT("spawnD") },
		{ 39.5f, 11.f, -14.f, -3.f, TEXT("siteA") },
		{ 39.5f, 36.f, 14.f, -3.f, TEXT("siteB") },
		{ 14.f, 23.5f, 0.f, -2.f, TEXT("mid") },
		{ 14.f, 7.5f, 0.f, -2.f, TEXT("lane") },
		{ 41.5f, 21.f, -90.f, -2.f, TEXT("connector") },
		{ 33.f, 23.5f, -90.f, -2.f, TEXT("wall") },
	};
	constexpr int32 N = UE_ARRAY_COUNT(Views);
	if (!bTourInit)
	{
		if (W->GetTimeSeconds() < 4.f) return;
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return; // wait for first-run shader compiles
		bTourInit = true;
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
		TourCam = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (ACameraActor* C = Cast<ACameraActor>(TourCam)) { C->GetCameraComponent()->SetFieldOfView(100.f); C->GetCameraComponent()->bConstrainAspectRatio = false; }
		PC->SetViewTarget(TourCam);
		if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
		TourStep = 0; TourWait = 0;
	}
	if (TourStep >= N) { if (TourWait++ > 5) FPlatformMisc::RequestExit(false); return; }
	const FView& V = Views[TourStep];
	PC->SetViewTarget(TourCam);
	if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
	FVector L = AOPMap::GetCellCenter(FMath::FloorToInt(V.X), FMath::FloorToInt(V.Y));
	L.X += (V.X - FMath::FloorToInt(V.X) - 0.5f) * AOPMap::Cell; L.Y += (V.Y - FMath::FloorToInt(V.Y) - 0.5f) * AOPMap::Cell; L.Z = 165.f;
	TourCam->SetActorLocationAndRotation(L, FRotator(V.Pitch, V.Yaw, 0.f));
	if (TourWait == 0 && FString(V.Name) == TEXT("wall") && W->GetNetMode() != NM_Client)
	{
		AOPBreakable* Best = nullptr; float BD = 1e9;
		for (AOPBreakable* B : Map->GetBreakables()) if (B) { const float D = FVector::Dist2D(B->GetActorLocation(), FVector(L.X, L.Y - 400.f, 0)); if (D < BD) { BD = D; Best = B; } }
		if (Best) { const FVector C = Best->GetActorLocation(); Best->ServerBreak(C + FVector(60, 0, 100), 70.f); Best->ServerBreak(C + FVector(-100, 0, 40), 45.f); }
	}
	++TourWait;
	if (TourWait == 40)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/tour_%d.png"), TourStep), false, false);
		UE_LOG(LogTemp, Display, TEXT("OPTEST tour %d %s"), TourStep, V.Name);
	}
	if (TourWait > 52) { ++TourStep; TourWait = 0; }
}
#endif
