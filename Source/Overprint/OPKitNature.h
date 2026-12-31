#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OPKitNature.generated.h"

class UStaticMesh; class UMaterialInterface; class UInstancedStaticMeshComponent; class ACameraActor;

/** Tags of a kit piece (bit mask). */
enum EOPNatTag : uint32
{
	OPKit_Nature = 1, OPKit_Life = 2, OPKit_Skyline = 4, OPKit_Landmark = 8,
	OPKit_Wall = 16,     // hangs on a wall: origin on the wall surface, bottom centre, +X leaves the wall, Y runs along it
	OPKit_Floor = 32,    // stands on the floor: origin at the centre of the base
	OPKit_Span = 64,     // spans a lane: origin = left anchor, +Y towards the right anchor, length = Span.Min..Span.Max, hangs down from AnchorZ
	OPKit_Far = 128,     // outside the playable area, no shadows, unlit haze material
	OPKit_Volume = 256,  // animated in the vertex shader inside a box around the origin (dust, leaves, birds, smoke)
	OPKit_Solid = 512,   // has a simple collision shape (Collision / CollisionParams); everything else is decoration without collision
};
enum class EOPKitCollision : uint8 { None = 0, Cylinder = 1, Box = 2 };

/** One row of the kit table (generated into OPKitNaturePieces.inc by Scripts/make_kit_nature.py). Sizes in cm. */
struct FOPNatPiece
{
	const TCHAR* Name;
	const TCHAR* MeshPath;       // /Game/Kit/<Folder>/SM_<Name>
	uint32 Tags;
	FVector Size;                // bounds extent of LOD0
	FVector BoundsMin;
	int32 Collision;             // EOPKitCollision
	FVector CollisionParams;     // cylinder: radius, height, z0 (from the origin) | box: size x, y, z
	FVector2D Span;              // lane span range (OPKit_Span)
	int32 Lods;
	int32 TrisLod0;
	int32 CastShadow;
	float AnchorZ;               // recommended attach height of spanning pieces (their lowest point stays above 2.7 m)
	const TCHAR* Materials;      // default materials per slot (comma separated asset names in /Game/Materials/Kit)
	const TCHAR* Variants;       // "slot:MI_A|MI_B|MI_C" alternatives for one slot (empty = none)
	bool Has(uint32 Tag) const { return (Tags & Tag) != 0; }
};

/** The whole table. */
OVERPRINT_API const TArray<FOPNatPiece>& OPKitNaturePieces();
OVERPRINT_API const FOPNatPiece* OPKitFind(const TCHAR* Name);
OVERPRINT_API UStaticMesh* OPKitLoadMesh(const FOPNatPiece& Piece);
/** Number of variants of a piece (>= 1) and the material override of variant V for its slot (null for V = 0 or no variants). */
OVERPRINT_API int32 OPKitVariantCount(const FOPNatPiece& Piece);
OVERPRINT_API UMaterialInterface* OPKitVariantMaterial(const FOPNatPiece& Piece, int32 Variant, int32& OutSlot);

/** Draws pieces by instancing: one instanced component per (mesh, variant). No tick, no collision, no navigation. */
class OVERPRINT_API FOPKitScatter
{
public:
	explicit FOPKitScatter(AActor* InOwner, USceneComponent* InRoot) : Owner(InOwner), Root(InRoot) {}
	/** Adds one instance. Returns false when the piece or its mesh does not exist (nothing is drawn then). */
	bool Add(const TCHAR* PieceName, const FTransform& T, int32 Variant = 0, uint8 Cls = 0);
	/** Adds a mesh with an explicit material (plain walls, floors). */
	void AddMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, const FTransform& T, bool bShadow);
	/** Creates the components. Call once. */
	void Flush();
	int32 NumInstances = 0;
	/** > 0: instances are grouped into chunks of this size (cm) so that each chunk is culled as one. Detail classes (Add's Cls): 0 core (never hidden), 1 mid (cull 90 m, hidden at detail 0), 2 small (cull 40 m, no shadow, hidden at detail 0 and 1). */
	float ChunkCm = 0.f;
	/** >= 0: the player's map changes of this layer apply to the pieces added by name (OPMapEdit::ELayer). */
	int32 EditLayer = -1;
	/** Components created by Flush, per detail class. */
	TArray<UInstancedStaticMeshComponent*> Created[3];
private:
	struct FKey { UStaticMesh* Mesh; UMaterialInterface* Mat; int32 Slot; bool bShadow; float CullEnd; int32 CX = 0, CY = 0; uint8 Cls = 0; bool operator==(const FKey& O) const { return Mesh == O.Mesh && Mat == O.Mat && Slot == O.Slot && bShadow == O.bShadow && CullEnd == O.CullEnd && CX == O.CX && CY == O.CY && Cls == O.Cls; } };
	struct FBucket { FKey Key; TArray<FTransform> T; TArray<int32> Id; };
	struct FRaw { FName Name; FTransform T; int32 Var; uint8 Cls; };
	TArray<FRaw> Raw;   // used only while map changes are active
	bool Put(const TCHAR* PieceName, const FTransform& T, int32 Variant, uint8 Cls, int32 Id);
	TArray<FBucket> Buckets;
	FBucket& Find(const FKey& K);
	AActor* Owner; USceneComponent* Root;
};

/** Places the skyline pieces (all pieces tagged OPKit_Skyline) around Centre. Scale > 1 pushes the whole town outwards for bigger maps. */
OVERPRINT_API void OPKitBuildSkyline(FOPKitScatter& Scatter, const FVector& Centre, float Scale = 1.f, float Yaw = 0.f, float ScaleZ = 0.f);   // ScaleZ 0: like Scale

/** Dev scene: -OPNatureShow (+ -OPNatureEmpty = plain walls only, -OPNatureLane = no skyline, -OPNatureSky = skyline only). Pictures go to Saved/Shots/nat_*.png. */
UCLASS(NotPlaceable, Transient)
class OVERPRINT_API AOPNatureShow : public AActor
{
	GENERATED_BODY()
public:
	AOPNatureShow();
	void Begin();
	virtual void Tick(float DeltaSeconds) override;
private:
	void BuildScene();
	void Dress(FOPKitScatter& S, const FVector& O);
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> Keep;
	UPROPERTY() TObjectPtr<AActor> Cam;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Mats;
	FVector Origin = FVector::ZeroVector;
	bool bEmpty = false, bLane = true, bSky = true, bPerf = false, bInit = false;
	int32 Step = 0, Wait = 0;
};
