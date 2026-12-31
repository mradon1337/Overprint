#include "OPAnim.h"
#include "OPReload.h"
#include "OPCharacter.h"
#include "OPHeadModel.h"
#include "OPTypes.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "AnimationRuntime.h"
#include "Animation/AnimationPoseData.h"
#include "BoneContainer.h"
#include "TwoBoneIK.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogOPAnim, Log, All);

// ---------------------------------------------------------------- library

static const TCHAR* GDirs[8] = { TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"), TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left") };

static UAnimSequence* LoadSeq(const FString& Rel)
{
	const FString Path = FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/%s.%s"), *Rel, *FPaths::GetCleanFilename(Rel));
	UAnimSequence* S = LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (S) S->AddToRoot(); else UE_LOG(LogOPAnim, Warning, TEXT("missing animation %s"), *Path);
	return S;
}

static float MeasureSpeed(UAnimSequence* S)
{
	if (!S || S->GetPlayLength() < 0.05f) return 300.f;
	const FTransform RM = S->ExtractRootMotionFromRange(0.0, S->GetPlayLength(), FAnimExtractContext(0.0, true));
	const float V = FVector2D(RM.GetTranslation().X, RM.GetTranslation().Y).Size() / S->GetPlayLength();
	return V > 20.f ? V : 300.f;
}

static void LoadLoco(FOPLocoClips& L, const TCHAR* Dir, const TCHAR* Prefix, const TCHAR* Kind)
{
	float Sum = 0.f; int32 N = 0;
	for (int32 i = 0; i < 8; ++i)
	{
		L.Clip[i] = LoadSeq(FString::Printf(TEXT("%s/%s/MF_%s_%s_%s"), Dir, Kind, Prefix, Kind, GDirs[i]));
		L.Speed[i] = MeasureSpeed(L.Clip[i]);
		if (L.Clip[i]) { Sum += L.Speed[i] * L.Clip[i]->GetPlayLength(); ++N; }
		UE_LOG(LogOPAnim, Display, TEXT("OPANIM %s %s %s speed %.0f len %.2f"), Prefix, Kind, GDirs[i], L.Speed[i], L.Clip[i] ? L.Clip[i]->GetPlayLength() : 0.f);
	}
	L.Stride = N ? Sum / N : 100.f;
}

const FOPAnimLib& FOPAnimLib::Get()
{
	static FOPAnimLib Lib;
	if (Lib.bReady) return Lib;
	Lib.bReady = true;
	{
		FOPAnimSetData& S = Lib.Set[(int32)EOPAnimSet::Rifle];
		S.Idle = LoadSeq(TEXT("Rifle/MF_Rifle_Idle_ADS")); S.Fire = LoadSeq(TEXT("Rifle/MM_Rifle_Fire")); S.Reload = LoadSeq(TEXT("Rifle/MM_Rifle_Reload"));
		S.Equip = LoadSeq(TEXT("Rifle/MM_Rifle_Equip")); S.JumpStart = LoadSeq(TEXT("Rifle/Jump/MM_Rifle_Jump_Start"));
		S.Fall = LoadSeq(TEXT("Rifle/Jump/MM_Rifle_Jump_Fall_Loop")); S.Land = LoadSeq(TEXT("Rifle/Jump/MM_Rifle_Jump_RecoveryAdditive"));
		LoadLoco(S.Walk, TEXT("Rifle"), TEXT("Rifle"), TEXT("Walk")); LoadLoco(S.Jog, TEXT("Rifle"), TEXT("Rifle"), TEXT("Jog"));
	}
	{
		FOPAnimSetData& S = Lib.Set[(int32)EOPAnimSet::Pistol];
		S.Idle = LoadSeq(TEXT("Pistol/MF_Pistol_Idle_ADS")); S.Fire = LoadSeq(TEXT("Pistol/MM_Pistol_Fire")); S.Reload = LoadSeq(TEXT("Pistol/MM_Pistol_Reload"));
		S.Equip = LoadSeq(TEXT("Pistol/MM_Pistol_Equip")); S.JumpStart = LoadSeq(TEXT("Pistol/Jump/MM_Pistol_Jump_Start"));
		S.Fall = LoadSeq(TEXT("Pistol/Jump/MM_Pistol_Jump_Fall_Loop")); S.Land = LoadSeq(TEXT("Pistol/Jump/MM_Pistol_Jump_RecoveryAdditive"));
		LoadLoco(S.Walk, TEXT("Pistol"), TEXT("Pistol"), TEXT("Walk")); LoadLoco(S.Jog, TEXT("Pistol"), TEXT("Pistol"), TEXT("Jog"));
	}
	{
		FOPAnimSetData& S = Lib.Set[(int32)EOPAnimSet::Unarmed];
		S.Idle = LoadSeq(TEXT("Unarmed/MM_Idle")); S.JumpStart = LoadSeq(TEXT("Unarmed/Jump/MM_Jump")); S.Fall = LoadSeq(TEXT("Unarmed/Jump/MM_Fall_Loop"));
		LoadLoco(S.Walk, TEXT("Unarmed"), TEXT("Unarmed"), TEXT("Walk")); LoadLoco(S.Jog, TEXT("Unarmed"), TEXT("Unarmed"), TEXT("Jog"));
	}
	const TCHAR* D[6] = { TEXT("Death/MM_Death_Front_01"), TEXT("Death/MM_Death_Front_02"), TEXT("Death/MM_Death_Front_03"), TEXT("Death/MM_Death_Back_01"), TEXT("Death/MM_Death_Left_01"), TEXT("Death/MM_Death_Right_01") };
	for (int32 i = 0; i < 6; ++i) Lib.Death[i] = LoadSeq(D[i]);
	return Lib;
}

