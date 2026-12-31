// Tour and measurement cameras of the environment (-OPTour, -OPPerf, -OPShots="...", -OPViews, -OPDummies), dev builds only.
#include "OPEnv.h"
#include "OPSettings.h"
#include "OPMap.h"
#include "OPMapRemap.h"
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

#if !UE_BUILD_SHIPPING
namespace
{
	/** Layout cameras plus the fixed eye-height views of OPDress (same list for -OPTour and -OPPerfCam). */
	const TArray<FOPMapCam>& TourViews(AOPMap* Map)
	{
		static TArray<FOPMapCam> V;
		if (V.Num() == 0 && Map) { V = Map->GetCams(); OPDress::AppendTourViews(Map, V); if (FParse::Param(FCommandLine::Get(), TEXT("OPWallDump"))) for (const FOPMapCam& C : V) UE_LOG(LogTemp, Display, TEXT("OPTOURCAM %s %.0f %.0f %.0f %.1f %.1f"), *C.Name.ToString(), C.Loc.X, C.Loc.Y, C.Loc.Z, C.Rot.Yaw, C.Rot.Pitch);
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

/** -OPPerfAB: one process, material layers switched on the fly (MPC_OPLight "Look"), three fixed views, so clock changes and other load hit all variants alike. */
static void OPPerfAB(UWorld* W, AOPMap* Map, AActor*& Cam)
{
	static const float Views[5][5] = { { 75.5f, 20.5f, 165.f, 0.f, -1.f }, { 53.5f, 15.5f, 165.f, 63.f, -2.f }, { 86.9f, 13.5f, 155.f, -102.f, -20.f }, { 26.5f, 26.5f, 165.f, -75.f, 0.f }, { 85.5f, 82.5f, 165.f, 215.f, -4.f } };   // a, b, c, na_targ_n, v_siteB_def
	static const TCHAR* const Names[2] = { TEXT("off"), TEXT("all") };
	static const FLinearColor Looks[2] = { {0,0,0,1}, {1,1,1,1} };
	static TArray<float> S[5][2]; static double T0 = 0; static int32 Last = -1; static bool bDone = false;
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || !Map || bDone || W->GetTimeSeconds() < 4.f) return;
	if (!Cam) { FActorSpawnParameters SP; SP.ObjectFlags |= RF_Transient; ACameraActor* C = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, SP); C->GetCameraComponent()->SetFieldOfView(100.f); C->GetCameraComponent()->bConstrainAspectRatio = false; Cam = C; }
	const double Now = FPlatformTime::Seconds();
	static double Start = 0; if (Start == 0) Start = Now;
	if (T0 == 0) { T0 = Now; if (GEngine) GEngine->Exec(W, TEXT("stat unit")); }
	const bool bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling(), bBaking = OPLightBusy(W);
	{ static double LastSay = 0; if (Now - LastSay > 15.0) { LastSay = Now; UE_LOG(LogTemp, Display, TEXT("OPPERFAB progress t %.0f s compiling %d baking %d samples %d"), Now - T0 - 25.0, bCompiling, bBaking, S[0][0].Num()); } }
	if (Now - T0 < 25.0 && (bCompiling || bBaking) && Now - Start < 120.0) { T0 = Now; return; }   // only the warm-up waits for them
	const double T = Now - T0 - 25.0;   // warm up
	const int32 Slot = T < 0 ? 0 : (int32)(T / 1.2);
	const int32 Rounds = 6, V = (Slot / 2) % 5, K = Slot % 2;
	if (Slot >= Rounds * 10)
	{
		bDone = true;
		for (int32 v = 0; v < 5; ++v) for (int32 k = 0; k < 2; ++k)
		{
			S[v][k].Sort(); const int32 N = S[v][k].Num(); if (!N) continue;
			UE_LOG(LogTemp, Display, TEXT("OPPERFAB view %c %s n %d gpu min %.3f p10 %.3f med %.3f"), TEXT("abctB")[v], Names[k], N, S[v][k][0], S[v][k][N / 10], S[v][k][N / 2]);
		}
		FPlatformMisc::RequestExit(false);
		return;
	}
	const float* Vo = Views[V]; const float Vw[5] = { OPMapRemap::X(Vo[0]), OPMapRemap::Y(Vo[1]), Vo[2], Vo[3], Vo[4] };
	Cam->SetActorLocationAndRotation(FVector((Vw[0] - AOPMap::GW * 0.5f) * 100.f, (Vw[1] - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ((int32)Vw[0], (int32)Vw[1]) + Vw[2]), FRotator(Vw[4], Vw[3], 0.f));
	PC->SetViewTarget(Cam); if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
	for (TActorIterator<AOPCharacter> It(W); It; ++It) It->SetActorHiddenInGame(true);
	if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Light/MPC_OPLight.MPC_OPLight")))
		if (UMaterialParameterCollectionInstance* I = W->GetParameterCollectionInstance(C)) I->SetVectorParameterValue(TEXT("Look"), Looks[K]);
	const bool bSettled = T >= 0 && FMath::Fmod(T, 1.2) > 0.35;
	if (bSettled && GEngine && GEngine->GameViewport) if (const FStatUnitData* D = GEngine->GameViewport->GetStatUnitData()) S[V][K].Add(D->RawGPUFrameTime[0]);
}

void AOPEnv::TickPerf(float Dt)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("OPPerfAB"))) { AActor* Cam = TourCam.Get(); OPPerfAB(GetWorld(), Map, Cam); TourCam = Cam; return; }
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
	// -OPPerfAt=X,Y,Z,Yaw,Pitch (same units as -OPShots): measure from any spot
	FString At;
	if (Map && FParse::Value(FCommandLine::Get(), TEXT("OPPerfAt="), At, false))
	{
		TArray<FString> P; At.ParseIntoArray(P, TEXT(","));
		UWorld* W = GetWorld(); APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (P.Num() >= 5 && PC && W->GetTimeSeconds() > 4.f)
		{
			if (!TourCam) { FActorSpawnParameters SP; SP.ObjectFlags |= RF_Transient; TourCam = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, SP); if (ACameraActor* C = Cast<ACameraActor>(TourCam)) { C->GetCameraComponent()->SetFieldOfView(100.f); C->GetCameraComponent()->bConstrainAspectRatio = false; } }
			const float X = FCString::Atof(*P[0]), Y = FCString::Atof(*P[1]);
			TourCam->SetActorLocationAndRotation(FVector((X - AOPMap::GW * 0.5f) * 100.f, (Y - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ((int32)X, (int32)Y) + FCString::Atof(*P[2])), FRotator(FCString::Atof(*P[4]), FCString::Atof(*P[3]), 0.f));
			PC->SetViewTarget(TourCam); if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
			if (FParse::Param(FCommandLine::Get(), TEXT("OPTourClean"))) for (TActorIterator<AOPCharacter> It(W); It; ++It) It->SetActorHiddenInGame(true);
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
	if (FParse::Param(FCommandLine::Get(), TEXT("OPTourClean"))) for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It) It->SetActorHiddenInGame(!It->Dbg.bOn);   // -OPDummies figures stay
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
