#include "OPWeaponComponent.h"
#include "OPBotController.h"
#include "OPCharacter.h"
#include "OPAnim.h"
#include "OPMovementComponent.h"
#include "OPGameState.h"
#include "OPGrenade.h"
#include "OPBreakable.h"
#include "OPMap.h"
#include "OPLagCompComponent.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "OPFx.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "GameFramework/GameStateBase.h"
#include "Components/CapsuleComponent.h"

#if !UE_BUILD_SHIPPING
// Net test flags: -OPNoSpread zeroes spread and recoil on this machine; -OPNetLog / -OPAuto / -OPNoSpread enable OPNET shot logs.
static bool OPNoSpread() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPNoSpread")); return b; }
static bool OPNetLogOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPNetLog")) || FParse::Param(FCommandLine::Get(), TEXT("OPAuto")) || OPNoSpread(); return b; }
#else
static bool OPNoSpread() { return false; }
#endif

// ---------------------------------------------------------------- weapon table

static void MakeRecoil(FOPWeaponStats& W, float Climb, float Sway, int32 ClimbShots = 9)
{
	W.Recoil.Reset();
	for (int32 i = 0; i <= 30; ++i)
	{
		const float P = Climb * FMath::Min(i, ClimbShots) + 0.03f * Climb * FMath::Max(0, i - ClimbShots);
		const float Y = i > 3 ? Sway * FMath::Sin((i - 3) * 0.75f) * FMath::Min(1.f, (i - 3) / 6.f) : 0.f;
		W.Recoil.Add(FVector2D(Y, P));
	}
}

static TArray<FOPWeaponStats> BuildTable()
{
	TArray<FOPWeaponStats> T;
	T.SetNum((int32)EOPWeaponId::MAX);
	// None: safe dummy
	{
		FOPWeaponStats& W = T[0];
		W.Name = TEXT("-"); W.RPM = 60.f; W.Mag = 0; W.Reserve = 0; W.Recoil.Add(FVector2D::ZeroVector);
	}
	auto Set = [&](EOPWeaponId Id, const TCHAR* Name, int32 Price, float Body, float Head, float RPM, int32 Mag, int32 Res, float Reload,
		float Stand, float Move, float Run, bool bAuto, bool bScope, bool bPrimary, float Climb, float Sway)
	{
		FOPWeaponStats& W = T[(int32)Id];
		W.Name = Name; W.Price = Price; W.BodyDamage = Body; W.HeadDamage = Head; W.RPM = RPM; W.Mag = Mag; W.Reserve = Res;
		W.ReloadTime = Reload; W.SpreadStand = Stand; W.SpreadMove = Move; W.RunSpeed = Run; W.bAuto = bAuto; W.bScope = bScope; W.bPrimary = bPrimary;
		MakeRecoil(W, Climb, Sway);
	};
	Set(EOPWeaponId::Pistol,      TEXT("Pistolet"),            0,    28,  98,  400, 12, 36, 2.2f, 0.15f, 5.0f, 600.f, false, false, false, 0.55f, 0.25f);
	Set(EOPWeaponId::HeavyPistol, TEXT("Ci\u0119\u017Cki pistolet"), 600, 45, 135, 200, 7, 28, 2.5f, 0.10f, 6.0f, 600.f, false, false, false, 1.60f, 0.35f);
	Set(EOPWeaponId::SMG,         TEXT("Pistolet maszynowy"), 1400, 22,  66,  900, 30, 120, 2.2f, 0.40f, 3.5f, 600.f, true,  false, true,  0.32f, 0.30f);
	Set(EOPWeaponId::QuietRifle,  TEXT("Karabin cichy"),      2700, 30, 105,  660, 30, 90, 2.4f, 0.10f, 6.0f, 560.f, true,  false, true,  0.50f, 0.45f);
	Set(EOPWeaponId::HeavyRifle,  TEXT("Karabin ci\u0119\u017Cki"), 2700, 36, 144, 600, 30, 90, 2.5f, 0.10f, 7.0f, 560.f, true,  false, true,  0.85f, 0.80f);
	Set(EOPWeaponId::Sniper,      TEXT("Snajperka"),          4500, 115, 115,   40, 5, 20, 3.2f, 0.05f, 12.0f, 500.f, false, true,  true,  3.00f, 0.20f);
	return T;
}

const FOPWeaponStats& OPWeapon(EOPWeaponId Id)
{
	static const TArray<FOPWeaponStats> Table = BuildTable();
	const int32 I = (int32)Id;
	return Table[(I >= 0 && I < (int32)EOPWeaponId::MAX) ? I : 0];
}

int32 OPItemPrice(EOPItem Item)
{
	switch (Item)
	{
	case EOPItem::Pistol: case EOPItem::HeavyPistol: case EOPItem::SMG: case EOPItem::QuietRifle: case EOPItem::HeavyRifle: case EOPItem::Sniper:
		return OPWeapon((EOPWeaponId)(uint8)Item).Price;
	case EOPItem::Smoke: return 300;
	case EOPItem::Flash: return 200;
	case EOPItem::Charge: return 600;
	default: return 0;
	}
}

