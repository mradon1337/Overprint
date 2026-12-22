#include "OPMap.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OPBreakable.h"
#include "OPVisuals.h"
#include "OPEnv.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Algo/Reverse.h"

namespace
{
	TMap<TWeakObjectPtr<const UWorld>, TWeakObjectPtr<AOPMap>> GMapCache;

	struct FRect { int32 X, Y, W, H; };

	struct FNode { float F; int32 Idx; };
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
	Grid.Init('#', GW * GH);
	BreakOpen.Init(0, GW * GH);

	auto Put = [this](int32 x0, int32 y0, int32 x1, int32 y1, char Ch)
	{
		for (int32 y = y0; y <= y1; ++y)
			for (int32 x = x0; x <= x1; ++x)
				if (x > 0 && y > 0 && x < GW - 1 && y < GH - 1) Grid[y * GW + x] = (uint8)Ch;
	};
	auto R = [&](int32 x0, int32 y0, int32 x1, int32 y1, char Ch, bool bMirror)
	{
		Put(x0, y0, x1, y1, Ch);
		if (bMirror)
		{
			const char M = Ch == 'A' ? 'B' : (Ch == 'B' ? 'A' : Ch);
			Put(x0, GH - 1 - y1, x1, GH - 1 - y0, M);
		}
	};

	// corridors and rooms
	R(10, 21, 49, 26, '.', true);   // mid
	R(2, 17, 9, 30, 'T', false);    // attack spawn
	R(50, 17, 57, 30, 'D', false);  // defend spawn
	R(4, 8, 7, 16, '.', true);      // spawn to side lane
	R(4, 6, 37, 9, '.', true);      // side lanes
	R(28, 10, 35, 19, '.', true);   // pockets behind breakable wall
	R(22, 10, 25, 20, '.', true);   // lane to mid connectors
	R(40, 14, 43, 20, '.', true);   // mid to site connectors
	R(52, 12, 55, 16, '.', true);   // defend spawn to site
	R(38, 3, 53, 13, 'A', true);    // bombsites
	// breakable walls
	R(28, 20, 35, 20, 'w', true);
	R(37, 6, 37, 9, 'w', true);
	// cover
	R(30, 23, 31, 24, 'C', false);
	R(18, 22, 18, 22, 'c', true);
	R(40, 22, 41, 22, 'c', true);
	R(14, 24, 14, 24, 'k', false);
	R(14, 6, 14, 7, 'c', true);
	R(30, 7, 31, 7, 'c', true);
	R(44, 7, 45, 8, 'C', true);
	R(40, 11, 40, 11, 'c', true);
	R(48, 4, 49, 4, 'c', true);
	R(46, 11, 46, 11, 'k', true);
	R(42, 5, 42, 5, 'k', true);
	R(51, 8, 51, 9, 'C', true);
	R(31, 13, 32, 14, 'k', true);

	// site centres
	for (int32 S = 0; S < 2; ++S)
	{
		const char Ch = S == 0 ? 'A' : 'B';
		FVector Sum = FVector::ZeroVector; int32 N = 0;
		for (int32 y = 0; y < GH; ++y)
			for (int32 x = 0; x < GW; ++x)
				if (Grid[y * GW + x] == (uint8)Ch) { Sum += CellCenterFlat(x, y); ++N; }
		SiteCenter[S] = N ? Sum / N : FVector::ZeroVector;
	}
}

