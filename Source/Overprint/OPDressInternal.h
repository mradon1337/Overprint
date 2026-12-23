#pragma once
// Shared internals of OPDress.cpp (facade dressing), used by OPDressDetail.cpp. Everything lives in namespace OPDr; definitions are in OPDress.cpp.
#include "CoreMinimal.h"
#include "OPMap.h"

namespace OPDr
{
	enum : uint8 { CCore = 0, CMid = 1, CSmall = 2 };            // detail classes: never hidden / hidden at level 0 / hidden at levels 0 and 1
	enum : uint8 { AFree = 0, AWall = 1, AGround = 2, ARoof = 3, AFlat = 4 }; // what a piece must be attached to (used by -OPDressCheck)
	enum : uint8 { GNone = 0, GOpen = 1, GBand = 2, GItem = 3 };   // check groups: openings (windows, doors...), bands along the wall, other wall items

	struct FCol { const TCHAR* Slot; float R, G, B; };
	struct FFace
	{
		FVector O = FVector::ZeroVector, X = FVector::XAxisVector, N = FVector::YAxisVector; float Psi = 0.f;
		FVector P(float U, float V, float Z) const { return FVector(O.X + X.X * U + N.X * V, O.Y + X.Y * U + N.Y * V, Z); }
	};
	struct FEnd { int32 Type = 0; int32 N = -1; float NTop = -1.f; };  // Type 0 flat, 1 outer corner, 2 inner corner, 3 chamfer
	struct FCtx
	{
		AOPMap* Map = nullptr; const TArray<FOPMapSlot>* Slots = nullptr;
		TSet<int32> CutCells;           // y * GW + x
		TArray<int32> HouseK;           // colour index per wall slot
		TArray<TArray<int32>> Kids;     // windows, doors, awnings, balconies per wall slot
		TSet<int32> ForceTerrace;       // wall slots that carry a roof sign
		TArray<FVector> Chimneys;
	};

	extern const FName NCube, NCyl, NCone;
	float H01(uint32 A, uint32 B = 0, uint32 C = 0);
	FString Inf(const FString& Info, const TCHAR* Key);
	bool InfHas(const FString& Info, const TCHAR* Flag);
	int32 GroupOf(const FString& A);
	int32 FloorStyle(const FString& A);
	FCol HouseColour(int32 Grp, int32 K);
	FFace MakeFace(const FOPMapSlot& S);
	float WallTopAt(const AOPMap* M, int32 X, int32 Y);
	bool PieceBounds(FName P, FVector& Mn, FVector& Mx);
	void ForEachPlaced(TFunctionRef<void(FName, const FTransform&)> Fn);
	int32 ClearForMural(const FBox& Box, TArray<FVector>& Openings, TArray<FBox>* Removed = nullptr);
	int32 RemovePlaced(const FString& Prefix, float X, float Y, float R, float Z0, float Z1);
	bool HitsProtected(const FBox& B, FString& Hit, bool bAllowOpenings = false);
	FName Pick(std::initializer_list<const ANSICHAR*> Names);
	void PutQ(FName Piece, const FVector& Pos, const FQuat& Q, const FVector& Sc, const FLinearColor& Tint, FName S0, FName S1, uint8 Cls, bool bShadow, uint8 Anchor, uint8 Group, int32 Face, int32 Link = -1);
	void Put(FName Piece, const FVector& Pos, float Yaw, const FVector& Sc, const FLinearColor& Tint, FName S0, FName S1, uint8 Cls, bool bShadow, uint8 Anchor, uint8 Group, int32 Face, int32 Link = -1);
	void Box(const FVector& C, float Yaw, const FVector& Size, FName Slot, const FLinearColor& Tint = FLinearColor::White, uint8 Cls = CCore, bool bShadow = true, uint8 Anchor = AFree, uint8 Group = GNone, int32 Face = -1);
}

namespace OPDr
{
	extern TArray<TPair<int32, int32>> GSigns;   // wall slot -> site, rooftop / wall sign walls (set by PickSigns)
}
