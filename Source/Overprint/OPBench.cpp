#include "OPBench.h"
#if !UE_BUILD_SHIPPING
#include "OPSettings.h"
#include "OPLoading.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPGameState.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "DynamicRHI.h"
#include "PipelineStateCache.h"
#include "UnrealClient.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"

namespace
{
	struct FCfg { FString Name; TFunction<void(FOPSettings&)> Set; bool bHud = false; bool bBurst = false; };

	bool GOn = false, GInit = false, GFinished = false;
	TArray<FCfg> GList;
	int32 GRound = 0, GRounds = 3, GIdx = 0, GStage = 0, GFrames = 0;
	float GSecs = 3.f;
	double GStageStart = 0, GMeasureStart = 0;
	uint32 GCreated0 = 0, GStable = 0;
	double GSettleStart = 0;
	TArray<float> GDt, GGpu;
	TWeakObjectPtr<AActor> GCam;
	FString GOutCsv, GRes;
	bool GShots = true;

	float Pct(TArray<float>& A, float P) { if (A.Num() == 0) return 0.f; A.Sort(); return A[FMath::Clamp((int32)(A.Num() * P), 0, A.Num() - 1)]; }

	void BuildList()
	{
		FString Only; FParse::Value(FCommandLine::Get(), TEXT("OPBenchOnly="), Only);
		TArray<FString> Filter; Only.ParseIntoArray(Filter, TEXT(","));
		auto Add = [&](const FString& N, TFunction<void(FOPSettings&)> F, bool bHud = false, bool bBurst = false)
		{
			if (Filter.Num() && !Filter.Contains(N)) return;
			FCfg C; C.Name = N; C.Set = MoveTemp(F); C.bHud = bHud; C.bBurst = bBurst; GList.Add(MoveTemp(C));
		};
		Add(TEXT("preset_low"), [](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::Low); });
		Add(TEXT("preset_medium"), [](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::Medium); });
		Add(TEXT("preset_high"), [](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); });
		Add(TEXT("preset_ultra"), [](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::Ultra); });
		for (int32 V : { 50, 75, 100, 125, 150 }) Add(FString::Printf(TEXT("scale_%d"), V), [V](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); S.RenderScale = V; });
		for (int32 V = 0; V < 4; ++V) Add(FString::Printf(TEXT("aa_%d"), V), [V](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); S.AA = V; });
		for (int32 V = 0; V < 4; ++V) Add(FString::Printf(TEXT("shadows_%d"), V), [V](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); S.Shadows = V; });
		for (int32 V = 0; V < 3; ++V) Add(FString::Printf(TEXT("decor_%d"), V), [V](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); S.Decor = V; });
		for (int32 V = 0; V < 3; ++V) Add(FString::Printf(TEXT("effects_%d"), V), [V](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); S.Effects = V; }, false, true);
		for (int32 V = 0; V < 3; ++V) Add(FString::Printf(TEXT("postfx_%d"), V), [V](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); S.PostFx = V; });
		Add(TEXT("hud_off"), [](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); }, false);
		Add(TEXT("hud_on"), [](FOPSettings& S) { S.ApplyPreset(EOPGfxPreset::High); }, true);
	}

	void Log(const FString& L)
	{
		UE_LOG(LogTemp, Display, TEXT("OPBENCH %s"), *L);
		FFileHelper::SaveStringToFile(L + TEXT("\n"), *GOutCsv, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	}
}

bool OPBenchHold() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPBench")); return b && !GFinished; }

