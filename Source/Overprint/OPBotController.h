#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "OPTypes.h"
#include "OPBotBrain.h"
#include "OPBotController.generated.h"
class AOPCharacter; class AOPGameState; class AOPPlayerState; class AOPMap;

/** Server-only bot: plain state machine in Tick. The team brain (OPBotBrain) gives orders, FOPNav (OPPath) gives paths and map analysis. */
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
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** URL option Bots / BotLevel and the stats mode; set by the game mode. */
	static int32 DefaultLevel;
	static bool bStatsMode;
	/** Reads the URL options (BotLevel) and the command line (-OPBotStats=, -OPBotLevel=). Called once by the game mode. */
	static void InitFlags(const FString& Options);
	static void DumpState(double Now);
	bool Rnd_Util(float P) { return Rnd.FRand() < P; }
	int32 Level = 1;
	int32 GetLevel() const { return Level; }
	/** Called by the weapon component on the server for every accepted shot (sound for the other team). */
	static void NotifyShot(AOPCharacter* Shooter, EOPWeaponId Id, const FVector& Pos);
	/** Seen / heard bookkeeping that the brain reads. */
	bool IsFighting() const { return bFightNow; }
	FVector SharedPos = FVector::ZeroVector; double SharedTime = -100;
	FVector Heard = FVector::ZeroVector; double HeardTime = -100;
	bool bOrderDone = false; double LastEnemySeen = -100; FVector LastEnemyPos = FVector::ZeroVector;
	bool bThrowPending = false;
	double RoundStartAt = 0;

protected:
	void ResetRound();
	void DoBuy(AOPCharacter* Me, AOPPlayerState* PS, AOPGameState* GS, double Now);
	void Perceive(AOPCharacter* Me, AOPGameState* GS, double Now);
	void Listen(AOPCharacter* Me, double Now);
	bool Follow(AOPCharacter* Me, const FOPOrder& O, float Dt, double Now);
	void Fight(AOPCharacter* Me, float Dt, double Now);
	void Maintain(AOPCharacter* Me, double Now);
	void TurnTo(AOPCharacter* Me, float Dt, const FRotator& Desired, float DegPerSec);
	bool SolveThrow(AOPCharacter* Me, const FVector& Aim, FRotator& OutRot) const;
	void OnStuck(AOPCharacter* Me, const FOPOrder& O, double Now, float Secs);

	// buying
	bool bBought = false; double BuyAt = 0; EOPRoundPhase LastPhase = EOPRoundPhase::Warmup;
	// orders
	FOPOrder Order; double NextThinkAt = 0; bool bHaveOrder = false; double OrderSince = 0;
	bool bArrived = false; double ArrivedAt = 0; bool bGateWait = false; double GateSince = 0;
	// path following
	TArray<FVector> Path; int32 PathIdx = 0; FVector PathDest = FVector::ZeroVector; uint32 Ticket = 0; double PathAt = 0, PathAskedAt = 0; bool bPathFail = false;
	FVector MoveDir = FVector::ForwardVector;
	// stuck
	FVector StuckRef = FVector::ZeroVector; double StuckSince = 0; double StuckCheckAt = 0; int32 StuckStage = 0; bool bStuckLogged = false; float StuckSecs = 0;
	double LastWantMove = 0; double AvoidUntil = 0;
	// perception / combat
	TArray<TWeakObjectPtr<AOPCharacter>> Allies, Enemies;
	TWeakObjectPtr<AOPCharacter> Target; bool bTargetVisible = false, bHeadVisible = false, bAimHead = false, bFightNow = false;
	FVector LastSeenPos = FVector::ZeroVector; double LastSeenTime = -100;
	double NextPerceiveAt = 0, ReactUntil = 0, OnTargetTime = 0, NextListenAt = 0;
	int32 LastHealth = 100; double AlertUntil = 0; FVector AlertPos = FVector::ZeroVector;
	FVector2D AimOffset = FVector2D::ZeroVector; double NextOffsetAt = 0;
	int32 BurstLeft = 0; double PauseUntil = 0; int32 LastAmmo = 0; bool bTriggerDown = false;
	double NextShotAt = 0; float StrafeDir = 0; double StrafeUntil = 0; double SeenFirstAt = 0;
	FVector PreAimPoint = FVector::ZeroVector; double PreAimAt = 0; bool bHavePreAim = false;
	// utility
	int32 ThrowState = 0; EOPItem ThrowItem = EOPItem::None; double ThrowAt = 0; FRotator ThrowRot = FRotator::ZeroRotator; double ThrowGiveUp = 0;
	FVector ThrowAimW = FVector::ZeroVector; int32 ThrowLane = -1, ThrowSite = 0; double NextThrowTry = 0; bool UseSet = false;
	double BreachStart = 0; bool bBreachShooting = false;
	double NextMaintAt = 0;
	FRandomStream Rnd;
};
