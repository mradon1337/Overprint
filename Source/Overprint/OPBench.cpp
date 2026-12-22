#include "OPBench.h"
#if !UE_BUILD_SHIPPING
#include "OPSettings.h"
#include "OPLoading.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPGameState.h"
#include "OPFx.h"
#include "OPGrenade.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "RenderTimer.h"
#include "GameFramework/WorldSettings.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "OPVisuals.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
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

namespace
{
	bool FxShowOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPFxShow")); return b; }
	bool FxBenchOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPFxBench")); return b; }
	bool GFxDone = false;
}

bool OPBenchHold() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPBench")); return (b && !GFinished) || ((FxShowOn() || FxBenchOn()) && !GFxDone); }

namespace { bool FxTick(APlayerController* PC, float Dt); }

void OPBenchTick(APlayerController* PC, float Dt)
{
	if (!OPBenchHold() || !PC) return;
	if (FxShowOn() || FxBenchOn()) { FxTick(PC, Dt); return; }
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

// ================================================================ effects: -OPFxShow (pictures over time) and -OPFxBench (A-B-A-B cost)

namespace
{
	struct FScene
	{
		FString Name; TArray<float> Times;
		float Dilation = 0.1f; float Settle = 0.4f; bool bPawnView = false;
		TFunction<void(UWorld*, AOPMap*, APlayerController*, ACameraActor*)> Setup;     // camera, state
		TFunction<void(UWorld*, AOPMap*, APlayerController*)> Trigger;                  // the effect (world time T0 = now)
		TFunction<void(UWorld*)> Cleanup;
	};
	TArray<FScene> GScenes;
	int32 GSc = 0, GSk = 0, GSStage = 0, GSFrames = 0;
	double GSReal0 = 0, GST0 = 0;
	TWeakObjectPtr<ACameraActor> GFxCam;
	FVector GWallP = FVector::ZeroVector, GWallN = FVector(1, 0, 0), GGroundP = FVector::ZeroVector, GBase = FVector::ZeroVector;
	EOPSurface GWallSurf = EOPSurface::Plaster;
	TWeakObjectPtr<AOPSmoke> GSmoke, GSmoke2;
	TWeakObjectPtr<AOPCharacter> GTpChar;

	bool FindWall(UWorld* W, const FVector& Base)
	{
		float BestD = 0.f;
		for (int32 r = 0; r < 3; ++r)
			for (int32 k = 0; k < 24; ++k)
			{
				const float A = k * 15.f * PI / 180.f;
				const FVector S = Base + FVector(0, 0, 140.f + r * 60.f), E = S + FVector(FMath::Cos(A), FMath::Sin(A), 0) * 2200.f;
				FHitResult H;
				if (W->LineTraceSingleByChannel(H, S, E, OP_TRACE_SHOT) && FMath::Abs(H.ImpactNormal.Z) < 0.2f && H.Distance > 500.f && H.Distance > BestD && !Cast<AOPBreakable>(H.GetActor()))
				{ BestD = H.Distance; GWallP = H.ImpactPoint; GWallN = H.ImpactNormal; GWallSurf = OPFx::SurfaceOf(H); }
			}
		return BestD > 0.f;
	}

	void Aim(ACameraActor* C, const FVector& From, const FVector& To) { if (C) { C->SetActorLocation(From); C->SetActorRotation((To - From).Rotation()); } }


	/** A free standing position at ~Dist from C with a clear view of C: floor below, nothing around the eyes, no wall on the way. */
	FVector FindCamSpot(UWorld* W, const FVector& C, float Dist)
	{
		FVector Best = C + FVector(-Dist, 0, 170.f); float BestScore = -1.f;
		for (int32 k = 0; k < 36; ++k)
		{
			const float A = k * 10.f * PI / 180.f;
			FVector P = C + FVector(FMath::Cos(A), FMath::Sin(A), 0) * Dist; P.Z = C.Z + 170.f;
			FHitResult H;
			if (!W->LineTraceSingleByChannel(H, P, P - FVector(0, 0, 400), ECC_Visibility)) continue;      // floor below
			if (FMath::Abs(H.ImpactPoint.Z - C.Z) > 40.f) continue;                                // same level as the smoke
			FCollisionShape Sh = FCollisionShape::MakeSphere(40.f);
			if (W->OverlapBlockingTestByChannel(P, FQuat::Identity, ECC_Visibility, Sh)) continue;         // not inside a crate or wall
			if (W->LineTraceSingleByChannel(H, P, C + FVector(0, 0, 150), ECC_Visibility)) continue;       // clear view of the smoke
			// prefer places with a long free view behind the smoke so the sky / far walls frame it
			const float Score = 1.f;
			if (Score > BestScore) { BestScore = Score; Best = P; break; }
		}
		return Best;
	}

	void BuildScenes()
	{
		FString Only; FParse::Value(FCommandLine::Get(), TEXT("OPFxOnly="), Only);
		TArray<FString> Filter; Only.ParseIntoArray(Filter, TEXT("+"));
		auto Add = [&](FScene S) { if (Filter.Num() == 0 || Filter.Contains(S.Name)) GScenes.Add(MoveTemp(S)); };
		const TArray<float> Series = { 0.f, 0.03f, 0.06f, 0.12f, 0.25f, 0.5f };
		auto Impact = [&](const FString& Name, float Dist, EOPWeaponId Wp)
		{
			FScene S; S.Name = Name; S.Times = Series;
			S.Setup = [Dist](UWorld*, AOPMap*, APlayerController*, ACameraActor* C) { Aim(C, GWallP + GWallN * Dist + FVector(0, 0, 25), GWallP); };
			S.Trigger = [Wp](UWorld* W, AOPMap*, APlayerController*)
			{
				FMath::RandInit(77);
				const FVector T = GWallN.Cross(FVector(0, 0, 1)).GetSafeNormal();
				for (int32 i = 0; i < 3; ++i)
				{
					const FVector P = GWallP + T * (i - 1) * 14.f + FVector(0, 0, (i - 1) * 6.f);
					OPFx::Impact(W, P, GWallN, GWallSurf, Wp);
				}
				OPFx::Tracer(W, GWallP + GWallN * 600.f + T * 90.f - FVector(0, 0, 40), GWallP, false, Wp);
			};
			Add(S);
		};
		Impact(TEXT("impact_near"), 160.f, EOPWeaponId::HeavyRifle);
		Impact(TEXT("impact_mid"), 450.f, EOPWeaponId::HeavyRifle);
		Impact(TEXT("impact_far"), 1400.f, EOPWeaponId::QuietRifle);
		{
			FScene S; S.Name = TEXT("impact_ground"); S.Times = Series;
			S.Setup = [](UWorld* W, AOPMap*, APlayerController*, ACameraActor* C) { Aim(C, GGroundP + FVector(-140, 40, 90), GGroundP); };
			S.Trigger = [](UWorld* W, AOPMap*, APlayerController*) { FMath::RandInit(5); OPFx::Impact(W, GGroundP, FVector(0, 0, 1), EOPSurface::Ground, EOPWeaponId::HeavyRifle); OPFx::Impact(W, GGroundP + FVector(20, 10, 0), FVector(0, 0, 1), EOPSurface::Ground, EOPWeaponId::SMG); };
			Add(S);
		}
		for (int32 h = 0; h < 2; ++h)
		{
			FScene S; S.Name = h ? TEXT("hit_head") : TEXT("hit_body"); S.Times = Series;
			S.Setup = [](UWorld*, AOPMap*, APlayerController*, ACameraActor* C) { Aim(C, GWallP + GWallN * 520.f + FVector(0, 0, 150), GWallP + GWallN * 300.f + FVector(0, 0, 150)); };
			S.Trigger = [h](UWorld* W, AOPMap*, APlayerController*) { FMath::RandInit(9); OPFx::BodyHit(W, GWallP + GWallN * 300.f + FVector(0, 0, 150), -GWallN, h == 1); };
			Add(S);
		}
		{
			FScene S; S.Name = TEXT("flash_pop"); S.Times = Series;
			S.Setup = [](UWorld*, AOPMap*, APlayerController*, ACameraActor* C) { Aim(C, GWallP + GWallN * 700.f + FVector(0, 0, 170), GWallP + GWallN * 300.f + FVector(0, 0, 160)); };
			S.Trigger = [](UWorld* W, AOPMap*, APlayerController*) { FMath::RandInit(3); OPFx::FlashPop(W, GWallP + GWallN * 300.f + FVector(0, 0, 160)); };
			Add(S);
		}
		{
			FScene S; S.Name = TEXT("bomb_blast"); S.Times = { 0.f, 0.06f, 0.15f, 0.3f, 0.6f, 1.2f, 2.5f }; S.Dilation = 0.15f;
			S.Setup = [](UWorld*, AOPMap*, APlayerController*, ACameraActor* C) { Aim(C, GWallP + GWallN * 1400.f + FVector(0, 0, 350), GWallP + GWallN * 450.f + FVector(0, 0, 330)); };
			S.Trigger = [](UWorld* W, AOPMap*, APlayerController*) { FMath::RandInit(1); { FHitResult Hg; FVector Gp = GWallP + GWallN * 450.f; if (W->LineTraceSingleByChannel(Hg, Gp + FVector(0, 0, 200), Gp - FVector(0, 0, 400), OP_TRACE_SHOT)) Gp = Hg.ImpactPoint; OPFx::BombBlast(W, Gp + FVector(0, 0, 6)); } };
			Add(S);
		}
		{
			FScene S; S.Name = TEXT("charge_wall"); S.Times = { 0.f, 0.05f, 0.12f, 0.25f, 0.5f, 1.0f };
			S.Setup = [](UWorld*, AOPMap*, APlayerController*, ACameraActor* C) { Aim(C, GWallP + GWallN * 380 + FVector(0, 0, 20), GWallP); };
			S.Trigger = [](UWorld* W, AOPMap*, APlayerController*) { FMath::RandInit(2); OPFx::ChargeBlast(W, GWallP + GWallN * 5.f, GWallN); };
			Add(S);
		}
		{
			FScene S; S.Name = TEXT("wall_break"); S.Times = { 0.f, 0.05f, 0.12f, 0.25f, 0.5f, 1.0f };
			S.Setup = [](UWorld* W, AOPMap* M, APlayerController*, ACameraActor* C)
			{
				AOPBreakable* Best = nullptr; float BD = 1e9f;
				for (AOPBreakable* B : M->GetBreakables()) { const float D = FVector::Dist(B->GetActorLocation(), GBase); if (B && D < BD) { BD = D; Best = B; } }
				if (Best) { GWallP = Best->GetActorLocation(); GWallN = FVector(0, -1, 0); Aim(C, GWallP + FVector(0, -420, 40), GWallP); }
			};
			S.Trigger = [](UWorld* W, AOPMap* M, APlayerController*)
			{
				for (AOPBreakable* B : M->GetBreakables()) if (B && FVector::Dist(B->GetActorLocation(), GWallP) < 5.f) { B->ServerBreak(GWallP, 90.f); break; }
			};
			Add(S);
		}
		{
			// smoke scenes: camera placement relative to the smoke on the ground (GGroundP); wall scene next to a wall
			struct FSm { const TCHAR* Name; int32 Kind; };
			static const FSm Defs[] = { {TEXT("smoke_out5"), 0}, {TEXT("smoke_out15"), 1}, {TEXT("smoke_out30"), 2}, {TEXT("smoke_edge_stand"), 3}, {TEXT("smoke_edge_crouch"), 4}, {TEXT("smoke_in"), 5}, {TEXT("smoke_two"), 6}, {TEXT("smoke_wall"), 7} };
			for (const FSm& D : Defs)
			{
				const int32 k = D.Kind;
				FScene S; S.Name = D.Name; S.Times = { 0.f, 0.3f, 0.6f, 1.0f, 3.0f, 17.0f, 17.8f, 18.5f }; S.Dilation = 0.5f; S.Settle = 0.3f;
				S.Setup = [k](UWorld* W, AOPMap*, APlayerController*, ACameraActor* C)
				{
					const FVector Ctr = GGroundP + FVector(0, 0, 150);
					if (k == 0) Aim(C, FindCamSpot(W, GGroundP, 500.f), Ctr + FVector(0, 0, 40));
					else if (k == 1) Aim(C, FindCamSpot(W, GGroundP, 1500.f), Ctr);
					else if (k == 2) Aim(C, FindCamSpot(W, GGroundP, 3000.f), Ctr);
					else if (k == 3) Aim(C, GGroundP + FVector(-420, 0, 170), GGroundP + FVector(0, 0, 100));
					else if (k == 4) Aim(C, GGroundP + FVector(-420, 0, 25), GGroundP + FVector(0, 0, 25));
					else if (k == 5) Aim(C, Ctr + FVector(40, 0, 20), Ctr + FVector(300, 80, 0));
					else if (k == 6) Aim(C, GGroundP + FVector(-900, 0, 200), Ctr);
					else { FVector P = GWallP + GWallN * 200.f; FHitResult H; if (W->LineTraceSingleByChannel(H, P + FVector(0, 0, 200), P - FVector(0, 0, 400), OP_TRACE_SHOT)) P = H.ImpactPoint; const FVector T = GWallN.Cross(FVector(0, 0, 1)).GetSafeNormal(); Aim(C, P + GWallN * 700.f + T * 500.f + FVector(0, 0, 190), P + FVector(0, 0, 150)); }
				};
				S.Trigger = [k](UWorld* W, AOPMap*, APlayerController*)
				{
					FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					FVector At = GGroundP;
					if (k == 7) { At = GWallP + GWallN * 200.f; FHitResult H; if (W->LineTraceSingleByChannel(H, At + FVector(0, 0, 200), At - FVector(0, 0, 400), OP_TRACE_SHOT)) At = H.ImpactPoint; }
					GSmoke = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), At, FRotator::ZeroRotator, P);
					if (k == 6) GSmoke2 = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), GGroundP + FVector(330, 150, 0), FRotator::ZeroRotator, P);
				};
				S.Cleanup = [](UWorld*) { if (GSmoke.IsValid()) GSmoke->Destroy(); if (GSmoke2.IsValid()) GSmoke2->Destroy(); };
				Add(S);
			}
		}
		{
			// third person muzzle flash: another character from the front; shell ejection: the player's own camera
			FScene S; S.Name = TEXT("muzzle_tp"); S.Times = { 0.f, 0.015f, 0.03f, 0.05f, 0.08f }; S.Dilation = 0.05f; S.Settle = 0.6f;
			S.Setup = [](UWorld* W, AOPMap*, APlayerController* PC, ACameraActor* C)
			{
				for (TActorIterator<AOPCharacter> It(W); It; ++It)
					if (*It != PC->GetPawn() && It->IsAlive())
					{
						GTpChar = *It;
						const FVector Ey = It->GetActorLocation() + FVector(0, 0, 50.f), F = It->GetActorForwardVector();
						Aim(C, Ey + F * 230.f + It->GetActorRightVector() * 60.f, Ey + F * 40.f);
						break;
					}
				if (!GTpChar.IsValid()) if (AOPCharacter* Me = Cast<AOPCharacter>(PC->GetPawn()))
				{
					GTpChar = Me;
					const FVector Ey = Me->GetActorLocation() + FVector(0, 0, 50.f), F = Me->GetActorForwardVector();
					Aim(C, Ey + F * 230.f + Me->GetActorRightVector() * 60.f, Ey + F * 40.f);
				}
			};
			S.Trigger = [](UWorld*, AOPMap*, APlayerController*) { FMath::RandInit(21); if (GTpChar.IsValid()) GTpChar->OnShotVisual(); };
			Add(S);
		}
		{
			FScene S; S.Name = TEXT("shell"); S.Times = { 0.f, 0.05f, 0.1f, 0.2f, 0.35f, 0.6f }; S.Dilation = 0.15f; S.bPawnView = true; S.Settle = 1.0f;
			S.Setup = [](UWorld*, AOPMap*, APlayerController* PC, ACameraActor*) { if (AOPCharacter* C = Cast<AOPCharacter>(PC->GetPawn())) if (C->Weapon) { C->Weapon->Primary = EOPWeaponId::HeavyRifle; C->Weapon->SelectSlot(EOPSlot::Primary); } };
			S.Trigger = [](UWorld* W, AOPMap*, APlayerController* PC)
			{
				FMath::RandInit(31);
				if (AOPCharacter* C = Cast<AOPCharacter>(PC->GetPawn()))
				{
					C->OnShotVisual();
					const FRotator CR = PC->GetControlRotation();
					const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
					for (int32 i = 0; i < 3; ++i) OPFx::Shell(W, Cam, FRotationMatrix(CR).GetScaledAxis(EAxis::Y), FRotationMatrix(CR).GetScaledAxis(EAxis::Z), FRotationMatrix(CR).GetScaledAxis(EAxis::X));
				}
			};
			Add(S);
		}
		const EOPWeaponId Ws[] = { EOPWeaponId::Pistol, EOPWeaponId::SMG, EOPWeaponId::QuietRifle, EOPWeaponId::HeavyRifle, EOPWeaponId::Sniper };
		const TCHAR* Wn[] = { TEXT("pistol"), TEXT("smg"), TEXT("quiet"), TEXT("heavy"), TEXT("sniper") };
		for (int32 i = 0; i < 5; ++i)
		{
			FScene S; S.Name = FString::Printf(TEXT("muzzle_%s"), Wn[i]); S.Times = { 0.f, 0.015f, 0.03f, 0.045f }; S.Dilation = 0.05f; S.bPawnView = true; S.Settle = 1.2f;
			const EOPWeaponId Id = Ws[i];
			S.Setup = [Id](UWorld*, AOPMap*, APlayerController* PC, ACameraActor*)
			{
				if (AOPCharacter* C = Cast<AOPCharacter>(PC->GetPawn()))
					if (C->Weapon) { if (Id == EOPWeaponId::Pistol) C->Weapon->SelectSlot(EOPSlot::Pistol); else { C->Weapon->Primary = Id; C->Weapon->SelectSlot(EOPSlot::Primary); } }
			};
			S.Trigger = [](UWorld*, AOPMap*, APlayerController* PC) { FMath::RandInit(11); if (AOPCharacter* C = Cast<AOPCharacter>(PC->GetPawn())) C->OnShotVisual(); };
			Add(S);
		}
	}


	/** -OPFxSmokeTest: analytic line of sight against the traced render mesh of the 16 instanced spheres. */
	void SmokeCoverageTest(UWorld* W)
	{
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOPSmoke* Sm = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), GGroundP, FRotator::ZeroRotator, P);
		if (!Sm) { UE_LOG(LogTemp, Display, TEXT("OPSMOKETEST FAIL no smoke")); return; }
		Sm->ForceFullGrowthForTest();
		UStaticMesh* M = OPSphere();
		const FStaticMeshLODResources& L = M->GetRenderData()->LODResources[0];
		TArray<FVector> V; TArray<uint32> I;
		if (!L.IndexBuffer.GetAllowCPUAccess() || !L.VertexBuffers.PositionVertexBuffer.GetAllowCPUAccess()) { UE_LOG(LogTemp, Display, TEXT("OPSMOKETEST SKIP no CPU access to the mesh")); Sm->Destroy(); return; }
		for (uint32 i = 0; i < L.VertexBuffers.PositionVertexBuffer.GetNumVertices(); ++i) V.Add((FVector)L.VertexBuffers.PositionVertexBuffer.VertexPosition(i));
		{ FIndexArrayView IV = L.IndexBuffer.GetArrayView(); for (int32 i = 0; i < IV.Num(); ++i) I.Add(IV[i]); }
		const FVector O = Sm->GetActorLocation();
		// the instances: same transforms the renderer uses (world space, at full growth)
		TArray<FTransform> Tr; UInstancedStaticMeshComponent* IC = Sm->GetInstances();
		for (int32 i = 0; i < IC->GetInstanceCount(); ++i) { FTransform T; IC->GetInstanceTransform(i, T, false); T.AddToTranslation(O); Tr.Add(T); }
		int32 Mism = 0, Blocked = 0; const int32 N = 2000;
		FRandomStream R(4242);
		for (int32 n = 0; n < N; ++n)
		{
			auto Pt = [&]() { const FVector D = R.VRand(); return O + FVector(0, 0, 150) + FVector(D.X, D.Y, FMath::Abs(D.Z)) * R.FRandRange(450.f, 900.f); };
			const FVector A = Pt(), B = Pt();
			const bool bAn = Sm->BlocksSegment(A, B);
			bool bMesh = false;
			for (const FTransform& T : Tr)
			{
				const FVector a = T.InverseTransformPosition(A), b = T.InverseTransformPosition(B), d = b - a;
				for (int32 t = 0; t + 2 < I.Num() && !bMesh; t += 3)
				{
					const FVector& v0 = V[I[t]]; const FVector e1 = V[I[t + 1]] - v0, e2 = V[I[t + 2]] - v0;
					const FVector pv = FVector::CrossProduct(d, e2); const double det = FVector::DotProduct(e1, pv);
					if (FMath::Abs(det) < 1e-9) continue;
					const FVector tv = a - v0; const double u = FVector::DotProduct(tv, pv) / det; if (u < 0 || u > 1) continue;
					const FVector qv = FVector::CrossProduct(tv, e1); const double v = FVector::DotProduct(d, qv) / det; if (v < 0 || u + v > 1) continue;
					const double tt = FVector::DotProduct(e2, qv) / det; if (tt >= 0 && tt <= 1) bMesh = true;
				}
				if (bMesh) break;
			}
			if (bAn) ++Blocked;
			if (bAn != bMesh) ++Mism;
		}
		UE_LOG(LogTemp, Display, TEXT("OPSMOKETEST segments=%d blocked=%d mismatches=%d (%.2f %%)"), N, Blocked, Mism, 100.0 * Mism / N);
		Sm->Destroy();
	}

	/** -OPFxHitch: frame time right after the first and the later occurrences of shot / smoke / explosion / flash / wall break. */
	bool HitchTick(UWorld* W, APlayerController* PC, AOPMap* Map, float Dt)
	{
		static int32 Ev = 0, Round = 0, Fr = 0, Stage = 0; static float Mx = 0.f, Base = 0.f; static double T0 = 0; static int32 BaseN = 0;
		const double Now = FPlatformTime::Seconds();
		static const TCHAR* Names[] = { TEXT("shot"), TEXT("impact"), TEXT("smoke"), TEXT("bomb_blast"), TEXT("flash_pop"), TEXT("wall_break") };
		if (T0 == 0) T0 = Now;
		if (Now - T0 < 3.0) return true;                    // settle after loading
		if (Stage == 0) { Mx = 0.f; Fr = 0; Stage = 1; }
		if (Stage == 1)                                      // 20 quiet frames, then the event, then 30 frames of watching
		{
			++Fr;
			if (Fr == 5 && Ev == 5) for (AOPBreakable* B : Map->GetBreakables()) if (B) B->ServerReset();
			if (Fr > 20 && Fr < 26) UE_LOG(LogTemp, Display, TEXT("OPHITCH   frame +%d %.2f ms"), Fr - 20, Dt * 1000.f);
			if (Fr == 20)
			{
				FMath::RandInit(3);
				const FVector T = GWallN.Cross(FVector(0, 0, 1)).GetSafeNormal();
				switch (Ev)
				{
				case 0: { if (AOPCharacter* C = Cast<AOPCharacter>(PC->GetPawn())) C->OnShotVisual(); OPFx::Tracer(W, GWallP + GWallN * 600.f + T * 90.f - FVector(0, 0, 40), GWallP, true, EOPWeaponId::HeavyRifle); break; }
				case 1: OPFx::Impact(W, GWallP, GWallN, GWallSurf, EOPWeaponId::HeavyRifle); OPFx::BodyHit(W, GWallP + GWallN * 200.f + FVector(0, 0, 100), -GWallN, true); break;
				case 2: { FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; GSmoke = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), GGroundP, FRotator::ZeroRotator, P); break; }
				case 3: OPFx::BombBlast(W, (GWallP + GWallN * 600.f + FVector(0, 0, 6))); break;
				case 4: OPFx::FlashPop(W, GWallP + GWallN * 300.f + FVector(0, 0, 160)); break;
				default: for (AOPBreakable* B : Map->GetBreakables()) if (B && FVector::Dist(B->GetActorLocation(), GWallP) < 400.f) { const double Tb = FPlatformTime::Seconds(); B->ServerBreak(B->GetActorLocation(), 90.f); UE_LOG(LogTemp, Display, TEXT("OPHITCH break call %.2f ms"), (FPlatformTime::Seconds() - Tb) * 1000.0); break; }
				}
			}
			if (Fr > 20) Mx = FMath::Max(Mx, Dt * 1000.f); else Base = FMath::Max(Base, Fr > 5 ? Dt * 1000.f : 0.f);
			if (Fr >= 50)
			{
				UE_LOG(LogTemp, Display, TEXT("OPHITCH round %d %s max_frame_ms_after=%.2f max_before=%.2f"), Round, Names[Ev], Mx, Base);
				Base = 0.f; Stage = 0; if (GSmoke.IsValid() && Ev == 2) GSmoke->Destroy();
				if (++Ev >= 6) { Ev = 0; if (++Round >= 3) { GFxDone = true; FPlatformMisc::RequestExit(false); } }
			}
		}
		return true;
	}

	// ---- cost benchmark
	struct FFxPhase { FString Name; bool bFx; double Secs; };
	TArray<FFxPhase> GPhases; int32 GPh = 0, GPRound = 0, GPRounds = 4, GPStage = 0, GPFr = 0;
	double GPT0 = 0, GFxCpu = 0; int32 GFxCpuFrames = 0;
	TArray<float> GPDt, GPGpu, GPGame, GPRender, GPCpuFx;
	FVector GBlastP = FVector::ZeroVector; FString GPCsv; double GFxAcc = 0, GShotAcc = 0, GChargeAcc = 0, GBombAcc = 0;
	int32 GBenchMode = 0;   // 0 fight (effects only), 1 destruction, 2 all together, 3 smoke inside
	TArray<TWeakObjectPtr<AOPBreakable>> GWalls;

	void FxLog(const FString& L) { UE_LOG(LogTemp, Display, TEXT("OPFXBENCH %s"), *L); FFileHelper::SaveStringToFile(L + TEXT("\n"), *GPCsv, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append); }

	/** One frame of heavy combat: 10 shooters x 10 shots/s into walls, some at players, a charge every 2 s, the bomb every 6 s. */
	void FightFrame(UWorld* W, float Dt, bool bFx, bool bDestroy, bool bBlast = false)
	{
		if (bBlast) { GBombAcc += Dt; if (GBombAcc > 1.4) { GBombAcc = 0; if (bFx) { OPFx::BombBlast(W, GBlastP); OPFx::ChargeBlast(W, GBlastP + FVector(300, 0, 100), FVector(-1, 0, 0)); } } return; }
		const double T0 = FPlatformTime::Seconds();
		GShotAcc += Dt * 100.0;
		while (GShotAcc >= 1.0)
		{
			GShotAcc -= 1.0;
			const FVector T = GWallN.Cross(FVector(0, 0, 1)).GetSafeNormal();
			const FVector P = GWallP + T * FMath::FRandRange(-400.f, 400.f) + FVector(0, 0, FMath::FRandRange(-60.f, 80.f));
			const FVector From = P + GWallN * FMath::FRandRange(500.f, 1800.f) + T * FMath::FRandRange(-200.f, 200.f);
			if (bFx)
			{
				OPFx::Tracer(W, From, P, false, EOPWeaponId::HeavyRifle);
				if (FMath::FRand() < 0.2f) OPFx::BodyHit(W, P, -GWallN, FMath::FRand() < 0.2f); else OPFx::Impact(W, P, GWallN, GWallSurf, EOPWeaponId::HeavyRifle);
			}
		}
		GChargeAcc += Dt; GBombAcc += Dt;
		if (GChargeAcc > 2.0) { GChargeAcc = 0; if (bFx) OPFx::ChargeBlast(W, GWallP + GWallN * 5.f, GWallN); }
		if (GBombAcc > 6.0) { GBombAcc = 0; if (bFx) OPFx::BombBlast(W, GGroundP); }
		GFxCpu += (FPlatformTime::Seconds() - T0) * 1000.0;
		if (bDestroy)
		{
			const double T1 = FPlatformTime::Seconds();
			GFxAcc += Dt * 100.0;
			while (GFxAcc >= 1.0 && GWalls.Num())
			{
				GFxAcc -= 1.0;
				if (AOPBreakable* B = GWalls[FMath::RandRange(0, GWalls.Num() - 1)].Get())
					B->ServerBreak(B->GetActorLocation() + FVector(FMath::FRandRange(-1.f, 1.f) * B->GetSize().X * 0.5f, FMath::FRandRange(-1.f, 1.f) * B->GetSize().Y * 0.5f, FMath::FRandRange(-1.f, 1.f) * B->GetSize().Z * 0.5f), 14.f);
			}
			GBombAcc += 0.f;
			static double ChargeD = 0; ChargeD += Dt;
			if (ChargeD > 2.0) { ChargeD = 0; if (GWalls.Num()) if (AOPBreakable* B = GWalls[FMath::RandRange(0, GWalls.Num() - 1)].Get()) B->ServerBreak(B->GetActorLocation(), 160.f); }
			GFxCpu += (FPlatformTime::Seconds() - T1) * 1000.0;
		}
	}

	bool FxTick(APlayerController* PC, float Dt)
	{
		UWorld* W = PC->GetWorld();
		if (!W || !OPLoading::IsLocalReady(W)) return false;
		AOPMap* Map = AOPMap::Get(W);
		if (!Map) return false;
		const double Now = FPlatformTime::Seconds();
		static double Start = 0; if (Start == 0) Start = Now;
		if (Now - Start < 4.0) return false;
		static bool bInit = false;
		if (!bInit)
		{
			bInit = true;
			GBase = Map->GetBombsiteCenter(0);
			FindWall(W, GBase);
			GGroundP = GBase + FVector(0, 0, 2);
			GBlastP = GGroundP;
			{ FHitResult H; if (W->LineTraceSingleByChannel(H, GBase + FVector(0, 0, 200), GBase - FVector(0, 0, 400), OP_TRACE_SHOT)) GGroundP = H.ImpactPoint; }
			const FTransform Sp = Map->GetSpawn(EOPTeam::Attack, 2);
			FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
			GFxCam = W->SpawnActor<ACameraActor>(Sp.GetLocation() + FVector(0, 0, 165), FRotator::ZeroRotator, P);
			if (GFxCam.IsValid()) { GFxCam->GetCameraComponent()->SetFieldOfView(OPFov(false)); GFxCam->GetCameraComponent()->bConstrainAspectRatio = false; }
			if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
			OPS().ApplyPreset(EOPGfxPreset::High);
			FString E; if (FParse::Value(FCommandLine::Get(), TEXT("OPFxEffects="), E)) OPS().Effects = FCString::Atoi(*E);
			OPApplyGraphics(W); OPApplyWorld(W);
			{ FHitResult Hg; const FVector Gp = GWallP + GWallN * 600.f; GBlastP = Gp; if (W->LineTraceSingleByChannel(Hg, Gp + FVector(0, 0, 200), Gp - FVector(0, 0, 400), OP_TRACE_SHOT)) GBlastP = Hg.ImpactPoint + FVector(0, 0, 6); }
			if (FParse::Param(FCommandLine::Get(), TEXT("OPFxSmokeTest"))) { SmokeCoverageTest(W); GFxDone = true; FPlatformMisc::RequestExit(false); return true; }
			if (FxShowOn()) BuildScenes();
			else
			{
				FParse::Value(FCommandLine::Get(), TEXT("OPFxRounds="), GPRounds);
				FIntPoint Sz(0, 0); if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) Sz = GEngine->GameViewport->Viewport->GetSizeXY();
				FString Tag; FParse::Value(FCommandLine::Get(), TEXT("OPFxTag="), Tag);
				GPCsv = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/fxbench_%dx%d%s.csv"), Sz.X, Sz.Y, *Tag);
				IFileManager::Get().Delete(*GPCsv);
				FxLog(TEXT("round,phase,fx,frames,dt_min,dt_med,dt_p99,dt_max,gpu_min,gpu_med,gpu_p99,game_med,game_p99,game_max,render_med,render_p99,fxcpu_ms_per_frame,spawned"));
				for (AOPBreakable* B : Map->GetBreakables()) if (B && FVector::Dist(B->GetActorLocation(), GBase) < 3500.f) GWalls.Add(B);
				// scene for the fight: the camera at the wall seen in the show scenes
				Aim(GFxCam.Get(), GWallP + GWallN * 650.f + FVector(0, 0, 30), GWallP);
				FString Only; FParse::Value(FCommandLine::Get(), TEXT("OPFxOnly="), Only);
				auto Ph = [&](const TCHAR* N, bool b, double S) { if (Only.IsEmpty() || Only.Contains(N)) GPhases.Add({ N, b, S }); };
				Ph(TEXT("fight"), true, 4.0);
				Ph(TEXT("nofight"), false, 4.0);
				Ph(TEXT("destroy"), false, 4.0);       // destruction only: ServerBreak storm without the effects
				Ph(TEXT("destroy_fx"), true, 4.0);     // everything together
				Ph(TEXT("blast"), true, 6.0);
				Ph(TEXT("noblast"), false, 6.0);
				Ph(TEXT("smoke_in"), true, 3.0);
				Ph(TEXT("smoke_out"), false, 3.0);
				Ph(TEXT("smoke_two"), true, 3.0);      // two smokes seen from 10 m
			}
		}
		if (AActor* C = GFxCam.Get()) { if (!(GSc < GScenes.Num() && GScenes[GSc].bPawnView)) PC->SetViewTarget(C); }

		if (FParse::Param(FCommandLine::Get(), TEXT("OPFxHitch"))) return HitchTick(W, PC, Map, Dt);

		if (FxShowOn())
		{
			if (GSc >= GScenes.Num()) { GFxDone = true; if (W->GetWorldSettings()) W->GetWorldSettings()->SetTimeDilation(1.f); UE_LOG(LogTemp, Display, TEXT("OPFXSHOW finished")); FPlatformMisc::RequestExit(false); return true; }
			FScene& S = GScenes[GSc];
			if (S.bPawnView) { if (APawn* Pw = PC->GetPawn()) PC->SetViewTarget(Pw); }
			switch (GSStage)
			{
			case 0:
				W->GetWorldSettings()->SetTimeDilation(1.f);
				S.Setup(W, Map, PC, GFxCam.Get());
				GSReal0 = Now; GSStage = 1; break;
			case 1:
				if (Now - GSReal0 > S.Settle + 0.3)
				{
					W->GetWorldSettings()->SetTimeDilation(S.Dilation);
					S.Trigger(W, Map, PC);
					GST0 = W->GetTimeSeconds(); GSk = 0; GSStage = 2; GSFrames = 0;
				}
				break;
			case 2:
				if (GSk >= S.Times.Num()) { if (S.Cleanup) S.Cleanup(W); W->GetWorldSettings()->SetTimeDilation(1.f); GSStage = 4; GSReal0 = Now; break; }
				if (W->GetTimeSeconds() - GST0 >= S.Times[GSk])
				{
					const double Ms = (W->GetTimeSeconds() - GST0) * 1000.0;
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/fx_%s_%04d.png"), *S.Name, (int32)FMath::RoundToInt(S.Times[GSk] * 1000.f)), false, false);
					UE_LOG(LogTemp, Display, TEXT("OPFXSHOW %s t=%.1f ms"), *S.Name, Ms);
					GSFrames = 0; GSStage = 3;
				}
				break;
			case 3:
				if (++GSFrames > 8) { ++GSk; GSStage = 2; }
				break;
			default:
				if (Now - GSReal0 > 0.3) { ++GSc; GSStage = 0; }
				break;
			}
			return true;
		}

		// ---- bench
		if (GPh >= GPhases.Num() * 0 + GPhases.Num() || GPRound >= GPRounds)
		{
			GFxDone = true; UE_LOG(LogTemp, Display, TEXT("OPFXBENCH finished")); FPlatformMisc::RequestExit(false); return true;
		}
		const FFxPhase& Ph = GPhases[GPh];
		const bool bSmoke = Ph.Name.StartsWith(TEXT("smoke"));
		const bool bDestroy = Ph.Name.StartsWith(TEXT("destroy"));
		switch (GPStage)
		{
		case 0:
			for (AOPBreakable* B : Map->GetBreakables()) if (B) B->ServerReset();
			if (GSmoke.IsValid()) GSmoke->Destroy();
			if (GSmoke2.IsValid()) GSmoke2->Destroy();
			if (bSmoke)
			{
				const FVector Ctr = GGroundP + FVector(0, 0, 120);
				Aim(GFxCam.Get(), Ph.Name == TEXT("smoke_in") ? Ctr : GGroundP + FVector(-900, 0, 220), Ph.Name == TEXT("smoke_in") ? Ctr + FVector(300, 80, 0) : Ctr);
				if (Ph.Name == TEXT("smoke_two"))
				{
					FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					GSmoke = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), GGroundP, FRotator::ZeroRotator, P);
					GSmoke2 = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), GGroundP + FVector(330, 150, 0), FRotator::ZeroRotator, P);
					Aim(GFxCam.Get(), GGroundP + FVector(-1000, 0, 200), Ctr);
				}
				if (Ph.Name == TEXT("smoke_in"))
				{
					FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					GSmoke = W->SpawnActor<AOPSmoke>(AOPSmoke::StaticClass(), GGroundP, FRotator::ZeroRotator, P);
				}
			}
			else if (Ph.Name.EndsWith(TEXT("blast"))) Aim(GFxCam.Get(), GBlastP + FVector(-700, 0, 220), GBlastP + FVector(0, 0, 220));
			else Aim(GFxCam.Get(), GWallP + GWallN * 650.f + FVector(0, 0, 30), GWallP);
			GPT0 = Now; GPStage = 1; GPFr = 0; break;
		case 1:   // settle
			if (bDestroy || Ph.bFx) FightFrame(W, Dt, Ph.bFx && !bSmoke, bDestroy, Ph.Name.EndsWith(TEXT("blast")));
			if (Now - GPT0 > (bSmoke ? 2.0 : 1.0)) { GPDt.Reset(); GPGpu.Reset(); GPGame.Reset(); GPRender.Reset(); GFxCpu = 0; GFxCpuFrames = 0; GPT0 = Now; GPStage = 2; }
			break;
		case 2:
		{
			if (!bSmoke && (Ph.bFx || bDestroy)) FightFrame(W, Dt, Ph.bFx, bDestroy, Ph.Name.EndsWith(TEXT("blast")));
			++GFxCpuFrames;
			GPDt.Add(Dt * 1000.f); GPGpu.Add((float)FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
			GPGame.Add((float)FPlatformTime::ToMilliseconds(GGameThreadTime)); GPRender.Add((float)FPlatformTime::ToMilliseconds(GRenderThreadTime));
			if (Now - GPT0 >= Ph.Secs)
			{
				TArray<float> D = GPDt, G = GPGpu, Gm = GPGame, R = GPRender;
				FxLog(FString::Printf(TEXT("%d,%s,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%u"), GPRound, *Ph.Name, Ph.bFx ? 1 : 0, D.Num(), Pct(D, 0.f), Pct(D, 0.5f), Pct(D, 0.99f), Pct(D, 1.f),
					Pct(G, 0.f), Pct(G, 0.5f), Pct(G, 0.99f), Pct(Gm, 0.5f), Pct(Gm, 0.99f), Pct(Gm, 1.f), Pct(R, 0.5f), Pct(R, 0.99f), GFxCpuFrames ? GFxCpu / GFxCpuFrames : 0.0, OPFx::SpawnedCount()));
				GPStage = 0;
				if (++GPh >= GPhases.Num()) { GPh = 0; ++GPRound; }
			}
			break;
		}
		}
		return true;
	}
}
#endif
