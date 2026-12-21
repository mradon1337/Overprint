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
	/** 0 = standing, 1 = full run speed or in the air. Used for spread. */
	float GetMoveFactor() const;

	virtual float GetMaxSpeed() const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	float GroundFrictionOP = 5.2f, StopSpeedOP = 190.f, GroundAccelOP = 5.5f, AirAccelOP = 5.5f, AirWishCap = 75.f;

protected:
	/** Run speed of the held weapon (no walk / crouch factors). */
	float GetBaseRunSpeed() const;
};

class FSavedMove_OP : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;
	bool bSavedWantsWalk = false;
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
	FNetworkPredictionData_Client_OP(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}
	virtual FSavedMovePtr AllocateNewMove() override;
};
