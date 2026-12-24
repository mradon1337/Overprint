#pragma once
#include "CoreMinimal.h"
class AOPMap;

/** A place on the grid with a purpose: Cell is where to stand, Target is the cell it watches. */
struct FOPSpot { int32 Cell = -1; int32 Target = -1; float Score = 0.f; };

/** One lane from a spawn to a site (cells of the raw A* path). */
struct FOPRoute { TArray<int32> Cells; int32 Entry = -1; int32 Choke = -1; float Len = 0.f; };

struct FOPSiteNav
{
	FVector Center = FVector::ZeroVector; int32 CenterCell = -1;
	TArray<int32> Cells;
	TArray<FOPRoute> AtkRoutes, DefRoutes;
	TArray<FOPSpot> DefSpots;     // defenders hold angles on the lanes
	TArray<FOPSpot> PlantSpots;   // covered spots inside the site
	TArray<FOPSpot> PostSpots;    // attackers after the plant: see the bomb, watch retake lanes
	TArray<FOPSpot> RetakeStage;  // defenders gather here (out of sight of the site)
	TArray<FOPSpot> SiteSweep;    // attackers clear the site from here
	FOPRoute MidRoute;            // from the middle to the site (the second arm of a split)
	float AtkDist = 0.f, DefDist = 0.f; // cells from spawn
};

struct FOPPathResult
{
	TArray<FVector> Pts;   // smoothed, floor height
	TArray<int32> Cells;   // raw cell path
	bool bOk = false;
	int32 FirstBreakCell = -1;
	float Len = 0.f;       // in cells
};

enum EOPPathFlags : uint32 { OPPF_Breakables = 1, OPPF_CostMaps = 2, OPPF_Recover = 4 }; // recover: a stuck bot asks again: no cache, hardly any smoothing

/** Process-wide navigation: snapshot of the map grid, A*, request queue with a time budget, cost maps, automatic analysis. */
class OVERPRINT_API FOPNav
{
public:
	static FOPNav& Get();

	// ---- snapshot
	int32 W = 0, H = 0, N = 0; float Cs = 100.f; FVector2D Org = FVector2D::ZeroVector;
	uint32 Version = ~0u; bool bValid = false; bool bSynthetic = false;
	TWeakObjectPtr<const AOPMap> SrcMap;   // weak: the singleton outlives the level
	TArray<uint8> Walk;   // 1 walkable, 2 closed breakable
	TArray<uint8> Edge;   // 8 bits: step to neighbour d allowed
	TArray<uint8> EdgeB;  // same, closed breakables count as passable
	TArray<int16> Zc;     // floor cm
	TArray<uint8> Dt;     // chebyshev distance (cells) to the nearest blocked cell
	TArray<int8> SiteId;  // -1 none, 0 / 1
	bool EnsureCurrent(const AOPMap* Map);   // rebuild when the map or its GridVersion changed
	void BenchRebuild(const AOPMap* Map);    // -OPPathBench: cost of following a broken wall
	void BuildSynthetic(int32 InW, int32 InH, int32 Seed);

	// ---- coordinates
	bool ToCell(const FVector& P, int32& X, int32& Y) const;
	int32 CellOf(const FVector& P) const { int32 X, Y; return ToCell(P, X, Y) ? Y * W + X : -1; }
	FVector CellPos(int32 I) const { return FVector(Org.X + (I % W + 0.5f) * Cs, Org.Y + (I / W + 0.5f) * Cs, (float)Zc[I]); }
	int32 Snap(int32 I, int32 MaxR = 4) const;  // nearest walkable cell
	bool IsWalk(int32 I) const { return I >= 0 && I < N && (Walk[I] & 1); }

	// ---- pathing
	/** A straight walk from A to B is free on the grid, with room for the capsule on both sides. */
	bool LineClear(const FVector2D& A, const FVector2D& B) const;
	bool FindSync(const FVector& From, const FVector& To, int32 Team, uint32 Flags, FOPPathResult& Out);
	uint32 Submit(const FVector& From, const FVector& To, int32 Team, uint32 Flags);
	bool Poll(uint32 Ticket, FOPPathResult& Out);   // true when done (check bOk); the result is consumed
	void Cancel(uint32 Ticket);
	void Pump(double BudgetSec);
	void PumpOncePerFrame(double BudgetSec);
	/** cost maps: 0 none, 1 attack, 2 defend */
	TArray<uint8> Crowd[3], Danger[3];
	void AddRouteCrowd(int32 Team, const TArray<int32>& Cells, int32 From, int32 Amount);
	void AddDanger(int32 Team, int32 Cell, int32 Radius, int32 Amount);
	/** A bot stood against something the grid called walkable: treat the cell as blocked until ClearLearned (every round). */
	void BlockCell(int32 Cell);
	void ClearLearned();
	TArray<int32> Learned;
	/** Path lengths (cells) from one cell to everywhere, closed breakables not passable. */
	void DistFrom(int32 Cell, TArray<float>& Out) const { TArray<int32> S; S.Add(Cell); Dijkstra(S, Out); }
	/** A short walk (cell by cell) to a random place at least MinDist cm from Threat, preferring one out of its sight. */
	bool PathAway(const FVector& From, const FVector& Threat, float MinDist, FRandomStream& Rnd, TArray<FVector>& Out) const;

