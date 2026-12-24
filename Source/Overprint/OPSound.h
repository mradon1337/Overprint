#pragma once
#include "CoreMinimal.h"
#include "OPTypes.h"

/** All game sounds. They are synthesised in code (OPSound.cpp), except the footsteps and landings: recordings in Content/Sounds/kroki.bin. */
enum class EOPSound : uint8
{
	ShotPistol, ShotHeavyPistol, ShotSMG, ShotQuiet, ShotHeavy, ShotSniper,
	Reload, Draw, DryFire, Step, Land, HitBody, HitHead, Kill, Break,
	SmokePop, FlashPop, ChargeBeep, Explosion, BombBeep, BombPlanted, Defused,
	RoundStart, RoundWin, RoundLose, Buy,
	MAX
};

/** Builds every sound now (game thread, no-op on a dedicated server). Call once at game start; otherwise sounds are built at first use. */
OVERPRINT_API void OPWarmUpSounds();

/** 3D one-shot. Cheap, null safe, no-op without an audio device. Game thread only. */
OVERPRINT_API void OPPlaySound(const UObject* WorldContext, EOPSound Sound, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);

/** Non-spatial one-shot (own weapon, HUD feedback, round jingles). */
OVERPRINT_API void OPPlaySound2D(const UObject* WorldContext, EOPSound Sound, float Volume = 1.f, float Pitch = 1.f);

/** One footstep or landing. Take picks the recording: the caller counts on, so a foot never sounds the same twice in a row. */
struct FOPStep { uint8 Surface = 0; /* 0 paving, 1 concrete, 2 wood */ bool bLeft = false, bLand = false; int32 Take = 0; };
OVERPRINT_API void OPPlayStep(const UObject* WorldContext, const FOPStep& Step, const FVector& Location, bool bOwn, float Volume = 1.f);

/** Fire sound of a weapon. */
OVERPRINT_API EOPSound OPShotSound(EOPWeaponId Id);

/** True when the pawn is controlled by a local human player (own character): its sounds are played 2D. */
OVERPRINT_API bool OPIsLocalPlayerPawn(const class APawn* Pawn);