FString OPItemName(EOPItem Item)
{
	switch (Item)
	{
	case EOPItem::Pistol: case EOPItem::HeavyPistol: case EOPItem::SMG: case EOPItem::QuietRifle: case EOPItem::HeavyRifle: case EOPItem::Sniper:
		return OPWeapon((EOPWeaponId)(uint8)Item).Name;
	case EOPItem::Smoke: return TEXT("Granat dymny");
	case EOPItem::Flash: return TEXT("Granat b\u0142yskowy");
	case EOPItem::Charge: return TEXT("\u0141adunek wyburzeniowy");
	default: return TEXT("-");
	}
}

// ---------------------------------------------------------------- helpers

static FVector2D RecoilAt(const FOPWeaponStats& W, float Idx)
{
	const int32 N = W.Recoil.Num();
	if (N == 0 || OPNoSpread()) return FVector2D::ZeroVector;
	Idx = FMath::Clamp(Idx, 0.f, (float)(N - 1));
	const int32 I = FMath::FloorToInt(Idx);
	const int32 J = FMath::Min(I + 1, N - 1);
	return FMath::Lerp(W.Recoil[I], W.Recoil[J], Idx - I);
}

// ---------------------------------------------------------------- component

UOPWeaponComponent::UOPWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(true);
}

void UOPWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UOPWeaponComponent, Primary);
	DOREPLIFETIME(UOPWeaponComponent, Pistol);
	DOREPLIFETIME(UOPWeaponComponent, Smokes);
	DOREPLIFETIME(UOPWeaponComponent, Flashes);
	DOREPLIFETIME(UOPWeaponComponent, Charges);
	DOREPLIFETIME(UOPWeaponComponent, Slot);
	DOREPLIFETIME_CONDITION(UOPWeaponComponent, bReloading, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UOPWeaponComponent, SvAmmo, COND_OwnerOnly);
}

void UOPWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		FillAmmo(1, Pistol);
		SyncAmmoNet();
	}
}

AOPCharacter* UOPWeaponComponent::GetChar() const { return Cast<AOPCharacter>(GetOwner()); }

EOPWeaponId UOPWeaponComponent::GetCurrent() const
{
	switch (Slot)
	{
	case EOPSlot::Primary: return Primary;
	case EOPSlot::Pistol: return Pistol;
	default: return EOPWeaponId::None;
	}
}

int32 UOPWeaponComponent::GetAmmo() const
{
	return (Slot == EOPSlot::Primary || Slot == EOPSlot::Pistol) ? AmmoMag[SlotIdx()] : 0;
}
int32 UOPWeaponComponent::GetReserve() const
{
	return (Slot == EOPSlot::Primary || Slot == EOPSlot::Pistol) ? AmmoRes[SlotIdx()] : 0;
}

float UOPWeaponComponent::ComputeSpread(EOPWeaponId Id, bool bScopeState, float RecoilIndex) const
{
	if (Id == EOPWeaponId::None || OPNoSpread()) return 0.f;
	const FOPWeaponStats& W = OPWeapon(Id);
	const AOPCharacter* C = GetChar();
	float Mf = 0.f;
	bool bCrouch = false;
	if (C)
	{
		if (const UOPMovementComponent* M = C->GetOPMove()) Mf = M->GetMoveFactor();
		bCrouch = C->bIsCrouched;
	}
	float S = FMath::Lerp(W.SpreadStand, W.SpreadMove, FMath::Clamp(Mf, 0.f, 1.f));
	if (bCrouch) S *= 0.7f;
	if (!W.bScope) S += FMath::Min(RecoilIndex, 10.f) * 0.05f;
	else if (!bScopeState) S = FMath::Max(S, 5.f);
	return S;
}

FVector2D UOPWeaponComponent::GetRecoilOffset() const { const EOPWeaponId C = GetCurrent(); return C == EOPWeaponId::None ? FVector2D::ZeroVector : RecoilAt(OPWeapon(C), RecoilIdx); }

float UOPWeaponComponent::GetSpread() const
{
	return ComputeSpread(GetCurrent(), bScoped, RecoilIdx);
}

// ---- input

void UOPWeaponComponent::SetTrigger(bool bDown)
{
	bTrigger = bDown;
	if (bDown) bSemiReady = true;
}

void UOPWeaponComponent::SetScope(bool bDown)
{
	if (!bDown) return;
	const EOPWeaponId Cur = GetCurrent();
	if (Cur == EOPWeaponId::None || !OPWeapon(Cur).bScope || bReloading) return;
	bScoped = !bScoped;
	if (!GetOwner()->HasAuthority()) ServerSetScope(bScoped);
}

