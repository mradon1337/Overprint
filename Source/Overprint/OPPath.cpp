#include "OPPath.h"
#include "OPMap.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Engine/World.h"
#include "Algo/Reverse.h"

namespace
{
	constexpr int32 DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	constexpr int32 DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	constexpr float Diag = 1.41421356f;
	inline bool NodeLess(const FOPNav::FNode& A, const FOPNav::FNode& B) { return A.F < B.F; }
}

FOPNav& FOPNav::Get() { static FOPNav S; return S; }

void FOPNav::Alloc()
{
	N = W * H;
	Walk.Init(0, N); Edge.Init(0, N); EdgeB.Init(0, N); Zc.Init(0, N); Dt.Init(0, N); SiteId.Init(-1, N);
	G.SetNumUninitialized(N); Par.SetNumUninitialized(N); GSt.Init(0, N); CSt.Init(0, N); Stamp = 0;
	for (int32 t = 0; t < 3; ++t) { Crowd[t].Init(0, N); Danger[t].Init(0, N); }
	Heap.Reserve(N * 2);
	bActive = false; Queue.Reset(); Done.Reset(); DoneAt.Reset();
	for (FCache& C : Cache) C = FCache();
}

bool FOPNav::ToCell(const FVector& P, int32& X, int32& Y) const
{
	X = FMath::FloorToInt((P.X - Org.X) / Cs); Y = FMath::FloorToInt((P.Y - Org.Y) / Cs);
	return X >= 0 && Y >= 0 && X < W && Y < H;
}

int32 FOPNav::Snap(int32 I, int32 MaxR) const
{
	if (I < 0 || I >= N) return -1;
	if (Walk[I] & 1) return I;
	const int32 X = I % W, Y = I / W;
	for (int32 r = 1; r <= MaxR; ++r)
		for (int32 dy = -r; dy <= r; ++dy)
			for (int32 dx = -r; dx <= r; ++dx)
			{
				if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != r) continue;
				const int32 nx = X + dx, ny = Y + dy;
				if (nx >= 0 && ny >= 0 && nx < W && ny < H && (Walk[ny * W + nx] & 1)) return ny * W + nx;
			}
	return -1;
}

// ------------------------------------------------------------------ snapshot

bool FOPNav::EnsureCurrent(const AOPMap* Map)
{
	if (!Map || bSynthetic) return bValid;
	if (bValid && SrcMap.Get() == Map && Version == Map->GridVersion()) return true;
	const bool bFirst = !bValid || SrcMap.Get() != Map;
	if (bFirst)
	{
		W = AOPMap::GW; H = AOPMap::GH; Cs = AOPMap::CellSize;
		const FVector C0 = Map->CellCenter(0, 0);
		Org = FVector2D(C0.X - Cs * 0.5f, C0.Y - Cs * 0.5f);
		Alloc();
		SrcMap = Map;
		Learned.Reset();
	}
	if (bFirst) BuildEdges(Map); else UpdateEdges(Map);
	Version = Map->GridVersion();
	bValid = true;
	++Rebuilds;
	Invalidate(); // a running search starts again on the new grid, the answer is still owed
	if (bFirst) Analyze(Map);
	return true;
}

uint8 FOPNav::ReadWalk(const AOPMap* Map, int32 I) const
{
	if (Learned.Contains(I)) return 0;
	const int32 x = I % W, y = I / W;
	if (Map->CellWalkable(x, y)) return 1;
	return Map->CellBreakable(x, y) ? 2 : 0;
}

// bits 0..3 of a cell: straight steps
void FOPNav::OrthEdges(const AOPMap* Map, int32 I, bool bBreak, TArray<uint8>& E) const
{
	E[I] = 0;
	auto Ok = [&](int32 c) { return (Walk[c] & 1) || (bBreak && (Walk[c] & 2)); };
	if (!Ok(I)) return;
	const int32 x = I % W, y = I / W;
	for (int32 d = 0; d < 4; ++d)
	{
		const int32 nx = x + DX[d], ny = y + DY[d];
		if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
		const int32 J = ny * W + nx;
		if (!Ok(J)) continue;
		const bool bStep = bBreak ? (Zc[J] - Zc[I] <= 35 && Zc[I] - Zc[J] <= 180) : Map->CanStep(x, y, nx, ny);
		if (bStep) E[I] |= (1 << d);
	}
}

// bits 4..7: diagonals need both orthogonal moves from both sides (straight bits of the neighbours must be up to date)
void FOPNav::DiagEdges(const AOPMap* Map, int32 I, bool bBreak, TArray<uint8>& E) const
{
	auto Ok = [&](int32 c) { return (Walk[c] & 1) || (bBreak && (Walk[c] & 2)); };
	if (!Ok(I)) return;
	const int32 x = I % W, y = I / W;
	for (int32 d = 4; d < 8; ++d)
	{
		const int32 nx = x + DX[d], ny = y + DY[d];
		if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
		const int32 J = ny * W + nx;
		if (!Ok(J)) continue;
		const int32 A = y * W + nx, B = ny * W + x;
		if (!Ok(A) || !Ok(B)) continue;
		const int32 dxd = DX[d] > 0 ? 0 : 1, dyd = DY[d] > 0 ? 2 : 3; // bit of +x / -x, +y / -y
		if (!(E[I] & (1 << dxd)) || !(E[I] & (1 << dyd))) continue;
		if (!(E[A] & (1 << dyd)) || !(E[B] & (1 << dxd))) continue;
		const bool bStep = bBreak ? (Zc[J] - Zc[I] <= 35 && Zc[I] - Zc[J] <= 180) : Map->CanStep(x, y, nx, ny);
		if (bStep) E[I] |= (1 << d);
	}
}

// distance to blocked (chebyshev), two passes
void FOPNav::BuildDt()
{
	for (int32 I = 0; I < N; ++I) Dt[I] = (Walk[I] & 1) ? 255 : 0;
	for (int32 y = 0; y < H; ++y)
		for (int32 x = 0; x < W; ++x)
		{
			const int32 I = y * W + x; if (!Dt[I]) continue;
			int32 v = (x == 0 || y == 0 || x == W - 1 || y == H - 1) ? 1 : 255;
			if (x > 0) v = FMath::Min<int32>(v, Dt[I - 1] + 1);
			if (y > 0) { v = FMath::Min<int32>(v, Dt[I - W] + 1); if (x > 0) v = FMath::Min<int32>(v, Dt[I - W - 1] + 1); if (x < W - 1) v = FMath::Min<int32>(v, Dt[I - W + 1] + 1); }
			Dt[I] = (uint8)v;
		}
	for (int32 y = H - 1; y >= 0; --y)
		for (int32 x = W - 1; x >= 0; --x)
		{
			const int32 I = y * W + x; if (!Dt[I]) continue;
			int32 v = Dt[I];
			if (x < W - 1) v = FMath::Min<int32>(v, Dt[I + 1] + 1);
			if (y < H - 1) { v = FMath::Min<int32>(v, Dt[I + W] + 1); if (x < W - 1) v = FMath::Min<int32>(v, Dt[I + W + 1] + 1); if (x > 0) v = FMath::Min<int32>(v, Dt[I + W - 1] + 1); }
			Dt[I] = (uint8)v;
		}
}

