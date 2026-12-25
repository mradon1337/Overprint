#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "OPTypes.h"
#include "OPGameState.generated.h"

struct FOPKill { FString Killer, Victim, Weapon; EOPTeam KillerTeam = EOPTeam::None, VictimTeam = EOPTeam::None; bool bHead = false; double Time = 0; };

UCLASS()
class OVERPRINT_API AOPGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	AOPGameState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) EOPRoundPhase Phase = EOPRoundPhase::Warmup;
	UPROPERTY(Replicated) double PhaseEnd = 0;           // server world time
	UPROPERTY(Replicated) int32 ScoreAttack = 0;         // score of the team that attacks now
	UPROPERTY(Replicated) int32 ScoreDefend = 0;
	UPROPERTY(Replicated) int32 Round = 0;
	UPROPERTY(Replicated) bool bDeathmatch = false;      // everybody against everybody (OPDeathmatch.h)
	UPROPERTY(Replicated) EOPTeam LastWinner = EOPTeam::None;
	UPROPERTY(Replicated) float UseProgress = 0;         // 0..1 plant or defuse
	UPROPERTY(Replicated) TObjectPtr<APlayerState> UsePlayer; // who plants / defuses
	float GetTimeLeft() const;
	static constexpr double LiveTime = 100.0;
	static constexpr double BuyInLive = 15.0;
	/** The buy phase and the first seconds of the round (server rule, also closes the shop on the client). */
	bool IsBuyTime() const { return Phase == EOPRoundPhase::Buy || (Phase == EOPRoundPhase::Live && GetTimeLeft() >= LiveTime - BuyInLive); }
	bool CanMove() const { return Phase != EOPRoundPhase::Buy; }
	bool CanShoot() const { return Phase != EOPRoundPhase::Buy && Phase != EOPRoundPhase::MatchEnd; }
	/** Deathmatch: a weapon chosen now comes at once (else with the next respawn). */
	bool DmCanChangeNow(const class AOPPlayerState* P) const;
	/** Local list for the HUD, newest last, max 6. */
	TArray<FOPKill> Kills;
	UFUNCTION(NetMulticast, Reliable) void MulticastKill(const FString& Killer, const FString& Victim, const FString& Weapon, EOPTeam KillerTeam, EOPTeam VictimTeam, bool bHead);
};

UCLASS()
class OVERPRINT_API AOPPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	AOPPlayerState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) EOPTeam Team = EOPTeam::None;
	UPROPERTY(Replicated) int32 Money = 800;
	UPROPERTY(Replicated) int32 Kills = 0;
	UPROPERTY(Replicated) int32 Deaths = 0;
	UPROPERTY(Replicated) bool bAlive = false;
	// ---- deathmatch, for the owner
	UPROPERTY(Replicated) EOPWeaponId DmPrimary = EOPWeaponId::HeavyRifle;   // chosen weapons, kept between lives
	UPROPERTY(Replicated) EOPWeaponId DmPistol = EOPWeaponId::Pistol;
	UPROPERTY(Replicated) double RespawnAt = 0;   // server world time
	UPROPERTY(Replicated) double SpawnedAt = 0;
};

/** The only places that decide who is on whose side. Same side: the same team; in the deathmatch only a player himself.
 *  Enemy: both take part and are not on the same side. */
OVERPRINT_API bool OPIsDeathmatch(const UWorld* World);
OVERPRINT_API bool OPSameSide(const APlayerState* A, const APlayerState* B);
OVERPRINT_API bool OPIsEnemy(const APlayerState* A, const APlayerState* B);
/** Deathmatch: everybody who plays, the best first (kills, then fewer deaths). */
OVERPRINT_API void OPDmRanking(const AOPGameState* GS, TArray<AOPPlayerState*>& Out);
