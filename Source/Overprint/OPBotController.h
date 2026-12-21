#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "OPTypes.h"
#include "OPBotController.generated.h"
class AOPCharacter; class AOPGameState; class AOPPlayerState; class AOPMap;

/** Server-only bot brain: plain state machine in Tick, no behaviour tree, no navmesh. */
UCLASS()
class OVERPRINT_API AOPBotController : public AAIController
{
	GENERATED_BODY()
public:
	AOPBotController();
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;

	/** Loosely shared spotted enemy position (set by teammates). */
	FVector SharedPos = FVector::ZeroVector;
	double SharedTime = -100;

protected:
	// helpers
	void ResetRound();
	void DoBuy(AOPCharacter* Me, AOPPlayerState* PS, AOPGameState* GS, double Now);
	void Perceive(AOPCharacter* Me, AOPGameState* GS, double Now);
	void PickGoal(AOPCharacter* Me, AOPGameState* GS, AOPPlayerState* PS, double Now);
	bool MoveTo(AOPCharacter* Me, const FVector& Dest, float Dt, double Now, float ArriveR = 90.f);
	void Fight(AOPCharacter* Me, float Dt, double Now);
	void Maintain(AOPCharacter* Me, double Now);
	void UpdateLook(AOPCharacter* Me, float Dt, const FRotator& Desired, float Speed);
	FVector RandomNear(const FVector& C, float RMin, float RMax);
	int32 TeamIndex(AOPPlayerState* PS, int32& TeamNum) const;

	// buy
	bool bBought = false; double BuyAt = 0; EOPRoundPhase LastPhase = EOPRoundPhase::Warmup;
	// goal
	int32 GoalRound = -999; EOPRoundPhase GoalPhase = EOPRoundPhase::Warmup;
	FVector GoalPos = FVector::ZeroVector; FVector HoldLookPos = FVector::ZeroVector;
	double RepickAt = 0; bool bHolding = false; int32 MySite = 0;
	bool bUsingSet = false; int32 GoalKind = 0; /*0 move/hold, 1 plant, 2 defuse*/ FVector HoldCenter = FVector::ZeroVector; double NextGoalAt = 0;
	FVector MoveDir = FVector::ForwardVector; double StuckLastCall = 0; bool bArrived = false;
	// path
	TArray<FVector> Path; int32 PathIdx = 0; FVector PathDest = FVector::ZeroVector; double RepathAt = 0;
	FVector StuckRef = FVector::ZeroVector; float StuckTimer = 0; int32 StuckStage = 0;
	// perception / combat
	TArray<TWeakObjectPtr<AOPCharacter>> Allies, Enemies;
	TWeakObjectPtr<AOPCharacter> Target; bool bTargetVisible = false; bool bHeadVisible = false; bool bAimHead = false;
	FVector LastSeenPos = FVector::ZeroVector; double LastSeenTime = -100;
	double NextPerceiveAt = 0, ReactUntil = 0, OnTargetTime = 0;
	int32 LastHealth = 100; double AlertUntil = 0; FVector AlertPos = FVector::ZeroVector;
	FVector2D AimOffset = FVector2D::ZeroVector; double NextOffsetAt = 0;
	int32 BurstLeft = 0; double PauseUntil = 0; int32 LastAmmo = 0; bool bTriggerDown = false; bool bShootingNow = false;
	double NextShotAt = 0; float StrafeDir = 0; double StrafeUntil = 0;
	// utility
	int32 ThrowState = 0; EOPItem ThrowItem = EOPItem::None; double ThrowAt = 0; FVector ThrowDir = FVector::ForwardVector;
	bool bThrewSmoke = false, bThrewFlash = false, bWillThrow = false; double NextMaintAt = 0;
	FRandomStream Rnd;
};
