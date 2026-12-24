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
	// Real recordings (Content/Sounds/kroki.bin): running in heavy boots on paving slabs, concrete and wood, cut into single steps.
	// Source and licence (CC0): Docs/stan/dzwieki.md. The file is made by Scripts/make_steps.py.

	constexpr int32 StepSurfaces = 3, StepTakes = 6, LandTakes = 3, StepWaves = StepSurfaces * (2 * StepTakes + LandTakes);

	/** Steps [surface][foot][take], then landings [surface][take]. */
	int32 StepIndex(int32 Surface, bool bLeft, int32 Take) { return (Surface * 2 + (bLeft ? 0 : 1)) * StepTakes + Take; }
	int32 LandIndex(int32 Surface, int32 Take) { return StepSurfaces * 2 * StepTakes + Surface * LandTakes + Take; }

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
		bool bStepsRead = false;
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

	/** Reads all steps at once (1.2 MB, at the loading screen). */
	void LoadSteps()
	{
		if (GSnd.bStepsRead) return;
		GSnd.bStepsRead = true;
		TArray<uint8> File;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Sounds/kroki.bin");
		if (!FFileHelper::LoadFileToArray(File, *Path) || File.Num() < 12 || FMemory::Memcmp(File.GetData(), "OPST", 4) != 0)
		{
			UE_LOG(LogTemp, Error, TEXT("OPSND footsteps missing or damaged: %s"), *Path);
			return;
		}
		int32 Count = 0, Rate = 0, At = 12, Got = 0;
		FMemory::Memcpy(&Count, &File[4], 4); FMemory::Memcpy(&Rate, &File[8], 4);
		for (int32 i = 0; i < Count && At + 8 <= File.Num(); ++i)
		{
			const int32 Surface = File[At], Kind = File[At + 1], Foot = File[At + 2], Take = File[At + 3];
			int32 N = 0; FMemory::Memcpy(&N, &File[At + 4], 4); At += 8;
			if (N <= 0 || N > (File.Num() - At) / 2) break;
			if (Surface < StepSurfaces && Take < (Kind ? LandTakes : StepTakes))
			{
				TArray<int16> Pcm; Pcm.SetNumUninitialized(N); FMemory::Memcpy(Pcm.GetData(), &File[At], N * 2);
				USoundWavePCMBuffer*& Wave = GSnd.Steps[Kind ? LandIndex(Surface, Take) : StepIndex(Surface, Foot == 0, Take)];
				if (!Wave)
				{
					Wave = NewObject<USoundWavePCMBuffer>(GetTransientPackage());
					Wave->AddToRoot();
					Wave->SetPCMData(MoveTemp(Pcm), 1, Rate);
					++Got;
				}
			}
			At += N * 2;
		}
		UE_LOG(LogTemp, Display, TEXT("OPSND %d of %d footsteps read"), Got, StepWaves);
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
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPSoundLog"))) LoadSteps();   // the file is checked in silent runs too
#endif
	if (!CanUseAudio()) return;
	LoadSteps();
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
	if (bLog) UE_LOG(LogTemp, Display, TEXT("OPSTEP %s %s %s take %d"), P.bLand ? TEXT("land") : TEXT("step"), P.Surface == 2 ? TEXT("wood") : (P.Surface ? TEXT("concrete") : TEXT("paving")), P.bLeft ? TEXT("L") : TEXT("R"), P.Take % (P.bLand ? LandTakes : StepTakes));
#endif
	if (!CanUseAudio()) return;
	LoadSteps();
	const int32 Sf = FMath::Clamp((int32)P.Surface, 0, StepSurfaces - 1);
	USoundWavePCMBuffer* Wave = GSnd.Steps[P.bLand ? LandIndex(Sf, P.Take % LandTakes) : StepIndex(Sf, P.bLeft, P.Take % StepTakes)];
	if (!Wave) return;
	const FOPSoundInfo& I = Info(Id);
	const float V = Volume * I.Volume * OPSoundGain((uint8)Id) * FMath::FRandRange(0.85f, 1.f), Pitch = FMath::FRandRange(0.97f, 1.03f);
	if (bOwn) UGameplayStatics::PlaySound2D(WorldContext, Wave, V, Pitch, 0.f, GetConcurrency(I.Group), nullptr, false);
	else UGameplayStatics::PlaySoundAtLocation(WorldContext, Wave, Location, FRotator::ZeroRotator, V, Pitch, 0.f, GetAttenuation(I.MaxDist), GetConcurrency(I.Group), nullptr, nullptr);
}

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
