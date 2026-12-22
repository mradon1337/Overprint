#include "OPKitShow.h"
#include "OPKit.h"
#include "OPVisuals.h"
#include "OPEnv.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OPKitShow.h"

namespace
{
	const FVector OE(-14000.f, -6000.f, 0.f);   // -OPMatBench: wall that fills the screen 2 m in front of the camera
	UStaticMeshComponent* GBenchWall = nullptr;
	// -OPKitGraze: eight 3 x 3 m walls (one style each) whose plane is almost parallel to the sun (sun yaw 35) -> grazing light shows slope errors of the bump
	const FVector OF(-14000.f, -12000.f, 0.f);
	FVector EC(int32 I) { const float Y = FMath::DegreesToRadians(43.f); return OF + FVector(FMath::Cos(Y), FMath::Sin(Y), 0.f) * (I * 330.f) + FVector(0, 0, 150.f); }
	FVector ECam(int32 I, float D) { const float N = FMath::DegreesToRadians(133.f); return EC(I) + FVector(FMath::Cos(N), FMath::Sin(N), 0.f) * D; }
	const TCHAR* GGrazeSlots[] = { TEXT("Plaster"), TEXT("Stone"), TEXT("Terracotta"), TEXT("Wood"), TEXT("Iron"), TEXT("Fabric"), TEXT("PaintBlue"), TEXT("Paving") };
	const FVector OA(-14000.f, 0.f, 0.f), OB(-14000.f, 6000.f, 0.f), OC(-14000.f, 12000.f, 0.f);
	FVector V(float X, float Y, float Z) { return FVector(X, Y, Z); }
	const FVector OD(-2750.f, -1350.f, 0.f); // 8 x 8 m open floor inside the real map (and inside the light volume), for -OPKitInMap
}

AOPKitShow::AOPKitShow()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); Root->SetMobility(EComponentMobility::Static); RootComponent = Root;
}

void AOPKitShow::Block(const FVector& Center, const FVector& Size, const TCHAR* Slot, float Yaw)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(OPCube()); C->SetMobility(EComponentMobility::Static); C->SetupAttachment(Root);
	C->SetWorldLocationAndRotation(Center, FRotator(0, Yaw, 0)); C->SetWorldScale3D(Size / 100.f);
	C->SetMaterial(0, FOPKit::Material(Slot)); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(true);
	C->RegisterComponent();
}

