#include "OPEnv.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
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

void AOPEnv::Setup(AOPMap* InMap)
{
	Map = InMap;
	BuildLighting();
	BuildDecor();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTour")) || FParse::Param(FCommandLine::Get(), TEXT("OPPerf"))) SetActorTickEnabled(true);
#endif
}

void AOPEnv::BuildLighting() {}
void AOPEnv::BuildDecor() {}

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
	if (Now - PerfStart < 15.0) return; // warm up: shaders, spawn
	Dts.Add(Dt * 1000.f);
	if (GEngine && GEngine->GameViewport) { if (const FStatUnitData* D = GEngine->GameViewport->GetStatUnitData()) Gpus.Add(D->RawGPUFrameTime[0]); }
	if (Now - PerfStart > 25.0)
	{
		bPerfDone = true;
		auto Stat = [](TArray<float>& A, float& Avg, float& Min, float& P95)
		{
			A.Sort(); Avg = 0; for (float V : A) Avg += V; Avg /= FMath::Max(1, A.Num()); Min = A.Num() ? A[0] : 0; P95 = A.Num() ? A[(int32)(A.Num() * 0.95f)] : 0;
		};
		float A1, M1, P1, A2, M2, P2; Stat(Dts, A1, M1, P1); Stat(Gpus, A2, M2, P2);
		UE_LOG(LogTemp, Display, TEXT("OPPERF frames %d  frame dt ms avg %.2f min %.2f p95 %.2f | gpu ms avg %.2f min %.2f p95 %.2f"), Dts.Num(), A1, M1, P1, A2, M2, P2);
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
		{ 40.f, 8.f, 0.f, -3.f, TEXT("siteA") },
		{ 40.f, 39.f, 0.f, -3.f, TEXT("siteB") },
		{ 14.f, 23.5f, 0.f, -2.f, TEXT("mid") },
		{ 14.f, 7.5f, 0.f, -2.f, TEXT("lane") },
		{ 24.f, 14.f, 90.f, -2.f, TEXT("connector") },
		{ 33.f, 23.5f, -90.f, -2.f, TEXT("wall") },
	};
	constexpr int32 N = UE_ARRAY_COUNT(Views);
	if (!bTourInit)
	{
		if (W->GetTimeSeconds() < 4.f) return;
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
