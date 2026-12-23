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

namespace
{
	struct FEst { double Offset = 0; double LastRender = 0; double Drawn = 0; uint64 DrawnFrame = 0; bool bInit = false; };
	TMap<TWeakObjectPtr<const UWorld>, FEst> GEst;
}

#if !UE_BUILD_SHIPPING
/** -OPHeadLog: head box (server) and drawn head (client) over time, compared by Scripts/headbox_an.py. */
/** The same id for a character on the server and on a client (its network GUID), so the analysis never pairs two different players. */
static FString OPLogId(const AActor* A)
{
	const UNetDriver* D = A && A->GetWorld() ? A->GetWorld()->GetNetDriver() : nullptr;
	return D && D->GuidCache.IsValid() ? D->GuidCache->GetNetGUID(A).ToString() : FString(TEXT("-"));
}
static bool OPHeadLogOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPHeadLog")); return b; }
#endif

UOPLagCompComponent::UOPLagCompComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);
}

void UOPLagCompComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UOPLagCompComponent, Snap, COND_SkipOwner);
}

// ---------------------------------------------------------------- server history

void FOPPoseRing::Push(const FOPHitPose& P)
{
	// a new slot only when the newest entry is MinStep after the one before it; otherwise the newest one is overwritten.
	// (comparing with the newest entry itself, as before, never advanced above 250 fps: that entry moved along every frame)
	if (Count < 2 || Ring[Head].Time - Ring[(Head - 1 + Size) % Size].Time >= MinStep)
	{
		Head = (Head + 1) % Size;
		Count = FMath::Min(Count + 1, Size);
	}
	Ring[Head] = P;
}

bool FOPPoseRing::Get(double Time, FOPHitPose& Out) const
{
	if (Count == 0) return false;
	auto At = [this](int32 I) -> const FOPHitPose& { return Ring[(Head - I + Size) % Size]; };
	const FOPHitPose& Newest = At(0);
	if (Time >= Newest.Time) { Out = Newest; return true; }
	for (int32 i = 1; i < Count; ++i)
	{
		const FOPHitPose& Older = At(i);
		if (Older.Time <= Time)
		{
			const FOPHitPose& Newer = At(i - 1);
			const double Span = FMath::Max(1e-6, Newer.Time - Older.Time);
			const float A = (float)FMath::Clamp((Time - Older.Time) / Span, 0.0, 1.0);
			Out.Time = Time;
			Out.Location = FMath::Lerp(Older.Location, Newer.Location, A);
			Out.Yaw = Older.Yaw + FMath::FindDeltaAngleDegrees(Older.Yaw, Newer.Yaw) * A;
			Out.HalfHeight = FMath::Lerp(Older.HalfHeight, Newer.HalfHeight, A);
			Out.Pitch = FMath::Lerp(Older.Pitch, Newer.Pitch, A);
			Out.Speed = FMath::Lerp(Older.Speed, Newer.Speed, A);
			Out.Angle = FMath::Fmod(Older.Angle + FMath::FindDeltaAngleDegrees(Older.Angle, Newer.Angle) * A + 360.f, 360.f);
			Out.Drop = FMath::Lerp(Older.Drop, Newer.Drop, A);
			Out.RawPitch = FMath::Lerp(Older.RawPitch, Newer.RawPitch, A); Out.RawSpeed = FMath::Lerp(Older.RawSpeed, Newer.RawSpeed, A);
			Out.AnimSet = Older.AnimSet; Out.bAir = Older.bAir;
			// these count up from the older entry (they restart at take-off and landing, so they cannot be blended with the newer one)
			Out.AirT = Older.bAir ? Older.AirT + (float)(Time - Older.Time) : 0.f; Out.LandT = Older.bAir ? 99.f : Older.LandT + (float)(Time - Older.Time);
			Out.bAlive = Older.bAlive;
			return true;
		}
	}
	Out = At(Count - 1);
	return true;
}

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

