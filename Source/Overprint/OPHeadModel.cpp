#include "OPHeadModel.h"
#include "OPTypes.h"
#include "OPAnim.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "OPHeadTable.inc"

bool OPHead::Free()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPHeadFree"));
	return b;
#endif
}

FVector OPHead::Centre(const FOPHitPose& P)
{
	const int32 Set = FMath::Clamp((int32)P.AnimSet, 0, 2);
	FVector H;
	// a table over time: GHeadStep apart, the last entry held
	auto Over = [](const float (*T)[3], float Time)
	{
		const float X = FMath::Clamp(Time / GHeadStep, 0.f, (float)(GHeadSteps - 1));
		const int32 I = FMath::Min((int32)X, GHeadSteps - 2);
		return FMath::Lerp(FVector(T[I][0], T[I][1], T[I][2]), FVector(T[I + 1][0], T[I + 1][1], T[I + 1][2]), X - I);
	};
	const bool bFree = Free();
	const FVector Air(GHeadAir[Set][0], GHeadAir[Set][1], GHeadAir[Set][2]);
	// the head while the feet are on the ground (idle / walk / jog by speed and direction)
	auto Ground = [&]()
	{
		const FOPLocoW W = OPComputeLoco(FOPAnimLib::Get().Set[Set], P.Speed, P.Angle);
		auto V = [](const float* A) { return FVector(A[0], A[1], A[2]); };
		const FVector Idle = V(GHeadIdle[Set]);
		const FVector Walk = FMath::Lerp(V(GHeadWalk[Set][W.D0]), V(GHeadWalk[Set][W.D1]), W.F);
		const FVector Jog = FMath::Lerp(V(GHeadJog[Set][W.D0]), V(GHeadJog[Set][W.D1]), W.F);
		const float Move = 1.f - W.WI;
		return FVector(Idle * W.WI + (Walk * (1.f - W.WJ) + Jog * W.WJ) * Move);
	};
	if (bFree)
	{
		if (P.bAir) H = P.AirT < GHeadStep * (GHeadSteps - 1) ? Over(GHeadTakeoff[Set], P.AirT) : Air;
		else
		{
			H = Ground();
			if (P.LandT < GHeadStep * (GHeadSteps - 1)) H += Over(GHeadLand[Set], P.LandT);
		}
	}
	else if (P.bAir)
	{
		// take-off: one continuous move from the ground pose to the air pose (the clips jump by 26 cm; the drawn pose follows this instead)
		H = FMath::Lerp(Ground(), Air, FMath::SmoothStep(0.f, 0.2f, P.AirT));
	}
	else
	{
		H = Ground();
		// landing: back from the air pose, with a dip of about half of the clip's
		if (P.LandT < 0.12f) H = FMath::Lerp(Air, H, FMath::SmoothStep(0.f, 0.12f, P.LandT));
		if (P.LandT < GHeadStep * (GHeadSteps - 1)) H += Over(GHeadLand[Set], P.LandT) * (0.5f * FMath::SmoothStep(0.f, 0.1f, P.LandT));
	}
	// crouching: ACharacter::OnStartCrouch lifts the mesh by the capsule shrink, so the feet stay on the floor (the capsule centre goes down by 90 - HH). The head then only goes
	// down with the smoothed pelvis drop (fitted: 1.005, forward -0.045 per cm, Scripts/headbox_pfit.py). Measured with the real input path (ACharacter::Crouch), hb10..hb13.
	H.Z += 90.f - P.HalfHeight;
	H.Z -= 1.005f * P.Drop;
	H.X -= 0.045f * P.Drop;
	// aim pitch: the upper body leans with it
	if (P.Pitch > 0.f) { H.X += P.Pitch * 0.127f; H.Z -= P.Pitch * 0.086f; }
	else { H.X += P.Pitch * 0.209f; H.Z -= P.Pitch * 0.044f; }
	return H;
}
