#pragma once
#include "CoreMinimal.h"
#include "OPTypes.generated.h"

/** Trace channel for bullets. Map blocks it, pawns and AOPBreakable ignore it (both are tested by hand at rewound time). */
#define OP_TRACE_SHOT ECC_GameTraceChannel1
/** Object channels of the player capsules, one per team: mates walk through each other, enemies block (see AOPCharacter::UpdateTeamCollision). */
#define OP_PAWN_ATTACK ECC_GameTraceChannel2
#define OP_PAWN_DEFEND ECC_GameTraceChannel3

UENUM() enum class EOPTeam : uint8 { None, Attack, Defend };
UENUM() enum class EOPRoundPhase : uint8 { Warmup, Buy, Live, Planted, RoundEnd, MatchEnd };
UENUM() enum class EOPWeaponId : uint8 { None, Pistol, HeavyPistol, SMG, QuietRifle, HeavyRifle, Sniper, MAX };
/** Everything that can be bought. The first values match EOPWeaponId. */
UENUM() enum class EOPItem : uint8 { None, Pistol, HeavyPistol, SMG, QuietRifle, HeavyRifle, Sniper, Smoke, Flash, Charge, MAX };
/** Number keys 1..5. */
UENUM() enum class EOPSlot : uint8 { Primary, Pistol, Smoke, Flash, Charge };

struct FOPWeaponStats
{
	FString Name;
	int32 Price = 0;
	float BodyDamage = 0, HeadDamage = 0, RPM = 0;
	int32 Mag = 0, Reserve = 0;
	float ReloadTime = 2.f;
	float SpreadStand = 0.1f;   // deg, first shot
	float SpreadMove = 4.f;     // deg, at full run speed
	float RunSpeed = 600.f;     // cm/s
	bool bAuto = false, bScope = false, bPrimary = false;
	TArray<FVector2D> Recoil;   // per shot (yaw, pitch) in deg, fixed pattern
};

OVERPRINT_API const FOPWeaponStats& OPWeapon(EOPWeaponId Id); // OPWeaponComponent.cpp
OVERPRINT_API int32 OPItemPrice(EOPItem Item);                // OPWeaponComponent.cpp; Smoke 300, Flash 200, Charge 600
OVERPRINT_API FString OPItemName(EOPItem Item);               // OPWeaponComponent.cpp

/** Pose of one player at one time: input for hit tests. */
struct FOPHitPose
{
	double Time = 0;
	FVector Location = FVector::ZeroVector; // capsule centre
	float Yaw = 0;
	float HalfHeight = 90.f;
	float Pitch = 0.f;   // aim pitch in degrees (the animation leans the upper body with it)
	bool bAlive = false;
};

/** Visible blocks and hit boxes use the same numbers. Boxes are yaw aligned, relative to the capsule centre. */
struct FOPHitShapes
{
	static constexpr float HeadPitchUp = 0.10f, HeadPitchDown = 0.28f, HeadPitchZ = 0.11f;
	FVector BodyCenter, BodyExtent, HeadCenter, HeadExtent;
	static FOPHitShapes Make(float HalfHeight, float Pitch = 0.f)
	{
		FOPHitShapes S;
		// measured from the skinned vertices of both team meshes (OPMeasure): head X -12..25, Y -6..23, top at 88 above the centre when standing
		S.HeadExtent = FVector(16, 14, 14);
		S.HeadCenter = FVector(7, 8, HalfHeight - 16 - (90.f - FMath::Min(HalfHeight, 90.f)) * 0.36f);
		S.HeadCenter.X += Pitch * (Pitch > 0.f ? HeadPitchUp : HeadPitchDown);   // head leans forward when looking up, back when looking down (measured with OPMeasure)
		S.HeadCenter.Z -= FMath::Max(Pitch, 0.f) * HeadPitchZ;
		const float Top = HalfHeight - 26;
		S.BodyExtent = FVector(22, 27, (Top + HalfHeight) * 0.5f);
		S.BodyCenter = FVector(-5, 0, (Top - HalfHeight) * 0.5f);
		return S;
	}
};
