#pragma once
#include "CoreMinimal.h"
#include "OPTypes.h"
#include "OPPath.h"
class AOPBotController; class AOPCharacter; class AOPGameState; class AOPMap; class UWorld;

/** Skill levels 0 easy, 1 normal, 2 hard. */
struct FOPLevel
{
	float ReactMin, ReactMax;   // s from first sight to first shot
	float TurnSpeed;            // deg/s, aim and look (top speed)
	float AimEase;              // 1/s: near the target the turn speed is this times the angle left
	float BaseErr, ErrPerDist, ErrPerSpeed, ErrDecay, MinErr; // aim error (deg) and how fast it shrinks while on target
	float RecoilComp;           // 0..1 share of the recoil pattern that is pulled back
	float HeadChance;           // how often the head is tried
	float BurstScale;           // multiplies burst length
	float PreAim;               // chance (per order) to pre-aim a visible angle while still on the way
	float CallDelay;            // s until a team call arrives
	float HearChance;           // 0..1
	float UtilChance;
	float PerceiveEvery;
	float StrafeChance;
	float FireSlop;             // >1: opens fire before the aim is on the target, so it misses like a beginner
};
const FOPLevel& OPLevel(int32 L);

/** Copies of AOPGameMode::PlantTime / DefuseTime (protected there). */
constexpr float OPBotPlantTime = 3.2f, OPBotDefuseTime = 6.f;

enum class EOPOrderKind : uint8 { None, Move, Hold, Plant, Defuse, Pick, Breach };
struct FOPOrder
{
	EOPOrderKind Kind = EOPOrderKind::None;
	FVector Pos = FVector::ZeroVector;   // where to stand (floor)
	FVector Look = FVector::ZeroVector;  // point to face / pre-aim (floor), zero = along the path
	float Radius = 90.f;
	bool bRun = true, bCrowd = false, bClear = false; // clear: walk round corners where contact is likely
	bool bQuiet = false;                 // may walk quietly: known enemy close, last metres to a held angle
	float QuietDist = 400.f;             // cm before a Hold destination from which the bot walks
	uint8 ThrowItem = 0;                 // 0 none, 1 smoke, 2 flash
	FVector ThrowAim = FVector::ZeroVector;
	int32 ThrowLane = -1, ThrowSite = 0;
	int32 Tag = 0;
	bool bSave = false;                  // saving: keeps running, shoots back only close up or when hit
};

enum class EOPBuy : uint8 { Pistol, Eco, Half, Full };

/** Team level brain: plan, roles, shared information, economy. One per team, filled by the first bot of the frame. */
/** dev: is a behaviour switched off with -OPBotOff=<bits> (16384 bomb of an idle human, 32768 the clock of the attack, 65536 no idle standing). */
bool OPBotOff(int32 Bit);

/** Why a bot stands still: up to Save it has a reason, the rest means that it has nothing to do (log OPSTAND). */
enum class EOPStand : uint8 { Angle, Fight, Use, Throw, Save, Wait, Blind, NoWay, NoOrder, Done, MAX };
const TCHAR* OPStandName(EOPStand W);
void OPCountStand(EOPStand Why, bool bNew, double Secs);

class FOPTeamBrain
{
public:
	static FOPTeamBrain& Get(EOPTeam T);
	static void ResetAll();

	struct FRole { int32 Id = 0; int32 Site = 0, Lane = 0, Rank = 0; int32 Kind = 0; /*0 normal 1 lurker 2 mid 3 breacher 5 lurker on his way in*/ int32 SpotCell = -1, SpotTarget = -1; double MovedAt = -100; /* last rotation */ int32 FallCell = -1; /* where a defender fell back to this round */ };
	struct FIntel { FVector Pos = FVector::ZeroVector; double Seen = -100, Avail = 0; bool bSound = false; int32 Site = -1; int32 Who = 0; bool bCarrier = false; };

	void Update(UWorld* W, AOPGameState* GS, double Now);        // once per frame
	FOPOrder Think(AOPBotController* Bot, AOPCharacter* Me, double Now);
	void AddIntel(const FVector& Pos, double Now, double Delay, bool bSound, int32 Who, bool bCarrier = false);
	/** Newest team report not older than MaxAge within Radius of Pos. */
	bool ContactNear(const FVector& Pos, double Now, float Radius, double MaxAge) const;
	const FRole* RoleOf(int32 Id) const { for (const FRole& R : Roles) if (R.Id == Id) return &R; return nullptr; }

