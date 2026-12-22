#include "OPLight.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Async/ParallelFor.h"
#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Math/Float16.h"

namespace
{
	constexpr float VoxCm = 25.f;      // occupancy voxel (= breakable block)
	constexpr int32 VPerCell = 4;      // voxels per 100 cm map cell
	constexpr int32 VZ = 16;           // 4 m of height; everything above is open sky
	constexpr int32 PerProbe = 2;      // voxels per probe axis (50 cm probes)
	constexpr int32 PZ = VZ / PerProbe;
	constexpr int32 Coef = 12;         // 3 colour channels x (a0, ax, ay, az)
	TWeakObjectPtr<UOPLightSubsystem> GLight;

	struct FRng
	{
		uint64 S;
		explicit FRng(uint64 Seed) : S(Seed * 6364136223846793005ull + 1442695040888963407ull) { Next(); Next(); }
		uint32 Next() { S = S * 6364136223846793005ull + 1442695040888963407ull; const uint32 X = (uint32)(((S >> 18u) ^ S) >> 27u); const uint32 R = (uint32)(S >> 59u); return (X >> R) | (X << ((-(int32)R) & 31)); }
		float F() { return (Next() >> 8) * (1.f / 16777216.f); }
	};
}

struct UOPLightSubsystem::FImpl
{
	FOPLightParams P;
	FVector3f Origin = FVector3f::ZeroVector;
	int32 GW = 0, GH = 0, VX = 0, VY = 0, PX = 0, PY = 0;
	TArray<uint8> Vox;
	TArray<FVector3f> Alb[4];
	TArray<float> Data;      // [probe][12]
	TArray<uint8> Valid;     // 1 = probe has free space, baked
	FVector3f ToSun = FVector3f(0, 0, 1), SunE = FVector3f::ZeroVector, SkyZ = FVector3f::ZeroVector, SkyH = FVector3f::ZeroVector;
	// dynamic update
	TArray<TWeakObjectPtr<const AOPBreakable>> Pending;
	TFuture<void> Job; bool bJobRunning = false; TSharedPtr<TAtomic<bool>> JobDone;
	FIntVector JobMin, JobMax;
	double LastUpload = 0; bool bUploadDue = false;
	float LastRegionMs = 0.f;
	int32 Updates = 0;

	int32 VIdx(int32 X, int32 Y, int32 Z) const { return X + VX * (Y + VY * Z); }
	int32 PIdx(int32 X, int32 Y, int32 Z) const { return X + PX * (Y + PY * Z); }

	struct FHit { float T; uint8 Kind; int32 CX, CY; FVector3f N; };

