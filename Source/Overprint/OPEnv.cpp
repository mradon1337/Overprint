#include "OPEnv.h"
#include "OPSettings.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPKitNature.h"
#include "OPVisuals.h"
#include "OPKit.h"
#include "OPLight.h"
#include "OPDress.h"
#include "OPDressNature.h"
#include "OPLanterns.h"
#include "OPGrenade.h"
#include "OPFx.h"
#include "EngineUtils.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "OPCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RHIStats.h"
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
			{ {0.56f,0.52f,0.70f}, {0.36f,0.34f,0.50f}, {0.56f,0.52f,0.70f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.50f,0.50f,0.62f}, {0.42f,0.43f,0.56f}, EOPPaint::Plaster, 1.f },
			{ {0.48f,0.54f,0.72f}, {0.36f,0.34f,0.50f}, {0.48f,0.54f,0.72f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.50f,0.50f,0.62f}, {0.42f,0.43f,0.56f}, EOPPaint::Plaster, 1.f },
			{ {0.52f,0.50f,0.68f}, {0.36f,0.34f,0.50f}, {0.52f,0.50f,0.68f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.52f,0.52f,0.64f}, {0.44f,0.45f,0.58f}, EOPPaint::Plaster, 1.f },
			{ {0.46f,0.58f,0.62f}, {0.36f,0.34f,0.50f}, {0.46f,0.58f,0.62f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.48f,0.48f,0.60f}, {0.40f,0.41f,0.54f}, EOPPaint::Plaster, 1.f },
			{ {0.58f,0.52f,0.66f}, {0.36f,0.34f,0.50f}, {0.58f,0.52f,0.66f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.52f,0.52f,0.66f}, {0.44f,0.46f,0.60f}, EOPPaint::Plaster, 1.f },
			{ {0.42f,0.54f,0.66f}, {0.36f,0.34f,0.50f}, {0.42f,0.54f,0.66f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.50f,0.52f,0.66f}, {0.42f,0.44f,0.58f}, EOPPaint::Plaster, 1.f },
			{ {0.54f,0.50f,0.60f}, {0.36f,0.34f,0.50f}, {0.54f,0.50f,0.60f}, {0.66f,0.63f,0.74f}, {0.36f,0.30f,0.36f}, {0.14f,0.44f,0.48f}, {0.94f,0.68f,0.26f}, {0.46f,0.46f,0.56f}, {0.40f,0.40f,0.50f}, EOPPaint::Stone, 1.f },
		};
		return L[FMath::Clamp(A, 0, 6)];
	}

	// zone ids from the layout -> look index (0 attack spawn, 1 defence, 2 lanes, 3 side/lobby, 4 site A, 5 site B, 6 stone: mid)
	int32 LookOfZone(int32 Z)
	{
		static const int32 ZoneLook[13] = { 0, 1, 3, 2, 4, 3, 2, 5, 6, 1, 3, 3, 2 };
		return ZoneLook[FMath::Clamp(Z, 0, 12)];
	}

	float HashF(uint32 A, uint32 B = 0, uint32 C = 0)
	{
		uint32 H = A * 73856093u ^ B * 19349663u ^ C * 83492791u; H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return (H & 0xFFFFFF) / 16777216.f;
	}
}

int32 AOPEnv::AreaOf(int32 X, int32 Y) const { return LookOfZone(Map ? Map->GetZone(X, Y) : 0); }

void AOPEnv::Prepare(AOPMap* InMap)
{
	Map = InMap;
	Map->EnsureGrid();
	BuildAOTexture();
	BuildLighting();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPKitShow"))) OPKitShowStart(GetWorld());
#endif
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTour")) || FParse::Param(FCommandLine::Get(), TEXT("OPPerf"))) SetActorTickEnabled(true);
#endif
}