static bool Slab(const FVector& S, const FVector& E, const FVector& Center, const FVector& Ext, float& OutT)
{
	const FVector Min = Center - Ext, Max = Center + Ext;
	const FVector D = E - S;
	double T0 = 0.0, T1 = 1.0;
	for (int32 a = 0; a < 3; ++a)
	{
		if (FMath::Abs(D[a]) < 1e-9)
		{
			if (S[a] < Min[a] || S[a] > Max[a]) return false;
		}
		else
		{
			const double Inv = 1.0 / D[a];
			double Ta = (Min[a] - S[a]) * Inv, Tb = (Max[a] - S[a]) * Inv;
			if (Ta > Tb) Swap(Ta, Tb);
			T0 = FMath::Max(T0, Ta);
			T1 = FMath::Min(T1, Tb);
			if (T0 > T1) return false;
		}
	}
	OutT = (float)T0;
	return true;
}

FOPHitShapes FOPHitShapes::MakeFromPose(const FOPHitPose& Pose)
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OPHeadOld"));   // measurement of the previous model: speed-only box, raw pitch and speed
	if (bOld) return Make(Pose.HalfHeight, Pose.RawPitch, Pose.RawSpeed);
	FOPHitShapes S = Make(Pose.HalfHeight);
	S.HeadCenter = OPHead::Centre(Pose);
	return S;
}

bool UOPLagCompComponent::TestPose(const FOPHitPose& Pose, const FVector& Start, const FVector& End, float& OutT, bool& bOutHead)
{
	const FRotator R(0.f, Pose.Yaw, 0.f);
	const FVector S = R.UnrotateVector(Start - Pose.Location);
	const FVector E = R.UnrotateVector(End - Pose.Location);
	const FOPHitShapes Sh = FOPHitShapes::MakeFromPose(Pose);
	float TB = 0, TH = 0;
	const bool bB = Slab(S, E, Sh.BodyCenter, Sh.BodyExtent, TB);
	const bool bH = Slab(S, E, Sh.HeadCenter, Sh.HeadExtent, TH);
	if (bH && (!bB || TH <= TB)) { OutT = TH; bOutHead = true; return true; }
	if (bB) { OutT = TB; bOutHead = false; return true; }
	return false;
}

// ---------------------------------------------------------------- render time

double UOPLagCompComponent::GetRenderTime(const UWorld* World)
{
	if (!World) return 0.0;
	const double Now = World->GetTimeSeconds();
	if (World->GetNetMode() != NM_Client) return Now;
	FEst* E = GEst.Find(TWeakObjectPtr<const UWorld>(World));
	if (!E || !E->bInit) return Now;
	const double R = FMath::Max(Now + E->Offset - InterpDelay, E->LastRender);
	E->LastRender = R;
	return R;
}

double UOPLagCompComponent::GetShotTime(const UWorld* World)
{
	const FEst* E = World ? GEst.Find(TWeakObjectPtr<const UWorld>(World)) : nullptr;
	if (E && E->bInit && GFrameCounter - E->DrawnFrame <= 2) return E->Drawn;
	return GetRenderTime(World);
}

#if !UE_BUILD_SHIPPING
double UOPLagCompComponent::DbgGapSum = 0; double UOPLagCompComponent::DbgGapMax = 0; int32 UOPLagCompComponent::DbgGapN = 0;
#endif

double UOPLagCompComponent::DebugOffset(const UWorld* World)
{
	const FEst* E = GEst.Find(TWeakObjectPtr<const UWorld>(World));
	return E && E->bInit ? E->Offset : 0.0;
}

