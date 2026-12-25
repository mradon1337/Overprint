#include "OPLight.h"
#include "OPLightContact.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "TextureResource.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "Async/ParallelFor.h"
#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Math/Float16.h"

namespace
{
	constexpr float OPL_VoxCm = 25.f;      // occupancy voxel (= breakable block)
	constexpr int32 OPL_VPerCell = 4;      // voxels per 100 cm map cell
	constexpr int32 OPL_PerProbe = 2;      // voxels per probe axis (50 cm probes)
	constexpr int32 OPL_K = 8;             // probe layers of 50 cm that follow the floor (4 m above the floor of the column)
	constexpr int32 OPL_Coef = 12;         // 3 colour channels x (a0, ax, ay, az)
	enum : uint8 { VFree = 0, VWall = 1, VCrate = 2, VBreak = 3, VFloor = 4 };

	struct FOPLRng
	{
		uint64 S;
		explicit FOPLRng(uint64 Seed) : S(Seed * 6364136223846793005ull + 1442695040888963407ull) { Next(); Next(); }
		uint32 Next() { S = S * 6364136223846793005ull + 1442695040888963407ull; const uint32 X = (uint32)(((S >> 18u) ^ S) >> 27u); const uint32 R = (uint32)(S >> 59u); return (X >> R) | (X << ((-(int32)R) & 31)); }
		float F() { return (Next() >> 8) * (1.f / 16777216.f); }
	};
	const TCHAR* OPL_TexPath[6] = { TEXT("/Game/Light/T_LightVolR.T_LightVolR"), TEXT("/Game/Light/T_LightVolG.T_LightVolG"), TEXT("/Game/Light/T_LightVolB.T_LightVolB"), TEXT("/Game/Light/T_LightVolF.T_LightVolF"),
		TEXT("/Game/Light/T_Contact.T_Contact"), TEXT("/Game/Light/T_ContactWide.T_ContactWide") };
	constexpr int32 OPL_Stages = 6;
}

struct UOPLightSubsystem::FImpl
{
	FOPLightParams P;
	FVector3f Origin = FVector3f::ZeroVector;   // world cm of voxel 0 (z = 0 = world floor datum)
	int32 GW = 0, GH = 0, VX = 0, VY = 0, VZ = 0, PX = 0, PY = 0;
	TArray<uint8> Vox;
	FOPContact Contact;       // fine occupancy of the dressed town: lantern shadows and contact darkening
	bool bLampShadows = true;
	TArray<int16> ColFV;      // per map cell: voxel index of the floor the probes of that column follow
	TArray<FVector3f> Alb[4];
	TArray<float> Data;       // [probe][12], probe = x + PX * (y + PY * k)
	TArray<uint8> Valid;      // 1 = probe has free space, baked
	TArray<FFloat16> Half[4]; // upload copies (R, G, B, floor), RGBA16F
	FVector3f ToSun = FVector3f(0, 0, 1), SunE = FVector3f::ZeroVector, SkyZ = FVector3f::ZeroVector, SkyH = FVector3f::ZeroVector;
	uint32 HashV = 0; bool bFromCache = false; double BakeMs = 0; int32 ValidCount = 0;
	// background job (initial bake)
	TFuture<void> Job; TSharedPtr<TAtomic<bool>> JobDone;
	// dynamic update
	TArray<TWeakObjectPtr<const AOPBreakable>> Pending;
	TFuture<void> UpJob; bool bUpRunning = false;
	FIntVector UpMin, UpMax;
	double LastUpload = 0; bool bUploadDue = false;
	float LastRegionMs = 0.f;
	int32 Updates = 0;

	int32 VIdx(int32 X, int32 Y, int32 Z) const { return X + VX * (Y + (int64)VY * Z); }
	int32 PIdx(int32 X, int32 Y, int32 Z) const { return X + PX * (Y + PY * Z); }
	int32 ColOfProbe(int32 X, int32 Y) const { return (Y / 2) * GW + (X / 2); }   // map cell of a probe column (probes are 50 cm, cells 100 cm)

	struct FHit { float T; uint8 Kind; int32 CX, CY; FVector3f N; };

	/** true = hit within MaxT. Positions in voxel units from Origin. */
	bool Trace(const FVector3f& O, const FVector3f& D, float MaxT, FHit& H) const
	{
		int32 ix = FMath::FloorToInt(O.X), iy = FMath::FloorToInt(O.Y), iz = FMath::FloorToInt(O.Z);
		const int32 sx = D.X > 0 ? 1 : -1, sy = D.Y > 0 ? 1 : -1, sz = D.Z > 0 ? 1 : -1;
		const float INF = TNumericLimits<float>::Max();
		const float dx = FMath::Abs(D.X) > 1e-8f ? 1.f / FMath::Abs(D.X) : INF, dy = FMath::Abs(D.Y) > 1e-8f ? 1.f / FMath::Abs(D.Y) : INF, dz = FMath::Abs(D.Z) > 1e-8f ? 1.f / FMath::Abs(D.Z) : INF;
		float tx = dx == INF ? INF : ((sx > 0 ? (ix + 1 - O.X) : (O.X - ix)) * dx);
		float ty = dy == INF ? INF : ((sy > 0 ? (iy + 1 - O.Y) : (O.Y - iy)) * dy);
		float tz = dz == INF ? INF : ((sz > 0 ? (iz + 1 - O.Z) : (O.Z - iz)) * dz);
		float t = 0.f; int32 Axis = -1;
		for (;;)
		{
			if (ix < 0 || iy < 0 || ix >= VX || iy >= VY || iz >= VZ) return false; // left the scene upwards / sideways: sky
			if (iz < 0) { H.T = t; H.Kind = VFloor; H.N = FVector3f(0, 0, 1); H.CX = FMath::Clamp(ix / OPL_VPerCell, 0, GW - 1); H.CY = FMath::Clamp(iy / OPL_VPerCell, 0, GH - 1); return true; }
			const uint8 V = Vox[VIdx(ix, iy, iz)];
			if (V)
			{
				H.T = t; H.Kind = V; H.CX = ix / OPL_VPerCell; H.CY = iy / OPL_VPerCell;
				H.N = FVector3f::ZeroVector;
				if (Axis == 0) H.N.X = -sx; else if (Axis == 1) H.N.Y = -sy; else if (Axis == 2) H.N.Z = -sz; else H.N = -D;
				return true;
			}
			const float tn = FMath::Min(tx, FMath::Min(ty, tz));
			if (tn > MaxT) return false;
			if (tn == tx) { ix += sx; tx += dx; Axis = 0; t = tn; }
			else if (tn == ty) { iy += sy; ty += dy; Axis = 1; t = tn; }
			else { iz += sz; tz += dz; Axis = 2; t = tn; }
		}
	}

