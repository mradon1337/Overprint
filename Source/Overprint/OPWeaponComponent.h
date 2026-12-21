#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OPTypes.h"
#include "OPWeaponComponent.generated.h"

UCLASS()
class OVERPRINT_API UOPWeaponComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UOPWeaponComponent();
	// Works for the owning client and for bots on the server (bots are locally controlled there).
	void SetTrigger(bool bDown);
	void SetScope(bool bDown);        // right mouse; sniper only
	void Reload();
	void SelectSlot(EOPSlot Slot);
	bool IsScoped() const { return bScoped; }
	bool IsReloading() const { return bReloading; }
	EOPSlot GetSlot() const { return Slot; }
	EOPWeaponId GetCurrent() const;   // None while holding a utility item
	int32 GetAmmo() const; int32 GetReserve() const;
	float GetSpread() const;          // deg, current; HUD crosshair
	/** HUD hit marker: local world time of the last confirmed hit and whether it was a head. */
	double LastHitTime = -10; bool bLastHitHead = false;

	// Server only
	void ServerResetLoadout();        // pistol only, no utility
	void ServerRefill();              // full ammo at round start for survivors
	bool ServerGive(EOPItem Item);    // false when it cannot be carried (max 1 smoke, 2 flash, 1 charge)

	UPROPERTY(Replicated) EOPWeaponId Primary = EOPWeaponId::None;
	UPROPERTY(Replicated) EOPWeaponId Pistol = EOPWeaponId::Pistol;
	UPROPERTY(Replicated) uint8 Smokes = 0;
	UPROPERTY(Replicated) uint8 Flashes = 0;
	UPROPERTY(Replicated) uint8 Charges = 0;

protected:
	UPROPERTY(Replicated) EOPSlot Slot = EOPSlot::Pistol;
	UPROPERTY(Replicated) bool bReloading = false;
	bool bScoped = false;
};