void FOPNav::BuildEdges(const AOPMap* Map)
{
	for (int32 I = 0; I < N; ++I) Zc[I] = (int16)FMath::RoundToInt(Map->FloorZ(I % W, I / W));
	for (int32 I = 0; I < N; ++I) Walk[I] = ReadWalk(Map, I);
	for (int32 I = 0; I < N; ++I) { OrthEdges(Map, I, false, Edge); OrthEdges(Map, I, true, EdgeB); }
	for (int32 I = 0; I < N; ++I) { DiagEdges(Map, I, false, Edge); DiagEdges(Map, I, true, EdgeB); }
	BuildDt();
}

// after a wall opened (or a cell was learned): only the changed cells and their neighbours
int32 FOPNav::UpdateEdges(const AOPMap* Map)
{
	TArray<int32> Changed, Around;
	for (int32 I = 0; I < N; ++I) { const uint8 F = ReadWalk(Map, I); if (F != Walk[I]) { Walk[I] = F; Changed.Add(I); } }
	if (!Changed.Num()) return 0;
	for (int32 C : Changed)
		for (int32 dy = -1; dy <= 1; ++dy)
			for (int32 dx = -1; dx <= 1; ++dx)
			{
				const int32 x = C % W + dx, y = C / W + dy;
				if (x >= 0 && y >= 0 && x < W && y < H) Around.AddUnique(y * W + x);
			}
	for (int32 I : Around) { OrthEdges(Map, I, false, Edge); OrthEdges(Map, I, true, EdgeB); }
	for (int32 I : Around) { DiagEdges(Map, I, false, Edge); DiagEdges(Map, I, true, EdgeB); }
	BuildDt();
	return Changed.Num();
}

// the grid changed under the searches: forget cached paths, restart the running search
void FOPNav::Invalidate()
{
	for (FCache& C : Cache) C = FCache();
	if (bActive) { const FReq R = Cur; BeginSearch(R); }
}

void FOPNav::BuildSynthetic(int32 InW, int32 InH, int32 Seed)
{
	bSynthetic = true; W = InW; H = InH; Cs = 100.f; Org = FVector2D(-W * 50.f, -H * 50.f);
	Alloc();
	FRandomStream R(Seed);
	for (int32 I = 0; I < N; ++I) Walk[I] = 1;
	for (int32 x = 0; x < W; ++x) { Walk[x] = 0; Walk[(H - 1) * W + x] = 0; }
	for (int32 y = 0; y < H; ++y) { Walk[y * W] = 0; Walk[y * W + W - 1] = 0; }
	// rooms: random wall blocks with door gaps, like a map with corridors
	for (int32 k = 0; k < 90; ++k)
	{
		const int32 bw = R.RandRange(2, 16), bh = R.RandRange(2, 12), bx = R.RandRange(2, W - 3 - bw), by = R.RandRange(2, H - 3 - bh);
		for (int32 y = by; y < by + bh; ++y) for (int32 x = bx; x < bx + bw; ++x) Walk[y * W + x] = 0;
	}
	for (int32 I = 0; I < N; ++I) Zc[I] = 0;
	auto Build = [&](TArray<uint8>& E)
	{
		for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x)
		{
			const int32 I = y * W + x; E[I] = 0; if (!(Walk[I] & 1)) continue;
			for (int32 d = 0; d < 8; ++d)
			{
				const int32 nx = x + DX[d], ny = y + DY[d];
				if (nx < 0 || ny < 0 || nx >= W || ny >= H || !(Walk[ny * W + nx] & 1)) continue;
				if (d >= 4 && (!(Walk[y * W + nx] & 1) || !(Walk[ny * W + x] & 1))) continue;
				E[I] |= (1 << d);
			}
		}
	};
	Build(Edge); Build(EdgeB);
	for (int32 I = 0; I < N; ++I) Dt[I] = (Walk[I] & 1) ? 3 : 0;
	bValid = true; Version = 0;
}

// ------------------------------------------------------------------ search

void FOPNav::BeginSearch(const FReq& R)
{
	if (++Stamp == 0) { GSt.Init(0, N); CSt.Init(0, N); Stamp = 1; }
	Heap.Reset();
	Cur = R; bActive = true; CurExpanded = 0; CurSpent = 0; CurStartT = CurSliceT = FPlatformTime::Seconds();
	G[R.Start] = 0.f; GSt[R.Start] = Stamp; Par[R.Start] = -1;
	Heap.HeapPush({ 0.f, R.Start }, NodeLess);
}

int32 FOPNav::StepSearch(int32 MaxExp)
{
	const uint8* E = (Cur.Flags & OPPF_Breakables) ? EdgeB.GetData() : Edge.GetData();
	const uint8* Cw = (Cur.Flags & OPPF_CostMaps) ? Crowd[Cur.Team].GetData() : nullptr;
	const uint8* Dg = (Cur.Flags & OPPF_CostMaps) ? Danger[Cur.Team].GetData() : nullptr;
	const int32 GX = Cur.Goal % W, GY = Cur.Goal / W;
	int32 Exp = 0;
	while (Heap.Num() && Exp < MaxExp)
	{
		FNode C; Heap.HeapPop(C, NodeLess, EAllowShrinking::No);
		if (CSt[C.I] == Stamp) continue;
		CSt[C.I] = Stamp; ++Exp; ++CurExpanded;
		if (C.I == Cur.Goal) return 1;
		const int32 cx = C.I % W, cy = C.I / W;
		const uint8 M = E[C.I];
		for (int32 d = 0; d < 8; ++d)
		{
			if (!(M & (1 << d))) continue;
			const int32 nx = cx + DX[d], ny = cy + DY[d], J = ny * W + nx;
			if (CSt[J] == Stamp) continue;
			float Step = d < 4 ? 1.f : Diag;
			if (Dt[J] == 1) Step += 0.12f;
			if (Zc[J] - Zc[C.I] < -35) Step += 3.f;
			if (Walk[J] & 2) Step += 10.f;
			if (Cw) Step += Cw[J] * (1.f / 24.f) + Dg[J] * (1.f / 12.f);
			const float NG = G[C.I] + Step;
			if (GSt[J] == Stamp && NG >= G[J]) continue;
			GSt[J] = Stamp; G[J] = NG; Par[J] = C.I;
			const float dx = (float)FMath::Abs(nx - GX), dy = (float)FMath::Abs(ny - GY);
			Heap.HeapPush({ NG + (dx + dy) + (Diag - 2.f) * FMath::Min(dx, dy), J }, NodeLess);
		}
	}
	return Heap.Num() ? 0 : 2;
}