EOPAnimSet OPAnimSetFor(EOPWeaponId Id)
{
	switch (Id)
	{
	case EOPWeaponId::Pistol: case EOPWeaponId::HeavyPistol: return EOPAnimSet::Pistol;
	case EOPWeaponId::SMG: case EOPWeaponId::QuietRifle: case EOPWeaponId::HeavyRifle: case EOPWeaponId::Sniper: return EOPAnimSet::Rifle;
	default: return EOPAnimSet::Unarmed;
	}
}

// ---------------------------------------------------------------- instance

void UOPAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	if (AOPCharacter* C = Cast<AOPCharacter>(GetOwningActor()))
		C->FillAnimInput(GetProxyOnGameThread<FOPAnimProxy>().In, bFirstPerson, DeltaSeconds);
}

FOPLocoW OPComputeLoco(const FOPAnimSetData& S, float Speed, float AngleDeg)
{
	FOPLocoW R;
	float A = FMath::Fmod(AngleDeg + 360.f, 360.f);
	const float Sec = A / 45.f;
	R.D0 = FMath::Clamp(FMath::FloorToInt(Sec), 0, 7); R.D1 = (R.D0 + 1) & 7; R.F = Sec - R.D0;
	R.VWalk = FMath::Lerp(S.Walk.Speed[R.D0], S.Walk.Speed[R.D1], R.F);
	R.VJog = FMath::Lerp(S.Jog.Speed[R.D0], S.Jog.Speed[R.D1], R.F);
	R.WI = FMath::Clamp(1.f - (Speed - 8.f) / FMath::Max(1.f, 0.55f * R.VWalk), 0.f, 1.f);
	R.WJ = FMath::Clamp((Speed - R.VWalk) / FMath::Max(1.f, R.VJog - R.VWalk), 0.f, 1.f);
	return R;
}

void UOPAnimInstance::GetSmoothed(float& Speed, float& Angle, float& Drop, float& Pitch)
{
	const FOPAnimProxy& P = GetProxyOnGameThread<FOPAnimProxy>();
	Speed = P.SmSpeed; Angle = FMath::Fmod(P.SmAngle + 360.f, 360.f); Drop = P.SmDrop; Pitch = P.SmPitch;
}

void UOPAnimInstance::GetAirLand(float& AirT, float& LandT)
{
	const FOPAnimProxy& P = GetProxyOnGameThread<FOPAnimProxy>();
	AirT = P.AirT; LandT = P.LandT;
}

// ---------------------------------------------------------------- proxy

namespace
{
	void Samp(const UAnimSequence* S, double T, FPoseContext& Dst, bool bLoop)
	{
		Dst.ResetToRefPose();
		const double Len = S->GetPlayLength();
		T = bLoop ? FMath::Fmod(FMath::Max(0.0, T), Len) : FMath::Clamp(T, 0.0, Len);
		FAnimationPoseData D(Dst);
		S->GetAnimationPose(D, FAnimExtractContext(T, false, FDeltaTimeRecord(), bLoop));
		if (S->GetAdditiveAnimType() == AAT_None)
		{
			FTransform& Root = Dst.Pose[FCompactPoseBoneIndex(0)];
			Root.SetTranslation(FVector::ZeroVector); // root motion is never applied
		}
	}

	struct FEntry { const UAnimSequence* S; double T; float W; };

	void BlendList(const FEntry* E, int32 N, FPoseContext& Out, FPoseContext& Tmp)
	{
		float Sum = 0.f;
		Samp(E[0].S, E[0].T, Out, true); Sum = E[0].W;
		for (int32 i = 1; i < N; ++i)
		{
			Sum += E[i].W;
			Samp(E[i].S, E[i].T, Tmp, true);
			FAnimationRuntime::LerpPoses(Out.Pose, Tmp.Pose, Out.Curve, Tmp.Curve, E[i].W / FMath::Max(Sum, 1e-4f));
		}
	}

	FTransform CSOf(const FCompactPose& P, FCompactPoseBoneIndex I)
	{
		FTransform T = P[I];
		while (I.GetInt() > 0) { I = P.GetParentBoneIndex(I); T = T * P[I]; }
		return T;
	}

