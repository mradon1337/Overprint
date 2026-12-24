#include "OPSound.h"
#include "OPSettings.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWavePCMBuffer.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Audio.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/*
 * Playback: USoundWavePCMBuffer (engine class, 5.9). It is a procedural wave whose CreateSoundGenerator() hands every play
 * its own ISoundGenerator that reads the same immutable shared PCM from the start and reports IsFinished() at the end.
 * So one cached wave per sound can overlap with itself, the voice ends by itself (no leaked active sounds), and nothing is
 * synthesised or copied per play. It needs no cooked audio data, so it works in a packaged game. (A plain USoundWaveProcedural
 * is NOT used: without a generator it never finishes and only one source at a time may read it.)
 */

namespace
{
	constexpr int32 OPSampleRate = 44100;
	constexpr int32 NumSounds = (int32)EOPSound::MAX;

	// ---------------------------------------------------------------- synthesis

	struct FSynth
	{
		TArray<float> S;
		FRandomStream R;

		FSynth(float Seconds, int32 Seed) : R(Seed)
		{
			S.SetNumZeroed(FMath::Max(1, FMath::CeilToInt(Seconds * OPSampleRate)));
		}

		static float Coef(float Fc) { return 1.f - FMath::Exp(-2.f * PI * FMath::Max(1.f, Fc) / OPSampleRate); }
		float White() { return R.FRand() * 2.f - 1.f; }

		/** Filtered noise with exponential decay. LP/HP are one-pole cutoffs in Hz. */
		void Noise(float Start, float Dur, float Tau, float Gain, float LP, float HP, float Attack = 0.0007f)
		{
			const int32 I0 = FMath::RoundToInt(Start * OPSampleRate);
			const int32 N = FMath::RoundToInt(Dur * OPSampleRate);
			const float aL = Coef(LP), aH = Coef(HP);
			// Keeps band limited noise at a comparable level to broadband noise.
			const float Bw = FMath::Max(LP - HP, 60.f) / (OPSampleRate * 0.5f);
			const float Comp = FMath::Min(1.f / FMath::Sqrt(FMath::Min(Bw, 1.f)), 8.f);
			const float Rel = FMath::Min(0.006f, Dur * 0.4f);
			float L = 0.f, H = 0.f;
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Idx = I0 + i;
				if (Idx >= S.Num()) break;
				if (Idx < 0) continue;
				const float t = (float)i / OPSampleRate;
				const float x = White();
				L += aL * (x - L);
				H += aH * (L - H);
				float Env = FMath::Exp(-t / Tau);
				if (t < Attack) Env *= t / Attack;
				if (Dur - t < Rel) Env *= FMath::Max(0.f, (Dur - t) / Rel);
				S[Idx] += (L - H) * Env * Gain * Comp;
			}
		}

