#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OPTypes.h"
#include "OPGameMode.generated.h"
class AOPCharacter; class AOPBomb; class AOPMap; class AOPBotController; class AOPPlayerState; class AOPGameState;

/** Server rules: teams, rounds, bomb, economy, bots filling up to 5v5 (URL option Bots=0 turns them off). */
UCLASS()
class OVERPRINT_API AOPGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AOPGameMode();
	/** Checks phase / buy zone / money, then gives the item. Used by the player controller RPC and by bots. */
	virtual bool TryBuy(AController* Buyer, EOPItem Item);
	virtual void OnKilled(AOPCharacter* Victim, AController* Killer, EOPWeaponId WeaponId, bool bHead);
	AOPBomb* GetBomb() const { return Bomb; }
	/** A human is leaving: called while he still has his pawn (at Logout it is already destroyed). */
	void OnPawnLeaving(AOPCharacter* Ch);

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* NewPlayer) override {}
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}

protected:
	struct FSavedLoadout { EOPWeaponId Primary = EOPWeaponId::None, Pistol = EOPWeaponId::Pistol; int32 Smokes = 0, Flashes = 0, Charges = 0; };

	void EnsureMap();
	AOPGameState* GS() const;
	static AOPPlayerState* PS(const AController* C);
	void GetMembers(TArray<AController*>& Out) const;
	int32 CountTeam(EOPTeam Team, bool bHumansOnly) const;
	virtual void FillBots(bool bTrimOnly);
	void RemoveBot(AOPBotController* B);
	AOPBotController* AddBot(EOPTeam Team);
	/** Default "<computer>-<long id>" nicknames keep only the first part. */
	static void TrimNick(AOPPlayerState* P);
	/** A living pawn for the controller, standing on Floor. */
	AOPCharacter* SpawnPawnAt(AController* C, const FVector& Floor, const FRotator& Rot);
	void SpawnPawnFor(AController* C, EOPTeam Team, int32 Index);
	void StartRound();
	void EndRound(EOPTeam Winner);
	void StartMatchFresh();
	void SwapSides();
	void AssignBomb();
	void DropBomb(AOPCharacter* Carrier);
	void Explode();
	void TickUse(double Now);
	void TickPickup();
	/** The bomb of a human who does nothing goes to the floor, so that a team mate can take it. */
	void TickIdleCarrier(double Now);
	void CancelUse();
	void CheckRoundEnd(double Now);
	void AddMoney(AController* C, int32 Amount);
	bool CanUseConditions(AOPCharacter* Ch, int32 Mode) const;

	UPROPERTY() TObjectPtr<AOPBomb> Bomb;
	UPROPERTY() TArray<TObjectPtr<AOPBotController>> BotList;
	TMap<TWeakObjectPtr<AController>, FSavedLoadout> Saved;
	FString LoggedBotLevels;
	bool bUseBots = true;
	bool bEditMap = false;        // map editor: no teams, no rounds
	bool bRange = false;          // recoil practice (AOPRange), no rounds
	bool bWarmupArmed = false;
	bool bResetLoadouts = true;   // next round starts with pistols only
	int32 LossStreak[3] = {0, 0, 0}; // index = EOPTeam
	int32 BotNameCounter = 0;
	// use state: 0 none, 1 plant, 2 defuse
	int32 UseMode = 0;
	TWeakObjectPtr<AOPCharacter> UseChar;
	double UseStart = 0;
	int32 UseSite = -1;
	// idle carrier: where he stood and looked, since when; who had it taken away and has not moved since
	TWeakObjectPtr<AOPCharacter> IdleWho, IdleDropper; FVector IdlePos = FVector::ZeroVector; FRotator IdleRot = FRotator::ZeroRotator; double IdleSince = 0; bool bIdleMoved = false;
	static constexpr float PlantTime = 3.2f;
	static constexpr float DefuseTime = 6.f;
	UPROPERTY() TObjectPtr<AOPMap> Map;
};
