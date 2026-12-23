// -OPFrameLog[=ms]: one line for every frame over the limit (8 ms) once the loading screen is gone, with what happened in it:
// thread and GPU times, pipeline states created, garbage collection, synchronous loads, spawned actors, round and phase. Dev builds only.
#include "OPFrameLog.h"

#if !UE_BUILD_SHIPPING
#include "OPGameState.h"
#include "OPLoading.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "PipelineStateCache.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	struct FLog
	{
		float Limit = 8.f;
		double Prev = 0, GcStart = 0, GcMs = 0;
		uint32 Psos = 0;
		int32 Frames = 0, Long = 0, Round = -1, Phase = -1;
		TWeakObjectPtr<UWorld> World;
		TMap<FName, int32> Spawned;
		TArray<FString> Notes;
	};
	FLog GFrame;

	void Note(const FString& S) { if (GFrame.Notes.Num() < 6) GFrame.Notes.Add(S); }

	UWorld* GameWorld()
	{
		if (GEngine)
			for (const FWorldContext& C : GEngine->GetWorldContexts())
				if (C.WorldType == EWorldType::Game && C.World()) return C.World();
		return nullptr;
	}

	void EndFrame()
	{
		const double Now = FPlatformTime::Seconds();
		const double Ms = GFrame.Prev > 0 ? (Now - GFrame.Prev) * 1000.0 : 0.0;
		GFrame.Prev = Now;
		const uint32 Psos = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
		const uint32 NewPsos = Psos - GFrame.Psos;
		GFrame.Psos = Psos;

		UWorld* W = GameWorld();
		if (W && GFrame.World.Get() != W)
		{
			GFrame.World = W;
			W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([](AActor* A) { if (A) ++GFrame.Spawned.FindOrAdd(A->GetClass()->GetFName()); }));
		}
		const AOPGameState* G = W ? W->GetGameState<AOPGameState>() : nullptr;
		const bool bCounting = G && OPLoading::IsLocalReady(W);
		if (G && ((int32)G->Phase != GFrame.Phase || G->Round != GFrame.Round))
		{
			Note(FString::Printf(TEXT("phase %d->%d round %d->%d"), GFrame.Phase, (int32)G->Phase, GFrame.Round, G->Round));
			GFrame.Phase = (int32)G->Phase; GFrame.Round = G->Round;
		}
		if (bCounting)
		{
			++GFrame.Frames;
			if (NewPsos) UE_LOG(LogTemp, Display, TEXT("OPFRAME pso +%u (total %u) round %d phase %d"), NewPsos, Psos, GFrame.Round, GFrame.Phase);
			if (Ms > GFrame.Limit)
			{
				++GFrame.Long;
				FString Sp;
				for (const TPair<FName, int32>& P : GFrame.Spawned) Sp += FString::Printf(TEXT(" %s*%d"), *P.Key.ToString(), P.Value);
				UE_LOG(LogTemp, Display, TEXT("OPFRAME long %.1f ms | game %.1f render %.1f rhi %.1f gpu %.1f | pso %u gc %.1f | round %d phase %d |%s | %s"),
					Ms, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime),
					FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), NewPsos, GFrame.GcMs, GFrame.Round, GFrame.Phase, *Sp, *FString::Join(GFrame.Notes, TEXT("; ")));
			}
		}
		if (bCounting && GFrame.GcMs > 0) UE_LOG(LogTemp, Display, TEXT("OPFRAME gc %.1f ms (frame %.1f) round %d phase %d"), GFrame.GcMs, Ms, GFrame.Round, GFrame.Phase);
		GFrame.Spawned.Reset(); GFrame.Notes.Reset(); GFrame.GcMs = 0;
	}
}

void OPFrameNote(const TCHAR* What) { Note(What); }

void OPFrameLogStart()
{
	const TCHAR* Cmd = FCommandLine::Get();
	const bool bValue = FParse::Value(Cmd, TEXT("OPFrameLog="), GFrame.Limit);
	if (!bValue && !FParse::Param(Cmd, TEXT("OPFrameLog"))) return;
	FCoreDelegates::OnEndFrame.AddStatic(&EndFrame);
	FCoreDelegates::OnSyncLoadPackage.AddLambda([](const FString& Name) { Note(TEXT("sync load ") + Name); });
	FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddLambda([]() { GFrame.GcStart = FPlatformTime::Seconds(); });
	FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([]() { GFrame.GcMs += (FPlatformTime::Seconds() - GFrame.GcStart) * 1000.0; });
	FCoreDelegates::OnPreExit.AddLambda([]() { UE_LOG(LogTemp, Display, TEXT("OPFRAME end: %d frames, %d over %.1f ms"), GFrame.Frames, GFrame.Long, GFrame.Limit); });
}
#endif
