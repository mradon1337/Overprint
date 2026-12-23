#pragma once
#include "CoreMinimal.h"
class AOPPlayerController;

/**
 * "Zgłoś błąd": one key (F8) saves a picture of the view and a line about it to Saved/Zgloszenia, without pausing anything, so that a
 * visual fault seen while playing can be shown and found again.
 */
namespace OPReport
{
	void Save(AOPPlayerController* PC);
	/** The confirmation to show now (empty: nothing). Not there yet in the frame whose picture is taken. */
	FString Message();
	/** Development switches: -OPViewAt=x,y,z,pitch,yaw (camera held at that place), -OPReportOnce (presses the key once). */
	void DevTick(AOPPlayerController* PC);
	/** -OPViewAt holds the camera: nothing else may move the view target. */
	bool HoldsView();
}