void UOPWeaponComponent::ServerSetScope_Implementation(bool bOn)
{
	const EOPWeaponId Cur = GetCurrent();
	bScoped = bOn && Cur != EOPWeaponId::None && OPWeapon(Cur).bScope;
}

bool UOPWeaponComponent::CanSelect(EOPSlot S) const
{
	switch (S)
	{
	case EOPSlot::Primary: return Primary != EOPWeaponId::None;
	case EOPSlot::Pistol: return Pistol != EOPWeaponId::None;
	case EOPSlot::Smoke: return Smokes > 0;
	case EOPSlot::Flash: return Flashes > 0;
	case EOPSlot::Charge: return Charges > 0;
	}
	return false;
}

void UOPWeaponComponent::ApplySlot(EOPSlot S)
{
	Slot = S;
	bReloading = false;
	bScoped = false;
	RecoilIdx = 0;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Draw = (S == EOPSlot::Primary) ? 0.4 : 0.25;
	NextFireTime = Now + Draw;
	bSemiReady = false;
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		SvDrawUntil = Now + Draw;
		SvTokens = 1.0; SvTokenTime = Now; SvRecoilIdx = 0;
	}
}

void UOPWeaponComponent::SelectSlot(EOPSlot S)
{
	if (S == Slot || !CanSelect(S)) return;
	ApplySlot(S);
	if (OPIsLocalPlayerPawn(GetChar())) OPPlaySound2D(this, EOPSound::Draw);
	if (!GetOwner()->HasAuthority()) ServerSelectSlot(S);
}

void UOPWeaponComponent::ServerSelectSlot_Implementation(EOPSlot NewSlot)
{
	if (NewSlot == Slot || !CanSelect(NewSlot)) return;
	ApplySlot(NewSlot);
}

// ---- reload

bool UOPWeaponComponent::TryStartReload()
{
	AOPCharacter* C = GetChar();
	const EOPWeaponId Cur = GetCurrent();
	if (!C || !C->IsAlive() || Cur == EOPWeaponId::None || bReloading || !GetWorld()) return false;
	const FOPWeaponStats& W = OPWeapon(Cur);
	const int32 I = SlotIdx();
	if (AmmoMag[I] >= W.Mag || AmmoRes[I] <= 0) return false;
	bReloading = true;
	bScoped = false;
	ReloadEnd = GetWorld()->GetTimeSeconds() + W.ReloadTime;
	if (OPIsLocalPlayerPawn(C)) OPPlaySound2D(this, EOPSound::Reload);
	else if (C->HasAuthority()) OPPlaySound(this, EOPSound::Reload, C->GetActorLocation()); // bots, remote players seen by the host
	return true;
}

void UOPWeaponComponent::FinishReload()
{
	bReloading = false;
	const EOPWeaponId Cur = GetCurrent();
	if (Cur == EOPWeaponId::None) return;
	const FOPWeaponStats& W = OPWeapon(Cur);
	const int32 I = SlotIdx();
	const int32 Take = FMath::Min<int32>(W.Mag - AmmoMag[I], AmmoRes[I]);
	if (Take > 0) { AmmoMag[I] += Take; AmmoRes[I] -= Take; }
	if (GetOwner()->HasAuthority()) SyncAmmoNet();
}

void UOPWeaponComponent::OnRep_Reloading()
{
	// other players' reload on remote clients (not the owner: SkipOwner); ignore the initial state of a just created character
	const AOPCharacter* C = GetChar();
	if (bReloading && C && C->GetGameTimeSinceCreation() > 0.5f) OPPlaySound(this, EOPSound::Reload, C->GetActorLocation());
}

void UOPWeaponComponent::Reload()
{
	if (TryStartReload() && !GetOwner()->HasAuthority()) ServerReload();
}

void UOPWeaponComponent::ServerReload_Implementation()
{
	TryStartReload();
}

// ---- ammo bookkeeping

void UOPWeaponComponent::FillAmmo(int32 Idx, EOPWeaponId Id)
{
	const FOPWeaponStats& W = OPWeapon(Id);
	AmmoMag[Idx] = (int16)W.Mag;
	AmmoRes[Idx] = (int16)W.Reserve;
}

void UOPWeaponComponent::SyncAmmoNet()
{
	FOPAmmoNet N = SvAmmo;
	N.M0 = AmmoMag[0]; N.R0 = AmmoRes[0]; N.M1 = AmmoMag[1]; N.R1 = AmmoRes[1];
	SvAmmo = N;
}

void UOPWeaponComponent::OnRep_Ammo()
{
	if (GetOwner()->HasAuthority()) return;
	if (SvAmmo.Acked != ShotCounter || bReloading) return;
	AmmoMag[0] = SvAmmo.M0; AmmoRes[0] = SvAmmo.R0; AmmoMag[1] = SvAmmo.M1; AmmoRes[1] = SvAmmo.R1;
}

