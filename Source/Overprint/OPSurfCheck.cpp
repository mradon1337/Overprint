// -OPSurfCheck: every drawn static triangle of the map against every other one. Two different surfaces in one plane, facing the same way,
// fight for the depth buffer and flicker while the player moves. Development only; ends the game after the report.
#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshResources.h"
#include "OPMap.h"

namespace OPSurfCheck
{
	constexpr float CellCm = 3.f, PlaneCm = 0.1f, MinArea = 120.f;
	struct FSurf { FString Mesh, Mat; int32 Unit; FVector At; };
	struct FPair { int32 A, B; float Area = 0.f; FVector At = FVector::ZeroVector; int32 Axis = 0; };

	void Run(UWorld* World)
	{
		AOPMap* Map = nullptr; for (TActorIterator<AOPMap> It(World); It; ++It) { Map = *It; break; }
		if (!Map) return;
		const double T0 = FPlatformTime::Seconds();
		TArray<FSurf> Surfs; TMap<uint64, int32> Cells; Cells.Reserve(12000000);
		TMap<uint64, FPair> Pairs; TArray<FBox> Cubes; TMap<uint64, TArray<int32>> CubeAt;
		auto Bucket = [](int32 X, int32 Y) { return ((uint64)(uint32)X << 32) | (uint32)Y; };
		int32 Units = 0, NTri = 0, NNoCpu = 0;
		// what lies inside a wall, under the floor or in a block is never seen
		auto Hidden = [&](const FVector& P, bool bDown)
		{
			int32 X, Y; if (!Map->WorldToCell(P, X, Y)) return true;
			if (Map->GetCell(X, Y) == '#')
			{
				const int32 Bm = Map->BuildingHeightM(X, Y); if (!Bm) return true;
				float F = 1e9f; for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx) if (Map->GetCell(X + dx, Y + dy) != '#') F = FMath::Min(F, Map->FloorZ(X + dx, Y + dy));
				if (P.Z < F - 1.f || P.Z < F + Bm * 100.f - 1.f) return true;
			}
			else if (P.Z < Map->FloorZ(X, Y) + (bDown ? 60.f : -1.f)) return true;      // the underside of what stands on the ground is never seen
			if (const TArray<int32>* L = CubeAt.Find(Bucket(FMath::FloorToInt(P.X / 200.f), FMath::FloorToInt(P.Y / 200.f)))) for (int32 i : *L) if (Cubes[i].IsInside(P)) return true;
			return false;
		};
		for (int32 Pass = 0; Pass < 2; ++Pass)
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			UStaticMeshComponent* C = *It;
			if (C->GetWorld() != World || !C->IsRegistered() || !C->IsVisible() || C->bHiddenInGame || !C->GetOwner() || C->GetOwner()->IsHidden()) continue;
			const UStaticMesh* M = C->GetStaticMesh(); if (!M || !M->GetRenderData() || !M->GetRenderData()->LODResources.Num()) continue;
			const FStaticMeshLODResources& L = M->GetRenderData()->LODResources[0];
			if (!L.IndexBuffer.GetAllowCPUAccess() && !GIsEditor && !L.IndexBuffer.GetNumIndices()) { NNoCpu += Pass; continue; }
			const FPositionVertexBuffer& V = L.VertexBuffers.PositionVertexBuffer; const FIndexArrayView I = L.IndexBuffer.GetArrayView();
			if (!V.GetVertexData() || !I.Num()) { NNoCpu += Pass; continue; }
			TArray<FTransform> Ts;
			if (const UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(C)) for (int32 i = 0; i < Ism->GetInstanceCount(); ++i) { FTransform T; Ism->GetInstanceTransform(i, T, true); Ts.Add(T); }
			else Ts.Add(C->GetComponentTransform());
			for (const FTransform& T : Ts)
			{
				const FVector O = T.GetLocation();
				if (FMath::Abs(O.X) > 5900.f || FMath::Abs(O.Y) > 5300.f || T.GetScale3D().GetAbsMax() > 100.f) continue;
				if (Pass == 0) {
				if (M->GetName() == TEXT("Cube") && M->GetBounds().BoxExtent.X > 40.f)
				{
					const FBox B = FBox(FVector(-50.f), FVector(50.f)).TransformBy(T);
					if ((T.GetRotation().GetForwardVector().GetAbsMax()) > 0.9999f && B.GetSize().GetMin() > 3.f)
					{
						const int32 Id = Cubes.Add(B);
						for (int32 X = FMath::FloorToInt(B.Min.X / 200.f); X <= FMath::FloorToInt(B.Max.X / 200.f); ++X) for (int32 Y = FMath::FloorToInt(B.Min.Y / 200.f); Y <= FMath::FloorToInt(B.Max.Y / 200.f); ++Y) CubeAt.FindOrAdd(Bucket(X, Y)).Add(Id);
					}
				}
				continue; }
				const int32 Unit = Units++;
				for (const FStaticMeshSection& Sec : L.Sections)
				{
					const UMaterialInterface* Mat = C->GetMaterial(Sec.MaterialIndex);
					if (!Mat || IsTranslucentBlendMode(Mat->GetBlendMode())) continue;
					const int32 S = Surfs.Add({ M->GetName(), Mat->GetName(), Unit, O });
					for (uint32 t = 0; t < Sec.NumTriangles; ++t)
					{
						FVector P[3]; for (int32 k = 0; k < 3; ++k) P[k] = T.TransformPosition(FVector(V.VertexPosition(I[Sec.FirstIndex + t * 3 + k])));
						FVector N = FVector::CrossProduct(P[2] - P[0], P[1] - P[0]); const double A2 = N.Size(); if (A2 < 20.) continue;
						N /= A2; if (T.GetDeterminant() < 0.f) N = -N;
						int32 Ax = -1; for (int32 k = 0; k < 3; ++k) if (FMath::Abs(N[k]) > 0.9999f) Ax = k;
						if (Ax < 0) continue;
						++NTri;
						const int32 Ua = (Ax + 1) % 3, Va = (Ax + 2) % 3, Sg = N[Ax] > 0.f ? 1 : 0;
						const int64 Pl = FMath::RoundToInt64((P[0][Ax] + P[1][Ax] + P[2][Ax]) / 3.f / PlaneCm) + 100000;
						const FVector2D Q[3] = { FVector2D(P[0][Ua], P[0][Va]), FVector2D(P[1][Ua], P[1][Va]), FVector2D(P[2][Ua], P[2][Va]) };
						const int32 U0 = FMath::FloorToInt(FMath::Min3(Q[0].X, Q[1].X, Q[2].X) / CellCm), U1 = FMath::FloorToInt(FMath::Max3(Q[0].X, Q[1].X, Q[2].X) / CellCm);
						const int32 V0 = FMath::FloorToInt(FMath::Min3(Q[0].Y, Q[1].Y, Q[2].Y) / CellCm), V1 = FMath::FloorToInt(FMath::Max3(Q[0].Y, Q[1].Y, Q[2].Y) / CellCm);
						for (int32 u = FMath::Max(U0, -1950); u <= FMath::Min(U1, 1950); ++u) for (int32 v = FMath::Max(V0, -1950); v <= FMath::Min(V1, 1950); ++v)
						{
							const FVector2D X((u + 0.5f) * CellCm, (v + 0.5f) * CellCm);
							const double E0 = FVector2D::CrossProduct(Q[1] - Q[0], X - Q[0]), E1 = FVector2D::CrossProduct(Q[2] - Q[1], X - Q[1]), E2 = FVector2D::CrossProduct(Q[0] - Q[2], X - Q[2]);
							if (!((E0 >= 0 && E1 >= 0 && E2 >= 0) || (E0 <= 0 && E1 <= 0 && E2 <= 0))) continue;
							auto Key = [&](int64 Plane) { return ((uint64)Ax << 62) | ((uint64)Sg << 61) | ((uint64)Plane << 32) | ((uint64)(u + 4000) << 16) | (uint64)(v + 4000); };
							int32 Other = -1;
							for (const int64 D : { 0, -1, 1 }) if (const int32* F = Cells.Find(Key(Pl + D))) if (Surfs[*F].Unit != Unit) { Other = *F; break; }
							if (Other >= 0) { FVector Pt; Pt[Ax] = P[0][Ax] + (Sg ? 1.5f : -1.5f); Pt[Ua] = X.X; Pt[Va] = X.Y; if (Hidden(Pt, Ax == 2 && !Sg)) continue; const uint64 Pk = ((uint64)Other << 32) | (uint32)S; FPair& R = Pairs.FindOrAdd(Pk); R.A = Other; R.B = S; R.Axis = Ax * 2 + Sg; R.Area += CellCm * CellCm; R.At = Pt; }
							else Cells.FindOrAdd(Key(Pl), S);
						}
					}
				}
			}
		}
		TArray<FPair> Out; TMap<FString, FVector2D> Sum; float Same = 0.f;
		for (const auto& P : Pairs)
		{
			if (P.Value.Area < MinArea) continue;
			const FSurf &A = Surfs[P.Value.A], &B = Surfs[P.Value.B];
			if (A.Mat == B.Mat && A.Mesh == B.Mesh) { Same += P.Value.Area; continue; }      // the same picture twice: nothing to see
			Out.Add(P.Value);
			FVector2D& S = Sum.FindOrAdd(A.Mesh + TEXT("[") + A.Mat + TEXT("] + ") + B.Mesh + TEXT("[") + B.Mat + TEXT("]")); S.X += 1; S.Y += P.Value.Area;
		}
		Out.Sort([](const FPair& A, const FPair& B) { return A.Area > B.Area; });
		Sum.ValueSort([](const FVector2D& A, const FVector2D& B) { return A.Y > B.Y; });
		for (const auto& P : Sum) UE_LOG(LogTemp, Display, TEXT("OPSURFSUM %.0f x %.2f m2 %s"), P.Value.X, P.Value.Y / 1e4, *P.Key);
		for (int32 i = 0; i < FMath::Min(Out.Num(), 400); ++i)
		{
			const FPair& P = Out[i]; int32 X = 0, Y = 0; Map->WorldToCell(P.At, X, Y);
			UE_LOG(LogTemp, Display, TEXT("OPSURF %.2f m2 cell %d,%d at %.0f,%.0f,%.0f dir %c%c | %s[%s] at %s + %s[%s] at %s"), P.Area / 1e4f, X, Y, P.At.X, P.At.Y, P.At.Z, (P.Axis & 1) ? '+' : '-', "XYZ"[P.Axis / 2],
				*Surfs[P.A].Mesh, *Surfs[P.A].Mat, *Surfs[P.A].At.ToCompactString(), *Surfs[P.B].Mesh, *Surfs[P.B].Mat, *Surfs[P.B].At.ToCompactString());
		}
		UE_LOG(LogTemp, Display, TEXT("OPSURFCHECK %d pieces, %d flat triangles, %d components unread, %d shared planes (%.1f m2 of twins of one piece), %.1f s => %s"), Units, NTri, NNoCpu, Out.Num(), Same / 1e4f, FPlatformTime::Seconds() - T0, Out.Num() ? TEXT("FAIL") : TEXT("PASS"));
	}

	bool Wanted() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPSurfCheck")); return b; }
	void Tick(UWorld* World)
	{
		static bool bDone = false;
		if (bDone || !Wanted() || World->GetTimeSeconds() < 2.f) return;
		bDone = true; Run(World); FPlatformMisc::RequestExit(false);
	}
}