void UOPLagCompComponent::OnRep_Snap()
{
	UWorld* W = GetWorld();
	if (!W) return;
	if (Snap.Time <= 0.0) return; // default value before the first real snapshot
	const double Now = W->GetTimeSeconds();
	const double Sample = Snap.Time - Now;
	for (auto It = GEst.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
	FEst& E = GEst.FindOrAdd(TWeakObjectPtr<const UWorld>(W));
	if (!E.bInit) { E.bInit = true; E.Offset = Sample; }
	else E.Offset += (Sample - E.Offset) * (Sample > E.Offset ? 0.3 : 0.01);

	if (Snaps.Num() > 0 && Snap.Time <= Snaps.Last().T) return;
#if !UE_BUILD_SHIPPING
	if (Snaps.Num() > 0 && FVector::DistSquared(FVector(Snap.Loc), Snaps.Last().L) > 1.f && Snap.Time - Snaps.Last().T < 0.2)
	{ const double G = (Snap.Time - Snaps.Last().T) * 1000.0; DbgGapSum += G; DbgGapMax = FMath::Max(DbgGapMax, G); ++DbgGapN; }
#endif
	FRec R;
	R.T = Snap.Time; R.L = FVector(Snap.Loc); R.Yaw = Snap.Yaw * (360.f / 65536.f); R.HH = Snap.HalfH; R.Pitch = (float)Snap.Pitch * (180.f / 255.f) - 90.f; R.bAir = (Snap.Flags & 1) != 0; R.bFromRest = (Snap.Flags & 2) != 0;
	Snaps.Add(R);
	if (Snaps.Num() > 32) Snaps.RemoveAt(0, Snaps.Num() - 32, EAllowShrinking::No);
}

// ---------------------------------------------------------------- tick

void UOPLagCompComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AOPCharacter* C = Cast<AOPCharacter>(GetOwner());
	UWorld* W = GetWorld();
	if (!C || !W) return;

	if (C->HasAuthority())
	{
		const double Now = W->GetTimeSeconds();
		FOPHitPose P = C->GetHitPose();
		P.Time = Now;
		const float RawPitch = P.Pitch; P.RawPitch = P.Pitch; P.RawSpeed = P.Speed;
		// the same filter chain as the drawing: the head box follows the smoothed animation state, not the raw one
		Smooth.Step(DeltaTime, P.Location, P.Yaw, P.Pitch, P.HalfHeight);
		P.Speed = Smooth.Speed; P.Angle = Smooth.Angle; P.Pitch = Smooth.Pitch; P.Drop = Smooth.Drop;
		if (P.bAir) { SvAirT += DeltaTime; SvLandT = 99.f; }
		else { SvLandT = bSvWasAir ? 0.f : FMath::Min(SvLandT + DeltaTime, 99.f); SvAirT = 0.f; }
		bSvWasAir = P.bAir; P.AirT = SvAirT; P.LandT = SvLandT;
		History.Push(P);
#if !UE_BUILD_SHIPPING
		if (OPHeadLogOn() && P.bAlive && Now - LastHeadLog > 0.0075)
		{
			LastHeadLog = Now;
			const FVector HC = P.Location + FRotator(0.f, P.Yaw, 0.f).RotateVector(FOPHitShapes::MakeFromPose(P).HeadCenter);
			UE_LOG(LogTemp, Display, TEXT("OPHS %s %.4f %.1f %.1f %.1f %.1f %.1f %.0f %.1f %.1f %.1f %.1f %d %s"), *C->GetName(), Now, P.Location.X, P.Location.Y, P.Location.Z, P.Yaw, RawPitch, C->GetVelocity().Size2D(), P.HalfHeight, HC.X, HC.Y, HC.Z, C->GetCharacterMovement() && C->GetCharacterMovement()->IsFalling() ? 1 : 0, *OPLogId(C));
		}
#endif

		const uint16 Yaw = (uint16)(FMath::RoundToInt(FRotator::ClampAxis(P.Yaw) * (65536.f / 360.f)) & 0xFFFF);
		const uint8 HH = (uint8)FMath::Clamp(FMath::RoundToInt(P.HalfHeight), 0, 255);
		const uint8 Pit = (uint8)FMath::Clamp(FMath::RoundToInt((FMath::Clamp(RawPitch, -90.f, 90.f) + 90.f) * (255.f / 180.f)), 0, 255);
		const bool bChanged = FVector::DistSquared(FVector(Snap.Loc), P.Location) > 0.0025 || Snap.Yaw != Yaw || Snap.HalfH != HH || Snap.Pitch != Pit || (Snap.Flags & 1) != (P.bAir ? 1 : 0);
		if (bChanged || Now - LastSnapSend > 0.25)
		{
			FOPLagSnap S;
			S.Loc = FVector_NetQuantize100(P.Location);
			// a change after a rest: the client must not spread it over the whole time since the previous snapshot (it was sent long ago)
			const bool bFromRest = bChanged && (!bSnapMoved || (Snap.Flags & 2) != 0 && Snap.Time == Now);
			S.Yaw = Yaw; S.HalfH = HH; S.Pitch = Pit; S.Flags = (P.bAir ? 1 : 0) | (bFromRest ? 2 : 0); S.Time = Now;
			Snap = S;
			LastSnapSend = Now;
		}
		if (C->GetNetMode() == NM_ListenServer && C->GetRemoteRole() == ROLE_AutonomousProxy && !C->IsLocallyControlled()) UpdateHostVisual(C);
		bSnapMoved = bChanged;
	}
	else if (C->GetLocalRole() == ROLE_SimulatedProxy)
	{
		const double RT = GetRenderTime(W);
		UpdateVisual(RT);
		if (FEst* E = GEst.Find(TWeakObjectPtr<const UWorld>(W))) { E->Drawn = RT; E->DrawnFrame = GFrameCounter; }
#if !UE_BUILD_SHIPPING
		const double Now = W->GetTimeSeconds();
		if (OPHeadLogOn() && C->IsAlive() && C->VisualRoot && Now - LastHeadLog > 0.03 && C->GetMesh() && C->GetMesh()->WasRecentlyRendered(0.03f))
		{
			LastHeadLog = Now;   // the bones are evaluated and the root has just been moved: this is what the frame draws
			const FTransform HT = C->GetMesh()->GetSocketTransform(TEXT("head")); const FVector HP = HT.GetLocation(), RL = C->VisualRoot->GetComponentLocation(); const FQuat HQ = HT.GetRotation();
			UE_LOG(LogTemp, Display, TEXT("OPHC %s %.4f %.1f %.1f %.1f %.4f %.4f %.4f %.4f %.1f %.1f %.1f %.1f %.1f %.1f %d %d %.1f %d %.1f %s"), *C->GetName(), GetRenderTime(W), HP.X, HP.Y, HP.Z, HQ.X, HQ.Y, HQ.Z, HQ.W, RL.X, RL.Y, RL.Z,
				C->VisualRoot->GetComponentRotation().Yaw, FRotator::NormalizeAxis(C->GetBaseAimRotation().Pitch), DeltaTime * 1000.f, C->GetCharacterMovement() && C->GetCharacterMovement()->IsFalling() ? 1 : 0, C->bVisAir ? 1 : 0, C->VisHalfHeight, C->bVisState ? 1 : 0, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), *OPLogId(C));
		}
#endif
	}
}