void UOPWeaponComponent::ServerResetLoadout()
{
	Primary = EOPWeaponId::None;
	Pistol = EOPWeaponId::Pistol;
	Smokes = Flashes = Charges = 0;
	FillAmmo(0, EOPWeaponId::None);
	FillAmmo(1, EOPWeaponId::Pistol);
	ApplySlot(EOPSlot::Pistol);
	SyncAmmoNet();
}

void UOPWeaponComponent::ServerRefill()
{
	FillAmmo(0, Primary);
	FillAmmo(1, Pistol);
	bReloading = false;
	SyncAmmoNet();
}

bool UOPWeaponComponent::ServerGive(EOPItem Item)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	switch (Item)
	{
	case EOPItem::Pistol:
		return false; // always owned (pistol or heavy pistol)
	case EOPItem::HeavyPistol:
		if (Pistol == EOPWeaponId::HeavyPistol) return false;
		Pistol = EOPWeaponId::HeavyPistol;
		FillAmmo(1, Pistol);
		if (Slot == EOPSlot::Pistol) { bReloading = false; bScoped = false; }
		break;
	case EOPItem::SMG: case EOPItem::QuietRifle: case EOPItem::HeavyRifle: case EOPItem::Sniper:
		Primary = (EOPWeaponId)(uint8)Item;
		FillAmmo(0, Primary);
		ApplySlot(EOPSlot::Primary);
		break;
	case EOPItem::Smoke: if (Smokes >= 1) return false; ++Smokes; break;
	case EOPItem::Flash: if (Flashes >= 2) return false; ++Flashes; break;
	case EOPItem::Charge: if (Charges >= 1) return false; ++Charges; break;
	default: return false;
	}
	SyncAmmoNet();
	return true;
}

// ---- utility

void UOPWeaponComponent::UseUtilityLocal()
{
	if (GetOwner()->HasAuthority()) ServerUseUtilityInternal();
	else ServerUseUtility();
}

void UOPWeaponComponent::ServerUseUtility_Implementation()
{
	ServerUseUtilityInternal();
}

void UOPWeaponComponent::ServerUseUtilityInternal()
{
	AOPCharacter* C = GetChar();
	UWorld* W = GetWorld();
	if (!C || !W || !C->IsAlive()) return;
	const AOPGameState* GS = W->GetGameState<AOPGameState>();
	if (GS && !GS->CanShoot()) return;
	if (W->GetTimeSeconds() < SvDrawUntil - 0.1) return;
	const FVector Eye = C->GetEye();
	const FVector Dir = C->GetControlRotation().Vector();
	switch (Slot)
	{
	case EOPSlot::Smoke:
		if (Smokes == 0) return;
		AOPGrenade::ServerThrow(C, EOPItem::Smoke, Eye, Dir);
		--Smokes;
		break;
	case EOPSlot::Flash:
		if (Flashes == 0) return;
		AOPGrenade::ServerThrow(C, EOPItem::Flash, Eye, Dir);
		--Flashes;
		break;
	case EOPSlot::Charge:
		if (Charges == 0) return;
		if (!AOPCharge::ServerPlace(C, Eye, Dir)) return;
		--Charges;
		break;
	default: return;
	}
	ApplySlot(Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
}

// ---- tracers

void UOPWeaponComponent::SpawnTracer(FVector Start, const FVector& End, bool bOwn)
{
	UWorld* W = GetWorld();
	if (!W || !GetOwner()) return;
	AOPCharacter* Shooter = GetChar();
	if (Shooter) { Shooter->OnShotVisual(); Start = Shooter->GetMuzzleWorld(); }
	OPFx::Tracer(W, Start, End, bOwn, GetCurrent());
}

void UOPWeaponComponent::MulticastTracer_Implementation(FVector_NetQuantize Start, FVector_NetQuantize End, uint8 Info, FVector_NetQuantizeNormal Normal)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const AOPCharacter* C = GetChar();
	const uint8 What = Info & 0xF;
	const FVector Dir = (FVector(End) - FVector(Start)).GetSafeNormal();
	if (C && C->IsLocallyControlled())
	{
		// shooter drew a predicted tracer, impact and sound; only player hits are not predicted
		if (What >= 2) OPFx::BodyHit(GetWorld(), End, Dir, What == 3);
		return;
	}
	if (C) OPPlaySound(this, OPShotSound(GetCurrent()), Start);
	SpawnTracer(Start, End, false);
	if (What == 1) OPFx::Impact(GetWorld(), End, FVector(Normal), (EOPSurface)(Info >> 4), GetCurrent());
	else if (What >= 2) OPFx::BodyHit(GetWorld(), End, Dir, What == 3);
}

void UOPWeaponComponent::ClientHitConfirm_Implementation(uint8 Kind)
{
	if (UWorld* W = GetWorld()) LastHitTime = W->GetTimeSeconds();
	bLastHitHead = (Kind == 1 || Kind == 3);
	LastHitKind = Kind;
	// also runs locally on the server for bot shooters: only a human player hears it
	if (!OPIsLocalPlayerPawn(GetChar())) return;
	OPPlaySound2D(this, Kind >= 2 ? EOPSound::Kill : (Kind == 1 ? EOPSound::HitHead : EOPSound::HitBody));
}

