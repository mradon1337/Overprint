#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "OPTypes.h"
#include "OPHeadModel.h"
#include "OPLagCompComponent.generated.h"

/** One replicated snapshot of a player, stamped with server time. */
USTRUCT()
struct FOPLagSnap
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize100 Loc = FVector_NetQuantize100(0, 0, 0);
	UPROPERTY() uint16 Yaw = 0;
	UPROPERTY() uint8 HalfH = 90;
	UPROPERTY() uint8 Pitch = 128;   // aim pitch, (p + 90) * 255 / 180
	UPROPERTY() uint8 Flags = 0;     // bit 0: in the air
	UPROPERTY() double Time = 0;
};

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
	/** Debug (net test): current estimate of serverTime - clientTime, 0 if none yet. */
	static double DebugOffset(const UWorld* World);
#if !UE_BUILD_SHIPPING
	/** Net test: gaps between server timestamps of consecutive snapshots of moving players (ms), reset by the reader. */
	static double DbgGapSum; static double DbgGapMax; static int32 DbgGapN;
#endif
	/** Ray against the two yaw aligned boxes. OutT in 0..1. */
	static bool TestPose(const FOPHitPose& Pose, const FVector& Start, const FVector& End, float& OutT, bool& bOutHead);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Snap) FOPLagSnap Snap;
	UFUNCTION() void OnRep_Snap();

private:
	struct FRec { double T = 0; FVector L = FVector::ZeroVector; float Yaw = 0, HH = 90, Pitch = 0; bool bAir = false; };
	static constexpr int32 RingSize = 160;       // entries at >= 4 ms spacing = at least 0.64 s, independent of the server frame rate
	static constexpr double RingMinStep = 0.004;
	TArray<FOPHitPose> Ring;
	OPHead::FSmoother Smooth;   // server: animation state filtered like the drawing
	int32 Head = 0, Count = 0;
	TArray<FRec> Snaps;
	double LastSnapSend = -10;
#if !UE_BUILD_SHIPPING
	double LastHeadLog = -10;
#endif
	void UpdateVisual();
};
