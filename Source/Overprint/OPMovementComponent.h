#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OPMovementComponent.generated.h"

/** CS-like ground movement with client prediction (saved moves carry the walk flag). */
UCLASS()
class OVERPRINT_API UOPMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()
public:
	UOPMovementComponent();
	bool bWantsWalk = false;      // Shift: silent walk, 52% speed
	void SetWalk(bool b) { bWantsWalk = b; }
	/** Frozen in the buy phase. The client starts by the server clock, without waiting for the news of the round start, and every move carries
	 *  its own answer (FLAG_Custom_1), so server, prediction and replay agree: no correction at the start of a round. */
	bool MayMove() const;
	bool bHold = false;
	/** Planting or defusing: stands still. Predicted like bHold and carried by every move (FLAG_Custom_2). */
	bool bUseHold = false;
	/** 0 = standing, 1 = full run speed or in the air. Used for spread. */
	float GetMoveFactor() const;

	virtual float GetMaxSpeed() const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	// Responsiveness first (user's rule): 90 % of run speed after ~185 ms, stop ~265 ms, counter-strafe ~78 ms (CS2-like 5.2/190/5.5 gave 375/410/125).
	float GroundFrictionOP = 7.f, StopSpeedOP = 260.f, GroundAccelOP = 9.f, AirAccelOP = 5.5f, AirWishCap = 75.f;

#if !UE_BUILD_SHIPPING
	/** Net test: server corrections received by this (autonomous) client since the last reset, and the biggest one in cm. */
	int32 DbgCorrections = 0; float DbgMaxCorr = 0.f;
	virtual void OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection) override;
#endif

protected:
	/** Run speed of the held weapon (no walk / crouch factors). */
	float GetBaseRunSpeed() const;
};

class FSavedMove_OP : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;
	bool bSavedWantsWalk = false, bSavedHold = false, bSavedUseHold = false;
	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FNetworkPredictionData_Client_OP : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;
	/** One saved move per frame: at 500+ fps and 100+ ms ping the engine default of 96 runs out (moves stop being predicted), so allow 2x. */
	FNetworkPredictionData_Client_OP(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) { MaxSavedMoveCount = 192; }
	virtual FSavedMovePtr AllocateNewMove() override;
};
