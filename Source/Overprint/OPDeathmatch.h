#pragma once
#include "CoreMinimal.h"
#include "OPGameMode.h"
#include "OPBotBrain.h"
#include "OPDeathmatch.generated.h"
class AOPBotController;

/** All rules of the deathmatch in one place. */
namespace OPDm
{
	constexpr int32 MaxPlayers = 10;          // bots fill up to this
	constexpr int32 KillLimit = 40;
	constexpr double MatchTime = 600.0;
	constexpr double EndTime = 10.0;          // scoreboard before the next match
	constexpr double RespawnTime = 1.5;
	constexpr double ProtectTime = 2.0;       // ends with the first shot
	constexpr double ChangeTime = 6.0;        // after a respawn: a chosen weapon comes at once, later with the next respawn
	constexpr double WallTime = 90.0;         // a damaged wall comes back after this long
	constexpr float WallClear = 90.f;         // cm around the wall that must be free of players
	constexpr double CorpseTime = 6.0;
	constexpr double ReadyTimeout = 90.0;     // a joining player is not put on the map before his loading screen is gone
	constexpr float SpawnFar = 3200.f;        // cm to the nearest enemy; more than this is not better
	constexpr float SpawnNear = 1400.f;       // closer than this only when nothing else is left
	inline const TCHAR* const ModeUrl = TEXT("/Script/Overprint.OPDeathmatchMode");
	inline const FLinearColor OwnGlow(1.0f, 0.46f, 0.07f);       // own arms: there are no allies, so no cyan
	inline const FLinearColor ProtectGlow(0.85f, 0.90f, 1.0f);   // cannot be hurt yet: pale instead of magenta
}

/** What a bot of the deathmatch wants right now. */
struct FOPDmGoal { int32 Cell = -1; double Until = 0; bool bHunt = false; int32 Serial = 0; double HuntedAt = -100; TArray<int32> Past; };

/** Everybody against everybody. The team of a player is only his outfit here; who is an enemy says OPIsEnemy (OPGameState.h). */
UCLASS()
class OVERPRINT_API AOPDeathmatchMode : public AOPGameMode
{
	GENERATED_BODY()
public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool TryBuy(AController* Buyer, EOPItem Item) override;
	virtual void OnKilled(AOPCharacter* Victim, AController* Killer, EOPWeaponId WeaponId, bool bHead) override;
	/** The next order of a bot: after what it saw or heard last, else to another part of the map. */
	static FOPOrder BotOrder(AOPBotController* Bot, AOPCharacter* Me, FOPDmGoal& Goal, FRandomStream& Rnd, double Now);

protected:
	virtual void FillBots(bool bTrimOnly) override;
	void StartDm(double Now);
	void EndDm(double Now);
	void Respawn(AController* C, double Now);
	bool PickSpawn(const AController* For, FVector& OutFloor, float& OutYaw);
	void TickWalls(double Now);
	void GiveLoadout(AOPCharacter* Ch, const AOPPlayerState* P);
	void ChooseBotWeapons(AOPPlayerState* P) const;
	EOPTeam SmallerOutfit() const;

	TArray<int32> SpawnCells; uint32 SpawnCellsVer = ~0u;   // open cells of the whole map
	struct FRecent { FVector Pos; double T; };
	TArray<FRecent> Recent;                                 // latest respawns: not twice in the same place
	TMap<TWeakObjectPtr<class AOPBreakable>, double> BrokenAt;
	TMap<TWeakObjectPtr<AController>, double> JoinedAt;
	double NextSecond = 0, NextLearnReset = 0, StartedAt = 0;

	// ---- measurement (-OPDmStats=<matches>, log lines OPDM ...)
	struct FStat
	{
		int32 Spawns = 0, Seen = 0, SeenInView = 0, Close = 0, Fallback = 0, Deaths = 0, Kills = 0, Early[4] = {};
		double DistSum = 0, DistMin = 1e9, PickMs = 0, PickMax = 0, LifeSum = 0;
		TMap<FName, int32> KillArea, SpawnArea; TMap<FString, int32> KilledBy, Died; TArray<float> Dists;
		double StillSum = 0, AliveSum = 0;
	} Stat;
	int32 StatMatches = 0, MatchesDone = 0;
	void Report(double MatchLen);
};