bool FOPNav::LineClear(const FVector2D& A, const FVector2D& B) const
{
	const FVector2D D = B - A; const float Len = D.Size();
	if (Len < 1.f) return true;
	const FVector2D Dir = D / Len, Perp(-Dir.Y, Dir.X);
	const int32 Steps = FMath::CeilToInt(Len / 30.f);
	int32 PrevC = -1;
	for (int32 i = 0; i <= Steps; ++i)
	{
		const FVector2D P = A + Dir * FMath::Min(i * 30.f, Len);
		int32 CX = 0, CY = 0;
		if (!ToCell(FVector(P.X, P.Y, 0), CX, CY)) return false;
		const int32 Ci = CY * W + CX;
		if (!(Walk[Ci] & 1)) return false;
		if (PrevC >= 0 && PrevC != Ci)
		{
			if (FMath::Abs((int32)Zc[Ci] - (int32)Zc[PrevC]) > 25) return false;
			// diagonal moves between cells need both side cells free
			if (PrevC % W != CX && PrevC / W != CY && (!(Walk[PrevC / W * W + CX] & 1) || !(Walk[CY * W + PrevC % W] & 1))) return false;
		}
		PrevC = Ci;
		for (int32 s = -1; s <= 1; s += 2)
		{
			const FVector2D Q = P + Perp * (36.f * s);
			int32 QX, QY;
			if (!ToCell(FVector(Q.X, Q.Y, 0), QX, QY)) return false;
			const int32 Qi = QY * W + QX;
			if (!(Walk[Qi] & 1) || FMath::Abs((int32)Zc[Qi] - (int32)Zc[Ci]) > 40) return false;
		}
	}
	return true;
}

void FOPNav::Pull(const TArray<int32>& Raw, const FVector& From, const FVector& To, uint32 Flags, FOPPathResult& Out) const
{
	Out.Pts.Reset(); Out.Cells = Raw; Out.bOk = true; Out.FirstBreakCell = -1;
	const int32 MaxPull = (Flags & OPPF_Recover) ? 3 : 40; // a stuck bot follows the cells, no corner cutting
	for (int32 c : Raw) if (Walk[c] & 2) { Out.FirstBreakCell = c; break; }
	TArray<FVector> Pt; Pt.Reserve(Raw.Num());
	for (int32 c : Raw) Pt.Add(CellPos(c));
	// exact ends when in own cells
	if (CellOf(From) == Raw[0]) Pt[0] = FVector(From.X, From.Y, Pt[0].Z);
	if (CellOf(To) == Raw.Last()) Pt.Last() = FVector(To.X, To.Y, Pt.Last().Z);
	int32 I = 0;
	while (I < Pt.Num() - 1)
	{
		int32 Far = I + 1;
		const int32 Hi = FMath::Min(Pt.Num() - 1, I + MaxPull);
		for (int32 J = Hi; J > I + 1; --J)
		{
			bool bBrk = false;
			if (Out.FirstBreakCell >= 0) for (int32 k = I; k <= J; ++k) if (Walk[Raw[k]] & 2) { bBrk = true; break; }
			if (bBrk) continue;
			if (LineClear(FVector2D(Pt[I]), FVector2D(Pt[J]))) { Far = J; break; }
		}
		Out.Pts.Add(Pt[Far]); I = Far;
	}
	if (Out.Pts.Num() == 0) Out.Pts.Add(Pt.Last());
	Out.Len = 0; for (int32 k = 1; k < Raw.Num(); ++k) Out.Len += (Raw[k] % W != Raw[k - 1] % W && Raw[k] / W != Raw[k - 1] / W) ? Diag : 1.f;
}

void FOPNav::Finish(bool bFound, FOPPathResult& Out)
{
	Out = FOPPathResult();
	if (!bFound) return;
	TArray<int32> Raw;
	for (int32 I = Cur.Goal; I != -1; I = Par[I]) Raw.Add(I);
	Algo::Reverse(Raw);
	Pull(Raw, Cur.From, Cur.To, Cur.Flags, Out);
}

bool FOPNav::FindSync(const FVector& From, const FVector& To, int32 Team, uint32 Flags, FOPPathResult& Out)
{
	Out = FOPPathResult();
	if (!bValid) return false;
	const int32 S = Snap(CellOf(From)), Gl = Snap(CellOf(To));
	if (S < 0 || Gl < 0) return false;
	const double T0 = FPlatformTime::Seconds();
	FReq R{ 0, S, Gl, (uint8)Team, Flags, From, To, 0 };
	const bool bSaveActive = bActive; FReq SaveCur = Cur; // sync search must not clobber a sliced one: restart it after
	BeginSearch(R);
	int32 St; do { St = StepSearch(1 << 20); } while (St == 0);
	Finish(St == 1, Out);
	bActive = false;
	if (bSaveActive) { BeginSearch(SaveCur); }
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	SumSearchMs += Ms; MaxSearchMs = FMath::Max(MaxSearchMs, Ms); ++SearchCount; if (bKeepTimes) SearchTimesMs.Add(Ms);
	return Out.bOk;
}

double FOPNav::Clock() const
{
	const AOPMap* Map = SrcMap.Get();
	const UWorld* World = Map ? Map->GetWorld() : nullptr;
	return World ? World->GetTimeSeconds() : FPlatformTime::Seconds(); // no map: the synthetic path benchmark
}

uint32 FOPNav::Submit(const FVector& From, const FVector& To, int32 Team, uint32 Flags)
{
	FReq R{ NextTicket++, CellOf(From), CellOf(To), (uint8)Team, Flags, From, To, Clock() };
	R.Start = Snap(R.Start); R.Goal = Snap(R.Goal);
	if (R.Start < 0 || R.Goal < 0) { Done.Add(R.Ticket, FOPPathResult()); DoneAt.Add(R.Ticket, R.SubmitT); return R.Ticket; }
	// cache
	const double Now = Clock();
	for (FCache& C : Cache)
		if (!(Flags & OPPF_Recover) && C.Start == R.Start && C.Goal == R.Goal && C.Team == R.Team && C.Flags == R.Flags && Now >= C.T && Now - C.T < 4.0)
		{
			FOPPathResult Res = C.R;
			if (Res.bOk && CellOf(To) == R.Goal && Res.Pts.Num()) Res.Pts.Last() = FVector(To.X, To.Y, Res.Pts.Last().Z);
			Done.Add(R.Ticket, Res); DoneAt.Add(R.Ticket, Now); ++CacheHits;
			return R.Ticket;
		}
	Queue.Add(R);
	return R.Ticket;
}

bool FOPNav::Poll(uint32 Ticket, FOPPathResult& Out)
{
	if (FOPPathResult* P = Done.Find(Ticket)) { Out = MoveTemp(*P); Done.Remove(Ticket); DoneAt.Remove(Ticket); return true; }
	return false;
}

void FOPNav::Cancel(uint32 Ticket)
{
	for (int32 i = 0; i < Queue.Num(); ++i) if (Queue[i].Ticket == Ticket) { Queue.RemoveAt(i); break; }
	if (bActive && Cur.Ticket == Ticket) bActive = false;
	Done.Remove(Ticket); DoneAt.Remove(Ticket);
}

void FOPNav::PumpOncePerFrame(double BudgetSec)
{
	if (LastFrame == GFrameCounter) return;
	LastFrame = GFrameCounter;
	Pump(BudgetSec);
}