		/** Sine with an exponential pitch drop from F0 to F1 (time constant Ts) and an amplitude decay Tau. */
		void Thump(float Start, float F0, float F1, float Dur, float Ts, float Tau, float Gain)
		{
			const int32 I0 = FMath::RoundToInt(Start * OPSampleRate);
			const int32 N = FMath::RoundToInt(Dur * OPSampleRate);
			const float Rel = FMath::Min(0.01f, Dur * 0.4f);
			float Phase = 0.f;
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Idx = I0 + i;
				if (Idx >= S.Num()) break;
				const float t = (float)i / OPSampleRate;
				const float f = F1 + (F0 - F1) * FMath::Exp(-t / Ts);
				Phase += 2.f * PI * f / OPSampleRate;
				if (Phase > 2.f * PI) Phase -= 2.f * PI;
				float Env = FMath::Exp(-t / Tau);
				if (t < 0.0012f) Env *= t / 0.0012f;
				if (Dur - t < Rel) Env *= FMath::Max(0.f, (Dur - t) / Rel);
				S[Idx] += FMath::Sin(Phase) * Env * Gain;
			}
		}

		/** Sine/square blend with linear glide F0->F1, attack ramp and optional exponential decay (Tau <= 0: sustained). */
		void Tone(float Start, float Dur, float F0, float F1, float Gain, float Square, float Attack, float Tau)
		{
			const int32 I0 = FMath::RoundToInt(Start * OPSampleRate);
			const int32 N = FMath::RoundToInt(Dur * OPSampleRate);
			const float Rel = FMath::Min(0.012f, Dur * 0.4f);
			const float Att = FMath::Max(Attack, 0.0008f);
			float Phase = 0.f;
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Idx = I0 + i;
				if (Idx >= S.Num()) break;
				const float t = (float)i / OPSampleRate;
				const float f = FMath::Lerp(F0, F1, t / Dur);
				Phase += 2.f * PI * f / OPSampleRate;
				if (Phase > 2.f * PI) Phase -= 2.f * PI;
				float Env = (Tau > 0.f) ? FMath::Exp(-t / Tau) : 1.f;
				if (t < Att) Env *= t / Att;
				if (Dur - t < Rel) Env *= FMath::Max(0.f, (Dur - t) / Rel);
				const float Sn = FMath::Sin(Phase);
				const float Sq = FMath::Tanh(5.f * Sn) * 0.85f;
				S[Idx] += FMath::Lerp(Sn, Sq, Square) * Env * Gain;
			}
		}

		/** Very short bright transient. */
		void Click(float Start, float Gain, float HP = 3000.f, float LP = 16000.f)
		{
			Noise(Start, 0.004f, 0.0005f, Gain, LP, HP, 0.00008f);
		}

		/** Soft clip, DC block, fade in/out, normalise to about -3 dBFS, convert to 16 bit. */
		TArray<int16> Finish(float Drive = 1.6f, float FadeOutMs = 12.f)
		{
			const int32 Num = S.Num();
			float Peak = 1e-6f;
			for (float V : S) Peak = FMath::Max(Peak, FMath::Abs(V));
			const float Scale = 1.f / Peak;
			const float Norm = 1.f / FMath::Tanh(Drive);
			float XPrev = 0.f, YPrev = 0.f;
			for (int32 i = 0; i < Num; ++i)
			{
				const float X = FMath::Tanh(S[i] * Scale * Drive) * Norm;
				const float Y = X - XPrev + 0.995f * YPrev;
				XPrev = X;
				YPrev = Y;
				S[i] = Y;
			}
			const int32 FadeIn = FMath::Min(6, Num);
			for (int32 i = 0; i < FadeIn; ++i) S[i] *= (float)i / FadeIn;
			const int32 FadeOut = FMath::Min(Num, FMath::RoundToInt(FadeOutMs * 0.001f * OPSampleRate));
			for (int32 k = 0; k < FadeOut; ++k)
			{
				S[Num - 1 - k] *= 0.5f * (1.f - FMath::Cos(PI * (float)k / FadeOut)); // k=0 -> 0 at the last sample
			}
			Peak = 1e-6f;
			for (float V : S) Peak = FMath::Max(Peak, FMath::Abs(V));
			const float Out = 0.708f * 32767.f / Peak; // -3 dBFS
			TArray<int16> Pcm;
			Pcm.SetNumUninitialized(Num);
			for (int32 i = 0; i < Num; ++i)
			{
				Pcm[i] = (int16)FMath::Clamp(FMath::RoundToInt(S[i] * Out), -32767, 32767);
			}
			return Pcm;
		}
	};

	// ---------------------------------------------------------------- footsteps
	// A step is two contacts (heel, then the sole rolling down), a few short resonances of the boot or the planks, grains of dust under the
	// sole and a trace of the walls around. No bass and no long tail: the first new version was called too boomy.
	// Every foot has its own takes, so two steps in a row are never the same recording.

	constexpr int32 StepTakes = 5, LandTakes = 3, StepWaves = 2 * 2 * StepTakes + 2 * LandTakes;

	struct FStepSynth : FSynth
	{
		using FSynth::FSynth;
		float Rnd(float A, float B) { return R.FRandRange(A, B); }

		/** Noise with a steeper top end than FSynth::Noise. */
		void Rub(float Start, float Dur, float Tau, float Gain, float LP, float HP, float Attack)
		{
			const int32 I0 = FMath::RoundToInt(Start * OPSampleRate), N = FMath::RoundToInt(Dur * OPSampleRate);
			const float aL = Coef(LP), aH = Coef(HP), Rel = FMath::Min(0.006f, Dur * 0.4f);
			const float Comp = FMath::Min(1.f / FMath::Sqrt(FMath::Min(FMath::Max(LP - HP, 60.f) / (OPSampleRate * 0.5f), 1.f)), 8.f);
			float L = 0.f, L2 = 0.f, H = 0.f;
			for (int32 i = 0; i < N && I0 + i < S.Num(); ++i)
			{
				const float t = (float)i / OPSampleRate;
				L += aL * (White() - L); L2 += aL * (L - L2); H += aH * (L2 - H);
				S[I0 + i] += (L2 - H) * FMath::Exp(-t / Tau) * FMath::Min(1.f, t / Attack) * FMath::Min(1.f, (Dur - t) / Rel) * Gain * Comp;
			}
		}

		/** One resonance, a little higher at the moment of the hit. */
		void Mode(float Start, float F, float Tau, float Gain, float Drop = 0.f)
		{
			const int32 I0 = FMath::RoundToInt(Start * OPSampleRate), N = FMath::RoundToInt(FMath::Min(Tau * 7.f, 0.5f) * OPSampleRate);
			float Phase = 0.f;
			for (int32 i = 0; i < N && I0 + i < S.Num(); ++i)
			{
				const float t = (float)i / OPSampleRate;
				Phase = FMath::Fmod(Phase + 2.f * PI * F * (1.f + Drop * FMath::Exp(-t / 0.012f)) / OPSampleRate, 2.f * PI);
				S[I0 + i] += FMath::Sin(Phase) * FMath::Exp(-t / Tau) * FMath::Min(1.f, t / 0.0008f) * Gain;
			}
		}

		/** Dust under the sole: many tiny grains, a few of them loud. */
		void Grit(float Start, float Span, int32 Count, float Gain, float Lo, float Hi)
		{
			for (int32 g = 0; g < Count; ++g)
			{
				const float At = Start + Span * FMath::Pow(R.FRand(), 1.5f), F = Lo * FMath::Pow(Hi / Lo, R.FRand());
				const float A = Gain * FMath::Pow(R.FRand(), 3.f) * (1.f - 0.6f * (At - Start) / Span), Tau = Rnd(0.0006f, 0.0022f), P = Rnd(0.f, 2.f * PI);
				const int32 I0 = FMath::RoundToInt(At * OPSampleRate), N = FMath::RoundToInt(Tau * 6.f * OPSampleRate);
				for (int32 i = 0; i < N && I0 + i < S.Num(); ++i)
				{
					const float t = (float)i / OPSampleRate;
					S[I0 + i] += FMath::Sin(P + 2.f * PI * F * t) * FMath::Exp(-t / Tau) * A;
				}
			}
		}

		void Stone(float T0, float G, bool bLeft)
		{
			const float V = Rnd(0.88f, 1.14f), Q = bLeft ? 0.95f : 1.05f, Roll = T0 + Rnd(0.050f, 0.070f);
			Rub(T0, 0.030f, 0.0060f, 1.0f * G, 1900.f * V, 420.f, 0.0005f); Rub(T0, 0.012f, 0.0022f, 0.38f * G, 6500.f, 1800.f, 0.0002f);
			Mode(T0, Rnd(400.f, 510.f) * Q, 0.0065f, 0.55f * G); Mode(T0, Rnd(900.f, 1150.f) * Q, 0.0035f, 0.24f * G); Mode(T0, Rnd(1700.f, 2100.f) * Q, 0.0022f, 0.14f * G);
			Rub(Roll, 0.045f, 0.011f, 0.42f * G, 2600.f * V, 550.f, 0.005f); Rub(Roll + 0.003f, 0.030f, 0.007f, 0.08f * G, 7000.f, 2600.f, 0.003f);
			Grit(T0 + 0.003f, 0.10f, R.RandRange(8, 14), 0.07f * G, 2000.f, 6500.f); Grit(Roll + 0.01f, 0.07f, R.RandRange(3, 7), 0.05f * G, 2400.f, 7000.f);
		}

		void Wood(float T0, float G, bool bLeft)
		{
			const float Plank = Rnd(0.90f, 1.13f) * (bLeft ? 0.95f : 1.05f), Roll = Rnd(0.052f, 0.072f);
			static const float M[5][3] = { { 262.f, 0.013f, 0.30f }, { 405.f, 0.011f, 0.36f }, { 610.f, 0.008f, 0.28f }, { 930.f, 0.006f, 0.20f }, { 1420.f, 0.004f, 0.13f } };
			for (int32 k = 0; k < 2; ++k)
			{
				const float At = T0 + k * Roll, Gk = (k ? 0.38f : 1.f) * G;
				for (const auto& X : M) Mode(At, X[0] * Plank * Rnd(0.97f, 1.03f), X[1], X[2] * Gk * Rnd(0.7f, 1.2f), 0.08f);
				Rub(At, 0.030f, 0.006f, 0.80f * Gk, 2600.f, 500.f, 0.0006f); Rub(At, 0.012f, 0.0025f, 0.40f * Gk, 7000.f, 1800.f, 0.0003f);
			}
			Grit(T0 + 0.005f, 0.09f, R.RandRange(10, 18), 0.14f * G, 1800.f, 6000.f);
		}

		/** Two early reflections of a narrow street, bass cut (two poles), a tail that ends soon. */
		TArray<int16> Close(float Room, float CutHz, float DryMs)
		{
			const TArray<float> Src = S;
			static const float E[4][2] = { { 0.0093f, 0.30f }, { 0.0151f, -0.22f }, { 0.0237f, 0.17f }, { 0.0342f, -0.11f } };
			for (const auto& X : E)
			{
				const int32 D = FMath::RoundToInt(X[0] * OPSampleRate); float L = 0.f;
				for (int32 i = D; i < S.Num(); ++i) { L += 0.35f * (Src[i - D] - L); S[i] += L * X[1] * Room; }
			}
			const float A = 1.f / (1.f + 2.f * PI * CutHz / OPSampleRate);
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				float Y = 0.f, Xp = 0.f;
				for (float& V : S) { const float X = V; Y = A * (Y + X - Xp); Xp = X; V = Y; }
			}
			const int32 N0 = FMath::RoundToInt(DryMs * 0.001f * OPSampleRate);
			for (int32 i = N0; i < S.Num(); ++i) S[i] *= FMath::Exp(-(i - N0) / (0.018f * OPSampleRate));
			return Finish(1.05f, 25.f);
		}
	};

	/** Index of a take: steps [wood][foot][take], then landings [wood][take]. */
	int32 StepIndex(bool bWood, bool bLeft, int32 Take) { return ((bWood ? 2 : 0) + (bLeft ? 0 : 1)) * StepTakes + Take; }
	int32 LandIndex(bool bWood, int32 Take) { return 4 * StepTakes + (bWood ? LandTakes : 0) + Take; }

	TArray<int16> BuildStep(int32 Idx)
	{
		const bool bLand = Idx >= 4 * StepTakes;
		const int32 K = bLand ? (Idx - 4 * StepTakes) / LandTakes : Idx / StepTakes;
		const bool bWood = bLand ? K == 1 : K >= 2, bLeft = !(K & 1);
		FStepSynth Y(bLand ? 0.30f : 0.24f, 5000 + Idx * 91);
		if (!bLand) { if (bWood) Y.Wood(0.f, 1.f, bLeft); else Y.Stone(0.f, 1.f, bLeft); }
		else   // both feet, almost together
		{
			const float Gap = Y.Rnd(0.012f, 0.024f);
			if (bWood) { Y.Wood(0.f, 1.f, true); Y.Wood(Gap, 0.8f, false); } else { Y.Stone(0.f, 1.f, true); Y.Stone(Gap, 0.8f, false); }
			Y.Rub(0.f, 0.07f, 0.018f, 0.55f, 900.f, 180.f, 0.001f);
		}
		return Y.Close(bWood ? 0.18f : 0.22f, bLand ? 150.f : (bWood ? 210.f : 200.f), bLand ? 150.f : 115.f);
	}

	/** Sound table: volume (mix level of the -3 dBFS wave), 3D max audible distance (cm), concurrency group. */
	struct FOPSoundInfo { float Volume; float MaxDist; uint8 Group; };
	// Groups: 0 = shots, 1 = feet, 2 = everything else
	const FOPSoundInfo& Info(EOPSound S)
	{
		static const FOPSoundInfo Table[NumSounds] = {
			/* ShotPistol      */ {0.70f, 7000.f, 0},
			/* ShotHeavyPistol */ {0.80f, 7000.f, 0},
			/* ShotSMG         */ {0.65f, 7000.f, 0},
			/* ShotQuiet       */ {0.55f, 2500.f, 0},
			/* ShotHeavy       */ {0.85f, 7000.f, 0},
			/* ShotSniper      */ {1.00f, 7000.f, 0},
			/* Reload          */ {0.35f, 1500.f, 2},
			/* Draw            */ {0.30f, 1200.f, 2},
			/* DryFire         */ {0.30f, 1200.f, 2},
			/* Step            */ {0.28f, 1400.f, 1},
			/* Land            */ {0.38f, 1400.f, 1},
			/* HitBody         */ {0.55f, 3000.f, 2},
			/* HitHead         */ {0.60f, 3000.f, 2},
			/* Kill            */ {0.45f, 3000.f, 2},
			/* Break           */ {0.75f, 5000.f, 2},
			/* SmokePop        */ {0.65f, 4000.f, 2},
			/* FlashPop        */ {0.80f, 5000.f, 2},
			/* ChargeBeep      */ {0.45f, 1500.f, 2},
			/* Explosion       */ {1.00f, 10000.f, 2},
			/* BombBeep        */ {0.45f, 3500.f, 2},
			/* BombPlanted     */ {0.50f, 4000.f, 2},
			/* Defused         */ {0.50f, 4000.f, 2},
			/* RoundStart      */ {0.45f, 3000.f, 2},
			/* RoundWin        */ {0.45f, 3000.f, 2},
			/* RoundLose       */ {0.45f, 3000.f, 2},
			/* Buy             */ {0.40f, 1500.f, 2},
		};
		return Table[FMath::Clamp((int32)S, 0, NumSounds - 1)];
	}

	TArray<int16> BuildSound(EOPSound Id)
	{
		const int32 Seed = 1000 + (int32)Id * 37;
		switch (Id)
		{
		case EOPSound::ShotPistol:
		{
			FSynth Y(0.22f, Seed);
			Y.Noise(0.f, 0.14f, 0.030f, 1.0f, 7000.f, 300.f);
			Y.Noise(0.f, 0.05f, 0.008f, 0.9f, 13000.f, 2000.f);
			Y.Thump(0.f, 230.f, 75.f, 0.14f, 0.02f, 0.05f, 0.9f);
			Y.Click(0.f, 0.6f);
			return Y.Finish(1.8f);
		}
		case EOPSound::ShotHeavyPistol:
		{
			FSynth Y(0.40f, Seed);
			Y.Noise(0.f, 0.22f, 0.060f, 1.0f, 5500.f, 200.f);
			Y.Noise(0.f, 0.06f, 0.010f, 0.8f, 12000.f, 1500.f);
			Y.Noise(0.02f, 0.30f, 0.090f, 0.35f, 1800.f, 120.f);
			Y.Thump(0.f, 160.f, 52.f, 0.28f, 0.035f, 0.10f, 1.2f);
			Y.Click(0.f, 0.6f, 2500.f);
			return Y.Finish(2.0f, 25.f);
		}
		case EOPSound::ShotSMG:
		{
			FSynth Y(0.16f, Seed);
			Y.Noise(0.f, 0.10f, 0.018f, 1.0f, 9000.f, 500.f);
			Y.Noise(0.f, 0.03f, 0.006f, 0.8f, 14000.f, 3000.f);
			Y.Thump(0.f, 270.f, 110.f, 0.07f, 0.012f, 0.03f, 0.7f);
			Y.Click(0.f, 0.7f, 4000.f);
			return Y.Finish(1.8f);
		}
		case EOPSound::ShotQuiet:
		{
			FSynth Y(0.20f, Seed);
			Y.Noise(0.f, 0.12f, 0.028f, 0.8f, 3200.f, 400.f, 0.002f);
			Y.Noise(0.f, 0.04f, 0.010f, 0.35f, 8500.f, 3500.f, 0.001f);
			Y.Thump(0.f, 190.f, 95.f, 0.09f, 0.02f, 0.04f, 0.6f);
			Y.Click(0.f, 0.25f, 2500.f, 9000.f);
			return Y.Finish(1.4f);
		}
		case EOPSound::ShotHeavy:
		{
			FSynth Y(0.42f, Seed);
			Y.Noise(0.f, 0.24f, 0.050f, 1.0f, 6500.f, 150.f);
			Y.Noise(0.f, 0.05f, 0.009f, 0.9f, 13000.f, 1800.f);
			Y.Noise(0.02f, 0.34f, 0.120f, 0.40f, 1300.f, 80.f);
			Y.Thump(0.f, 135.f, 46.f, 0.30f, 0.04f, 0.11f, 1.3f);
			Y.Click(0.f, 0.7f, 2500.f);
			return Y.Finish(2.2f, 25.f);
		}
		case EOPSound::ShotSniper:
		{
			FSynth Y(1.15f, Seed);
			Y.Noise(0.f, 0.06f, 0.012f, 1.0f, 15000.f, 1500.f, 0.0003f);
			Y.Noise(0.f, 0.30f, 0.090f, 0.95f, 4800.f, 80.f);
			Y.Noise(0.02f, 0.90f, 0.250f, 0.45f, 750.f, 40.f, 0.004f);
			Y.Noise(0.20f, 0.35f, 0.070f, 0.22f, 2600.f, 200.f, 0.01f); // distant echo
			Y.Thump(0.f, 95.f, 32.f, 0.60f, 0.06f, 0.20f, 1.6f);
			Y.Click(0.f, 0.8f, 2000.f);
			return Y.Finish(2.4f, 60.f);
		}
		case EOPSound::Reload:
		{
			FSynth Y(0.62f, Seed);
			// magazine out
			Y.Click(0.00f, 0.8f, 1500.f, 6000.f);
			Y.Thump(0.00f, 190.f, 120.f, 0.05f, 0.02f, 0.02f, 0.5f);
			Y.Noise(0.01f, 0.06f, 0.02f, 0.25f, 3000.f, 700.f);
			// magazine in
			Y.Click(0.24f, 1.0f, 1200.f, 7000.f);
			Y.Thump(0.24f, 150.f, 90.f, 0.07f, 0.02f, 0.03f, 0.8f);
			// bolt
			Y.Click(0.46f, 1.0f, 2500.f, 12000.f);
			Y.Tone(0.46f, 0.06f, 1900.f, 1500.f, 0.25f, 0.1f, 0.001f, 0.02f);
			Y.Click(0.52f, 0.7f, 2000.f, 9000.f);
			return Y.Finish(1.5f);
		}
		case EOPSound::Draw:
		{
			FSynth Y(0.16f, Seed);
			Y.Noise(0.00f, 0.11f, 0.04f, 0.6f, 3500.f, 900.f, 0.03f);
			Y.Click(0.085f, 0.9f, 2000.f, 8000.f);
			Y.Thump(0.085f, 220.f, 140.f, 0.05f, 0.02f, 0.02f, 0.4f);
			return Y.Finish(1.4f);
		}
		case EOPSound::DryFire:
		{
			FSynth Y(0.08f, Seed);
			Y.Noise(0.f, 0.03f, 0.006f, 0.9f, 9000.f, 2500.f, 0.0003f);
			Y.Tone(0.f, 0.03f, 900.f, 700.f, 0.3f, 0.f, 0.0005f, 0.01f);
			return Y.Finish(1.3f);
		}
		case EOPSound::HitBody:
		{
			FSynth Y(0.08f, Seed);
			Y.Noise(0.f, 0.05f, 0.012f, 1.0f, 2600.f, 200.f, 0.0005f);
			Y.Thump(0.f, 190.f, 95.f, 0.05f, 0.012f, 0.02f, 0.9f);
			return Y.Finish(1.5f);
		}
		case EOPSound::HitHead:
		{
			FSynth Y(0.32f, Seed);
			Y.Tone(0.f, 0.30f, 2400.f, 2400.f, 1.0f, 0.f, 0.0005f, 0.070f);
			Y.Tone(0.f, 0.20f, 3610.f, 3610.f, 0.5f, 0.f, 0.0005f, 0.040f);
			Y.Tone(0.f, 0.12f, 5230.f, 5230.f, 0.25f, 0.f, 0.0005f, 0.020f);
			Y.Noise(0.f, 0.04f, 0.010f, 0.7f, 10000.f, 2000.f, 0.0004f);
			Y.Click(0.f, 0.7f, 2500.f);
			return Y.Finish(2.0f, 25.f);
		}
		case EOPSound::Kill:
		{
			FSynth Y(0.32f, Seed);
			Y.Tone(0.00f, 0.09f, 660.f, 700.f, 0.8f, 0.35f, 0.002f, 0.f);
			Y.Tone(0.09f, 0.20f, 990.f, 1000.f, 0.9f, 0.35f, 0.002f, 0.09f);
			Y.Tone(0.09f, 0.20f, 1980.f, 2000.f, 0.25f, 0.f, 0.002f, 0.05f);
			return Y.Finish(1.5f, 20.f);
		}
		case EOPSound::Break:
		{
			FSynth Y(0.55f, Seed);
			Y.Noise(0.f, 0.12f, 0.025f, 1.0f, 4500.f, 250.f);
			Y.Thump(0.f, 130.f, 50.f, 0.18f, 0.03f, 0.07f, 0.9f);
			for (int32 i = 0; i < 12; ++i)
			{
				const float T = Y.R.FRandRange(0.03f, 0.40f);
				const float G = Y.R.FRandRange(0.15f, 0.5f) * (1.f - T);
				Y.Noise(T, 0.03f, 0.008f, G, Y.R.FRandRange(4000.f, 9000.f), Y.R.FRandRange(500.f, 1800.f), 0.0004f);
			}
			return Y.Finish(1.8f, 40.f);
		}
		case EOPSound::SmokePop:
		{
			FSynth Y(0.65f, Seed);
			Y.Thump(0.f, 150.f, 52.f, 0.28f, 0.04f, 0.09f, 1.0f);
			Y.Noise(0.01f, 0.50f, 0.14f, 0.55f, 3800.f, 700.f, 0.02f);
			Y.Noise(0.f, 0.03f, 0.008f, 0.5f, 8000.f, 1200.f);
			return Y.Finish(1.5f, 50.f);
		}
		case EOPSound::FlashPop:
		{
			FSynth Y(0.75f, Seed);
			Y.Noise(0.f, 0.10f, 0.020f, 1.0f, 15000.f, 1500.f, 0.0004f);
			Y.Thump(0.f, 210.f, 85.f, 0.12f, 0.02f, 0.05f, 0.7f);
			Y.Tone(0.03f, 0.65f, 6800.f, 6800.f, 0.12f, 0.f, 0.02f, 0.25f); // ringing
			return Y.Finish(1.8f, 60.f);
		}
		case EOPSound::ChargeBeep:
		{
			FSynth Y(0.09f, Seed);
			Y.Tone(0.f, 0.07f, 2200.f, 2200.f, 1.0f, 0.15f, 0.001f, 0.f);
			return Y.Finish(1.2f, 10.f);
		}
		case EOPSound::Explosion:
		{
			FSynth Y(1.25f, Seed);
			Y.Noise(0.f, 1.20f, 0.320f, 1.0f, 2200.f, 25.f, 0.004f);
			Y.Noise(0.f, 0.30f, 0.060f, 0.9f, 6500.f, 200.f, 0.001f);
			Y.Noise(0.f, 0.02f, 0.004f, 0.8f, 16000.f, 1500.f, 0.0002f);
			Y.Thump(0.f, 80.f, 26.f, 1.10f, 0.18f, 0.40f, 1.5f);
			return Y.Finish(2.4f, 100.f);
		}
		case EOPSound::BombBeep:
		{
			FSynth Y(0.14f, Seed);
			Y.Tone(0.f, 0.11f, 1000.f, 1000.f, 1.0f, 0.55f, 0.002f, 0.f);
			return Y.Finish(1.3f, 12.f);
		}
		case EOPSound::BombPlanted:
		{
			FSynth Y(0.80f, Seed);
			Y.Tone(0.00f, 0.12f, 600.f, 600.f, 0.9f, 0.5f, 0.002f, 0.f);
			Y.Tone(0.17f, 0.12f, 800.f, 800.f, 0.9f, 0.5f, 0.002f, 0.f);
			Y.Tone(0.34f, 0.40f, 1200.f, 1200.f, 1.0f, 0.5f, 0.002f, 0.20f);
			return Y.Finish(1.4f, 30.f);
		}
		case EOPSound::Defused:
		{
			FSynth Y(0.75f, Seed);
			Y.Tone(0.00f, 0.10f, 1200.f, 1200.f, 0.9f, 0.4f, 0.002f, 0.f);
			Y.Tone(0.14f, 0.10f, 900.f, 900.f, 0.9f, 0.4f, 0.002f, 0.f);
			Y.Tone(0.30f, 0.42f, 1600.f, 1600.f, 1.0f, 0.3f, 0.002f, 0.18f);
			Y.Tone(0.30f, 0.42f, 2400.f, 2400.f, 0.3f, 0.f, 0.002f, 0.10f);
			return Y.Finish(1.4f, 30.f);
		}
		case EOPSound::RoundStart:
		{
			FSynth Y(0.75f, Seed);
			Y.Tone(0.00f, 0.12f, 880.f, 880.f, 0.9f, 0.5f, 0.002f, 0.f);
			Y.Tone(0.20f, 0.12f, 880.f, 880.f, 0.9f, 0.5f, 0.002f, 0.f);
			Y.Tone(0.40f, 0.30f, 1320.f, 1320.f, 1.0f, 0.5f, 0.002f, 0.f);
			return Y.Finish(1.4f, 30.f);
		}
		case EOPSound::RoundWin:
		{
			FSynth Y(0.95f, Seed);
			static const float Notes[4] = { 523.25f, 659.25f, 783.99f, 1046.5f };
			for (int32 i = 0; i < 4; ++i)
			{
				const float T = i * 0.13f;
				const float D = (i == 3) ? 0.50f : 0.16f;
				Y.Tone(T, D, Notes[i], Notes[i], 1.0f, 0.2f, 0.002f, (i == 3) ? 0.2f : 0.f);
				Y.Tone(T, D, Notes[i] * 2.f, Notes[i] * 2.f, 0.25f, 0.f, 0.002f, (i == 3) ? 0.12f : 0.f);
			}
			return Y.Finish(1.4f, 40.f);
		}
		case EOPSound::RoundLose:
		{
			FSynth Y(1.00f, Seed);
			static const float Notes[3] = { 392.f, 329.63f, 261.63f };
			for (int32 i = 0; i < 3; ++i)
			{
				const float T = i * 0.20f;
				const float D = (i == 2) ? 0.55f : 0.22f;
				Y.Tone(T, D, Notes[i], Notes[i], 1.0f, 0.1f, 0.004f, (i == 2) ? 0.25f : 0.f);
				Y.Tone(T, D, Notes[i] * 0.5f, Notes[i] * 0.5f, 0.4f, 0.f, 0.004f, (i == 2) ? 0.25f : 0.f);
			}
			return Y.Finish(1.4f, 50.f);
		}
		case EOPSound::Buy:
		{
			FSynth Y(0.22f, Seed);
			Y.Click(0.f, 0.8f, 2000.f, 9000.f);
			Y.Tone(0.01f, 0.18f, 1800.f, 1800.f, 0.8f, 0.f, 0.001f, 0.05f);
			Y.Tone(0.06f, 0.14f, 2400.f, 2400.f, 0.7f, 0.f, 0.001f, 0.04f);
			return Y.Finish(1.5f, 20.f);
		}
		default:
		{
			FSynth Y(0.05f, Seed);
			return Y.Finish();
		}
		}
	}

	// ---------------------------------------------------------------- cache + playback

	struct FOPSoundState
	{
		USoundWavePCMBuffer* Waves[NumSounds] = {};
		USoundWavePCMBuffer* Steps[StepWaves] = {};
		TMap<int32, USoundAttenuation*> Attenuations;
		USoundConcurrency* Concurrency[3] = {};
		bool bExitHookAdded = false;
		bool bShutDown = false;
	};
	FOPSoundState GSnd;

	void ReleaseAll()
	{
		GSnd.bShutDown = true;
		for (int32 i = 0; i < NumSounds; ++i)
		{
			if (GSnd.Waves[i] && GSnd.Waves[i]->IsRooted()) GSnd.Waves[i]->RemoveFromRoot();
			GSnd.Waves[i] = nullptr;
		}
		for (USoundWavePCMBuffer*& W : GSnd.Steps)
		{
			if (W && W->IsRooted()) W->RemoveFromRoot();
			W = nullptr;
		}
		for (auto& Pair : GSnd.Attenuations)
		{
			if (Pair.Value && Pair.Value->IsRooted()) Pair.Value->RemoveFromRoot();
		}
		GSnd.Attenuations.Empty();
		for (int32 i = 0; i < 3; ++i)
		{
			if (GSnd.Concurrency[i] && GSnd.Concurrency[i]->IsRooted()) GSnd.Concurrency[i]->RemoveFromRoot();
			GSnd.Concurrency[i] = nullptr;
		}
	}

	bool CanUseAudio()
	{
		if (GSnd.bShutDown || IsRunningDedicatedServer() || !FApp::CanEverRenderAudio()) return false;
		if (!GEngine || !GEngine->UseSound()) return false;
		if (!GSnd.bExitHookAdded)
		{
			GSnd.bExitHookAdded = true;
			FCoreDelegates::OnEnginePreExit.AddStatic(&ReleaseAll);
		}
		return true;
	}

	USoundWavePCMBuffer* GetWave(EOPSound Id)
	{
		const int32 Idx = (int32)Id;
		if (Idx < 0 || Idx >= NumSounds) return nullptr;
		USoundWavePCMBuffer*& Wave = GSnd.Waves[Idx];
		if (!Wave)
		{
			Wave = NewObject<USoundWavePCMBuffer>(GetTransientPackage());
			if (!Wave) return nullptr;
			Wave->AddToRoot();
			Wave->SetPCMData(BuildSound(Id), 1, OPSampleRate);
		}
		return Wave;
	}

	USoundWavePCMBuffer* GetStepWave(int32 Idx)
	{
		USoundWavePCMBuffer*& Wave = GSnd.Steps[Idx];
		if (!Wave)
		{
			Wave = NewObject<USoundWavePCMBuffer>(GetTransientPackage());
			if (!Wave) return nullptr;
			Wave->AddToRoot();
			Wave->SetPCMData(BuildStep(Idx), 1, OPSampleRate);
		}
		return Wave;
	}

	USoundAttenuation* GetAttenuation(float MaxDist)
	{
		const int32 Key = FMath::RoundToInt(MaxDist);
		if (USoundAttenuation** Found = GSnd.Attenuations.Find(Key))
		{
			return *Found;
		}
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
		if (!A) return nullptr;
		A->AddToRoot();
		const float Inner = FMath::Min(150.f, MaxDist * 0.1f);
		FSoundAttenuationSettings& S = A->Attenuation;
		S.bAttenuate = true;
		S.bSpatialize = true;                                    // panning is enough
		S.SpatializationAlgorithm = SPATIALIZATION_Default;
		S.AttenuationShape = EAttenuationShape::Sphere;
		S.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
		S.FalloffDistance = FMath::Max(1.f, MaxDist - Inner);
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		S.dBAttenuationAtMax = -45.f;
		S.FalloffMode = ENaturalSoundFalloffMode::Silent;        // nothing past MaxDist
		S.bAttenuateWithLPF = true;                              // distant sounds get duller
		S.LPFRadiusMin = MaxDist * 0.25f;
		S.LPFRadiusMax = MaxDist;
		S.LPFFrequencyAtMin = 20000.f;
		S.LPFFrequencyAtMax = 2500.f;
		S.bEnableOcclusion = false;
		GSnd.Attenuations.Add(Key, A);
		return A;
	}

	USoundConcurrency* GetConcurrency(int32 Group)
	{
		Group = FMath::Clamp(Group, 0, 2);
		USoundConcurrency*& C = GSnd.Concurrency[Group];
		if (!C)
		{
			static const int32 MaxCounts[3] = { 24, 8, 14 };
			C = NewObject<USoundConcurrency>(GetTransientPackage());
			if (!C) return nullptr;
			C->AddToRoot();
			C->Concurrency.MaxCount = MaxCounts[Group];
			C->Concurrency.bLimitToOwner = false;
			C->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopQuietest;
			C->Concurrency.VoiceStealReleaseTime = 0.02f;        // short fade when a voice is stolen, no click
		}
		return C;
	}