// ---- tick / local fire loop

void UOPWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UWorld* W = GetWorld();
	AOPCharacter* C = GetChar();
	if (!W || !C) return;
	const double Now = W->GetTimeSeconds();

	const bool bAuth = C->HasAuthority();
	const bool bLocal = C->IsLocallyControlled();
	if (bReloading && Now >= ReloadEnd && (bAuth || bLocal)) FinishReload();
	if (!bLocal) return;

	const bool bAlive = C->IsAlive();
	const EOPWeaponId Cur = GetCurrent();
	const FOPWeaponStats& St = OPWeapon(Cur == EOPWeaponId::None ? EOPWeaponId::Pistol : Cur);
	const double Interval = 60.0 / FMath::Max(1.f, St.RPM);

	if (Now - LastShotTime > Interval * 1.3 + 0.05)
		RecoilIdx = FMath::Max(0.f, RecoilIdx - DeltaTime * 10.f);
	const FVector2D Off = bAlive ? RecoilAt(St, RecoilIdx) : FVector2D::ZeroVector;
	C->SetViewPunch(Off);

	if (!bAlive || !bTrigger) return;
	const AOPGameState* GS = W->GetGameState<AOPGameState>();
	if (GS && !GS->CanShoot()) return;

	if (Cur == EOPWeaponId::None)
	{
		if (bSemiReady && Now >= NextFireTime)
		{
			bSemiReady = false;
			NextFireTime = Now + 0.4;
			UseUtilityLocal();
		}
		return;
	}

	for (int32 n = 0; n < 4; ++n)
	{
		if (!bTrigger || bReloading || Now < NextFireTime) break;
		if (!St.bAuto && !bSemiReady) break;
		if (AmmoMag[SlotIdx()] <= 0)
		{
			if (bSemiReady || St.bAuto)
			{
				Reload();
				if (!bReloading && bSemiReady && OPIsLocalPlayerPawn(C)) OPPlaySound2D(this, EOPSound::DryFire);
			}
			bSemiReady = false;
			break;
		}
		FireOne(Now);
		NextFireTime = (NextFireTime > Now - DeltaTime) ? NextFireTime + Interval : Now + Interval;
		if (!St.bAuto) bSemiReady = false;
	}
}

