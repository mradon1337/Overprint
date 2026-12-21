#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OPTypes.h"
#include "OPLagCompComponent.generated.h"

/** Server: history of poses (~0.5 s). Remote clients: snapshot buffer with server time, interpolated for rendering instead of CMC smoothing. */
UCLASS()
class OVERPRINT_API UOPLagCompComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UOPLagCompComponent();
	static constexpr double MaxRewind = 0.2;
	static constexpr double InterpDelay = 0.03; // s behind the newest server time
	/** Server: pose at Time (interpolated). */
	bool GetPoseAt(double Time, FOPHitPose& Out) const;
	/** Client: server time of the world that is drawn now for remote players; on the server: now. Sent with every shot. */
	static double GetRenderTime(const UWorld* World);
	/** Ray against the two yaw aligned boxes. OutT in 0..1. */
	static bool TestPose(const FOPHitPose& Pose, const FVector& Start, const FVector& End, float& OutT, bool& bOutHead);
};
