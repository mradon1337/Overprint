#pragma once
#include "CoreMinimal.h"

struct FOPHitPose;

/**
 * Where the drawn head is, as a function of the animation state. Shared by the animation (OPAnim.cpp: the same smoothing constants and step
 * functions) and by the server (lag compensation history: the same state is advanced every tick), so the head box follows what is drawn.
 */
namespace OPHead
{
	constexpr float VelRate = 40.f;     // first filter of the rendered velocity (per second)
	constexpr float SpeedRate = 18.f, AngleRate = 14.f, DropRate = 20.f, PitchRate = 30.f;   // animation smoothing

	/** Head bone space point that is the centre of the head box (fitted on standing characters). */
	inline FVector BoneLocal() { return FVector(3.7, 4.3, -1.7); }

	inline float DropOf(float HalfHeight) { return FMath::Max(0.f, 90.f - HalfHeight) * 1.15f; }
	inline float StepSpeed(float Sm, float Target, float Dt) { return FMath::FInterpTo(Sm, Target, Dt, SpeedRate); }
	/** Sm in [0,360), Target (-180..180]; only follows while the raw speed is above 20. */
	inline float StepAngle(float Sm, float Target, float RawSpeed, float Dt)
	{
		if (RawSpeed <= 20.f) return Sm;
		return FMath::Fmod(Sm + FMath::FindDeltaAngleDegrees(Sm, Target) * FMath::Min(1.f, Dt * AngleRate) + 360.f, 360.f);
	}
	inline float StepDrop(float Sm, float Target, float Dt) { return FMath::FInterpTo(Sm, Target, Dt, DropRate); }
	inline float StepPitch(float Sm, float Target, float Dt) { return FMath::FInterpTo(Sm, Target, Dt, PitchRate); }
	/** Angle of a world velocity against the facing, degrees, positive = to the right (0 when too slow). */
	inline float MoveAngle(const FVector2D& V, float YawDeg)
	{
		if (V.Size() <= 5.f) return 0.f;
		const FRotator YR(0, YawDeg, 0);
		const FVector V3(V.X, V.Y, 0.f);
		return FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(V3, YR.RotateVector(FVector(0, 1, 0))), FVector::DotProduct(V3, YR.RotateVector(FVector(1, 0, 0)))));
	}

	/** Server-side copy of the whole filter chain the drawing applies (velocity filter, then the animation smoothing). */
	struct FSmoother
	{
		FVector2D Vel = FVector2D::ZeroVector; FVector2D PrevLoc = FVector2D::ZeroVector; bool bHavePrev = false;
		float Speed = 0.f, Angle = 0.f, Pitch = 0.f, Drop = 0.f; bool bInit = false;
		void Step(float Dt, const FVector& Loc, float YawDeg, float AimPitch, float HalfHeight)
		{
			if (Dt < 1e-5f) return;
			FVector2D Raw = bHavePrev ? (FVector2D(Loc.X, Loc.Y) - PrevLoc) / Dt : FVector2D::ZeroVector;
			if (Raw.SizeSquared() > 3000.0 * 3000.0) Raw = FVector2D::ZeroVector;
			PrevLoc = FVector2D(Loc.X, Loc.Y); bHavePrev = true;
			Vel = FMath::Lerp(Vel, Raw, 1.f - FMath::Exp(-Dt * VelRate));
			const float InSpeed = Vel.Size(), InAngle = MoveAngle(Vel, YawDeg), InDrop = DropOf(HalfHeight);
			if (!bInit) { bInit = true; Speed = InSpeed; Angle = FMath::Fmod(InAngle + 360.f, 360.f); Drop = InDrop; Pitch = AimPitch; return; }
			const float D = FMath::Min(Dt, 0.1f);
			Speed = StepSpeed(Speed, InSpeed, D);
			Angle = StepAngle(Angle, InAngle, InSpeed, D);
			Drop = StepDrop(Drop, InDrop, D);
			Pitch = StepPitch(Pitch, AimPitch, D);
		}
	};

	/** -OPHeadFree (not in shipping): the head swings with the clips as in v0.6.0 and the server uses the old take-off table. For comparisons. */
	OVERPRINT_API bool Free();

	/**
	 * The drawn pose of other players puts its head exactly here (OPAnim.cpp, OPHeadHold), so this is what the server rewinds to.
	 * Head box centre in the capsule frame (X forward, Y right, Z up from the capsule centre) for a pose. */
	OVERPRINT_API FVector Centre(const FOPHitPose& Pose);
}
