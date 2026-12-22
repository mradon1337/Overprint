#pragma once
#include "CoreMinimal.h"
DECLARE_LOG_CATEGORY_EXTERN(LogOP, Log, All);
/** Why the last join or hosted game ended, in Polish, for the menu; empty when there is nothing to say. Survives the map reload. */
FString& OPNetMessage();