#if !UE_BUILD_SHIPPING
	/** -OPSoundLog: one log line per played sound (events are logged even without an audio device). */
	void LogSound(EOPSound S, bool b3D, const FVector& L)
	{
		static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPSoundLog"));
		if (!bOn) return;
		static const TCHAR* Names[] = { TEXT("ShotPistol"), TEXT("ShotHeavyPistol"), TEXT("ShotSMG"), TEXT("ShotQuiet"), TEXT("ShotHeavy"), TEXT("ShotSniper"),
			TEXT("Reload"), TEXT("Draw"), TEXT("DryFire"), TEXT("Step"), TEXT("Land"), TEXT("HitBody"), TEXT("HitHead"), TEXT("Kill"), TEXT("Break"),
			TEXT("SmokePop"), TEXT("FlashPop"), TEXT("ChargeBeep"), TEXT("Explosion"), TEXT("BombBeep"), TEXT("BombPlanted"), TEXT("Defused"),
			TEXT("RoundStart"), TEXT("RoundWin"), TEXT("RoundLose"), TEXT("Buy") };
		static_assert(UE_ARRAY_COUNT(Names) == NumSounds, "sound names");
		UE_LOG(LogTemp, Display, TEXT("OPSND %s %s %s t=%.3f"), Names[(int32)S], b3D ? TEXT("3D") : TEXT("2D"), *L.ToString(), FPlatformTime::Seconds());
	}
