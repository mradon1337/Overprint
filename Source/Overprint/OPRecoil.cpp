#include "OPRecoil.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	// Aim offset of every shot in degrees: yaw (right +), pitch (up +). The first point is the first shot (always 0,0), the last one is
	// where the view stands after the last round of the magazine, so a table has Mag + 1 points. Drawn by hand, change freely:
	// Scripts/recoil_plot.ps1 draws them from -OPRecoilDump.

	// Ciezki karabin: slow first two steps, a hard climb to shot 9 leaning left, a wide sweep right (10-16), all the way left (17-25), back to the middle.
	const FVector2D GHeavyRifle[] = {
		{ 0.00, 0.00 }, { 0.05, 0.50 }, { -0.05, 1.35 }, { -0.20, 2.40 }, { -0.38, 3.55 }, { -0.50, 4.70 }, { -0.48, 5.75 }, { -0.25, 6.65 }, { 0.25, 7.30 }, { 1.00, 7.65 },
		{ 1.80, 7.80 }, { 2.50, 7.75 }, { 3.00, 7.90 }, { 3.25, 8.15 }, { 3.20, 8.40 }, { 2.75, 8.55 }, { 1.95, 8.50 }, { 1.00, 8.40 }, { 0.05, 8.35 }, { -0.85, 8.45 },
		{ -1.65, 8.65 }, { -2.25, 8.80 }, { -2.60, 8.80 }, { -2.65, 8.95 }, { -2.40, 9.15 }, { -1.90, 9.20 }, { -1.25, 9.10 }, { -0.60, 9.15 }, { -0.10, 9.30 }, { 0.20, 9.35 },
		{ 0.35, 9.45 } };

	// Cichy karabin: lower and narrow, a slim S: straight up for 8 shots, a bend left (9-15), a bend right (17-24), ends in the middle.
	const FVector2D GQuietRifle[] = {
		{ 0.00, 0.00 }, { 0.02, 0.32 }, { 0.06, 0.80 }, { 0.12, 1.38 }, { 0.18, 1.98 }, { 0.22, 2.55 }, { 0.20, 3.05 }, { 0.08, 3.48 }, { -0.14, 3.82 }, { -0.42, 4.08 },
		{ -0.72, 4.28 }, { -0.98, 4.45 }, { -1.15, 4.60 }, { -1.20, 4.74 }, { -1.10, 4.86 }, { -0.86, 4.95 }, { -0.54, 5.02 }, { -0.18, 5.08 }, { 0.18, 5.15 }, { 0.50, 5.24 },
		{ 0.76, 5.34 }, { 0.92, 5.44 }, { 0.98, 5.52 }, { 0.92, 5.58 }, { 0.76, 5.62 }, { 0.54, 5.66 }, { 0.32, 5.72 }, { 0.14, 5.78 }, { 0.02, 5.84 }, { -0.04, 5.90 },
		{ -0.08, 5.95 } };

	// Pistolet maszynowy: a low, almost straight stem for half of the magazine, then a flat swing right (16-21) and a longer one left (22-29).
	const FVector2D GSmg[] = {
		{ 0.00, 0.00 }, { -0.04, 0.24 }, { -0.10, 0.56 }, { -0.12, 0.92 }, { -0.08, 1.30 }, { 0.02, 1.66 }, { 0.12, 1.98 }, { 0.18, 2.24 }, { 0.18, 2.44 }, { 0.10, 2.60 },
		{ -0.02, 2.72 }, { -0.16, 2.82 }, { -0.24, 2.90 }, { -0.20, 2.98 }, { 0.02, 3.04 }, { 0.38, 3.08 }, { 0.82, 3.10 }, { 1.26, 3.14 }, { 1.60, 3.20 }, { 1.76, 3.28 },
		{ 1.66, 3.34 }, { 1.26, 3.34 }, { 0.66, 3.30 }, { -0.04, 3.28 }, { -0.76, 3.30 }, { -1.40, 3.36 }, { -1.86, 3.44 }, { -2.06, 3.52 }, { -1.98, 3.58 }, { -1.70, 3.62 },
		{ -1.35, 3.66 } };

	// Pistolet: a clear hop per shot; clicking as fast as it goes stacks them into a zigzag.
	const FVector2D GPistol[] = {
		{ 0.00, 0.00 }, { 0.05, 0.85 }, { -0.10, 1.60 }, { 0.20, 2.25 }, { 0.05, 2.80 }, { -0.35, 3.25 }, { 0.10, 3.60 }, { 0.55, 3.90 }, { 0.20, 4.15 }, { -0.45, 4.35 },
		{ -0.20, 4.55 }, { 0.40, 4.70 }, { 0.10, 4.85 } };

	// Ciezki pistolet: one big jump per shot; the second one lands on the same spot only after about 0.6 s.
	const FVector2D GHeavyPistol[] = {
		{ 0.00, 0.00 }, { 0.10, 2.10 }, { -0.25, 3.90 }, { 0.35, 5.40 }, { -0.15, 6.60 }, { -0.70, 7.50 }, { 0.30, 8.20 }, { 0.50, 8.70 } };

	// Snajperka: always back before the bolt is ready, so in practice every shot is the first step.
	const FVector2D GSniper[] = { { 0.00, 0.00 }, { 0.15, 3.20 }, { -0.10, 6.00 }, { 0.20, 8.40 }, { 0.00, 10.40 }, { 0.10, 12.00 } };

	template<int32 N> void Table(FOPWeaponStats& W, const FVector2D(&P)[N]) { checkf(N == W.Mag + 1, TEXT("recoil table of %s"), *W.Name); W.Recoil = TArray<FVector2D>(P, N); }