void AOPKitShow::BeginPlay()
{
	Super::BeginPlay();
	const bool bBare = FParse::Param(FCommandLine::Get(), TEXT("OPKitBare")), bNoPieces = FParse::Param(FCommandLine::Get(), TEXT("OPKitEmpty")) || bBare;
	if (FParse::Param(FCommandLine::Get(), TEXT("OPMatBench")))
	{
		GBenchWall = NewObject<UStaticMeshComponent>(this);
		GBenchWall->SetStaticMesh(OPCube()); GBenchWall->SetMobility(EComponentMobility::Static); GBenchWall->SetupAttachment(Root);
		GBenchWall->SetWorldLocationAndRotation(OE + V(0, 0, 150), FRotator::ZeroRotator); GBenchWall->SetWorldScale3D(V(40.f, 0.4f, 40.f));
		GBenchWall->SetCollisionEnabled(ECollisionEnabled::NoCollision); GBenchWall->SetCastShadow(false); GBenchWall->RegisterComponent();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("OPKitGraze")))
		for (int32 i = 0; i < 8; ++i) Block(EC(i), V(300.f, 30.f, 300.f), GGrazeSlots[i], 43.f);
	FOPKitPlacer K(this, Root);
	auto Put = [&](const TCHAR* Name, const FVector& O, float Yaw, float LX, float LY, float Z, const FLinearColor& Tint = FLinearColor::White, float Scale = 1.f, float ExtraYaw = 0.f, FName Slot1 = NAME_None)
	{
		if (bNoPieces) return;
		const FQuat R = FQuat(FRotator(0, Yaw, 0));
		K.Add(Name, FTransform(FQuat(FRotator(0, Yaw + ExtraYaw, 0)), O + R.RotateVector(FVector(LX, LY, Z)), FVector(Scale)), Tint, Slot1);
	};
	auto Tn = [](float R, float G, float B) { return FLinearColor(R, G, B); };

	// ===================================================== A: street corner. Building block x -1600..0, y -1000..0, outside corner at OA. Street faces +Y and +X.
	{
		Block(OA + V(-800, -300, -10), V(3600, 2600, 20), TEXT("Paving"));
		if (!bBare)
		{
			Block(OA + V(-800, -50, 200), V(1600, 100, 400), TEXT("Plaster"));                      // facade 1 wall
			Block(OA + V(-50, -266 * 0 - 883, 200), V(100, 266, 400), TEXT("PlasterTerra"));         // facade 2 walls beside the lane (y -1000..-734)
			Block(OA + V(-50, -133, 200), V(100, 266, 400), TEXT("PlasterTerra"));                  // y -266..0
			Block(OA + V(-800, -1000, 200), V(1600, 100, 400), TEXT("Plaster"));                    // back wall
			Block(OA + V(-1550, -550, 200), V(100, 900, 400), TEXT("Plaster"));                     // left side
		}
		// facade 1: Yaw 0, local x = world x, face y = 0. Bays of 400 from x=-1600..0.
		const FVector O = OA;
		for (int32 i = 0; i < 16; ++i) Put(TEXT("plinth_a"), O, 0, -1550 + i * 100, 0, 0);
		for (int32 i = 0; i < 16; ++i) Put(TEXT("cornice_b"), O, 0, -1550 + i * 100, 0, 364);
		for (int32 i = 0; i < 16; ++i) Put(TEXT("string_course"), O, 0, -1550 + i * 100, 0, 300);
		for (float x : { -1600.f, -1200.f, -800.f, -400.f }) Put(TEXT("pilaster_a"), O, 0, x == -1600.f ? x + 24 : x, 0, 0);
		Put(TEXT("quoin_corner_400"), O, 0, 0, 0, 0);
		Put(TEXT("quoin_corner_400b"), O, 0, -1600, 0, 0, FLinearColor::White);
		Put(TEXT("window_a"), O, 0, -1400, 0, 118);   Put(TEXT("shutters_open"), O, 0, -1400, 0, 118);
		Put(TEXT("door_panel"), O, 0, -1000, 0, 0);   Put(TEXT("awning_a"), O, 0, -1000, 0, 292);
		Put(TEXT("window_a"), O, 0, -600, 0, 118);    Put(TEXT("shutters_closed"), O, 0, -600, 0, 118);
		Put(TEXT("window_b"), O, 0, -200, 0, 70);     Put(TEXT("balcony_a"), O, 0, -200, 0, 262);
		Put(TEXT("wall_lamp"), O, 0, -800, 0, 300);   Put(TEXT("wall_lamp"), O, 0, -400, 0, 300);
		Put(TEXT("drain_pipe"), O, 0, -1580, 0, 0);
		// roof behind the cornice (slope climbs away from the street: yaw 180)
		for (int32 i = 0; i < 16; ++i)
		{
			const float x = -1550 + i * 100;
			Put(TEXT("roof_eave"), O, 0, x, 0, 400);
			Put(TEXT("roof_eave"), O, 0, x, -1000, 400, FLinearColor::White, 1.f, 180.f);
			for (int32 k = 0; k < 3; ++k)
			{
				Put(k % 2 ? TEXT("roof_tiles_b") : TEXT("roof_tiles"), O, 0, x, 30 - 176.6f * k, 403 + 93.9f * k, FLinearColor::White, 1.f, 180.f);
				Put(k % 2 ? TEXT("roof_tiles") : TEXT("roof_tiles_b"), O, 0, x, -1030 + 176.6f * k, 403 + 93.9f * k, FLinearColor::White, 1.f, 0.f);
			}
		}
		Put(TEXT("gable_wall"), O, -90, 500, 0, 400, FLinearColor::White, 1.f, 0.f);
		for (int32 i = 0; i < 16; ++i) Put(TEXT("roof_ridge"), O, 0, -1550 + i * 100, -500, 684);
		// facade 2: Yaw -90: local +Y = world +X, local x = distance from the corner going to world -Y
		for (int32 i = 0; i < 10; ++i) { Put(TEXT("plinth_a"), O, -90, 50 + i * 100, 0, 0); Put(TEXT("cornice_a"), O, -90, 50 + i * 100, 0, 364); }
		Put(TEXT("quoin_corner_400"), O, -90, 0, 0, 0); Put(TEXT("arch_400"), O, -90, 500, 0, 0, FLinearColor::White, 1.f, 0.f, "PlasterTerra");
		Put(TEXT("pilaster_b"), O, -90, 130, 0, 0); Put(TEXT("pilaster_b"), O, -90, 870, 0, 0);
		Put(TEXT("wall_lamp"), O, -90, 740, 0, 300);
		Put(TEXT("window_c"), O, -90, 60, 0, 130);
		// street furniture
		for (int32 i = 0; i < 5; ++i) { Put(TEXT("lowwall_100"), O, 0, -1000 + i * 100 + 0, 760, 0); }
		Put(TEXT("lowwall_pier"), O, 0, -1000 - 76, 760, 0); Put(TEXT("lowwall_pier"), O, 0, -500 + 76, 760, 0);
		Put(TEXT("stairs_200x100"), O, 180, -250, 1250, 0); // climbs towards -Y => placed behind the low wall
		Put(TEXT("crate_a"), O, 12, -1250, 110, 0); Put(TEXT("crate_a"), O, -20, -1260, 110, 100); Put(TEXT("crate_b"), O, 5, -1120, 80, 0);
		Put(TEXT("barrel_a"), O, 0, -1470, 60, 0); Put(TEXT("barrel_b"), O, 0, -1410, 150, 0); Put(TEXT("sacks_a"), O, 160, -420, 120, 0);
		Put(TEXT("bench_a"), O, 0, -800, 70, 0); Put(TEXT("planter_stone"), O, 0, -150, 70, 0);
		Put(TEXT("amphora_a"), O, 0, -330, 50, 0); Put(TEXT("amphora_b"), O, 0, -360, 52, 0);
		Put(TEXT("crate_c"), O, 20, 150, -80, 0, FLinearColor::White);
		Put(TEXT("planks_stack"), O, -90, 200, -520, 0);
	}

	// ===================================================== B: courtyard 20 x 20 m, centre OB + (1000,1000). Walls on the four sides, floor paved, fountain in the middle.
	{
		Block(OB + V(1000, 1000, -10), V(2400, 2400, 20), TEXT("Paving"));
		if (!bBare)
		{
			Block(OB + V(1000, -50, 200), V(2100, 100, 400), TEXT("PlasterSea"));     // south wall y 0, face +Y
			Block(OB + V(1000, 2050, 200), V(2100, 100, 400), TEXT("Plaster"));  // north wall, face -Y
			Block(OB + V(-50, 1000, 200), V(100, 2100, 400), TEXT("PlasterRose"));        // west wall, face +X
			Block(OB + V(2050, 1000, 200), V(100, 2100, 400), TEXT("PlasterTerra"));  // east wall, face -X
		}
		struct FWall { FVector O; float Yaw; const TCHAR* Win; };
		// south: Yaw 0 along +X from OB; north: Yaw 180 origin (2000,2000); west: Yaw -90 ... local x runs along the wall
		const FWall Walls[4] = { { OB + V(0, 0, 0), 0.f, TEXT("window_a") }, { OB + V(2000, 2000, 0), 180.f, TEXT("window_b") }, { OB + V(0, 2000, 0), -90.f, TEXT("window_a") }, { OB + V(2000, 0, 0), 90.f, TEXT("window_d") } };
		for (int32 w = 0; w < 4; ++w)
		{
			const FWall& W = Walls[w];
			for (int32 i = 0; i < 20; ++i) { Put(TEXT("plinth_b"), W.O, W.Yaw, 50 + i * 100, 0, 0); Put(w % 2 ? TEXT("cornice_c") : TEXT("cornice_a"), W.O, W.Yaw, 50 + i * 100, 0, 364); }
			for (float x : { 0.f, 500.f, 1000.f, 1500.f, 2000.f }) Put(w == 1 ? TEXT("pilaster_c") : TEXT("pilaster_a"), W.O, W.Yaw, FMath::Clamp(x, 24.f, 1976.f), 0, 0);
			for (int32 b = 0; b < 4; ++b)
			{
				const float cx = 250 + b * 500;
				if (w == 2 && b == 1) { Put(TEXT("gate_iron"), W.O, W.Yaw, cx, 0, 0); continue; }
				if (w == 0 && b == 2) { Put(TEXT("door_arch"), W.O, W.Yaw, cx, 0, 0); continue; }
				Put(W.Win, W.O, W.Yaw, cx, 0, 118);
				if (w != 1) Put(b % 2 ? TEXT("shutters_open") : TEXT("shutters_closed"), W.O, W.Yaw, cx, 0, 118);
				if (w == 3 && b == 1) Put(TEXT("balcony_a"), W.O, W.Yaw, cx, 0, 270);
				if (w == 0 && b == 0) Put(TEXT("awning_a"), W.O, W.Yaw, cx, 0, 290);
			}
			Put(TEXT("wall_lamp"), W.O, W.Yaw, 500, 0, 300); Put(TEXT("wall_lamp"), W.O, W.Yaw, 1500, 0, 300);
			Put(TEXT("drain_pipe"), W.O, W.Yaw, 1990, 0, 0);
			for (int32 i = 0; i < 20; ++i) { Put(TEXT("roof_eave"), W.O, W.Yaw, 50 + i * 100, 0, 400); for (int32 k = 0; k < 2; ++k) Put(k ? TEXT("roof_tiles_b") : TEXT("roof_tiles"), W.O, W.Yaw, 50 + i * 100, 30 - 176.6f * k, 403 + 93.9f * k, FLinearColor::White, 1.f, 180.f); }
		}
		const FVector C = OB + V(1000, 1000, 0);
		Put(TEXT("fountain_round"), C, 0, 0, 0, 0);
		Put(TEXT("bench_a"), C, -90, -340, 0, 0); Put(TEXT("bench_a"), C, 90, 340, 0, 0); Put(TEXT("bench_a"), C, 180, 0, 340, 0);
		Put(TEXT("planter_stone"), C, 0, -520, -430, 0); Put(TEXT("planter_stone"), C, 0, 520, 430, 0); Put(TEXT("planter_stone"), C, 90, 780, -300, 0);
		Put(TEXT("stall_market"), OB + V(1000, 80, 0), 0, 560, 160, 0);
		Put(TEXT("cart_hand"), OB + V(1000, 1000, 0), 30, -600, 560, 0);
		Put(TEXT("crate_a"), OB + V(0, 0, 0), 15, 1700, 1750, 0); Put(TEXT("crate_a"), OB, -5, 1710, 1860, 0); Put(TEXT("crate_a"), OB, 20, 1710, 1810, 100); Put(TEXT("crate_b"), OB, 0, 1600, 1920, 0);
		Put(TEXT("barrel_a"), OB, 0, 1860, 1700, 0); Put(TEXT("barrel_lying"), OB, 90, 220, 1920, 0); Put(TEXT("barrel_b"), OB, 0, 330, 1930, 0);
		Put(TEXT("sacks_a"), OB, 200, 220, 140, 0); Put(TEXT("amphora_a"), OB, 0, 100, 1300, 0); Put(TEXT("amphora_b"), OB, 0, 90, 1380, 0); Put(TEXT("amphora_a"), OB, 0, 100, 1450, 0);
		Put(TEXT("planks_stack"), OB, 90, 1900, 640, 0);
		for (int32 i = 0; i < 3; ++i) Put(TEXT("lowwall_100"), OB, 90, 1860, 1100 + i * 100 - 0, 0);
	}

	// ===================================================== C: gallery of the second batch: floor trims, signs, letters, props, landmarks, bridge (one row of wall at y 2000, face -Y)
	{
		Block(OC + V(1500, 1000, -10), V(5400, 2800, 20), TEXT("Paving"));
		if (!bBare)
		{
			Block(OC + V(350, 2050, 200), V(700, 100, 400), TEXT("WallBrick"));
			Block(OC + V(1050, 2050, 200), V(700, 100, 400), TEXT("WallPlank"));
			Block(OC + V(2250, 2050, 200), V(1700, 100, 400), TEXT("Plaster"));
		}
		const FVector W0 = OC + V(1500, 2000, 0);                         // wall pieces: yaw 180, world x = 1500 - LX
		Put(TEXT("wall_letter_B_200"), W0, 180, 1150, 0, 100); Put(TEXT("wall_letter_A_200"), W0, 180, 450, 0, 100);
		Put(TEXT("sign_bread"), W0, 180, 0, 0, 300); Put(TEXT("sign_fish"), W0, 180, -150, 0, 300); Put(TEXT("sign_key"), W0, 180, -300, 0, 300); Put(TEXT("sign_scissors"), W0, 180, -450, 0, 300);
		Put(TEXT("frieze_tile_a"), W0, 180, -50, 0, 340); Put(TEXT("frieze_wave_b"), W0, 180, -150, 0, 340); Put(TEXT("frieze_check_c"), W0, 180, -250, 0, 340);
		Put(TEXT("wall_niche_a"), W0, 180, -650, 0, 80); Put(TEXT("vent_grille_a"), W0, 180, -800, 0, 40); Put(TEXT("electric_box_a"), W0, 180, -1350, 0, 140);
		Put(TEXT("shopfront_300"), W0, 180, -1050, 0, 0);
		for (int32 i = 0; i < 4; ++i) Put(TEXT("kerb_stone_100"), OC, 0, 150 + i * 100, 300, 0);
		for (int32 i = 0; i < 3; ++i) Put(TEXT("step_edge_100"), OC, 0, 650 + i * 100, 300, 0);
		Put(TEXT("doorstep_120"), OC, 0, 1100, 300, 0); Put(TEXT("drain_cover_100"), OC, 0, 1300, 330, 0); Put(TEXT("canal_cover_100"), OC, 0, 1420, 330, 0);
		for (int32 i = 0; i < 3; ++i) Put(TEXT("floor_border_100"), OC, 0, 1600 + i * 100, 330, 0);
		Put(TEXT("floor_medallion_400"), OC, 0, 2300, 900, 0);
		for (int32 i = 0; i < 4; ++i) Put(TEXT("bollard_a"), OC, 0, 2750 + i * 80, 400, 0);
		Put(TEXT("crate_a"), OC, 10, 150, 650, 0); Put(TEXT("crate_b"), OC, 0, 330, 650, 0); Put(TEXT("crate_c"), OC, 0, 500, 650, 0); Put(TEXT("crate_d"), OC, -8, 150, 760, 0);
		Put(TEXT("well_a"), OC, 0, 750, 1250, 0); Put(TEXT("statue_pedestal"), OC, 0, 1350, 1250, 0); Put(TEXT("market_tent_300"), OC, 0, 3100, 1150, 0);
		Put(TEXT("tower_clock_1200"), OC, 0, 4200, 1500, 0); Put(TEXT("tower_dome_1200"), OC, 0, -600, 1500, 0);
		Put(TEXT("bridge_arch_400"), OC, 0, 3600, -300, 0);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("OPKitInMap")))
	{
		Block(OD + V(0, 330, 200), V(700, 60, 400), TEXT("Plaster"));
		Put(TEXT("wall_letter_A_200"), OD + V(0, 300, 0), 180, 0, 0, 120);
		Put(TEXT("fountain_round"), OD, 0, 0, 0, 0);
		Put(TEXT("bench_a"), OD, 0, -230, 250, 0); Put(TEXT("crate_a"), OD, 12, 300, -230, 0); Put(TEXT("crate_b"), OD, 5, 330, -110, 0); Put(TEXT("barrel_a"), OD, 0, -300, -200, 0);
	}
	K.Flush();
	UE_LOG(LogTemp, Display, TEXT("OPKIT show built: %d instances in %d components"), K.NumInstances(), K.NumComponents());
}