	EOPTeam Team = EOPTeam::None;
	int32 Round = -1; bool bRoundPlanned = false;
	int32 Plan = 0; /*0 default, 1 A, 2 B, 3 split, 4 mid control then split*/ int32 PlanSite = 0; double GoAt = 0; bool bGo = false; double PushAt = 0;
	int32 CommitSite = -1;                                          // site chosen at execute time
	TArray<FRole> Roles; TArray<FIntel> Intel;
	EOPBuy BuyType = EOPBuy::Pistol; int32 SniperTaken = 0, SmokesBought = 0, ChargesBought = 0;
	bool bLaneSmoked[2][4] = {}; bool bFlashed[2][4] = {}; int32 BreachCell = -1; int32 BreachFrom = -1; double BreachDeadline = 0; int32 BreachSite = 0;
	int32 Alive = 0;
	double NextRot = 0;                     // defenders: next time a rotation may happen (world time, reset every round)
	int32 LastPlanSite = -1, SiteRepeat = 0; // attack: not the same site more than three times in a row
	// ---- what the team knows about the round (deaths and living counts are on every player's screen)
	struct FDeath { FVector Pos = FVector::ZeroVector; double T = 0; bool bJudged = false; };
	TArray<FDeath> Deaths;                  // own team, this round
	TSet<int32> Living; TMap<int32, FVector> LastPos; // own characters alive last frame, where they were
	int32 OwnAlive = 0, EnemyAlive = 0; double EnemyDiedAt = -100, NextWatch = 0;
	// trade, regroup, lurker, split
	int32 Trader = -1; FVector TradePos = FVector::ZeroVector, TradeLook = FVector::ZeroVector; double TradeUntil = 0;
	bool bRegrouped = false, bRegroupRolled = false, bDefuseSeen = false, bHumanOn = false; double ContactAt = 0, LaneWaitUntil = 0, DefuseUntil = 0, GroupWait = 0, GroupTick = 0;
	// the last man of the team decides for himself
	bool bLone = false; double NextLoneAt = 0;
	// the clock: from here on nobody of the attack waits for anything, so that the bomb is on the site EnterLeft seconds before the end
	bool bLate = false; double NextLateAt = 0;
	// dropped bomb
	int32 BombTaker = -1, DropCell = -1; double NextTakerAt = 0; TArray<float> DistDrop;
	// planted bomb: spots that see it, one per bot
	TArray<FOPSpot> BombSpot; TMap<int32, int32> SpotOf; bool bSpotsDone = false;
	// saving: bot id -> cell it saves in, what it keeps away from
	TMap<int32, TPair<int32, FVector>> Savers;

	// retake
	bool bRetakeGo = false; double RetakeSince = 0; int32 RetakeSite = -1; int32 Defuser = -1;
	TArray<float> DistBomb;                 // path cells from the planted bomb
	TWeakObjectPtr<AOPBotController> Bots[5]; int32 NumBots = 0;
	FRandomStream Rnd;

private:
	uint64 LastFrame = ~0ull;
	void PlanRound(UWorld* W, AOPGameState* GS, double Now);
	void PlanBuy(UWorld* W, AOPGameState* GS);
	void PickDefuser(double Left);
	bool EnemiesAway(const FVector& Pos, double Now) const;
	double LoneNeed() const;
	void LoneAttack(class AOPGameState* GS, const class AOPBomb* Bomb, double Now);
	class APlayerState* HumanUser() const;
	void CheckClock(AOPGameState* GS, const class AOPBomb* Bomb, double Now);
	void Watch(UWorld* W, AOPGameState* GS, double Now);
	void Regroup(AOPGameState* GS, double Now);
	void FallBack(int32 Id, int32 Site, double Now);             // outnumbered defender steps back to cover
	void PickTaker(const class AOPBomb* Bomb, double Now);
	void AssignBombSpots(const class AOPBomb* Bomb);
	bool SaveOrder(AOPBotController* Bot, AOPCharacter* Me, const class AOPBomb* Bomb, double Now, FOPOrder& O);
	bool TradeOrder(AOPBotController* Bot, AOPCharacter* Me, double Now, FOPOrder& O);
	FOPOrder HoldBombSpot(AOPBotController* Bot);
	void Rotate(AOPGameState* GS, double Now);
	FOPOrder ThinkAttack(AOPBotController* Bot, AOPCharacter* Me, const FRole& R, double Now);
	FOPOrder ThinkDefend(AOPBotController* Bot, AOPCharacter* Me, const FRole& R, double Now);
};

/** Statistics run: -OPBotStats=<rounds>. */
struct FOPBotStats
{
	static bool bOn; static int32 TargetRounds;
	static int32 Rounds, WinsAtk, WinsDef, Plants, Defuses, Explosions, Elims, TimeOuts;
	static double SumRoundLen; static int32 PlantedRounds;
	static int32 Kills[(int32)EOPWeaponId::MAX], Heads;
	static int32 Stuck, StuckOver3; static double StuckMax;
	static int64 Shots[3], Hits[3]; static int32 KillsByLevel[3];
	static double SumReact; static int32 NReact;
	static double BotMsSum; static int64 BotFrames; static double BotMsMax;
	static int32 BuyCount[4]; static int32 SmokesThrown, FlashesThrown, Breaches, Retakes, RotateEvents;
	static int32 LastPhase; static double RoundStart; static bool bPlantedThis;
	static double FrameAcc; static uint64 AccFrame;
	// measurements added for the behaviour work: trades, rifles that survived a lost round, dropped bomb
	static int32 Trades, AllKills, RiflesSaved, BombDrops, BombPicks; static double BombPickSum, BombDropAt;
	static int32 MidPlans, TradeOrders, Regroups, LurkJoins, Saves, BlastLeaves, DefuseResponses, RetakeSmokes, RetakeFlashes, GiveWays, HeldFire, HumanDefuses, PostSpotPlants;
	// wall clock per frame, time to the first site entry, plant / defuse attempts
	static double LastWall, WallSum, SiteSum, PlantAtSum; static int64 WallFrames; static int32 SiteRounds, PlantStarts, DefuseStarts; static bool bSiteThis, bUsingNow;
	static void AddBotMs(double Ms);
	static void Tick(UWorld* W, AOPGameState* GS, double Now);
	static void Report(UWorld* W);
	static void OnKill(AOPCharacter* Victim, AController* Killer, EOPWeaponId Id, bool bHead);
	static void OnShot(AOPCharacter* Shooter);
	static void OnHit(AController* From, float Dmg);
};