#endif

	UWorld* ResolveWorld(const UObject* Ctx)
	{
		if (!Ctx || !GEngine) return nullptr;
		UWorld* W = GEngine->GetWorldFromContextObject(Ctx, EGetWorldErrorMode::ReturnNull);
		if (!W || W->bIsTearingDown || !W->bAllowAudioPlayback || W->IsNetMode(NM_DedicatedServer)) return nullptr;
		return W;
	}

	float Jitter(EOPSound Sound)
	{
		switch (Sound)
		{
		case EOPSound::ShotPistol: case EOPSound::ShotHeavyPistol: case EOPSound::ShotSMG:
		case EOPSound::ShotQuiet:  case EOPSound::ShotHeavy:       case EOPSound::ShotSniper:
			return FMath::FRandRange(0.97f, 1.03f);
		case EOPSound::HitBody:     return FMath::FRandRange(0.94f, 1.06f);
		default:                    return 1.f;
		}
	}
}

void OPWarmUpSounds()
{
	if (!CanUseAudio()) return;
	for (int32 i = 0; i < StepWaves; ++i) GetStepWave(i);
	for (int32 i = 0; i < NumSounds; ++i)
	{
		GetWave((EOPSound)i);
		GetConcurrency(Info((EOPSound)i).Group);
		GetAttenuation(Info((EOPSound)i).MaxDist);
	}
}

