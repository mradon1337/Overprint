#include "OPFx.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "OPVisuals.h"
#include "OPSettings.h"
#include "OPBreakable.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Parse.h"

namespace OPFxImpl
{
	// kinds understood by M_Fx
	enum EKind { Puff = 0, Star = 1, Spark = 2, Trace = 3, Ring = 4, Mark = 5, Glow = 6, Chip = 7, Dust = 8, Column = 9 };

	struct FPool { TWeakObjectPtr<UInstancedStaticMeshComponent> C; int32 N = 0, Cur = 0; };
	struct FShake { FVector Pos; double T0; float Str, Rad; };
	struct FOPFxState
	{
		TWeakObjectPtr<AActor> Actor;
		TWeakObjectPtr<const UWorld> World;
		FPool Sprites, Marks, Tracers;
		TArray<FVector> MarkPos;
		uint32 Spawned = 0;
		TArray<FShake> Shakes;
	};
	FOPFxState GSt;
	constexpr int32 kSprites = 512, kMarks = 200, kTracers = 64;
	constexpr int32 kFloats = 16;

	FPool MakePool(AActor* A, USceneComponent* Root, int32 N, UMaterialInterface* Mat, int32 Prio)
	{
		FPool P; P.N = N;
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(A);
		C->SetStaticMesh(OPCube());
		if (Mat) C->SetMaterial(0, Mat);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->bDisableCollision = true;
		C->SetReceivesDecals(false);
		C->bAffectDistanceFieldLighting = false;
		C->SetTranslucentSortPriority(Prio);
		C->SetNumCustomDataFloats(kFloats);
		C->SetupAttachment(Root);
		C->RegisterComponent();
		TArray<FTransform> X; X.Init(FTransform(FQuat::Identity, FVector(0, 0, -200000.0), FVector(0.01f)), N);
		C->AddInstances(X, false, true, false);
		P.C = C;
		return P;
	}