void FOPNav::Pump(double Budget)
{
	const double T0 = FPlatformTime::Seconds();
	if (SrcMap.IsValid() && !bSynthetic && Version != SrcMap->GridVersion()) { EnsureCurrent(SrcMap.Get()); }
	// decay of cost maps once a second of game time (which starts over with a new world)
	const double Game = Clock();
	if (Game - LastDecay > 1.0 || Game < LastDecay)
	{
		LastDecay = Game;
		for (int32 t = 1; t < 3; ++t)
			for (int32 i = 0; i < N; ++i)
			{
				Crowd[t][i] = Crowd[t][i] > 10 ? Crowd[t][i] - 10 : 0;
				Danger[t][i] = Danger[t][i] > 20 ? Danger[t][i] - 20 : 0;
			}
		// forget results nobody took
		for (auto It = DoneAt.CreateIterator(); It; ++It) if (Game - It.Value() > 5.0) { Done.Remove(It.Key()); It.RemoveCurrent(); }
	}
	if (bActive) CurSliceT = T0;
	// a fixed time step (measurements only) counts nodes instead of time, so a busy computer gives bots no slower paths
	const bool bFixedStep = FApp::UseFixedTimeStep() && !bSynthetic; int32 NodesLeft = FMath::Max(48, FMath::RoundToInt(Budget * 1000.0 * NodesPerMs));
	while (true)
	{
		if (!bActive)
		{
			if (Queue.Num() == 0) break;
			FReq R = Queue[0]; Queue.RemoveAt(0);
			BeginSearch(R);
		}
		const int32 St = StepSearch(48);
		if (St != 0)
		{
			FOPPathResult Res; Finish(St == 1, Res);
			const double End = FPlatformTime::Seconds();
			const double Ms = (CurSpent + (End - CurSliceT)) * 1000.0;
			SumSearchMs += Ms; MaxSearchMs = FMath::Max(MaxSearchMs, Ms);
			++SearchCount; ExpandedSum += CurExpanded;
			Done.Add(Cur.Ticket, Res); DoneAt.Add(Cur.Ticket, Game);
			FCache& C = Cache[CacheNext++ % UE_ARRAY_COUNT(Cache)];
			C.Start = Cur.Start; C.Goal = Cur.Goal; C.Team = Cur.Team; C.Flags = Cur.Flags; C.T = Game; C.R = Res;
			bActive = false;
		}
		if (bFixedStep ? (NodesLeft -= 48) <= 0 : FPlatformTime::Seconds() - T0 >= Budget) break;
	}
	const double Spent = (FPlatformTime::Seconds() - T0) * 1000.0;
	if (bActive) CurSpent += FPlatformTime::Seconds() - CurSliceT;
	FrameSpentMs = Spent; MaxFrameMs = FMath::Max(MaxFrameMs, Spent); SumFrameMs += Spent; ++Frames;
}

void FOPNav::AddRouteCrowd(int32 Team, const TArray<int32>& Cells, int32 From, int32 Amount)
{
	if (Team < 1 || Team > 2) return;
	for (int32 k = FMath::Max(0, From); k < Cells.Num(); ++k)
	{
		const int32 c = Cells[k], cx = c % W, cy = c / W;
		for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
		{
			const int32 x = cx + dx, y = cy + dy; if (x < 0 || y < 0 || x >= W || y >= H) continue;
			uint8& v = Crowd[Team][y * W + x]; v = (uint8)FMath::Min(255, v + (dx == 0 && dy == 0 ? Amount : Amount / 2));
		}
	}
}

void FOPNav::BlockCell(int32 C)
{
	const AOPMap* Map = SrcMap.Get();
	if (!Map || C < 0 || C >= N || !(Walk[C] & 1)) return;
	Learned.AddUnique(C);
	UpdateEdges(Map);
	Invalidate();
	UE_LOG(LogTemp, Display, TEXT("OPBOT learned blocked cell %d,%d (grid said walkable, collision said no)"), C % W, C / W);
}

void FOPNav::ClearLearned()
{
	if (!Learned.Num()) return;
	Learned.Reset();
	if (const AOPMap* Map = SrcMap.Get()) { UpdateEdges(Map); Invalidate(); }
}

void FOPNav::BenchRebuild(const AOPMap* Map)
{
	auto Report = [](const TCHAR* What, TArray<double>& T) { T.Sort(); UE_LOG(LogTemp, Display, TEXT("OPBOT rebuild bench (game thread) %s: median %.3f ms, worst %.3f ms"), What, T[T.Num() / 2], T.Last()); };
	TArray<double> Full, Part;
	TArray<int32> Free; for (int32 i = 0; i < N; ++i) if (Walk[i] & 1) Free.Add(i);
	FRandomStream R(11); int32 Diff = 0;
	for (int32 k = 0; k < 40; ++k)
	{
		double T0 = FPlatformTime::Seconds(); BuildEdges(Map); Full.Add((FPlatformTime::Seconds() - T0) * 1000.0);
		// block a 3 x 1 patch (the size of an opened wall), update only around it, compare with a full rebuild
		const int32 C = Free[R.RandRange(0, Free.Num() - 1)];
		Learned.Reset(); Learned.Add(C); Learned.Add(FMath::Min(N - 1, C + 1)); Learned.Add(FMath::Min(N - 1, C + 2));
		T0 = FPlatformTime::Seconds(); UpdateEdges(Map); Part.Add((FPlatformTime::Seconds() - T0) * 1000.0);
		for (int32 Back = 0; Back < 2; ++Back)
		{
			const TArray<uint8> E = Edge, Eb = EdgeB, D = Dt;
			BuildEdges(Map);
			for (int32 i = 0; i < N; ++i) if (E[i] != Edge[i] || Eb[i] != EdgeB[i] || D[i] != Dt[i]) ++Diff;
			if (!Back) { Learned.Reset(); UpdateEdges(Map); }
		}
	}
	Invalidate();
	Report(TEXT("full"), Full); Report(TEXT("changed cells only"), Part);
	UE_LOG(LogTemp, Display, TEXT("OPBOT rebuild check: cells that differ from a full rebuild = %d"), Diff);
}

bool FOPNav::PathAway(const FVector& From, const FVector& Threat, float MinDist, FRandomStream& Rnd, TArray<FVector>& Out) const
{
	Out.Reset();
	const int32 S = Snap(CellOf(From));
	if (!bValid || S < 0) return false;
	const int32 Th = CellOf(Threat);
	TArray<int32> Open; TMap<int32, int32> From_; Open.Add(S); From_.Add(S, -1);
	TArray<int32> Hidden, Seen;
	for (int32 h = 0; h < Open.Num() && h < 700 && Hidden.Num() < 12; ++h)
	{
		const int32 I = Open[h];
		if (FVector::Dist2D(CellPos(I), Threat) >= MinDist)
		{
			if (Th >= 0 && !GridLOS(I, Th)) Hidden.Add(I); else if (Seen.Num() < 12) Seen.Add(I);
		}
		for (int32 d = 0; d < 8; ++d)
		{
			if (!(Edge[I] & (1 << d))) continue;
			const int32 J = I + DY[d] * W + DX[d];
			if (!From_.Contains(J)) { From_.Add(J, I); Open.Add(J); }
		}
	}
	const TArray<int32>& Pick = Hidden.Num() ? Hidden : Seen;
	if (!Pick.Num()) return false;
	for (int32 I = Pick[Rnd.RandRange(0, FMath::Min(Pick.Num(), 6) - 1)]; I != S && I >= 0; I = From_[I]) Out.Add(CellPos(I));
	Algo::Reverse(Out);
	return Out.Num() > 0;
}

