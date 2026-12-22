#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPTypes.h"
#include "OPMap.generated.h"
class AOPBreakable;

/** Whole level built from a text grid. Spawned by the game mode on the server, always relevant; every machine builds the same bricks locally. */
UCLASS()
class OVERPRINT_API AOPMap : public AActor
{
	GENERATED_BODY()
public:
	AOPMap();
	static constexpr float Cell = 100.f; // cm
	static constexpr float CellSize = Cell;
	static AOPMap* Get(const UWorld* World);

	/** A* on the grid; points are on the floor (Z = 0), smoothed. */
	bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out) const;
	bool IsWalkable(const FVector& P) const;
	FVector GetRandomWalkable() const;
	FTransform GetSpawn(EOPTeam Team, int32 Index) const;     // floor position, facing the map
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
	static FVector GetCellCenter(int32 X, int32 Y) { return CellCenterFlat(X, Y); }
	void EnsureGrid() { BuildGrid(); }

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

	static constexpr int32 GW = 60;
	static constexpr int32 GH = 48;

protected:
	UPROPERTY() TArray<TObjectPtr<AOPBreakable>> Breakables;
	UPROPERTY() TObjectPtr<USceneComponent> MapRoot;
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Pieces;

	TArray<uint8> Grid;      // chars, GW*GH, index y*GW+x
	TArray<int16> HeightCm;  // floor height per cell, cm (empty = all 0)
	uint32 GridVer = 0;
	TArray<uint8> BreakOpen; // 1 when a breakable cell can be walked through
	FVector SiteCenter[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bBuilt = false;
	bool bSpawnedBreakables = false;

	void BuildGrid();
	void BuildVisuals();
	void SpawnBreakables();
	bool LineClear(const FVector2D& A, const FVector2D& B) const;
	void BreakableCells(const AOPBreakable* W, TArray<int32>& Out) const;
	static FVector CellCenterFlat(int32 X, int32 Y) { return FVector((X + 0.5f - GW * 0.5f) * Cell, (Y + 0.5f - GH * 0.5f) * Cell, 0.f); }
	static void ToCell(const FVector& P, int32& X, int32& Y);
};