	FVector3f Sky(const FVector3f& D) const
	{
		const float T = FMath::Sqrt(FMath::Clamp(D.Z, 0.f, 1.f));
		return FMath::Lerp(SkyH, SkyZ, T);
	}

	FVector3f AlbedoAt(const FHit& H) const
	{
		const int32 C = FMath::Clamp(H.CY, 0, GH - 1) * GW + FMath::Clamp(H.CX, 0, GW - 1);
		return Alb[H.Kind == VFloor ? 0 : (H.Kind < 4 ? H.Kind : 1)][C];
	}

	static void Basis(const FVector3f& N, FVector3f& T, FVector3f& B)
	{
		const FVector3f U = FMath::Abs(N.Z) < 0.9f ? FVector3f(0, 0, 1) : FVector3f(1, 0, 0);
		T = FVector3f::CrossProduct(U, N).GetSafeNormal(); B = FVector3f::CrossProduct(N, T);
	}

	FVector3f Li(FVector3f O, FVector3f D, int32 Depth, FOPLRng& R) const
	{
		FHit H;
		if (!Trace(O, D, 1e9f, H)) return Sky(D);
		const FVector3f Alb3 = AlbedoAt(H);
		const FVector3f Pt = O + D * H.T + H.N * 0.02f;
		FVector3f Lo = FVector3f::ZeroVector;
		const float NdL = FVector3f::DotProduct(H.N, ToSun);
		if (NdL > 0.f)
		{
			FHit S;
			if (!Trace(Pt, ToSun, 1e9f, S)) Lo += SunE * (NdL / PI * P.SunBounce);
		}
		if (Depth < P.Bounces)
		{
			FVector3f T, B; Basis(H.N, T, B);
			const float u = R.F(), v = R.F(); const float r = FMath::Sqrt(u), ph = 2.f * PI * v;
			const FVector3f Dir = T * (r * FMath::Cos(ph)) + B * (r * FMath::Sin(ph)) + H.N * FMath::Sqrt(FMath::Max(0.f, 1.f - u));
			Lo += Li(Pt, Dir, Depth + 1, R);
		}
		else Lo += (SkyZ + SkyH) * 0.5f * P.EndFill;
		return FVector3f(Alb3.X * Lo.X, Alb3.Y * Lo.Y, Alb3.Z * Lo.Z);
	}

	bool ProbeStart(int32 X, int32 Y, int32 K, FVector3f& Pos) const
	{
		const int32 Z0 = ColFV[ColOfProbe(X, Y)] + K * OPL_PerProbe;
		FVector3f Sum = FVector3f::ZeroVector; int32 N = 0;
		for (int32 k = 0; k < OPL_PerProbe; ++k) for (int32 j = 0; j < OPL_PerProbe; ++j) for (int32 i = 0; i < OPL_PerProbe; ++i)
		{
			const int32 vx = X * OPL_PerProbe + i, vy = Y * OPL_PerProbe + j, vz = Z0 + k;
			if (vz >= VZ || !Vox[VIdx(vx, vy, vz)]) { Sum += FVector3f(vx + 0.5f, vy + 0.5f, vz + 0.5f); ++N; }
		}
		if (!N) return false;
		Pos = Sum / (float)N; return true;
	}