	// ---- analysis (valid after EnsureCurrent on a real map)
	FOPSiteNav Sites[2];
	TArray<float> DistAtk, DistDef, DistSite[2];  // path cells from the attack spawn, defend spawn, site centre
	TArray<FOPSpot> MidDef, MidAtk;   // holding spots of each side that watch the middle
	TArray<int32> Cross;              // where the two teams meet between the spawns (one per middle lane)
	/** Spots that see the planted bomb (crossfire of the attackers, retake of the defenders), best first. */
	void BombSpots(int32 BombCell, int32 Site, TArray<FOPSpot>& Out) const;
	/** Nearest cell at least MinDist cm from Threat and out of its sight (saving a weapon, leaving the blast). */
	int32 HideCell(int32 From, int32 Threat, float MinDist) const;
	TArray<int32> AtkSpawnCells, DefSpawnCells;
	double AnalysisMs = 0.0;
	bool GridLOS(int32 A, int32 B, float EyeH = 160.f) const;
	float Exposure(int32 C, int32 Rays = 12, int32 MaxLen = 30) const;
	int32 SpaceDist(int32 A, int32 B) const { return FMath::Max(FMath::Abs(A % W - B % W), FMath::Abs(A / W - B / W)); }
	static float CellsToSeconds(float Cells) { return Cells * 100.f / 520.f; }

	// ---- stats
	double SumSearchMs = 0, MaxSearchMs = 0; int64 SearchCount = 0; int64 ExpandedSum = 0;
	double FrameSpentMs = 0, MaxFrameMs = 0, SumFrameMs = 0; int64 Frames = 0;
	int64 CacheHits = 0, Rebuilds = 0;
	TArray<double> SearchTimesMs; bool bKeepTimes = false;

	struct FNode { float F; int32 I; };
private:
	struct FReq { uint32 Ticket; int32 Start, Goal; uint8 Team; uint32 Flags; FVector From, To; double SubmitT; };
	struct FCache { int32 Start = -1, Goal = -1; uint8 Team = 0; uint32 Flags = 0; double T = -100; FOPPathResult R; };
	TArray<FNode> Heap; TArray<float> G; TArray<int32> Par; TArray<uint32> GSt, CSt; uint32 Stamp = 0;
	bool bActive = false; FReq Cur; double CurStartT = 0, CurSliceT = 0; int32 CurExpanded = 0; double CurSpent = 0;
	TArray<FReq> Queue; TMap<uint32, FOPPathResult> Done; TMap<uint32, double> DoneAt; uint32 NextTicket = 1;
	FCache Cache[24]; int32 CacheNext = 0;
	uint64 LastFrame = ~0ull; double LastDecay = 0;
	// game time for everything that changes what bots do (fading, cache age); wall clock only for cost figures
	double Clock() const;
	static constexpr double NodesPerMs = 3000.0; // measured on this computer (nodesPerMs in OPBOTSTATS)

	void Alloc();
	void BuildEdges(const AOPMap* Map);
	int32 UpdateEdges(const AOPMap* Map);    // changed cells only, returns how many changed
	uint8 ReadWalk(const AOPMap* Map, int32 I) const;
	void OrthEdges(const AOPMap* Map, int32 I, bool bBreak, TArray<uint8>& E) const;
	void DiagEdges(const AOPMap* Map, int32 I, bool bBreak, TArray<uint8>& E) const;
	void BuildDt();
	void Invalidate();
	void Analyze(const AOPMap* Map);
	void AnalyzeMid(const AOPMap* Map);
	FOPRoute MakeRoute(const FOPPathResult& R, int32 Site) const;
	void BeginSearch(const FReq& R);
	int32 StepSearch(int32 MaxExp);  // 0 running, 1 found, 2 failed
	void Finish(bool bFound, FOPPathResult& Out);
	void Pull(const TArray<int32>& Raw, const FVector& From, const FVector& To, uint32 Flags, FOPPathResult& Out) const;
	void Dijkstra(const TArray<int32>& Seeds, TArray<float>& Out) const;
	void PickSpots(TArray<FOPSpot>& Cands, int32 Max, int32 MinSpace, TArray<FOPSpot>& Out) const;
};

/** Prints search times on a synthetic 112 x 100 grid (and on the real map when loaded). -OPPathBench */
OVERPRINT_API void OPPathBench(const AOPMap* Map);