#if !UE_BUILD_SHIPPING
	/** -OPRecoilOld: numbers of v0.7.0 (one shape for every weapon), only to compare. */
	void SetupOld(EOPWeaponId Id, FOPWeaponStats& W)
	{
		float Climb = 0.f, Sway = 0.f;
		switch (Id)
		{
		case EOPWeaponId::Pistol: Climb = 0.55f; Sway = 0.25f; W.SpreadStand = 0.15f; break;
		case EOPWeaponId::HeavyPistol: Climb = 1.60f; Sway = 0.35f; W.SpreadStand = 0.10f; break;
		case EOPWeaponId::SMG: Climb = 0.32f; Sway = 0.30f; W.SpreadStand = 0.40f; break;
		case EOPWeaponId::QuietRifle: Climb = 0.50f; Sway = 0.45f; W.SpreadStand = 0.10f; break;
		case EOPWeaponId::HeavyRifle: Climb = 0.85f; Sway = 0.80f; W.SpreadStand = 0.10f; break;
		case EOPWeaponId::Sniper: Climb = 3.00f; Sway = 0.20f; W.SpreadStand = 0.05f; break;
		default: break;
		}
		W.Recoil.Reset();
		for (int32 i = 0; i <= 30; ++i)
			W.Recoil.Add(FVector2D(i > 3 ? Sway * FMath::Sin((i - 3) * 0.75f) * FMath::Min(1.f, (i - 3) / 6.f) : 0.f, Climb * FMath::Min(i, 9) + 0.03f * Climb * FMath::Max(0, i - 9)));
		W.SpreadPerShot = W.bScope ? 0.f : 0.05f; W.SpreadShotMax = W.bScope ? 0.f : 0.5f;
		W.RecoilGrace = FMath::Min(78.f / W.RPM + 0.05f, 0.25f); W.RecoilBack = 0.2f; W.RecoilBackPerDeg = 0.04f; W.RecoilBackMax = 0.55f;
	}
#endif
}

void OPRecoil::Setup(EOPWeaponId Id, FOPWeaponStats& W)
{
	// spread growth per shot and its limit (deg); recovery: wait after the shot (longer than the time between automatic shots plus a slow frame),
	// then this long, plus some more per degree of kick, at most
	auto Set = [&W](float Per, float Max, float Grace, float Back, float PerDeg, float BackMax)
	{ W.SpreadPerShot = Per; W.SpreadShotMax = Max; W.RecoilGrace = Grace; W.RecoilBack = Back; W.RecoilBackPerDeg = PerDeg; W.RecoilBackMax = BackMax; };
	// the gun in the hands: cm back, deg muzzle up, deg roll, speed of settling (1/s)
	auto Hand = [&W](float Back, float Up, float Roll, float Speed) { W.HandBack = Back; W.HandUp = Up; W.HandRoll = Roll; W.HandSpeed = Speed; };
	switch (Id)
	{
	case EOPWeaponId::Pistol:      Table(W, GPistol);      Set(0.09f, 0.90f, 0.165f, 0.20f, 0.030f, 0.36f); Hand(1.3f, 4.5f, 1.0f, 24.f); break;
	case EOPWeaponId::HeavyPistol: Table(W, GHeavyPistol); Set(0.30f, 1.20f, 0.180f, 0.32f, 0.030f, 0.55f); Hand(2.6f, 8.0f, 2.5f, 15.f); break;
	case EOPWeaponId::SMG:         Table(W, GSmg);         Set(0.02f, 0.30f, 0.120f, 0.16f, 0.030f, 0.30f); Hand(0.7f, 0.7f, 0.6f, 32.f); break;
	case EOPWeaponId::QuietRifle:  Table(W, GQuietRifle);  Set(0.02f, 0.25f, 0.145f, 0.18f, 0.030f, 0.38f); Hand(1.0f, 0.8f, 0.5f, 26.f); break;
	case EOPWeaponId::HeavyRifle:  Table(W, GHeavyRifle);  Set(0.03f, 0.36f, 0.155f, 0.22f, 0.030f, 0.50f); Hand(1.8f, 1.5f, 1.2f, 21.f); break;
	case EOPWeaponId::Sniper:      Table(W, GSniper);      Set(0.00f, 0.00f, 0.120f, 0.45f, 0.020f, 0.55f); Hand(4.0f, 3.0f, 1.5f, 11.f); break;
	default: W.Recoil = { FVector2D::ZeroVector }; break;
	}
#if !UE_BUILD_SHIPPING
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OPRecoilOld"));
	if (bOld) SetupOld(Id, W);
#endif
}