	void BakeProbe(int32 X, int32 Y, int32 K)
	{
		const int32 Pi = PIdx(X, Y, K);
		float* Out = &Data[(int64)Pi * OPL_Coef];
		FVector3f O;
		if (!ProbeStart(X, Y, K, O)) { Valid[Pi] = 0; return; }
		Valid[Pi] = 1;
		FOPLRng R(Pi * 2654435761u + 17u);
		const FQuat4f Q = FQuat4f(FVector3f(R.F() - 0.5f, R.F() - 0.5f, R.F() - 0.5f).GetSafeNormal(), R.F() * 2.f * PI);
		const int32 N = P.Rays;
		FVector3f A0 = FVector3f::ZeroVector, AX = FVector3f::ZeroVector, AY = FVector3f::ZeroVector, AZ = FVector3f::ZeroVector;
		for (int32 i = 0; i < N; ++i)
		{
			const float z = 1.f - 2.f * (i + 0.5f) / N, rr = FMath::Sqrt(1.f - z * z), ph = i * 2.39996323f;
			const FVector3f D = Q.RotateVector(FVector3f(rr * FMath::Cos(ph), rr * FMath::Sin(ph), z));
			const FVector3f L = Li(O, D, 1, R);
			A0 += L; AX += L * D.X; AY += L * D.Y; AZ += L * D.Z;
		}
		const float Inv = 1.f / N * P.Gain;
		const FVector3f* Ch[4] = { &A0, &AX, &AY, &AZ };
		for (int32 c = 0; c < 3; ++c)
		{
			Out[c * 4 + 0] = (*Ch[0])[c] * Inv;
			for (int32 a = 1; a < 4; ++a) Out[c * 4 + a] = (*Ch[a])[c] * Inv * 2.f; // cosine-convolved L1: E/pi = a0 + 2 * mean(L w) . n
		}
		// direct light of the lanterns: a soft clamped-cosine lobe towards each visible lamp
		for (const FOPLampDesc& Lm : P.Lamps)
		{
			const FVector3f V = (Lm.Pos - (FVector3f)Origin) / OPL_VoxCm - O;
			const float Dv = V.Size(), Dm = Dv * OPL_VoxCm / 100.f;
			if (Dm > Lm.RadiusM) continue;
			const FVector3f Dir = V / FMath::Max(Dv, 1e-3f);
			FHit H;
			if (Trace(O, Dir, Dv - 0.5f, H)) continue;
			// props, stalls, awnings (fine grid): soft, never fully black; the first 25 cm and the lantern's own surroundings do not count
			float Through = 1.f;
			if (bLampShadows && Contact.Occ.Num())
			{
				const FVector3f W0 = Origin + O * OPL_VoxCm;
				int32 Hits = 0;
				for (float T = 25.f; T < Dv * OPL_VoxCm - 55.f && Hits < 3; T += 10.f) Hits += Contact.Solid(W0 + Dir * T) ? 1 : 0;
				Through = 1.f - 0.28f * Hits;
			}
			const float Fall = FMath::Square(1.f - FMath::Square(Dm / Lm.RadiusM)) / (1.f + 0.5f * Dm * Dm) * Through;
			const FVector3f E(Lm.Color.R * Fall, Lm.Color.G * Fall, Lm.Color.B * Fall);
			for (int32 c = 0; c < 3; ++c)
			{
				Out[c * 4 + 0] += E[c] * 0.35f;
				for (int32 a = 0; a < 3; ++a) Out[c * 4 + 1 + a] += E[c] * 0.55f * Dir[a];
			}
		}
	}

	/** Fills probes inside solid with the nearest baked values, then softens baked probes slightly (only valid neighbours). */
	void Fill(const FIntVector& Mn, const FIntVector& Mx)
	{
		TArray<uint8> Done = Valid;
		for (int32 Pass = 0; Pass < 6; ++Pass)
		{
			TArray<uint8> New = Done;
			for (int32 z = Mn.Z; z <= Mx.Z; ++z) for (int32 y = Mn.Y; y <= Mx.Y; ++y) for (int32 x = Mn.X; x <= Mx.X; ++x)
			{
				const int32 I = PIdx(x, y, z);
				if (Done[I]) continue;
				float Acc[OPL_Coef] = {}; int32 n = 0;
				static const int32 D6[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
				for (auto& d : D6)
				{
					const int32 nx = x + d[0], ny = y + d[1], nz = z + d[2];
					if (nx < 0 || ny < 0 || nz < 0 || nx >= PX || ny >= PY || nz >= OPL_K) continue;
					const int32 J = PIdx(nx, ny, nz);
					if (!Done[J]) continue;
					for (int32 k = 0; k < OPL_Coef; ++k) Acc[k] += Data[(int64)J * OPL_Coef + k];
					++n;
				}
				if (!n) continue;
				for (int32 k = 0; k < OPL_Coef; ++k) Data[(int64)I * OPL_Coef + k] = Acc[k] / n;
				New[I] = 1;
			}
			Done = New;
		}
		// soften: valid probes are blended with their valid neighbours (kills most of the Monte Carlo noise)
		TArray<float> Src = Data;
		for (int32 z = Mn.Z; z <= Mx.Z; ++z) for (int32 y = Mn.Y; y <= Mx.Y; ++y) for (int32 x = Mn.X; x <= Mx.X; ++x)
		{
			const int32 I = PIdx(x, y, z);
			if (!Valid[I]) continue;
			float Acc[OPL_Coef]; float W = 2.f;
			for (int32 k = 0; k < OPL_Coef; ++k) Acc[k] = Src[(int64)I * OPL_Coef + k] * 2.f;
			for (int32 dz = -1; dz <= 1; ++dz) for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				if (!dx && !dy && !dz) continue;
				const int32 nx = x + dx, ny = y + dy, nz = z + dz;
				if (nx < 0 || ny < 0 || nz < 0 || nx >= PX || ny >= PY || nz >= OPL_K) continue;
				const int32 J = PIdx(nx, ny, nz);
				if (!Valid[J]) continue;
				const float w = (dx && dy && dz) ? 0.25f : ((!dx + !dy + !dz) == 2 ? 1.f : 0.5f);
				for (int32 k = 0; k < OPL_Coef; ++k) Acc[k] += Src[(int64)J * OPL_Coef + k] * w;
				W += w;
			}
			for (int32 k = 0; k < OPL_Coef; ++k) Data[(int64)I * OPL_Coef + k] = Acc[k] / W;
		}
	}

	void BakeBox(const FIntVector& Mn, const FIntVector& Mx)
	{
		const int32 NX = Mx.X - Mn.X + 1, NY = Mx.Y - Mn.Y + 1, NZ = Mx.Z - Mn.Z + 1;
		ParallelFor(NX * NY * NZ, [&](int32 I)
		{
			const int32 x = Mn.X + I % NX, y = Mn.Y + (I / NX) % NY, z = Mn.Z + I / (NX * NY);
			BakeProbe(x, y, z);
		});
		Fill(Mn, Mx);
	}