void UOPWeaponComponent::FireOne(double Now)
{
	AOPCharacter* C = GetChar();
	UWorld* W = GetWorld();
	const EOPWeaponId Cur = GetCurrent();
	if (!C || !W || Cur == EOPWeaponId::None) return;
	const FOPWeaponStats& St = OPWeapon(Cur);
	const int32 Idx = SlotIdx();

	++ShotCounter;
	const FRotator Ctrl = C->GetControlRotation();
	const FVector2D Off = RecoilAt(St, RecoilIdx);
	const FRotator Aim(Ctrl.Pitch + Off.Y, Ctrl.Yaw + Off.X, 0.f);
	const FVector Origin = C->GetEye();

	if (!C->HasAuthority()) AmmoMag[Idx] = FMath::Max<int16>(0, AmmoMag[Idx] - 1);

	// predicted tracer, impact, flash and shell in the same frame as the click (no spread, nothing waits for the server)
	{
		const FVector Dir = Aim.Vector();
		FVector End = Origin + Dir * 6000.f;
		FHitResult H;
		FCollisionQueryParams P(SCENE_QUERY_STAT(OPLocalShot), true, C);
		bool bHit = false; FVector HitN = -Dir; EOPSurface Surf = EOPSurface::Plaster;
		if (W->LineTraceSingleByChannel(H, Origin, End, OP_TRACE_SHOT, P)) { End = H.ImpactPoint; HitN = H.ImpactNormal; Surf = OPFx::SurfaceOf(H); bHit = true; }
		if (AOPMap* Map = AOPMap::Get(W))
			for (AOPBreakable* B : Map->GetBreakables())
			{
				FVector Hit;
				if (B && B->LineHit(Origin, Origin + Dir * 6000.f, UOPLagCompComponent::GetRenderTime(W), Hit) && FVector::Dist(Origin, Hit) < FVector::Dist(Origin, End))
				{
					End = Hit; bHit = true; Surf = EOPSurface::Wood;
					const FVector Lc = (Hit - B->GetActorLocation()) / (FVector(B->GetSize()) * 0.5f);
					const int32 Ax = (FMath::Abs(Lc.X) > FMath::Abs(Lc.Y) && FMath::Abs(Lc.X) > FMath::Abs(Lc.Z)) ? 0 : (FMath::Abs(Lc.Y) > FMath::Abs(Lc.Z) ? 1 : 2);
					HitN = FVector::ZeroVector; HitN[Ax] = Lc[Ax] >= 0.f ? 1.f : -1.f;
				}
			}
		const bool bMine = OPIsLocalPlayerPawn(C);
		SpawnTracer(Origin + Aim.RotateVector(FVector(40.f, 12.f, -10.f)), End, bMine);
		if (bHit) OPFx::Impact(W, End, HitN, Surf, Cur);
		if (bMine && Cur != EOPWeaponId::Sniper)
		{
			const FRotator CR = C->GetControlRotation();
			OPFx::Shell(W, Origin, FRotationMatrix(CR).GetScaledAxis(EAxis::Y), FRotationMatrix(CR).GetScaledAxis(EAxis::Z), FRotationMatrix(CR).GetScaledAxis(EAxis::X));
		}
	}

	RecoilIdx = FMath::Min(RecoilIdx + 1.f, (float)FMath::Max(0, St.Recoil.Num() - 1));
	LastShotTime = Now;
	C->SetViewPunch(RecoilAt(St, RecoilIdx));   // the kick shows this frame, not on the next tick

	// predicted shot sound; others hear it in MulticastTracer
	if (OPIsLocalPlayerPawn(C)) OPPlaySound2D(this, OPShotSound(Cur));
	else OPPlaySound(this, OPShotSound(Cur), Origin);

	const double RenderT = UOPLagCompComponent::GetRenderTime(W);
#if !UE_BUILD_SHIPPING
	if (OPNetLogOn() && Cast<APlayerController>(C->GetController()))
	{
		// what a trace against the pose drawn right now hits (same boxes the server uses), same origin and direction as sent
		const FVector End = Origin + Aim.Vector() * 10000.f;
		float Best = 10000.f; FString Who = TEXT("-"); bool bHd = false; FString VPose;
		FHitResult H; FCollisionQueryParams P2(SCENE_QUERY_STAT(OPLocalShotLog), true, C);
		FString WorldName = TEXT("-");
		if (W->LineTraceSingleByChannel(H, Origin, End, OP_TRACE_SHOT, P2)) { Best = H.Distance; WorldName = FString::Printf(TEXT("%s@%.0f,%.0f,%.0f"), *GetNameSafe(H.GetComponent()), H.ImpactPoint.X, H.ImpactPoint.Y, H.ImpactPoint.Z); }
		if (AOPMap* Map = AOPMap::Get(W))
			for (AOPBreakable* B : Map->GetBreakables())
			{
				FVector Hit;
				if (B && B->LineHit(Origin, End, RenderT, Hit) && FVector::Dist(Origin, Hit) < Best) { Best = (float)FVector::Dist(Origin, Hit); WorldName = GetNameSafe(B); }
			}
		const EOPTeam MyTeam = C->GetTeam();
		for (TActorIterator<AOPCharacter> It(W); It; ++It)
		{
			const AOPCharacter* V = *It;
			if (V == C || !V->IsAlive() || !V->VisualRoot || (MyTeam != EOPTeam::None && V->GetTeam() == MyTeam)) continue;
			FOPHitPose Pose;
			Pose.Location = V->VisualRoot->GetComponentLocation();
			Pose.Yaw = V->VisualRoot->GetComponentRotation().Yaw;
			Pose.HalfHeight = V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			{	// the smoothed animation state the frame really draws
				const FOPHitPose G = V->GetHitPose(); Pose.AnimSet = G.AnimSet; Pose.bAir = G.bAir;
				Pose.Pitch = G.Pitch; Pose.Speed = G.Speed;
				if (UOPAnimInstance* AI = Cast<UOPAnimInstance>(V->GetMesh()->GetAnimInstance())) AI->GetSmoothed(Pose.Speed, Pose.Angle, Pose.Drop, Pose.Pitch);
			}
			Pose.bAlive = true;
			float T; bool bH;
			if (UOPLagCompComponent::TestPose(Pose, Origin, End, T, bH) && T * 10000.f < Best) { Best = T * 10000.f; Who = V->GetName(); bHd = bH; VPose = FString::Printf(TEXT("%.0f,%.0f,%.0f,y%.0f,h%.0f,p%.0f,s%.0f"), Pose.Location.X, Pose.Location.Y, Pose.Location.Z, Pose.Yaw, Pose.HalfHeight, Pose.Pitch, Pose.Speed); }
		}
		UE_LOG(LogTemp, Display, TEXT("OPNET shot n=%u clientHit=%d head=%d victim=%s dist=%.0f block=%s renderT=%.3f offset=%.3f gsServerT=%.3f now=%.3f org=%.1f,%.1f,%.1f aim=%.2f,%.2f vpose=%s"), (uint32)ShotCounter, Who != TEXT("-") ? 1 : 0, bHd ? 1 : 0, *Who, Best,
			*WorldName, RenderT, UOPLagCompComponent::DebugOffset(W), W->GetGameState() ? W->GetGameState()->GetServerWorldTimeSeconds() : 0.0, Now, Origin.X, Origin.Y, Origin.Z, Aim.Pitch, Aim.Yaw, *VPose);
	}
#endif
	ServerFire(RenderT, FVector_NetQuantize100(Origin), Aim, ShotCounter);
}