void AOPEnv::BuildAOTexture()
{
	constexpr int32 TW = AOPMap::GW * 4, TH = AOPMap::GH * 4; // 25 cm per texel over the whole map
	UTexture2D* T = UTexture2D::CreateTransient(TW, TH, PF_B8G8R8A8);
	if (!T) return;
	T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp;
	T->LODGroup = TEXTUREGROUP_Pixels2D;
	uint8* Data = (uint8*)T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	auto Solid = [this](int32 X, int32 Y) { const char C = Map->GetCell(X, Y); return C == '#' || C == 'c' || C == 'C' || C == 'w' || C == 'k'; };
	for (int32 j = 0; j < TH; ++j)
		for (int32 i = 0; i < TW; ++i)
		{
			const float WX = -AOPMap::WorldHalfX() + (i + 0.5f) * 25.f, WY = -AOPMap::WorldHalfY() + (j + 0.5f) * 25.f;
			const int32 CX = FMath::FloorToInt(WX / AOPMap::Cell + AOPMap::GW * 0.5f), CY = FMath::FloorToInt(WY / AOPMap::Cell + AOPMap::GH * 0.5f);
			float D = 200.f;
			for (int32 dy = -3; dy <= 3; ++dy)
				for (int32 dx = -3; dx <= 3; ++dx)
				{
					if (!Solid(CX + dx, CY + dy)) continue;
					const float MinX = (CX + dx - AOPMap::GW / 2) * AOPMap::Cell, MinY = (CY + dy - AOPMap::GH / 2) * AOPMap::Cell;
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
	// the moon: cool, low enough for long shadows and to stand in the sky over the rooftops; cascaded shadows fitted to the map
	const FRotator SunRot(-30.f, 188.f, 0.f); SunLux = 1.15f;
	const FLinearColor MoonColor(0.50f, 0.62f, 1.0f);
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetWorldRotation(SunRot);
	Sun->SetIntensity(SunLux);
	Sun->SetLightColor(MoonColor);
	Sun->SetCastShadows(true);
	Sun->DynamicShadowDistanceMovableLight = 6000.f;
	Sun->DynamicShadowCascades = 3;
	Sun->CascadeDistributionExponent = 3.2f;
	Sun->CascadeTransitionFraction = 0.12f;
	Sun->ShadowDistanceFadeoutFraction = 0.2f;
	Sun->LightSourceAngle = 1.2f;
	SunComp = Sun;
	Sun->RegisterComponent();
	Keep.Add(Sun);

	// sky dome
	UStaticMeshComponent* Dome = NewObject<UStaticMeshComponent>(this, TEXT("SkyDome"));
	Dome->SetStaticMesh(OPSphere());
	Dome->SetMobility(EComponentMobility::Static);
	Dome->SetupAttachment(Root);
	Dome->SetWorldScale3D(FVector(2400.f));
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
	PendingLightBake = [this, SunRot, MoonColor]()
	{
	if (UOPLightSubsystem* LS = UOPLightSubsystem::Get(GetWorld()))
	{
		FOPLightParams LP;
		LP.ToSun = -SunRot.Vector();
		LP.SunRadiometry = MoonColor * SunLux;
		LP.SkyZenith = FLinearColor(0.078f, 0.092f, 0.168f); LP.SkyHorizon = FLinearColor(0.135f, 0.120f, 0.215f); LP.Gain = 1.5f; LP.EndFill = 0.3f;
		OPLanterns::Lamps(Map, LP.Lamps);
		FParse::Value(FCommandLine::Get(), TEXT("-OPLSunBounce="), LP.SunBounce); FParse::Value(FCommandLine::Get(), TEXT("-OPLSat="), LP.AlbedoSat); FParse::Value(FCommandLine::Get(), TEXT("-OPLAlbMax="), LP.AlbedoMax);
		FParse::Value(FCommandLine::Get(), TEXT("-OPLEndFill="), LP.EndFill); FParse::Value(FCommandLine::Get(), TEXT("-OPLRays="), LP.Rays); FParse::Value(FCommandLine::Get(), TEXT("-OPLBounces="), LP.Bounces);
		AOPMap* M = Map;
		LS->Build(M, LP, [this, M](int32 X, int32 Y, EOPSurf K) -> FLinearColor
		{
			const FLook& Lk = LookOf(AreaOf(X, Y));
			{ FLinearColor DW, DF; if ((K == EOPSurf::Floor || K == EOPSurf::Wall) && OPDress::AreaAlbedo(M->AreaKeyById(M->AreaId(X, Y)), DW, DF) && K == EOPSurf::Floor) return DF; }
			switch (K)
			{
			case EOPSurf::Floor: return (Lk.FloorA + Lk.FloorB) * 0.5f;
			case EOPSurf::Crate: return FLinearColor(0.52f, 0.38f, 0.32f);
			case EOPSurf::Breakable: return OPColor::Breakable;
			default:
			{
				FLinearColor Acc(0, 0, 0, 0); int32 N = 0;
				static const int32 D[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
				for (auto& d : D) { if (M->GetCell(X + d[0], Y + d[1]) != '#') { Acc += LookOf(AreaOf(X + d[0], Y + d[1])).Wall; ++N; } }
				{ FLinearColor DW, DF; for (auto& d : D) if (M->GetCell(X + d[0], Y + d[1]) != '#' && OPDress::AreaAlbedo(M->AreaKeyById(M->AreaId(X + d[0], Y + d[1])), DW, DF)) return DW; }
				return N ? Acc * (1.f / N) : Lk.Wall;
			}
			}
		});
	}
	};

	// night haze: thin blue air towards the far end of the map and the town
	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this, TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.0045f);
	Fog->SetFogHeightFalloff(0.08f);
	Fog->SetFogInscatteringColor(FLinearColor(0.032f, 0.044f, 0.110f));
	Fog->SetStartDistance(1800.f);
	Fog->SetFogMaxOpacity(0.6f);
	Fog->SetFogCutoffDistance(30000.f);
	Fog->SetVolumetricFog(false);
	Fog->SetDirectionalInscatteringColor(FLinearColor(0.075f, 0.110f, 0.230f)); Fog->SetDirectionalInscatteringExponent(8.f); Fog->SetDirectionalInscatteringStartDistance(1500.f);
	Fog->RegisterComponent();
	Keep.Add(Fog);

	// same look for every camera (menu, spectator, tour)
	APostProcessVolume* PPV = GetWorld()->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (PPV) { PPV->bUnbound = true; PPV->BlendWeight = 1.f; PPVol = PPV; }
	RefreshLook();
}

void AOPEnv::RefreshLook()
{
	const int32 Lv = OPLookLevel();
	if (PPVol) OPApplyLook(PPVol->Settings);
	// "Efekty obrazu" low: no mirrored lantern light on the wet paving (LightParams.z, read by the paving material)
	if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Light/MPC_OPLight.MPC_OPLight"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		if (UMaterialParameterCollectionInstance* I = GetWorld()->GetParameterCollectionInstance(C))
		{
			FLinearColor V(1.f, 1.f, 1.f, 0.f); I->GetVectorParameterValue(TEXT("LightParams"), V);
			V.B = Lv >= 1 ? 1.f : 0.f; I->SetVectorParameterValue(TEXT("LightParams"), V);
		}
}

void AOPEnv::Decorate()
{
	UWorld* W = GetWorld();
	if (!W || !Map) return;
	const bool bSky = true; (void)bSky;
	const bool bDressed = OPDress::Build(this, Root, Map);   // town dressing (OPDress.cpp): replaces the simple crates and site letters below
	if (PendingLightBake) { PendingLightBake(); PendingLightBake = nullptr; }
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

	// ------------------------------------------------------------ floors, ramps and walls from the map's block list
	for (const FOPMapBlock& Bk : Map->GetBlocks())
	{
		const int32 Area = LookOfZone(Bk.Zone);
		const FLook& L = LookOf(Area);
		if (Bk.Kind == 2)
		{
			const int32 WM = Mat(L.WallStyle, L.Wall, L.Worn, Area * 3.f, 0.5f, 1.f, 0.f, 0.f);
			Put(MCube, WM, true, Bk.Center, Bk.Rot, Bk.Size);
		}
		else
		{
			const int32 FM = Mat(EOPPaint::Tile, L.FloorA, L.FloorB, Area * 1.f, 1.f, L.FloorScale, 0.f, 0.f);
			Put(MCube, FM, false, Bk.Center, Bk.Rot, Bk.Size);
		}
	}

	// ------------------------------------------------------------ crates
	if (!bDressed)
	{
		const FLinearColor WoodA(0.82f, 0.58f, 0.34f), WoodB(0.60f, 0.38f, 0.22f), Dark(0.38f, 0.24f, 0.15f);
		for (int32 y = 0; y < AOPMap::GH; ++y)
			for (int32 x = 0; x < AOPMap::GW; ++x)
			{
				const char Ch = Map->GetCell(x, y);
				if (Ch != 'c' && Ch != 'C' && Ch != 'F') continue;
				const FVector C = Map->CellCenter(x, y);
				if (Ch == 'F')
				{
					const int32 St = Mat(EOPPaint::Stone, FLinearColor(0.80f, 0.74f, 0.62f), FLinearColor(0.55f, 0.48f, 0.40f), 11.f, 1.f, 1.f, 0.f, 1.f);
					Put(MCham, St, true, C + FVector(0, 0, 60.f), FQuat::Identity, FVector(100.f, 100.f, 120.f));
					continue;
				}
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

	// stage 1 is a blockout: no facade details yet (OPMapLayout zones carry the data for stage 2)
	// ------------------------------------------------------------ painted letters on the site floors (flat, no collision)
	DecorClass = 0;
	for (int32 Site = 0; Site < 2 && !bDressed; ++Site)
	{
		const FVector SC = Map->GetBombsiteCenter(Site);
		Glyph(Site == 0 ? TEXT('A') : TEXT('B'), FVector(SC.X, SC.Y, SC.Z + 1.f), FVector::YAxisVector, FVector::XAxisVector, FVector::ZAxisVector, 1.f);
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
	if (!bDressed) OPDressNature::Build(this, Root, Map);   // dressed maps get it from OPDress::Build
	OPLanterns::Build(this, Root, Map);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPNatureShow")))   // dev scene of the nature kit, far above the map (see OPKitNature.cpp)
	{
		SetDecorLevel(0);
		if (AOPNatureShow* NS = GetWorld()->SpawnActor<AOPNatureShow>()) NS->Begin();
	}
#endif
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
	OPDress::SetDetailLevel(Level);
	OPDressNature::SetDetailLevel(Level);
}
void AOPEnv::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPPerf"))) TickPerf(DeltaSeconds);
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTour"))) TickTour(DeltaSeconds);
	if (Map && FParse::Param(FCommandLine::Get(), TEXT("OPBreakTest")) && GetWorld() && GetWorld()->GetTimeSeconds() > 12.f && !bBreakTested)
	{
		bBreakTested = true;   // dev: blast a few breakable walls to time the local light re-bake
		int32 N = 0;
		for (AOPBreakable* B : Map->GetBreakables()) { if (B && N < 6 && N++ % 2 == 0) B->ServerBreak(B->GetActorLocation(), 160.f); }
	}
#endif
}

#if !UE_BUILD_SHIPPING
namespace
{
	/** Layout cameras plus the fixed eye-height views of OPDress (same list for -OPTour and -OPPerfCam). */
	const TArray<FOPMapCam>& TourViews(AOPMap* Map)
	{
		static TArray<FOPMapCam> V;
		if (V.Num() == 0 && Map) { V = Map->GetCams(); OPDress::AppendTourViews(Map, V);
		{
			FString Only; if (FParse::Value(FCommandLine::Get(), TEXT("OPTourOnly="), Only))   // -OPTourOnly=s1_+s2_ keeps only the views whose name contains one of the parts
			{
				TArray<FString> Parts; Only.ParseIntoArray(Parts, TEXT("+"));
				V.RemoveAll([&](const FOPMapCam& C) { for (const FString& P : Parts) if (C.Name.ToString().Contains(P)) return false; return true; });
			}
		}
		}
		return V;
	}
}

void AOPEnv::TickPerf(float Dt)
{
	if (bPerfDone) return;
	// -OPPerfCam=<view name part>: measure from one fixed tour view (A-B comparisons of the town dressing)
	FString CamArg;
	if (Map && FParse::Value(FCommandLine::Get(), TEXT("OPPerfCam="), CamArg))
	{
		UWorld* W = GetWorld(); APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (PC && W->GetTimeSeconds() > 4.f)
		{
			if (!TourCam) { FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; TourCam = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P); if (ACameraActor* C = Cast<ACameraActor>(TourCam)) { C->GetCameraComponent()->SetFieldOfView(100.f); C->GetCameraComponent()->bConstrainAspectRatio = false; } }
			for (const FOPMapCam& V : TourViews(Map)) if (V.Name.ToString().Contains(CamArg)) { TourCam->SetActorLocationAndRotation(V.Loc, V.Rot); break; }
			if (CamArg == TEXT("brk1m"))   // worst case of the breakable walls: one fills the screen from arm's length
				for (AOPBreakable* B : Map->GetBreakables())
				{
					if (!B || FMath::Max(B->GetSize().X, B->GetSize().Y) < 300.f) continue;
					const FVector At = B->GetActorLocation(), N = B->GetSize().X < B->GetSize().Y ? FVector(1, 0, 0) : FVector(0, 1, 0);
					const FVector Eye = FVector(At.X, At.Y, At.Z - B->GetSize().Z * 0.5f + 165.f) + N * 112.f;
					TourCam->SetActorLocationAndRotation(Eye, (-N).Rotation()); break;
				}
			PC->SetViewTarget(TourCam); if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
		}
	}
	const double Now = FPlatformTime::Seconds();
	if (PerfStart == 0) { PerfStart = Now; if (GEngine) GEngine->Exec(GetWorld(), TEXT("stat unit")); }
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { PerfStart = Now; return; }
	if (Now - PerfStart < 15.0) return; // warm up: shaders, spawn
	Dts.Add(Dt * 1000.f); Calls.Add((float)GNumDrawCallsRHI[0]);
	if (GEngine && GEngine->GameViewport) { if (const FStatUnitData* D = GEngine->GameViewport->GetStatUnitData()) { Gpus.Add(D->RawGPUFrameTime[0]); Gts.Add(D->RawGameThreadTime); } }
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
		float A3, M3, P3, A4, M4, P4; const float GpuMed = GMedian; Stat(Calls, A3, M3, P3); const float CallMed = GMedian; Stat(Gts, A4, M4, P4);
		UE_LOG(LogTemp, Display, TEXT("OPPERF2 game ms median %.2f | draw calls median %.0f max %.0f | gpu median %.2f"), GMedian, CallMed, Calls.Num() ? Calls.Last() : 0.f, GpuMed);
	}
}

/** Camera with a clear 16 m line, two characters at about 15 m: one spot in the sun, one in shade (sun direction of the present look, so all styles share the view). */
bool AOPEnv::MakeTeamsView(FOPMapCam& Out)
{
	UWorld* W = GetWorld();
	const FVector ToSun = -FRotator(-50.f, 35.f, 0.f).Vector();
	auto Free = [&](const FVector& P, float Z) { int32 X, Y; if (!Map->WorldToCell(P, X, Y)) return false; const char C = Map->GetCell(X, Y); return (C == '.' || C == 'A' || C == 'B') && FMath::Abs(Map->FloorZ(X, Y) - Z) < 1.f; };
	auto Lit = [&](const FVector& P) { FHitResult H; FCollisionQueryParams Q; return !W->LineTraceSingleByChannel(H, P + FVector(0, 0, 120.f), P + FVector(0, 0, 120.f) + ToSun * 4000.f, ECC_Visibility, Q); };
	const FVector Site = Map->GetBombsiteCenter(0);
	float Dist = 1400.f; FParse::Value(FCommandLine::Get(), TEXT("OPTeamDist="), Dist); Dist = FMath::Clamp(Dist, 400.f, 3500.f);
	const int32 Run = FMath::CeilToInt(Dist / 100.f) + 1;
	float Best = TNumericLimits<float>::Max(); FVector BP, BD, BL, BR; bool bOk = false;
	for (int32 y = 3; y < AOPMap::GH - 3; ++y) for (int32 x = 3; x < AOPMap::GW - 3; ++x)
	{
		const FVector P = Map->CellCenter(x, y);
		if (!Free(P, P.Z)) continue;
		const float Score = FVector::Dist2D(P, Site);
		if (Score >= Best) continue;
		static const FVector Ds[4] = { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0) };
		for (const FVector& D : Ds)
		{
			const FVector S(-D.Y, D.X, 0.f);
			bool bFree = true;
			for (int32 d = 0; d <= Run && bFree; ++d) for (int32 k = -1; k <= 1 && bFree; ++k) if (k == 0 || Dist <= 1400.f) bFree = Free(P + D * (d * 100.f) + S * (k * 130.f), P.Z);
			if (!bFree) continue;
			const FVector L = P + D * Dist - S * 75.f, R = P + D * (Dist + 100.f) + S * 95.f;
			if (Lit(L) == Lit(R)) continue;
		// props are not in the grid: both figures must really be in sight, head, chest and knees
		const FVector Eye = P + FVector(0, 0, 165.f);
		auto Seen = [&](const FVector& Q) { for (float Z : { 40.f, 120.f, 170.f }) for (float K : { -65.f, -30.f, 30.f, 65.f }) { FHitResult H; if (W->LineTraceSingleByChannel(H, Eye, Q + S * K + FVector(0, 0, Z), ECC_Visibility)) return false; } return true; };
		if (!Seen(L) || !Seen(R)) continue;
			Best = Score; BP = P; BD = D; BL = L; BR = R; bOk = true;
		}
	}
	if (!bOk) { UE_LOG(LogTemp, Warning, TEXT("OPSTYLE no team view found")); return false; }
	const bool bLeftLit = Lit(BL);
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector P = (i == 0 ? BL : BR) + FVector(0, 0, 90.f);
		const FRotator Rot = (-BD).Rotation() + FRotator(0.f, i == 0 ? 25.f : -20.f, 0.f);
		const FTransform T(Rot, P);
		AOPCharacter* D = W->SpawnActorDeferred<AOPCharacter>(AOPCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!D) continue;
		D->AutoPossessAI = EAutoPossessAI::Disabled; D->bUseControllerRotationYaw = false; D->Dbg.bOn = true; D->Dbg.bEnemy = i == 0; D->Dbg.W = EOPWeaponId::HeavyRifle;
		D->FinishSpawning(T); D->SetActorRotation(Rot);
	}
	Out.Name = TEXT("v_teams"); Out.Loc = BP + FVector(0, 0, 165.f); Out.Rot = BD.Rotation() + FRotator(-3.f, 0.f, 0.f);
	UE_LOG(LogTemp, Display, TEXT("OPSTYLE teams view at (%.0f,%.0f): enemy %s, ally %s"), BP.X, BP.Y, bLeftLit ? TEXT("sun") : TEXT("shade"), bLeftLit ? TEXT("shade") : TEXT("sun"));
	return true;
}