	/** half-float upload copies of a probe box (all layers) */
	void ToHalf(const FIntVector& Mn, const FIntVector& Mx)
	{
		for (int32 z = Mn.Z; z <= Mx.Z; ++z) for (int32 y = Mn.Y; y <= Mx.Y; ++y) for (int32 x = Mn.X; x <= Mx.X; ++x)
		{
			const int64 p = PIdx(x, y, z);
			for (int32 c = 0; c < 3; ++c) for (int32 a = 0; a < 4; ++a) Half[c][p * 4 + a] = FFloat16(Data[p * OPL_Coef + c * 4 + a]);
		}
	}
	void FloorHalf()
	{
		Half[3].SetNumZeroed((int64)PX * PY * 4);
		for (int32 y = 0; y < PY; ++y) for (int32 x = 0; x < PX; ++x) Half[3][((int64)y * PX + x) * 4] = FFloat16((float)ColFV[ColOfProbe(x, y)] * OPL_VoxCm);
	}

	uint32 Hash() const
	{
		uint32 H = FCrc::MemCrc32(Vox.GetData(), Vox.Num());
		H = FCrc::MemCrc32(&P, STRUCT_OFFSET(FOPLightParams, Lamps), H);
		if (P.Lamps.Num()) H = FCrc::MemCrc32(P.Lamps.GetData(), P.Lamps.Num() * sizeof(FOPLampDesc), H);
		H = FCrc::MemCrc32(ColFV.GetData(), ColFV.Num() * sizeof(int16), H);
		for (int32 k = 0; k < 4; ++k) H = FCrc::MemCrc32(Alb[k].GetData(), Alb[k].Num() * sizeof(FVector3f), H);
		return H ^ 0x4F504C32u;
	}
};

// ------------------------------------------------------------------------------------------------

bool UOPLightSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && W->IsGameWorld() && W->GetNetMode() != NM_DedicatedServer;
}

UOPLightSubsystem* UOPLightSubsystem::Get(const UWorld* W) { return W ? W->GetSubsystem<UOPLightSubsystem>() : nullptr; }

void UOPLightSubsystem::Deinitialize()
{
	if (Impl.IsValid())
	{
		if (Impl->JobDone.IsValid()) { Impl->Job.Wait(); }
		if (Impl->bUpRunning) Impl->UpJob.Wait();
	}
	bReady = bBaking = false;
	Super::Deinitialize();
}

