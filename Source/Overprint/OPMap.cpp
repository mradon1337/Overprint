#include "OPMap.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "OPEnv.h"
#include "OPLight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Algo/Reverse.h"
#include "OPMapConst.h"

namespace
{
	TMap<TWeakObjectPtr<const UWorld>, TWeakObjectPtr<AOPMap>> GMapCache;

	struct FRect { int32 X, Y, W, H; };

	struct FNode { float F; int32 Idx; };
}

// generated layout data (Scripts/map_layout.py); lives only in this file
namespace OPMapData
{
	struct FRampDef { int32 X0, Y0, X1, Y1; char Dir; int32 H0, H1; };
	struct FPointDef { const char* Name; float X, Y; };
	struct FChokeDef { const char* Name; int32 X0, Y0, X1, Y1; };
	struct FSpawnDef { float X, Y, Yaw; };
	struct FCamDef { const char* Name; float X, Y, Yaw, Pitch; };
#include "OPMapLayout.inc"
}

AOPMap::AOPMap()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);
	SetReplicatingMovement(false);
	MapRoot = CreateDefaultSubobject<USceneComponent>(TEXT("MapRoot"));
	MapRoot->SetMobility(EComponentMobility::Static);
	RootComponent = MapRoot;
}

AOPMap* AOPMap::Get(const UWorld* World)
{
	if (!World) return nullptr;
	if (TWeakObjectPtr<AOPMap>* Found = GMapCache.Find(World))
	{
		if (Found->IsValid()) return Found->Get();
	}
	for (TActorIterator<AOPMap> It(const_cast<UWorld*>(World)); It; ++It)
	{
		GMapCache.Add(World, *It);
		return *It;
	}
	return nullptr;
}

void AOPMap::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (UWorld* W = GetWorld()) GMapCache.Add(W, this);
	BuildGrid();
	BuildVisuals();
}

void AOPMap::BeginPlay()
{
	Super::BeginPlay();
	BuildGrid();
	if (HasAuthority() && !bSpawnedBreakables) SpawnBreakables();
#if !UE_BUILD_SHIPPING
	if (HasAuthority() && GetNetMode() != NM_DedicatedServer && !bCheckRan)
	{
		bCheckRan = true;
		const bool bFlag = FParse::Param(FCommandLine::Get(), TEXT("OPMapCheck"));
		// let the breakables register first, then check once
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, bFlag]() { RunMapCheck(bFlag); }), 1.5f, false);
		if (FParse::Param(FCommandLine::Get(), TEXT("OPMonitor")) || FParse::Param(FCommandLine::Get(), TEXT("OPWatch")))
			GetWorldTimerManager().SetTimer(MonitorTimer, this, &AOPMap::MonitorTick, 0.5f, true);
	}
#endif
}

void AOPMap::ToCell(const FVector& P, int32& X, int32& Y)
{
	X = FMath::FloorToInt(P.X / Cell + GW * 0.5f);
	Y = FMath::FloorToInt(P.Y / Cell + GH * 0.5f);
}