void AOPEnv::TickTour(float Dt)
{
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || !Map) return;
	// -OPShots="name,X,Y,Z,Yaw,Pitch;..." (dev): own cameras; X / Y in map cells (continuous), Z cm above that cell's floor. Names starting with "eye" use the player pawn, so the weapon is in view.
	static TArray<FOPMapCam> Shots; static bool bShots = false;
	if (!bShots)
	{
		bShots = true; FString Spec; FParse::Value(FCommandLine::Get(), TEXT("OPShots="), Spec, false);
		TArray<FString> Items; Spec.ParseIntoArray(Items, TEXT(";"));
		for (const FString& It : Items)
		{
			TArray<FString> P; It.ParseIntoArray(P, TEXT(",")); if (P.Num() < 6) continue;
			const float X = FCString::Atof(*P[1]), Y = FCString::Atof(*P[2]);
			FOPMapCam C; C.Name = FName(*P[0]);
			C.Loc = FVector((X - AOPMap::GW * 0.5f) * 100.f, (Y - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ((int32)X, (int32)Y) + FCString::Atof(*P[3]));
			C.Rot = FRotator(FCString::Atof(*P[5]), FCString::Atof(*P[4]), 0.f); Shots.Add(C);
		}
	}
	static TArray<FOPMapCam> Pick;
	FString Want; FParse::Value(FCommandLine::Get(), TEXT("OPViews="), Want, false);
	if (bTourInit && Pick.Num() == 0 && !Want.IsEmpty())
	{
		TArray<FString> Names; Want.ParseIntoArray(Names, TEXT(","));
		for (const FString& Nm : Names)
		{
			if (Nm == TEXT("v_teams")) { FOPMapCam C; C.Name = TEXT("v_teams"); Pick.Add(C); continue; }
			for (const FOPMapCam& V : TourViews(Map)) if (V.Name.ToString() == Nm) { Pick.Add(V); break; }
		}
	}
	const TArray<FOPMapCam>& Views = Shots.Num() ? Shots : (Want.IsEmpty() || !bTourInit ? TourViews(Map) : Pick);
	const int32 N = Views.Num();
	// -OPDummies="x,y,e|a,yaw;..." (dev): standing figures for readability pictures, cells like -OPShots
	static bool bDummies = false;
	if (!bDummies && W->GetTimeSeconds() > 3.f)
	{
		bDummies = true; FString Spec; FParse::Value(FCommandLine::Get(), TEXT("OPDummies="), Spec, false);
		TArray<FString> Items; Spec.ParseIntoArray(Items, TEXT(";"));
		for (const FString& It : Items)
		{
			TArray<FString> P; It.ParseIntoArray(P, TEXT(",")); if (P.Num() < 4) continue;
			const float X = FCString::Atof(*P[0]), Y = FCString::Atof(*P[1]);
			const FRotator Rot(0.f, FCString::Atof(*P[3]), 0.f);
			const FTransform T(Rot, FVector((X - AOPMap::GW * 0.5f) * 100.f, (Y - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ((int32)X, (int32)Y) + 90.f));
			AOPCharacter* D = W->SpawnActorDeferred<AOPCharacter>(AOPCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!D) continue;
			D->AutoPossessAI = EAutoPossessAI::Disabled; D->bUseControllerRotationYaw = false; D->Dbg.bOn = true; D->Dbg.bEnemy = P[2] == TEXT("e"); D->Dbg.W = EOPWeaponId::HeavyRifle;
			D->FinishSpawning(T); D->SetActorRotation(Rot);
		}
	}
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
		return;
	}
	if (TourStep >= N) { if (TourWait++ > 5) FPlatformMisc::RequestExit(false); return; }
	if (TourWait == 0 && Views[TourStep].Name == TEXT("v_teams") && Pick.IsValidIndex(TourStep))
	{
		FOPMapCam C; if (MakeTeamsView(C)) Pick[TourStep] = C;
		TourWait = -60;   // the figures need a moment to stand and their shaders to be ready
	}
	FOPMapCam V = Views[TourStep];
	// dev pictures of the smoke border: "smk_<cm inside, negative = outside>_<yaw off>" puts the camera that far from the edge of a full smoke 6 m ahead
	if (V.Name.ToString().Contains(TEXT("smk")))
	{
		static TWeakObjectPtr<AOPSmoke> Test;
		const FVector Fwd = FRotator(0.f, V.Rot.Yaw, 0.f).Vector();
		if (TourWait == 0)
		{
			for (TActorIterator<AOPSmoke> It(W); It; ++It) It->Destroy();
			Test = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), FVector(V.Loc.X, V.Loc.Y, V.Loc.Z - 165.f) + Fwd * 600.f, FRotator::ZeroRotator);
			if (Test.IsValid()) Test->ForceFullGrowthForTest();
		}
		if (Test.IsValid())
		{
			TArray<FString> Part; V.Name.ToString().ParseIntoArray(Part, TEXT("_"));
			const float Off = Part.Num() > 1 ? FCString::Atof(*Part[1]) : 0.f, YawOff = Part.Num() > 2 ? FCString::Atof(*Part[2]) : 0.f;
			float T = 0.f; while (T < 700.f && !Test->ContainsPoint(V.Loc + Fwd * T)) T += 0.5f;
			V.Loc += Fwd * (T + Off);
			V.Rot.Yaw += YawOff;
		}
	}
	PC->SetViewTarget(TourCam);
	if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
	TourCam->SetActorLocationAndRotation(V.Loc, V.Rot);
	if (APawn* Pw = PC->GetPawn(); Pw && V.Name.ToString().StartsWith(TEXT("eye")))
	{
		if (TourWait < 8) Pw->TeleportTo(V.Loc - FVector(0, 0, 75.f), FRotator(0.f, V.Rot.Yaw, 0.f), false, true);
		PC->SetControlRotation(V.Rot); PC->SetViewTarget(Pw);
		// dev pictures: "muzzle" / "flash" in the name fire those effects right before the shot
		if (V.Name.ToString().Contains(TEXT("muzzle")) && TourWait >= 36) for (TActorIterator<AOPCharacter> It(W); It; ++It) It->OnShotVisual();
		if (V.Name.ToString().Contains(TEXT("smoke")) && TourWait == 4)
			if (AOPSmoke* Sm = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), FVector(V.Loc.X, V.Loc.Y, V.Loc.Z - 165.f) + FRotator(0.f, V.Rot.Yaw, 0.f).Vector() * 650.f, FRotator::ZeroRotator)) Sm->ForceFullGrowthForTest();
		if (V.Name.ToString().Contains(TEXT("flash")) && TourWait == 38) OPFx::FlashPop(W, V.Loc + V.Rot.Vector() * 600.f);
		if (V.Name.ToString().Contains(TEXT("impact")) && TourWait == 39)
			for (int32 i = 0; i < 5; ++i)
			{
				const FVector Dir = (V.Rot + FRotator(-4.f - i, -14.f + 7.f * i, 0.f)).Vector(); FHitResult H;
				if (!W->LineTraceSingleByChannel(H, V.Loc, V.Loc + Dir * 5000.f, ECC_Visibility)) continue;
				OPFx::Tracer(W, V.Loc + V.Rot.RotateVector(FVector(60.f, 25.f, -20.f)), H.ImpactPoint, true, EOPWeaponId(0));
				OPFx::Impact(W, H.ImpactPoint, H.ImpactNormal, EOPSurface(0), EOPWeaponId(0));
			}
	}
	++TourWait;
	if (TourWait == 0) ++TourWait;
	// -OPTourClean: no characters in the pictures and in the draw call figures (bots walking past change them by more than a hundred)
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTourClean"))) for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It) It->SetActorHiddenInGame(true);
	{	// draw calls of every tour view (median of frames 24..39 standing still), for before / after comparisons
		static TArray<int32> Tc;
		if (TourWait >= 24 && TourWait < 40) Tc.Add(GNumDrawCallsRHI[0]);
		if (TourWait == 39 && Tc.Num()) { Tc.Sort(); UE_LOG(LogTemp, Display, TEXT("OPTOURCALLS %02d %s %d"), TourStep, *V.Name.ToString(), Tc[Tc.Num() / 2]); Tc.Reset(); }
	}
	if (TourWait == 40)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/tour_%02d_%s.png"), TourStep, *V.Name.ToString()), false, false);
		UE_LOG(LogTemp, Display, TEXT("OPTEST tour %d %s"), TourStep, *V.Name.ToString());
	}
	if (TourWait > 52) { ++TourStep; TourWait = 0; }
}
#endif
