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
#include "GameFramework/CharacterMovementComponent.h"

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

// ---- recoil recovery: one function of the time since the last shot, used by the shooter and the server

static constexpr float OPRecoilClimbShots = 9.f;   // the pattern climbs for this many shots (MakeRecoil)

/** Part of the last kick still left, 1..0. Starts 0.05-0.25 s after the shot (never inside an automatic burst) and eases out
 *  in 0.2-0.55 s depending on how far the view has to come back. */
static float OPRecoilKeep(const FOPWeaponStats& W, float Peak, double Since)
{
	const double Interval = 60.0 / FMath::Max(1.f, W.RPM);
	const double Grace = FMath::Min(Interval * 1.3 + 0.05, 0.25);
	if (Since <= Grace) return 1.f;
	const double Length = FMath::Clamp(0.2 + 0.04 * RecoilAt(W, Peak).Y, 0.2, 0.55);
	return 1.f - FMath::SmoothStep(0.f, 1.f, (float)FMath::Min(1.0, (Since - Grace) / Length));
}

/** Pattern position of the next shot (next kick and spread). Above the climb the pattern is nearly flat, so it recovers from the top of the climb. */
static float OPRecoilIndex(const FOPWeaponStats& W, float Peak, double Since)
{
	const float Keep = OPRecoilKeep(W, Peak, Since);
	return Keep >= 1.f ? Peak : FMath::Min(Peak, OPRecoilClimbShots) * Keep;
}

/** View and aim offset: scales the whole last kick, so the view comes back without a step. */
static FVector2D OPRecoilView(const FOPWeaponStats& W, float Peak, double Since)
{
	return RecoilAt(W, Peak) * OPRecoilKeep(W, Peak, Since);
}

// ---------------------------------------------------------------- one shot, the same code on the shooter's machine and on the server

static constexpr float OPShotRange = 10000.f;

/** Aim as it arrives through the RPC (FRotator travels as 3 x uint16), so both sides start from the same numbers. */
static FRotator OPQuantAim(const FRotator& R)
{
	return FRotator(FRotator::DecompressAxisFromShort(FRotator::CompressAxisToShort(R.Pitch)), FRotator::DecompressAxisFromShort(FRotator::CompressAxisToShort(R.Yaw)), 0.f);
}

/** Bullet direction inside the spread cone. The seed uses only values both sides know: shot counter, replicated player id, round. */
static FVector OPShotDir(const AOPCharacter* C, const FRotator& Aim, float SpreadDeg, uint16 Counter)
{
	const APlayerState* PS = C->GetPlayerState();
	const AOPGameState* GS = C->GetWorld()->GetGameState<AOPGameState>();
	const uint32 Seed = HashCombine(HashCombine(GetTypeHash(PS ? PS->GetPlayerId() : 0), GetTypeHash(GS ? GS->Round : 0)), GetTypeHash((int32)Counter));
	FRandomStream Rs((int32)Seed);
	return Rs.VRandCone(Aim.Vector(), FMath::DegreesToRadians(SpreadDeg));
}

/** Where the body of V is drawn on this machine right now. */
static bool OPDrawnPose(const AOPCharacter* V, FOPHitPose& Out)
{
	if (!V->VisualRoot) return false;
	Out.Location = V->VisualRoot->GetComponentLocation();
	Out.Yaw = V->VisualRoot->GetComponentRotation().Yaw;
	Out.HalfHeight = V->bVisState ? V->VisHalfHeight : V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();   // as drawn, like the position
	Out.bAlive = V->IsAlive();
	// the smoothed animation state the frame really draws (the head box follows it, see OPHeadModel.h)
	const FOPHitPose G = V->GetHitPose();
	Out.AnimSet = G.AnimSet; Out.bAir = V->bVisState ? V->bVisAir : G.bAir; Out.Pitch = G.Pitch; Out.Speed = G.Speed;
	if (const UOPAnimInstance* AI = V->GetMesh() ? Cast<UOPAnimInstance>(V->GetMesh()->GetAnimInstance()) : nullptr)
	{
		const_cast<UOPAnimInstance*>(AI)->GetSmoothed(Out.Speed, Out.Angle, Out.Drop, Out.Pitch);
		const_cast<UOPAnimInstance*>(AI)->GetAirLand(Out.AirT, Out.LandT);
	}
	return true;
}

