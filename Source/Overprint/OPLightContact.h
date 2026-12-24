#pragma once
#include "CoreMinimal.h"

class UWorld;

/**
 * Fine occupancy of everything that is drawn as static geometry (12.5 cm voxels), made once after the town is dressed.
 * Two uses: (1) contact darkening in the materials (mat_light.contact): where things meet, two cheap samples of a volume texture;
 * (2) the light bake lets props and awnings shadow the lanterns (OPLight). Characters and breakables are left out.
 */
struct FOPContact
{
	static constexpr float Vox = 12.5f;
	FVector3f Origin = FVector3f::ZeroVector;   // world cm of the corner of voxel 0 (half a voxel off the 100 cm grid: grid planes fall on voxel centres)
	int32 NX = 0, NY = 0, NZ = 0;
	TArray<uint8> Occ;    // NX*NY*NZ, 255 = a surface passes through the voxel
	TArray<uint8> Wide;   // half resolution, blurred (NX/2 * NY/2 * NZ/2)

	// game thread input of the worker
	struct FMesh { TArray<FVector3f> Pos; TArray<uint32> Idx; };
	struct FBatch { int32 Mesh; TArray<FTransform> Xf; };
	TArray<FMesh> Meshes;
	TArray<FBatch> Batches;

	/** Game thread: copies the triangles (the coarsest LOD that still keeps the shape) and instance transforms of the static geometry. */
	void Gather(UWorld* World, float MinZ, float MaxZ, float HalfX, float HalfY);
	/** Worker: voxelises and blurs, then frees the input. */
	void Rasterize();

	bool Solid(const FVector3f& P) const
	{
		const int32 X = FMath::FloorToInt((P.X - Origin.X) / Vox), Y = FMath::FloorToInt((P.Y - Origin.Y) / Vox), Z = FMath::FloorToInt((P.Z - Origin.Z) / Vox);
		return X >= 0 && Y >= 0 && Z >= 0 && X < NX && Y < NY && Z < NZ && Occ[X + NX * (Y + (int64)NY * Z)] != 0;
	}
};
