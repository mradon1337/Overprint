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
	/** Dev test -OPIdleHuman: one attack bot stands for a human who does nothing (no orders, no shooting); the team treats him as a human. */
	static TWeakObjectPtr<const AController> Idle;
	static bool IsIdleHuman(const AController* C) { return C && Idle.Get() == C; }
	bool Rnd_Util(float P) { return Rnd.FRand() < P; }
	int32 Level = 1;
	int32 GetLevel() const { return Level; }
	/** Called by the weapon component on the server for every accepted shot (sound for the other team). */
	static void NotifyShot(AOPCharacter* Shooter, EOPWeaponId Id, const FVector& Pos);
	/** Seen / heard bookkeeping that the brain reads. */
	bool IsFighting() const { return bFightNow; }
	bool IsStuck() const { return !bArrived && (StuckCycles > 0 || StuckStage >= 2); }
	/** Goals dropped this round because the bot could not get to them; the brain picks another spot. */
	int32 GetGiveUps() const { return GiveUps; }
	int32 GetOrderTag() const { return Order.Tag; }
	/** Why this bot is standing where it is. */
	EOPStand StandReason(const AOPCharacter* Me) const;
	bool HasArrived() const { return bHaveOrder && bArrived; }
	FVector SharedPos = FVector::ZeroVector; double SharedTime = -100;
	FVector Heard = FVector::ZeroVector; double HeardTime = -100;
	double LastEnemySeen = -100;
	double StandoffSince = 0, FoughtAt = -100; // a fight with no shot: how long it has been going on
	double RoundStartAt = 0;
	const FVector& GetLastSeenPos() const { return LastSeenPos; }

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
	void EndStuckWatch(double Until);
	void GiveUpGoal(AOPCharacter* Me, double Now);
	bool WalkCells(AOPCharacter* Me, const TArray<FVector>& Cells, int32& Idx);
	bool ShouldWalk(AOPCharacter* Me, const FOPOrder& O, double Now) const;
	// the steps of Tick
	void Sense(AOPCharacter* Me, AOPGameState* GS, double Now);
	void UpdateOrder(AOPCharacter* Me, double Now);
	bool TickRetreat(AOPCharacter* Me, float Dt, double Now);
	bool TickThrow(AOPCharacter* Me, float Dt, double Now);
	void TickOrder(AOPCharacter* Me, AOPGameState* GS, const class AOPBomb* Bomb, float Dt, double Now);
	void TickBreach(AOPCharacter* Me, float Dt, double Now);
	void TickStuckShooting(AOPCharacter* Me, double Now);
	void UpdateUse(AOPCharacter* Me, bool bWant);
	bool MustFinishUse(AOPCharacter* Me, AOPGameState* GS, const class AOPBomb* Bomb) const;
	FRotator ChooseLook(AOPCharacter* Me, double Now) const;
	void StartThrow(AOPCharacter* Me, const FOPOrder& N, double Now);
	void AbortThrow();
	void ReserveThrow(bool bOn);

	// buying
	bool bBought = false; double BuyAt = 0; EOPRoundPhase LastPhase = EOPRoundPhase::Warmup;
	// orders
	FOPOrder Order; double NextThinkAt = 0; bool bHaveOrder = false;
	bool bArrived = false; bool bPreAimRoll = false;
	// path following
	TArray<FVector> Path; int32 PathIdx = 0; FVector PathDest = FVector::ZeroVector; uint32 Ticket = 0; double PathAt = 0, PathAskedAt = 0; bool bPathFail = false;
	FVector MoveDir = FVector::ForwardVector;
	// making way for a human in a narrow place; looking again before a shot
	bool TickGiveWay(AOPCharacter* Me, float Dt, double Now);
	bool CheckLine(AOPCharacter* Me, AOPCharacter* Tgt) const;
	FVector GiveDir = FVector::ZeroVector; double GiveUntil = 0, NextGiveAt = 0, NextLineAt = 0;
	// stuck
	FVector StuckRef = FVector::ZeroVector; double StuckSince = 0; double StuckCheckAt = 0; int32 StuckStage = 0; bool bStuckLogged = false; float StuckSecs = 0;
	double LastWantMove = 0; double AvoidUntil = 0; bool bRecover = false; int32 StuckCycles = 0, GiveUps = 0;
	double CentreUntil = 0;
	TArray<FVector> Detour, Retreat; int32 DetourIdx = 0, RetreatIdx = 0; double DetourUntil = 0;
	// perception / combat
	TArray<TWeakObjectPtr<AOPCharacter>> Allies, Enemies;
	TWeakObjectPtr<AOPCharacter> Target; bool bTargetVisible = false, bHeadVisible = false, bAimHead = false, bFightNow = false;
	FVector LastSeenPos = FVector::ZeroVector; double LastSeenTime = -100;
	double NextPerceiveAt = 0, ReactUntil = 0, OnTargetTime = 0, NextListenAt = 0;
	int32 LastHealth = 100; double AlertUntil = 0; FVector AlertPos = FVector::ZeroVector;
	FVector2D AimOffset = FVector2D::ZeroVector; double NextOffsetAt = 0;
	int32 BurstLeft = 0; double PauseUntil = 0; int32 LastAmmo = 0; bool bTriggerDown = false;
	double NextShotAt = 0; float StrafeDir = 0; double StrafeUntil = 0;
	// utility
	int32 ThrowState = 0; EOPItem ThrowItem = EOPItem::None; double ThrowAt = 0; FRotator ThrowRot = FRotator::ZeroRotator; double ThrowGiveUp = 0;
	FVector ThrowAimW = FVector::ZeroVector; int32 ThrowLane = -1, ThrowSite = 0; double NextThrowTry = 0; EOPTeam ThrowTeam = EOPTeam::None;
	double BreachStart = 0; bool bBreachShooting = false; int32 ChargesAtBreach = 0; double ChargeUntil = 0; FVector ChargePos = FVector::ZeroVector;
	double NextMaintAt = 0;
	// standing watch: six seconds on one spot and why
	/** A post whose angle cannot be seen gets the nearest point that can; a bot beside its post steps into it. */
	void FixLook(const AOPCharacter* Me, FOPOrder& O);
	int32 LookPost = -1, LookAsked = -1; FVector LookFixed = FVector::ZeroVector;
	void WatchStand(AOPCharacter* Me, double Now, float Dt);
	FVector StandRef = FVector::ZeroVector; double StandSince = 0, AirSince = 0; EOPStand StandWhy = EOPStand::MAX; bool bStandLogged = false, bAirLogged = false;
	TSharedPtr<struct FOPDmGoal> DmGoal;   // deathmatch: where to, instead of the orders of a team
	FRandomStream Rnd;
};