void OPPlaySound(const UObject* WorldContext, EOPSound Sound, const FVector& Location, float Volume, float Pitch)
{
	if (Sound >= EOPSound::MAX || Volume <= 0.f) return;
	if (!ResolveWorld(WorldContext)) return;
#if !UE_BUILD_SHIPPING
	LogSound(Sound, true, Location);
#endif
	if (!CanUseAudio()) return;
	USoundWavePCMBuffer* Wave = GetWave(Sound);
	if (!Wave) return;
	const FOPSoundInfo& I = Info(Sound);
	UGameplayStatics::PlaySoundAtLocation(WorldContext, Wave, Location, FRotator::ZeroRotator,
		Volume * I.Volume * OPSoundGain((uint8)Sound), FMath::Clamp(Pitch, 0.1f, 4.f) * Jitter(Sound), 0.f,
		GetAttenuation(I.MaxDist), GetConcurrency(I.Group), nullptr, nullptr);
}

void OPPlaySound2D(const UObject* WorldContext, EOPSound Sound, float Volume, float Pitch)
{
	if (Sound >= EOPSound::MAX || Volume <= 0.f) return;
	if (!ResolveWorld(WorldContext)) return;
#if !UE_BUILD_SHIPPING
	LogSound(Sound, false, FVector::ZeroVector);
#endif
	if (!CanUseAudio()) return;
	USoundWavePCMBuffer* Wave = GetWave(Sound);
	if (!Wave) return;
	const FOPSoundInfo& I = Info(Sound);
	UGameplayStatics::PlaySound2D(WorldContext, Wave, Volume * I.Volume * OPSoundGain((uint8)Sound), FMath::Clamp(Pitch, 0.1f, 4.f) * Jitter(Sound), 0.f,
		GetConcurrency(I.Group), nullptr, false);
}