	/** true = hit within MaxT. Positions in voxel units from Origin. */
	bool Trace(const FVector3f& O, const FVector3f& D, float MaxT, FHit& H) const
	{
		const float TF = (D.Z < -1e-6f) ? -O.Z / D.Z : TNumericLimits<float>::Max();
		const float Tmax = FMath::Min(MaxT, TF);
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
			if (ix < 0 || iy < 0 || ix >= VX || iy >= VY || iz >= VZ) return false; // left the scene: sky
			if (iz >= 0)
			{
				const uint8 V = Vox[VIdx(ix, iy, iz)];
				if (V)
				{
					H.T = t; H.Kind = V; H.CX = ix / VPerCell; H.CY = iy / VPerCell;
					H.N = FVector3f::ZeroVector;
					if (Axis == 0) H.N.X = -sx; else if (Axis == 1) H.N.Y = -sy; else if (Axis == 2) H.N.Z = -sz; else H.N = -D;
					return true;
				}
			}
			float tn = FMath::Min(tx, FMath::Min(ty, tz));
			if (tn > Tmax) break;
			if (tn == tx) { ix += sx; tx += dx; Axis = 0; t = tn; }
			else if (tn == ty) { iy += sy; ty += dy; Axis = 1; t = tn; }
			else { iz += sz; tz += dz; Axis = 2; t = tn; }
		}
		if (TF <= MaxT && TF < INF)
		{
			H.T = TF; H.Kind = 0; H.N = FVector3f(0, 0, 1);
			const FVector3f W = O + D * TF;
			H.CX = FMath::Clamp(FMath::FloorToInt(W.X) / VPerCell, 0, GW - 1); H.CY = FMath::Clamp(FMath::FloorToInt(W.Y) / VPerCell, 0, GH - 1);
			return true;
		}
		return false;
	}

	FVector3f Sky(const FVector3f& D) const
	{
		const float T = FMath::Sqrt(FMath::Clamp(D.Z, 0.f, 1.f));
		return FMath::Lerp(SkyH, SkyZ, T);
	}

	FVector3f AlbedoAt(const FHit& H) const
	{
		const int32 C = FMath::Clamp(H.CY, 0, GH - 1) * GW + FMath::Clamp(H.CX, 0, GW - 1);
		return Alb[H.Kind < 4 ? H.Kind : 1][C];
	}

	static void Basis(const FVector3f& N, FVector3f& T, FVector3f& B)
	{
		const FVector3f U = FMath::Abs(N.Z) < 0.9f ? FVector3f(0, 0, 1) : FVector3f(1, 0, 0);
		T = FVector3f::CrossProduct(U, N).GetSafeNormal(); B = FVector3f::CrossProduct(N, T);
	}

	FVector3f Li(FVector3f O, FVector3f D, int32 Depth, FRng& R) const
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
			if (!Trace(Pt, ToSun, 1e9f, S)) Lo += SunE * (NdL / PI);
		}
		if (Depth < P.Bounces)
		{
			FVector3f T, B; Basis(H.N, T, B);
			const float u = R.F(), v = R.F(); const float r = FMath::Sqrt(u), ph = 2.f * PI * v;
			const FVector3f Dir = T * (r * FMath::Cos(ph)) + B * (r * FMath::Sin(ph)) + H.N * FMath::Sqrt(FMath::Max(0.f, 1.f - u));
			Lo += Li(Pt, Dir, Depth + 1, R);
		}
		else Lo += (SkyZ + SkyH) * 0.5f * 0.35f; // end of the path: flat estimate of what is left
		return FVector3f(Alb3.X * Lo.X, Alb3.Y * Lo.Y, Alb3.Z * Lo.Z);
	}

	bool ProbeStart(int32 X, int32 Y, int32 Z, FVector3f& Pos) const
	{
		FVector3f Sum = FVector3f::ZeroVector; int32 N = 0;
		for (int32 k = 0; k < PerProbe; ++k) for (int32 j = 0; j < PerProbe; ++j) for (int32 i = 0; i < PerProbe; ++i)
		{
			const int32 vx = X * PerProbe + i, vy = Y * PerProbe + j, vz = Z * PerProbe + k;
			if (!Vox[VIdx(vx, vy, vz)]) { Sum += FVector3f(vx + 0.5f, vy + 0.5f, vz + 0.5f); ++N; }
		}
		if (!N) return false;
		Pos = Sum / (float)N; return true;
	}

	void BakeProbe(int32 X, int32 Y, int32 Z)
	{
		const int32 Pi = PIdx(X, Y, Z);
		float* Out = &Data[(int64)Pi * Coef];
		FVector3f O;
		if (!ProbeStart(X, Y, Z, O)) { Valid[Pi] = 0; return; }
		Valid[Pi] = 1;
		FRng R(Pi * 2654435761u + 17u);
		// random rotation of a Fibonacci sphere per probe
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
				float Acc[Coef] = {}; int32 n = 0;
				static const int32 D6[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
				for (auto& d : D6)
				{
					const int32 nx = x + d[0], ny = y + d[1], nz = z + d[2];
					if (nx < 0 || ny < 0 || nz < 0 || nx >= PX || ny >= PY || nz >= PZ) continue;
					const int32 J = PIdx(nx, ny, nz);
					if (!Done[J]) continue;
					for (int32 k = 0; k < Coef; ++k) Acc[k] += Data[(int64)J * Coef + k];
					++n;
				}
				if (!n) continue;
				for (int32 k = 0; k < Coef; ++k) Data[(int64)I * Coef + k] = Acc[k] / n;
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
			float Acc[Coef]; float W = 2.f;
			for (int32 k = 0; k < Coef; ++k) Acc[k] = Src[(int64)I * Coef + k] * 2.f;
			for (int32 dz = -1; dz <= 1; ++dz) for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				if (!dx && !dy && !dz) continue;
				const int32 nx = x + dx, ny = y + dy, nz = z + dz;
				if (nx < 0 || ny < 0 || nz < 0 || nx >= PX || ny >= PY || nz >= PZ) continue;
				const int32 J = PIdx(nx, ny, nz);
				if (!Valid[J]) continue;
				const float w = (dx && dy && dz) ? 0.25f : ((!dx + !dy + !dz) == 2 ? 1.f : 0.5f);
				for (int32 k = 0; k < Coef; ++k) Acc[k] += Src[(int64)J * Coef + k] * w;
				W += w;
			}
			for (int32 k = 0; k < Coef; ++k) Data[(int64)I * Coef + k] = Acc[k] / W;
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

	uint32 Hash() const
	{
		uint32 H = FCrc::MemCrc32(Vox.GetData(), Vox.Num());
		H = FCrc::MemCrc32(&P, sizeof(FOPLightParams), H);
		for (int32 k = 0; k < 4; ++k) H = FCrc::MemCrc32(Alb[k].GetData(), Alb[k].Num() * sizeof(FVector3f), H);
		return H ^ 0x4F504C31u;
	}
};