	UMaterialInterface* LoadMat(const TCHAR* Path)
	{
		return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	FOPFxState* Get(const UWorld* W, bool bCreate = true)
	{
		if (!W || !W->IsGameWorld() || W->GetNetMode() == NM_DedicatedServer) return nullptr;
		if (GSt.Actor.IsValid() && GSt.World.Get() == W && GSt.Sprites.C.IsValid()) return &GSt;
		if (!bCreate) return nullptr;
		GSt = FOPFxState();
		UWorld* MW = const_cast<UWorld*>(W);
		FActorSpawnParameters SP; SP.ObjectFlags |= RF_Transient;
		AActor* A = MW->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
		if (!A) return nullptr;
		USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Root"));
		A->SetRootComponent(Root);
		Root->RegisterComponent();
		UMaterialInterface* M = LoadMat(TEXT("/Game/Materials/M_Fx.M_Fx"));
		if (!M) { A->Destroy(); return nullptr; }
		GSt.Actor = A; GSt.World = W;
		GSt.Marks = MakePool(A, Root, kMarks, M, -2);
		GSt.Sprites = MakePool(A, Root, kSprites, M, 0);
		GSt.Tracers = MakePool(A, Root, kTracers, M, 1);
		GSt.MarkPos.Init(FVector(0, 0, -1e9), kMarks);
		return &GSt;
	}

	FVector CamPos(const UWorld* W)
	{
		const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		return (PC && PC->PlayerCameraManager) ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	}

	float Cosm() { return OPDebrisScale(); }
	int32 Cnt(float N) { return FMath::FloorToInt(N * Cosm() + FMath::FRand()); }

	/** One effect instance. Extent = half size of the bounds used for culling (cm). */
	int32 Emit(FOPFxState& S, FPool& P, const UWorld* W, float Kind, float Life, const FVector& O, const FVector& V, float Size, float Par, const FLinearColor& Col, float Alpha, float Extent = -1.f, const FVector* BoundsCenter = nullptr)
	{
		UInstancedStaticMeshComponent* C = P.C.Get();
		if (!C) return -1;
		if (Extent < 0.f) Extent = Size * 2.f + V.Size() * Life * 1.1f + 0.5f * FMath::Abs(Par) * Life * Life;
		Extent = FMath::Clamp(Extent, 8.f, 9000.f);
		const int32 I = P.Cur; P.Cur = (P.Cur + 1) % P.N;
		const FLinearColor L = OPLinear(Col);
		const float D[kFloats] = { (float)W->GetTimeSeconds(), Life, Kind, FMath::FRand(), (float)O.X, (float)O.Y, (float)O.Z, (float)V.X, (float)V.Y, (float)V.Z, Size, Par, L.R, L.G, L.B, Alpha };
		C->UpdateInstanceTransform(I, FTransform(FQuat::Identity, BoundsCenter ? *BoundsCenter : O, FVector(Extent / 50.f)), true, false, true);
		C->SetCustomData(I, MakeArrayView(D, kFloats), false);
		C->MarkRenderInstancesDirty();
		++S.Spawned;
		return I;
	}
	int32 Spr(FOPFxState& S, const UWorld* W, float Kind, float Life, const FVector& O, const FVector& V, float Size, float Par, const FLinearColor& Col, float Alpha, float Extent = -1.f)
	{ return Emit(S, S.Sprites, W, Kind, Life, O, V, Size, Par, Col, Alpha, Extent); }

	FVector RandDir() { return FMath::VRand(); }
	FVector Cone(const FVector& Axis, float Spread) { return FMath::VRandCone(Axis, Spread); }

	struct FSurf { FLinearColor Puff, Chip, Mark; bool bSparks; int32 Chips; float PuffA; };
	const FSurf& Surf(EOPSurface S)
	{
		static const FSurf T[(int32)EOPSurface::MAX] = {
			{ FLinearColor(0.93f, 0.88f, 0.76f), FLinearColor(0.95f, 0.90f, 0.78f), FLinearColor(0.16f, 0.14f, 0.12f), false, 3, 0.75f },  // plaster
			{ FLinearColor(0.74f, 0.74f, 0.72f), FLinearColor(0.80f, 0.79f, 0.76f), FLinearColor(0.13f, 0.13f, 0.14f), true, 3, 0.7f },   // stone
			{ FLinearColor(0.90f, 0.92f, 0.90f), FLinearColor(0.98f, 0.98f, 0.95f), FLinearColor(0.20f, 0.22f, 0.22f), false, 4, 0.6f },  // tile
			{ FLinearColor(0.86f, 0.64f, 0.38f), FLinearColor(0.92f, 0.68f, 0.34f), FLinearColor(0.10f, 0.07f, 0.04f), false, 5, 0.55f }, // wood
			{ FLinearColor(0.72f, 0.74f, 0.78f), FLinearColor(0.85f, 0.86f, 0.9f), FLinearColor(0.07f, 0.08f, 0.10f), true, 1, 0.45f },   // metal
			{ FLinearColor(0.84f, 0.80f, 0.74f), FLinearColor(0.9f, 0.86f, 0.8f), FLinearColor(0.20f, 0.18f, 0.16f), false, 0, 0.7f },    // cloth
			{ FLinearColor(0.80f, 0.70f, 0.52f), FLinearColor(0.72f, 0.62f, 0.46f), FLinearColor(0.20f, 0.17f, 0.12f), false, 3, 0.85f }, // ground
			{ FLinearColor(0.82f, 0.96f, 0.96f), FLinearColor(0.88f, 0.98f, 0.98f), FLinearColor(0.15f, 0.2f, 0.2f), false, 6, 0.4f },    // glass
		};
		return T[FMath::Clamp((int32)S, 0, (int32)EOPSurface::MAX - 1)];
	}
	float WeaponScale(EOPWeaponId W)
	{
		switch (W) { case EOPWeaponId::Pistol: return 0.7f; case EOPWeaponId::SMG: return 0.8f; case EOPWeaponId::HeavyPistol: return 1.f; case EOPWeaponId::QuietRifle: return 1.f;
		case EOPWeaponId::HeavyRifle: return 1.15f; case EOPWeaponId::Sniper: return 1.7f; default: return 1.f; }
	}
}
using namespace OPFxImpl;

namespace OPFx
{
	EOPSurface SurfaceOf(const FHitResult& H)
	{
		if (Cast<AOPBreakable>(H.GetActor())) return EOPSurface::Wood;
		EOPSurface R = EOPSurface::Plaster;
		if (const UPrimitiveComponent* C = H.GetComponent())
		{
			const UMaterialInterface* M = C->GetMaterial(FMath::Max<int32>(0, (int32)H.ElementIndex));
			if (const UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(M))
			{
				switch (FMath::RoundToInt(const_cast<UMaterialInstanceDynamic*>(D)->K2_GetScalarParameterValue(TEXT("Style"))))
				{
				case 1: R = EOPSurface::Stone; break;
				case 2: R = EOPSurface::Tile; break;
				case 3: case 6: R = EOPSurface::Wood; break;
				case 4: R = EOPSurface::Metal; break;
				case 5: R = EOPSurface::Cloth; break;
				case 8: R = EOPSurface::Glass; break;
				default: break;
				}
			}
		}
		if (H.ImpactNormal.Z > 0.7f && (R == EOPSurface::Plaster || R == EOPSurface::Stone)) R = EOPSurface::Ground;
		return R;
	}