void FOPNav::AddDanger(int32 Team, int32 Cell, int32 R, int32 Amount)
{
	if (Team < 1 || Team > 2 || Cell < 0) return;
	const int32 cx = Cell % W, cy = Cell / W;
	for (int32 dy = -R; dy <= R; ++dy) for (int32 dx = -R; dx <= R; ++dx)
	{
		const int32 x = cx + dx, y = cy + dy; if (x < 0 || y < 0 || x >= W || y >= H) continue;
		const int32 d = FMath::Max(FMath::Abs(dx), FMath::Abs(dy));
		uint8& v = Danger[Team][y * W + x]; v = (uint8)FMath::Min(255, v + Amount * (R + 1 - d) / (R + 1));
	}
}

// ------------------------------------------------------------------ grid analysis

bool FOPNav::GridLOS(int32 A, int32 B, float EyeH) const
{
	int32 x0 = A % W, y0 = A / W; const int32 x1 = B % W, y1 = B / W;
	const int32 dx = FMath::Abs(x1 - x0), dy = FMath::Abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
	int32 err = dx - dy; const float n = (float)FMath::Max(1, FMath::Max(dx, dy));
	const float za = Zc[A] + EyeH, zb = Zc[B] + EyeH; int32 step = 0;
	while (!(x0 == x1 && y0 == y1))
	{
		const int32 e2 = 2 * err;
		if (e2 > -dy) { err -= dy; x0 += sx; }
		if (e2 < dx) { err += dx; y0 += sy; }
		++step;
		const int32 c = y0 * W + x0;
		if (c == B) break;
		if (!(Walk[c] & 1)) return false;
		const float rz = za + (zb - za) * (step / n);
		if (Zc[c] + 50.f > rz) return false;
	}
	return true;
}

float FOPNav::Exposure(int32 C, int32 Rays, int32 MaxLen) const
{
	const float cx = C % W + 0.5f, cy = C / W + 0.5f; int32 Open = 0;
	for (int32 r = 0; r < Rays; ++r)
	{
		const float a = r * (2.f * PI / Rays), ux = FMath::Cos(a), uy = FMath::Sin(a); int32 L = 0;
		for (; L < MaxLen; ++L)
		{
			const int32 x = (int32)(cx + ux * (L + 1)), y = (int32)(cy + uy * (L + 1));
			if (x < 0 || y < 0 || x >= W || y >= H || !(Walk[y * W + x] & 1)) break;
		}
		if (L >= 10) ++Open;
	}
	return (float)Open;
}

void FOPNav::Dijkstra(const TArray<int32>& Seeds, TArray<float>& Out) const
{
	Out.Init(1e9f, N);
	TArray<FNode> Hp; Hp.Reserve(N);
	for (int32 s : Seeds) if (s >= 0) { Out[s] = 0; Hp.HeapPush({ 0.f, s }, NodeLess); }
	while (Hp.Num())
	{
		FNode C; Hp.HeapPop(C, NodeLess, EAllowShrinking::No);
		if (C.F > Out[C.I]) continue;
		const int32 cx = C.I % W, cy = C.I / W;
		for (int32 d = 0; d < 8; ++d)
		{
			if (!(Edge[C.I] & (1 << d))) continue;
			const int32 J = (cy + DY[d]) * W + cx + DX[d];
			const float NG = C.F + (d < 4 ? 1.f : Diag);
			if (NG < Out[J]) { Out[J] = NG; Hp.HeapPush({ NG, J }, NodeLess); }
		}
	}
}

void FOPNav::PickSpots(TArray<FOPSpot>& Cands, int32 Max, int32 MinSpace, TArray<FOPSpot>& Out) const
{
	Cands.Sort([](const FOPSpot& A, const FOPSpot& B) { return A.Score > B.Score; });
	for (const FOPSpot& S : Cands)
	{
		if (Out.Num() >= Max) break;
		bool bOk = true; for (const FOPSpot& O : Out) if (SpaceDist(O.Cell, S.Cell) < MinSpace) { bOk = false; break; }
		if (bOk) Out.Add(S);
	}
}

FOPRoute FOPNav::MakeRoute(const FOPPathResult& R, int32 Site) const
{
	FOPRoute Rt; Rt.Cells = R.Cells; Rt.Len = R.Len;
	int32 Ent = -1; for (int32 i = 0; i < R.Cells.Num(); ++i) if (SiteId[R.Cells[i]] == Site) { Ent = i; break; }
	if (Ent < 0) Ent = R.Cells.Num() - 1;
	Rt.Entry = R.Cells[Ent];
	int32 Best = Ent, BestDt = 255;
	for (int32 i = FMath::Max(0, Ent - 14); i <= Ent; ++i) if (Dt[R.Cells[i]] <= BestDt) { BestDt = Dt[R.Cells[i]]; Best = i; }
	Rt.Choke = R.Cells[Best];
	return Rt;
}

