#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "OPTypes.h"
#include "OPAnim.generated.h"

class UAnimSequence;

/** Which Epic mannequin clip set a weapon uses. */
enum class EOPAnimSet : uint8 { Unarmed, Rifle, Pistol, Num };

/** Eight direction cycle: Fwd, FwdRight, Right, BwdRight, Bwd, BwdLeft, Left, FwdLeft. */
struct FOPLocoClips
{
	UAnimSequence* Clip[8] = {};
	float Speed[8] = {};   // cm/s of the clip root motion (measured when loaded)
	float Stride = 100.f;  // average cm per cycle
};

struct FOPAnimSetData
{
	UAnimSequence *Idle = nullptr, *Fire = nullptr, *Reload = nullptr, *Equip = nullptr, *JumpStart = nullptr, *Fall = nullptr, *Land = nullptr;
	FOPLocoClips Walk, Jog;
};

/** All animation assets, loaded once and kept alive. */
struct FOPAnimLib
{
	FOPAnimSetData Set[3];
	UAnimSequence* Death[6] = {};   // Front1, Front2, Front3, Back, Left, Right
	bool bReady = false;
	static const FOPAnimLib& Get();
};

OVERPRINT_API EOPAnimSet OPAnimSetFor(EOPWeaponId Id);

/** Blend weights of the locomotion state (idle / walk / jog and the two neighbouring directions): used by the animation and by the head model. */
struct FOPLocoW { float WI = 1.f, WJ = 0.f; int32 D0 = 0, D1 = 1; float F = 0.f, VWalk = 150.f, VJog = 400.f; };
OVERPRINT_API FOPLocoW OPComputeLoco(const FOPAnimSetData& S, float Speed, float AngleDeg);

/** State copied from the character every frame (game thread) and used by the animation proxy. */
struct FOPAnimInput
{
	float Speed = 0.f;          // horizontal cm/s of the rendered movement
	float MoveAngle = 0.f;      // deg, 0 = facing direction, positive = to the right
	float AimPitch = 0.f;       // deg, positive = looking up
	float CrouchDrop = 0.f;     // cm the pelvis has to be lower than standing
	float DrawTime = 0.4f, ReloadTime = 2.2f;
	bool bFalling = false, bDead = false, bReloading = false, bFirstPerson = false;
	EOPAnimSet Set = EOPAnimSet::Unarmed;
	int32 DeathVariant = 0;
	uint32 EquipCounter = 0, FireCounter = 0;
	float PoseTimeScale = 1.f;
	bool bLeftIK = false;       // pull the left hand onto the weapon grip point
	FVector LeftGrip = FVector::ZeroVector;   // in hand_r space
	FVector LeftExtra = FVector::ZeroVector;  // extra offset (reload), hand_r space
	float LeftIKW = 1.f;
	bool bLeftRot = false;                    // also rotate the hand so that its HandGrip_L socket frame sits on the grip frame
	FQuat LeftRot = FQuat::Identity;          // grip frame orientation in hand_r space
	FTransform LeftSockInv = FTransform::Identity; // inverse of the HandGrip_L socket (hand_l space)
};

struct FOPAnimProxy : public FAnimInstanceProxy
{
	FOPAnimProxy() {}
	FOPAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	FOPAnimInput In;

	float PitchSign = -1.f; float DeathTipSign = 1.f; float FPBaseT = 0.0f; float Phase = 0.f, SmSpeed = 0.f, SmAngle = 0.f, SmDrop = 0.f, SmPitch = 0.f;
	float FireT = 99.f, EquipT = 99.f, EquipLen = 0.4f, ReloadT = 0.f, ReloadW = 0.f, ArmsT = 0.f, ArmsLen = 2.2f, AirT = 0.f, LandT = 99.f, DeathT = 0.f, IdleT = 0.f;
	uint32 LastEquip = 0, LastFire = 0;
	bool bWasFalling = false, bInit = false, bWasReloading = false;
	EOPAnimSet LastSet = EOPAnimSet::Unarmed;

	// bone cache (rebuilt when the bone container changes)
	uint16 CacheSerial = 0xFFFF; const FBoneContainer* CacheBC = nullptr;
	TArray<float> UpperW;
	int32 BFing[2][5][3];   // left / right, index middle ring pinky thumb, three joints
	int32 BPelvis = INDEX_NONE, BSpine[4] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE }, BThigh[2] = { INDEX_NONE, INDEX_NONE }, BCalf[2] = { INDEX_NONE, INDEX_NONE }, BFoot[2] = { INDEX_NONE, INDEX_NONE }, BRoot = 0, BUpL = INDEX_NONE, BLoL = INDEX_NONE, BHandL = INDEX_NONE, BHandR = INDEX_NONE, BUpR = INDEX_NONE, BLoR = INDEX_NONE, BClav[2] = { INDEX_NONE, INDEX_NONE }, BNeck[3] = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
	float SmIK = 0.f;
	TArray<FTransform> LastPose;   // third person: local bone transforms of the last pose drawn while alive (death blends from it)
	int32 BSpine1 = INDEX_NONE;
	/** Moves the pelvis by Delta (mesh space); with bPlantFeet the legs are solved back onto the animated foot positions. */
	void MovePelvis(FCompactPose& P, const FVector& Delta, bool bPlantFeet) const;

	virtual void UpdateAnimationNode(const FAnimationUpdateContext& InContext) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void RebuildCache(const FBoneContainer& BC);
};

/** Native animation instance without an animation blueprint: samples and blends the Epic mannequin clips itself. */
UCLASS(Transient, NotBlueprintable)
class OVERPRINT_API UOPAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	bool bFirstPerson = false;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FOPAnimProxy(this); }
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	/** The smoothed state the pose is built from (what is drawn). */
	void GetSmoothed(float& Speed, float& Angle, float& Drop, float& Pitch);
	/** Times of the jump and landing clips as drawn. */
	void GetAirLand(float& AirT, float& LandT);
};
