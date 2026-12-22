#include "OPMovementComponent.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPGameState.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UOPMovementComponent::UOPMovementComponent()
{
	GravityScale = 2.f;
	JumpZVelocity = 740.f;       // ~140 cm with gravity 1960
	MaxStepHeight = 45.f;
	MaxAcceleration = 10000.f;
	BrakingDecelerationWalking = 0.f;
	BrakingDecelerationFalling = 0.f;
	FallingLateralFriction = 0.f;
	GroundFriction = 0.f;
	AirControl = 1.f;
	MaxWalkSpeed = 600.f;
	MaxWalkSpeedCrouched = 204.f;
	SetCrouchedHalfHeight(65.f);
	bCanWalkOffLedgesWhenCrouching = true;
	bOrientRotationToMovement = false;
	NetworkSmoothingMode = ENetworkSmoothingMode::Disabled;
	NavAgentProps.bCanCrouch = true;
}

float UOPMovementComponent::GetBaseRunSpeed() const
{
	float Speed = 600.f;
	if (const ACharacter* C = Cast<ACharacter>(GetOwner()))
	{
		if (const AOPCharacter* P = Cast<AOPCharacter>(C))
		{
			if (P->Weapon)
			{
				const EOPWeaponId Id = P->Weapon->GetCurrent();
				if (Id != EOPWeaponId::None) Speed = OPWeapon(Id).RunSpeed;
			}
		}
	}
	return Speed;
}

float UOPMovementComponent::GetMaxSpeed() const
{
	if (const UWorld* W = GetWorld())
	{
		if (const AOPGameState* GS = W->GetGameState<AOPGameState>())
		{
			if (!GS->CanMove()) return 0.f;
		}
	}
	float Speed = GetBaseRunSpeed();
	if (IsCrouching()) Speed *= 0.34f;
	else if (bWantsWalk) Speed *= 0.52f;
	return Speed;
}

float UOPMovementComponent::GetMoveFactor() const
{
	if (IsFalling()) return 1.f;
	const float Base = FMath::Max(1.f, GetBaseRunSpeed());
	return FMath::Clamp(Velocity.Size2D() / Base, 0.f, 1.f);
}

void UOPMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	const bool bGround = IsMovingOnGround();
	const bool bAir = IsFalling();
	if (!bGround && !bAir) { Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration); return; }
	if (DeltaTime < MIN_TICK_TIME) return;

	const float MaxAccel = FMath::Max(1.f, GetMaxAcceleration());
	const FVector Accel2D(Acceleration.X, Acceleration.Y, 0.f);
	const float Fraction = FMath::Clamp(Accel2D.Size() / MaxAccel, 0.f, 1.f);
	const FVector Dir = Accel2D.GetSafeNormal();
	const float WishSpeed = GetMaxSpeed() * Fraction;

	FVector V2(Velocity.X, Velocity.Y, 0.f);
	if (bGround)
	{
		const float Speed = V2.Size();
		if (Speed > 0.1f)
		{
			const float Control = FMath::Max(Speed, StopSpeedOP);
			const float NewSpeed = FMath::Max(Speed - Control * GroundFrictionOP * DeltaTime, 0.f);
			V2 *= NewSpeed / Speed;
		}
		else V2 = FVector::ZeroVector;
		if (WishSpeed > 0.f)
		{
			const float Add = WishSpeed - FVector::DotProduct(V2, Dir);
			if (Add > 0.f) V2 += Dir * FMath::Min(GroundAccelOP * DeltaTime * WishSpeed, Add);
		}
	}
	else if (WishSpeed > 0.f)
	{
		const float Capped = FMath::Min(WishSpeed, AirWishCap);
		const float Add = Capped - FVector::DotProduct(V2, Dir);
		if (Add > 0.f) V2 += Dir * FMath::Min(AirAccelOP * DeltaTime * WishSpeed, Add);
	}
	Velocity.X = V2.X; Velocity.Y = V2.Y;
}

void UOPMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsWalk = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UOPMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UOPMovementComponent* Mutable = const_cast<UOPMovementComponent*>(this);
		Mutable->ClientPredictionData = new FNetworkPredictionData_Client_OP(*this);
	}
	return ClientPredictionData;
}

void FSavedMove_OP::Clear() { Super::Clear(); bSavedWantsWalk = false; }

uint8 FSavedMove_OP::GetCompressedFlags() const
{
	uint8 R = Super::GetCompressedFlags();
	if (bSavedWantsWalk) R |= FLAG_Custom_0;
	return R;
}

bool FSavedMove_OP::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	if (bSavedWantsWalk != static_cast<const FSavedMove_OP*>(NewMove.Get())->bSavedWantsWalk) return false;
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_OP::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UOPMovementComponent* M = Cast<UOPMovementComponent>(C->GetCharacterMovement())) bSavedWantsWalk = M->bWantsWalk;
}

void FSavedMove_OP::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UOPMovementComponent* M = Cast<UOPMovementComponent>(C->GetCharacterMovement())) M->bWantsWalk = bSavedWantsWalk;
}

FSavedMovePtr FNetworkPredictionData_Client_OP::AllocateNewMove() { return MakeShared<FSavedMove_OP>(); }

#if !UE_BUILD_SHIPPING
void UOPMovementComponent::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection)
{
	const FVector ClientLoc = ClientData.LastAckedMove.IsValid() ? ClientData.LastAckedMove->SavedLocation : UpdatedComponent->GetComponentLocation();
	const float D = (float)FVector::Dist(ClientLoc, NewLocation);
	++DbgCorrections; DbgMaxCorr = FMath::Max(DbgMaxCorr, D);
	UE_LOG(LogTemp, Display, TEXT("OPNET corr t=%.3f dist=%.2f clientVel=(%.0f,%.0f,%.0f) serverVel=(%.0f,%.0f,%.0f) mode=%d->%d"), TimeStamp, D,
		Velocity.X, Velocity.Y, Velocity.Z, NewVelocity.X, NewVelocity.Y, NewVelocity.Z, (int32)MovementMode, (int32)ServerMovementMode);
	Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewMovementBaseInterfaceData, NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);
}
#endif