void UOPLightSubsystem::Build(AOPMap* Map, const FOPLightParams& P, TFunction<FLinearColor(int32, int32, EOPSurf)> Albedo)
{
	if (!Map) return;
	const double T0 = FPlatformTime::Seconds();
	Map->EnsureGrid();
	Impl = MakeShared<FImpl>();
	FImpl& I = *Impl;
	I.P = P;
	I.GW = AOPMap::GW; I.GH = AOPMap::GH;
	I.VX = I.GW * OPL_VPerCell; I.VY = I.GH * OPL_VPerCell;
	I.PX = I.VX / OPL_PerProbe; I.PY = I.VY / OPL_PerProbe;
	I.Origin = FVector3f(-I.GW * 50.f, -I.GH * 50.f, 0.f);
	I.ToSun = FVector3f(P.ToSun.GetSafeNormal());
	const FLinearColor SE = P.SunRadiometry;
	I.SunE = FVector3f(SE.R, SE.G, SE.B); I.SkyZ = FVector3f(P.SkyZenith.R, P.SkyZenith.G, P.SkyZenith.B); I.SkyH = FVector3f(P.SkyHorizon.R, P.SkyHorizon.G, P.SkyHorizon.B);
	const int32 NC = I.GW * I.GH;
	for (int32 k = 0; k < 4; ++k) I.Alb[k].SetNumUninitialized(NC);
	for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
		for (int32 k = 0; k < 4; ++k)
		{
			const FLinearColor C = OPLinear(Albedo(x, y, (EOPSurf)k));
			// bounce albedo: desaturated and clamped, so coloured paint does not turn the whole shade into that colour
			FVector3f A(C.R, C.G, C.B);
			const float L = A.X * 0.2126f + A.Y * 0.7152f + A.Z * 0.0722f;
			A = FVector3f(L, L, L) + (A - FVector3f(L, L, L)) * P.AlbedoSat;
			A = FVector3f(FMath::Clamp(A.X, 0.f, P.AlbedoMax), FMath::Clamp(A.Y, 0.f, P.AlbedoMax), FMath::Clamp(A.Z, 0.f, P.AlbedoMax));
			I.Alb[k][y * I.GW + x] = A;
		}

	// ---- heights: floor voxel per cell, wall tops (floor of the highest open neighbour + building height, as AOPMap::BuildGrid does it)
	auto IsWall = [&](int32 x, int32 y) { return Map->GetCell(x, y) == '#'; };
	TArray<int16> FloorV; FloorV.Init(0, NC);
	TArray<int32> TopV; TopV.Init(0, NC);   // wall top in voxels, 0 for open cells
	int32 MaxTop = 16;
	for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
		FloorV[y * I.GW + x] = (int16)FMath::RoundToInt(Map->FloorZ(x, y) / OPL_VoxCm);
	TArray<int16> ColFV; ColFV.Init(0, NC);
	for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
	{
		const int32 C = y * I.GW + x;
		if (!IsWall(x, y)) { ColFV[C] = FloorV[C]; continue; }
		int32 Best = -1;
		for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			if ((dx || dy) && x + dx >= 0 && y + dy >= 0 && x + dx < I.GW && y + dy < I.GH && !IsWall(x + dx, y + dy)) Best = FMath::Max<int32>(Best, FloorV[(y + dy) * I.GW + x + dx]);
		const int32 Bm = Map->BuildingHeightM(x, y);
		if (Best >= 0) { ColFV[C] = (int16)Best; TopV[C] = Best + FMath::Max(Bm > 0 ? Bm : 4, 4) * 4; }
	}
	for (int32 Pass = 0; Pass < 2; ++Pass)    // wall cells not touching open space: take the neighbours' top / floor so the mass is solid and probes follow a sane floor
	{
		TArray<int32> T2 = TopV; TArray<int16> F2 = ColFV;
		for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
		{
			const int32 C = y * I.GW + x;
			if (!IsWall(x, y) || TopV[C] > 0) continue;
			int32 T = 0, F = 0;
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
				if ((dx || dy) && x + dx >= 0 && y + dy >= 0 && x + dx < I.GW && y + dy < I.GH && TopV[(y + dy) * I.GW + x + dx] > 0) { T = FMath::Max(T, TopV[(y + dy) * I.GW + x + dx]); F = FMath::Max<int32>(F, ColFV[(y + dy) * I.GW + x + dx]); }
			if (T > 0) { T2[C] = T; F2[C] = (int16)F; }
		}
		TopV = T2; ColFV = F2;
	}
	for (int32 C = 0; C < NC; ++C) { MaxTop = FMath::Max(MaxTop, TopV[C]); MaxTop = FMath::Max<int32>(MaxTop, FloorV[C] + 18); }
	I.VZ = MaxTop + 2;
	I.ColFV = ColFV;

	I.Vox.Init(0, (int64)I.VX * I.VY * I.VZ);
	auto FillBox = [&I](int32 X0, int32 Y0, int32 X1, int32 Y1, int32 Z0, int32 Z1, uint8 V)
	{
		Z1 = FMath::Min(Z1, I.VZ);
		for (int32 z = Z0; z < Z1; ++z) for (int32 y = Y0; y < Y1; ++y) for (int32 x = X0; x < X1; ++x) I.Vox[I.VIdx(x, y, z)] = V;
	};
	TArray<uint8> Used; Used.Init(0, NC);
	for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
	{
		const char C = Map->GetCell(x, y);
		const int32 Cell = y * I.GW + x;
		const int32 F = FloorV[Cell];
		if (C == '#') { FillBox(x * 4, y * 4, x * 4 + 4, y * 4 + 4, 0, FMath::Max(TopV[Cell], 16), VWall); continue; }
		FillBox(x * 4, y * 4, x * 4 + 4, y * 4 + 4, 0, F, VFloor);
		if (C == 'c') FillBox(x * 4, y * 4, x * 4 + 4, y * 4 + 4, F, F + 4, VCrate);
		else if (C == 'C') FillBox(x * 4, y * 4, x * 4 + 4, y * 4 + 4, F, F + 8, VCrate);
		else if (C == 'F') FillBox(x * 4, y * 4, x * 4 + 4, y * 4 + 4, F, F + 5, VCrate);
		else if (C == 'k') FillBox(x * 4, y * 4, x * 4 + 4, y * 4 + 4, F, F + 4, VBreak);
		else if (C == 'w' && !Used[Cell])
		{
			int32 Len = 1;
			const bool bAlongX = Map->GetCell(x + 1, y) == 'w';
			if (bAlongX) { while (x + Len < I.GW && Map->GetCell(x + Len, y) == 'w' && !Used[Cell + Len]) ++Len; }
			else { while (y + Len < I.GH && Map->GetCell(x, y + Len) == 'w' && !Used[Cell + Len * I.GW]) ++Len; }
			for (int32 i = 0; i < Len; ++i) Used[bAlongX ? Cell + i : Cell + i * I.GW] = 1;
			if (bAlongX) FillBox(x * 4, y * 4 + 2, (x + Len) * 4, y * 4 + 3, F, F + 16, VBreak);
			else FillBox(x * 4 + 2, y * 4, x * 4 + 3, (y + Len) * 4, F, F + 16, VBreak);
		}
	}
	I.Data.SetNumZeroed((int64)I.PX * I.PY * OPL_K * OPL_Coef);
	I.Valid.Init(0, I.PX * I.PY * OPL_K);
	for (int32 c = 0; c < 3; ++c) I.Half[c].SetNumZeroed((int64)I.PX * I.PY * OPL_K * 4);
	I.FloorHalf();
	{
		float MinF = 1e9f, MaxF = -1e9f;
		for (int32 C = 0; C < NC; ++C) { const float Z = FloorV[C] * OPL_VoxCm; if (I.Vox[I.VIdx((C % I.GW) * 4, (C / I.GW) * 4, I.VZ - 1)] == VFree) { MinF = FMath::Min(MinF, Z); MaxF = FMath::Max(MaxF, Z); } }
		I.Contact.Gather(GetWorld(), MinF, MaxF + 450.f, I.GW * 50.f, I.GH * 50.f);
		I.bLampShadows = !FParse::Param(FCommandLine::Get(), TEXT("OPNoLampShadow"));
	}
	UE_LOG(LogTemp, Display, TEXT("OPLIGHT scene %dx%dx%d voxels (%.1f MB) built in %.0f ms"), I.VX, I.VY, I.VZ, I.Vox.Num() / 1048576.0, (FPlatformTime::Seconds() - T0) * 1000.0);

	bBaking = true; bReady = false; Stage = 0;
	I.JobDone = MakeShared<TAtomic<bool>>(false);
	TSharedPtr<FImpl> Keep = Impl;
	I.Job = Async(EAsyncExecution::ThreadPool, [Keep]()
	{
		FImpl& I = *Keep;
		const double T = FPlatformTime::Seconds();
		I.Contact.Rasterize();
		I.HashV = I.Hash();
		if (I.bLampShadows) I.HashV = FCrc::MemCrc32(I.Contact.Occ.GetData(), I.Contact.Occ.Num(), I.HashV);
		const FString CachePath = FPaths::ProjectSavedDir() / TEXT("OPLight") / FString::Printf(TEXT("light_%08x.bin"), I.HashV);
		TArray<uint8> Raw; bool bLoaded = false;
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPLightRebake")) && FFileHelper::LoadFileToArray(Raw, *CachePath) && Raw.Num() == I.Data.Num() * (int32)sizeof(float) + I.Valid.Num())
		{
			FMemory::Memcpy(I.Data.GetData(), Raw.GetData(), I.Data.Num() * sizeof(float));
			FMemory::Memcpy(I.Valid.GetData(), Raw.GetData() + I.Data.Num() * sizeof(float), I.Valid.Num());
			bLoaded = true;
		}
		if (!bLoaded)
		{
			I.BakeBox(FIntVector(0, 0, 0), FIntVector(I.PX - 1, I.PY - 1, OPL_K - 1));
			Raw.SetNumUninitialized(I.Data.Num() * sizeof(float) + I.Valid.Num());
			FMemory::Memcpy(Raw.GetData(), I.Data.GetData(), I.Data.Num() * sizeof(float));
			FMemory::Memcpy(Raw.GetData() + I.Data.Num() * sizeof(float), I.Valid.GetData(), I.Valid.Num());
			FFileHelper::SaveArrayToFile(Raw, *CachePath);
			// every change of the lights in the map editor makes another file of 17 MB: the eight newest are enough
			IFileManager& Fm = IFileManager::Get(); const FString Dir = FPaths::GetPath(CachePath); TArray<FString> Old; Fm.FindFiles(Old, *(Dir / TEXT("light_*.bin")), true, false);
			TArray<TPair<FDateTime, FString>> By; for (const FString& F : Old) By.Add(TPair<FDateTime, FString>(Fm.GetTimeStamp(*(Dir / F)), F));
			By.Sort([](const TPair<FDateTime, FString>& A, const TPair<FDateTime, FString>& B) { return A.Key > B.Key; });
			for (int32 i = 8; i < By.Num(); ++i) Fm.Delete(*(Dir / By[i].Value), false, false, true);
		}
		I.ToHalf(FIntVector(0, 0, 0), FIntVector(I.PX - 1, I.PY - 1, OPL_K - 1));
		for (uint8 V : I.Valid) I.ValidCount += V;
		if (FParse::Param(FCommandLine::Get(), TEXT("OPLightDump")))
			for (int32 k = 0; k < OPL_K; ++k)
			{
				const int32 Pi = I.PIdx(I.PX / 2 + 4, I.PY / 2, k);
				UE_LOG(LogTemp, Display, TEXT("OPLIGHTDUMP k=%d valid=%d R: %.3f %.3f %.3f %.3f  G: %.3f %.3f %.3f %.3f"), k, I.Valid[Pi], I.Data[Pi * 12 + 0], I.Data[Pi * 12 + 1], I.Data[Pi * 12 + 2], I.Data[Pi * 12 + 3], I.Data[Pi * 12 + 4], I.Data[Pi * 12 + 5], I.Data[Pi * 12 + 6], I.Data[Pi * 12 + 7]);
			}
		I.bFromCache = bLoaded; I.BakeMs = (FPlatformTime::Seconds() - T) * 1000.0;
		I.JobDone->Store(true);
	});
}

