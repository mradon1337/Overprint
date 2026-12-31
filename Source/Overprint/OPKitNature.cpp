#include "OPKitNature.h"
#include "OPVisuals.h"
#include "OPMapEdit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"

// ------------------------------------------------------------------------------------------------ table
const TArray<FOPNatPiece>& OPKitNaturePieces()
{
	static const TArray<FOPNatPiece> Table = {
#include "OPKitNaturePieces.inc"
	};
	return Table;
}

const FOPNatPiece* OPKitFind(const TCHAR* Name)
{
	// not case-sensitive: the name may come from an FName, and a packaged game does not keep its case ("Poster_B" came back as "poster_b")
	for (const FOPNatPiece& P : OPKitNaturePieces()) if (FCString::Stricmp(P.Name, Name) == 0) return &P;
	return nullptr;
}

UStaticMesh* OPKitLoadMesh(const FOPNatPiece& P)
{
	const FString Path(P.MeshPath);
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Path, *FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

static void ParseVariants(const FOPNatPiece& P, int32& Slot, TArray<FString>& Names)
{
	Slot = 0; Names.Reset();
	const FString V(P.Variants);
	FString L, R;
	if (!V.Split(TEXT(":"), &L, &R)) return;
	Slot = FCString::Atoi(*L);
	R.ParseIntoArray(Names, TEXT("|"));
}

int32 OPKitVariantCount(const FOPNatPiece& P)
{
	int32 Slot; TArray<FString> N; ParseVariants(P, Slot, N);
	return FMath::Max(1, N.Num());
}

UMaterialInterface* OPKitVariantMaterial(const FOPNatPiece& P, int32 Variant, int32& OutSlot)
{
	TArray<FString> N; ParseVariants(P, OutSlot, N);
	if (N.Num() == 0) return nullptr;
	const FString& Nm = N[FMath::Abs(Variant) % N.Num()];
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/Kit/%s.%s"), *Nm, *Nm), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

// ------------------------------------------------------------------------------------------------ instancing
FOPKitScatter::FBucket& FOPKitScatter::Find(const FKey& K)
{
	for (FBucket& B : Buckets) if (B.Key == K) return B;
	FBucket& N = Buckets.AddDefaulted_GetRef();
	N.Key = K;
	return N;
}

bool FOPKitScatter::Add(const TCHAR* PieceName, const FTransform& T, int32 Variant, uint8 Cls)
{
	if (EditLayer < 0 || !OPMapEdit::Active()) return Put(PieceName, T, Variant, Cls, -1);
	const FOPNatPiece* P = OPKitFind(PieceName);
	if (!P || !OPKitLoadMesh(*P)) return false;
	Raw.Add({ FName(PieceName), T, Variant, Cls });
	return true;
}

bool FOPKitScatter::Put(const TCHAR* PieceName, const FTransform& T, int32 Variant, uint8 Cls, int32 Id)
{
	const FOPNatPiece* P = OPKitFind(PieceName);
	if (!P) return false;
	UStaticMesh* M = OPKitLoadMesh(*P);
	if (!M) return false;
	int32 Slot = 0;
	UMaterialInterface* Over = OPKitVariantMaterial(*P, Variant, Slot);
	float Cull = P->Has(OPKit_Far) ? 0.f : (P->Size.GetMax() < 60.f ? 4500.f : 0.f); // tiny ground cover fades at 45 m
	if (Cls == 1) Cull = 9000.f; else if (Cls == 2) Cull = 4000.f;
	int32 CX = 0, CY = 0;
	if (ChunkCm > 0.f) { CX = FMath::FloorToInt(T.GetLocation().X / ChunkCm); CY = FMath::FloorToInt(T.GetLocation().Y / ChunkCm); }
	const bool bSh = P->CastShadow != 0 && !P->Has(OPKit_Far) && Cls != 2;
	FBucket& Bk = Find({ M, Over, Over ? Slot : 0, bSh, Cull, CX, CY, Cls });
	Bk.T.Add(T); if (Id >= 0) Bk.Id.Add(Id);
	++NumInstances;
	return true;
}

void FOPKitScatter::AddMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, const FTransform& T, bool bShadow)
{
	Find({ Mesh, Mat, 0, bShadow, 0.f, 0, 0, 0 }).T.Add(T);
	++NumInstances;
}

void FOPKitScatter::Flush()
{
	if (EditLayer >= 0 && OPMapEdit::Active())
	{
		TArray<OPMapEdit::FItem> It; It.Reserve(Raw.Num());
		for (const FRaw& R : Raw) { OPMapEdit::FItem& I = It.AddDefaulted_GetRef(); I.Piece = R.Name; I.Cls = R.Cls; I.Base.T = R.T; I.Base.Var = R.Var; }
		Raw.Empty();
		OPMapEdit::Pass((uint8)EditLayer, It);
		for (const OPMapEdit::FItem& I : It) if (!I.Cur.bGone) Put(*I.Piece.ToString(), I.Cur.T, I.Cur.Var, I.Cls, I.Id);
	}
	for (FBucket& B : Buckets)
	{
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Owner);
		I->SetStaticMesh(B.Key.Mesh);
		if (B.Key.Mat) I->SetMaterial(B.Key.Slot, B.Key.Mat);
		// pale cloth turns pink in the night light, and pink belongs to the enemy: laundry and bunting only in amber, teal, green and blue
		{
			static const TCHAR* const Swap[][2] = { { TEXT("MI_ClothCream"), TEXT("MI_ClothGreen") }, { TEXT("MI_ClothWhite"), TEXT("MI_ClothTeal") }, { TEXT("MI_ClothSand"), TEXT("MI_ClothOchre") },
				{ TEXT("MI_FlagCream"), TEXT("MI_FlagGreen") }, { TEXT("MI_FlagSand"), TEXT("MI_FlagTeal") }, { TEXT("MI_FlagOrange"), TEXT("MI_FlagOchre") }, { TEXT("MI_FlagLilac"), TEXT("MI_FlagTeal") } };
			for (int32 k = 0; k < I->GetNumMaterials(); ++k)
				if (const UMaterialInterface* Cur = I->GetMaterial(k))
					for (const auto& W : Swap)
						if (Cur->GetName() == W[0]) { if (UMaterialInterface* N = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/Kit/%s.%s"), W[1], W[1]))) I->SetMaterial(k, N); break; }
		}
		I->SetMobility(EComponentMobility::Static);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->bDisableCollision = true;
		I->SetGenerateOverlapEvents(false);
		I->SetCastShadow(B.Key.bShadow);
		I->SetCanEverAffectNavigation(false);
		I->bFillCollisionUnderneathForNavmesh = false;
		if (B.Key.CullEnd > 0.f) { I->InstanceStartCullDistance = (int32)(B.Key.CullEnd * 0.7f); I->InstanceEndCullDistance = (int32)B.Key.CullEnd; }
		I->SetupAttachment(Root);
		I->RegisterComponent();
		I->AddInstances(B.T, false, true, false);
		for (int32 i = 0; i < B.Id.Num(); ++i) OPMapEdit::Bind(B.Id[i], I, i);
		Created[FMath::Min<int32>(B.Key.Cls, 2)].Add(I);
	}
	Buckets.Reset();
}

void OPKitBuildSkyline(FOPKitScatter& S, const FVector& Centre, float Scale, float Yaw, float ScaleZ)
{
	for (const FOPNatPiece& P : OPKitNaturePieces())
		if (P.Has(OPKit_Skyline) && !P.Has(OPKit_Life))
			S.Add(P.Name, FTransform(FRotator(0.f, Yaw, 0.f), Centre, FVector(Scale, Scale, ScaleZ > 0.f ? ScaleZ : Scale)));
}

// ------------------------------------------------------------------------------------------------ dev scene
AOPNatureShow::AOPNatureShow()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	bReplicates = false;
	SetCanBeDamaged(false);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;
}

void AOPNatureShow::Begin()
{
	const TCHAR* CL = FCommandLine::Get();
	bEmpty = FParse::Param(CL, TEXT("OPNatureEmpty"));
	bLane = !bEmpty && !FParse::Param(CL, TEXT("OPNatureSky"));
	bSky = !bEmpty && !FParse::Param(CL, TEXT("OPNatureLane"));
	bPerf = FParse::Param(CL, TEXT("OPPerf"));
	Origin = FVector(0.f, 0.f, 5000.f);
	BuildScene();
}

namespace
{
	struct FSeg { float X0, X1, Half; };
	// lane sections: wide, narrow (3 m span), medium (6 m span), plaza
	const FSeg Segs[] = { { -1500.f, -300.f, 225.f }, { -300.f, 300.f, 150.f }, { 300.f, 1000.f, 300.f }, { 1000.f, 1900.f, 550.f } };
	constexpr float WallH = 400.f, WallT = 40.f;
}

void AOPNatureShow::BuildScene()
{
	UWorld* W = GetWorld();
	FOPKitScatter S(this, Root);
	UStaticMesh* Cube = OPCube();
	auto PaintMat = [&](EOPPaint St, FLinearColor C1, FLinearColor C2, float Scale = 1.f, float Seed = 0.f, float Edge = 0.f, float Wear = 0.5f) -> UMaterialInterface*
	{
		FOPPaintSpec P; P.Style = St; P.C1 = C1; P.C2 = C2; P.Scale = Scale; P.Seed = Seed; P.Edge = Edge; P.Wear = Wear;
		UMaterialInstanceDynamic* M = OPPaint(this, P);
		Mats.Add(M);
		return M;
	};
	UMaterialInterface* Plaster = PaintMat(EOPPaint::Plaster, FLinearColor(0.95f, 0.84f, 0.66f), FLinearColor(0.82f, 0.62f, 0.45f), 1.f, 3.f);
	UMaterialInterface* Plinth = PaintMat(EOPPaint::Stone, FLinearColor(0.80f, 0.72f, 0.60f), FLinearColor(0.62f, 0.54f, 0.44f), 1.f, 1.f);
	UMaterialInterface* Floor = PaintMat(EOPPaint::Tile, FLinearColor(0.86f, 0.78f, 0.64f), FLinearColor(0.72f, 0.64f, 0.50f), 2.f, 2.f);
	auto Box = [&](UMaterialInterface* M, FVector C, FVector Size, bool bShadow = true) { S.AddMesh(Cube, M, FTransform(FRotator::ZeroRotator, Origin + C, Size / 100.f), bShadow); };

	if (bLane || bEmpty)
	{
		Box(Floor, FVector(200.f, 0.f, -10.f), FVector(3500.f, 1300.f, 20.f), false);
		for (const FSeg& G : Segs)
			for (int32 Sd = -1; Sd <= 1; Sd += 2)
			{
				const float Y = Sd * (G.Half + WallT * 0.5f);
				Box(Plaster, FVector((G.X0 + G.X1) * 0.5f, Y, WallH * 0.5f), FVector(G.X1 - G.X0 + (G.X1 > 1000.f ? WallT : 0.f), WallT, WallH));
				Box(Plinth, FVector((G.X0 + G.X1) * 0.5f, Sd * (G.Half - 3.f), 40.f), FVector(G.X1 - G.X0, 6.f, 80.f), false);
				Box(Plinth, FVector((G.X0 + G.X1) * 0.5f, Y, WallH + 8.f), FVector(G.X1 - G.X0 + 6.f, WallT + 16.f, 16.f));
			}
		// steps between sections and the end wall
		for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(Segs); ++i)
			for (int32 Sd = -1; Sd <= 1; Sd += 2)
			{
				const float Ya = Segs[i].Half, Yb = Segs[i + 1].Half + WallT, X = Segs[i].X1;
				Box(Plaster, FVector(X, Sd * (Ya + Yb) * 0.5f, WallH * 0.5f), FVector(WallT, Yb - Ya, WallH));
			}
		Box(Plaster, FVector(1900.f + WallT * 0.5f, 0.f, WallH * 0.5f), FVector(WallT, 1100.f + 2 * WallT, WallH));
		// the arch of the narrow section (stand-in for the architecture kit): two pillars and a half-ring of blocks
		for (int32 Sd = -1; Sd <= 1; Sd += 2) Box(Plinth, FVector(0.f, Sd * 135.f, 140.f), FVector(60.f, 30.f, 280.f));
		for (int32 k = 0; k < 11; ++k)
		{
			const float A = PI * (k + 0.5f) / 11.f;
			const FVector C(0.f, -FMath::Cos(A) * 135.f, 280.f + FMath::Sin(A) * 135.f);
			S.AddMesh(Cube, Plinth, FTransform(FRotator(FMath::RadiansToDegrees(A) - 90.f, 0.f, 0.f).Quaternion() * FQuat(FVector::XAxisVector, 0.f), Origin + C, FVector(0.6f, 0.30f, 0.30f)), true);
		}
	}
	if (bLane) Dress(S, Origin);
	if (bSky) OPKitBuildSkyline(S, Origin, 1.f);
	S.Flush();
	UE_LOG(LogTemp, Display, TEXT("OPKIT scene: %d instances (lane %d sky %d empty %d)"), S.NumInstances, bLane, bSky, bEmpty);
}