namespace
{
	enum class EOPHit : uint8 { None, World, Wall, Player };
	struct FOPShotHit
	{
		EOPHit Kind = EOPHit::None;
		FVector Point = FVector::ZeroVector, Normal = FVector::ZeroVector;
		EOPSurface Surface = EOPSurface::Plaster;
		float Dist = OPShotRange;
		AOPBreakable* Wall = nullptr;
		AOPCharacter* Victim = nullptr;
		bool bHead = false;
		FHitResult World;
		FOPHitPose Pose;   // pose of the victim that was tested
	};
}

/** First thing on the ray: static world, breakable walls as they were at WallTime, enemies where PoseOf puts them. */
static FOPShotHit OPTraceShot(AOPCharacter* C, const FVector& Start, const FVector& Dir, double WallTime, TFunctionRef<bool(const AOPCharacter*, FOPHitPose&)> PoseOf)
{
	FOPShotHit R;
	UWorld* W = C->GetWorld();
	const FVector End = Start + Dir * OPShotRange;
	R.Normal = -Dir;
	FCollisionQueryParams P(SCENE_QUERY_STAT(OPShot), true, C);
	if (W->LineTraceSingleByChannel(R.World, Start, End, OP_TRACE_SHOT, P)) { R.Dist = R.World.Distance; R.Kind = EOPHit::World; R.Normal = R.World.ImpactNormal; R.Surface = OPFx::SurfaceOf(R.World); }
	if (AOPMap* Map = AOPMap::Get(W))
		for (AOPBreakable* B : Map->GetBreakables())
		{
			FVector Hit;
			if (!B || !B->LineHit(Start, End, WallTime, Hit)) continue;
			const float D = (float)FVector::Dist(Start, Hit);
			if (D >= R.Dist) continue;
			R.Dist = D; R.Kind = EOPHit::Wall; R.Wall = B; R.Surface = EOPSurface::Wood;
			const FVector Lc = (Hit - B->GetActorLocation()) / (FVector(B->GetSize()) * 0.5f);
			const int32 Ax = (FMath::Abs(Lc.X) > FMath::Abs(Lc.Y) && FMath::Abs(Lc.X) > FMath::Abs(Lc.Z)) ? 0 : (FMath::Abs(Lc.Y) > FMath::Abs(Lc.Z) ? 1 : 2);
			R.Normal = FVector::ZeroVector; R.Normal[Ax] = Lc[Ax] >= 0.f ? 1.f : -1.f;
		}
	for (TActorIterator<AOPCharacter> It(W); It; ++It)
	{
		AOPCharacter* V = *It;
		if (V == C || !V->IsAlive() || OPSameSide(C->GetPlayerState(), V->GetPlayerState())) continue;
		FOPHitPose Pose;
		if (!PoseOf(V, Pose) || !Pose.bAlive) continue;
		float T; bool bH;
		if (UOPLagCompComponent::TestPose(Pose, Start, End, T, bH) && T * OPShotRange < R.Dist)
		{ R.Dist = T * OPShotRange; R.Kind = EOPHit::Player; R.Victim = V; R.bHead = bH; R.Pose = Pose; }
	}
	R.Point = Start + Dir * R.Dist;
	return R;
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
	DOREPLIFETIME_CONDITION(UOPWeaponComponent, Slot, COND_SkipOwner);   // the owner predicts it; forced changes come in Forced
	DOREPLIFETIME_CONDITION(UOPWeaponComponent, Forced, COND_OwnerOnly);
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

FVector2D UOPWeaponComponent::GetRecoilOffset() const
{
	const EOPWeaponId C = GetCurrent();
	return (C == EOPWeaponId::None || !GetWorld()) ? FVector2D::ZeroVector : OPRecoilView(OPWeapon(C), RecoilPeak, GetWorld()->GetTimeSeconds() - LastShotTime);
}

float UOPWeaponComponent::GetRecoilIndex() const
{
	const EOPWeaponId C = GetCurrent();
	return (C == EOPWeaponId::None || !GetWorld()) ? 0.f : OPRecoilIndex(OPWeapon(C), RecoilPeak, GetWorld()->GetTimeSeconds() - LastShotTime);
}

float UOPWeaponComponent::GetSpread() const
{
	return ComputeSpread(GetCurrent(), bScoped, GetRecoilIndex());
}

// ---- input

void UOPWeaponComponent::SetTrigger(bool bDown)
{
	bTrigger = bDown;
	if (bDown) bSemiReady = bClick = true;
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
	RecoilPeak = 0;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Draw = (S == EOPSlot::Primary) ? 0.4 : 0.25;
	// the next shot waits for both the draw and the cooldown this weapon still has from its last shot
	DrawUntil = Now + Draw;
	bSemiReady = bClick = false;
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		SvDrawUntil = Now + Draw;
		SvRecoilPeak = 0;
	}
}