void AOPKitShow::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld(); APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; if (!PC) return;
	if (GBenchWall)
	{
		// A-B-A-B: trivial lit material (zero line) between every material under test, 2 repetitions; per material min and median of the GPU frame time.
		static TArray<FString> Names; static int32 Idx = 0, Frames = 0; static TArray<float> Samples; static TArray<float> Seq; static bool bInit = false, bDone = false;
		if (!bInit)
		{
			bInit = true;
			TArray<FString> Items = { TEXT("kit:Plaster"), TEXT("kit:Stone"), TEXT("kit:Terracotta"), TEXT("kit:WoodDark"), TEXT("kit:Iron"), TEXT("kit:Fabric"), TEXT("kit:Glass"), TEXT("kit:PaintBlue"), TEXT("kit:Paving"), TEXT("kit:WallBrick"), TEXT("kit:WallPlank"), TEXT("kit:EnamelCream"),
				TEXT("paint:0"), TEXT("paint:1"), TEXT("paint:2"), TEXT("paint:3"), TEXT("paint:4"), TEXT("paint:5"), TEXT("paint:6"), TEXT("paint:7") };
			for (int32 Rep = 0; Rep < 3; ++Rep) for (const FString& It : Items) { Names.Add(TEXT("zero")); Names.Add(It); }
			Names.Add(TEXT("zero"));
			if (GEngine) GEngine->Exec(W, TEXT("stat unit"));
		}
		if (bDone) { if (Wait++ > 5) FPlatformMisc::RequestExit(false); return; }
		if (!Cam)
		{
			if (W->GetTimeSeconds() < 4.f) return;
			FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
			Cam = W->SpawnActor<ACameraActor>(OE + V(0, -200, 150), FRotator(0, 90, 0), P);
			if (ACameraActor* C = Cast<ACameraActor>(Cam)) { C->GetCameraComponent()->bConstrainAspectRatio = false; C->GetCameraComponent()->SetFieldOfView(90.f); }
			Frames = -1;
		}
		PC->SetViewTarget(Cam); if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
		if (Frames < 0)
		{
			const FString& N = Names[Idx]; UMaterialInterface* M = nullptr;
			if (N == TEXT("zero")) M = OPFlat(this, FLinearColor(0.5f, 0.5f, 0.5f));
			else if (N.StartsWith(TEXT("kit:"))) M = FOPKit::Material(FName(*N.RightChop(4)));
			else { FOPPaintSpec Sp; Sp.Style = (EOPPaint)FCString::Atoi(*N.RightChop(6)); M = OPPaint(this, Sp); }
			GBenchWall->SetMaterial(0, M); Frames = 0; Samples.Reset(); return;
		}
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { Frames = 0; Samples.Reset(); return; }
		++Frames;
		if (Frames > 40 && GEngine && GEngine->GameViewport) { if (const FStatUnitData* D = GEngine->GameViewport->GetStatUnitData()) Samples.Add(D->RawGPUFrameTime[0]); }
		if (Frames > 40 + 150)
		{
			Samples.Sort();
			Seq.Add(Samples[Samples.Num() / 10]);   // 10th percentile of the stage: robust against other jobs sharing the GPU
			if (++Idx >= Names.Num())
			{
				bDone = true; Wait = 0;
				TMap<FString, TArray<float>> D;   // per material: stage p10 minus the mean of the two neighbouring zero stages
				for (int32 k = 1; k + 1 < Names.Num(); k += 2) D.FindOrAdd(Names[k]).Add(Seq[k] - 0.5f * (Seq[k - 1] + Seq[k + 1]));
				float Z = 0; int32 Nz = 0; for (int32 k = 0; k < Names.Num(); k += 2) { Z += Seq[k]; ++Nz; }
				UE_LOG(LogTemp, Display, TEXT("OPKIT matbench zero line p10 %.3f ms"), Z / FMath::Max(1, Nz));
				for (auto& KV : D) { KV.Value.Sort(); UE_LOG(LogTemp, Display, TEXT("OPKIT matbench %-18s over zero (median of reps) %.3f ms  [min %.3f max %.3f]"), *KV.Key, KV.Value[KV.Value.Num() / 2], KV.Value[0], KV.Value.Last()); }
				return;
			}
			Frames = -1;
		}
		return;
	}
	struct FView { FVector Pos; float Yaw, Pitch, Fov; const TCHAR* Name; };
	static const FView Views[] = {
		{ OA + V(750, 650, 165), -141.f, -3.f, 88.f, TEXT("A_street") },
		{ OA + V(-800, 760, 165), -90.f, 0.f, 80.f, TEXT("A_facade") },
		{ OA + V(900, -500, 165), 180.f, -2.f, 88.f, TEXT("A_lane") },
		{ OA + V(-420, 205, 160), -90.f, 6.f, 70.f, TEXT("A_pilaster_1m") },
		{ OA + V(-1000, 62, 150), -90.f, -4.f, 60.f, TEXT("A_door_30cm") },
		{ OA + V(-590, 55, 175), -90.f, -2.f, 60.f, TEXT("A_window_30cm") },
		{ OB + V(1500, 1900, 170), 215.f, -4.f, 90.f, TEXT("B_court") },
		{ OB + V(1300, 650, 150), 112.f, 3.f, 80.f, TEXT("B_fountain") },
		{ OB + V(1000, 300, 140), 90.f, 12.f, 80.f, TEXT("B_stall_cart") },
		{ OB + V(200, 1000, 160), 0.f, 4.f, 88.f, TEXT("B_east") },
		{ OB + V(1000, 1700, 120), 270.f, 0.f, 60.f, TEXT("B_fountain_30cm") },
		{ OC + V(1100, 1780, 175), 90.f, 3.f, 72.f, TEXT("C_wall_letters_5m") },
		{ OC + V(380, 1780, 175), 90.f, 3.f, 72.f, TEXT("C_wall_letterB_5m") },
		{ OC + V(1750, 1500, 170), 90.f, 6.f, 60.f, TEXT("C_signs_1m") },
		{ OC + V(2500, 1200, 175), 90.f, 4.f, 70.f, TEXT("C_shop_5m") },
		{ OC + V(600, 60, 170), 80.f, -22.f, 62.f, TEXT("C_floor_1m") },
		{ OC + V(1300, -500, 230), 70.f, -3.f, 80.f, TEXT("C_props_5m") },
		{ OC + V(1650, -1500, 380), 90.f, 6.f, 95.f, TEXT("C_towers_20m") },
		{ OC + V(3500, -2200, 200), 90.f, 2.f, 70.f, TEXT("C_bridge_clock_20m") },
		{ OD + V(-370, -370, 165), 45.f, -4.f, 95.f, TEXT("D_inmap_a") },
		{ OD + V(370, -370, 165), 135.f, -4.f, 95.f, TEXT("D_inmap_b") },
		{ ECam(0, 100.f), -47.f, 0.f, 70.f, TEXT("E_s0_1m") },
		{ ECam(1, 100.f), -47.f, 0.f, 70.f, TEXT("E_s1_1m") },
		{ ECam(2, 100.f), -47.f, 0.f, 70.f, TEXT("E_s2_1m") },
		{ ECam(3, 100.f), -47.f, 0.f, 70.f, TEXT("E_s3_1m") },
		{ ECam(4, 100.f), -47.f, 0.f, 70.f, TEXT("E_s4_1m") },
		{ ECam(5, 100.f), -47.f, 0.f, 70.f, TEXT("E_s5_1m") },
		{ ECam(6, 100.f), -47.f, 0.f, 70.f, TEXT("E_s6_1m") },
		{ ECam(7, 100.f), -47.f, 0.f, 70.f, TEXT("E_s7_1m") },
		{ ECam(1, 50.f), -47.f, 0.f, 70.f, TEXT("E_stone_05m") },
		{ ECam(1, 300.f), -47.f, 0.f, 60.f, TEXT("E_stone_3m") },
		{ ECam(0, 50.f), -47.f, 0.f, 70.f, TEXT("E_plaster_05m") },
		{ ECam(3, 50.f), -47.f, 0.f, 70.f, TEXT("E_wood_05m") },
		{ ECam(3, 300.f), -47.f, 0.f, 60.f, TEXT("E_wood_3m") },
		{ ECam(7, 50.f), -47.f, 0.f, 70.f, TEXT("E_paving_05m") },

	};
	constexpr int32 N = UE_ARRAY_COUNT(Views);
	const bool bPerf = FParse::Param(FCommandLine::Get(), TEXT("OPKitPerf"));
	if (!Cam)
	{
		if (W->GetTimeSeconds() < 4.f) return;
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return;
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
		Cam = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (ACameraActor* C = Cast<ACameraActor>(Cam)) C->GetCameraComponent()->bConstrainAspectRatio = false;
		Step = bPerf ? 6 : (FParse::Param(FCommandLine::Get(), TEXT("OPKitGraze")) ? 21 : 0); Wait = 0;
	}
	PC->SetViewTarget(Cam); if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
	if (Step >= N) { if (Wait++ > 5) FPlatformMisc::RequestExit(false); return; }
	const FView& Vw = Views[Step];
	if (ACameraActor* C = Cast<ACameraActor>(Cam)) C->GetCameraComponent()->SetFieldOfView(Vw.Fov);
	Cam->SetActorLocationAndRotation(Vw.Pos, FRotator(Vw.Pitch, Vw.Yaw, 0.f));
	if (bPerf) return;
	++Wait;
	if (Wait == 40)
	{
		FIntPoint Sz = GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint(0, 0);
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/kit_%dx%d_%s.png"), Sz.X, Sz.Y, Vw.Name), false, false);
		UE_LOG(LogTemp, Display, TEXT("OPKIT shot %s"), Vw.Name);
	}
	if (Wait > 52) { ++Step; Wait = 0; }
}

void OPKitShowStart(UWorld* World)
{
	if (!World) return;
	FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	World->SpawnActor<AOPKitShow>(AOPKitShow::StaticClass(), FTransform::Identity, P);
}