void OPPlayStep(const UObject* WorldContext, const FOPStep& P, const FVector& Location, bool bOwn, float Volume)
{
	if (Volume <= 0.f || !ResolveWorld(WorldContext)) return;
	const EOPSound Id = P.bLand ? EOPSound::Land : EOPSound::Step;
#if !UE_BUILD_SHIPPING
	LogSound(Id, !bOwn, Location);
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("OPSoundLog"));
	if (bLog) UE_LOG(LogTemp, Display, TEXT("OPSTEP %s %s %s take %d"), P.bLand ? TEXT("land") : TEXT("step"), P.bWood ? TEXT("wood") : TEXT("stone"), P.bLeft ? TEXT("L") : TEXT("R"), P.Take % (P.bLand ? LandTakes : StepTakes));
#endif
	if (!CanUseAudio()) return;
	USoundWavePCMBuffer* Wave = GetStepWave(P.bLand ? LandIndex(P.bWood, P.Take % LandTakes) : StepIndex(P.bWood, P.bLeft, P.Take % StepTakes));
	if (!Wave) return;
	const FOPSoundInfo& I = Info(Id);
	const float V = Volume * I.Volume * OPSoundGain((uint8)Id) * FMath::FRandRange(0.85f, 1.f), Pitch = FMath::FRandRange(0.97f, 1.03f);
	if (bOwn) UGameplayStatics::PlaySound2D(WorldContext, Wave, V, Pitch, 0.f, GetConcurrency(I.Group), nullptr, false);
	else UGameplayStatics::PlaySoundAtLocation(WorldContext, Wave, Location, FRotator::ZeroRotator, V, Pitch, 0.f, GetAttenuation(I.MaxDist), GetConcurrency(I.Group), nullptr, nullptr);
}