void UOPLightSubsystem::UpdateMpc(bool bReadyFlag)
{
	UWorld* W = GetWorld();
	if (!W || !Impl.IsValid()) return;
	if (!Mpc) Mpc = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Light/MPC_OPLight.MPC_OPLight"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mpc) return;
	UMaterialParameterCollectionInstance* Inst = W->GetParameterCollectionInstance(Mpc);
	if (!Inst) return;
	const FImpl& I = *Impl;
	static float DbgView = 0.f; static float GainOverride = -1.f; static float MinOverride = -1.f; static bool bInit = false;
	if (!bInit) { bInit = true; FParse::Value(FCommandLine::Get(), TEXT("-OPLightGain="), GainOverride); FParse::Value(FCommandLine::Get(), TEXT("-OPLightMin="), MinOverride); FParse::Value(FCommandLine::Get(), TEXT("-OPLightDbg="), DbgView); }
	const bool bHemi = FParse::Param(FCommandLine::Get(), TEXT("OPHemi"));
	Inst->SetVectorParameterValue(TEXT("LightOrigin"), FLinearColor(I.Origin.X, I.Origin.Y, 0.f, 0.f));
	Inst->SetVectorParameterValue(TEXT("LightInvExt"), FLinearColor(1.f / (I.PX * 50.f), 1.f / (I.PY * 50.f), 1.f / (OPL_K * 50.f), (bReadyFlag && !bHemi) ? 1.f : 0.f));
	const FOPContact& K = I.Contact;
	Inst->SetVectorParameterValue(TEXT("ContactOrigin"), FLinearColor(K.Origin.X, K.Origin.Y, K.Origin.Z, 0.f));
	Inst->SetVectorParameterValue(TEXT("ContactInv"), FLinearColor(1.f / (FMath::Max(K.NX, 1) * FOPContact::Vox), 1.f / (FMath::Max(K.NY, 1) * FOPContact::Vox), 1.f / (FMath::Max(K.NZ, 1) * FOPContact::Vox), bReadyFlag ? 1.f : 0.f));
	Inst->SetVectorParameterValue(TEXT("LightParams"), FLinearColor(GainOverride >= 0.f ? GainOverride : 1.f, MinOverride >= 0.f ? MinOverride : 1.f, OPLookLevel() >= 1 ? 1.f : 0.f, DbgView));
}