	/** Rotate bone (and all it carries) by Q given in component space, about the bone origin. */
	void RotateCS(FCompactPose& P, FCompactPoseBoneIndex I, const FQuat& Q)
	{
		if (I.GetInt() <= 0) return;
		const FQuat PQ = CSOf(P, P.GetParentBoneIndex(I)).GetRotation();
		FTransform& L = P[I];
		L.SetRotation((PQ.Inverse() * Q * PQ * L.GetRotation()).GetNormalized());
	}
}

void FOPAnimProxy::RebuildCache(const FBoneContainer& BC)
{
	CacheBC = &BC; CacheSerial = BC.GetSerialNumber();
	const FReferenceSkeleton& RS = BC.GetReferenceSkeleton();
	auto Find = [&](const TCHAR* N) -> int32
	{
		const int32 M = RS.FindBoneIndex(FName(N));
		return M == INDEX_NONE ? INDEX_NONE : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(M)).GetInt();
	};
	BPelvis = Find(TEXT("pelvis"));
	BSpine[0] = Find(TEXT("spine_02")); BSpine[1] = Find(TEXT("spine_03")); BSpine[2] = Find(TEXT("spine_04")); BSpine[3] = Find(TEXT("spine_05"));
	BThigh[0] = Find(TEXT("thigh_l")); BThigh[1] = Find(TEXT("thigh_r"));
	BCalf[0] = Find(TEXT("calf_l")); BCalf[1] = Find(TEXT("calf_r"));
	BFoot[0] = Find(TEXT("foot_l")); BFoot[1] = Find(TEXT("foot_r"));
	BUpL = Find(TEXT("upperarm_l")); BLoL = Find(TEXT("lowerarm_l")); BHandL = Find(TEXT("hand_l")); BHandR = Find(TEXT("hand_r")); BUpR = Find(TEXT("upperarm_r")); BLoR = Find(TEXT("lowerarm_r"));
	BClav[0] = Find(TEXT("clavicle_l")); BClav[1] = Find(TEXT("clavicle_r"));
	BNeck[0] = Find(TEXT("neck_01")); BNeck[1] = Find(TEXT("neck_02")); BNeck[2] = Find(TEXT("head"));
	static const TCHAR* Fingers[5] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb") };
	for (int32 s = 0; s < 2; ++s) for (int32 f = 0; f < 5; ++f) for (int32 j = 0; j < 3; ++j) BFing[s][f][j] = Find(*FString::Printf(TEXT("%s_0%d_%s"), Fingers[f], j + 1, s ? TEXT("r") : TEXT("l")));
	const int32 Spine1 = Find(TEXT("spine_01"));
	BSpine1 = Spine1;
	UpperW.Reset(); UpperW.SetNumZeroed(BC.GetCompactPoseNumBones());
	for (int32 i = 0; i < UpperW.Num(); ++i)
		if (Spine1 != INDEX_NONE && (i == Spine1 || BC.BoneIsChildOf(FCompactPoseBoneIndex(i), FCompactPoseBoneIndex(Spine1)))) UpperW[i] = 1.f;
}

void FOPAnimProxy::UpdateAnimationNode(const FAnimationUpdateContext& Ctx)
{
	const float Dt = FMath::Min(Ctx.GetDeltaTime(), 0.1f);
	const FOPAnimLib& L = FOPAnimLib::Get();
	const FOPAnimSetData& S = L.Set[(int32)In.Set];
	if (!bInit)
	{
		bInit = true; SmSpeed = In.Speed; SmAngle = In.MoveAngle; SmDrop = In.CrouchDrop; SmPitch = In.AimPitch;
		LastEquip = In.EquipCounter; LastFire = In.FireCounter; LastSet = In.Set;
	}
	// smoothing
	SmSpeed = OPHead::StepSpeed(SmSpeed, In.Speed, Dt);
	SmAngle = OPHead::StepAngle(SmAngle, In.MoveAngle, In.Speed, Dt);
	SmDrop = OPHead::StepDrop(SmDrop, In.CrouchDrop, Dt);
	SmPitch = OPHead::StepPitch(SmPitch, In.AimPitch, Dt);
	SmIK = FMath::FInterpConstantTo(SmIK, In.bLeftIK ? In.LeftIKW : 0.f, Dt, 8.f);

	// events
	if (In.FireCounter != LastFire) { LastFire = In.FireCounter; FireT = 0.f; }
	else FireT += Dt;
	if (In.EquipCounter != LastEquip || In.Set != LastSet) { LastEquip = In.EquipCounter; LastSet = In.Set; EquipT = 0.f; EquipLen = FMath::Max(0.15f, In.DrawTime); }
	else EquipT += Dt;
	if (In.bReloading) ReloadT += Dt; else ReloadT = 0.f;
	// the arm motion others see keeps its phase when the reload is cut off (weapon switch), so it fades out instead of popping
	if (In.bReloading) { if (!bWasReloading) ArmsT = 0.f; ArmsT += Dt; ArmsLen = FMath::Max(0.3f, In.ReloadTime); }
	bWasReloading = In.bReloading;
	ReloadW = FMath::FInterpConstantTo(ReloadW, In.bReloading ? 1.f : 0.f, Dt, 9.f);

	if (In.bFalling) { AirT += Dt; LandT = 99.f; }
	else { if (bWasFalling) LandT = 0.f; else LandT += Dt; AirT = 0.f; }
	bWasFalling = In.bFalling;
	if (In.bDead) DeathT += Dt; else DeathT = 0.f;
	IdleT += Dt;

	// locomotion phase: one normalised cycle shared by all directions, advanced by distance travelled
	if (!In.bFalling && !In.bDead && SmSpeed > 8.f)
	{
		const FOPLocoW W = OPComputeLoco(S, SmSpeed, SmAngle);
		const float Stride = FMath::Lerp(S.Walk.Stride, S.Jog.Stride, W.WJ);
		const float Cycles = FMath::Min(SmSpeed / FMath::Max(40.f, Stride), 2.0f);
		Phase = FMath::Frac(Phase + Dt * Cycles);
	}
}

