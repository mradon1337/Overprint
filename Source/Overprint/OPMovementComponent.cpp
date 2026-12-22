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

bool UOPMovementComponent::MayMove() const
{
	const AOPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOPGameState>() : nullptr;
	if (!GS) return true;
	const ENetRole Role = CharacterOwner ? CharacterOwner->GetLocalRole() : ROLE_Authority;
	if (Role == ROLE_AutonomousProxy) return !bHold && !bUseHold;
	return GS->CanMove() && !bHold && !bUseHold;
}

void UOPMovementComponent::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy)
	{
		const AOPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOPGameState>() : nullptr;
		bHold = GS && !GS->CanMove() && (GS->PhaseEnd <= 0.0 || GS->GetServerWorldTimeSeconds() < GS->PhaseEnd);
	}
	// whoever holds the keys decides (client prediction, host, bots); the server gets a remote player's answer with his moves.
	// Held only where the use can really happen, so the key held elsewhere does not stop anybody.
	if (CharacterOwner && CharacterOwner->IsLocallyControlled())
	{
		const AOPCharacter* P = Cast<AOPCharacter>(CharacterOwner);
		bUseHold = P && P->bWantsUse && IsMovingOnGround() && P->UseModeHere() != 0;
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

bool UOPMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	// the replay leaves the flags of the last old move behind; the coming move must use the present input
	const bool bWalkNow = bWantsWalk, bHoldNow = bHold, bUseNow = bUseHold;
	const bool bDone = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsWalk = bWalkNow; bHold = bHoldNow; bUseHold = bUseNow;
	return bDone;
}

float UOPMovementComponent::GetMaxSpeed() const
{
	if (!MayMove()) return 0.f;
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
	// fixed small steps: start and stop take the same time at 60 and at 500 fps
	const int32 NumSub = FMath::Clamp(FMath::CeilToInt(DeltaTime * 240.f - 0.01f), 1, 64);
	const float SubDt = DeltaTime / NumSub;

	const float MaxAccel = FMath::Max(1.f, GetMaxAcceleration());
	const FVector Accel2D(Acceleration.X, Acceleration.Y, 0.f);
	const float Fraction = FMath::Clamp(Accel2D.Size() / MaxAccel, 0.f, 1.f);
	const FVector Dir = Accel2D.GetSafeNormal();
	const float WishSpeed = GetMaxSpeed() * Fraction;

	FVector V2(Velocity.X, Velocity.Y, 0.f);
	for (int32 Sub = 0; Sub < NumSub; ++Sub)
	if (bGround)
	{
		const float Speed = V2.Size();
		if (Speed > 0.1f)
		{
			const float Control = FMath::Max(Speed, StopSpeedOP);
			const float NewSpeed = FMath::Max(Speed - Control * GroundFrictionOP * SubDt, 0.f);
			V2 *= NewSpeed / Speed;
		}
		else V2 = FVector::ZeroVector;
		if (WishSpeed > 0.f)
		{
			const float Add = WishSpeed - FVector::DotProduct(V2, Dir);
			if (Add > 0.f) V2 += Dir * FMath::Min(GroundAccelOP * SubDt * WishSpeed, Add);
		}
	}
	else if (WishSpeed > 0.f)
	{
		const float Capped = FMath::Min(WishSpeed, AirWishCap);
		const float Add = Capped - FVector::DotProduct(V2, Dir);
		if (Add > 0.f) V2 += Dir * FMath::Min(AirAccelOP * SubDt * WishSpeed, Add);
	}
	Velocity.X = V2.X; Velocity.Y = V2.Y;
}

void UOPMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsWalk = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bHold = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bUseHold = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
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

void FSavedMove_OP::Clear() { Super::Clear(); bSavedWantsWalk = false; bSavedHold = false; bSavedUseHold = false; }

uint8 FSavedMove_OP::GetCompressedFlags() const
{
	uint8 R = Super::GetCompressedFlags();
	if (bSavedWantsWalk) R |= FLAG_Custom_0;
	if (bSavedHold) R |= FLAG_Custom_1;
	if (bSavedUseHold) R |= FLAG_Custom_2;
	return R;
}

bool FSavedMove_OP::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_OP* Next = static_cast<const FSavedMove_OP*>(NewMove.Get());
	if (bSavedWantsWalk != Next->bSavedWantsWalk || bSavedHold != Next->bSavedHold || bSavedUseHold != Next->bSavedUseHold) return false;
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_OP::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UOPMovementComponent* M = Cast<UOPMovementComponent>(C->GetCharacterMovement())) { bSavedWantsWalk = M->bWantsWalk; bSavedHold = M->bHold; bSavedUseHold = M->bUseHold; }
}

void FSavedMove_OP::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UOPMovementComponent* M = Cast<UOPMovementComponent>(C->GetCharacterMovement())) { M->bWantsWalk = bSavedWantsWalk; M->bHold = bSavedHold; M->bUseHold = bSavedUseHold; }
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
