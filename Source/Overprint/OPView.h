#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "OPTypes.h"
#include "OPView.generated.h"
class UStaticMesh; class UStaticMeshComponent; class UMaterialInstanceDynamic; class UMaterialInterface;

/** What is held in the hand. The first values match EOPWeaponId. */
UENUM() enum class EOPModel : uint8 { None, Pistol, HeavyPistol, SMG, QuietRifle, HeavyRifle, Sniper, Smoke, Flash, Charge, Num };

OVERPRINT_API EOPModel OPModelFor(EOPWeaponId Id);
OVERPRINT_API bool OPLeftGrip(EOPModel M, FVector& Out);
/** Roll (deg, about the weapon's forward axis) of the left palm relative to the right-hand grip frame: 0 = vertical grip, 90 = hand under the handguard. */
OVERPRINT_API float OPLeftRoll(EOPModel M);
/** Own weapon / item meshes from Scripts/make_weapons.py: /Game/Weapons/Models/SM_W_<Name>[_Mag|_Slide] (Part = nullptr, "Mag" or "Slide"). */
OVERPRINT_API UStaticMesh* OPWeaponMesh(const TCHAR* Name, const TCHAR* Part = nullptr);
/** The four weapon materials (body, accent, steel, glass) as dynamic instances, accent colour as given. */
OVERPRINT_API void OPWeaponMaterials(UObject* Outer, const FLinearColor& Accent, TArray<UMaterialInstanceDynamic*>& Out);

/** Weapon model made of the Epic rifle / pistol mesh plus engine shapes. Same code for first person and third person. */
UCLASS(ClassGroup = (Overprint))
class OVERPRINT_API UOPWeaponModel : public USceneComponent
{
	GENERATED_BODY()
public:
	UOPWeaponModel();
	/** Build the parts (no-op when unchanged). */
	void SetModel(EOPModel M, bool bFirstPerson);
	EOPModel GetModel() const { return Cur; }
	/** Magazine out/in (reload phase 0..1, < 0 = none) and slide kick; call every frame for models that are shown. */
	void SetAnimState(float ReloadU);
	/** Where the left hand is in weapon space while it changes the magazine (follows the magazine of SetAnimState). */
	FVector ReloadHandPoint(float ReloadU) const;
	/** World position of the muzzle (or the model origin for utility items). */
	FVector GetMuzzleWorld() const;
	void FlashMuzzle();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FlashParts;
	TArray<FVector> FlashScales;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> MagComp;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SlideComp;
	FVector MagCenter = FVector::ZeroVector;
	FVector MagOffset(float ReloadU) const;
	FVector MagDir = FVector(0, 0, -1); float MagTravel = 0.f, SlideTravel = 0.f; double SlideT0 = -10.0;
	UStaticMeshComponent* AddWeaponPart(UStaticMesh* Mesh, const TArray<UMaterialInstanceDynamic*>& Mats);
	EOPModel Cur = EOPModel::None;
	bool bFP = false;
	FVector MuzzleLocal = FVector::ZeroVector;
	double FlashEnd = 0, FlashStart = 0;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FlashMats;
	float FlashPeak = 1.f, FlashDur = 0.045f;
	void BuildMuzzleFlash(EOPModel M);
	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Col, float Metal, float Rough, float Emissive, bool bFlash = false);
	void ClearParts();
};

/** Shared material helper: /Game/Materials/M_Prop instance with Color, Metallic, Roughness, Emissive. */
OVERPRINT_API UMaterialInstanceDynamic* OPPropMaterial(UObject* Outer, const FLinearColor& SRGBColor, float Metal, float Rough, float Emissive, float Lift = -1.f);

#if !UE_BUILD_SHIPPING
/** -OPModelShots: scripted series of pictures (weapons in first person, a dummy from three sides). */
OVERPRINT_API bool OPStudioActive();
OVERPRINT_API void OPStudioTick(class AOPCharacter* Local);
/** -OPTestLight: temporary sun + sky so lit materials can be judged in a map that has no lights yet. */
#endif
