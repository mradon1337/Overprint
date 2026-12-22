#include "OPLagCompComponent.h"
#include "Components/CapsuleComponent.h"
#include "OPCharacter.h"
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
	struct FEst { double Offset = 0; double LastRender = 0; bool bInit = false; };
	TMap<TWeakObjectPtr<const UWorld>, FEst> GEst;
}

#if !UE_BUILD_SHIPPING
/** -OPHeadLog: head box (server) and drawn head (client) over time, compared by Scripts/headbox_an.py. */
static bool OPHeadLogOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPHeadLog")); return b; }
#endif

UOPLagCompComponent::UOPLagCompComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);
	Ring.SetNum(RingSize);
}

void UOPLagCompComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UOPLagCompComponent, Snap, COND_SkipOwner);
}

// ---------------------------------------------------------------- server history

bool UOPLagCompComponent::GetPoseAt(double Time, FOPHitPose& Out) const
{
	if (Count == 0) return false;
	auto At = [this](int32 I) -> const FOPHitPose& { return Ring[(Head - I + RingSize) % RingSize]; };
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
			Out.bAlive = Older.bAlive;
			return true;
		}
	}
	Out = At(Count - 1);
	return true;
}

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
	R.T = Snap.Time; R.L = FVector(Snap.Loc); R.Yaw = Snap.Yaw * (360.f / 65536.f); R.HH = Snap.HalfH; R.Pitch = (float)Snap.Pitch * (180.f / 255.f) - 90.f; R.bAir = (Snap.Flags & 1) != 0;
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
		// one entry per frame would give only RingSize / fps seconds of history (0.16 s at 600 fps): keep entries >= RingMinStep apart, overwrite the newest one otherwise
		if (Count == 0 || Now - Ring[Head].Time >= RingMinStep)
		{
			Head = (Head + 1) % RingSize;
			Count = FMath::Min(Count + 1, RingSize);
		}
		Ring[Head] = P;
#if !UE_BUILD_SHIPPING
		if (OPHeadLogOn() && P.bAlive && Now - LastHeadLog > 0.0075)
		{
			LastHeadLog = Now;
			const FVector HC = P.Location + FRotator(0.f, P.Yaw, 0.f).RotateVector(FOPHitShapes::MakeFromPose(P).HeadCenter);
			UE_LOG(LogTemp, Display, TEXT("OPHS %s %.4f %.1f %.1f %.1f %.1f %.1f %.0f %.1f %.1f %.1f %.1f %d"), *C->GetName(), Now, P.Location.X, P.Location.Y, P.Location.Z, P.Yaw, RawPitch, C->GetVelocity().Size2D(), P.HalfHeight, HC.X, HC.Y, HC.Z, C->GetCharacterMovement() && C->GetCharacterMovement()->IsFalling() ? 1 : 0);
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
			S.Yaw = Yaw; S.HalfH = HH; S.Pitch = Pit; S.Flags = P.bAir ? 1 : 0; S.Time = Now;
			Snap = S;
			LastSnapSend = Now;
		}
	}
	else if (C->GetLocalRole() == ROLE_SimulatedProxy)
	{
		UpdateVisual();
#if !UE_BUILD_SHIPPING
		const double Now = W->GetTimeSeconds();
		if (OPHeadLogOn() && C->IsAlive() && C->VisualRoot && Now - LastHeadLog > 0.03 && C->GetMesh() && C->GetMesh()->WasRecentlyRendered(0.1f))
		{
			LastHeadLog = Now;   // the bones are evaluated and the root has just been moved: this is what the frame draws
			const FTransform HT = C->GetMesh()->GetSocketTransform(TEXT("head")); const FVector HP = HT.GetLocation(), RL = C->VisualRoot->GetComponentLocation(); const FQuat HQ = HT.GetRotation();
			UE_LOG(LogTemp, Display, TEXT("OPHC %s %.4f %.1f %.1f %.1f %.4f %.4f %.4f %.4f %.1f %.1f %.1f %.1f %.1f %.1f %d %d %.1f %d %.1f"), *C->GetName(), GetRenderTime(W), HP.X, HP.Y, HP.Z, HQ.X, HQ.Y, HQ.Z, HQ.W, RL.X, RL.Y, RL.Z,
				C->VisualRoot->GetComponentRotation().Yaw, FRotator::NormalizeAxis(C->GetBaseAimRotation().Pitch), DeltaTime * 1000.f, C->GetCharacterMovement() && C->GetCharacterMovement()->IsFalling() ? 1 : 0, C->bVisAir ? 1 : 0, C->VisHalfHeight, C->bVisState ? 1 : 0, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		}
#endif
	}
}

void UOPLagCompComponent::UpdateVisual()
{
	AOPCharacter* C = Cast<AOPCharacter>(GetOwner());
	if (!C || Snaps.Num() == 0 || !C->IsAlive() || !C->VisualRoot) return;
	const double RT = GetRenderTime(GetWorld());

	int32 A = INDEX_NONE;
	for (int32 i = Snaps.Num() - 1; i >= 0; --i) if (Snaps[i].T <= RT) { A = i; break; }

	FVector Loc; float Yaw; float HHv, Pitv;
	if (A == INDEX_NONE)
	{
		Loc = Snaps[0].L; Yaw = Snaps[0].Yaw; HHv = Snaps[0].HH; Pitv = Snaps[0].Pitch;
	}
	else if (A == Snaps.Num() - 1)
	{
		const FRec& R = Snaps[A];
		Loc = R.L; Yaw = R.Yaw; HHv = R.HH; Pitv = R.Pitch;
		if (A > 0)
		{
			const FRec& Pv = Snaps[A - 1];
			const double Span = R.T - Pv.T;
			if (Span > 1e-4 && FVector::Dist(R.L, Pv.L) < 300.0)
			{
				const double Dt = FMath::Min(RT - R.T, 0.05);
				Loc += (R.L - Pv.L) / Span * Dt;
			}
		}
	}
	else
	{
		const FRec& R0 = Snaps[A];
		const FRec& R1 = Snaps[A + 1];
		if (FVector::Dist(R0.L, R1.L) > 300.0) { Loc = R0.L; Yaw = R0.Yaw; HHv = R0.HH; Pitv = R0.Pitch; }
		else
		{
			const float Al = (float)FMath::Clamp((RT - R0.T) / FMath::Max(1e-6, R1.T - R0.T), 0.0, 1.0);
			Loc = FMath::Lerp(R0.L, R1.L, Al);
			Yaw = R0.Yaw + FMath::FindDeltaAngleDegrees(R0.Yaw, R1.Yaw) * Al;
			HHv = FMath::Lerp(R0.HH, R1.HH, Al); Pitv = FMath::Lerp(R0.Pitch, R1.Pitch, Al);
		}
	}
	C->VisualRoot->SetWorldLocationAndRotation(Loc, FRotator(0.f, Yaw, 0.f));
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OPHeadOld"));
	C->VisHalfHeight = HHv; C->VisAimPitch = Pitv; C->bVisState = !bOld; C->bVisAir = A != INDEX_NONE ? Snaps[A].bAir : Snaps[0].bAir;   // crouch and aim as they were at the render time, like the position
}
