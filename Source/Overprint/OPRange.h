#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "OPTypes.h"
#include "OPRange.generated.h"
class AOPCharacter; class APlayerController; class UInstancedStaticMeshComponent; class USceneComponent; class UStaticMeshComponent;

/** What one magazine did. */
struct FOPRangeResult
{
	int32 Shots = 0;
	float Group = 0.f;              // cm, largest distance between two hits
	float Body = 0.f, Head = 0.f;   // percent of all shots
};

/**
 * Recoil practice ("Cwiczenie odrzutu"): a wall high above the town, started from the menu with ?Cwiczenie=1. Alone, no bots, no rounds,
 * any weapon for free from the buy wheel, endless reserve. The actor exists only in this mode, so a normal match pays one null check per shot.
 */
UCLASS()
class OVERPRINT_API AOPRange : public AActor
{
	GENERATED_BODY()
public:
	AOPRange();
	/** The range of this world, null in every other mode. */
	static AOPRange* Get(const UWorld* W);
	static bool IsOn();
	static constexpr const TCHAR* Url = TEXT("Cwiczenie");

	/** A bullet landed (from the weapon, in the frame of the shot). bHit false: into the sky. */
	void OnShot(const FVector& P, bool bHit, EOPWeaponId Id);
	/** A pick on the buy wheel; null = done, otherwise why not. */
	const TCHAR* Pick(AOPCharacter* C, EOPItem Item);
	/** A key press that no other action uses. */
	bool Key(const FKey& K);

	enum EKey { Distance, Ideal, Hand, Clear, NumKeys };
	/** T, G, V, X; when the player gave the letter to something else, F2..F5. */
	static FKey KeyFor(EKey K);

	// for the HUD
	int32 GetDistance() const { return Dists[DistIdx]; }
	bool bIdeal = true, bHand = false;
	EOPWeaponId Shown = EOPWeaponId::None;
	int32 Shots = 0;                        // of the magazine being fired
	bool bDone = true, bHasResult = false, bHasPrev = false;
	FOPRangeResult Result, Prev;
	/** Where point i of the ideal pattern sits in the world (for the numbers next to it). */
	FVector IdealPoint(int32 i) const;

	virtual void Tick(float Dt) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

private:
	static constexpr int32 Dists[3] = { 10, 15, 25 };
	int32 DistIdx = 0;
	UPROPERTY() TObjectPtr<USceneComponent> Wall;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> HitsIn;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> HitsOut;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IdealDots;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> HandDots;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IdealLines;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> HandLines;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Guide;
	TArray<FVector2D> Hits;                 // cm on the wall: right, up from the middle of the head
	int32 InBody = 0, InHead = 0;
	TMap<int32, FOPRangeResult> Last;       // weapon and distance -> last full result
	double LastShot = -100;
	bool bPlaced = false;

	FVector OnWall(double Right, double Up, double Out) const;
	FVector2D Cm(const FVector2D& Deg) const;
	FVector HandPoint(float Idx) const;
	double Side() const { return 70.0 + 10.8 * GetDistance(); }
	void SetDistance(int32 Idx);
	void Link(UInstancedStaticMeshComponent* To, const FVector& A, const FVector& B) const;
	void DrawPattern();
	void ClearShots();
	void Finish();
	void TickGuide(double Now);
	int32 ResultKey() const { return (int32)Shown * 100 + GetDistance(); }
#if !UE_BUILD_SHIPPING
	void TickTest(class AOPPlayerController* PC, AOPCharacter* Me);
#endif
};
