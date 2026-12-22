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
};