// The middle is found from the two spawns: the way from one to the other that keeps off the sites, and on it the
// cell both teams reach at the same time. A second lane is searched beside the first.
void FOPNav::AnalyzeMid(const AOPMap* Map)
{
	if (!AtkSpawnCells.Num() || !DefSpawnCells.Num() || !DistSite[0].Num() || !DistSite[1].Num()) return;
	auto NearSite = [&](int32 c) { return FMath::Min(DistSite[0][c], DistSite[1][c]); };
	Crowd[0].Init(0, N);
	for (int32 i = 0; i < N; ++i) if ((Walk[i] & 1) && NearSite(i) < 20.f) Crowd[0][i] = 255;
	TArray<int32> Window; // cells of the middle lanes around the crossings: what a mid holder watches
	float Shortest = 0;
	for (int32 k = 0; k < 3 && Cross.Num() < 2; ++k)
	{
		FOPPathResult R;
		if (!FindSync(CellPos(AtkSpawnCells[0]), CellPos(DefSpawnCells[0]), 0, OPPF_CostMaps, R) || R.Cells.Num() < 20) break;
		if (k == 0) Shortest = R.Len; else if (R.Len > Shortest * 1.6f) break;
		int32 Best = 0; float BestD = 1e9f;
		for (int32 i = 0; i < R.Cells.Num(); ++i) { const float d = FMath::Abs(DistAtk[R.Cells[i]] - DistDef[R.Cells[i]]); if (d < BestD) { BestD = d; Best = i; } }
		const int32 C = R.Cells[Best];
		bool bNew = NearSite(C) >= 16.f; for (int32 o : Cross) if (SpaceDist(o, C) < 8) bNew = false;
		if (bNew)
		{
			Cross.Add(C); Window.Add(C);
			for (int32 i = FMath::Max(0, Best - 9); i <= FMath::Min(R.Cells.Num() - 1, Best + 9); i += 3) Window.Add(R.Cells[i]);
		}
		for (int32 i = 8; i < R.Cells.Num() - 8; ++i)
		{
			const int32 c = R.Cells[i], cx = c % W, cy = c / W;
			for (int32 dy = -3; dy <= 3; ++dy) for (int32 dx = -3; dx <= 3; ++dx)
			{ const int32 x = cx + dx, y = cy + dy; if (x >= 0 && y >= 0 && x < W && y < H) Crowd[0][y * W + x] = 255; }
		}
	}
	Crowd[0].Init(0, N);
	if (!Cross.Num()) return;

	TArray<FOPSpot> Cand[2];
	for (int32 c = 0; c < N; ++c)
	{
		if (!(Walk[c] & 1) || NearSite(c) < 10.f) continue;
		const float da = DistAtk[c], dd = DistDef[c];
		int32 Side = -1;
		if (dd < da - 5.f && dd < 75.f) Side = 1; else if (da < dd - 3.f && da > 18.f && da < 90.f) Side = 0;
		if (Side < 0) continue;
		const FVector P = CellPos(c);
		if (Map->IsInBuyZone(EOPTeam::Attack, P) || Map->IsInBuyZone(EOPTeam::Defend, P)) continue;
		int32 Target = -1;
		for (int32 T : Window) { const int32 d = SpaceDist(c, T); if (d >= 7 && d <= 34 && GridLOS(c, T)) { Target = T; break; } }
		if (Target < 0) continue;
		// a way back: a cell close by, not further from home, where the crossing cannot see
		const TArray<float>& Home = Side ? DistDef : DistAtk;
		bool bBack = false; const int32 cx = c % W, cy = c / W;
		for (int32 dy = -4; dy <= 4 && !bBack; ++dy) for (int32 dx = -4; dx <= 4 && !bBack; ++dx)
		{
			const int32 x = cx + dx, y = cy + dy; if (x < 0 || y < 0 || x >= W || y >= H) continue;
			const int32 j = y * W + x; if ((Walk[j] & 1) && Home[j] <= Home[c] + 0.5f && !GridLOS(j, Target)) bBack = true;
		}
		if (!bBack) continue;
		FOPSpot Sp; Sp.Cell = c; Sp.Target = Target;
		Sp.Score = 3.f - Exposure(c) * 0.3f + (Dt[c] == 1 ? 1.f : 0.f) - FMath::Abs(SpaceDist(c, Target) - 16) * 0.05f;
		Cand[Side].Add(Sp);
	}
	PickSpots(Cand[1], 5, 4, MidDef);
	PickSpots(Cand[0], 5, 3, MidAtk);

	// from the middle to each site, not round through the defenders' spawn
	for (int32 s = 0; s < 2; ++s)
	{
		if (Sites[s].CenterCell < 0) continue;
		Crowd[0].Init(0, N);
		for (int32 i = 0; i < N; ++i) if ((Walk[i] & 1) && DistDef[i] < 16.f) Crowd[0][i] = 255;
		FOPPathResult R;
		if (FindSync(CellPos(Cross[0]), Sites[s].Center, 0, OPPF_CostMaps, R) && R.Cells.Num() > 12) Sites[s].MidRoute = MakeRoute(R, s);
		Crowd[0].Init(0, N);
	}
	for (int32 i = 0; i < Cross.Num(); ++i) UE_LOG(LogTemp, Display, TEXT("OPBOT mid cross %d,%d atk=%.0f def=%.0f %s"), Cross[i] % W, Cross[i] / W, DistAtk[Cross[i]], DistDef[Cross[i]], *Map->AreaName(CellPos(Cross[i])).ToString());
	for (int32 k = 0; k < 2; ++k) for (const FOPSpot& Sp : k ? MidDef : MidAtk)
		UE_LOG(LogTemp, Display, TEXT("OPBOT mid spot %s %d,%d (%s) watches %d,%d (%s) score=%.1f"), k ? TEXT("def") : TEXT("atk"), Sp.Cell % W, Sp.Cell / W, *Map->AreaName(CellPos(Sp.Cell)).ToString(), Sp.Target % W, Sp.Target / W, *Map->AreaName(CellPos(Sp.Target)).ToString(), Sp.Score);
	for (int32 s = 0; s < 2; ++s)
	{
		FString Way; FName Last;
		for (int32 c : Sites[s].MidRoute.Cells) { const FName A = Map->AreaName(CellPos(c)); if (A != Last) { Way += TEXT(" ") + A.ToString(); Last = A; } }
		UE_LOG(LogTemp, Display, TEXT("OPBOT mid route to site %d (%d cells):%s"), s, Sites[s].MidRoute.Cells.Num(), *Way);
	}
}

void FOPNav::BombSpots(int32 BombCell, int32 Site, TArray<FOPSpot>& Out) const
{
	Out.Reset();
	if (BombCell < 0 || Site < 0 || Site > 1) return;
	const FOPSiteNav& S = Sites[Site];
	TArray<FOPSpot> Cand;
	const int32 bx = BombCell % W, by = BombCell / W, R = 24;
	for (int32 y = FMath::Max(0, by - R); y <= FMath::Min(H - 1, by + R); ++y)
		for (int32 x = FMath::Max(0, bx - R); x <= FMath::Min(W - 1, bx + R); ++x)
		{
			const int32 c = y * W + x;
			if (!(Walk[c] & 1)) continue;
			const int32 d = SpaceDist(c, BombCell);
			if (d < 4 || !GridLOS(c, BombCell)) continue;
			int32 Target = -1; for (const FOPRoute& Dr : S.DefRoutes) if (SpaceDist(c, Dr.Entry) >= 4 && GridLOS(c, Dr.Entry)) { Target = Dr.Entry; break; }
			FOPSpot Sp; Sp.Cell = c; Sp.Target = Target >= 0 ? Target : BombCell;
			Sp.Score = 3.f - Exposure(c, 8, 16) * 0.3f + (Dt[c] == 1 ? 1.f : 0.f) + (Target >= 0 ? 1.2f : 0.f) - FMath::Abs(d - 12) * 0.05f;
			Cand.Add(Sp);
		}
	PickSpots(Cand, 9, 4, Out);
}

int32 FOPNav::HideCell(int32 From, int32 Threat, float MinDist) const
{
	const int32 S = Snap(From);
	if (!bValid || S < 0 || Threat < 0) return -1;
	const FVector T = CellPos(Threat);
	TArray<uint8> Seen; Seen.Init(0, N);
	TArray<int32> Open; Open.Reserve(1024); Open.Add(S); Seen[S] = 1;
	int32 Far = -1;
	for (int32 h = 0; h < Open.Num() && h < 4000; ++h)
	{
		const int32 I = Open[h];
		if (FVector::Dist2D(CellPos(I), T) >= MinDist)
		{
			if (Far < 0) Far = I;
			if (!GridLOS(I, Threat)) return I;
		}
		for (int32 d = 0; d < 8; ++d)
		{
			if (!(Edge[I] & (1 << d))) continue;
			const int32 J = I + DY[d] * W + DX[d];
			if (!Seen[J]) { Seen[J] = 1; Open.Add(J); }
		}
	}
	return Far;
}