// The capsule of a remote player only moves when one of his moves arrives (128 a second, unevenly): drawn directly it stands still in
// most frames of a fast host. So the host draws him like a client draws others: between known positions, InterpDelay behind.
void UOPLagCompComponent::UpdateHostVisual(AOPCharacter* C)
{
	UCharacterMovementComponent* M = C->GetCharacterMovement();
	if (!M || !C->VisualRoot || !C->IsAlive() || !M->HasPredictionData_Server()) return;
	const FNetworkPredictionData_Server_Character* Sd = M->GetPredictionData_Server_Character();
	const double Ts = Sd->CurrentClientTimeStamp;
	if (Ts <= 0.0) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bReset = Snaps.Num() > 0 && Ts < Snaps.Last().T - 1.0;   // the engine restarts the time stamps every few minutes
	if (bReset) Snaps.Reset();
	if (Snaps.Num() == 0)
	{
		HostOffset = Ts - Now; HostRender = 0;
		if (!bDrawnBehind) { bDrawnBehind = true; C->VisualRoot->SetUsingAbsoluteLocation(true); C->VisualRoot->SetUsingAbsoluteRotation(true); }
	}
	if (Snaps.Num() == 0 || Ts > Snaps.Last().T)
	{
		const double Sample = Ts - Now;
		HostOffset += (Sample - HostOffset) * (Sample > HostOffset ? 0.3 : 0.01);
		const FOPHitPose P = C->GetHitPose();
		FRec R; R.T = Ts; R.L = P.Location; R.Yaw = P.Yaw; R.HH = P.HalfHeight; R.Pitch = P.Pitch; R.bAir = P.bAir;
		Snaps.Add(R);
		if (Snaps.Num() > 32) Snaps.RemoveAt(0, Snaps.Num() - 32, EAllowShrinking::No);
	}
	HostRender = FMath::Max(Now + HostOffset - InterpDelay, HostRender);
	UpdateVisual(HostRender);
}