void AOPMap::BuildGrid()
{
	if (bBuilt) return;
	bBuilt = true;
	using namespace OPMapData;
	Grid.SetNumUninitialized(GW * GH); Zone.SetNumUninitialized(GW * GH); HeightCm.SetNumUninitialized(GW * GH);
	RampCell.Init(0, GW * GH); BreakOpen.Init(0, GW * GH); Reach.Init(0, GW * GH);
	CellBreak.Init(nullptr, GW * GH);
	for (int32 y = 0; y < GH; ++y)
		for (int32 x = 0; x < GW; ++x)
		{
			const int32 I = y * GW + x;
			Grid[I] = (uint8)GTerrain[y][x];
			Zone[I] = (uint8)FMath::Clamp((int32)GZone[y][x] - '0', 0, ZoneCount - 1);
			HeightCm[I] = GHeight[I];
		}
	AreaGrid.SetNumUninitialized(GW * GH); BldGrid.SetNumUninitialized(GW * GH); CutGrid.SetNumUninitialized(GW * GH);
	for (int32 y = 0; y < GH; ++y)
		for (int32 x = 0; x < GW; ++x)
		{
			const int32 I = y * GW + x;
			AreaGrid[I] = (uint8)FMath::Clamp((int32)GArea[y][x] - '0', 0, GAreaCount - 1);
			BldGrid[I] = (uint8)FMath::Clamp((int32)GBld[y][x] - '0', 0, 9);
			CutGrid[I] = (uint8)GCut[y][x];
		}
	for (const FRampDef& R : GRamps)
		for (int32 y = R.Y0; y <= R.Y1; ++y)
			for (int32 x = R.X0; x <= R.X1; ++x) RampCell[y * GW + x] = 1;

	auto World = [](float X, float Y) { return FVector((X - GW * 0.5f) * Cell, (Y - GH * 0.5f) * Cell, 0.f); };
	Points.Reset();
	for (const FPointDef& P : GPoints)
	{
		FVector W = World(P.X, P.Y); int32 CX, CY; ToCell(W, CX, CY); W.Z = FloorZ(CX, CY);
		Points.Add(FName(UTF8_TO_TCHAR(P.Name)), W);
	}
	SiteCenter[0] = Points.FindRef(FName(TEXT("PlantA")));
	SiteCenter[1] = Points.FindRef(FName(TEXT("PlantB")));
	Chokes.Reset();
	for (const FChokeDef& C : GChokes) Chokes.Add({ FName(UTF8_TO_TCHAR(C.Name)), C.X0, C.Y0, C.X1, C.Y1 });
	Cams.Reset();
	for (const FCamDef& C : GCams)
	{
		FVector W = World(C.X, C.Y); int32 CX, CY; ToCell(W, CX, CY); W.Z = FloorZ(CX, CY) + 165.f;
		Cams.Add({ FName(UTF8_TO_TCHAR(C.Name)), W, FRotator(C.Pitch, C.Yaw, 0.f) });
	}
	for (int32 T = 0; T < 2; ++T)
	{
		SpawnSlots[T].Reset();
		auto Add = [&](const FSpawnDef& S)
		{
			FVector W = World(S.X, S.Y); int32 CX, CY; ToCell(W, CX, CY); W.Z = FloorZ(CX, CY);
			SpawnSlots[T].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), W));
		};
		if (T == 0) for (const FSpawnDef& S : GSpawnT) Add(S); else for (const FSpawnDef& S : GSpawnD) Add(S);
	}

	// cells connected to the attack spawn with every breakable intact
	if (SpawnSlots[0].Num() > 0)
	{
		int32 SX, SY; ToCell(SpawnSlots[0][0].GetLocation(), SX, SY);
		TArray<int32> Q; Q.Add(SY * GW + SX); Reach[SY * GW + SX] = 1;
		for (int32 H = 0; H < Q.Num(); ++H)
		{
			const int32 CX = Q[H] % GW, CY = Q[H] / GW;
			for (int32 dy = -1; dy <= 1; ++dy)
				for (int32 dx = -1; dx <= 1; ++dx)
				{
					if (!dx && !dy) continue;
					const int32 NX = CX + dx, NY = CY + dy;
					if (NX < 0 || NY < 0 || NX >= GW || NY >= GH || Reach[NY * GW + NX] || !CanStep(CX, CY, NX, NY)) continue;
					Reach[NY * GW + NX] = 1; Q.Add(NY * GW + NX);
				}
		}
	}
}