void OPBenchTick(APlayerController* PC, float Dt)
{
	if (!OPBenchHold() || !PC) return;
	UWorld* W = PC->GetWorld();
	if (!W || !OPLoading::IsLocalReady(W)) return;
	const double Now = FPlatformTime::Seconds();
	if (!GInit)
	{
		if (GStageStart == 0) GStageStart = Now;
		if (Now - GStageStart < 3.0) return;         // pawns spawned, loading screen gone
		AOPMap* Map = AOPMap::Get(W);
		if (!Map) return;
		GInit = true;
		FParse::Value(FCommandLine::Get(), TEXT("OPBenchRounds="), GRounds);
		FParse::Value(FCommandLine::Get(), TEXT("OPBenchSecs="), GSecs);
		GShots = !FParse::Param(FCommandLine::Get(), TEXT("OPBenchNoShots"));
		BuildList();
		FIntPoint Sz(0, 0);
		if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) Sz = GEngine->GameViewport->Viewport->GetSizeXY();
		GRes = FString::Printf(TEXT("%dx%d"), Sz.X, Sz.Y);
		FString Tag; FParse::Value(FCommandLine::Get(), TEXT("OPBenchTag="), Tag);
		GOutCsv = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/bench_%s%s.csv"), *GRes, *Tag);
		IFileManager::Get().Delete(*GOutCsv);
		Log(TEXT("round,name,res,frames,dt_min,dt_med,dt_p95,gpu_min,gpu_med,gpu_p95,settle_s,pso_new"));
		// fixed camera: attackers' spawn, looking at site A
		const FTransform Sp = Map->GetSpawn(EOPTeam::Attack, 2);
		FVector Loc = Sp.GetLocation() + FVector(0, 0, 165.f);
		const FVector Tgt = Map->GetBombsiteCenter(0) + FVector(0, 0, 120.f);
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
		ACameraActor* Cam = W->SpawnActor<ACameraActor>(Loc, (Tgt - Loc).Rotation(), P);
		if (Cam) { Cam->GetCameraComponent()->SetFieldOfView(OPFov(false)); Cam->GetCameraComponent()->bConstrainAspectRatio = false; }
		GCam = Cam;
		GStage = 0; GIdx = 0; GRound = 0;
		UE_LOG(LogTemp, Display, TEXT("OPBENCH start res=%s configs=%d rounds=%d secs=%.1f"), *GRes, GList.Num(), GRounds, GSecs);
	}
	if (AActor* C = GCam.Get()) { PC->SetViewTarget(C); }
	if (GList.Num() == 0 || GRound >= GRounds)
	{
		GFinished = true; UE_LOG(LogTemp, Display, TEXT("OPBENCH finished")); FPlatformMisc::RequestExit(false); return;
	}
	const FCfg& Cfg = GList[GIdx];
	const uint32 Created = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
	switch (GStage)
	{
	case 0:   // apply
	{
		FOPSettings& S = OPS();
		Cfg.Set(S);
		S.DetectPreset();
		OPApplyGraphics(W); OPApplyWorld(W);
		if (PC->MyHUD) PC->MyHUD->bShowHUD = Cfg.bHud;
		GCreated0 = Created; GStable = 0; GSettleStart = Now; GFrames = 0; GStage = 1;
		break;
	}
	case 1:   // settle: wait until no pipeline is being built (changes of AA or shadows may need new ones)
	{
		++GFrames;
		const int32 Pend = (int32)PipelineStateCache::NumActivePrecacheRequests() + PipelineStateCache::GetNumActivePipelinePrecompileTasks();
		static uint32 Last = 0;
		if (Pend == 0 && Created == Last) ++GStable; else GStable = 0;
		Last = Created;
		if ((GStable >= 40 && Now - GSettleStart > 1.0) || Now - GSettleStart > 60.0)
		{
			GDt.Reset(); GGpu.Reset(); GMeasureStart = Now; GStage = 2;
		}
		break;
	}
	case 2:   // measure
	{
		GDt.Add(Dt * 1000.f);
		GGpu.Add((float)FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		if (Now - GMeasureStart >= GSecs)
		{
			const int32 N = GDt.Num();
			TArray<float> D = GDt, G = GGpu;
			const float Dmin = Pct(D, 0.f), Dmed = Pct(D, 0.5f), Dp95 = Pct(D, 0.95f), Gmin = Pct(G, 0.f), Gmed = Pct(G, 0.5f), Gp95 = Pct(G, 0.95f);
			Log(FString::Printf(TEXT("%d,%s,%s,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.1f,%u"), GRound, *Cfg.Name, *GRes, N, Dmin, Dmed, Dp95, Gmin, Gmed, Gp95,
				GMeasureStart - GSettleStart, (uint32)(Created - GCreated0)));
			if (GShots && GRound == 0)
			{
				if (Cfg.bBurst)
				{
					FMath::RandInit(4711);
					if (AActor* C = GCam.Get())
						if (UOPDebrisSubsystem* Sub = W->GetSubsystem<UOPDebrisSubsystem>())
						{
							const FVector L = C->GetActorLocation() + C->GetActorRotation().Vector() * 350.f;
							Sub->Burst(L, L - C->GetActorRotation().Vector() * 100.f, 200);
						}
				}
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/bench_%s_%s.png"), *GRes, *Cfg.Name), Cfg.bHud, false);
				GFrames = 0; GStage = 3;
			}
			else GStage = 4;
		}
		break;
	}
	case 3:   // picture written
		if (++GFrames > 12) GStage = 4;
		break;
	default:
		GStage = 0;
		if (++GIdx >= GList.Num()) { GIdx = 0; ++GRound; }
		break;
	}
}
#endif
