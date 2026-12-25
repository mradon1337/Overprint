#pragma once
#include "CoreMinimal.h"
class AOPMap; struct FOPMapCam;

/** Landmarks, orientation signs and lively places on top of the base dressing (OPDress). Decoration only: instanced meshes through the sink of OPDress (same chunking,
 *  culling and detail levels), no collision, no tick, fixed hashes only. See Docs/stan/znaki.md. -OPNoMarks switches it off (A-B measurements). */
struct FOPMarksSink
{
	/** Cls: 0 core (never hidden), 1 mid (hidden at detail 0), 2 small (hidden at detail 0 and 1). */
	TFunction<void(FName Piece, const FQuat& Q, const FVector& Pos, const FVector& Scale, const FLinearColor& Tint, FName Slot0, FName Slot1, int32 Cls, bool bShadow)> Put;
	/** True when an existing wall-mounted detail of the base dressing (window, door, pilaster, niche, sign...) overlaps the world box. */
	TFunction<bool(const FBox& World)> Overlaps;
	/** true when a site letter stands on the wall within 2.6 m of the box: a bridge there would hide it */
	TFunction<bool(const FBox& Box)> Letter;
	/** second try for a direction sign that found no empty wall: true when nothing that must stay is in the box, and Clear removes the small fittings there */
	TFunction<bool(const FBox& World)> CanClear;
	TFunction<void(const FBox& World)> Clear;
	/** Highest roof surface of the base dressing below a footprint (world XY), -1 when there is none. */
	TFunction<float(const FBox2D& Foot)> SurfaceZ;
};

namespace OPMarks
{
	void Build(AOPMap* Map, const FOPMarksSink& Sink);
	/** -OPDressCheck part: eye-level rules, fill rules, covered breakables, tower/bridge fit, sign directions, landmark visibility. Logs OPMARKS lines, returns true on PASS. */
	bool RunCheck(AOPMap* Map);
	/** True when a wall segment A..B (world cm, floor level, 2.5 m tall) touches a region taken by the marks (greenery uses it to stay out of shelves, gates, signs). */
	bool Occupied(const FVector& A, const FVector& B);
	/** Extra fixed views that show the new pieces (appended after the base ones). */
	void AppendTourViews(AOPMap* Map, TArray<FOPMapCam>& Views);
}
