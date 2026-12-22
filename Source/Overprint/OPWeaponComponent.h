#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "OPTypes.h"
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
	FVector2D GetRecoilOffset() const;   // (yaw, pitch) deg added to the aim by the fixed pattern right now (bots pull it back)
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

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(Replicated) EOPSlot Slot = EOPSlot::Pistol;
	UPROPERTY(ReplicatedUsing = OnRep_Reloading) bool bReloading = false;
	UFUNCTION() void OnRep_Reloading();
	bool bScoped = false;

	UPROPERTY(ReplicatedUsing = OnRep_Ammo) FOPAmmoNet SvAmmo;
	UFUNCTION() void OnRep_Ammo();

	UFUNCTION(Server, Reliable) void ServerFire(double Time, FVector_NetQuantize100 Origin, FRotator Aim, uint16 Counter);
	UFUNCTION(Server, Reliable) void ServerReload();
	UFUNCTION(Server, Reliable) void ServerSelectSlot(EOPSlot NewSlot);
	UFUNCTION(Server, Reliable) void ServerSetScope(bool bOn);
	UFUNCTION(Server, Reliable) void ServerUseUtility();
	UFUNCTION(Client, Unreliable) void ClientHitMarker(bool bHead);
	UFUNCTION(Client, Reliable) void ClientHitSound(uint8 Kind); // 0 body, 1 head, 2 kill
	UFUNCTION(NetMulticast, Unreliable) void MulticastTracer(FVector_NetQuantize Start, FVector_NetQuantize End);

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
	int32 SlotIdx() const { return Slot == EOPSlot::Primary ? 0 : 1; }
	void SpawnTracer(FVector Start, const FVector& End);
	void UpdateTracers(double Now);
	float ComputeSpread(EOPWeaponId Id, bool bScopeState, float RecoilIndex) const;

	int16 AmmoMag[2] = { 0, 0 };
	int16 AmmoRes[2] = { 0, 0 };
	uint16 ShotCounter = 0;
	bool bTrigger = false, bSemiReady = false;
	double NextFireTime = 0, ReloadEnd = 0, LastShotTime = -10;
	float RecoilIdx = 0;

	// server validation state
	double SvTokenTime = 0, SvTokens = 2, SvDrawUntil = 0, SvLastShot = -10;
	float SvRecoilIdx = 0;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Tracers;
	TArray<double> TracerExpire;
	int32 TracerNext = 0, ActiveTracers = 0;
};