/** One texture per call (spread over frames): swaps the data inside the persistent asset. */
void UOPLightSubsystem::UploadStage()
{
	FImpl& I = *Impl;
	const int32 c = Stage;
	const bool bFloor = (c == 3), bContact = (c >= 4);
	const int32 Div = (c == 5) ? 2 : 1;
	const int32 SX = bContact ? I.Contact.NX / Div : I.PX, SY = bContact ? I.Contact.NY / Div : I.PY, SZ = bContact ? I.Contact.NZ / Div : (bFloor ? 1 : OPL_K);
	const int32 Bpp = bContact ? 1 : 8;
	UVolumeTexture* T = LoadObject<UVolumeTexture>(nullptr, OPL_TexPath[c], nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!T)
	{
		UE_LOG(LogTemp, Error, TEXT("OPLIGHT: placeholder asset %s missing (run Scripts/materials.sh)"), OPL_TexPath[c]);
		Tex[c] = nullptr;
	}
	else
	{
#if WITH_EDITOR
		// an unfinished asynchronous build of the placeholder would call UpdateResource later and bring the 1x1 texture back
		UTexture* const Wait[1] = { T };
		FTextureCompilingManager::Get().FinishCompilation(MakeArrayView(Wait, 1));
#endif
		FTexturePlatformData* PD = new FTexturePlatformData();
		PD->SizeX = SX; PD->SizeY = SY; PD->SetNumSlices(SZ); PD->PixelFormat = bContact ? PF_G8 : PF_FloatRGBA;
		FTexture2DMipMap* Mip = new FTexture2DMipMap(SX, SY, SZ);
		PD->Mips.Add(Mip);
		Mip->BulkData.Lock(LOCK_READ_WRITE);
		void* Dst = Mip->BulkData.Realloc((int64)Bpp * SX * SY * SZ);
		FMemory::Memcpy(Dst, bContact ? (const void*)(c == 4 ? I.Contact.Occ.GetData() : I.Contact.Wide.GetData()) : (const void*)I.Half[c].GetData(), (int64)Bpp * SX * SY * SZ);
		Mip->BulkData.Unlock();
		T->SRGB = false; T->NeverStream = true; T->Filter = bFloor ? TF_Nearest : TF_Bilinear; T->AddressMode = TA_Clamp;
#if WITH_EDITORONLY_DATA
		T->bNotOfflineProcessed = true;
#endif
		T->SetPlatformData(PD);
		T->UTexture::UpdateResourceWithParams(UTexture::EUpdateResourceFlags::None);   // skips the editor re-cache of the (empty) source, which would bring back the placeholder
		Tex[c] = T;
	}
	++Stage;
	if (Stage >= OPL_Stages)
	{
		bReady = true; bBaking = false;
		UpdateMpc(true);
		UE_LOG(LogTemp, Display, TEXT("OPLIGHT %s probes %dx%dx%d (valid %d)  bake %.0f ms (worker)  GPU tex %.2f MB  hash %08x"), I.bFromCache ? TEXT("cache") : TEXT("baked"), I.PX, I.PY, OPL_K, I.ValidCount, I.BakeMs, (I.PX * I.PY * OPL_K * 8.0 * 3 + I.PX * I.PY * 8.0) / 1048576.0, I.HashV);
	}
}

void OPLightBind(const UWorld*, UMaterialInstanceDynamic*) {}

bool OPLightBusy(const UWorld* W)
{
	const UOPLightSubsystem* S = UOPLightSubsystem::Get(W);
	return S && S->IsBaking();
}

void UOPLightSubsystem::NotifyBreakable(const AOPBreakable* B)
{
	if (!Impl.IsValid() || !B) return;
	Impl->Pending.AddUnique(B);
}

