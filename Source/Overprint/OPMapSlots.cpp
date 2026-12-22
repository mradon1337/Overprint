// Dressing slots: generated table (OPMapSlots.inc) -> world-space list. Built once, shared by every map instance.
#include "OPMap.h"
#include "OPMapConst.h"

namespace OPMapData
{
	struct FSlotDef { const char* Kind; const char* Tag; const char* Area; float X, Y; int32 Z; float Yaw, Len, H; const char* Info; };
#include "OPMapSlots.inc"
}

const TArray<FOPMapSlot>& AOPMap::GetSlots() const
{
	static TArray<FOPMapSlot> Slots;
	if (Slots.Num() == 0)
	{
		using namespace OPMapData;
		Slots.Reserve(UE_ARRAY_COUNT(GSlots));
		for (const FSlotDef& D : GSlots)
		{
			FOPMapSlot S;
			S.Kind = FName(UTF8_TO_TCHAR(D.Kind)); S.Tag = FName(UTF8_TO_TCHAR(D.Tag)); S.Area = FName(UTF8_TO_TCHAR(D.Area));
			S.Loc = FVector((D.X - GW * 0.5f) * CellCm, (D.Y - GH * 0.5f) * CellCm, (float)D.Z);
			S.Yaw = D.Yaw; S.Len = D.Len; S.Height = D.H; S.Info = UTF8_TO_TCHAR(D.Info);
			Slots.Add(S);
		}
	}
	return Slots;
}