void AOPMap::BuildVisuals()
{
	if (Pieces.Num() > 0) return;
	// environment first: light, sky, floor contact texture (materials read it)
	AOPEnv* Env = nullptr;
	if (UWorld* W = GetWorld())
	{
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Env = W->SpawnActor<AOPEnv>(AOPEnv::StaticClass(), FTransform::Identity, P);
		if (Env) Env->Prepare(this);
	}
	UMaterialInstanceDynamic* BodyMat = nullptr;
	int32 Counter = 0;

	// Collision bodies. Hidden ones only collide; the environment draws their visible look.
	auto Add = [&](const FVector& Center, const FVector& Size, bool bVisible)
	{
		if (bVisible && !BodyMat) { FOPPaintSpec S; S.C1 = FLinearColor(0.92f, 0.84f, 0.70f); S.C2 = FLinearColor(0.75f, 0.55f, 0.40f); BodyMat = OPPaint(this, S); }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("OPBlk_%d"), Counter++));
		C->SetNetAddressable();
		C->SetIsReplicated(false);
		C->SetMobility(EComponentMobility::Static);
		C->SetStaticMesh(OPCube());
		if (bVisible) C->SetMaterial(0, BodyMat);
		C->SetCastShadow(bVisible);
		C->SetCanEverAffectNavigation(false);
		C->SetupAttachment(MapRoot);
		C->SetRelativeLocation(Center);
		C->SetRelativeScale3D(Size / 100.f);
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionObjectType(ECC_WorldStatic);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		if (!bVisible) C->SetVisibility(false);
		C->RegisterComponent();
		Pieces.Add(C);
	};

	auto Merge = [this](TFunctionRef<bool(int32, int32)> Pred)
	{
		TArray<FRect> Out;
		TArray<uint8> Used; Used.Init(0, GW * GH);
		for (int32 y = 0; y < GH; ++y)
			for (int32 x = 0; x < GW; ++x)
			{
				if (Used[y * GW + x] || !Pred(x, y)) continue;
				int32 W = 1;
				while (x + W < GW && !Used[y * GW + x + W] && Pred(x + W, y)) ++W;
				int32 H = 1;
				for (; y + H < GH; ++H)
				{
					bool bRow = true;
					for (int32 i = 0; i < W; ++i)
						if (Used[(y + H) * GW + x + i] || !Pred(x + i, y + H)) { bRow = false; break; }
					if (!bRow) break;
				}
				for (int32 j = 0; j < H; ++j)
					for (int32 i = 0; i < W; ++i) Used[(y + j) * GW + x + i] = 1;
				Out.Add({ x, y, W, H });
			}
		return Out;
	};

	auto AddRects = [&](const TArray<FRect>& Rects, float Height, bool bVisible)
	{
		for (const FRect& Q : Rects)
		{
			const FVector A = CellCenterFlat(Q.X, Q.Y), B = CellCenterFlat(Q.X + Q.W - 1, Q.Y + Q.H - 1);
			const FVector Mid((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, Height * 0.5f);
			Add(Mid, FVector(Q.W * Cell, Q.H * Cell, Height), bVisible);
		}
	};

	// floor: one big invisible slab, top at Z = 0 (the environment draws the paving)
	Add(FVector(0, 0, -50.f), FVector(GW * Cell, GH * Cell, 100.f), false);

	auto G = [this](int32 x, int32 y) -> char
	{
		return (x < 0 || y < 0 || x >= GW || y >= GH) ? '#' : (char)Grid[y * GW + x];
	};

	// walls: only cells touching open space
	AddRects(Merge([&](int32 x, int32 y)
	{
		if (G(x, y) != '#') return false;
		for (int32 dy = -1; dy <= 1; ++dy)
			for (int32 dx = -1; dx <= 1; ++dx)
				if (G(x + dx, y + dy) != '#') return true;
		return false;
	}), 400.f, true);

	AddRects(Merge([&](int32 x, int32 y) { return G(x, y) == 'c'; }), 100.f, false);
	AddRects(Merge([&](int32 x, int32 y) { return G(x, y) == 'C'; }), 200.f, false);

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
				FVector C = CellCenterFlat(x, y); C.Z = 50.f;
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
				const FVector C((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, 150.f);
				Make(C, bAlongX ? FVector(Len * Cell, 25.f, 300.f) : FVector(25.f, Len * Cell, 300.f));
			}
		}
}

bool AOPMap::CellWalkable(int32 X, int32 Y) const
{
	if (X < 0 || Y < 0 || X >= GW || Y >= GH || Grid.Num() == 0) return false;
	const int32 I = Y * GW + X;
	switch (Grid[I])
	{
	case '#': case 'c': case 'C': return false;
	case 'w': case 'k': return BreakOpen[I] != 0;
	default: return true;
	}
}

bool AOPMap::IsWalkable(const FVector& P) const
{
	const_cast<AOPMap*>(this)->BuildGrid();
	int32 X, Y; ToCell(P, X, Y);
	return CellWalkable(X, Y);
}

