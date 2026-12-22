#pragma once
#include "CoreMinimal.h"
class UWorld; class APlayerController;

/** What the loading screen shows. */
struct FOPLoadInfo
{
	bool bActive = false;
	int32 Stage = 0;          // 0 world, 1 pipelines compiling, 2 checking that nothing new appears
	int32 Pending = 0;        // pipelines still being built on this machine
	float Progress = 0.f;     // 0..1, only grows
	double Elapsed = 0.0;     // seconds since this world started
	bool bTimedOut = false;
};

/**
 * Shader / pipeline warm-up screen. While the local machine still builds pipeline states (PSO) the world is drawn black or with missing
 * objects, so the HUD paints an opaque screen instead of world and HUD until the counters stay at zero. The match of the host / solo player
 * waits for it; a joining client sees the screen without holding anybody up. Limit 120 s.
 * Counters (engine source): PipelineStateCache::NumActivePrecacheRequests = PSO precache jobs of registered components (materials x vertex factories),
 * GetNumActivePipelinePrecompileTasks = runtime compile tasks, FShaderPipelineCache::NumPrecompilesRemaining = file-cache precompiles (+ precache),
 * PSORuntimeCreationStats.TotalPSOCreations = pipelines the renderer had to create itself (a "miss": global, post process and anything not precached);
 * it must not grow either, so the world is rendered behind the screen for a while with a warm-up actor holding every kind of mesh and material.
 */
namespace OPLoading
{
	/** Every frame for the local player controller (from PlayerTick). */
	OVERPRINT_API void Tick(APlayerController* LocalPC);
	/** True while the screen is shown for this world (input of the player is ignored then, except the menu). */
	OVERPRINT_API bool IsActive(const UWorld* World);
	/** True when there is no local player (dedicated server) or the local machine finished. The host waits for this before the first round. */
	OVERPRINT_API bool IsLocalReady(const UWorld* World);
	OVERPRINT_API const FOPLoadInfo& Info();
	/** Shows the screen again (after a change of graphics settings that needs new pipelines). */
	OVERPRINT_API void Restart();
}
