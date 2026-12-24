#pragma once
#include "CoreMinimal.h"

/** Polish names, categories, materials and colours of the map editor. */
namespace OPMapNames
{
	enum ECat : uint8 { CGreen, CLight, CFest, CMural, CWindow, CDoor, CWall, CBalcony, CRoof, CGoods, CStreet, CSign, CPipe, CBuilding, CNum };
	const TCHAR* Category(int32 C);
	FString Piece(FName Name);                 // "Ławka"; the technical name when there is no translation
	int32 CategoryOf(FName Name);              // -1: not offered in the palette (skyline, blocks)
	struct FMat { const TCHAR* Id; const TCHAR* Name; };
	const TArray<FMat>& Materials();           // no pink, no magenta: they belong to the enemy
	FString Material(FName Id);
	struct FCol { const TCHAR* Name; FLinearColor C; };
	const TArray<FCol>& Tints();               // multiply the material
	const TArray<FCol>& LightColours();
	/** Lower case without Polish marks, for the search box. */
	FString Plain(const FString& S);
}