// ---- server: shot processing

void UOPWeaponComponent::ServerFire_Implementation(double Time, FVector_NetQuantize100 Origin, FRotator Aim, uint16 Counter)
{
	AOPCharacter* C = GetChar();
	UWorld* W = GetWorld();
	if (!C || !W) return;
	SvAmmo.Acked = Counter;
	const double Now = W->GetTimeSeconds();
#if !UE_BUILD_SHIPPING
	const bool bLogShot = OPNetLogOn() && !C->IsLocallyControlled();
	const double RewindMs = FMath::IsFinite(Time) ? (Now - Time) * 1000.0 : -1.0;
#define OPREJECT(Why) do { if (bLogShot) UE_LOG(LogTemp, Display, TEXT("OPNET server n=%u hit=0 reject=%s rewindMs=%.1f"), (uint32)Counter, TEXT(Why), RewindMs); } while (0)
#else
#define OPREJECT(Why)
#endif

	const AOPGameState* GS = W->GetGameState<AOPGameState>();
	const EOPWeaponId Id = GetCurrent();
	if (!C->IsAlive() || (GS && !GS->CanShoot()) || Id == EOPWeaponId::None || bReloading || Now < SvDrawUntil - 0.1)
	{
		OPREJECT("state");
		SyncAmmoNet();
		return;
	}
	const FOPWeaponStats& St = OPWeapon(Id);
	const int32 Idx = SlotIdx();
	if (AmmoMag[Idx] <= 0) { OPREJECT("ammo"); SyncAmmoNet(); return; }

	const double Interval = 60.0 / FMath::Max(1.f, St.RPM);
	SvTokens = FMath::Min(1.0 + FMath::Min(3.0, 0.25 / Interval), SvTokens + FMath::Max(0.0, Now - SvTokenTime) / Interval); // lag jitter delivers shots in bursts: allow 0.25 s of debt
	SvTokenTime = Now;
	if (SvTokens < 0.9) { OPREJECT("rate"); SyncAmmoNet(); return; }
	SvTokens -= 1.0;

	AmmoMag[Idx] -= 1;

	// server-side recoil index for spread
	{
		const double Since = Now - SvLastShot;
		const double Grace = Interval * 1.3 + 0.05;
		if (Since > Grace) SvRecoilIdx = FMath::Max(0.f, SvRecoilIdx - (float)(Since - Grace) * 10.f);
	}
	AOPBotController::NotifyShot(C, Id, C->GetEye());
	FOPBotStats::OnShot(C);
	const float Spread = ComputeSpread(Id, bScoped, SvRecoilIdx);
	SvRecoilIdx = FMath::Min(SvRecoilIdx + 1.f, 30.f);
	SvLastShot = Now;
	SyncAmmoNet();

	// validate input
	FVector Start = Origin;
	const FVector Eye = C->GetEye();
	if (Start.ContainsNaN() || FVector::DistSquared(Start, Eye) > 120.0 * 120.0) Start = Eye;
	if (Aim.ContainsNaN()) Aim = C->GetControlRotation();
	if (!FMath::IsFinite(Time)) Time = Now;
	Time = FMath::Clamp(Time, Now - UOPLagCompComponent::MaxRewind, Now);

	FRandomStream Rs((int32)(Counter * 7919u + GetUniqueID()));
	const FVector Dir = Rs.VRandCone(Aim.Vector(), FMath::DegreesToRadians(Spread));
	const float Range = 10000.f;
	const FVector End = Start + Dir * Range;

	float Best = Range;
	enum class EKind { None, World, Wall, Player } Kind = EKind::None;
	FVector WallHit = FVector::ZeroVector;
	AOPBreakable* Wall = nullptr;
	AOPCharacter* Victim = nullptr;
	bool bHead = false;

	FHitResult H;
	FCollisionQueryParams P(SCENE_QUERY_STAT(OPShot), true, C);
	FString SvBlock = TEXT("-");
	if (W->LineTraceSingleByChannel(H, Start, End, OP_TRACE_SHOT, P)) { Best = H.Distance; Kind = EKind::World; SvBlock = FString::Printf(TEXT("%s@%.0f,%.0f,%.0f"), *GetNameSafe(H.GetComponent()), H.ImpactPoint.X, H.ImpactPoint.Y, H.ImpactPoint.Z); }

	if (AOPMap* Map = AOPMap::Get(W))
	{
		for (AOPBreakable* B : Map->GetBreakables())
		{
			FVector Hit;
			if (B && B->LineHit(Start, End, Time, Hit))
			{
				const float D = (float)FVector::Dist(Start, Hit);
				if (D < Best) { Best = D; Kind = EKind::Wall; Wall = B; WallHit = Hit; SvBlock = GetNameSafe(B); }
			}
		}
	}

	const EOPTeam MyTeam = C->GetTeam();
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* V = *It;
		if (V == C || !V->IsAlive() || !V->LagComp) continue;
		if (MyTeam != EOPTeam::None && V->GetTeam() == MyTeam) continue;
		FOPHitPose Pose;
		if (!V->LagComp->GetPoseAt(Time, Pose) || !Pose.bAlive) continue;
		float T; bool bH;
		if (UOPLagCompComponent::TestPose(Pose, Start, End, T, bH))
		{
			const float D = T * Range;
			if (D < Best) { Best = D; Kind = EKind::Player; Victim = V; bHead = bH; }
		}
	}

	const FVector HitPoint = Start + Dir * Best;
