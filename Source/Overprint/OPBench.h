#pragma once
#include "CoreMinimal.h"
class APlayerController;

/** True while the -OPBench test runs: the match does not start, so the scene stays the same for every measurement. */
#if !UE_BUILD_SHIPPING
OVERPRINT_API bool OPBenchHold();
/** Per frame from the local player controller: -OPBench[=...] measures frame and GPU time and takes pictures for every graphics option. */
OVERPRINT_API void OPBenchTick(APlayerController* PC, float DeltaTime);
#else
inline bool OPBenchHold() { return false; }
#endif