	void Tracer(const UWorld* W, const FVector& Start, const FVector& End, bool bOwn, EOPWeaponId Weapon)
	{
		FOPFxState* S = Get(W); if (!S) return;
		const FVector D = End - Start; const float Len = D.Size();
		if (Len < 30.f) return;
		const float Spd = Weapon == EOPWeaponId::Sniper ? 22000.f : 15000.f;
		float Hw = bOwn ? 0.32f : 0.75f, A = bOwn ? 0.45f : 0.95f;
		if (Weapon == EOPWeaponId::Sniper) { Hw *= 1.7f; A = FMath::Min(1.f, A * 1.1f); }
		if (Weapon == EOPWeaponId::QuietRifle) { A *= 0.6f; Hw *= 0.8f; }
		const FVector Mid = Start + D * 0.5f;
		Emit(*S, S->Tracers, W, Trace, (Len + 260.f) / Spd, Start, D / Len * Spd, Hw, Len, FLinearColor(1.f, 0.82f, 0.42f), A, Len * 0.5f + 300.f, &Mid);
	}

	void Impact(const UWorld* W, const FVector& P, const FVector& N, EOPSurface Su, EOPWeaponId Weapon)
	{
		FOPFxState* S = Get(W); if (!S) return;
		const FSurf& F = Surf(Su);
		const float Dist = FVector::Dist(CamPos(W), P);
		const float Sc = WeaponScale(Weapon) * FMath::Clamp(1.f + Dist / 1000.f, 1.f, 3.5f);   // far impacts stay readable
		const float Lod = Dist > 3500.f ? 0.f : (Dist > 1400.f ? 0.5f : 1.f);
		// bullet mark (pool of 200, oldest replaced, aligned to the surface; 0.6 cm off to avoid z-fighting)
		{
			const int32 I = Emit(*S, S->Marks, W, Mark, 40.f, P + N * 0.6f, N, 4.2f * Sc, 0.f, F.Mark, 0.95f, 12.f);
			if (I >= 0) S->MarkPos[I] = P;
		}
		// painted puff
		Spr(*S, W, Star, 0.06f, P + N * 2.5f, FVector::ZeroVector, 6.5f * Sc, 0.f, FLinearColor(1.f, 0.88f, 0.5f), 0.9f);
		Spr(*S, W, Puff, 0.5f, P + N * 3.f, N * 60.f + RandDir() * 16.f, 14.f * Sc, -35.f, F.Puff, F.PuffA);
		if (Lod <= 0.f) return;
		const int32 NC = Cnt(F.Chips * Sc * Lod + 0.5f);
		for (int32 i = 0; i < NC; ++i)
			Spr(*S, W, Chip, FMath::FRandRange(0.4f, 0.7f), P + N * 2.f, Cone(N, 1.0f) * FMath::FRandRange(160.f, 380.f), FMath::FRandRange(1.2f, 2.2f), 980.f, F.Chip, 1.f);
		if (F.bSparks)
		{
			const int32 NS = Cnt(4.f * Lod + 0.5f);
			for (int32 i = 0; i < NS; ++i)
				Spr(*S, W, Spark, FMath::FRandRange(0.12f, 0.22f), P + N * 1.f, Cone(N, 1.2f) * FMath::FRandRange(380.f, 800.f), 0.55f, 800.f, FLinearColor(1.f, 0.85f, 0.45f), 1.f);
			Spr(*S, W, Glow, 0.07f, P + N * 2.f, FVector::ZeroVector, 6.f * Sc, 0.f, FLinearColor(1.f, 0.9f, 0.6f), 0.9f);
		}
	}

