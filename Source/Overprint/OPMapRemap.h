#pragma once
#include "OPMapConst.h"

/** Layout 1 (112 x 100 cells) -> layout 2. The one place that turns positions written for the old map into positions on the present one:
 *  hand-made scenes, lanterns, signs, cameras and the player's saved edits. The table comes from Scripts/map_design.py (INS_X, INS_Y).
 *  X and Y are independent and rising. The jump lies just past the middle of the repeated cell, so a thing keeps its distance to the nearer wall
 *  and a thing in the very middle (on a crate) stays with that crate.
 *  Heights are not touched: store and restore the height above the floor of the cell, because ramps became longer. */
namespace OPMapRemap
{
	constexpr float Shift(float V, const OPMapData::FIns* T, int32 N)
	{
		float S = 0.f;
		for (int32 i = 0; i < N; ++i) if (V > T[i].At - 0.499f) S += T[i].N;
		return S;
	}
	/** old cell coordinate (continuous) -> new */
	constexpr float X(float V) { return V + Shift(V, OPMapData::InsX, OPMapData::NumInsX); }
	constexpr float Y(float V) { return V + Shift(V, OPMapData::InsY, OPMapData::NumInsY); }
	/** old world position in cm (Z as given) -> new world position */
	inline FVector World(const FVector& Old)
	{
		return FVector((X((float)(Old.X / 100.0) + OPMapData::OldGW * 0.5f) - OPMapData::GW * 0.5f) * 100.0, (Y((float)(Old.Y / 100.0) + OPMapData::OldGH * 0.5f) - OPMapData::GH * 0.5f) * 100.0, Old.Z);
	}
	/** new cell -> old cell; false when the cell is one of the inserted ones (the old cell is then the one it repeats) */
	inline bool OldCell(int32 Nx, int32 Ny, int32& Ox, int32& Oy)
	{
		auto Back = [](int32 V, const OPMapData::FIns* T, int32 N, int32& Out)
		{
			int32 S = 0;   // columns inserted so far
			for (int32 i = 0; i < N; ++i)
			{
				if (V < T[i].At + S) break;
				if (V < T[i].At + S + T[i].N) { Out = T[i].At - 1; return false; }
				S += T[i].N;
			}
			Out = V - S; return true;
		};
		const bool bX = Back(Nx, OPMapData::InsX, OPMapData::NumInsX, Ox), bY = Back(Ny, OPMapData::InsY, OPMapData::NumInsY, Oy);
		return bX && bY;
	}
}
