#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPTypes.h"
#include "OPMapConst.h"
#include "OPMap.generated.h"
class AOPBreakable;

/** One box of static level geometry (floor slab, ramp, wall). Same list feeds collision, the environment's visuals and later an editor script. */
struct FOPMapBlock
{
	FVector Center = FVector::ZeroVector;
	FVector Size = FVector::OneVector * 100.f;
	FQuat Rot = FQuat::Identity;
	uint8 Kind = 0;   // 0 floor, 1 ramp, 2 wall
	uint8 Zone = 0;
	int32 Height = 0; // floor: top, wall: top (cm)
};

struct FOPMapChoke { FName Name; int32 X0 = 0, Y0 = 0, X1 = 0, Y1 = 0; };
struct FOPMapCam { FName Name; FVector Loc = FVector::ZeroVector; FRotator Rot = FRotator::ZeroRotator; };

/** Whole level built from the generated layout (Scripts/map_layout.py -> OPMapLayout.inc). Spawned by the game mode on the server, always relevant; every machine builds the same bodies locally. */
UCLASS()
class OVERPRINT_API AOPMap : public AActor
{
	GENERATED_BODY()
public:
	AOPMap();
	static constexpr int32 GW = OPMapData::GW;
	static constexpr int32 GH = OPMapData::GH;
	static constexpr float Cell = OPMapData::CellCm; // cm
	static constexpr float CellSize = Cell;
	static constexpr float WorldHalfX() { return GW * Cell * 0.5f; }
	static constexpr float WorldHalfY() { return GH * Cell * 0.5f; }
	static constexpr float StepUpCm = 35.f;    // neighbour cells may differ by this much going up (CMC MaxStepHeight is 45)
	static constexpr float DropMaxCm = 180.f;  // one-way drops down to this
	static AOPMap* Get(const UWorld* World);

	/** A* on the grid; points are on the floor of their cell, smoothed. */
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out) const;
	bool IsWalkable(const FVector& P) const;
	FVector GetRandomWalkable() const;                         // a cell reachable from the attack spawn, Z = floor
	bool IsReachable(const FVector& P) const;                  // cell is connected to the spawns with every breakable intact
	FTransform GetSpawn(EOPTeam Team, int32 Index) const;     // floor position, facing out of the spawn room
	bool IsInBuyZone(EOPTeam Team, const FVector& P) const;
	int32 GetBombsite(const FVector& P) const;                // -1 none, 0 = A, 1 = B
	FVector GetBombsiteCenter(int32 Site) const;
	/** Called by a breakable after blocks vanish or come back: refresh only its grid cells. */
	void OnBreakableChanged(AOPBreakable* Wall);
	/** Server: restore every breakable for a new round. */
	void ResetBreakables();
	const TArray<TObjectPtr<AOPBreakable>>& GetBreakables() const { return Breakables; }
	/** AOPBreakable registers itself here on every machine (BeginPlay). */
	void RegisterBreakable(AOPBreakable* Wall);

	/** Grid access for decoration: character of cell (outside = '#'), cell centre on the floor. */
	char GetCell(int32 X, int32 Y) const { return (X < 0 || Y < 0 || X >= GW || Y >= GH || Grid.Num() == 0) ? '#' : (char)Grid[Y * GW + X]; }
	int32 GetZone(int32 X, int32 Y) const { return (X < 0 || Y < 0 || X >= GW || Y >= GH || Zone.Num() == 0) ? 0 : Zone[Y * GW + X]; }
	bool IsRampCell(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < GW && Y < GH && RampCell.Num() > 0 && RampCell[Y * GW + X] != 0; }
	static FVector GetCellCenter(int32 X, int32 Y) { return CellCenterFlat(X, Y); }   // Z = 0
	void EnsureGrid() { BuildGrid(); }
	const TArray<FOPMapBlock>& GetBlocks() const { return Blocks; }
	const TArray<FOPMapChoke>& GetChokes() const { return Chokes; }
	const TArray<FOPMapCam>& GetCams() const { return Cams; }
	bool GetPoint(const TCHAR* Name, FVector& Out) const;      // named layout point (site centres, gates, entrances), Z = floor

	// ---- fixed interface shared with the bot and model work (do not rename)
	bool WorldToCell(const FVector& P, int32& X, int32& Y) const { ToCell(P, X, Y); return X >= 0 && Y >= 0 && X < GW && Y < GH; }
	FVector CellCenter(int32 X, int32 Y) const { FVector C = CellCenterFlat(X, Y); C.Z = FloorZ(X, Y); return C; } // Z = floor
	float FloorZ(int32 X, int32 Y) const { return (X < 0 || Y < 0 || X >= GW || Y >= GH || HeightCm.Num() == 0) ? 0.f : (float)HeightCm[Y * GW + X]; }
	bool CellWalkable(int32 X, int32 Y) const; // floor there and not blocked by a wall, crate or intact breakable
	bool CanStep(int32 X0, int32 Y0, int32 X1, int32 Y1) const; // neighbour step incl. diagonal corners, ramps, one-way drops
	AOPBreakable* CellBreakable(int32 X, int32 Y) const;
	uint32 GridVersion() const { return GridVer; } // rises when a breakable opens or closes cells

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

	/** Grid line of sight (walls, tall crates, intact breakables block); cells, centre to centre. */
	bool GridLOS(int32 X0, int32 Y0, int32 X1, int32 Y1) const;
	/** Validator (OPMapCheck.cpp): reachability, times, choke widths, sight lines, spawn exposure, capsule sweeps. Dev builds run it at start; -OPMapCheck exits afterwards. */
	void RunMapCheck(bool bQuitAfter);
	/** Dev builds, -OPMonitor / -OPWatch: logs round phases, plants and bots that stand still for 3 s (OPMATCH / OPSTUCK lines). */
	void MonitorTick();

protected:
	UPROPERTY() TArray<TObjectPtr<AOPBreakable>> Breakables;
	UPROPERTY() TObjectPtr<USceneComponent> MapRoot;
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Pieces;

	TArray<uint8> Grid;      // chars, GW*GH, index y*GW+x
	TArray<uint8> Zone;      // zone id per cell
	TArray<uint8> RampCell;  // 1 on ramp cells
	TArray<uint8> Reach;     // 1 = connected to the attack spawn with all breakables intact
	TArray<int16> HeightCm;  // floor height per cell, cm
	TArray<TWeakObjectPtr<AOPBreakable>> CellBreak; // cell -> breakable covering it
	uint32 GridVer = 0;
	TArray<uint8> BreakOpen; // 1 when a breakable cell can be walked through
	TArray<FOPMapBlock> Blocks;
	TArray<FOPMapChoke> Chokes;
	TArray<FOPMapCam> Cams;
	TMap<FName, FVector> Points;
	TArray<FTransform> SpawnSlots[2]; // 0 attack, 1 defence
	FVector SiteCenter[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bBuilt = false;
	bool bSpawnedBreakables = false;
	bool bCheckRan = false;
	FTimerHandle MonitorTimer;

	void BuildGrid();
	void BuildVisuals();
	void SpawnBreakables();
	bool LineClear(const FVector2D& A, const FVector2D& B) const;
	void BreakableCells(const AOPBreakable* W, TArray<int32>& Out) const;
	static FVector CellCenterFlat(int32 X, int32 Y) { return FVector((X + 0.5f - GW * 0.5f) * Cell, (Y + 0.5f - GH * 0.5f) * Cell, 0.f); }
	static void ToCell(const FVector& P, int32& X, int32& Y);
	friend class FOPMapCheck;
};
