#include "OPLoading.h"
#include "OPBreakable.h"
#include "OPLight.h"
#include "OPMap.h"
#include "OPView.h"
#include "OPVisuals.h"
#include "OPFx.h"
#include "OPGameState.h"
#include "OPGfxAuto.h"
#include "OPSettings.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "PipelineStateCache.h"
#include "ShaderPipelineCache.h"
#include "ShaderCompiler.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	constexpr double kLimit = 300.0;       // seconds
	constexpr int32 kStableFrames = 30;
	constexpr double kStableSeconds = 0.75;
	constexpr int32 kWarmFrames = 12;      // frames the warm-up actor is drawn before counting

	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		bool bDone = true, bAny = false;
		double Start = 0, StableSince = 0, LastLog = 0;
		int32 Stable = 0, WarmFrames = 0, Peak = 0;
		uint32 LastCreated = 0;
		TWeakObjectPtr<AActor> Warm;
		FOPLoadInfo Info;
	};
	FState GState;
	bool GRestart = false;

	void SetLoadingCap()
	{
		float Cap = 30.f;
#if !UE_BUILD_SHIPPING
		FParse::Value(FCommandLine::Get(), TEXT("OPLoadCap="), Cap);   // measurement: 0 = as before
#endif
		static IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
		if (CV && Cap > 0.f) CV->Set(Cap, ECVF_SetByConsole);
	}

	bool Disabled()
	{
#if !UE_BUILD_SHIPPING
		static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPNoLoading"));
		return b;
#else
		return false;
#endif
	}

	/** One of every kind of mesh component the game uses, with every material, so that their pipelines are built (and drawn) behind the screen. */
	AActor* SpawnWarmup(UWorld* W, const FVector& Loc, const FRotator& Rot)
	{
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Rot, Loc), P);
		if (!A) return nullptr;
		USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Root"));
		A->SetRootComponent(Root);
		Root->RegisterComponent();

		int32 N = 0;
		auto Place = [&](USceneComponent* C, float Scale)
		{
			const int32 Col = N % 6, Row = N / 6; ++N;
			C->SetupAttachment(Root);
			C->SetRelativeLocation(FVector(0.f, (Col - 2.5f) * 32.f, (Row - 3.f) * 26.f));
			C->SetRelativeScale3D(FVector(Scale));
		};
		auto Common = [](UPrimitiveComponent* C, bool bShadow)
		{
			C->SetMobility(EComponentMobility::Movable);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetGenerateOverlapEvents(false);
			C->SetCastShadow(bShadow);
			C->SetCanEverAffectNavigation(false);
		};
		UStaticMesh* Meshes[3] = { OPCube(), OPSphere(), OPCylinder() };
		for (int32 m = 0; m < 3; ++m)
		{
			if (!Meshes[m]) continue;
			for (int32 k = 0; k < 3; ++k)
			{
				UMaterialInterface* Mat = nullptr;
				if (k == 0) Mat = OPFlat(A, OPColor::Smoke);
				else if (k == 1) { FOPPaintSpec S; Mat = OPPaint(A, S); }
				else Mat = OPPropMaterial(A, FLinearColor(0.3f, 0.35f, 0.5f), 0.5f, 0.4f, 0.f);
				for (int32 inst = 0; inst < 2; ++inst)
				{
					UStaticMeshComponent* C;
					if (inst == 0) C = NewObject<UStaticMeshComponent>(A);
					else
					{
						UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(A);
						I->AddInstance(FTransform::Identity);
						C = I;
					}
					C->SetStaticMesh(Meshes[m]);
					C->SetMaterial(0, Mat);
					Common(C, true);
					Place(C, 0.2f);
					C->RegisterComponent();
				}
			}
		}
		// additive muzzle material and unlit sky material on static meshes
		for (const TCHAR* Path : { TEXT("/Game/Materials/M_Flash.M_Flash"), TEXT("/Game/Materials/M_Sky.M_Sky"), TEXT("/Game/Materials/M_FxSmoke.M_FxSmoke"), TEXT("/Game/Materials/M_FxSmokeFog.M_FxSmokeFog"), TEXT("/Game/Kit/Materials/M_BreakShell.M_BreakShell"), TEXT("/Game/Kit/Materials/M_BreakShellCut.M_BreakShellCut"), TEXT("/Game/Kit/Materials/M_Breakable.M_Breakable"), TEXT("/Game/Materials/M_FxMuzzle.M_FxMuzzle") })
		{
			UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M || !Meshes[0]) continue;
			for (int32 inst = 0; inst < 2; ++inst)   // plain and instanced (the smoke is 16 instanced spheres)
			{
				UStaticMeshComponent* C;
				if (inst == 0) C = NewObject<UStaticMeshComponent>(A);
				else { UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(A); I->AddInstance(FTransform::Identity); C = I; }
				C->SetStaticMesh(Meshes[0]); C->SetMaterial(0, M); Common(C, inst == 1); Place(C, 0.2f); C->RegisterComponent();
			}
		}
		if (UOPDebrisSubsystem* Deb = W->GetSubsystem<UOPDebrisSubsystem>()) Deb->WarmUp(Loc);
		// the third person bodies of other players (both team meshes with their four character materials, with shadow): first seen mid round otherwise
		for (const TCHAR* Body : { TEXT("/Game/Characters/Team/SKM_Char_Attack.SKM_Char_Attack"), TEXT("/Game/Characters/Team/SKM_Char_Defend.SKM_Char_Defend") })
			if (USkeletalMesh* Man = LoadObject<USkeletalMesh>(nullptr, Body, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				// near, and again far away: the far shadow cascades have pipelines of their own, which the near copy does not reach
				for (float Back : { 0.f, 1500.f, 4000.f })
				{
				USkeletalMeshComponent* Sk = NewObject<USkeletalMeshComponent>(A);
				Sk->SetSkeletalMesh(Man);
				static const TCHAR* MatNames[4] = { TEXT("Suit"), TEXT("Armor"), TEXT("Team"), TEXT("Visor") };
				for (int32 i = 0; i < Sk->GetNumMaterials() && i < 4; ++i)
					if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/MI_Char_%s.MI_Char_%s"), MatNames[i], MatNames[i]), nullptr, LOAD_NoWarn | LOAD_Quiet))
					{
						UMaterialInstanceDynamic* SM = UMaterialInstanceDynamic::Create(Base, A);
						SM->SetScalarParameterValue(TEXT("Style"), (float)i);
						OPLightBind(W, SM);
						Sk->SetMaterial(i, SM);
					}
				Common(Sk, true); Place(Sk, Back > 0.f ? 1.f : 0.12f);
				if (Back > 0.f) Sk->AddRelativeLocation(FVector(-Back, 0.f, 0.f));
				Sk->RegisterComponent();
				}
			}
		OPFx::WarmUp(W, Loc);   // creates the effect pools now (no hitch at the first shot) and draws every sprite kind once
		// the real weapon / grenade models, first and third person
		for (int32 fp = 0; fp < 2; ++fp)
			for (int32 m = 1; m < (int32)EOPModel::Num; ++m)
			{
				UOPWeaponModel* Mo = NewObject<UOPWeaponModel>(A);
				Mo->SetupAttachment(Root);
				Mo->SetRelativeLocation(FVector(0.f, (m - 5) * 34.f, 50.f + fp * 30.f));
				Mo->SetRelativeScale3D(FVector(0.3f));
				Mo->RegisterComponent();
				Mo->SetModel((EOPModel)m, fp == 1);
				if (fp == 0)
					for (float Back : { 1500.f, 4000.f })
					{
						UOPWeaponModel* Far = NewObject<UOPWeaponModel>(A);
						Far->SetupAttachment(Root);
						Far->SetRelativeLocation(Mo->GetRelativeLocation() + FVector(-Back, 0.f, 0.f));
						Far->RegisterComponent();
						Far->SetModel((EOPModel)m, false);
					}
			}
		return A;
	}
}