#if !UE_BUILD_SHIPPING
	FString SvPoses;
	if (bLogShot)
		for (TActorIterator<AOPCharacter> It2(W); It2; ++It2)
		{
			AOPCharacter* V2 = *It2; FOPHitPose P2;
			if (V2 == C) continue;
			if (!V2->IsAlive() || !V2->LagComp || (MyTeam != EOPTeam::None && V2->GetTeam() == MyTeam) || !V2->LagComp->GetPoseAt(Time, P2))
			{ SvPoses += FString::Printf(TEXT(" %s=SKIP(alive%d,team%d/%d,hp%d@%.0f,%.0f,%.0f)"), *V2->GetName(), V2->IsAlive() ? 1 : 0, (int32)V2->GetTeam(), (int32)MyTeam, V2->Health, V2->GetActorLocation().X, V2->GetActorLocation().Y, V2->GetActorLocation().Z); continue; }
			const FOPHitShapes Sh2 = FOPHitShapes::MakeFromPose(P2);
			const FVector HC = P2.Location + FRotator(0.f, P2.Yaw, 0.f).RotateVector(Sh2.HeadCenter);
			SvPoses += FString::Printf(TEXT(" %s=%.1f,%.1f,%.1f,y%.1f,h%.0f,p%.0f,s%.0f,c%.1f/%.1f/%.1f"), *V2->GetName(), P2.Location.X, P2.Location.Y, P2.Location.Z, P2.Yaw, P2.HalfHeight, P2.Pitch, P2.Speed, HC.X, HC.Y, HC.Z);
		}
	if (bLogShot)
		UE_LOG(LogTemp, Display, TEXT("OPNET server n=%u hit=%d head=%d kind=%d victim=%s rewindMs=%.1f dist=%.0f block=%s time=%.3f now=%.3f org=%.1f,%.1f,%.1f aim=%.2f,%.2f poses=%s"), (uint32)Counter, Kind == EKind::Player ? 1 : 0, bHead ? 1 : 0, (int32)Kind, Victim ? *Victim->GetName() : TEXT("-"), RewindMs, Best, *SvBlock, Time, Now, Start.X, Start.Y, Start.Z, Aim.Pitch, Aim.Yaw, *SvPoses);
#endif
	if (Kind == EKind::Player && Victim)
	{
		const float Dmg = bHead ? St.HeadDamage : St.BodyDamage;
		Victim->ServerDamage(Dmg, C->GetController(), Id, bHead);
		ClientHitConfirm(!Victim->IsAlive() ? (bHead ? 3 : 2) : (bHead ? 1 : 0));
	}
	else if (Kind == EKind::Wall && Wall)
	{
		const float R = (Id == EOPWeaponId::Sniper) ? 22.f : ((Id == EOPWeaponId::QuietRifle || Id == EOPWeaponId::HeavyRifle) ? 14.f : 10.f);
		Wall->ServerBreak(WallHit, R);
	}

	uint8 Info = 0; FVector Nrm = -Dir;
	if (Kind == EKind::Player) Info = bHead ? 3 : 2;
	else if (Kind == EKind::World) { Info = 1 | ((uint8)OPFx::SurfaceOf(H) << 4); Nrm = H.ImpactNormal; }
	else if (Kind == EKind::Wall && Wall)
	{
		const FVector Lc = (WallHit - Wall->GetActorLocation()) / (FVector(Wall->GetSize()) * 0.5f);
		const int32 Ax = (FMath::Abs(Lc.X) > FMath::Abs(Lc.Y) && FMath::Abs(Lc.X) > FMath::Abs(Lc.Z)) ? 0 : (FMath::Abs(Lc.Y) > FMath::Abs(Lc.Z) ? 1 : 2);
		Nrm = FVector::ZeroVector; Nrm[Ax] = Lc[Ax] >= 0.f ? 1.f : -1.f;
		Info = 1 | ((uint8)EOPSurface::Wood << 4);
	}
	MulticastTracer(FVector_NetQuantize(Start + Aim.RotateVector(FVector(40.f, 12.f, -10.f))), FVector_NetQuantize(HitPoint), Info, FVector_NetQuantizeNormal(Nrm.GetSafeNormal()));
}
#undef OPREJECT