void UOPWeaponComponent::ResetCooldown(EOPSlot S)
{
	const int32 I = (int32)S;
	NextFire[I] = 0; SvTokens[I] = 2; SvTokenTime[I] = 0;
	if (S == EOPSlot::Primary) ++Forced.NewPrimary;
	else if (S == EOPSlot::Pistol) ++Forced.NewPistol;
}

void UOPWeaponComponent::ForceSlot(EOPSlot S)
{
	ApplySlot(S);
	++Forced.Serial;
	Forced.Slot = S;
}

void UOPWeaponComponent::OnRep_Forced(const FOPForcedSlot& Old)
{
	if (Forced.NewPrimary != Old.NewPrimary) NextFire[(int32)EOPSlot::Primary] = 0;
	if (Forced.NewPistol != Old.NewPistol) NextFire[(int32)EOPSlot::Pistol] = 0;
	if (Forced.Serial == Old.Serial) return;
	ApplySlot(Forced.Slot);   // scope, reload, recoil and draw start over, as on the server
	OnRep_Ammo();
	// a switch of our own may still be on the way to the server and would undo the forced one there: say what we hold now
	ServerSelectSlot(Forced.Slot);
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

void UOPWeaponComponent::OnOwnerDied()
{
	bScoped = false;
	bReloading = false;
	bTrigger = bSemiReady = bClick = false;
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
	for (int32 i = 0; i < NumSlots; ++i) ResetCooldown((EOPSlot)i);
	FillAmmo(0, EOPWeaponId::None);
	FillAmmo(1, EOPWeaponId::Pistol);
	ForceSlot(EOPSlot::Pistol);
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
		ResetCooldown(EOPSlot::Pistol);
		if (Slot == EOPSlot::Pistol) ForceSlot(EOPSlot::Pistol);
		break;
	case EOPItem::SMG: case EOPItem::QuietRifle: case EOPItem::HeavyRifle: case EOPItem::Sniper:
		if (Primary == (EOPWeaponId)(uint8)Item) return false; // already held: no second charge
		Primary = (EOPWeaponId)(uint8)Item;
		FillAmmo(0, Primary);
		ResetCooldown(EOPSlot::Primary);
		ForceSlot(EOPSlot::Primary);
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
	if (C->bUsing && GS && GS->UsePlayer && GS->UsePlayer == C->GetPlayerState()) return;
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
	ForceSlot(Primary != EOPWeaponId::None ? EOPSlot::Primary : EOPSlot::Pistol);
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
	C->StepCameraEase(DeltaTime);

	const bool bAlive = C->IsAlive();
	const EOPWeaponId Cur = GetCurrent();
	const FOPWeaponStats& St = OPWeapon(Cur == EOPWeaponId::None ? EOPWeaponId::Pistol : Cur);
	const double Interval = 60.0 / FMath::Max(1.f, St.RPM);

	const FVector2D Off = bAlive ? GetRecoilOffset() : FVector2D::ZeroVector;
	C->SetViewPunch(Off);

	const bool bClicked = bClick;   // a press and release inside one frame still fires once
	bClick = false;
	if (!bAlive || !(bTrigger || bClicked)) return;
	if (C->GetOPMove() && C->GetOPMove()->bUseHold) return;   // planting or defusing: no shooting or throwing
	const AOPGameState* GS = W->GetGameState<AOPGameState>();
	if (GS && !GS->CanShoot()) return;

	if (Cur == EOPWeaponId::None)
	{
		if (bSemiReady && Now >= FMath::Max(NextFire[(int32)Slot], DrawUntil))
		{
			bSemiReady = false;
			NextFire[(int32)Slot] = Now + 0.4;
			UseUtilityLocal();
		}
		return;
	}

	for (int32 n = 0; n < 4; ++n)
	{
		const double Ready = FMath::Max(NextFire[(int32)Slot], DrawUntil);
		if (!(bTrigger || (bClicked && n == 0)) || bReloading || Now < Ready) break;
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
		NextFire[(int32)Slot] = (Ready > Now - DeltaTime) ? Ready + Interval : Now + Interval;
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
	const FVector2D Off = OPRecoilView(St, RecoilPeak, Now - LastShotTime);
	const float Index = OPRecoilIndex(St, RecoilPeak, Now - LastShotTime);
	const FRotator Aim = OPQuantAim(FRotator(Ctrl.Pitch + Off.Y, Ctrl.Yaw + Off.X, 0.f));
	// players shoot from the camera as drawn (it eases over a crouch), bots from the eye
	FVector Origin = C->IsPlayerControlled() ? C->GetViewEye() : C->GetEye();
	Origin = FVector(FMath::RoundToDouble(Origin.X * 100.0), FMath::RoundToDouble(Origin.Y * 100.0), FMath::RoundToDouble(Origin.Z * 100.0)) / 100.0;

	if (!C->HasAuthority()) AmmoMag[Idx] = FMath::Max<int16>(0, AmmoMag[Idx] - 1);

	// predicted tracer, impact, flash and shell in the same frame as the click (nothing waits for the server). The direction and the
	// trace are the server's: same seed, this machine's own spread. What can still differ: speed, recoil recovery and wall state as
	// the server sees them, and where the enemies were.
	const double RenderT = UOPLagCompComponent::GetShotTime(W);
	const float Spread = ComputeSpread(Cur, bScoped, Index);
	const FVector Dir = OPShotDir(C, Aim, Spread, ShotCounter);
	const FOPShotHit Hit = OPTraceShot(C, Origin, Dir, RenderT, [](const AOPCharacter* V, FOPHitPose& P) { return OPDrawnPose(V, P); });
	{
		const bool bMine = OPIsLocalPlayerPawn(C);
		SpawnTracer(Origin + Aim.RotateVector(FVector(40.f, 12.f, -10.f)), Hit.Point, bMine);
		if (Hit.Kind == EOPHit::World || Hit.Kind == EOPHit::Wall) OPFx::Impact(W, Hit.Point, Hit.Normal, Hit.Surface, Cur); // body hits come from the server
		if (bMine && Cur != EOPWeaponId::Sniper)
		{
			const FRotator CR = C->GetControlRotation();
			OPFx::Shell(W, Origin, FRotationMatrix(CR).GetScaledAxis(EAxis::Y), FRotationMatrix(CR).GetScaledAxis(EAxis::Z), FRotationMatrix(CR).GetScaledAxis(EAxis::X));
		}
	}

	RecoilPeak = FMath::Min(Index + 1.f, (float)FMath::Max(0, St.Recoil.Num() - 1));
	LastShotTime = Now;
	C->SetViewPunch(RecoilAt(St, RecoilPeak));   // the kick shows this frame, not on the next tick

	// predicted shot sound; others hear it in MulticastTracer
	if (OPIsLocalPlayerPawn(C)) OPPlaySound2D(this, OPShotSound(Cur));
	else OPPlaySound(this, OPShotSound(Cur), Origin);

#if !UE_BUILD_SHIPPING
	if (OPNetLogOn() && Cast<APlayerController>(C->GetController()))
	{
		const bool bBody = Hit.Kind == EOPHit::Player;
		const FString WorldName = Hit.Kind == EOPHit::World ? FString::Printf(TEXT("%s@%.0f,%.0f,%.0f"), *GetNameSafe(Hit.World.GetComponent()), Hit.Point.X, Hit.Point.Y, Hit.Point.Z)
			: (Hit.Kind == EOPHit::Wall ? GetNameSafe(Hit.Wall) : FString(TEXT("-")));
		const FString VPose = bBody ? FString::Printf(TEXT("%.0f,%.0f,%.0f,y%.0f,h%.0f,p%.0f,s%.0f"), Hit.Pose.Location.X, Hit.Pose.Location.Y, Hit.Pose.Location.Z, Hit.Pose.Yaw, Hit.Pose.HalfHeight, Hit.Pose.Pitch, Hit.Pose.Speed) : FString();
		UE_LOG(LogTemp, Display, TEXT("OPNET cspd n=%u spd=%.1f crouch=%d spread=%.2f dir=%.2f,%.2f"), (uint32)ShotCounter, C->GetVelocity().Size2D(), C->bIsCrouched ? 1 : 0, Spread, Dir.Rotation().Pitch, Dir.Rotation().Yaw);
		UE_LOG(LogTemp, Display, TEXT("OPNET shot n=%u clientHit=%d head=%d victim=%s dist=%.0f block=%s renderT=%.3f offset=%.3f gsServerT=%.3f now=%.3f org=%.1f,%.1f,%.1f aim=%.2f,%.2f vpose=%s"), (uint32)ShotCounter, bBody ? 1 : 0, Hit.bHead ? 1 : 0, *GetNameSafe(Hit.Victim), Hit.Dist,
			*WorldName, RenderT, UOPLagCompComponent::DebugOffset(W), W->GetGameState() ? W->GetGameState()->GetServerWorldTimeSeconds() : 0.0, Now, Origin.X, Origin.Y, Origin.Z, Aim.Pitch, Aim.Yaw, *VPose);
	}
#endif
	// the move that stopped or turned us may still wait for its send slot: send it first, or the server works out the spread from the
	// speed we had before it (measured after a counter-strafe: median 21 cm/s, up to 57)
	if (!C->HasAuthority()) C->GetCharacterMovement()->FlushServerMoves();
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
	const bool bLogShot = OPNetLogOn() && C->IsPlayerControlled();
	const double RewindMs = FMath::IsFinite(Time) ? (Now - Time) * 1000.0 : -1.0;
#define OPREJECT(Why) do { if (bLogShot) UE_LOG(LogTemp, Display, TEXT("OPNET server n=%u hit=0 reject=%s rewindMs=%.1f"), (uint32)Counter, TEXT(Why), RewindMs); } while (0)
#else
#define OPREJECT(Why)
#endif

	const AOPGameState* GS = W->GetGameState<AOPGameState>();
	const EOPWeaponId Id = GetCurrent();
	if (C->bUsing && GS && GS->UsePlayer && GS->UsePlayer == C->GetPlayerState()) { OPREJECT("using"); SyncAmmoNet(); return; }
	// the client fires in the tick its reload ends, so that shot can arrive just before this machine's own reload finishes
	if (bReloading && ReloadEnd - Now < 0.1) FinishReload();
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
	// one bucket per slot, so switching away and back does not refill it
	double& Tokens = SvTokens[(int32)Slot];
	double& TokenTime = SvTokenTime[(int32)Slot];
	Tokens = FMath::Min(1.0 + FMath::Min(3.0, 0.25 / Interval), Tokens + FMath::Max(0.0, Now - TokenTime) / Interval); // lag jitter delivers shots in bursts: allow 0.25 s of debt
	TokenTime = Now;
	if (Tokens < 0.9) { OPREJECT("rate"); SyncAmmoNet(); return; }
	Tokens -= 1.0;

	AmmoMag[Idx] -= 1;

	// server-side recoil index for spread
	const float SvIndex = OPRecoilIndex(St, SvRecoilPeak, Now - SvLastShot);
	C->bProtected = false;   // whoever shoots can be shot
	AOPBotController::NotifyShot(C, Id, C->GetEye());
	FOPBotStats::OnShot(C);
	const float Spread = ComputeSpread(Id, bScoped, SvIndex);
	SvRecoilPeak = FMath::Min(SvIndex + 1.f, 30.f);
	SvLastShot = Now;
	SyncAmmoNet();

	// validate input
	FVector Start = Origin;
	const FVector Eye = C->GetEye();
	if (Start.ContainsNaN() || FVector::DistSquared(Start, Eye) > 120.0 * 120.0) Start = Eye;
	if (Aim.ContainsNaN()) Aim = C->GetControlRotation();
	if (!FMath::IsFinite(Time)) Time = Now;
	Time = FMath::Clamp(Time, Now - UOPLagCompComponent::MaxRewind, Now);

	const FVector Dir = OPShotDir(C, Aim, Spread, Counter);
	const EOPTeam MyTeam = C->GetTeam();
	// the listen host aims at what his screen shows: remote humans are drawn interpolated there, a little behind their capsules
	const bool bOwnScreen = C->IsPlayerControlled() && C->IsLocallyControlled();
	const FOPShotHit Hit = OPTraceShot(C, Start, Dir, Time, [Time, bOwnScreen](const AOPCharacter* V, FOPHitPose& P)
	{
		if (!V->LagComp) return false;
		if (bOwnScreen && V->LagComp->IsDrawnBehind()) return OPDrawnPose(V, P);
		return V->LagComp->GetPoseAt(Time, P);
	});
#if !UE_BUILD_SHIPPING
	if (bLogShot)
	{
		FString SvPoses;
		for (TActorIterator<AOPCharacter> It2(W); It2; ++It2)
		{
			AOPCharacter* V2 = *It2; FOPHitPose P2;
			if (V2 == C) continue;
			if (!V2->IsAlive() || !V2->LagComp || OPSameSide(C->GetPlayerState(), V2->GetPlayerState()) || !V2->LagComp->GetPoseAt(Time, P2))
			{ SvPoses += FString::Printf(TEXT(" %s=SKIP(alive%d,team%d/%d,hp%d@%.0f,%.0f,%.0f)"), *V2->GetName(), V2->IsAlive() ? 1 : 0, (int32)V2->GetTeam(), (int32)MyTeam, V2->Health, V2->GetActorLocation().X, V2->GetActorLocation().Y, V2->GetActorLocation().Z); continue; }
			const FOPHitShapes Sh2 = FOPHitShapes::MakeFromPose(P2);
			const FVector HC = P2.Location + FRotator(0.f, P2.Yaw, 0.f).RotateVector(Sh2.HeadCenter);
			SvPoses += FString::Printf(TEXT(" %s=%.1f,%.1f,%.1f,y%.1f,h%.0f,p%.0f,s%.0f,c%.1f/%.1f/%.1f"), *V2->GetName(), P2.Location.X, P2.Location.Y, P2.Location.Z, P2.Yaw, P2.HalfHeight, P2.Pitch, P2.Speed, HC.X, HC.Y, HC.Z);
		}
		const FString SvBlock = Hit.Kind == EOPHit::World ? FString::Printf(TEXT("%s@%.0f,%.0f,%.0f"), *GetNameSafe(Hit.World.GetComponent()), Hit.Point.X, Hit.Point.Y, Hit.Point.Z)
			: (Hit.Kind == EOPHit::Wall ? GetNameSafe(Hit.Wall) : FString(TEXT("-")));
		UE_LOG(LogTemp, Display, TEXT("OPNET sspd n=%u spd=%.1f crouch=%d spread=%.2f dir=%.2f,%.2f"), (uint32)Counter, C->GetVelocity().Size2D(), C->bIsCrouched ? 1 : 0, Spread, Dir.Rotation().Pitch, Dir.Rotation().Yaw);
		UE_LOG(LogTemp, Display, TEXT("OPNET server n=%u hit=%d head=%d kind=%d victim=%s rewindMs=%.1f dist=%.0f block=%s time=%.3f now=%.3f org=%.1f,%.1f,%.1f aim=%.2f,%.2f poses=%s"), (uint32)Counter, Hit.Kind == EOPHit::Player ? 1 : 0, Hit.bHead ? 1 : 0, (int32)Hit.Kind, *GetNameSafe(Hit.Victim), RewindMs, Hit.Dist, *SvBlock, Time, Now, Start.X, Start.Y, Start.Z, Aim.Pitch, Aim.Yaw, *SvPoses);
	}
#endif
	if (Hit.Kind == EOPHit::Player)
	{
		const bool bSafe = Hit.Victim->bProtected;
		const float Dmg = Hit.bHead ? St.HeadDamage : St.BodyDamage;
		Hit.Victim->ServerDamage(Dmg, C->GetController(), Id, Hit.bHead);
		if (!bSafe) ClientHitConfirm(!Hit.Victim->IsAlive() ? (Hit.bHead ? 3 : 2) : (Hit.bHead ? 1 : 0));
	}
	else if (Hit.Kind == EOPHit::Wall)
	{
		const float R = (Id == EOPWeaponId::Sniper) ? 22.f : ((Id == EOPWeaponId::QuietRifle || Id == EOPWeaponId::HeavyRifle) ? 14.f : 10.f);
		Hit.Wall->ServerBreak(Hit.Point, R);
	}

	uint8 Info = 0;
	if (Hit.Kind == EOPHit::Player) Info = Hit.bHead ? 3 : 2;
	else if (Hit.Kind != EOPHit::None) Info = 1 | ((uint8)Hit.Surface << 4);
	MulticastTracer(FVector_NetQuantize(Start + Aim.RotateVector(FVector(40.f, 12.f, -10.f))), FVector_NetQuantize(Hit.Point), Info, FVector_NetQuantizeNormal(Hit.Normal.GetSafeNormal()));
}
#undef OPREJECT