void AOPMap::BuildVisuals()
{
	if (Pieces.Num() > 0) return;
	using namespace OPMapData;
	// environment first: light, sky, floor contact texture (materials read it)
	AOPEnv* Env = nullptr;
	if (UWorld* W = GetWorld())
	{
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Env = W->SpawnActor<AOPEnv>(AOPEnv::StaticClass(), FTransform::Identity, P);
		if (Env) Env->Prepare(this);
	}
	int32 Counter = 0;
	// collision body, hidden: the environment draws the look from Blocks
	auto Add = [&](const FVector& Center, const FVector& Size, const FQuat& Rot)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("OPBlk_%d"), Counter++));
		C->SetNetAddressable();
		C->SetIsReplicated(false);
		C->SetMobility(EComponentMobility::Static);
		C->SetStaticMesh(OPCube());
		C->SetCastShadow(false);
		C->SetCanEverAffectNavigation(false);
		C->SetupAttachment(MapRoot);
		C->SetRelativeLocation(Center);
		C->SetRelativeRotation(Rot);
		C->SetRelativeScale3D(Size / 100.f);
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionObjectType(ECC_WorldStatic);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		C->SetVisibility(false);
		C->RegisterComponent();
		Pieces.Add(C);
	};
	// greedy rectangles of cells with an equal key (key < 0 = not part of any rectangle)
	auto Merge = [this](TFunctionRef<int64(int32, int32)> Key)
	{
		struct FRectK { int32 X, Y, W, H; int64 K; };
		TArray<FRectK> Out;
		TArray<uint8> Used; Used.Init(0, GW * GH);
		for (int32 y = 0; y < GH; ++y)
			for (int32 x = 0; x < GW; ++x)
			{
				const int64 K = Key(x, y);
				if (K < 0 || Used[y * GW + x]) continue;
				int32 W = 1;
				while (x + W < GW && !Used[y * GW + x + W] && Key(x + W, y) == K) ++W;
				int32 H = 1;
				for (; y + H < GH; ++H)
				{
					bool bRow = true;
					for (int32 i = 0; i < W; ++i)
						if (Used[(y + H) * GW + x + i] || Key(x + i, y + H) != K) { bRow = false; break; }
					if (!bRow) break;
				}
				for (int32 j = 0; j < H; ++j)
					for (int32 i = 0; i < W; ++i) Used[(y + j) * GW + x + i] = 1;
				Out.Add({ x, y, W, H, K });
			}
		return Out;
	};
	auto RectCenter = [this](const auto& Q, float& OutZ)
	{
		const FVector A = CellCenterFlat(Q.X, Q.Y), B = CellCenterFlat(Q.X + Q.W - 1, Q.Y + Q.H - 1);
		OutZ = 0.f;
		return FVector((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, 0.f);
	};
	auto Open = [this](int32 x, int32 y) { return GetCell(x, y) != '#'; };
	Blocks.Reset();

	// floors: one slab per rectangle of equal height and zone, from -100 up to the surface
	for (const auto& Q : Merge([&](int32 x, int32 y) -> int64 { return (Open(x, y) && !IsRampCell(x, y)) ? ((int64)(FloorZ(x, y) + 1000.f) << 8 | GetZone(x, y)) : -1; }))
	{
		float Z; const FVector C = RectCenter(Q, Z);
		const int32 H = (int32)(FloorZ(Q.X, Q.Y));
		FOPMapBlock B; B.Kind = 0; B.Zone = (uint8)GetZone(Q.X, Q.Y); B.Height = H;
		B.Center = FVector(C.X, C.Y, (H - 100) * 0.5f); B.Size = FVector(Q.W * Cell, Q.H * Cell, H + 100.f);
		Blocks.Add(B); Add(B.Center, B.Size, B.Rot);
	}
	// ramps: a thick sloped box whose top surface runs from H0 at the start edge to H1 at the end edge
	for (const FRampDef& R : GRamps)
	{
		const int32 NX = R.X1 - R.X0 + 1, NY = R.Y1 - R.Y0 + 1;
		const bool bX = R.Dir == 'E' || R.Dir == 'W';
		const float L = (bX ? NX : NY) * Cell, Wd = (bX ? NY : NX) * Cell, Dh = (float)(R.H1 - R.H0);
		const float Slope = FMath::Sqrt(L * L + Dh * Dh), Pitch = FMath::RadiansToDegrees(FMath::Atan2(Dh, L));
		const float Yaw = R.Dir == 'E' ? 0.f : (R.Dir == 'S' ? 90.f : (R.Dir == 'W' ? 180.f : -90.f));
		const FVector A = CellCenterFlat(R.X0, R.Y0), B = CellCenterFlat(R.X1, R.Y1);
		const FQuat Q(FRotator(Pitch, Yaw, 0.f));
		const FVector Surf((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, (R.H0 + R.H1) * 0.5f);
		FOPMapBlock Bk; Bk.Kind = 1; Bk.Zone = (uint8)GetZone(R.X0, R.Y0); Bk.Height = FMath::Max(R.H0, R.H1);
		Bk.Rot = Q; Bk.Size = FVector(Slope, Wd, 100.f); Bk.Center = Surf + Q.RotateVector(FVector(0, 0, -50.f));
		Blocks.Add(Bk); Add(Bk.Center, Bk.Size, Bk.Rot);
	}
	// walls: only cells touching open space; top = highest neighbouring floor + 4 m
	auto WallTop = [&](int32 x, int32 y, int32& OutZone) -> int32
	{
		if (GetCell(x, y) != '#' || CutGrid[y * GW + x] != '0') return -1;   // corner cuts get their own chamfered box below
		bool bTouch = false; float Top = -1e9f; OutZone = 0; bool bZone = false;
		for (int32 dy = -1; dy <= 1; ++dy)
			for (int32 dx = -1; dx <= 1; ++dx)
			{
				if ((!dx && !dy) || !Open(x + dx, y + dy)) continue;
				bTouch = true; Top = FMath::Max(Top, FloorZ(x + dx, y + dy));
				if (!bZone || (!dx || !dy)) { OutZone = GetZone(x + dx, y + dy); bZone = bZone || (!dx || !dy); }
			}
		const int32 Bm = BldGrid[y * GW + x];
		return bTouch ? (int32)(Top + (Bm > 0 ? Bm : 4) * 100.f) : -1;
	};
	for (const auto& Q : Merge([&](int32 x, int32 y) -> int64 { int32 Zn; const int32 T = WallTop(x, y, Zn); return T < 0 ? -1 : ((int64)T << 8 | Zn); }))
	{
		float Z; const FVector C = RectCenter(Q, Z);
		int32 Zn = 0; const int32 T = WallTop(Q.X, Q.Y, Zn);
		FOPMapBlock B; B.Kind = 2; B.Zone = (uint8)Zn; B.Height = T;
		B.Center = FVector(C.X, C.Y, (T - 100) * 0.5f); B.Size = FVector(Q.W * Cell, Q.H * Cell, T + 100.f);
		Blocks.Add(B); Add(B.Center, B.Size, B.Rot);
	}
	// 45 degree corner cuts: floor under the whole cell, wall as one box whose face runs along the diagonal (the grid keeps the cell solid)
	for (int32 y = 0; y < GH; ++y)
		for (int32 x = 0; x < GW; ++x)
		{
			const char O = (char)CutGrid[y * GW + x];
			if (O == '0') continue;
			const int32 Sx = (O == 'a' || O == 'c') ? 1 : -1, Sy = (O == 'a' || O == 'b') ? 1 : -1;   // step towards the open side
			const int32 FlI = (y) * GW + x; (void)FlI;
			const float Fl = FloorZ(x + Sx, y + Sy);
			const float Top = Fl + FMath::Max<int32>(BldGrid[y * GW + x], 4) * 100.f;
			const FVector C = CellCenterFlat(x, y);
			FOPMapBlock Fb; Fb.Kind = 0; Fb.Zone = (uint8)GetZone(x + Sx, y + Sy); Fb.Height = (int32)Fl;
			Fb.Center = FVector(C.X, C.Y, (Fl - 100.f) * 0.5f); Fb.Size = FVector(Cell, Cell, Fl + 100.f);
			Blocks.Add(Fb); Add(Fb.Center, Fb.Size, Fb.Rot);
			const FVector N = FVector((float)Sx, (float)Sy, 0.f).GetSafeNormal();
			const float Yaw = (O == 'a' || O == 'd') ? -45.f : 45.f;
			FOPMapBlock B; B.Kind = 2; B.Zone = Fb.Zone; B.Height = (int32)Top; B.Rot = FQuat(FRotator(0.f, Yaw, 0.f));
			B.Size = FVector(Cell * 1.4142f, 75.f, Top + 100.f);
			B.Center = FVector(C.X - N.X * 37.5f, C.Y - N.Y * 37.5f, (Top - 100.f) * 0.5f);
			Blocks.Add(B); Add(B.Center, B.Size, B.Rot);
		}
	// cover boxes (collision only, the environment draws the crates)
	auto CoverH = [](char C) { return C == 'c' ? 100.f : (C == 'C' ? 200.f : (C == 'F' ? 120.f : 0.f)); };
	for (const auto& Q : Merge([&](int32 x, int32 y) -> int64 { const char C = GetCell(x, y); return CoverH(C) > 0.f ? ((int64)(FloorZ(x, y) + 1000.f) << 8 | (uint8)C) : -1; }))
	{
		float Z; const FVector C = RectCenter(Q, Z);
		const float H = CoverH(GetCell(Q.X, Q.Y));
		Add(FVector(C.X, C.Y, FloorZ(Q.X, Q.Y) + H * 0.5f), FVector(Q.W * Cell, Q.H * Cell, H), FQuat::Identity);
	}

	if (Env) Env->Decorate();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPMapDump")))
		for (int32 i = 0; i < Pieces.Num(); ++i)
			UE_LOG(LogTemp, Display, TEXT("OPNET piece %d loc=%s scale=%s coll=%d net=%d"), i, *Pieces[i]->GetRelativeLocation().ToString(), *Pieces[i]->GetRelativeScale3D().ToString(), (int32)Pieces[i]->GetCollisionEnabled(), (int32)GetNetMode());
#endif
}

void AOPMap::SpawnBreakables()
{
	bSpawnedBreakables = true;
	UWorld* W = GetWorld();
	if (!W) return;
	TArray<uint8> Used; Used.Init(0, GW * GH);
	auto Make = [&](const FVector& Center, const FVector& Size)
	{
		const FTransform T(FRotator::ZeroRotator, Center);
		AOPBreakable* B = W->SpawnActorDeferred<AOPBreakable>(AOPBreakable::StaticClass(), T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!B) return;
		B->Init(Size, OPColor::Breakable);
		B->FinishSpawning(T);
	};
	for (int32 y = 0; y < GH; ++y)
		for (int32 x = 0; x < GW; ++x)
		{
			const int32 I = y * GW + x;
			if (Used[I]) continue;
			if (Grid[I] == 'k')
			{
				Used[I] = 1;
				FVector C = CellCenterFlat(x, y); C.Z = FloorZ(x, y) + 50.f;
				Make(C, FVector(Cell, Cell, Cell));
			}
			else if (Grid[I] == 'w')
			{
				int32 Len = 1;
				const bool bAlongX = (x + 1 < GW && Grid[I + 1] == 'w');
				if (bAlongX) { while (x + Len < GW && Grid[I + Len] == 'w' && !Used[I + Len]) ++Len; }
				else { while (y + Len < GH && Grid[I + Len * GW] == 'w' && !Used[I + Len * GW]) ++Len; }
				for (int32 i = 0; i < Len; ++i) Used[bAlongX ? I + i : I + i * GW] = 1;
				const FVector A = CellCenterFlat(x, y), B = bAlongX ? CellCenterFlat(x + Len - 1, y) : CellCenterFlat(x, y + Len - 1);
				const FVector C((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, FloorZ(x, y) + 200.f);
				Make(C, bAlongX ? FVector(Len * Cell, 25.f, 400.f) : FVector(25.f, Len * Cell, 400.f));
			}
		}
}

bool AOPMap::CellWalkable(int32 X, int32 Y) const
{
	if (X < 0 || Y < 0 || X >= GW || Y >= GH || Grid.Num() == 0) return false;
	const int32 I = Y * GW + X;
	switch (Grid[I])
	{
	case '#': case 'c': case 'C': case 'F': return false;
	case 'w': case 'k': return BreakOpen[I] != 0;
	default: return true;
	}
}

bool AOPMap::CanStep(int32 X0, int32 Y0, int32 X1, int32 Y1) const
{
	const int32 DX = X1 - X0, DY = Y1 - Y0;
	if (FMath::Abs(DX) > 1 || FMath::Abs(DY) > 1 || (DX == 0 && DY == 0)) return false;
	if (!CellWalkable(X0, Y0) || !CellWalkable(X1, Y1)) return false;
	const float Z0 = FloorZ(X0, Y0), Z1 = FloorZ(X1, Y1);
	if (Z1 - Z0 > StepUpCm || Z0 - Z1 > DropMaxCm) return false;     // up only by a step, down as a one-way drop
	if (DX != 0 && DY != 0)
	{
		// diagonal: both corner cells must be open and level with both ends, or the capsule clips them / falls off the side
		const int32 CX[2] = { X0 + DX, X0 }, CY[2] = { Y0, Y0 + DY };
		for (int32 i = 0; i < 2; ++i)
		{
			if (!CellWalkable(CX[i], CY[i])) return false;
			const float Zc = FloorZ(CX[i], CY[i]);
			if (FMath::Abs(Zc - Z0) > StepUpCm || FMath::Abs(Zc - Z1) > StepUpCm) return false;
		}
	}
	return true;
}

AOPBreakable* AOPMap::CellBreakable(int32 X, int32 Y) const
{
	if (X < 0 || Y < 0 || X >= GW || Y >= GH || CellBreak.Num() == 0) return nullptr;
	return CellBreak[Y * GW + X].Get();
}

bool AOPMap::IsWalkable(const FVector& P) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	int32 X, Y; ToCell(P, X, Y);
	return CellWalkable(X, Y);
}

bool AOPMap::IsReachable(const FVector& P) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	int32 X, Y; ToCell(P, X, Y);
	return X >= 0 && Y >= 0 && X < GW && Y < GH && Reach[Y * GW + X] != 0;
}