	void BodyHit(const UWorld* W, const FVector& P, const FVector& Dir, bool bHead)
	{
		FOPFxState* S = Get(W); if (!S) return;
		const FLinearColor Hot = bHead ? FLinearColor(0.55f, 1.f, 0.92f) : FLinearColor(1.f, 0.85f, 0.42f);
		const float Sz = bHead ? 20.f : 13.f;
		Spr(*S, W, Star, 0.13f, P, FVector::ZeroVector, Sz, 0.f, Hot, 1.f);
		Spr(*S, W, Glow, 0.10f, P, FVector::ZeroVector, Sz * 1.3f, 0.f, FMath::Lerp(FLinearColor(1.f, 0.97f, 0.9f), Hot, 0.65f), 0.7f);
		Spr(*S, W, Ring, 0.2f, P, -Dir.GetSafeNormal(), Sz * 1.6f, 0.16f, bHead ? FLinearColor(0.5f, 1.f, 0.9f) : FLinearColor(1.f, 0.92f, 0.7f), 0.8f);
		const int32 NS = Cnt(bHead ? 9.f : 6.f) + 2;
		for (int32 i = 0; i < NS; ++i)
			Spr(*S, W, Spark, FMath::FRandRange(0.15f, 0.26f), P, (Cone(-Dir.GetSafeNormal(), 1.3f) * FMath::FRandRange(250.f, 560.f)), 0.8f, 600.f, i % 3 == 0 ? FLinearColor(1.f, 1.f, 0.95f) : Hot, 1.f);
	}

	void Shell(const UWorld* W, const FVector& C, const FVector& R, const FVector& U, const FVector& F)
	{
		FOPFxState* S = Get(W); if (!S) return;
		Spr(*S, W, Chip, 0.55f, C + F * 26.f + R * 13.f - U * 8.f, R * FMath::FRandRange(110.f, 170.f) + U * FMath::FRandRange(70.f, 130.f) - F * 20.f, 0.5f, 980.f, FLinearColor(0.96f, 0.76f, 0.3f), 1.f);
	}

	void MuzzleGlow(const UWorld* W, const FVector& P, bool bOwn)
	{
		if (!W || !W->IsGameWorld() || W->GetNetMode() == NM_DedicatedServer) return;
		static TWeakObjectPtr<UMaterialParameterCollection> Mpc;
		if (!Mpc.IsValid()) Mpc = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Light/MPC_OPLight.MPC_OPLight"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mpc.IsValid()) return;
		static double OwnUntil = 0.0; const double Now = W->GetTimeSeconds();
		if (bOwn) OwnUntil = Now + 0.07; else if (Now < OwnUntil && OwnUntil - Now <= 0.07) return;   // one glow: the own gun goes first
		if (UMaterialParameterCollectionInstance* I = const_cast<UWorld*>(W)->GetParameterCollectionInstance(Mpc.Get()))
			I->SetVectorParameterValue(TEXT("Muzzle"), FLinearColor(P.X, P.Y, P.Z, (float)Now));
	}

	void FlashPop(const UWorld* W, const FVector& At)
	{
		FOPFxState* S = Get(W); if (!S) return;
		// the big sprites must not be cut off by the floor: keep their centre high enough above it
		FVector P = At; FHitResult Floor;
		if (W->LineTraceSingleByChannel(Floor, At + FVector(0, 0, 5.f), At - FVector(0, 0, 240.f), ECC_Visibility)) P.Z = FMath::Max(P.Z, Floor.ImpactPoint.Z + 240.f);
		Spr(*S, W, Glow, 0.20f, P, FVector::ZeroVector, 420.f, 0.f, FLinearColor(1.f, 1.f, 0.97f), 1.f);
		Spr(*S, W, Star, 0.26f, P, FVector::ZeroVector, 520.f, 0.f, FLinearColor(1.f, 0.97f, 0.8f), 1.f);
		Spr(*S, W, Ring, 0.34f, P, FVector(0, 0, 1), 520.f, 0.14f, FLinearColor(1.f, 1.f, 0.95f), 0.9f);
		const int32 NS = Cnt(14.f) + 4;
		for (int32 i = 0; i < NS; ++i) Spr(*S, W, Spark, 0.28f, P, RandDir() * FMath::FRandRange(500.f, 1100.f), 1.2f, 0.f, FLinearColor(1.f, 0.98f, 0.85f), 1.f);
	}