FVector2D OPRecoil::At(const FOPWeaponStats& W, float Idx)
{
	const int32 N = W.Recoil.Num();
	if (N == 0) return FVector2D::ZeroVector;
	Idx = FMath::Clamp(Idx, 0.f, (float)(N - 1));
	const int32 I = FMath::FloorToInt(Idx);
	return FMath::Lerp(W.Recoil[I], W.Recoil[FMath::Min(I + 1, N - 1)], (double)(Idx - I));
}

float OPRecoil::FState::Keep(double Since) const
{
	if (Of == EOPWeaponId::None) return 0.f;
	const FOPWeaponStats& W = OPWeapon(Of);
	if (Since <= W.RecoilGrace) return 1.f;
	const double Length = FMath::Min<double>(W.RecoilBack + W.RecoilBackPerDeg * Punch.Size(), W.RecoilBackMax);
	return 1.f - FMath::SmoothStep(0.f, 1.f, (float)FMath::Min(1.0, (Since - W.RecoilGrace) / Length));
}

void OPRecoil::FState::Shoot(EOPWeaponId Id, uint32 T, FVector2D& OutOffset, float& OutIndex)
{
	const FOPWeaponStats& W = OPWeapon(Id);
	const float K = KeepAt(T);
	OutOffset = Punch * K;
	OutIndex = Index * K;
	Index = FMath::Min(OutIndex + 1.f, (float)FMath::Max(0, W.Recoil.Num() - 1));
	Punch = OutOffset + At(W, Index) - At(W, OutIndex);
	Last = T;
	Of = Id;
}

uint32 OPRecoil::FClock::Accept(uint32 T, double Now)
{
	const double Gap = Now - Arrived;
	const int32 Ticks = FMath::Max(0, (int32)(T - Claimed));
	double Sec = Ticks * 1e-4;
	Claimed = T; Arrived = Now;
	if (Gap > 1.0)
	{
		Lead = FMath::Clamp(Lead + Sec - Gap, -2.0 * Slack, 0.0);   // a long pause gives nothing in advance; a late packet may still be made up for
		Used += (uint32)FMath::RoundToInt64(FMath::Min(Sec, Gap + Slack) * 1e4);
		return Used;
	}
	Lead = FMath::Max(Lead + Sec - Gap, -2.0 * Slack);   // shots held up by the network may catch up again
	if (Lead > Slack)
	{
		Sec = FMath::Max(0.0, Sec - (Lead - Slack));
		Lead = Slack;
		Used += (uint32)FMath::RoundToInt64(Sec * 1e4);
	}
	else Used += (uint32)Ticks;
	return Used;
}

FVector2D OPRecoil::FPull::Step(const FVector2D& Mouse, const FVector2D& Punch, float Keep)
{
	Pulled += Mouse;
	if (Keep >= 1.f) return FVector2D::ZeroVector;
	if (!bBack)
	{
		bBack = true; Paid = 0.f;
		for (int32 A = 0; A < 2; ++A) Owed[A] = Punch[A] >= 0.0 ? FMath::Clamp(-Pulled[A], 0.0, Punch[A]) : -FMath::Clamp(Pulled[A], 0.0, -Punch[A]);
	}
	const float Share = 1.f - Keep;
	const FVector2D Add = Owed * (double)(Share - Paid);
	Paid = Share;
	return Add;
}

void OPRecoil::FPull::Shot()
{
	if (bBack) { Pulled = Owed * -(double)(1.f - Paid); Owed = FVector2D::ZeroVector; bBack = false; }
}
