#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "OPTypes.h"
#include "OPRecoil.h"
#include "OPWeaponComponent.generated.h"
class AOPCharacter; class UStaticMeshComponent;

/** Server ammo mirror sent to the owner. Acked = last shot counter processed by the server. */
USTRUCT()
struct FOPAmmoNet
{
	GENERATED_BODY()
	UPROPERTY() int16 M0 = 0;
	UPROPERTY() int16 R0 = 0;
	UPROPERTY() int16 M1 = 0;
	UPROPERTY() int16 R1 = 0;
	UPROPERTY() uint16 Acked = 0;
};

/** A change of the held weapon that the server made itself (purchase, throw, round start), for the owning client.
 *  NewPrimary / NewPistol count new weapons put into those slots (their cooldown starts over). */
USTRUCT()
struct FOPForcedSlot
{
	GENERATED_BODY()
	UPROPERTY() uint8 Serial = 0;
	UPROPERTY() EOPSlot Slot = EOPSlot::Pistol;
	UPROPERTY() uint8 NewPrimary = 0;
	UPROPERTY() uint8 NewPistol = 0;
};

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
	void OnOwnerDied();               // every machine: scope, reload and trigger end
	void SelectSlot(EOPSlot Slot);
	bool IsScoped() const { return bScoped; }
	bool IsReloading() const { return bReloading; }
	EOPSlot GetSlot() const { return Slot; }
	EOPWeaponId GetCurrent() const;   // None while holding a utility item
	int32 GetAmmo() const; int32 GetReserve() const;
	FVector2D GetRecoilOffset() const;   // (yaw, pitch) deg added to the aim by the fixed pattern right now (bots pull it back)
	float GetSpread() const;          // deg, current; HUD crosshair
	float GetRecoilIndex() const;     // position in the pattern right now (recovering after the last shot)
	/** HUD hit marker: local world time of the last confirmed hit and whether it was a head. */
	double LastHitTime = -10; bool bLastHitHead = false; uint8 LastHitKind = 0;

	// Server only
	void ServerResetLoadout();        // pistol only, no utility
	void ServerRefill();              // full ammo at round start for survivors
	/** Recoil practice: takes this weapon into the hands, whatever was carried. */
	void PracticeTake(EOPWeaponId Id);
	void PracticeReserve() { AmmoRes[0] = (int16)OPWeapon(Primary).Reserve; AmmoRes[1] = (int16)OPWeapon(Pistol).Reserve; }
	bool ServerGive(EOPItem Item);    // false when it cannot be carried (max 1 smoke, 2 flash, 1 charge)

	UPROPERTY(Replicated) EOPWeaponId Primary = EOPWeaponId::None;
	UPROPERTY(Replicated) EOPWeaponId Pistol = EOPWeaponId::Pistol;
	UPROPERTY(Replicated) uint8 Smokes = 0;
	UPROPERTY(Replicated) uint8 Flashes = 0;
	UPROPERTY(Replicated) uint8 Charges = 0;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(Replicated) EOPSlot Slot = EOPSlot::Pistol;
	UPROPERTY(ReplicatedUsing = OnRep_Reloading) bool bReloading = false;
	UFUNCTION() void OnRep_Reloading();
	bool bScoped = false;

	UPROPERTY(ReplicatedUsing = OnRep_Forced) FOPForcedSlot Forced;
	UFUNCTION() void OnRep_Forced(const FOPForcedSlot& Old);
	/** Server: apply a slot the owner did not ask for and tell it. */
	void ForceSlot(EOPSlot S);

	UPROPERTY(ReplicatedUsing = OnRep_Ammo) FOPAmmoNet SvAmmo;
	UFUNCTION() void OnRep_Ammo();

	/** View = view direction without recoil (the server adds its own copy); ShotTick = the shooter's clock in 0.1 ms, only for recoil recovery. */
	UFUNCTION(Server, Reliable) void ServerFire(double Time, FVector_NetQuantize100 Origin, FRotator View, uint16 Counter, uint32 ShotTick);
	UFUNCTION(Server, Reliable) void ServerReload();
	UFUNCTION(Server, Reliable) void ServerSelectSlot(EOPSlot NewSlot);
	UFUNCTION(Server, Reliable) void ServerSetScope(bool bOn);
	UFUNCTION(Server, Reliable) void ServerUseUtility();
	/** One message for marker + sound (shown the frame it arrives). Kind: 0 body, 1 head, 2 kill, 3 kill by headshot. */
	UFUNCTION(Client, Reliable) void ClientHitConfirm(uint8 Kind);
	/** Info: low 4 bits what was hit (0 nothing, 1 world/wall, 2 body, 3 head), high 4 bits EOPSurface of the impact. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastTracer(FVector_NetQuantize Start, FVector_NetQuantize End, uint8 Info, FVector_NetQuantizeNormal Normal);

private:
	AOPCharacter* GetChar() const;
	bool CanSelect(EOPSlot S) const;
	void ApplySlot(EOPSlot S);
	bool TryStartReload();
	void FinishReload();
	void FireOne(double Now);
	void UseUtilityLocal();
	void ServerUseUtilityInternal();
	void SyncAmmoNet();
	void FillAmmo(int32 Idx, EOPWeaponId Id);
	/** A different weapon in this slot: its cooldown starts over. */
	void ResetCooldown(EOPSlot S);
	int32 SlotIdx() const { return Slot == EOPSlot::Primary ? 0 : 1; }
	void SpawnTracer(FVector Start, const FVector& End, bool bOwn);
	float ComputeSpread(EOPWeaponId Id, bool bScopeState, float RecoilIndex) const;

	int16 AmmoMag[2] = { 0, 0 };
	int16 AmmoRes[2] = { 0, 0 };
	uint16 ShotCounter = 0;
	bool bTrigger = false, bSemiReady = false;
	bool bClick = false;   // pressed since the last tick, even if already released
	static constexpr int32 NumSlots = 5;
	/** Earliest next shot of the weapon in each slot (survives switching) and end of the current draw. */
	double NextFire[NumSlots] = {}, DrawUntil = 0;
	double ReloadEnd = 0;
	OPRecoil::FState Recoil;   // shooter's machine: kick after the last shot; what is left of it follows from the time since then
	OPRecoil::FPull Pull;
	FRotator PrevCtrl = FRotator::ZeroRotator;

	// server validation state
	double SvTokenTime[NumSlots] = {}, SvTokens[NumSlots] = { 2, 2, 2, 2, 2 }, SvDrawUntil = 0;
	OPRecoil::FState SvRecoil;
	OPRecoil::FClock SvClock;

};