void FOPAnimProxy::MovePelvis(FCompactPose& P, const FVector& Delta, bool bPlantFeet) const
{
	FTransform Foot[2];
	for (int32 s = 0; s < 2 && bPlantFeet; ++s)
	{
		if (BThigh[s] == INDEX_NONE || BCalf[s] == INDEX_NONE || BFoot[s] == INDEX_NONE) return;
		Foot[s] = CSOf(P, FCompactPoseBoneIndex(BFoot[s]));
	}
	const FCompactPoseBoneIndex Pel(BPelvis);
	const FTransform ParCS = CSOf(P, P.GetParentBoneIndex(Pel));
	P[Pel].AddToTranslation(ParCS.GetRotation().Inverse().RotateVector(Delta));
	for (int32 s = 0; s < 2 && bPlantFeet; ++s)
	{
		const FCompactPoseBoneIndex Th(BThigh[s]), Ca(BCalf[s]), Fo(BFoot[s]);
		FTransform TT = CSOf(P, Th), TC = CSOf(P, Ca), TF = CSOf(P, Fo);
		const FVector Pole = TC.GetLocation() + FVector(0, 60, 0);
		AnimationCore::SolveTwoBoneIK(TT, TC, TF, Pole, Foot[s].GetLocation(), false, 1.0, 1.0);
		const FTransform ParentOfThigh = CSOf(P, P.GetParentBoneIndex(Th));
		P[Th] = TT.GetRelativeTransform(ParentOfThigh);
		P[Ca] = TC.GetRelativeTransform(TT);
		TF.SetRotation(Foot[s].GetRotation());
		TF.SetLocation(Foot[s].GetLocation());
		P[Fo] = TF.GetRelativeTransform(TC);
		P[Th].NormalizeRotation(); P[Ca].NormalizeRotation(); P[Fo].NormalizeRotation();
	}
}