void FOPNav::Analyze(const AOPMap* Map)
{
	const double T0 = FPlatformTime::Seconds();
	for (int32 s = 0; s < 2; ++s) { Sites[s] = FOPSiteNav(); }
	MidDef.Reset(); MidAtk.Reset(); Cross.Reset(); AtkSpawnCells.Reset(); DefSpawnCells.Reset();
	for (int32 i = 0; i < 5; ++i)
	{
		AtkSpawnCells.AddUnique(Snap(CellOf(Map->GetSpawn(EOPTeam::Attack, i).GetLocation())));
		DefSpawnCells.AddUnique(Snap(CellOf(Map->GetSpawn(EOPTeam::Defend, i).GetLocation())));
	}
	Dijkstra(AtkSpawnCells, DistAtk); Dijkstra(DefSpawnCells, DistDef);
	for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x)
		SiteId[y * W + x] = (int8)Map->GetBombsite(Map->CellCenter(x, y));
	auto InBuy = [&](int32 c) { const FVector P = CellPos(c); return Map->IsInBuyZone(EOPTeam::Attack, P) || Map->IsInBuyZone(EOPTeam::Defend, P); };

	for (int32 s = 0; s < 2; ++s)
	{
		FOPSiteNav& S = Sites[s];
		S.Center = Map->GetBombsiteCenter(s); S.CenterCell = Snap(CellOf(S.Center), 8);
		for (int32 i = 0; i < N; ++i) if (SiteId[i] == s && (Walk[i] & 1)) S.Cells.Add(i);
		if (S.CenterCell < 0) continue;
		TArray<int32> Seed; Seed.Add(S.CenterCell); Dijkstra(Seed, DistSite[s]);
		S.AtkDist = DistAtk[S.CenterCell]; S.DefDist = DistDef[S.CenterCell];

		// routes: shortest, then lanes that avoid the previous ones
		for (int32 side = 0; side < 2; ++side)
		{
			const FVector From = CellPos((side == 0 ? AtkSpawnCells : DefSpawnCells)[0]);
			TArray<FOPRoute>& Rts = side == 0 ? S.AtkRoutes : S.DefRoutes;
			Crowd[0].Init(0, N);
			float Shortest = 0;
			for (int32 k = 0; k < 3; ++k)
			{
				FOPPathResult R;
				if (!FindSync(From, S.Center, 0, OPPF_CostMaps, R) || R.Cells.Num() < 3) break;
				if (k == 0) Shortest = R.Len;
				else
				{
					if (R.Len > Shortest * 1.7f) break;
					int32 Same = 0; for (int32 c : R.Cells) if (Crowd[0][c] >= 200) ++Same;
					if (Same > R.Cells.Num() * 0.6f) break;
				}
				Rts.Add(MakeRoute(R, s));
				// block this lane for the next search (not near the ends)
				for (int32 i = 12; i < R.Cells.Num() - 10; ++i)
				{
					const int32 c = R.Cells[i], cx = c % W, cy = c / W;
					for (int32 dy = -3; dy <= 3; ++dy) for (int32 dx = -3; dx <= 3; ++dx)
					{ const int32 x = cx + dx, y = cy + dy; if (x >= 0 && y >= 0 && x < W && y < H) Crowd[0][y * W + x] = 255; }
				}
			}
			Crowd[0].Init(0, N);
		}
		if (S.AtkRoutes.Num() == 0 || S.DefRoutes.Num() == 0) continue;

		// defender angle spots: see an attacker entry, little exposure, hugging a wall
		TArray<FOPSpot> Cand;
		for (int32 c = 0; c < N; ++c)
		{
			if (!(Walk[c] & 1) || DistSite[s][c] > 24.f || InBuy(c)) continue;
			for (const FOPRoute& Ar : S.AtkRoutes)
			{
				const int32 T = Ar.Entry; const int32 d = SpaceDist(c, T);
				if (d < 5 || d > 40 || !GridLOS(c, T)) continue;
				const float Ex = Exposure(c);
				FOPSpot Sp; Sp.Cell = c; Sp.Target = T;
				Sp.Score = 3.f - Ex * 0.3f + (Dt[c] == 1 ? 1.f : 0.f) - FMath::Abs(d - 16) * 0.05f - DistDef[c] * 0.02f + (SiteId[c] == s ? 0.3f : 0.f);
				if (DistDef[T] < DistAtk[T] * 0.4f) Sp.Score -= 1.5f;   // the defenders' own gate: the attack hardly ever comes that way, so it is watched last
				Cand.Add(Sp);
			}
		}
		PickSpots(Cand, 12, 3, S.DefSpots);
		for (const FOPSpot& Sp : S.DefSpots) UE_LOG(LogTemp, Display, TEXT("OPBOT def spot %s %d,%d (%s) watches %d,%d (%s) score=%.1f"), s ? TEXT("B") : TEXT("A"), Sp.Cell % W, Sp.Cell / W, *Map->AreaName(CellPos(Sp.Cell)).ToString(), Sp.Target % W, Sp.Target / W, *Map->AreaName(CellPos(Sp.Target)).ToString(), Sp.Score);

		// plant spots: inside the site, seen by few entries
		Cand.Reset();
		for (int32 c : S.Cells)
		{
			int32 Seen = 0; for (const FOPRoute& Ar : S.AtkRoutes) if (SpaceDist(c, Ar.Entry) < 40 && GridLOS(c, Ar.Entry)) ++Seen;
			for (const FOPSpot& D : S.DefSpots) if (SpaceDist(c, D.Cell) < 40 && GridLOS(c, D.Cell)) ++Seen;
			FOPSpot Sp; Sp.Cell = c; Sp.Target = S.AtkRoutes[0].Entry;
			Sp.Score = -Seen * 0.8f + (Dt[c] >= 2 ? 0.6f : 0.f) - DistSite[s][c] * 0.08f;
			Cand.Add(Sp);
		}
		PickSpots(Cand, 3, 3, S.PlantSpots);

		// post plant: see the plant spot, watch the retake lanes
		if (S.PlantSpots.Num())
		{
			const int32 PS = S.PlantSpots[0].Cell;
			Cand.Reset();
			for (int32 c = 0; c < N; ++c)
			{
				if (!(Walk[c] & 1) || DistSite[s][c] > 22.f || InBuy(c)) continue;
				const int32 dp = SpaceDist(c, PS); if (dp > 28 || !GridLOS(c, PS)) continue;
				for (const FOPRoute& Dr : S.DefRoutes)
				{
					const int32 T = Dr.Entry, d = SpaceDist(c, T);
					if (d < 4 || d > 35 || !GridLOS(c, T)) continue;
					FOPSpot Sp; Sp.Cell = c; Sp.Target = T;
					Sp.Score = 3.f - Exposure(c) * 0.3f + (Dt[c] == 1 ? 1.f : 0.f) - DistSite[s][c] * 0.03f;
					Cand.Add(Sp);
				}
			}
			PickSpots(Cand, 8, 3, S.PostSpots);
		}

		// retake staging: along each defender lane, ~24 cells before the entry, out of sight of the site
		for (const FOPRoute& Dr : S.DefRoutes)
		{
			int32 Ei = Dr.Cells.Find(Dr.Entry); if (Ei < 0) continue;
			for (int32 i = FMath::Max(0, Ei - 24); i < Ei; ++i)
			{
				const int32 c = Dr.Cells[i];
				if (!GridLOS(c, S.CenterCell)) { FOPSpot Sp; Sp.Cell = c; Sp.Target = Dr.Entry; Sp.Score = 1.f; S.RetakeStage.Add(Sp); break; }
			}
		}

		// attackers: positions inside the site that see many defender angles (to clear them)
		Cand.Reset();
		for (int32 c : S.Cells)
		{
			int32 Seen = 0; for (const FOPSpot& D : S.DefSpots) if (SpaceDist(c, D.Cell) < 40 && GridLOS(c, D.Cell)) ++Seen;
			FOPSpot Sp; Sp.Cell = c; Sp.Target = -1; Sp.Score = (float)Seen + (Dt[c] == 1 ? 0.5f : 0.f) - DistSite[s][c] * 0.02f;
			Cand.Add(Sp);
		}
		PickSpots(Cand, 5, 3, S.SiteSweep);
		for (FOPSpot& Sw : S.SiteSweep)
		{
			float Best = -1; for (const FOPSpot& D : S.DefSpots) if (SpaceDist(Sw.Cell, D.Cell) < 40 && GridLOS(Sw.Cell, D.Cell)) { const float d = (float)SpaceDist(Sw.Cell, D.Cell); if (Best < 0 || d < Best) { Best = d; Sw.Target = D.Cell; } }
		}
	}

	AnalyzeMid(Map);
	AnalysisMs = (FPlatformTime::Seconds() - T0) * 1000.0;
	UE_LOG(LogTemp, Display, TEXT("OPBOT analysis %.1f ms: sites A cells=%d atkRoutes=%d defRoutes=%d defSpots=%d plant=%d post=%d sweep=%d | B cells=%d atkRoutes=%d defRoutes=%d defSpots=%d plant=%d post=%d sweep=%d | mid def=%d atk=%d lanes=%d"),
		AnalysisMs, Sites[0].Cells.Num(), Sites[0].AtkRoutes.Num(), Sites[0].DefRoutes.Num(), Sites[0].DefSpots.Num(), Sites[0].PlantSpots.Num(), Sites[0].PostSpots.Num(), Sites[0].SiteSweep.Num(),
		Sites[1].Cells.Num(), Sites[1].AtkRoutes.Num(), Sites[1].DefRoutes.Num(), Sites[1].DefSpots.Num(), Sites[1].PlantSpots.Num(), Sites[1].PostSpots.Num(), Sites[1].SiteSweep.Num(), MidDef.Num(), MidAtk.Num(), Cross.Num());
}

