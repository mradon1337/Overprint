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
	// OPRecoil.cpp fills the rest
	TArray<FVector2D> Recoil;   // aim offset of every shot (yaw, pitch) in deg, fixed pattern, Mag + 1 points
	float SpreadPerShot = 0.f, SpreadShotMax = 0.f;   // deg added per pattern position, and its limit
	float RecoilGrace = 0.15f, RecoilBack = 0.2f, RecoilBackPerDeg = 0.03f, RecoilBackMax = 0.5f;   // s: wait after a shot, then the way back
	float HandBack = 1.f, HandUp = 1.f, HandRoll = 0.f, HandSpeed = 24.f;   // kick of the gun in the hands: cm, deg, deg, 1/s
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
	float Speed = 0.f;   // horizontal speed (running leans the head forward and down)
	float Pitch = 0.f;   // aim pitch in degrees (the animation leans the upper body with it)
	// the animation state the drawn head depends on, filtered with the constants of the animation (OPHeadModel.h): Speed, Pitch, Angle and Drop are the smoothed values
	float Angle = 0.f;   // smoothed movement angle, 0..360, 0 = forward
	float Drop = 0.f;    // smoothed crouch drop of the pelvis (cm)
	float RawPitch = 0.f, RawSpeed = 0.f;   // unfiltered, only for the -OPHeadOld comparison
	uint8 AnimSet = 1;   // EOPAnimSet
	bool bAir = false;
	float AirT = 0.f, LandT = 99.f;   // s since take-off / since touching down: the jump and landing clips move the head
	bool bAlive = false;
};

/** Visible blocks and hit boxes use the same numbers. Boxes are yaw aligned, relative to the capsule centre. */
struct FOPHitShapes
{
	static constexpr float HeadPitchUp = 0.10f, HeadPitchDown = 0.28f, HeadPitchZ = 0.11f;
	FVector BodyCenter, BodyExtent, HeadCenter, HeadExtent;
	/** Hit boxes of a pose: the head centre comes from the animation model (OPHead::Centre). Defined in OPLagCompComponent.cpp. */
	static FOPHitShapes MakeFromPose(const FOPHitPose& Pose);
	static FOPHitShapes Make(float HalfHeight, float Pitch = 0.f, float Speed = 0.f)
	{
		FOPHitShapes S;
		// measured from the skinned vertices of both team meshes (OPMeasure): head X -12..25, Y -6..23, top at 88 above the centre when standing
		S.HeadExtent = FVector(15, 14, 15);
		S.HeadCenter = FVector(4, 6, HalfHeight - 20 - (90.f - FMath::Min(HalfHeight, 90.f)) * 0.36f);
		const float Run = FMath::Clamp((Speed - 80.f) / 220.f, 0.f, 1.f);   // live measurement with bots: run = +9 forward, -10 down, +3 right
		S.HeadCenter += FVector(9.f, 3.f, -10.f) * Run;
		S.HeadCenter.X += Pitch * (Pitch > 0.f ? HeadPitchUp : HeadPitchDown);   // head leans forward when looking up, back when looking down (measured with OPMeasure)
		S.HeadCenter.Z -= FMath::Max(Pitch, 0.f) * HeadPitchZ;
		const float Top = HalfHeight - 26;
		S.BodyExtent = FVector(22, 27, (Top + HalfHeight) * 0.5f);
		S.BodyCenter = FVector(-5, 0, (Top - HalfHeight) * 0.5f);
		return S;
	}
};