void UOPLightSubsystem::Tick(float)
{
	if (!Impl.IsValid()) return;
	FImpl& I = *Impl;
	const double Now = FPlatformTime::Seconds();
	if (bBaking)
	{
		if (I.JobDone.IsValid() && I.JobDone->Load()) UploadStage();   // one texture per frame
		return;
	}
	// The engine may rebuild the resource from the asset (1x1 placeholder): upload everything again instead of writing out of bounds.
	if (bReady)
	{
		bool bLost = false;
		for (int32 c = 0; c < 4; ++c) if (Tex[c] && Tex[c]->GetPlatformData() && Tex[c]->GetPlatformData()->SizeX != I.PX) bLost = true;
		if (bLost && !I.bUpRunning)
		{
			UE_LOG(LogTemp, Warning, TEXT("OPLIGHT texture was reset by the engine, uploading again"));
			for (Stage = 0; Stage < OPL_Stages;) UploadStage();
			return;
		}
	}
	if (I.bUpRunning)
	{
		if (I.UpJob.IsReady()) { I.UpJob.Get(); I.bUpRunning = false; I.bUploadDue = true; }
		else return;
	}
	if (I.bUploadDue && Now - I.LastUpload > 0.1)
	{
		I.bUploadDue = false; I.LastUpload = Now;
		const double T = FPlatformTime::Seconds();
		const int32 W = I.UpMax.X - I.UpMin.X + 1, H = I.UpMax.Y - I.UpMin.Y + 1;
		for (int32 c = 0; c < 3; ++c)
		{
			UVolumeTexture* Tx = Tex[c]; if (!Tx) continue;
			TArray<FFloat16> Buf; Buf.SetNumUninitialized((int64)W * H * OPL_K * 4);
			for (int32 z = 0; z < OPL_K; ++z) for (int32 y = 0; y < H; ++y)
				FMemory::Memcpy(&Buf[(((int64)z * H + y) * W) * 4], &I.Half[c][(int64)I.PIdx(I.UpMin.X, I.UpMin.Y + y, z) * 4], (int64)W * 8);
			// keep the CPU copy in step (a later UpdateResource must not bring the old data back)
			if (FTexturePlatformData* PD = const_cast<FTexturePlatformData*>(Tx->GetPlatformData()))
				if (PD->Mips.Num())
				{
					FFloat16* Dst = (FFloat16*)PD->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
					for (int32 z = 0; z < OPL_K; ++z) for (int32 y = 0; y < H; ++y)
						FMemory::Memcpy(&Dst[(int64)I.PIdx(I.UpMin.X, I.UpMin.Y + y, z) * 4], &Buf[(((int64)z * H + y) * W) * 4], (int64)W * 8);
					PD->Mips[0].BulkData.Unlock();
				}
			FTextureResource* Res = Tx->GetResource();
			const FUpdateTextureRegion3D Region(I.UpMin.X, I.UpMin.Y, 0, 0, 0, 0, W, H, OPL_K);
			ENQUEUE_RENDER_COMMAND(OPLightRegion)([Res, Region, W, H, Data = MoveTemp(Buf)](FRHICommandListImmediate& RHICmdList)
			{
				if (Res && Res->TextureRHI.IsValid() && int32(Region.DestX + Region.Width) <= Res->TextureRHI->GetSizeXYZ().X && int32(Region.DestY + Region.Height) <= Res->TextureRHI->GetSizeXYZ().Y)
				{
					RHICmdList.UpdateTexture3D(Res->TextureRHI, 0, Region, W * 8, W * H * 8, (const uint8*)Data.GetData());
					RHICmdList.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
				}
			});
		}
		UE_LOG(LogTemp, Display, TEXT("OPLIGHT update %d: re-bake %.1f ms (worker), upload %.2f ms (game thread, %dx%d probes)"), I.Updates, I.LastRegionMs, (FPlatformTime::Seconds() - T) * 1000.0, W, H);
	}
	if (I.Pending.Num() == 0) return;
	// apply voxel changes of the pending breakables (no job is running, so the worker never sees a half-written state)
	FIntVector Mn(INT32_MAX), Mx(INT32_MIN); bool bAny = false;
	TArray<TWeakObjectPtr<const AOPBreakable>> Later;
	for (const TWeakObjectPtr<const AOPBreakable>& Wp : I.Pending)
	{
		const AOPBreakable* B = Wp.Get(); if (!B) continue;
		const FIntVector G = B->GetGridSize(); const FVector Size = B->GetSize(); const FVector Loc = B->GetActorLocation();
		// walls broken far apart are re-baked one after another: a box around all of them would cover half the map
		if (bAny)
		{
			const int32 Cx = FMath::FloorToInt((Loc.X - I.Origin.X) / OPL_VoxCm), Cy = FMath::FloorToInt((Loc.Y - I.Origin.Y) / OPL_VoxCm), Reach = 2 * 12 * OPL_PerProbe;
			if (Cx < Mn.X - Reach || Cx > Mx.X + Reach || Cy < Mn.Y - Reach || Cy > Mx.Y + Reach) { Later.Add(Wp); continue; }
		}
		for (int32 z = 0; z < G.Z; ++z) for (int32 y = 0; y < G.Y; ++y) for (int32 x = 0; x < G.X; ++x)
		{
			const FVector Wpos = Loc - Size * 0.5f + FVector((x + 0.5f) * 25.f, (y + 0.5f) * 25.f, (z + 0.5f) * 25.f);
			const int32 vx = FMath::FloorToInt((Wpos.X - I.Origin.X) / OPL_VoxCm + 1e-3f), vy = FMath::FloorToInt((Wpos.Y - I.Origin.Y) / OPL_VoxCm + 1e-3f), vz = FMath::FloorToInt(Wpos.Z / OPL_VoxCm + 1e-3f);
			if (vx < 0 || vy < 0 || vz < 0 || vx >= I.VX || vy >= I.VY || vz >= I.VZ) continue;
			const uint8 V = B->IsBlockSolid(x, y, z) ? VBreak : VFree;
			uint8& Dst = I.Vox[I.VIdx(vx, vy, vz)];
			if (Dst == V) continue;
			Dst = V; bAny = true;
			Mn.X = FMath::Min(Mn.X, vx); Mn.Y = FMath::Min(Mn.Y, vy); Mx.X = FMath::Max(Mx.X, vx); Mx.Y = FMath::Max(Mx.Y, vy);
		}
	}
	I.Pending = MoveTemp(Later);
	if (!bAny) return;
	const int32 Rad = 12;   // probes within 6 m horizontally (bounce light reaches further, but with little energy)
	const FIntVector PMn(FMath::Max(0, Mn.X / OPL_PerProbe - Rad), FMath::Max(0, Mn.Y / OPL_PerProbe - Rad), 0), PMx(FMath::Min(I.PX - 1, Mx.X / OPL_PerProbe + Rad), FMath::Min(I.PY - 1, Mx.Y / OPL_PerProbe + Rad), OPL_K - 1);
	I.UpMin = PMn; I.UpMax = PMx;
	++I.Updates;
	I.bUpRunning = true;
	TSharedPtr<FImpl> Keep = Impl;
	I.UpJob = Async(EAsyncExecution::ThreadPool, [Keep, PMn, PMx]()
	{
		const double T = FPlatformTime::Seconds();
		Keep->BakeBox(PMn, PMx);
		Keep->ToHalf(PMn, PMx);
		Keep->LastRegionMs = (float)((FPlatformTime::Seconds() - T) * 1000.0);
	});
}