bool AOPMap::GetPoint(const TCHAR* Name, FVector& Out) const
{
	if (const FVector* V = Points.Find(FName(Name))) { Out = *V; return true; }
	return false;
}

bool AOPMap::GridLOS(int32 X0, int32 Y0, int32 X1, int32 Y1) const
{
	const float DX = (float)(X1 - X0), DY = (float)(Y1 - Y0);
	const int32 N = (int32)(FMath::Max(FMath::Abs(DX), FMath::Abs(DY)) * 2.f) + 1;
	for (int32 i = 1; i < N; ++i)
	{
		const float T = (float)i / N;
		const int32 X = FMath::FloorToInt(X0 + 0.5f + DX * T), Y = FMath::FloorToInt(Y0 + 0.5f + DY * T);
		const char C = GetCell(X, Y);
		if (C == '#' || C == 'C' || C == 'w' || C == 'k') { if (C == 'w' || C == 'k') { if (BreakOpen.Num() && BreakOpen[Y * GW + X]) continue; } return false; }
	}
	return true;
}

// the line must stay on cells that are walkable, level (ramps are fine, steps and drops are not), 35 cm either side of the centre line
bool AOPMap::LineClear(const FVector2D& A, const FVector2D& B) const
{
	const FVector2D D = B - A;
	const float Len = D.Size();
	if (Len < 1.f) return true;
	const FVector2D Dir = D / Len, Perp(-Dir.Y, Dir.X);
	const int32 Steps = FMath::CeilToInt(Len / 25.f);
	float PrevZ = FLT_MAX;
	for (int32 i = 0; i <= Steps; ++i)
	{
		const FVector2D P = A + Dir * FMath::Min(i * 25.f, Len);
		float CenterZ = 0.f;
		for (int32 s = -1; s <= 1; ++s)
		{
			const FVector2D Q = P + Perp * (35.f * s);
			int32 X, Y; ToCell(FVector(Q.X, Q.Y, 0), X, Y);
			if (!CellWalkable(X, Y)) return false;
			const float Z = FloorZ(X, Y);
			if (s == 0) CenterZ = Z;
			else if (FMath::Abs(Z - CenterZ) > 12.f && i > 0) return false;
		}
		if (PrevZ != FLT_MAX && FMath::Abs(CenterZ - PrevZ) > 30.f) return false;
		PrevZ = CenterZ;
	}
	return true;
}

