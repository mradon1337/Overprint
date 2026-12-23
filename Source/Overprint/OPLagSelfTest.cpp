// -OPLagSelfTest: the pose history of lag compensation against a known motion at several frame rates (dev builds only).
#include "OPLagCompComponent.h"
#include "Components/CapsuleComponent.h"
#include "OPCharacter.h"
#include "Engine/NetDriver.h"
#include "Engine/PackageMapClient.h"
#include "OPHeadModel.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if !UE_BUILD_SHIPPING
void UOPLagCompComponent::RunSelfTest()
{
	// known motion: run along X, weave along Y, turn and crouch
	auto Truth = [](double T)
	{
		FOPHitPose P; P.Time = T; P.bAlive = true;
		P.Location = FVector(600.0 * T, 100.0 * FMath::Sin(3.0 * T), 90.0);
		P.Yaw = (float)FMath::Fmod(90.0 * T, 360.0);
		P.HalfHeight = FMath::Fmod(T, 1.0) < 0.5 ? 90.f : 65.f;
		return P;
	};
	struct FCase { const TCHAR* Name; double A, B; int32 Mode; }; // frame times in s: fixed A; random A..B; mostly A with B hitches
	const FCase Cases[] = { { TEXT("60fps"), 1 / 60.0, 0, 0 }, { TEXT("240fps"), 1 / 240.0, 0, 0 }, { TEXT("251fps"), 1 / 251.0, 0, 0 }, { TEXT("360fps"), 1 / 360.0, 0, 0 },
		{ TEXT("1000fps"), 0.001, 0, 0 }, { TEXT("random 0.5..30ms"), 0.0005, 0.03, 1 }, { TEXT("500fps with 50ms hitches"), 0.002, 0.05, 2 } };
	int32 Failed = 0;
	for (const FCase& Cs : Cases)
	{
		FOPPoseRing R;
		FRandomStream Rs(12345);
		double T = 0, PrevDt = Cs.A, MaxErr = 0, MinSpan = 1e9, MaxStep = 0;
		int32 Frame = 0, Checks = 0, Bad = 0;
		while (T < 4.0)
		{
			const double Dt = Cs.Mode == 0 ? Cs.A : (Cs.Mode == 1 ? Rs.FRandRange((float)Cs.A, (float)Cs.B) : (Frame % 97 == 0 ? Cs.B : Cs.A));
			T += Dt; ++Frame; MaxStep = FMath::Max(MaxStep, Dt); PrevDt = Dt;
			R.Push(Truth(T));
			if (T < 1.0) continue;
			FOPHitPose Out;
			// newest entry is the current pose
			if (!R.Get(T, Out) || !Out.Location.Equals(Truth(T).Location, 0.001)) ++Bad;
			const double Oldest = R.Ring[(R.Head - (R.Count - 1) + FOPPoseRing::Size) % FOPPoseRing::Size].Time;
			MinSpan = FMath::Min(MinSpan, T - Oldest);
			// any time inside the rewind limit plus margin
			const double Q = T - Rs.FRandRange(0.f, (float)(MaxRewind + 0.1));
			R.Get(Q, Out);
			const double Err = FVector::Dist(Out.Location, Truth(Q).Location);
			MaxErr = FMath::Max(MaxErr, Err); ++Checks;
			if (Err > 1.0) ++Bad;
		}
		const bool bOk = Bad == 0 && MinSpan >= MaxRewind + 0.1;
		if (!bOk) ++Failed;
		UE_LOG(LogTemp, Display, TEXT("OPLAGTEST %s %s: history >= %.3f s (need %.3f), max error %.3f cm over %d checks, bad %d, entries %d"),
			bOk ? TEXT("PASS") : TEXT("FAIL"), Cs.Name, MinSpan, MaxRewind + 0.1, MaxErr, Checks, Bad, R.Count);
	}
	UE_LOG(LogTemp, Display, TEXT("OPLAGTEST %s (%d cases failed)"), Failed ? TEXT("FAIL") : TEXT("PASS"), Failed);
}
#endif
