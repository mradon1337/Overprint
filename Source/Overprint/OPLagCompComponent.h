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
	UPROPERTY() uint8 Flags = 0;     // bit 0: in the air; bit 1: nothing had changed until the tick before this one (hold the previous snapshot until then); bit 2: the pose is the same as a server frame earlier (at rest)
	UPROPERTY() double Time = 0;
};

/** Server pose history. At most one kept entry per MinStep, but the newest entry is always the current pose, so the span is at least
 *  (Size - 2) * MinStep = 0.63 s at any frame rate, also with changing frame times. */
struct FOPPoseRing
{
	static constexpr int32 Size = 160;
	static constexpr double MinStep = 0.004;
	TArray<FOPHitPose> Ring;
	int32 Head = 0, Count = 0;
	FOPPoseRing() { Ring.SetNum(Size); }
	/** P.Time must not decrease. */
	void Push(const FOPHitPose& P);
	/** Pose at Time (interpolated, clamped to the oldest and newest entry). */
	bool Get(double Time, FOPHitPose& Out) const;
};

/** Server: history of poses (~0.6 s). Remote clients: snapshot buffer with server time, interpolated for rendering instead of CMC smoothing. */
UCLASS()
class OVERPRINT_API UOPLagCompComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UOPLagCompComponent();
	static constexpr double MaxRewind = 0.2;
	static constexpr double InterpDelay = 0.03; // s behind the newest server time
	/** Server: pose at Time (interpolated). */
	bool GetPoseAt(double Time, FOPHitPose& Out) const { return History.Get(Time, Out); }
#if !UE_BUILD_SHIPPING
	/** -OPLagSelfTest: runs FOPPoseRing with simulated frame times against a known motion, logs PASS / FAIL. */
	static void RunSelfTest();
#endif
	/** Client: server time of the world that is drawn now for remote players; on the server: now. Sent with every shot. */
	static double GetRenderTime(const UWorld* World);
	/** Client: server time of the remote players as they are on screen (placed during the last frame); what a shot reports. */
	static double GetShotTime(const UWorld* World);
	/** Listen host: true for a remote human player, whose body is drawn a little behind the server's capsule, interpolated.
	 *  The host's own shots are tested against the drawn pose; everybody else's against the history as before. */
	bool IsDrawnBehind() const { return bDrawnBehind; }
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
	struct FRec { double T = 0; FVector L = FVector::ZeroVector; float Yaw = 0, HH = 90, Pitch = 0; bool bAir = false, bFromRest = false, bRest = false; };
	FOPPoseRing History;
	OPHead::FSmoother Smooth;   // server: animation state filtered like the drawing
#if !UE_BUILD_SHIPPING
	double LastHeadLog = -10;
#endif
	TArray<FRec> Snaps;
	double LastSnapSend = -10;
	float SvAirT = 0.f, SvLandT = 99.f; bool bSvWasAir = false;   // server: jump / landing clip times, as the animation counts them
	bool bSnapMoved = false;   // server: the pose changed on the previous tick
	/** Places VisualRoot from Snaps at time RT (in the clock the snaps are stamped with). */
	void UpdateVisual(double RT);
	// listen host: Snaps stamped with the remote player's own move time stamps, so uneven packet arrival does not show
	void UpdateHostVisual(class AOPCharacter* C);
	double HostOffset = 0, HostRender = 0;
	bool bDrawnBehind = false;
};
