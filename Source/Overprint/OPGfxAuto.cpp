#include "OPGfxAuto.h"
#include "OPSettings.h"
#include "OPLoading.h"
#include "OPMap.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "DynamicRHI.h"
#include "RHIGlobals.h"
#include "RenderTimer.h"

namespace
{
	// ---- the numbers of the decision (measured 23.12.2026, see Docs/stan/ustawienia.md)
	constexpr float kTargetMs = 1000.f / 144.f;
	constexpr float kGpuShare = 0.6f;      // the measured view is empty; the rest of the frame time is for players, smoke and effects
	constexpr float kCpuShare = 0.85f;
	// GPU time of Low / Medium / High relative to High
	constexpr float kCost[3] = { 0.45f, 0.75f, 1.f };

	constexpr int32 kViews = 2, kSettle = 25, kSamples = 90, kMinSamples = 10;
	constexpr double kViewSeconds = 3.0;

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACameraActor> Cam;
		int32 View = -1, Frame = 0;
		double ViewStart = 0;
		TArray<float> Gpu, Cpu;
		float WorstGpu = 0.f, WorstCpu = 0.f;
	};
	FRun GRun;

	const TCHAR* Name(int32 L) { static const TCHAR* N[3] = { TEXT("Low"), TEXT("Medium"), TEXT("High") }; return N[FMath::Clamp(L, 0, 2)]; }

	float Scale()
	{
		float S = 1.f;
#if !UE_BUILD_SHIPPING
		FParse::Value(FCommandLine::Get(), TEXT("OPGfxAutoScale="), S);   // pretend the machine is this many times slower
#endif
		return S;
	}

	/** The value below which this many percent of the samples lie (sorts). The view stands still, and other programs only ever make a
	 *  frame slower, so a low value is the cost of the frame itself; the minimum alone could be a lucky misreading. */
	float Pct(TArray<float>& A, int32 P)
	{
		if (!A.Num()) return 0.f;
		A.Sort();
		return A[(A.Num() - 1) * P / 100];
	}

	void SetCap(float V)
	{
		if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))) CV->Set(V, ECVF_SetByConsole);
	}

	/** Eye height on a bomb site, looking across the town: long views, the lantern light and the shadows in them. */
	void PlaceCamera(UWorld* W, APlayerController* PC, int32 View)
	{
		const AOPMap* Map = AOPMap::Get(W);
		if (!Map) return;
		const FVector Site = Map->GetBombsiteCenter(View);
		const FVector Eye = Site + FVector(0.f, 0.f, 170.f);
		const FRotator Rot(-3.f, (FVector(-Site.X, -Site.Y, 0.f)).Rotation().Yaw, 0.f);
		if (!GRun.Cam.IsValid())
		{
			FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
			GRun.Cam = W->SpawnActor<ACameraActor>(Eye, Rot, P);
			if (GRun.Cam.IsValid()) { GRun.Cam->GetCameraComponent()->SetConstraintAspectRatio(false); }
		}
		if (ACameraActor* C = GRun.Cam.Get())
		{
			C->GetCameraComponent()->SetFieldOfView(OPFov(false));
			C->SetActorLocationAndRotation(Eye, Rot);
			PC->SetViewTarget(C);
		}
	}

	void Finish(APlayerController* PC)
	{
		FOPSettings& S = OPS();
		const int32 Cur = S.Preset == EOPGfxPreset::Low ? 0 : (S.Preset == EOPGfxPreset::Medium ? 1 : 2);
		const float K = Scale();
		const float Gpu = GRun.WorstGpu * K, Cpu = GRun.WorstCpu * K;
		const float HighMs = Gpu / kCost[Cur];
		int32 Pick = 2;
		while (Pick > 0 && HighMs * kCost[Pick] > kTargetMs * kGpuShare) --Pick;
		// the processor counts only when it is clearly the slower one: a thread that waits for a slow card reads as slow as the card
		const bool bCpuBound = Cpu > kTargetMs * kCpuShare && Cpu > Gpu * 1.15f;
		if (bCpuBound && Pick > 0) --Pick;   // fewer shadow cascades and details also mean fewer draw calls
		if (GRun.WorstGpu <= 0.f) Pick = Cur;   // no timing from the card: leave things as they are
		UE_LOG(LogTemp, Display, TEXT("OPGFX measured at %s: gpu %.2f ms, cpu %.2f ms (x%.1f) | gpu of High %.2f, Medium %.2f, Low %.2f, budget %.2f | cpu budget %.2f%s | chosen %s | %s%s"),
			Name(Cur), GRun.WorstGpu, GRun.WorstCpu, K, HighMs, HighMs * kCost[1], HighMs * kCost[0], kTargetMs * kGpuShare, kTargetMs * kCpuShare,
			bCpuBound ? TEXT(" (processor over it)") : TEXT(""), Name(Pick), *GRHIAdapterName, GRHIDeviceIsIntegrated ? TEXT(" (integrated)") : TEXT(""));
		S.GfxAuto = 2;
		if (Pick != Cur) S.ApplyPreset((EOPGfxPreset)Pick);
		OPSaveAll();
		if (UWorld* W = PC->GetWorld()) { OPApplyGraphics(W); OPApplyWorld(W); }   // another AA: the loading screen starts again by itself
		OPApplyFpsLimit();
	}

	void Restore(APlayerController* PC)
	{
		if (ACameraActor* C = GRun.Cam.Get())
		{
			if (APawn* P = PC->GetPawn()) PC->SetViewTarget(P); else PC->SetViewTarget(PC);
			C->Destroy();
		}
		GRun = FRun();
	}
}

