#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "OPBreakable.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTexture2D;

/** One destructible wall/crate/door. Yaw is 0, actor location is the box centre. Intact = one brick; split into 25 cm blocks after the first hit. */
UCLASS()
class OVERPRINT_API AOPBreakable : public AActor
{
	GENERATED_BODY()
public:
	AOPBreakable();
	static constexpr float Block = 25.f;
	/** Server, right after deferred spawn and before FinishSpawning. Size in cm, a multiple of 25. */
	void Init(const FVector& InSize, const FLinearColor& InColor);
	const FVector& GetSize() const { return Size; }
	/** Any block missing right now. */
	bool IsDamaged() const { return bAnyRemoved; }
	/** Server: remove blocks whose centre is within Radius of Point (at least the nearest block). */
	void ServerBreak(const FVector& Point, float Radius);
	void ServerReset();
	/** Segment vs blocks as they were at server time Time. */
	bool LineHit(const FVector& Start, const FVector& End, double Time, FVector& OutHit) const;
	/** True when a standing player (radius 35, height 180) can walk through the wall at this world XY column. */
	bool IsColumnOpen(const FVector& P) const;

	/** True if block at grid coordinates is currently solid. */
	bool IsBlockSolid(int32 X, int32 Y, int32 Z) const;
	FIntVector GetGridSize() const { return FIntVector(Nx, Ny, Nz); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(Replicated) FVector_NetQuantize Size;
	UPROPERTY(Replicated) FLinearColor Color;
	/** Full state: bit per block, 1 = removed. */
	UPROPERTY(ReplicatedUsing = OnRep_Removed) TArray<uint32> RemovedBits;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Mesh;

	/** The modelled look of the whole wall (Scripts/make_break_kit.py); after damage its material cuts the removed blocks out. No collision. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shell;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShellWhole;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShellCut;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Occ;   // one texel per block, 255 = solid

	UFUNCTION() void OnRep_Removed();

private:
	int32 Nx = 0, Ny = 0, Nz = 0;
	bool bGridReady = false;
	bool bAnyRemoved = false;   // any block ever removed since last reset (local)
	bool bRebuildPending = false;
	bool bVisualInit = false;
	bool bRegistered = false;
	TArray<uint32> Bits;        // local copy of the state (1 = removed)
	TArray<double> RemovalTime; // server only, per block, valid where removed
	FTimerHandle RegisterTimer, DormantTimer;

	void EnsureGrid();
	int32 Idx(int32 X, int32 Y, int32 Z) const { return X + Nx * (Y + Ny * Z); }
	bool IsRemoved(int32 I) const { return (Bits[I >> 5] >> (I & 31)) & 1u; }
	void SetRemoved(int32 I, bool b) { if (b) Bits[I >> 5] |= (1u << (I & 31)); else Bits[I >> 5] &= ~(1u << (I & 31)); }
	FVector BlockCenterLocal(int32 X, int32 Y, int32 Z) const { return FVector((X + 0.5f) * Block, (Y + 0.5f) * Block, (Z + 0.5f) * Block) - FVector(Size) * 0.5f; }
	double ServerNow() const;
	void MarkChanged();
	void RebuildVisual();
	void MakeShell();
	void UpdateShell();
	void TryRegister();
	void GoDormant();
	void SpawnDebris(const TArray<int32>& RemovedNow) const;
};

/** Local, cosmetic debris pool (one instanced mesh, hard cap 200 pieces, no collision). Not created on a dedicated server. */
UCLASS()
class OVERPRINT_API UOPDebrisSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool IsTickable() const override { return Alive > 0; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UOPDebrisSubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaTime) override;
	/** Spawn up to Count pieces around WorldPos flying away from Origin. */
	void Burst(const FVector& WorldPos, const FVector& Origin, int32 Count);
	/** Loading: create the pool now and draw one piece for a moment so the first real break costs nothing. */
	void WarmUp(const FVector& Where);
	static constexpr int32 MaxPieces = 200;

private:
	struct FPiece { FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector; float Size = 0, Age = 0, Life = 0; bool bLive = false; };
	TArray<FPiece> Pieces;
	TArray<FTransform> Xforms;
	UPROPERTY() TObjectPtr<AActor> PoolActor;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PoolISM;
	int32 Alive = 0, Cursor = 0;
	void EnsurePool();
	void Flush();
};
