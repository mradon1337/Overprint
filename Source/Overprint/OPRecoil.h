#pragma once
#include "CoreMinimal.h"
#include "OPTypes.h"

/**
 * Recoil: a hand made table per weapon and one small state that the shooter's machine and the server step with the same numbers.
 * The clock is the shooter's own (tick = 0.1 ms, sent with every shot), so network jitter and frame rate change nothing.
 */
namespace OPRecoil
{
	/** Table, spread growth and recovery of the weapon (called once per weapon when the weapon table is built). */
	void Setup(EOPWeaponId Id, FOPWeaponStats& W);
	/** Point of the table at a (possibly fractional) position. */
	FVector2D At(const FOPWeaponStats& W, float Idx);

	inline uint32 Tick(double Seconds) { return (uint32)(uint64)FMath::RoundToDouble(Seconds * 10000.0); }

	struct FState
	{
		FVector2D Punch = FVector2D::ZeroVector;   // aim offset right after the last shot (yaw right, pitch up; deg)
		float Index = 0.f;                         // table position right after the last shot
		uint32 Last = 0;                           // tick of the last shot
		EOPWeaponId Of = EOPWeaponId::None;        // weapon of the last shot: its kick goes away with its own timing, also after a switch

		/** Share of the last kick that is left, 1..0. */
		float Keep(double Since) const;
		float KeepAt(uint32 T) const { return Keep((uint32)(T - Last) * 1e-4); }
		/** Aim offset and table position of a shot fired at tick T; then the kick of that shot: always the next step of the table,
		 *  added to whatever is left, so a burst fired too early goes on from the middle of the pattern. */
		void Shoot(EOPWeaponId Id, uint32 T, FVector2D& OutOffset, float& OutIndex);
		/** Another weapon in the hands: its pattern starts from the beginning; what is left of the old kick still fades out (no jump). */
		void Switch() { Index = 0.f; }
	};

	/** Server: how far the shooter's clock may run ahead of the arrival of his shots. Honest shots stay inside, a faked long pause does not. */
	struct FClock
	{
		static constexpr double Slack = 0.25;
		uint32 Claimed = 0, Used = 0; double Arrived = -100, Lead = 0;
		/** Tick to use for the shot claimed at T that arrived at Now. */
		uint32 Accept(uint32 T, double Now);
	};

	/**
	 * What the shooter pulled back with the mouse stays his: when the kick goes away, only the part he did not cancel moves the view.
	 * Without this the view sinks below the target after every controlled burst. Adds to the control rotation, never filters the mouse.
	 */
	struct FPull
	{
		FVector2D Pulled = FVector2D::ZeroVector;  // mouse movement since the kick started
		FVector2D Owed = FVector2D::ZeroVector;    // cancelled part, fixed when the recovery starts
		float Paid = 1.f;                          // share of Owed already given back
		bool bBack = true;                         // recovering or at rest
		/** Mouse movement of this frame, Punch of the last shot and the share left now. Returns what to add to the control rotation. */
		FVector2D Step(const FVector2D& Mouse, const FVector2D& Punch, float Keep);
		void Shot();                               // a new shot: what was not given back yet still counts as pulled
	};

	/** Damped spring of the gun in the hands, exact at any frame rate. */
	struct FSpring
	{
		float X = 0.f, V = 0.f;
void Step(float W, float Dt) { const float E = FMath::Exp(-W * Dt), B = V + W * X; X = (X + B * Dt) * E; V = (V - W * B * Dt) * E; }
	};

#if !UE_BUILD_SHIPPING
	/** -OPRecoilTest: shooter and server shot by shot at 60 / 144 / 360 fps with delay, jitter and bursts of packets; logs the largest difference. */
	void SelfTest();
	/** -OPRecoilDump: table and simulated groups of every weapon as CSV in Saved/Recoil. */
	void Dump();
#endif
}
