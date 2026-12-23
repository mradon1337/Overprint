#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
/** -OPFrameLog: see OPFrameLog.cpp. OPFrameNote adds a word about the current frame (shown if it turns out long). */
void OPFrameLogStart();
void OPFrameNote(const TCHAR* What);
#else
inline void OPFrameLogStart() {}
inline void OPFrameNote(const TCHAR*) {}
#endif