	void SmokePop(const UWorld* W, const FVector& P)
	{
		FOPFxState* S = Get(W); if (!S) return;
		Spr(*S, W, Glow, 0.12f, P + FVector(0, 0, 40), FVector::ZeroVector, 90.f, 0.f, FLinearColor(1.f, 0.97f, 0.88f), 0.8f);
		const int32 N = Cnt(8.f) + 3;
		for (int32 i = 0; i < N; ++i)
		{
			FVector D = RandDir(); D.Z = FMath::Abs(D.Z) * 0.5f;
			Spr(*S, W, Puff, 0.7f, P + FVector(0, 0, 30), D * 420.f, 70.f, -10.f, FLinearColor(0.82f, 0.85f, 0.84f), 0.7f);
		}
	}

	void BombBlast(const UWorld* W, const FVector& P)
	{
		FOPFxState* S = Get(W); if (!S) return;
		const FVector G = P + FVector(0, 0, 8);
		Spr(*S, W, Glow, 0.35f, P + FVector(0, 0, 120), FVector::ZeroVector, 1000.f, 0.f, FLinearColor(1.f, 0.96f, 0.75f), 1.f);
		Spr(*S, W, Star, 0.38f, P + FVector(0, 0, 130), FVector::ZeroVector, 800.f, 0.f, FLinearColor(1.f, 0.78f, 0.3f), 1.f);
		Spr(*S, W, Ring, 0.75f, G, FVector(0, 0, 1), 2200.f, 0.12f, FLinearColor(1.f, 0.9f, 0.6f), 0.95f);
		Spr(*S, W, Ring, 0.55f, G + FVector(0, 0, 4), FVector(0, 0, 1), 1500.f, 0.10f, FLinearColor(0.6f, 1.f, 0.92f), 0.8f);
		for (int32 i = 0; i < 7; ++i)   // fire body
		{
			const FVector D = (RandDir() * FVector(1, 1, 0.5f) + FVector(0, 0, 0.7f)).GetSafeNormal();
			Spr(*S, W, Puff, FMath::FRandRange(0.7f, 1.0f), P + FVector(0, 0, 60) + RandDir() * 40.f, D * FMath::FRandRange(250.f, 600.f), FMath::FRandRange(260.f, 420.f), -30.f,
				i % 3 == 0 ? FLinearColor(1.f, 0.85f, 0.4f) : FLinearColor(1.f, 0.62f, 0.22f), 0.95f);
		}
		for (int32 i = 0; i < 9; ++i)   // smoke column
		{
			Spr(*S, W, Column, FMath::FRandRange(3.2f, 4.4f), P + FVector(RandDir().X * 70.f, RandDir().Y * 70.f, 40.f + i * 35.f), FVector(FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(220.f, 420.f)), FMath::FRandRange(260.f, 400.f), -12.f,
				FLinearColor(0.80f, 0.76f, 0.68f), 0.78f, 1600.f);
		}
		const int32 ND = 12 + Cnt(8.f);
		for (int32 i = 0; i < ND; ++i)   // dust wave along the ground
		{
			const float A = (float)i / ND * 6.2832f + FMath::FRand() * 0.3f;
			const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.f);
			Spr(*S, W, Dust, FMath::FRandRange(1.3f, 1.9f), P + Out * 90.f + FVector(0, 0, 30), Out * FMath::FRandRange(900.f, 1400.f), FMath::FRandRange(220.f, 320.f), 0.f, FLinearColor(0.84f, 0.76f, 0.62f), 0.6f, 2000.f);
		}
		const int32 NC = 10 + Cnt(16.f);
		for (int32 i = 0; i < NC; ++i)
			Spr(*S, W, Chip, FMath::FRandRange(0.8f, 1.4f), P + FVector(0, 0, 40), (RandDir() * FVector(1, 1, 0.6f) + FVector(0, 0, 0.9f)) * FMath::FRandRange(400.f, 1300.f), FMath::FRandRange(3.f, 6.f), 980.f,
				i % 2 ? FLinearColor(0.9f, 0.7f, 0.4f) : FLinearColor(0.8f, 0.78f, 0.72f), 1.f);
		AddShake(W, P, 1.f, 4500.f);
	}

