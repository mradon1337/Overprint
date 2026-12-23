#pragma once
#include "CoreMinimal.h"
class APlayerController;

/**
 * Graphics level chosen by measurement. On the very first start (no saved settings at all) and on request from the menu: behind the loading
 * screen, after the pipelines are built, the world is drawn from two fixed views and the time the card needs for a frame is measured;
 * the highest of Low / Medium / High that leaves enough room for 144 FPS in a match is applied and saved. Never Ultra, and never on its own
 * for a player who already has a settings file.
 */
namespace OPGfxAuto
{
	/** A measurement is waiting or running: the loading screen stays up. */
	bool Pending();
	/** The camera is at a measuring view (nothing else may move the view target). */
	bool Measuring();
	/** From the menu: measure again (the loading screen comes back for it). */
	void Request(APlayerController* PC);
	/** Called by the loading screen once everything is built. True while it still works. */
	bool Tick(APlayerController* PC);
	/** 0..1 for the progress bar. */
	float Progress();
}