bool FOPAnimProxy::Evaluate(FPoseContext& Out)
{
	const FOPAnimLib& L = FOPAnimLib::Get();
	const FBoneContainer& BC = Out.Pose.GetBoneContainer();
	if (CacheBC != &BC || CacheSerial != BC.GetSerialNumber()) { RebuildCache(BC); LastPose.Reset(); }
	const FOPAnimSetData& S = L.Set[(int32)In.Set];
	Out.ResetToRefPose();
	if (!S.Idle) return true;

	FPoseContext Tmp(Out), Tmp2(Out);

	// ---- death: one clip, hold the last frame
	if (In.bDead)
	{
		const UAnimSequence* D = L.Death[FMath::Clamp(In.DeathVariant, 0, 5)];
		if (D)
		{
			// The Epic clips end in mid-fall (the template hands over to a ragdoll), so only the very start of the clip (6%, still upright) is used,
			// then the whole body tips over its feet onto the floor (direction by variant), is laid flat and held.
			const float Len = D->GetPlayLength();
			Samp(D, FMath::Min(DeathT, 0.06f * Len), Out, false);
			// the clip starts with an arm raised: take the arms (clavicle to hand) from the idle pose instead, so the body lies relaxed
			if (const UAnimSequence* Rest = L.Set[(int32)EOPAnimSet::Unarmed].Idle)
			{
				Samp(Rest, 0.0, Tmp, false);   // arms hanging, legs standing: lying down they rest along the body
				for (int32 B : { BClav[0], BClav[1], BUpL, BLoL, BHandL, BUpR, BLoR, BHandR })
					if (B != INDEX_NONE) Out.Pose[FCompactPoseBoneIndex(B)].BlendWith(Tmp.Pose[FCompactPoseBoneIndex(B)], 1.f);
				for (int32 B : { BSpine1, BSpine[0], BSpine[1], BSpine[2], BSpine[3], BNeck[0], BNeck[1], BNeck[2] })   // a straight back: the clip leans forward, so the lying head hung 20 cm over the floor
					if (B != INDEX_NONE) Out.Pose[FCompactPoseBoneIndex(B)].SetRotation(Tmp.Pose[FCompactPoseBoneIndex(B)].GetRotation());
				for (int32 B : { BThigh[0], BThigh[1], BCalf[0], BCalf[1] })
					if (B != INDEX_NONE) Out.Pose[FCompactPoseBoneIndex(B)].BlendWith(Tmp.Pose[FCompactPoseBoneIndex(B)], 0.8f);
			}
			const float T = FMath::Clamp(DeathT / 0.75f, 0.f, 1.f);
			const float W = T * T * (3.f - 2.f * T);
			if (W > 0.001f && BPelvis != INDEX_NONE)
			{
				FCompactPose& P = Out.Pose;
				const int32 V = FMath::Clamp(In.DeathVariant, 0, 5);
				// the front clips start with the arms raised and the weight forward: tipping forward leaves the body propped on its arms, so every front/back variant falls onto its back
				const FVector Fd = V <= 3 ? FVector(0, -1, 0) : (V == 4 ? FVector(-1, 0, 0) : FVector(1, 0, 0));
				const FVector Axis = FVector::CrossProduct(FVector(0, 0, 1), Fd).GetSafeNormal();
				const FQuat Q(Axis, HALF_PI * W);
				// on its back the seat is the lowest point and straight legs hung 11 cm over the floor: let them sink from the hips until the heels touch
				if (V <= 3)
					for (int32 B : { BThigh[0], BThigh[1] })
						if (B != INDEX_NONE)
						{
							const FQuat Par = CSOf(P, FCompactPoseBoneIndex(BPelvis)).GetRotation();
							const FQuat Sink(FVector(1, 0, 0), -FMath::DegreesToRadians(7.f) * W);
							FTransform& L0 = P[FCompactPoseBoneIndex(B)];
							L0.SetRotation((Par.Inverse() * Sink * Par * L0.GetRotation()).GetNormalized());
						}
				float MinZ = 1e9f;
				for (int32 B : { BPelvis, BSpine[0], BSpine[3], BNeck[2], BHandL, BHandR, BFoot[0], BFoot[1], BUpL, BClav[0], BClav[1] })
					if (B != INDEX_NONE) MinZ = FMath::Min(MinZ, Q.RotateVector(CSOf(P, FCompactPoseBoneIndex(B)).GetLocation()).Z);
				const FVector PelRot = Q.RotateVector(CSOf(P, FCompactPoseBoneIndex(BPelvis)).GetLocation());
				FTransform& R = Out.Pose[FCompactPoseBoneIndex(0)];
				R = FTransform(Q, FVector(-PelRot.X * W, -PelRot.Y * W, (12.f - MinZ) * W)) * R;
			}
			// from the pose the body had a moment ago (mid stride, mid jump, leaning) into the clip, without a jump between them
			const float Blend = FMath::SmoothStep(0.f, 0.22f, DeathT);
			if (Blend < 1.f && LastPose.Num() == Out.Pose.GetNumBones())
				for (int32 i = 0; i < LastPose.Num(); ++i)
				{
					const FCompactPoseBoneIndex I(i);
					FTransform T0 = LastPose[i];
					T0.BlendWith(Out.Pose[I], Blend);
					Out.Pose[I] = T0;
				}
			return true;
		}
	}

	// ---- base pose
	FEntry E[10]; int32 N = 0;
	const bool bAir = In.bFalling && !In.bFirstPerson && S.Fall && S.JumpStart;
	if (bAir)
	{
		const float SL = S.JumpStart->GetPlayLength();
		if (AirT < SL) Samp(S.JumpStart, AirT, Out, false);
		else Samp(S.Fall, (AirT - SL) * 1.f, Out, true);
	}
	else
	{
		const FOPAnimSetData& PS = L.Set[(int32)EOPAnimSet::Pistol];
		if (In.bFirstPerson && PS.Walk.Clip[0])
		{
			// first person holds one frame of the two-handed pistol walk clip: arms reach well forward, torso stays behind the camera
			Samp(PS.Walk.Clip[0], FPBaseT * PS.Walk.Clip[0]->GetPlayLength(), Out, false);
			goto BaseDone;
		}
		const float Spd = In.bFirstPerson ? 0.f : SmSpeed;
		const FOPLocoW W = OPComputeLoco(S, Spd, SmAngle);
		const float Wd[2] = { 1.f - W.F, W.F }; const int32 Di[2] = { W.D0, W.D1 };
		if (W.WI > 0.01f || !S.Walk.Clip[0]) E[N++] = { S.Idle, (double)IdleT, FMath::Max(W.WI, 0.01f) };
		const float Move = 1.f - W.WI;
		if (Move > 0.01f)
		{
			for (int32 k = 0; k < 2; ++k)
			{
				const float WW = Move * (1.f - W.WJ) * Wd[k], WJ = Move * W.WJ * Wd[k];
				const UAnimSequence* Wk = S.Walk.Clip[Di[k]]; const UAnimSequence* Jg = S.Jog.Clip[Di[k]];
				if (Wk && WW > 0.01f && N < 10) E[N++] = { Wk, Phase * Wk->GetPlayLength(), WW };
				if (Jg && WJ > 0.01f && N < 10) E[N++] = { Jg, Phase * Jg->GetPlayLength(), WJ };
			}
		}
		if (N == 0) E[N++] = { S.Idle, (double)IdleT, 1.f };
		BlendList(E, N, Out, Tmp);
	}
	BaseDone:

	// ---- upper body layers: reload over equip
	const bool bFP = In.bFirstPerson;
	auto Layer = [&](const UAnimSequence* Seq, double T, float Alpha)
	{
		if (!Seq || Alpha < 0.01f) return;
		Samp(Seq, T, Tmp, false);
		if (bFP) FAnimationRuntime::LerpPoses(Out.Pose, Tmp.Pose, Out.Curve, Tmp.Curve, Alpha);
		else FAnimationRuntime::LerpPosesPerBone(Out.Pose, Tmp.Pose, Out.Curve, Tmp.Curve, Alpha, UpperW);
	};
	if (In.Set != EOPAnimSet::Unarmed && !bFP)
	{
		if (ReloadW > 0.01f && S.Reload) Layer(S.Reload, ReloadT * (S.Reload->GetPlayLength() / FMath::Max(0.3f, In.ReloadTime)), ReloadW);
		else if (S.Equip && EquipT < EquipLen)
		{
			const float A = FMath::Clamp(FMath::Min(EquipT / 0.06f, (EquipLen - EquipT) / 0.08f), 0.f, 1.f);
			Layer(S.Equip, EquipT * (S.Equip->GetPlayLength() / EquipLen), A);
		}
		// recoil kick (additive)
		if (S.Fire && FireT < S.Fire->GetPlayLength() * 0.6f)
		{
			Samp(S.Fire, FireT * 1.6, Tmp2, false);
			FAnimationPoseData Base(Out), Add(Tmp2);
			FAnimationRuntime::AccumulateAdditivePose(Base, Add, bFP ? 1.f : 0.8f, S.Fire->GetAdditiveAnimType());
		}
	}
	if (!bFP && S.Land && LandT < S.Land->GetPlayLength())
	{
		Samp(S.Land, LandT, Tmp2, false);
		FAnimationPoseData Base(Out), Add(Tmp2);
		FAnimationRuntime::AccumulateAdditivePose(Base, Add, 0.8f * (1.f - LandT / S.Land->GetPlayLength()), S.Land->GetAdditiveAnimType());
	}

	// ---- aim pitch: 40% on the spine, 50% on the shoulders (arms follow the aim), head keeps looking along the aim
	if (!bFP && FMath::Abs(SmPitch) > 0.3f)
	{
		const float Pt = SmPitch * PitchSign;
		const FQuat QS(FVector(1, 0, 0), FMath::DegreesToRadians(Pt * 0.05f));
		for (int32 i = 0; i < 4; ++i) if (BSpine[i] != INDEX_NONE) RotateCS(Out.Pose, FCompactPoseBoneIndex(BSpine[i]), QS);
		const FQuat QC(FVector(1, 0, 0), FMath::DegreesToRadians(Pt * 0.5f));
		for (int32 i = 0; i < 2; ++i) if (BClav[i] != INDEX_NONE) RotateCS(Out.Pose, FCompactPoseBoneIndex(BClav[i]), QC);
		const FQuat QN(FVector(1, 0, 0), FMath::DegreesToRadians(Pt * 0.4f * 0.34f));
		for (int32 i = 0; i < 3; ++i) if (BNeck[i] != INDEX_NONE) RotateCS(Out.Pose, FCompactPoseBoneIndex(BNeck[i]), QN);
	}

	// ---- crouch: pelvis down, legs solved back onto the animated foot positions
	if (SmDrop > 0.5f && BPelvis != INDEX_NONE) MovePelvis(Out.Pose, FVector(0, -SmDrop * 0.06f, -SmDrop), true);

	// ---- head hold (what others see): the clips keep moving legs, arms and hips, but the head goes exactly where the hit box model puts it,
	// so what is aimed at is what the server tests. The spine leans towards that point, the rest is taken up by the pelvis.
	if (!bFP && !OPHead::Free() && BPelvis != INDEX_NONE && BNeck[2] != INDEX_NONE && BSpine1 != INDEX_NONE && BSpine[0] != INDEX_NONE && BSpine[1] != INDEX_NONE)
	{
		FCompactPose& P = Out.Pose;
		FOPHitPose Hp;
		Hp.AnimSet = (uint8)In.Set; Hp.Speed = SmSpeed; Hp.Angle = FMath::Fmod(SmAngle + 360.f, 360.f); Hp.Drop = SmDrop; Hp.Pitch = SmPitch;
		Hp.bAir = In.bFalling; Hp.AirT = AirT; Hp.LandT = LandT; Hp.HalfHeight = 90.f;
		const FVector C = OPHead::Centre(Hp);
		const FVector Target(-C.Y, C.X, C.Z + 90.f);   // capsule frame -> mesh space (+X left, +Y forward, from the feet)
		const FCompactPoseBoneIndex Head(BNeck[2]);
		const FTransform Head0 = CSOf(P, Head);
		const FVector Off = Head0.TransformPosition(OPHead::BoneLocal()) - Head0.GetLocation();
		const FVector Pivot = CSOf(P, FCompactPoseBoneIndex(BSpine1)).GetLocation();
		FQuat Q = FQuat::FindBetweenNormals((Head0.GetLocation() - Pivot).GetSafeNormal(), (Target - Off - Pivot).GetSafeNormal());
		const float MaxLean = FMath::DegreesToRadians(30.f);
		if (Q.GetAngle() > MaxLean) Q = FQuat(Q.GetRotationAxis(), MaxLean);
		const FQuat Third = FQuat::Slerp(FQuat::Identity, Q, 1.f / 3.f);
		for (int32 B : { BSpine1, BSpine[0], BSpine[1] }) RotateCS(P, FCompactPoseBoneIndex(B), Third);
		for (int32 B : { BUpL, BUpR }) if (B != INDEX_NONE) RotateCS(P, FCompactPoseBoneIndex(B), Q.Inverse());   // the gun keeps its direction
		if (BNeck[0] != INDEX_NONE) RotateCS(P, FCompactPoseBoneIndex(BNeck[0]), FQuat::Slerp(FQuat::Identity, Q.Inverse(), 0.5f));
		{
			// and so does the head: its orientation (and with it the offset to the box centre) is that of the clip
			const FQuat Parent = CSOf(P, P.GetParentBoneIndex(Head)).GetRotation();
			P[Head].SetRotation((Parent.Inverse() * Head0.GetRotation()).GetNormalized());
		}
		const FVector Rest = Target - CSOf(P, Head).TransformPosition(OPHead::BoneLocal());
		MovePelvis(P, Rest, !In.bFalling);
	}

	// ---- left hand onto the weapon's grip point
	if (SmIK > 0.01f && BUpL != INDEX_NONE && BLoL != INDEX_NONE && BHandL != INDEX_NONE && BHandR != INDEX_NONE)
	{
		FCompactPose& P = Out.Pose;
		const FCompactPoseBoneIndex Up(BUpL), Lo(BLoL), Ha(BHandL);
		const FTransform HR = CSOf(P, FCompactPoseBoneIndex(BHandR));
		FTransform TU = CSOf(P, Up), TL = CSOf(P, Lo), TH = CSOf(P, Ha);
		FVector Goal = FMath::Lerp(TH.GetLocation(), HR.TransformPosition(In.LeftGrip + In.LeftExtra), SmIK);
		FQuat HandRot = TH.GetRotation();
		if (In.bLeftRot)
		{
			const FTransform Grip(HR.GetRotation() * In.LeftRot, HR.TransformPosition(In.LeftGrip + In.LeftExtra));
			const FTransform Want = In.LeftSockInv * Grip;   // hand_l such that its socket lands on the grip frame
			Goal = FMath::Lerp(TH.GetLocation(), Want.GetLocation(), SmIK);
			HandRot = FQuat::Slerp(TH.GetRotation(), Want.GetRotation(), SmIK);
		}
		const FVector Pole = TL.GetLocation();
		AnimationCore::SolveTwoBoneIK(TU, TL, TH, Pole, Goal, false, 1.0, 1.0);
		TH.SetRotation(HandRot);
		P[Up] = TU.GetRelativeTransform(CSOf(P, P.GetParentBoneIndex(Up)));
		P[Lo] = TL.GetRelativeTransform(TU);
		P[Ha] = TH.GetRelativeTransform(TL);
		P[Up].NormalizeRotation(); P[Lo].NormalizeRotation(); P[Ha].NormalizeRotation();
	}

	// ---- reload seen by others: gun muzzle up and canted, the left hand goes down to the belt and comes back with a magazine.
	// Arm bones only: head, spine and legs (what the hit boxes follow) stay as they are.
	if (!bFP && ReloadW > 0.01f && In.Set != EOPAnimSet::Unarmed && BUpL != INDEX_NONE && BLoL != INDEX_NONE && BHandL != INDEX_NONE && BHandR != INDEX_NONE && BLoR != INDEX_NONE && BUpR != INDEX_NONE && BPelvis != INDEX_NONE)
	{
		FCompactPose& P = Out.Pose;
		const float U = FMath::Clamp(ArmsT / ArmsLen, 0.f, 1.f);
		const float W = OPReload::Window(U, 0.f, 0.12f, 0.86f, 1.f) * ReloadW;
		const float Jolt = OPReload::Click(U) * ReloadW;
		// a pistol is small: it goes up beside the head with the muzzle to the sky, or the reload cannot be seen at 15 m
		const bool bPistol = In.Set == EOPAnimSet::Pistol;
		if (bPistol)
		{
			const FCompactPoseBoneIndex UpR(BUpR), LoR(BLoR), HaR(BHandR);
			FTransform RU = CSOf(P, UpR), RL = CSOf(P, LoR), RH = CSOf(P, HaR);
			const FQuat HandRot = RH.GetRotation();
			const FVector Goal = RH.GetLocation() + FVector(-30.f, -12.f, 15.f + 4.f * Jolt) * W;
			AnimationCore::SolveTwoBoneIK(RU, RL, RH, RL.GetLocation() + FVector(-30.f * W, 0.f, -30.f * W), Goal, false, 1.0, 1.0);
			RH.SetRotation(FQuat(FVector(1, 0, 0), FMath::DegreesToRadians(68.f * W)) * HandRot);
			P[UpR] = RU.GetRelativeTransform(CSOf(P, P.GetParentBoneIndex(UpR)));
			P[LoR] = RL.GetRelativeTransform(RU);
			P[HaR] = RH.GetRelativeTransform(RL);
			P[UpR].NormalizeRotation(); P[LoR].NormalizeRotation(); P[HaR].NormalizeRotation();
		}
		else
		{
			RotateCS(P, FCompactPoseBoneIndex(BUpR), FQuat(FVector(0, 1, 0), FMath::DegreesToRadians(14.f * W)));
			RotateCS(P, FCompactPoseBoneIndex(BLoR), FQuat(FVector(1, 0, 0), FMath::DegreesToRadians(30.f * W + 9.f * Jolt)));
			RotateCS(P, FCompactPoseBoneIndex(BHandR), FQuat(FVector(1, 0, 0), FMath::DegreesToRadians(26.f * W)));
		}

		const FCompactPoseBoneIndex Up(BUpL), Lo(BLoL), Ha(BHandL);
		FTransform TU = CSOf(P, Up), TL = CSOf(P, Lo), TH = CSOf(P, Ha);
		const FVector AtGun = CSOf(P, FCompactPoseBoneIndex(BHandR)).GetLocation() + FVector(5.f, 6.f, -9.f);
		const FVector AtBelt = CSOf(P, FCompactPoseBoneIndex(BPelvis)).GetLocation() + (bPistol ? FVector(44.f, 8.f, -12.f) : FVector(30.f, 12.f, -2.f));   // mesh space: +X left, +Y forward
		const float Down = OPReload::Window(U, 0.16f, 0.38f, 0.48f, 0.68f);
		FVector Goal = FMath::Lerp(AtGun, AtBelt, Down);
		Goal.Z += 7.f * Jolt;
		Goal = FMath::Lerp(TH.GetLocation(), Goal, W);
		const FVector Pole = TL.GetLocation() + FVector(30.f * W, -5.f * W, 0.f);
		AnimationCore::SolveTwoBoneIK(TU, TL, TH, Pole, Goal, false, 1.0, 1.0);
		P[Up] = TU.GetRelativeTransform(CSOf(P, P.GetParentBoneIndex(Up)));
		P[Lo] = TL.GetRelativeTransform(TU);
		P[Ha] = TH.GetRelativeTransform(TL);
		P[Up].NormalizeRotation(); P[Lo].NormalizeRotation(); P[Ha].NormalizeRotation();
	}
	// ---- fingers of the hands others see: the clips were made for thicker guns and leave the fingers sticking out. Each joint is bent from its rest pose (all of them
	// turn about their own -Z), the right hand closes on the grip with the index finger on the trigger, the left one holds the fore-end from below.
	if (!bFP && In.Set != EOPAnimSet::Unarmed)
	{
		static const float Bend[2][5][3] = { { { 46, 44, 26 }, { 46, 38, 22 }, { 46, 38, 22 }, { 50, 38, 24 }, { 4, 14, 16 } }, { { 26, 34, 18 }, { 56, 52, 34 }, { 60, 52, 34 }, { 62, 52, 34 }, { 6, 22, 24 } } };
		FCompactPose& P = Out.Pose;
		for (int32 s = 0; s < 2; ++s)
		{
			const float W = s ? 1.f : FMath::Max(SmIK, In.Set == EOPAnimSet::Pistol ? 0.9f : 0.f);
			if (W > 0.01f) for (int32 f = 0; f < 5; ++f) for (int32 j = 0; j < 3; ++j)
				if (BFing[s][f][j] != INDEX_NONE)
				{
					const FCompactPoseBoneIndex B(BFing[s][f][j]);
					const FQuat Want = P.GetRefPose(B).GetRotation() * FQuat(FVector(0, 0, 1), -FMath::DegreesToRadians(Bend[s][f][j]));
					P[B].SetRotation(FQuat::Slerp(P[B].GetRotation(), Want, W).GetNormalized());
				}
		}
	}
	if (!bFP)
	{
		LastPose.SetNum(Out.Pose.GetNumBones(), EAllowShrinking::No);
		for (int32 i = 0; i < LastPose.Num(); ++i) LastPose[i] = Out.Pose[FCompactPoseBoneIndex(i)];
	}
	return true;
}