void AOPNatureShow::Dress(FOPKitScatter& S, const FVector& O)
{
	auto Wall = [&](const TCHAR* P, float X, int32 Side, float Z, float Half, int32 Var = 0, float Yaw = 0.f)
	{
		S.Add(P, FTransform(FRotator(0.f, Side < 0 ? 90.f + Yaw : -90.f + Yaw, 0.f), O + FVector(X, Side * Half, Z)), Var);
	};
	auto Floor = [&](const TCHAR* P, float X, float Y, float Yaw = 0.f, float Scale = 1.f, int32 Var = 0)
	{
		S.Add(P, FTransform(FRotator(0.f, Yaw, 0.f), O + FVector(X, Y, 0.f), FVector(Scale)), Var);
	};
	auto Span = [&](const TCHAR* P, float X, float Half, float Z, int32 Var = 0)
	{
		S.Add(P, FTransform(FRotator::ZeroRotator, O + FVector(X, -Half, Z)), Var);
	};
	FRandomStream R(77);
	const float H1 = 225.f, H2 = 150.f, H3 = 300.f, H4 = 550.f;
	// ---- section 1, 4.5 m wide
	Span(TEXT("Laundry_45"), -1380.f, H1, 385.f, 0);
	Span(TEXT("Bunting_45"), -1030.f, H1, 372.f);
	Span(TEXT("Lights_45"), -760.f, H1, 360.f);
	Span(TEXT("Laundry_45"), -520.f, H1, 385.f, 1);
	Wall(TEXT("BougainWall"), -1250.f, -1, 150.f, H1, 0);
	Wall(TEXT("BougainWall"), -700.f, +1, 175.f, H1, 1);
	Wall(TEXT("BougainHang"), -1100.f, +1, 400.f, H1, 0);
	Wall(TEXT("IvyWall"), -900.f, -1, 0.f, H1, 0);
	Wall(TEXT("IvyWall"), -1330.f, +1, 0.f, H1, 1);
	Wall(TEXT("FlowerBox"), -1120.f, -1, 110.f, H1, 0);
	Wall(TEXT("FlowerBox"), -1000.f, +1, 110.f, H1, 1);
	Wall(TEXT("FlowerBox"), -520.f, -1, 110.f, H1, 2);
	Wall(TEXT("Poster_A"), -620.f, -1, 130.f, H1, 0);
	Wall(TEXT("Poster_A"), -1230.f, +1, 140.f, H1, 2);
	Wall(TEXT("Poster_B"), -800.f, +1, 120.f, H1, 1);
	Wall(TEXT("Poster_B"), -420.f, +1, 110.f, H1, 3);
	Wall(TEXT("Awning_3"), -1000.f, +1, 330.f, H1, 0);
	Wall(TEXT("PennantPole"), -850.f, -1, 345.f, H1, 0);
	Floor(TEXT("LemonPot"), -1200.f, -170.f, 20.f);
	Floor(TEXT("PotPlantA"), -700.f, 175.f, 70.f);
	Floor(TEXT("PotPlantB"), -1400.f, -175.f, 10.f);
	Floor(TEXT("PotPlantA"), -480.f, -180.f, 200.f);
	Floor(TEXT("Agave"), -950.f, -170.f, 40.f);
	for (int32 i = 0; i < 26; ++i)
	{
		const float X = R.FRandRange(-1450.f, -330.f), Sd = (R.FRand() < 0.5f) ? -1.f : 1.f;
		Floor(TEXT("GrassTuft"), X, Sd * (H1 - R.FRandRange(10.f, 28.f)), R.FRandRange(0.f, 360.f), R.FRandRange(0.8f, 1.4f), R.RandRange(0, 1));
	}
	for (int32 i = 0; i < 14; ++i)
	{
		const float X = R.FRandRange(-1450.f, -330.f), Sd = (R.FRand() < 0.5f) ? -1.f : 1.f;
		Floor(TEXT("WallFlowers"), X, Sd * (H1 - R.FRandRange(8.f, 24.f)), R.FRandRange(0.f, 360.f), R.FRandRange(0.8f, 1.3f), R.RandRange(0, 3));
	}
	for (int32 i = 0; i < 12; ++i)
		Floor(TEXT("FallenLeaves"), R.FRandRange(-1450.f, 950.f), R.FRandRange(-190.f, 190.f), R.FRandRange(0.f, 360.f), R.FRandRange(0.8f, 1.5f));
	// ---- section 2, 3 m wide, with the arch
	Span(TEXT("Laundry_3"), -200.f, H2, 385.f, 2);
	Span(TEXT("Bunting_3"), 120.f, H2, 372.f);
	Span(TEXT("Lights_3"), 220.f, H2, 360.f);
	S.Add(TEXT("BougainArch_3"), FTransform(FRotator::ZeroRotator, O + FVector(0.f, 0.f, 280.f)), 0);
	Wall(TEXT("IvyWall"), -120.f, -1, 0.f, H2, 0);
	Wall(TEXT("Poster_A"), 200.f, +1, 130.f, H2, 1);
	Floor(TEXT("PotPlantA"), 200.f, -110.f, 30.f);
	Floor(TEXT("PotPlantB"), -230.f, 110.f, 0.f);
	// ---- section 3, 6 m wide
	Span(TEXT("Bunting_6"), 450.f, H3, 378.f, 1);
	Span(TEXT("Laundry_6"), 680.f, H3, 388.f, 0);
	Span(TEXT("Lights_6"), 880.f, H3, 362.f);
	Wall(TEXT("BougainWall"), 520.f, -1, 150.f, H3, 2);
	Wall(TEXT("BougainWall"), 800.f, +1, 140.f, H3, 0);
	Wall(TEXT("IvyWall"), 700.f, -1, 0.f, H3, 0);
	Wall(TEXT("FlowerBox"), 420.f, +1, 110.f, H3, 0);
	Wall(TEXT("Awning_3"), 900.f, -1, 330.f, H3, 1);
	Floor(TEXT("Oleander"), 650.f, 255.f, 0.f);
	Floor(TEXT("LemonPot"), 950.f, -250.f, 60.f);
	Floor(TEXT("Agave"), 400.f, -250.f, 100.f);
	for (int32 i = 0; i < 18; ++i)
	{
		const float Sd = (R.FRand() < 0.5f) ? -1.f : 1.f;
		Floor(TEXT("GrassTuft"), R.FRandRange(320.f, 980.f), Sd * (H3 - R.FRandRange(10.f, 28.f)), R.FRandRange(0.f, 360.f), R.FRandRange(0.8f, 1.4f), R.RandRange(0, 1));
	}
	// ---- plaza
	Floor(TEXT("Olive"), 1450.f, 0.f, 25.f);
	Floor(TEXT("Cypress"), 1080.f, -480.f);
	Floor(TEXT("Cypress"), 1080.f, 480.f, 90.f, 0.95f);
	Floor(TEXT("Cypress"), 1830.f, -470.f, 40.f, 1.05f);
	Floor(TEXT("Cypress"), 1830.f, 470.f, 10.f, 0.9f);
	Floor(TEXT("Oleander"), 1850.f, 0.f, 90.f);
	Floor(TEXT("LemonPot"), 1150.f, 0.f, 10.f);
	Floor(TEXT("LemonPot"), 1700.f, 300.f, 150.f);
	Floor(TEXT("Agave"), 1250.f, 500.f, 30.f);
	Floor(TEXT("PotPlantA"), 1600.f, -480.f, 0.f);
	Wall(TEXT("BougainWall"), 1300.f, -1, 160.f, H4, 0);
	Wall(TEXT("BougainWall"), 1600.f, +1, 170.f, H4, 1);
	Wall(TEXT("IvyWall"), 1500.f, +1, 0.f, H4, 0);
	Wall(TEXT("FlowerBox"), 1150.f, -1, 110.f, H4, 1);
	Wall(TEXT("Awning_3"), 1650.f, -1, 330.f, H4, 2);
	Span(TEXT("Bunting_6"), 1060.f, H3 + 0.f, 380.f);
	for (int32 i = 0; i < 24; ++i)
	{
		const float Sd = (R.FRand() < 0.5f) ? -1.f : 1.f;
		Floor(TEXT("GrassTuft"), R.FRandRange(1020.f, 1880.f), Sd * (H4 - R.FRandRange(10.f, 30.f)), R.FRandRange(0.f, 360.f), R.FRandRange(0.8f, 1.5f), R.RandRange(0, 1));
		Floor(TEXT("WallFlowers"), R.FRandRange(1020.f, 1880.f), Sd * (H4 - R.FRandRange(10.f, 30.f)), R.FRandRange(0.f, 360.f), R.FRandRange(0.8f, 1.2f), R.RandRange(0, 3));
	}
	// ---- life in the air (shader-animated, no tick)
	S.Add(TEXT("Birds"), FTransform(FRotator::ZeroRotator, O + FVector(1200.f, 0.f, 8500.f)));
	S.Add(TEXT("Motes"), FTransform(FRotator::ZeroRotator, O + FVector(-900.f, 0.f, 190.f)));
	S.Add(TEXT("Motes"), FTransform(FRotator::ZeroRotator, O + FVector(600.f, 0.f, 190.f)));
	S.Add(TEXT("Motes"), FTransform(FRotator::ZeroRotator, O + FVector(1450.f, 0.f, 200.f)));
	S.Add(TEXT("LeafDrift"), FTransform(FRotator::ZeroRotator, O + FVector(1450.f, 0.f, 260.f)));
	S.Add(TEXT("LeafDrift"), FTransform(FRotator::ZeroRotator, O + FVector(-900.f, 0.f, 260.f)));
	S.Add(TEXT("Smoke"), FTransform(FRotator::ZeroRotator, O + FVector(7000.f, 2500.f, 900.f), FVector(1.f)));
}

