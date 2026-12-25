#pragma once
#include "CoreMinimal.h"
#include "OPTypes.h"
#include "OPWeaponComponent.h"
#include "OPRange.h"

/** The buy wheel: state and rules of choosing (drawing is in OPHUDBuy.cpp, keys in the player controller). Buying itself stays ServerBuy. */
struct FOPBuyWheel
{
	static constexpr int32 NumCats = 5;
	static constexpr float Reach = 120.f;   // the mouse pointer stays within this many counts of the centre
	static constexpr float Dead = 28.f;     // nothing is chosen this close to the centre

	int32 Cat = -1;                         // -1: categories
	FVector2D Ptr = FVector2D::ZeroVector;  // raw mouse, y up is negative
	double OpenedAt = 0;                    // real seconds, for the short opening
	const TCHAR* Deny = nullptr;            // why the last pick was refused, shown for a moment
	double DenyAt = -10;
	bool bDm = false;                       // deathmatch: weapons only, all free

	static TArray<EOPItem, TInlineAllocator<3>> Items(int32 C)
	{
		switch (C)
		{
		case 0: return { EOPItem::Pistol, EOPItem::HeavyPistol };
		case 1: return { EOPItem::SMG };
		case 2: return { EOPItem::QuietRifle, EOPItem::HeavyRifle, EOPItem::Sniper };
		case 3: return { EOPItem::Smoke, EOPItem::Flash };
		default: return { EOPItem::Charge };
		}
	}
	static const TCHAR* CatName(int32 C)
	{
		static const TCHAR* N[NumCats] = { TEXT("Pistolety"), TEXT("Maszynowe"), TEXT("Karabiny"), TEXT("Granaty"), TEXT("Ładunek") };
		return N[FMath::Clamp(C, 0, NumCats - 1)];
	}

	int32 Count() const { return Cat < 0 ? (bDm ? 3 : NumCats) : Items(Cat).Num(); }
	/** Centre of sector i, degrees clockwise from the top. Two sectors sit left and right. */
	static float Angle(int32 i, int32 N) { return (N == 2 ? 270.f : 0.f) + i * 360.f / N; }
	int32 Hover() const
	{
		if (Ptr.Size() < Dead) return -1;
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Ptr.X, -Ptr.Y));
		const int32 N = Count();
		for (int32 i = 0; i < N; ++i)
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(A, Angle(i, N))) <= 180.f / N + 0.01f) return i;
		return -1;
	}
	void Move(float Dx, float Dy) { Ptr = (Ptr + FVector2D(Dx, -Dy)).GetClampedToMaxSize(Reach); }
	void Level(int32 C) { Cat = C; Ptr = FVector2D::ZeroVector; }

	/** How many of the item the player carries and how many fit. */
	static int32 Have(const UOPWeaponComponent* W, EOPItem It, int32& Max)
	{
		Max = It == EOPItem::Flash ? 2 : 1;
		if (!W) return 0;
		switch (It)
		{
		case EOPItem::Smoke: return W->Smokes;
		case EOPItem::Flash: return W->Flashes;
		case EOPItem::Charge: return W->Charges;
		case EOPItem::Pistol: case EOPItem::HeavyPistol: return (uint8)W->Pistol == (uint8)It ? 1 : 0;
		default: return (uint8)W->Primary == (uint8)It ? 1 : 0;
		}
	}
	/** The free pistol cannot be bought back over the heavy one (the server refuses, the rules stay). */
	static bool Unavailable(const UOPWeaponComponent* W, EOPItem It) { if (AOPRange::IsOn()) return It >= EOPItem::Smoke; return W && It == EOPItem::Pistol && W->Pistol != EOPWeaponId::Pistol; }
};