bool AOPMap::LineClear(const FVector2D& A, const FVector2D& B) const
{
	const FVector2D D = B - A;
	const float Len = D.Size();
	if (Len < 1.f) return true;
	const FVector2D Dir = D / Len, Perp(-Dir.Y, Dir.X);
	const int32 Steps = FMath::CeilToInt(Len / 25.f);
	for (int32 i = 0; i <= Steps; ++i)
	{
		const FVector2D P = A + Dir * FMath::Min(i * 25.f, Len);
		for (int32 s = -1; s <= 1; ++s)
		{
			const FVector2D Q = P + Perp * (35.f * s);
			int32 X, Y; ToCell(FVector(Q.X, Q.Y, 0), X, Y);
			if (!CellWalkable(X, Y)) return false;
		}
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
			if (!CellWalkable(NX, NY)) continue;
			if (d >= 4 && (!CellWalkable(CX + DX[d], CY) || !CellWalkable(CX, CY + DY[d]))) continue;
			const int32 NI = NY * GW + NX;
			if (Closed[NI]) continue;
			const float NC = Cost[Cur.Idx] + (d >= 4 ? 1.41421356f : 1.f);
			if (NC < Cost[NI])
			{
				Cost[NI] = NC; Parent[NI] = Cur.Idx;
				Open.HeapPush({ NC + H(NX, NY), NI }, Pred);
			}
		}
	}
	if (!bFound) return false;

	TArray<FVector> Cells;
	for (int32 I = Goal; I != -1; I = Parent[I]) Cells.Add(CellCenterFlat(I % GW, I / GW));
	Algo::Reverse(Cells);
	// use the exact start and end when they lie in their own cells
	int32 OX, OY;
	ToCell(From, OX, OY);
	if (OX == SX && OY == SY) Cells[0] = FVector(From.X, From.Y, 0.f);
	ToCell(To, OX, OY);
	if (OX == GX && OY == GY) Cells.Last() = FVector(To.X, To.Y, 0.f);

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
		if (CellWalkable(X, Y)) return CellCenterFlat(X, Y);
	}
	return SiteCenter[0];
}

FTransform AOPMap::GetSpawn(EOPTeam Team, int32 Index) const
{
	const int32 I = FMath::Abs(Index) % 24;
	const int32 Row = I % 6, Col = I / 6;
	int32 X = 3 + Col * 2;
	const int32 Y = 18 + Row * 2;
	if (Team == EOPTeam::Defend) X = GW - 1 - X;
	const FVector P = CellCenterFlat(X, Y);
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-P.Y, -P.X));
	return FTransform(FRotator(0.f, Yaw, 0.f), P);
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

bool AOPMap::CanStep(int32 X0, int32 Y0, int32 X1, int32 Y1) const
{
	if (!CellWalkable(X0, Y0) || !CellWalkable(X1, Y1)) return false;
	const int32 DX = X1 - X0, DY = Y1 - Y0;
	if (FMath::Abs(DX) > 1 || FMath::Abs(DY) > 1 || (DX == 0 && DY == 0)) return false;
	if (DX != 0 && DY != 0 && (!CellWalkable(X0 + DX, Y0) || !CellWalkable(X0, Y0 + DY))) return false;
	return FloorZ(X1, Y1) - FloorZ(X0, Y0) <= 35.f && FloorZ(X0, Y0) - FloorZ(X1, Y1) <= 180.f;
}

AOPBreakable* AOPMap::CellBreakable(int32 X, int32 Y) const
{
	const int32 I = Y * GW + X;
	for (AOPBreakable* B : Breakables)
	{
		if (!B) continue;
		TArray<int32> Cells; BreakableCells(B, Cells);
		if (Cells.Contains(I)) return B;
	}
	return nullptr;
}

void AOPMap::OnBreakableChanged(AOPBreakable* Wall)
{
	BuildGrid();
	if (!Wall) return;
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
	Breakables.AddUnique(Wall);
	OnBreakableChanged(Wall);
}

void AOPMap::ResetBreakables()
{
	for (AOPBreakable* B : Breakables)
	{
		if (B) { B->ServerReset(); OnBreakableChanged(B); }
	}
}