// ------------------------------------------------------------------------------------------------

bool UOPLightSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && W->IsGameWorld() && W->GetNetMode() != NM_DedicatedServer;
}

UOPLightSubsystem* UOPLightSubsystem::Get(const UWorld* W) { return W ? W->GetSubsystem<UOPLightSubsystem>() : nullptr; }

void UOPLightSubsystem::Build(AOPMap* Map, const FOPLightParams& P, TFunction<FLinearColor(int32, int32, EOPSurf)> Albedo)
{
	if (!Map) return;
	const double T0 = FPlatformTime::Seconds();
	Map->EnsureGrid();
	Impl = MakeShared<FImpl>();
	FImpl& I = *Impl;
	I.P = P;
	I.GW = AOPMap::GW; I.GH = AOPMap::GH;
	I.VX = I.GW * VPerCell; I.VY = I.GH * VPerCell;
	I.PX = I.VX / PerProbe; I.PY = I.VY / PerProbe;
	I.Origin = FVector3f(-I.GW * 50.f, -I.GH * 50.f, 0.f);
	I.ToSun = FVector3f(P.ToSun.GetSafeNormal());
	const FLinearColor SE = P.SunRadiometry;
	I.SunE = FVector3f(SE.R, SE.G, SE.B); I.SkyZ = FVector3f(P.SkyZenith.R, P.SkyZenith.G, P.SkyZenith.B); I.SkyH = FVector3f(P.SkyHorizon.R, P.SkyHorizon.G, P.SkyHorizon.B);
	I.Vox.Init(0, I.VX * I.VY * VZ);
	for (int32 k = 0; k < 4; ++k) I.Alb[k].SetNumUninitialized(I.GW * I.GH);
	for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
		for (int32 k = 0; k < 4; ++k) { const FLinearColor C = OPLinear(Albedo(x, y, (EOPSurf)k)); I.Alb[k][y * I.GW + x] = FVector3f(C.R, C.G, C.B); }
	auto Fill = [&I](int32 X0, int32 Y0, int32 X1, int32 Y1, int32 Z1, uint8 V) { for (int32 z = 0; z < Z1; ++z) for (int32 y = Y0; y < Y1; ++y) for (int32 x = X0; x < X1; ++x) I.Vox[I.VIdx(x, y, z)] = V; };
	// stamp the intact map: walls 4 m, crates 1 / 2 m, breakables as AOPMap::SpawnBreakables lays them out (25 cm walls 3 m, 1 m cubes)
	TArray<uint8> Used; Used.Init(0, I.GW * I.GH);
	for (int32 y = 0; y < I.GH; ++y) for (int32 x = 0; x < I.GW; ++x)
	{
		const char C = Map->GetCell(x, y);
		const int32 Cell = y * I.GW + x;
		if (C == '#') Fill(x * 4, y * 4, x * 4 + 4, y * 4 + 4, VZ, 1);
		else if (C == 'c') Fill(x * 4, y * 4, x * 4 + 4, y * 4 + 4, 4, 2);
		else if (C == 'C') Fill(x * 4, y * 4, x * 4 + 4, y * 4 + 4, 8, 2);
		else if (C == 'k') Fill(x * 4, y * 4, x * 4 + 4, y * 4 + 4, 4, 3);
		else if (C == 'w' && !Used[Cell])
		{
			int32 Len = 1;
			const bool bAlongX = Map->GetCell(x + 1, y) == 'w';
			if (bAlongX) { while (x + Len < I.GW && Map->GetCell(x + Len, y) == 'w' && !Used[Cell + Len]) ++Len; }
			else { while (y + Len < I.GH && Map->GetCell(x, y + Len) == 'w' && !Used[Cell + Len * I.GW]) ++Len; }
			for (int32 i = 0; i < Len; ++i) Used[bAlongX ? Cell + i : Cell + i * I.GW] = 1;
			if (bAlongX) Fill(x * 4, y * 4 + 2, (x + Len) * 4, y * 4 + 3, 12, 3);
			else Fill(x * 4 + 2, y * 4, x * 4 + 3, (y + Len) * 4, 12, 3);
		}
	}
	I.Data.SetNumZeroed((int64)I.PX * I.PY * PZ * Coef);
	I.Valid.Init(0, I.PX * I.PY * PZ);

	const uint32 H = I.Hash();
	const FString CachePath = FPaths::ProjectSavedDir() / TEXT("OPLight") / FString::Printf(TEXT("light_%08x.bin"), H);
	TArray<uint8> Raw; bool bLoaded = false;
	if (!FParse::Param(FCommandLine::Get(), TEXT("OPLightRebake")) && FFileHelper::LoadFileToArray(Raw, *CachePath) && Raw.Num() == I.Data.Num() * (int32)sizeof(float) + I.Valid.Num())
	{
		FMemory::Memcpy(I.Data.GetData(), Raw.GetData(), I.Data.Num() * sizeof(float));
		FMemory::Memcpy(I.Valid.GetData(), Raw.GetData() + I.Data.Num() * sizeof(float), I.Valid.Num());
		bLoaded = true;
	}
	if (!bLoaded)
	{
		I.BakeBox(FIntVector(0, 0, 0), FIntVector(I.PX - 1, I.PY - 1, PZ - 1));
		Raw.SetNumUninitialized(I.Data.Num() * sizeof(float) + I.Valid.Num());
		FMemory::Memcpy(Raw.GetData(), I.Data.GetData(), I.Data.Num() * sizeof(float));
		FMemory::Memcpy(Raw.GetData() + I.Data.Num() * sizeof(float), I.Valid.GetData(), I.Valid.Num());
		FFileHelper::SaveArrayToFile(Raw, *CachePath);
	}
	const double T1 = FPlatformTime::Seconds();

	for (int32 c = 0; c < 3; ++c)
	{
		Tex[c] = UVolumeTexture::CreateTransient(I.PX, I.PY, PZ, PF_FloatRGBA, *FString::Printf(TEXT("OPLightVol%d"), c));
		if (!Tex[c]) continue;
		Tex[c]->SRGB = false; Tex[c]->Filter = TF_Bilinear; Tex[c]->AddressMode = TA_Clamp;
		Tex[c]->NeverStream = true; Tex[c]->LODGroup = TEXTUREGROUP_Pixels2D;
	}
	I.bUploadDue = true; I.LastUpload = -10;
	bReady = true; GLight = this;
	// upload now
	for (int32 c = 0; c < 3; ++c)
	{
		if (!Tex[c]) continue;
		FTexture2DMipMap& Mip = Tex[c]->GetPlatformData()->Mips[0];
		FFloat16* Dst = (FFloat16*)Mip.BulkData.Lock(LOCK_READ_WRITE);
		const int64 N = (int64)I.PX * I.PY * PZ;
		for (int64 p = 0; p < N; ++p) for (int32 a = 0; a < 4; ++a) Dst[p * 4 + a] = FFloat16(I.Data[p * Coef + c * 4 + a]);
		Mip.BulkData.Unlock();
		Tex[c]->UpdateResource();
	}
	I.bUploadDue = false;
	UE_LOG(LogTemp, Display, TEXT("OPLIGHT %s probes %dx%dx%d voxels %d  bake %.0f ms  total %.0f ms  tex %.2f MB  hash %08x"), bLoaded ? TEXT("cache") : TEXT("baked"), I.PX, I.PY, PZ, I.Vox.Num(), (T1 - T0) * 1000.0, (FPlatformTime::Seconds() - T0) * 1000.0, I.PX * I.PY * PZ * 8.0 * 3 / 1048576.0, H);
}