bool AOPMap::FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	Out.Reset();
	int32 SX, SY, GX, GY;
	ToCell(From, SX, SY); ToCell(To, GX, GY);

	auto Snap = [this](int32& X, int32& Y)
	{
		if (CellWalkable(X, Y)) return true;
		for (int32 r = 1; r <= 3; ++r)
			for (int32 dy = -r; dy <= r; ++dy)
				for (int32 dx = -r; dx <= r; ++dx)
				{
					if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != r) continue;
					if (CellWalkable(X + dx, Y + dy)) { X += dx; Y += dy; return true; }
				}
		return false;
	};
	if (!Snap(SX, SY) || !Snap(GX, GY)) return false;

	const int32 N = GW * GH;
	TArray<float> Cost; Cost.Init(MAX_flt, N);
	TArray<int32> Parent; Parent.Init(-1, N);
	TArray<uint8> Closed; Closed.Init(0, N);
	TArray<FNode> Open;
	auto Pred = [](const FNode& A, const FNode& B) { return A.F < B.F; };
	auto H = [&](int32 X, int32 Y)
	{
		const float dx = FMath::Abs(X - GX), dy = FMath::Abs(Y - GY);
		return (dx + dy) + (1.41421356f - 2.f) * FMath::Min(dx, dy);
	};
	const int32 Start = SY * GW + SX, Goal = GY * GW + GX;
	Cost[Start] = 0.f;
	Open.HeapPush({ H(SX, SY), Start }, Pred);
	static const int32 DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	bool bFound = false;
	while (Open.Num())
	{
		FNode Cur;
		Open.HeapPop(Cur, Pred);
		if (Closed[Cur.Idx]) continue;
		Closed[Cur.Idx] = 1;
		if (Cur.Idx == Goal) { bFound = true; break; }
		const int32 CX = Cur.Idx % GW, CY = Cur.Idx / GW;
		for (int32 d = 0; d < 8; ++d)
		{
			const int32 NX = CX + DX[d], NY = CY + DY[d];
			if (!CanStep(CX, CY, NX, NY)) continue;
			const int32 NI = NY * GW + NX;
			if (Closed[NI]) continue;
			const float Drop = FloorZ(CX, CY) - FloorZ(NX, NY) > StepUpCm ? 4.f : 0.f;
			const float NC = Cost[Cur.Idx] + (d >= 4 ? 1.41421356f : 1.f) + Drop;
			if (NC < Cost[NI])
			{
				Cost[NI] = NC; Parent[NI] = Cur.Idx;
				Open.HeapPush({ NC + H(NX, NY), NI }, Pred);
			}
		}
	}
	if (!bFound) return false;

	TArray<FVector> Cells;
	for (int32 I = Goal; I != -1; I = Parent[I]) Cells.Add(CellCenter(I % GW, I / GW));
	Algo::Reverse(Cells);
	// use the exact start and end when they lie in their own cells
	int32 OX, OY;
	ToCell(From, OX, OY);
	if (OX == SX && OY == SY) { Cells[0].X = From.X; Cells[0].Y = From.Y; }
	ToCell(To, OX, OY);
	if (OX == GX && OY == GY) { Cells.Last().X = To.X; Cells.Last().Y = To.Y; }

	// string pulling
	TArray<FVector> Smooth;
	int32 I = 0;
	while (I < Cells.Num() - 1)
	{
		int32 Far = I + 1;
		for (int32 J = Cells.Num() - 1; J > I + 1; --J)
		{
			if (LineClear(FVector2D(Cells[I]), FVector2D(Cells[J]))) { Far = J; break; }
		}
		Smooth.Add(Cells[Far]);
		I = Far;
	}
	if (Smooth.Num() == 0) Smooth.Add(Cells.Last());
	Out = MoveTemp(Smooth);
	return true;
}

