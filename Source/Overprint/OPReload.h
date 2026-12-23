#pragma once
#include "CoreMinimal.h"

/**
 * Looks of a reload as a function of its phase U (0..1 over the weapon's reload time; drawing only, gameplay timing is elsewhere).
 * Shared by the weapon model (magazine, slide), the view model (arms) and the third person animation.
 *   0.00-0.14 the gun is tipped up, the left hand goes to the magazine
 *   0.14-0.34 the old magazine is pulled out and down, 0.34-0.46 nothing in the well
 *   0.46-0.70 the new magazine comes in and clicks home
 *   0.74-0.86 the slide is racked, 0.86-1.00 back to the aim
 */
namespace OPReload
{
	inline float Seg(float U, float A, float B) { return FMath::SmoothStep(A, B, U); }
	/** Rises over [A,B], falls over [C,D]. */
	inline float Window(float U, float A, float B, float C, float D) { return Seg(U, A, B) * (1.f - Seg(U, C, D)); }
	/** How far the magazine is from its seat: 0 = in the well, 1 = fully out. */
	inline float MagOut(float U) { return U < 0.f ? 0.f : (U < 0.40f ? Seg(U, 0.14f, 0.34f) : 1.f - Seg(U, 0.46f, 0.70f)); }
	inline bool MagHidden(float U) { return U >= 0.34f && U < 0.46f; }
	/** Short jolt when the new magazine clicks home. */
	inline float Click(float U) { return U > 0.68f && U < 0.78f ? FMath::Sin((U - 0.68f) / 0.10f * PI) : 0.f; }
	/** View model only: the gun is canted inside the hand (weapon space: +Y muzzle, +Z up, +X left) so the magazine well shows. */
	inline FQuat Cant(float U)
	{
		const float W = U < 0.f ? 0.f : Window(U, 0.f, 0.14f, 0.84f, 1.f);
		return FQuat(FVector(0, 1, 0), FMath::DegreesToRadians(-55.f * W)) * FQuat(FVector(1, 0, 0), FMath::DegreesToRadians(14.f * W));
	}
	/** Slide pulled back by hand (0..1). */
	inline float Rack(float U) { return Window(U, 0.74f, 0.79f, 0.81f, 0.85f); }
}