void UOPLightSubsystem::Bind(UMaterialInstanceDynamic* M) const
{
	if (!M || !bReady || !Impl.IsValid()) return;
	for (int32 c = 0; c < 3; ++c) if (Tex[c]) M->SetTextureParameterValue(*FString::Printf(TEXT("LightVol%c"), TEXT("RGB")[c]), Tex[c]);
	const FImpl& I = *Impl;
	const FVector Ext(I.PX * 50.0, I.PY * 50.0, PZ * 50.0);
	static float GainOverride = -1.f; static bool bInit = false;
	if (!bInit) { bInit = true; FParse::Value(FCommandLine::Get(), TEXT("-OPLightGain="), GainOverride); }
	if (GainOverride >= 0.f) M->SetScalarParameterValue(TEXT("LightGain"), GainOverride);
	M->SetVectorParameterValue(TEXT("LightOrigin"), FLinearColor(I.Origin.X, I.Origin.Y, I.Origin.Z, 0));
	M->SetVectorParameterValue(TEXT("LightInvExt"), FLinearColor(1.0 / Ext.X, 1.0 / Ext.Y, 1.0 / Ext.Z, 1));
}

void OPLightBind(const UWorld* W, UMaterialInstanceDynamic* M)
{
	if (UOPLightSubsystem* S = UOPLightSubsystem::Get(W)) S->Bind(M);
}