namespace OPGfxAuto
{
	bool Pending() { return OPS().GfxAuto == 1; }
	bool Measuring() { return GRun.View >= 0; }

	void Request(APlayerController* PC)
	{
		FOPSettings& S = OPS();
		S.ApplyPreset(EOPGfxPreset::High);
		S.GfxAuto = 1;
		if (UWorld* W = PC ? PC->GetWorld() : nullptr) { OPApplyGraphics(W); OPApplyWorld(W); }
		OPLoading::Restart();
	}

	float Progress()
	{
		if (GRun.View < 0) return 0.f;
		return FMath::Min(1.f, (GRun.View + FMath::Min(1.f, GRun.Frame / float(kSettle + kSamples))) / kViews);
	}

	bool Tick(APlayerController* PC)
	{
		UWorld* W = PC->GetWorld();
		if (GRun.View >= 0 && GRun.World.Get() != W) GRun = FRun();   // the world changed under a measurement: start over
		if (!Pending()) { if (GRun.View >= 0) Restore(PC); return false; }
		if (GRun.View < 0)
		{
			GRun = FRun(); GRun.World = W; GRun.View = 0; GRun.ViewStart = FPlatformTime::Seconds();
			PlaceCamera(W, PC, 0);
			return true;
		}
		SetCap(0.f);   // a capped card clocks down and every frame takes longer
		if (PC->GetViewTarget() != GRun.Cam.Get()) PlaceCamera(W, PC, GRun.View);
		const double Now = FPlatformTime::Seconds();
		if (++GRun.Frame > kSettle)
		{
			const uint32 Cycles = RHIGetGPUFrameCycles();
			if (Cycles) GRun.Gpu.Add(FPlatformTime::ToMilliseconds(Cycles));
			GRun.Cpu.Add(FPlatformTime::ToMilliseconds(FMath::Max(GGameThreadTime, GRenderThreadTime)));
		}
		const bool bEnough = GRun.Cpu.Num() >= kSamples || (GRun.Cpu.Num() >= kMinSamples && Now - GRun.ViewStart > kViewSeconds);
		if (!bEnough) return true;
		const float Gpu = Pct(GRun.Gpu, 10), Cpu = Pct(GRun.Cpu, 10);
		UE_LOG(LogTemp, Display, TEXT("OPGFX view %d: gpu %.2f (min %.2f, median %.2f) cpu %.2f (median %.2f) ms, %d samples"),
			GRun.View, Gpu, Pct(GRun.Gpu, 0), Pct(GRun.Gpu, 50), Cpu, Pct(GRun.Cpu, 50), GRun.Cpu.Num());
		GRun.WorstGpu = FMath::Max(GRun.WorstGpu, Gpu); GRun.WorstCpu = FMath::Max(GRun.WorstCpu, Cpu);
		if (GRun.View + 1 < kViews)
		{
			++GRun.View; GRun.Frame = 0; GRun.Gpu.Reset(); GRun.Cpu.Reset(); GRun.ViewStart = Now;
			PlaceCamera(W, PC, GRun.View);
			return true;
		}
		Finish(PC);
		Restore(PC);
		return false;
	}
}