void AOPNatureShow::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	struct FView { float X, Y, Z, Yaw, Pitch, Fov; const TCHAR* Name; };
	static const FView Views[] = {
		{ -1450.f, 30.f, 170.f, 0.f, -1.5f, 100.f, TEXT("lane1") },
		{ -820.f, -60.f, 165.f, 18.f, 3.f, 100.f, TEXT("lane2") },
		{ -330.f, 0.f, 170.f, 0.f, 8.f, 100.f, TEXT("arch") },
		{ 350.f, 60.f, 170.f, -8.f, 4.f, 100.f, TEXT("wide") },
		{ 1030.f, -40.f, 170.f, 4.f, 6.f, 100.f, TEXT("plaza") },
		{ 1750.f, 120.f, 220.f, 180.f, 12.f, 100.f, TEXT("plaza_back") },
		{ 1450.f, 0.f, 1900.f, 0.f, 0.f, 100.f, TEXT("sky_up") },
		{ 1800.f, 0.f, 520.f, 12.f, 3.f, 100.f, TEXT("skyline") },
		{ 1750.f, -40.f, 600.f, 35.f, -2.f, 100.f, TEXT("skyline2") },
		{ -1335.f, -195.f, 250.f, -90.f, 0.f, 90.f, TEXT("close30_bougain") },   // 30 cm from the wall
		{ -900.f, -125.f, 120.f, -90.f, 0.f, 90.f, TEXT("close1m_ivy") },
		{ -1000.f, 195.f, 130.f, 90.f, -8.f, 90.f, TEXT("close30_box") },
		{ -1000.f, 125.f, 150.f, 90.f, 0.f, 90.f, TEXT("close1m_box") },
		{ -1335.f, -125.f, 250.f, -90.f, 0.f, 90.f, TEXT("close1m_bougain") },
		{ 950.f, 0.f, 170.f, 0.f, 6.f, 90.f, TEXT("olive5m") },
		{ -50.f, 0.f, 170.f, 0.f, 4.f, 90.f, TEXT("olive15m") },
		{ -1480.f, 20.f, 170.f, 0.f, 2.f, 90.f, TEXT("olive30m") },
		{ 1800.f, 0.f, 3200.f, 0.f, -3.f, 90.f, TEXT("sea") },
		{ 1300.f, -300.f, 170.f, 0.f, 45.f, 100.f, TEXT("birds") },
		{ 1340.f, 0.f, 150.f, 6.f, -2.f, 90.f, TEXT("drift") },
		{ 1300.f, -300.f, 170.f, 90.f, 40.f, 110.f, TEXT("birds2") },
		{ 1300.f, -300.f, 170.f, 180.f, 40.f, 110.f, TEXT("birds3") },
		{ 1300.f, -300.f, 170.f, -90.f, 40.f, 110.f, TEXT("birds4") },
	};
	constexpr int32 N = UE_ARRAY_COUNT(Views);
	if (!bInit)
	{
		if (W->GetTimeSeconds() < 4.f) return;
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return;
		bInit = true;
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
		Cam = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (ACameraActor* C = Cast<ACameraActor>(Cam)) { C->GetCameraComponent()->bConstrainAspectRatio = false; }
		PC->SetViewTarget(Cam);
		if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
		Wait = 0; Step = 0;
		int32 Only = -1; if (FParse::Value(FCommandLine::Get(), TEXT("OPNatureOnly="), Only)) Step = Only;
	}
	PC->SetViewTarget(Cam);
	if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
	int32 Only = -1; FParse::Value(FCommandLine::Get(), TEXT("OPNatureOnly="), Only);
	if (Step >= N) { if (bPerf) return; if (Wait++ > 5) FPlatformMisc::RequestExit(false); return; }
	const FView& V = Views[bPerf ? 0 : Step];
	if (ACameraActor* C = Cast<ACameraActor>(Cam)) C->GetCameraComponent()->SetFieldOfView(V.Fov);
	Cam->SetActorLocationAndRotation(Origin + FVector(V.X, V.Y, V.Z), FRotator(V.Pitch, V.Yaw, 0.f));
	if (bPerf) return;
	++Wait;
	if (Wait == 90)
	{
		FIntPoint Sz(1920, 1080);
		if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) Sz = GEngine->GameViewport->Viewport->GetSizeXY();
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/nat_%dx%d_%s.png"), Sz.X, Sz.Y, V.Name), false, false);
		UE_LOG(LogTemp, Display, TEXT("OPKIT shot %s"), V.Name);
	}
	if (Wait > 110) { Step = (Only >= 0) ? N : Step + 1; Wait = 0; }
}