void UOPLightSubsystem::NotifyBreakable(const AOPBreakable* B)
{
	if (!bReady || !B || !Impl.IsValid()) return;
	Impl->Pending.AddUnique(B);
}

void UOPLightSubsystem::Tick(float)
{
	if (!Impl.IsValid()) return;
	FImpl& I = *Impl;
	const double Now = FPlatformTime::Seconds();
	if (I.bJobRunning)
	{
		if (I.Job.IsReady())
		{
			I.Job.Get(); I.bJobRunning = false; I.bUploadDue = true;
		}
		else return;
	}
	if (I.bUploadDue && Now - I.LastUpload > 0.1)
	{
		I.bUploadDue = false; I.LastUpload = Now;
		const double T = FPlatformTime::Seconds();
		for (int32 c = 0; c < 3; ++c)
		{
			if (!Tex[c]) continue;
			FTexture2DMipMap& Mip = Tex[c]->GetPlatformData()->Mips[0];
			FFloat16* Dst = (FFloat16*)Mip.BulkData.Lock(LOCK_READ_WRITE);
			const int64 N = (int64)I.PX * I.PY * PZ;
			for (int64 p = 0; p < N; ++p) for (int32 a = 0; a < 4; ++a) Dst[p * 4 + a] = FFloat16(I.Data[p * Coef + c * 4 + a]);
			Mip.BulkData.Unlock();
			Tex[c]->UpdateResource();
		}
		UE_LOG(LogTemp, Display, TEXT("OPLIGHT update %d: re-bake %.1f ms (worker), upload %.2f ms (game thread)"), I.Updates, I.LastRegionMs, (FPlatformTime::Seconds() - T) * 1000.0);
	}
	if (I.Pending.Num() == 0) return;
	// apply voxel changes of the pending breakables (no job is running, so the worker never sees a half-written state)
	FIntVector Mn(INT32_MAX), Mx(INT32_MIN); bool bAny = false;
	for (const TWeakObjectPtr<const AOPBreakable>& W : I.Pending)
	{
		const AOPBreakable* B = W.Get(); if (!B) continue;
		const FIntVector G = B->GetGridSize(); const FVector Size = B->GetSize(); const FVector Loc = B->GetActorLocation();
		for (int32 z = 0; z < G.Z; ++z) for (int32 y = 0; y < G.Y; ++y) for (int32 x = 0; x < G.X; ++x)
		{
			const FVector Wp = Loc - Size * 0.5f + FVector((x + 0.5f) * 25.f, (y + 0.5f) * 25.f, (z + 0.5f) * 25.f);
			const int32 vx = FMath::FloorToInt((Wp.X - I.Origin.X) / VoxCm + 1e-3f), vy = FMath::FloorToInt((Wp.Y - I.Origin.Y) / VoxCm + 1e-3f), vz = FMath::FloorToInt(Wp.Z / VoxCm + 1e-3f);
			if (vx < 0 || vy < 0 || vz < 0 || vx >= I.VX || vy >= I.VY || vz >= VZ) continue;
			const uint8 V = B->IsBlockSolid(x, y, z) ? 3 : 0;
			uint8& Dst = I.Vox[I.VIdx(vx, vy, vz)];
			if (Dst == V) continue;
			Dst = V; bAny = true;
			Mn.X = FMath::Min(Mn.X, vx); Mn.Y = FMath::Min(Mn.Y, vy); Mx.X = FMath::Max(Mx.X, vx); Mx.Y = FMath::Max(Mx.Y, vy);
		}
	}
	I.Pending.Reset();
	if (!bAny) return;
	// probes within 6 m horizontally (bounce light reaches further, but with little energy)
	const int32 Rad = 12;
	const FIntVector PMn(FMath::Max(0, Mn.X / PerProbe - Rad), FMath::Max(0, Mn.Y / PerProbe - Rad), 0), PMx(FMath::Min(I.PX - 1, Mx.X / PerProbe + Rad), FMath::Min(I.PY - 1, Mx.Y / PerProbe + Rad), PZ - 1);
	++I.Updates;
	I.bJobRunning = true;
	TSharedPtr<FImpl> Keep = Impl;
	I.Job = Async(EAsyncExecution::ThreadPool, [Keep, PMn, PMx]()
	{
		const double T = FPlatformTime::Seconds();
		Keep->BakeBox(PMn, PMx);
		Keep->LastRegionMs = (float)((FPlatformTime::Seconds() - T) * 1000.0);
	});
}