FVector AOPMap::GetRandomWalkable() const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	for (int32 i = 0; i < 300; ++i)
	{
		const int32 X = FMath::RandRange(1, GW - 2), Y = FMath::RandRange(1, GH - 2);
		if (CellWalkable(X, Y) && Reach[Y * GW + X]) return CellCenter(X, Y);
	}
	return SiteCenter[0];
}

FTransform AOPMap::GetSpawn(EOPTeam Team, int32 Index) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	const TArray<FTransform>& L = SpawnSlots[Team == EOPTeam::Defend ? 1 : 0];
	if (L.Num() == 0) return FTransform::Identity;
	return L[FMath::Abs(Index) % L.Num()];
}

bool AOPMap::IsInBuyZone(EOPTeam Team, const FVector& P) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	int32 X, Y; ToCell(P, X, Y);
	if (X < 0 || Y < 0 || X >= GW || Y >= GH) return false;
	const uint8 C = Grid[Y * GW + X];
	return (Team == EOPTeam::Attack && C == 'T') || (Team == EOPTeam::Defend && C == 'D');
}

int32 AOPMap::GetBombsite(const FVector& P) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	int32 X, Y; ToCell(P, X, Y);
	if (X < 0 || Y < 0 || X >= GW || Y >= GH) return -1;
	const uint8 C = Grid[Y * GW + X];
	return C == 'A' ? 0 : (C == 'B' ? 1 : -1);
}

