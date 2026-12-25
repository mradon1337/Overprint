#include "OPLightContact.h"
#include "OPBreakable.h"
#include "Async/ParallelFor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshResources.h"

namespace
{
	/** Triangles of a mesh. Kit meshes must allow CPU access in a cooked game (Scripts/make_contact_access.py); otherwise the bounds box is used. */
	bool ReadMesh(UStaticMesh* SM, FOPContact::FMesh& Out)
	{
		const FStaticMeshRenderData* RD = SM->GetRenderData();
		if (RD && RD->LODResources.Num())
		{
			const FStaticMeshLODResources& L = RD->LODResources[FMath::Min(1, RD->LODResources.Num() - 1)];
			const FPositionVertexBuffer& V = L.VertexBuffers.PositionVertexBuffer;
			const FIndexArrayView I = L.IndexBuffer.GetArrayView();
			if (V.GetNumVertices() > 0 && V.GetVertexData() && I.Num() > 0)
			{
				Out.Pos.SetNumUninitialized(V.GetNumVertices());
				for (uint32 i = 0; i < V.GetNumVertices(); ++i) Out.Pos[i] = V.VertexPosition(i);
				Out.Idx.SetNumUninitialized(I.Num());
				for (int32 i = 0; i < I.Num(); ++i) Out.Idx[i] = I[i];
				return true;
			}
		}
		const FBox B = SM->GetBoundingBox();
		for (int32 c = 0; c < 8; ++c) Out.Pos.Add(FVector3f((c & 1) ? B.Max.X : B.Min.X, (c & 2) ? B.Max.Y : B.Min.Y, (c & 4) ? B.Max.Z : B.Min.Z));
		static const uint32 Q[36] = { 0,2,3, 0,3,1, 4,5,7, 4,7,6, 0,1,5, 0,5,4, 2,6,7, 2,7,3, 0,4,6, 0,6,2, 1,3,7, 1,7,5 };
		Out.Idx.Append(Q, 36);
		return false;
	}
}

void FOPContact::Gather(UWorld* World, float MinZ, float MaxZ, float HalfX, float HalfY)
{
	const double T0 = FPlatformTime::Seconds();
	Origin = FVector3f(-HalfX - Vox * 0.5f, -HalfY - Vox * 0.5f, FMath::FloorToFloat(MinZ / Vox) * Vox - Vox * 2.5f);
	NX = FMath::CeilToInt(HalfX * 2.f / Vox) & ~1; NY = FMath::CeilToInt(HalfY * 2.f / Vox) & ~1;
	NZ = FMath::Clamp(FMath::CeilToInt((MaxZ - Origin.Z) / Vox), 16, 72) & ~1;
	TMap<UStaticMesh*, int32> Ids; int32 NoCpu = 0, NumInst = 0;
	static const TCHAR* const Skip[] = { TEXT("Leaf"), TEXT("Far"), TEXT("Mote"), TEXT("Bird"), TEXT("Sky"), TEXT("Flash"), TEXT("Fx"), TEXT("Paper"), TEXT("Lamp"), TEXT("Flame"), TEXT("Glow") };
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<APawn>() || It->IsA<AOPBreakable>()) continue;
		TInlineComponentArray<UStaticMeshComponent*> Comps(*It);
		for (UStaticMeshComponent* C : Comps)
		{
			UStaticMesh* SM = C ? C->GetStaticMesh() : nullptr;
			if (!SM || !C->IsRegistered() || !C->IsVisible()) continue;
			const FString Name = SM->GetName();
			if (Name.Contains(TEXT("lantern")) || Name.Contains(TEXT("moth"))) continue;
			if (UMaterialInterface* M = C->GetMaterial(0))
			{
				const FString MN = M->GetName(); bool bSkip = false;
				for (const TCHAR* S : Skip) if (MN.Contains(S, ESearchCase::CaseSensitive)) { bSkip = true; break; }
				if (bSkip) continue;
			}
			const FVector Ext = SM->GetBoundingBox().GetSize();
			FBatch B; B.Mesh = -1;
			auto AddXf = [&](const FTransform& X)
			{
				const FVector S = Ext * X.GetScale3D().GetAbs();
				if (S.GetMax() > 9000.f) return;   // sky dome
				if ((S.X < 4.f) + (S.Y < 4.f) + (S.Z < 4.f) >= 2) return;   // cords
				const FVector P = X.GetLocation();
				if (FMath::Abs(P.X) > HalfX + 600.f || FMath::Abs(P.Y) > HalfY + 600.f || P.Z > MaxZ + 600.f) return;   // skyline and sky lanterns
				B.Xf.Add(X);
			};
			if (UInstancedStaticMeshComponent* I = Cast<UInstancedStaticMeshComponent>(C))
				for (int32 i = 0; i < I->GetInstanceCount(); ++i) { FTransform X; if (I->GetInstanceTransform(i, X, true)) AddXf(X); }
			else AddXf(C->GetComponentTransform());
			if (!B.Xf.Num()) continue;
			if (int32* F = Ids.Find(SM)) B.Mesh = *F;
			else { B.Mesh = Meshes.AddDefaulted(); if (!ReadMesh(SM, Meshes[B.Mesh])) ++NoCpu; Ids.Add(SM, B.Mesh); }
			NumInst += B.Xf.Num();
			Batches.Add(MoveTemp(B));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("OPCONTACT gathered %d meshes (%d without CPU access: box used), %d instances in %.0f ms"), Meshes.Num(), NoCpu, NumInst, (FPlatformTime::Seconds() - T0) * 1000.0);
}