void UOPLagCompComponent::UpdateVisual(double RT)
{
	AOPCharacter* C = Cast<AOPCharacter>(GetOwner());
	if (!C || Snaps.Num() == 0 || !C->IsAlive() || !C->VisualRoot) return;

	// time the older snapshot of a pair really held until: after a rest the change happened in the last server tick before the newer one
	constexpr double ServerTick = 1.0 / 128.0;
#if !UE_BUILD_SHIPPING
	static const bool bNoFix = FParse::Param(FCommandLine::Get(), TEXT("OPHeadNoFix"));   // measurement: draw as before the crouch fixes
#else
	constexpr bool bNoFix = false;
#endif
	auto HeldUntil = [](const FRec& Older, const FRec& Newer) { return Newer.bFromRest && !bNoFix ? FMath::Max(Older.T, Newer.T - ServerTick) : Older.T; };
	int32 A = INDEX_NONE;
	for (int32 i = Snaps.Num() - 1; i >= 0; --i) if (Snaps[i].T <= RT) { A = i; break; }

	FVector Loc; float Yaw; float HHv, Pitv; bool bAirV;
	if (A == INDEX_NONE)
	{
		Loc = Snaps[0].L; Yaw = Snaps[0].Yaw; HHv = Snaps[0].HH; Pitv = Snaps[0].Pitch; bAirV = Snaps[0].bAir;
	}
	else if (A == Snaps.Num() - 1)
	{
		const FRec& R = Snaps[A];
		Loc = R.L; Yaw = R.Yaw; HHv = R.HH; Pitv = R.Pitch; bAirV = R.bAir;
		if (A > 0)
		{
			const FRec& Pv = Snaps[A - 1];
			const double Span = R.T - HeldUntil(Pv, R);
			if (Span > 1e-4 && FVector::Dist(R.L, Pv.L) < 300.0)
			{
				FVector Vel = (R.L - Pv.L) / Span;
				// a crouch moves the capsule centre in one step and a landing ends the fall: neither is a velocity to carry on
				if (!bNoFix && (R.HH != Pv.HH || (Pv.bAir && !R.bAir))) Vel.Z = 0.0;
				Loc += Vel * FMath::Min(RT - R.T, 0.05);
			}
		}
	}
	else
	{
		const FRec& R0 = Snaps[A];
		const FRec& R1 = Snaps[A + 1];
		bAirV = R0.bAir;
		if (FVector::Dist(R0.L, R1.L) > 300.0) { Loc = R0.L; Yaw = R0.Yaw; HHv = R0.HH; Pitv = R0.Pitch; }
		else
		{
			const double T0 = HeldUntil(R0, R1);
			const float Al = (float)FMath::Clamp((RT - T0) / FMath::Max(1e-6, R1.T - T0), 0.0, 1.0);
			Loc = FMath::Lerp(R0.L, R1.L, Al);
			Yaw = R0.Yaw + FMath::FindDeltaAngleDegrees(R0.Yaw, R1.Yaw) * Al;
			HHv = FMath::Lerp(R0.HH, R1.HH, Al); Pitv = FMath::Lerp(R0.Pitch, R1.Pitch, Al);
		}
	}
	C->VisualRoot->SetWorldLocationAndRotation(Loc, FRotator(0.f, Yaw, 0.f));
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OPHeadOld"));
	C->VisHalfHeight = HHv; C->VisAimPitch = Pitv; C->bVisState = !bOld; C->bVisAir = bAirV;   // crouch and aim as they were at the render time, like the position
	// the feet stay on the floor of the render time too: the engine offsets the mesh by the newest replicated crouch state, which is not the drawn one
	if (!bOld && !bNoFix && C->GetMesh())
	{
		FVector MeshAt = C->GetMesh()->GetRelativeLocation();
		if (!FMath::IsNearlyEqual(MeshAt.Z, (double)-HHv, 0.01)) { MeshAt.Z = -HHv; C->GetMesh()->SetRelativeLocation(MeshAt); }
		// the engine writes the relative offset without moving the component: with a body that stands still it would stay drawn where it was
		else if (FMath::Abs(C->GetMesh()->GetComponentLocation().Z - (Loc.Z - HHv)) > 0.5) C->GetMesh()->UpdateComponentToWorld();
	}
}
