#include "OPKit.h"
#include "OPVisuals.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	TArray<FOPKitPiece>& Table()
	{
		static TArray<FOPKitPiece> T;
		static bool bInit = false;
		if (!bInit)
		{
			bInit = true;
			using namespace EOPKitTag;
			auto Add = [&](std::initializer_list<FOPKitPiece> L) { for (const FOPKitPiece& P : L) T.Add(P); };
			Add({
#include "OPKitTable_arch.inc"
#include "OPKitTable_props.inc"
#include "OPKitTable_detail.inc"
#include "OPKitTable_noc_a.inc"
#include "OPKitTable_noc_b.inc"
#include "OPKitTable_murals.inc"
#include "OPKitTable_cover.inc"
			});
		}
		return T;
	}
}

const TArray<FOPKitPiece>& FOPKit::All() { return Table(); }
void FOPKit::Register(const FOPKitPiece& P) { Table().Add(P); }
const FOPKitPiece* FOPKit::Find(FName Name)
{
	for (const FOPKitPiece& P : Table()) if (P.Name == Name) return &P;
	return nullptr;
}
TArray<const FOPKitPiece*> FOPKit::WithTag(uint32 Tag)
{
	TArray<const FOPKitPiece*> R; for (const FOPKitPiece& P : Table()) if (P.Has(Tag)) R.Add(&P); return R;
}
bool FOPKit::FullLodRange(const FString& N)   // cover seen from next to it: the mesh carries its own switch distances (Scripts/make_kit.py)
{
	return N.StartsWith(TEXT("cv_")) || N.StartsWith(TEXT("barrel_")) || N == TEXT("stall_market") || N == TEXT("crate_a") || N == TEXT("crate_d") || N == TEXT("crate_e");
}
UStaticMesh* FOPKit::LoadMesh(const FOPKitPiece& P)
{
	return P.Path ? LoadObject<UStaticMesh>(nullptr, P.Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
}
UMaterialInterface* FOPKit::Material(FName Slot)
{
	UMaterialInterface* MI = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Kit/Materials/MI_Kit_%s.MI_Kit_%s"), *Slot.ToString(), *Slot.ToString()), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!MI || OPLookLevel() >= 1) return MI;
	// quality Low: one shared dynamic instance per slot with the medium / close wall detail switched off
	static TMap<FName, UMaterialInstanceDynamic*> Low;
	if (UMaterialInstanceDynamic** F = Low.Find(Slot)) return *F;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(MI, GetTransientPackage());
	if (!D) return MI;
	D->AddToRoot(); D->SetScalarParameterValue(TEXT("Detail"), 0.f);
	Low.Add(Slot, D);
	return D;
}
void FOPKit::WorldCollision(const FOPKitPiece& P, const FTransform& T, TArray<TTuple<FVector, FVector, FQuat>>& Out)
{
	for (const FBox& B : P.Collision)
		Out.Add(MakeTuple(T.TransformPosition(B.GetCenter()), B.GetExtent() * T.GetScale3D(), T.GetRotation()));
}

bool FOPKitPlacer::Add(FName Piece, const FTransform& T, const FLinearColor& Tint, FName Slot1)
{
	if (!FOPKit::Find(Piece)) { UE_LOG(LogTemp, Warning, TEXT("OPKIT unknown piece %s"), *Piece.ToString()); return false; }
	FString Key = Piece.ToString() + TEXT("|") + Slot1.ToString();
	if (ChunkCm > 0.f) Key += FString::Printf(TEXT("|%d_%d"), (int32)FMath::FloorToInt(T.GetLocation().X / ChunkCm), (int32)FMath::FloorToInt(T.GetLocation().Y / ChunkCm));
	Inst.FindOrAdd(Key).Add(T); Tints.FindOrAdd(Key).Add(Tint); ++Count; return true;
}

void FOPKitPlacer::Flush()
{
	for (auto& KV : Inst)
	{
		TArray<FString> Part; KV.Key.ParseIntoArray(Part, TEXT("|"), false);
		const FString PName = Part[0], SName = Part.Num() > 1 ? Part[1] : FString();
		const FOPKitPiece* P = FOPKit::Find(FName(*PName)); UStaticMesh* Mesh = P ? FOPKit::LoadMesh(*P) : nullptr;
		if (!Mesh) { UE_LOG(LogTemp, Warning, TEXT("OPKIT mesh missing for %s"), *PName); continue; }
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Owner);
		I->SetStaticMesh(Mesh);
		I->SetLODDistanceScale(FOPKit::FullLodRange(PName) ? 1.f : 0.5f);   // simpler models from half the distance: no visible difference on buildings (plants keep theirs), 0.15 ms GPU in the market
		if (!SName.IsEmpty() && SName != TEXT("None")) I->SetMaterial(1, FOPKit::Material(FName(*SName)));
		I->SetMobility(EComponentMobility::Static);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->bDisableCollision = true;
		I->SetGenerateOverlapEvents(false);
		I->SetCastShadow(bCastShadow);
		I->SetCanEverAffectNavigation(false);
		I->bFillCollisionUnderneathForNavmesh = false;
		I->NumCustomDataFloats = 3;
		I->SetupAttachment(Root);
		I->RegisterComponent();
		I->AddInstances(KV.Value, false, true, false);
		const TArray<FLinearColor>& Ts = Tints[KV.Key];
		for (int32 i = 0; i < Ts.Num(); ++i) { const float D[3] = { Ts[i].R, Ts[i].G, Ts[i].B }; I->SetCustomData(i, MakeArrayView(D, 3), false); }
		I->MarkRenderStateDirty();
		++Comps;
	}
	Inst.Empty(); Tints.Empty();
}