void FOPContact::Rasterize()
{
	const double T0 = FPlatformTime::Seconds();
	Occ.Init(0, (int64)NX * NY * NZ);
	TArray<TPair<int32, int32>> Work;
	for (int32 b = 0; b < Batches.Num(); ++b) for (int32 i = 0; i < Batches[b].Xf.Num(); ++i) Work.Emplace(b, i);
	uint8* O = Occ.GetData();
	const float Inv = 1.f / Vox;
	ParallelFor(Work.Num(), [&](int32 W)   // threads only ever store the same value, so the result does not depend on their order
	{
		const FBatch& B = Batches[Work[W].Key];
		const FMesh& M = Meshes[B.Mesh];
		const FMatrix44f Mx = FMatrix44f(B.Xf[Work[W].Value].ToMatrixWithScale());
		TArray<FVector3f> P; P.SetNumUninitialized(M.Pos.Num());
		for (int32 i = 0; i < M.Pos.Num(); ++i) { const FVector4f T = Mx.TransformPosition(M.Pos[i]); P[i] = (FVector3f(T.X, T.Y, T.Z) - Origin) * Inv; }
		auto Put = [&](const FVector3f& Q)
		{
			const int32 X = FMath::FloorToInt(Q.X), Y = FMath::FloorToInt(Q.Y), Z = FMath::FloorToInt(Q.Z);
			if (X >= 0 && Y >= 0 && Z >= 0 && X < NX && Y < NY && Z < NZ) O[X + NX * (Y + (int64)NY * Z)] = 255;
		};
		for (int32 t = 0; t + 2 < M.Idx.Num(); t += 3)
		{
			const FVector3f A = P[M.Idx[t]], U = P[M.Idx[t + 1]] - A, V = P[M.Idx[t + 2]] - A;
			const float Longest = FMath::Sqrt(FMath::Max3(U.SizeSquared(), V.SizeSquared(), (U - V).SizeSquared()));
			const int32 N = FMath::Clamp(FMath::CeilToInt(Longest / 0.65f), 1, 300);
			const float S = 1.f / N;
			for (int32 i = 0; i <= N; ++i) for (int32 j = 0; i + j <= N; ++j) Put(A + U * (i * S) + V * (j * S));
		}
	});
	// wide level: average of 2x2x2, then two passes of a 3-tap blur per axis
	const int32 X2 = NX / 2, Y2 = NY / 2, Z2 = NZ / 2;
	Wide.SetNumZeroed((int64)X2 * Y2 * Z2);
	ParallelFor(Z2, [&](int32 z)
	{
		for (int32 y = 0; y < Y2; ++y) for (int32 x = 0; x < X2; ++x)
		{
			int32 S = 0;
			for (int32 c = 0; c < 8; ++c) S += Occ[(2 * x + (c & 1)) + NX * ((2 * y + ((c >> 1) & 1)) + (int64)NY * (2 * z + ((c >> 2) & 1)))];
			Wide[x + X2 * (y + (int64)Y2 * z)] = (uint8)(S / 8);
		}
	});
	const int32 Stride[3] = { 1, X2, X2 * Y2 }, Dim[3] = { X2, Y2, Z2 };
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		const TArray<uint8> Src = Wide;
		ParallelFor(Z2, [&](int32 z)
		{
			for (int32 y = 0; y < Y2; ++y) for (int32 x = 0; x < X2; ++x)
			{
				const int32 I = x + X2 * (y + Y2 * z), C[3] = { x, y, z };
				const int32 A = C[Pass] > 0 ? Src[I - Stride[Pass]] : Src[I], B = C[Pass] + 1 < Dim[Pass] ? Src[I + Stride[Pass]] : Src[I];
				Wide[I] = (uint8)((A + 2 * Src[I] + B + 2) / 4);
			}
		});
	}
	Meshes.Empty(); Batches.Empty();
	UE_LOG(LogTemp, Display, TEXT("OPCONTACT %dx%dx%d voxels (%.1f MB) rasterised in %.0f ms (worker)"), NX, NY, NZ, (Occ.Num() + Wide.Num()) / 1048576.0, (FPlatformTime::Seconds() - T0) * 1000.0);
}