FVector AOPMap::GetBombsiteCenter(int32 Site) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	return SiteCenter[Site == 1 ? 1 : 0];
}

void AOPMap::BreakableCells(const AOPBreakable* W, TArray<int32>& Out) const
{
	const FVector L = W->GetActorLocation(), H = W->GetSize() * 0.5f;
	int32 X0, Y0, X1, Y1;
	ToCell(FVector(L.X - H.X + 1.f, L.Y - H.Y + 1.f, 0), X0, Y0);
	ToCell(FVector(L.X + H.X - 1.f, L.Y + H.Y - 1.f, 0), X1, Y1);
	for (int32 y = FMath::Max(Y0, 0); y <= FMath::Min(Y1, GH - 1); ++y)
		for (int32 x = FMath::Max(X0, 0); x <= FMath::Min(X1, GW - 1); ++x) Out.Add(y * GW + x);
}

void AOPMap::OnBreakableChanged(AOPBreakable* Wall)
{
	BuildGrid();
	if (!Wall) return;
	if (UOPLightSubsystem* LS = UOPLightSubsystem::Get(GetWorld())) LS->NotifyBreakable(Wall);
	TArray<int32> Cells;
	BreakableCells(Wall, Cells);
	for (int32 I : Cells)
	{
		if (Grid[I] != 'w' && Grid[I] != 'k') continue;
		const uint8 NewOpen = Wall->IsColumnOpen(CellCenterFlat(I % GW, I / GW)) ? 1 : 0;
		if (BreakOpen[I] != NewOpen) { BreakOpen[I] = NewOpen; ++GridVer; }
	}
}

