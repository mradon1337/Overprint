#include "OPHeadModel.h"
#include "OPTypes.h"
#include "OPAnim.h"

#include "OPHeadTable.inc"

FVector OPHead::Centre(const FOPHitPose& P)
{
	const int32 Set = FMath::Clamp((int32)P.AnimSet, 0, 2);
	FVector H;
	if (P.bAir) H = FVector(GHeadAir[Set][0], GHeadAir[Set][1], GHeadAir[Set][2]);
	else
	{
		const FOPLocoW W = OPComputeLoco(FOPAnimLib::Get().Set[Set], P.Speed, P.Angle);
		auto V = [](const float* A) { return FVector(A[0], A[1], A[2]); };
		const FVector Idle = V(GHeadIdle[Set]);
		const FVector Walk = FMath::Lerp(V(GHeadWalk[Set][W.D0]), V(GHeadWalk[Set][W.D1]), W.F);
		const FVector Jog = FMath::Lerp(V(GHeadJog[Set][W.D0]), V(GHeadJog[Set][W.D1]), W.F);
		const float Move = 1.f - W.WI;
		H = Idle * W.WI + (Walk * (1.f - W.WJ) + Jog * W.WJ) * Move;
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