// ------------------------------------------------------------------ benchmark

static void RunBench(FOPNav& Nav, const TCHAR* Label)
{
	FRandomStream R(7);
	TArray<int32> Free; for (int32 i = 0; i < Nav.N; ++i) if (Nav.Walk[i] & 1) Free.Add(i);
	if (Free.Num() < 10) return;
	Nav.bKeepTimes = true; Nav.SearchTimesMs.Reset(); Nav.MaxSearchMs = 0; Nav.SumSearchMs = 0; Nav.SearchCount = 0;
	int32 Fail = 0;
	for (int32 k = 0; k < 400; ++k)
	{
		FOPPathResult Out;
		if (!Nav.FindSync(Nav.CellPos(Free[R.RandRange(0, Free.Num() - 1)]), Nav.CellPos(Free[R.RandRange(0, Free.Num() - 1)]), 1, k & 1 ? OPPF_CostMaps : 0, Out)) ++Fail;
	}
	TArray<double> T = Nav.SearchTimesMs; T.Sort();
	const double Med = T.Num() ? T[T.Num() / 2] : 0, P95 = T.Num() ? T[T.Num() * 95 / 100] : 0, Mx = T.Num() ? T.Last() : 0;
	UE_LOG(LogTemp, Display, TEXT("OPBOT pathbench %s: grid %dx%d, 400 full searches (incl. string pulling): median %.3f ms, p95 %.3f ms, worst %.3f ms, unreachable %d"), Label, Nav.W, Nav.H, Med, P95, Mx, Fail);
	Nav.bKeepTimes = false;
	// 10 bots repath every 1.5 s at 60 fps, 0.2 ms budget per frame
	TArray<double> Frame; int32 Pending = 0, Delivered = 0; int64 LatSum = 0; double WorstLat = 0;
	TArray<double> Sub; TArray<uint32> Tk; Tk.Init(0, 10); Sub.Init(0, 10);
	double WorstFrame = 0, SumFrame = 0; const int32 Frames = 60 * 20;
	for (int32 f = 0; f < Frames; ++f)
	{
		const double Tsim = f / 60.0;
		for (int32 b = 0; b < 10; ++b)
		{
			if (Tk[b] == 0 && FMath::Fmod(Tsim + b * 0.13, 1.5) < 1.f / 60.f)
			{ Tk[b] = Nav.Submit(Nav.CellPos(Free[R.RandRange(0, Free.Num() - 1)]), Nav.CellPos(Free[R.RandRange(0, Free.Num() - 1)]), 1 + (b & 1), OPPF_CostMaps); Sub[b] = Tsim; ++Pending; }
		}
		const double T0 = FPlatformTime::Seconds();
		Nav.Pump(0.0002);
		const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0; WorstFrame = FMath::Max(WorstFrame, Ms); SumFrame += Ms;
		for (int32 b = 0; b < 10; ++b) { FOPPathResult Res; if (Tk[b] && Nav.Poll(Tk[b], Res)) { Tk[b] = 0; ++Delivered; WorstLat = FMath::Max(WorstLat, Tsim - Sub[b]); LatSum += (int64)((Tsim - Sub[b]) * 1000); } }
	}
	UE_LOG(LogTemp, Display, TEXT("OPBOT pathbench %s: 10 bots repathing every 1.5 s, budget 0.2 ms/frame: requests %d delivered %d, frame cost avg %.4f ms worst %.4f ms, answer latency avg %.0f ms worst %.0f ms"),
		Label, Pending, Delivered, SumFrame / Frames, WorstFrame, Delivered ? (double)LatSum / Delivered : 0.0, WorstLat * 1000.0);
}

void OPPathBench(const AOPMap* Map)
{
	FOPNav& Nav = FOPNav::Get();
	if (Map && Nav.EnsureCurrent(Map)) { RunBench(Nav, TEXT("real map")); Nav.BenchRebuild(Map); }
	// synthetic grid last: it replaces the snapshot, so use a private copy of the singleton state
	static FOPNav* Synth = new FOPNav();
	Synth->BuildSynthetic(112, 100, 3);
	RunBench(*Synth, TEXT("synthetic"));
}