void AOPMap::RegisterBreakable(AOPBreakable* Wall)
{
	if (!Wall) return;
	BuildGrid();
	Breakables.AddUnique(Wall);
	TArray<int32> Cells;
	BreakableCells(Wall, Cells);
	for (int32 I : Cells) if (Grid[I] == 'w' || Grid[I] == 'k') CellBreak[I] = Wall;
	OnBreakableChanged(Wall);
}

void AOPMap::ResetBreakables()
{
	for (AOPBreakable* B : Breakables)
	{
		if (B) { B->ServerReset(); OnBreakableChanged(B); }
	}
}

// ---------------------------------------------------------------------------------------------- callouts / building data
int32 AOPMap::AreaId(int32 X, int32 Y) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	if (X < 0 || Y < 0 || X >= GW || Y >= GH) return 0;
	if (AreaGrid[Y * GW + X]) return AreaGrid[Y * GW + X];
	for (int32 R = 1; R <= 3; ++R)   // walls and props: nearest painted neighbour
		for (int32 dy = -R; dy <= R; ++dy)
			for (int32 dx = -R; dx <= R; ++dx)
			{
				const int32 NX = X + dx, NY = Y + dy;
				if (NX >= 0 && NY >= 0 && NX < GW && NY < GH && AreaGrid[NY * GW + NX]) return AreaGrid[NY * GW + NX];
			}
	return 0;
}

int32 AOPMap::AreaCount() { return OPMapData::GAreaCount; }
FName AOPMap::AreaNameById(int32 Id) { return (Id > 0 && Id < OPMapData::GAreaCount) ? FName(UTF8_TO_TCHAR(OPMapData::GAreaNames[Id])) : FName(NAME_None); }
FName AOPMap::AreaKeyById(int32 Id) { return (Id > 0 && Id < OPMapData::GAreaCount) ? FName(UTF8_TO_TCHAR(OPMapData::GAreaKeys[Id])) : FName(NAME_None); }

FName AOPMap::AreaName(const FVector& P) const { int32 X, Y; ToCell(P, X, Y); return AreaNameById(AreaId(X, Y)); }
FName AOPMap::AreaKey(const FVector& P) const { int32 X, Y; ToCell(P, X, Y); return AreaKeyById(AreaId(X, Y)); }

int32 AOPMap::BuildingHeightM(int32 X, int32 Y) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	return (X < 0 || Y < 0 || X >= GW || Y >= GH) ? 0 : (int32)BldGrid[Y * GW + X];
}