#if !UE_BUILD_SHIPPING
/** "op.StepWav": writes every take to Saved/Kroki as .wav, to listen to them and to look at them outside the game. */
static FAutoConsoleCommand GStepWav(TEXT("op.StepWav"), TEXT("Writes all footstep takes to Saved/Kroki"), FConsoleCommandDelegate::CreateLambda([]
{
	for (int32 i = 0; i < StepWaves; ++i)
	{
		const TArray<int16> Pcm = BuildStep(i);
		TArray<uint8> Wav;
		SerializeWaveFile(Wav, (const uint8*)Pcm.GetData(), Pcm.Num() * sizeof(int16), 1, OPSampleRate);
		const bool bLand = i >= 4 * StepTakes; const int32 K = bLand ? (i - 4 * StepTakes) / LandTakes : i / StepTakes;
		const FString Name = bLand ? FString::Printf(TEXT("skok_%s_%d"), K ? TEXT("deski") : TEXT("bruk"), (i - 4 * StepTakes) % LandTakes)
			: FString::Printf(TEXT("krok_%s_%s_%d"), K >= 2 ? TEXT("deski") : TEXT("bruk"), (K & 1) ? TEXT("P") : TEXT("L"), i % StepTakes);
		FFileHelper::SaveArrayToFile(Wav, *(FPaths::ProjectSavedDir() / TEXT("Kroki") / (Name + TEXT(".wav"))));
	}
	UE_LOG(LogTemp, Display, TEXT("OPSND wrote %d footstep takes"), StepWaves);
}));
#endif

EOPSound OPShotSound(EOPWeaponId Id)
{
	switch (Id)
	{
	case EOPWeaponId::HeavyPistol: return EOPSound::ShotHeavyPistol;
	case EOPWeaponId::SMG:         return EOPSound::ShotSMG;
	case EOPWeaponId::QuietRifle:  return EOPSound::ShotQuiet;
	case EOPWeaponId::HeavyRifle:  return EOPSound::ShotHeavy;
	case EOPWeaponId::Sniper:      return EOPSound::ShotSniper;
	default:                       return EOPSound::ShotPistol;
	}
}

bool OPIsLocalPlayerPawn(const APawn* Pawn)
{
	if (!Pawn) return false;
	const APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	return PC && PC->IsLocalController();
}