namespace OPLoading
{
	void Restart() { GRestart = true; }
	const FOPLoadInfo& Info() { return GState.Info; }


	bool IsLocalReady(const UWorld* World)
	{
		if (!World || Disabled()) return true;
		bool bLocal = false;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			if (It->Get() && It->Get()->IsLocalController()) { bLocal = true; break; }
		if (!bLocal) return true;                       // dedicated server
		if (GState.World.Get() != World || GRestart) return false;      // local player exists but its first tick has not run yet
		return GState.bDone;
	}

	bool IsActive(const UWorld* World) { return !IsLocalReady(World); }

	void Tick(APlayerController* PC)
	{
		UWorld* W = PC ? PC->GetWorld() : nullptr;
		if (!W) return;
		const double Now = FPlatformTime::Seconds();
		if (GState.World.Get() != W || GRestart)
		{
			if (AActor* Old = GState.Warm.Get()) Old->Destroy();
			GRestart = false;
			const uint32 Created = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
			GState = FState();
			GState.World = W; GState.Start = Now; GState.LastCreated = Created; GState.bDone = Disabled(); GState.LastLog = Now;
			GState.Info = FOPLoadInfo(); GState.Info.bActive = !GState.bDone;
		}
		if (GState.bDone) return;

		FOPLoadInfo& I = GState.Info;
		I.Elapsed = Now - GState.Start;

		// Behind the screen nothing needs hundreds of frames a second, and they take processor time from the threads that build the pipelines.
		// (The measurement of the graphics level takes the limit off again.)
		SetLoadingCap();

		const uint32 Prec = PipelineStateCache::NumActivePrecacheRequests();
		const int32 Tasks = PipelineStateCache::GetNumActivePipelinePrecompileTasks();
		const uint32 Cache = FShaderPipelineCache::NumPrecompilesRemaining();
		const uint32 Created = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
		int32 Shaders = 0;
#if !UE_BUILD_SHIPPING
		if (GShaderCompilingManager) Shaders = GShaderCompilingManager->GetNumRemainingJobs() + (GShaderCompilingManager->IsCompiling() ? 1 : 0);
#endif
		const int32 Pending = (int32)FMath::Max(Cache, Prec) + Tasks + Shaders;
		const bool bQuiet = Pending == 0 && Created == GState.LastCreated && !OPLightBusy(W);   // the light volume bakes in the background behind this screen
		GState.LastCreated = Created;

		const AOPGameState* Gs = W->GetGameState<AOPGameState>();
		const bool bWorld = Gs && AOPMap::Get(W) != nullptr && PC->PlayerCameraManager != nullptr;
		I.Stage = !bWorld ? 0 : (Pending > 0 ? 1 : 2);
		I.Pending = Pending;

		if (bWorld && !GState.Warm.IsValid() && GState.WarmFrames == 0)
		{
			FVector Loc; FRotator Rot;
			PC->GetPlayerViewPoint(Loc, Rot);
			const FRotator Yaw(0.f, Rot.Yaw, 0.f);
			GState.Warm = SpawnWarmup(W, Loc + Yaw.Vector() * 260.f, Yaw + FRotator(0.f, 180.f, 0.f));
			GState.WarmFrames = 1;
		}
		else if (GState.WarmFrames > 0) ++GState.WarmFrames;

		if (GState.WarmFrames > kWarmFrames && bQuiet)
		{
			if (GState.Stable == 0) GState.StableSince = Now;
			++GState.Stable;
		}
		else { GState.Stable = 0; }

		GState.Peak = FMath::Max(GState.Peak, Pending);
		const float Work = GState.Peak > 0 ? 1.f - (float)Pending / GState.Peak : 0.f;
		const float Check = GState.Stable > 0 ? FMath::Min(1.f, GState.Stable / (float)kStableFrames) : 0.f;
		const float Target = !bWorld ? 0.04f : FMath::Min(0.98f, 0.10f + 0.72f * Work + 0.16f * Check);
		I.Progress = FMath::Max(I.Progress, Target);

		const bool bTimeout = I.Elapsed > kLimit;
		const bool bReady = GState.Stable >= kStableFrames && (Now - GState.StableSince) >= kStableSeconds;
		if (Now - GState.LastLog >= 0.5 || bReady || bTimeout)
		{
			GState.LastLog = Now;
			UE_LOG(LogTemp, Display, TEXT("OPLOAD t=%.1f stage=%d pending=%d (precache %u tasks %d cache %u shaders %d) created=%u stable=%d warm=%d prog=%.2f"),
				I.Elapsed, I.Stage, Pending, Prec, Tasks, Cache, Shaders, Created, GState.Stable, GState.WarmFrames, I.Progress);
		}
		// a first start (or a request from the menu): the graphics level is measured now that everything is built
		if (bReady && OPGfxAuto::Pending())
		{
			I.Stage = 3;
			I.Progress = FMath::Max(I.Progress, 0.9f + 0.1f * OPGfxAuto::Progress());
			if (AActor* Wa = GState.Warm.Get()) Wa->Destroy();
			if (OPGfxAuto::Tick(PC)) return;
			if (GRestart) return;   // the chosen level needs other pipelines: once more from the start
		}
		if (bReady || bTimeout)
		{
			OPApplyFpsLimit();
			I.bTimedOut = bTimeout && !bReady;
			I.bActive = false; I.Progress = 1.f; GState.bDone = true;
			if (AActor* Wa = GState.Warm.Get()) Wa->Destroy();
			GState.Warm = nullptr;
			UE_LOG(LogTemp, Display, TEXT("OPLOAD done after %.1f s, peak %d pipelines%s"), I.Elapsed, GState.Peak, I.bTimedOut ? TEXT(" (TIMEOUT)") : TEXT(""));
		}
	}
}