	void ChargeBlast(const UWorld* W, const FVector& P, const FVector& N)
	{
		FOPFxState* S = Get(W); if (!S) return;
		Spr(*S, W, Glow, 0.22f, P + N * 20.f, FVector::ZeroVector, 260.f, 0.f, FLinearColor(1.f, 0.95f, 0.7f), 1.f);
		Spr(*S, W, Star, 0.25f, P + N * 25.f, FVector::ZeroVector, 260.f, 0.f, FLinearColor(1.f, 0.75f, 0.3f), 1.f);
		Spr(*S, W, Ring, 0.40f, P + N * 4.f, N, 380.f, 0.14f, FLinearColor(1.f, 0.9f, 0.6f), 0.9f);
		for (int32 i = 0; i < 5; ++i)
			Spr(*S, W, Puff, FMath::FRandRange(0.5f, 0.8f), P + N * 25.f, (Cone(N, 1.1f)) * FMath::FRandRange(120.f, 300.f), FMath::FRandRange(90.f, 150.f), -20.f, FLinearColor(1.f, 0.66f, 0.26f), 0.9f);
		const int32 ND = 6 + Cnt(6.f);
		for (int32 i = 0; i < ND; ++i)
			Spr(*S, W, Dust, FMath::FRandRange(1.0f, 1.5f), P + N * 20.f, Cone(N, 1.3f) * FMath::FRandRange(150.f, 380.f), FMath::FRandRange(80.f, 130.f), -8.f, FLinearColor(0.84f, 0.76f, 0.62f), 0.6f);
		AddShake(W, P, 0.45f, 1500.f);
	}

	void WallBreak(const UWorld* W, const FVector& Center, const FVector& Ext, const FVector& From, EOPSurface Su, int32 Count)
	{
		FOPFxState* S = Get(W); if (!S) return;
		const FSurf& F = Surf(Su);
		const FVector Away = (Center - From).GetSafeNormal();
		const int32 ND = Cnt(FMath::Min(Count, 10) * 1.0f) + 1;
		for (int32 i = 0; i < ND; ++i)
		{
			const FVector Pt = Center + FVector(FMath::FRandRange(-1.f, 1.f) * Ext.X, FMath::FRandRange(-1.f, 1.f) * Ext.Y, FMath::FRandRange(-1.f, 1.f) * Ext.Z);
			Spr(*S, W, Dust, FMath::FRandRange(0.7f, 1.2f), Pt, Away * 70.f + RandDir() * 45.f + FVector(0, 0, 25), FMath::FRandRange(34.f, 60.f), -12.f, F.Puff, 0.75f);
		}
		const int32 NC = Cnt(FMath::Min(Count, 16) * 1.3f);
		for (int32 i = 0; i < NC; ++i)
		{
			const FVector Pt = Center + FVector(FMath::FRandRange(-1.f, 1.f) * Ext.X, FMath::FRandRange(-1.f, 1.f) * Ext.Y, FMath::FRandRange(-1.f, 1.f) * Ext.Z);
			Spr(*S, W, Chip, FMath::FRandRange(0.6f, 1.1f), Pt, Away * FMath::FRandRange(120.f, 320.f) + RandDir() * 160.f + FVector(0, 0, 100), FMath::FRandRange(2.2f, 4.f), 980.f,
				Su == EOPSurface::Wood && (i & 1) ? FLinearColor(0.75f, 0.5f, 0.28f) : F.Chip, 1.f);
		}
	}

	void RemoveMarksIn(const UWorld* W, const FBox& Box)
	{
		FOPFxState* S = Get(W, false); if (!S) return;
		UInstancedStaticMeshComponent* C = S->Marks.C.Get();
		if (!C) return;
		bool bAny = false;
		for (int32 i = 0; i < S->MarkPos.Num(); ++i)
			if (Box.IsInside(S->MarkPos[i]))
			{
				C->SetCustomDataValue(i, 1, 0.f, false);   // life 0: the shader collapses the instance
				S->MarkPos[i] = FVector(0, 0, -1e9);
				bAny = true;
			}
		if (bAny) C->MarkRenderInstancesDirty();
	}

	void BombPulse(const UWorld* W, const FVector& P, float Urgency)
	{
		FOPFxState* S = Get(W); if (!S) return;
		const FLinearColor C = FMath::Lerp(FLinearColor(1.f, 0.72f, 0.22f), FLinearColor(1.f, 0.97f, 0.8f), Urgency);
		Spr(*S, W, Glow, 0.28f, P + FVector(0, 0, 16), FVector::ZeroVector, 34.f + 22.f * Urgency, 0.f, C, 0.85f);
		Spr(*S, W, Ring, 0.55f, P + FVector(0, 0, 3), FVector(0, 0, 1), 110.f + 80.f * Urgency, 0.2f, C, 0.4f);
	}

	void AddShake(const UWorld* W, const FVector& From, float Strength, float Radius)
	{
		if (!W || !OPS().bCamShake || W->GetNetMode() == NM_DedicatedServer) return;
		if (GSt.Shakes.Num() > 6) GSt.Shakes.RemoveAt(0);
		GSt.Shakes.Add({ From, W->GetTimeSeconds(), Strength, Radius });
	}

	FRotator GetShake(const UWorld* W, const FVector& ViewPos)
	{
		if (!W || GSt.Shakes.Num() == 0 || !OPS().bCamShake) return FRotator::ZeroRotator;
		const double Now = W->GetTimeSeconds();
		float P = 0, Y = 0, R = 0;
		for (int32 i = GSt.Shakes.Num() - 1; i >= 0; --i)
		{
			const FShake& K = GSt.Shakes[i];
			const float T = (float)(Now - K.T0);
			if (T > 0.6f) { GSt.Shakes.RemoveAtSwap(i); continue; }
			const float Fall = 1.f - FMath::Clamp((float)FVector::Dist(K.Pos, ViewPos) / K.Rad, 0.f, 1.f);
			const float A = K.Str * Fall * Fall * FMath::Square(1.f - T / 0.6f) * 2.2f;
			P += A * FMath::Sin(T * 61.f + 1.f); Y += A * FMath::Sin(T * 47.f + 2.f); R += A * 0.6f * FMath::Sin(T * 39.f);
		}
		return FRotator(P, Y, R);
	}

	UMaterialInterface* MuzzleMaterial() { static TWeakObjectPtr<UMaterialInterface> M; if (!M.IsValid()) { UMaterialInterface* L = LoadMat(TEXT("/Game/Materials/M_FxMuzzle.M_FxMuzzle")); if (L) { L->AddToRoot(); M = L; } } return M.Get(); }
	UMaterialInterface* SmokeMaterial() { static TWeakObjectPtr<UMaterialInterface> M; if (!M.IsValid()) { UMaterialInterface* L = LoadMat(TEXT("/Game/Materials/M_FxSmoke.M_FxSmoke")); if (L) { L->AddToRoot(); M = L; } } return M.Get(); }

	UMaterialInterface* SmokeFogMaterial() { static TWeakObjectPtr<UMaterialInterface> M; if (!M.IsValid()) { UMaterialInterface* L = LoadMat(TEXT("/Game/Materials/M_FxSmokeFog.M_FxSmokeFog")); if (L) { L->AddToRoot(); M = L; } } return M.Get(); }

	void WarmUp(const UWorld* W, const FVector& Where)
	{
		FOPFxState* S = Get(W); if (!S) return;
		// one instance of every kind with a long life, so the first frame they are drawn builds the (single) pipeline
		for (int32 k = 0; k <= 9; ++k)
			Spr(*S, W, (float)k, 0.6f, Where + FVector(0, (k - 5) * 14.f, 0), k == 5 ? FVector(1, 0, 0) : (k == 3 ? FVector(0, 1, 0) : FVector(0, 0, 1)), 6.f, k == 3 ? 40.f : 0.1f, FLinearColor(1, 1, 1), 0.01f);
		Emit(*S, S->Marks, W, Mark, 0.6f, Where, FVector(1, 0, 0), 3.f, 0.f, FLinearColor(0.1f, 0.1f, 0.1f), 0.01f, 12.f);
		Emit(*S, S->Tracers, W, Trace, 0.6f, Where, FVector(0, 100, 0), 1.f, 100.f, FLinearColor(1, 1, 1), 0.01f, 200.f);
	}

	uint32 SpawnedCount() { return GSt.Spawned; }
}
