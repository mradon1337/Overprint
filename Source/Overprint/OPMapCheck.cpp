// Map validator. Runs in development builds shortly after the map exists (server / standalone), and with -OPMapCheck it exits afterwards.
// Everything is logged as "OPCHECK ..." lines; a line containing MISS or FAIL is a target that is not met.
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPTypes.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "EngineUtils.h"
#include "OPCharacter.h"
#include "OPBotController.h"
#include "OPGameState.h"
#include "OPGameMode.h"
#include "OPBomb.h"
#include "GameFramework/Pawn.h"

namespace
{
	struct FTimeRow { const TCHAR* Name; float Lo, Hi; };
}

void AOPMap::RunMapCheck(bool bQuitAfter)
{
#if !UE_BUILD_SHIPPING
	UWorld* World = GetWorld();
	if (!World) return;
	const double T0 = FPlatformTime::Seconds();
	int32 Fails = 0;
	auto Say = [](const FString& S) { UE_LOG(LogTemp, Display, TEXT("OPCHECK %s"), *S); };
	const float Speed = OPWeapon(EOPWeaponId::HeavyRifle).RunSpeed; // cm/s, rifle
	Say(FString::Printf(TEXT("map %d x %d cells of %.0f cm = %.0f x %.0f m, run speed %.0f cm/s, %d breakables"), GW, GH, Cell, GW * Cell / 100.f, GH * Cell / 100.f, Speed, Breakables.Num()));

	auto P = [this](const TCHAR* N) { FVector V = FVector::ZeroVector; GetPoint(N, V); return V; };
	auto CellOf = [this](const FVector& V, int32& X, int32& Y) { ToCell(V, X, Y); };

	// ---- Dijkstra on the same step rules the bots use; blocked zones are optional (never blocks site cells)
	auto Dist = [this](const FVector& From, uint32 BlockMask, TArray<float>& D)
	{
		D.Init(FLT_MAX, GW * GH);
		int32 SX, SY; ToCell(From, SX, SY);
		TArray<TPair<float, int32>> Heap;
		auto Pr = [](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; };
		D[SY * GW + SX] = 0.f; Heap.HeapPush(TPair<float, int32>(0.f, SY * GW + SX), Pr);
		while (Heap.Num())
		{
			TPair<float, int32> Cur; Heap.HeapPop(Cur, Pr);
			if (Cur.Key > D[Cur.Value]) continue;
			const int32 CX = Cur.Value % GW, CY = Cur.Value / GW;
			for (int32 dy = -1; dy <= 1; ++dy)
				for (int32 dx = -1; dx <= 1; ++dx)
				{
					if (!dx && !dy) continue;
					const int32 NX = CX + dx, NY = CY + dy;
					if (!CanStep(CX, CY, NX, NY)) continue;
					const int32 NI = NY * GW + NX;
					const char Ch = (char)Grid[NI];
					if ((BlockMask >> Zone[NI]) & 1u) { if (Ch != 'A' && Ch != 'B') continue; }
					const float Drop = FloorZ(CX, CY) - FloorZ(NX, NY) > StepUpCm ? 4.f : 0.f;
					const float C = Cur.Key + ((dx && dy) ? 1.41421356f : 1.f) + Drop;
					if (C < D[NI]) { D[NI] = C; Heap.HeapPush(TPair<float, int32>(C, NI), Pr); }
				}
		}
	};
	auto At = [this](const TArray<float>& D, const FVector& V) { int32 X, Y; ToCell(V, X, Y); return D[Y * GW + X]; };
	auto Secs = [Speed](float Cells) { return Cells * Cell / Speed; };

	// ---- 1. reachability (every breakable intact)
	int32 Walk = 0, Unreach = 0; TArray<FIntPoint> UnreachCells;
	for (int32 y = 0; y < GH; ++y) for (int32 x = 0; x < GW; ++x)
		if (CellWalkable(x, y)) { ++Walk; if (!Reach[y * GW + x]) { ++Unreach; if (UnreachCells.Num() < 5) UnreachCells.Add(FIntPoint(x, y)); } }
	Say(FString::Printf(TEXT("walkable cells %d, not connected to the spawn %d (closed rooms behind breakables are expected) first %s"), Walk, Unreach, UnreachCells.Num() ? *UnreachCells[0].ToString() : TEXT("-")));

	// ---- 2. times
	TArray<float> DT, DD, DD2, DA, DM;
	Dist(P(TEXT("T")), 0u, DT); Dist(P(TEXT("D")), 0u, DD); Dist(P(TEXT("D2")), 0u, DD2);
	auto Row = [&](const FString& Name, float Lo, float Hi, float Cells, const FVector* From, const TCHAR* To)
	{
		const float T = Cells >= FLT_MAX ? -1.f : Secs(Cells);
		float PathT = -1.f;
		if (From)
		{
			TArray<FVector> Pts; const double Q0 = FPlatformTime::Seconds();
			if (FindPath(*From, P(To), Pts))
			{
				float L = 0.f; FVector Prev = *From; for (const FVector& V : Pts) { L += FVector::Dist2D(Prev, V); Prev = V; }
				PathT = L / Speed;
			}
			(void)Q0;
		}
		const bool bOk = T >= 0.f && T >= Lo - 0.01f && T <= Hi + 0.01f;
		if (!bOk) ++Fails;
		Say(FString::Printf(TEXT("%-30s target %4.1f-%4.1f s  grid %5.1f s  A*smoothed %5.1f s  %s"), *Name, Lo, Hi, T, PathT, bOk ? TEXT("ok") : TEXT("MISS")));
	};
	const FVector PT = P(TEXT("T")), PD = P(TEXT("D")), PD2 = P(TEXT("D2"));
	Row(TEXT("attack -> gate A"), 11, 14, At(DT, P(TEXT("gateA"))), &PT, TEXT("gateA"));
	Row(TEXT("attack -> gate mid"), 11, 14, At(DT, P(TEXT("gateM"))), &PT, TEXT("gateM"));
	Row(TEXT("attack -> gate B"), 11, 14, At(DT, P(TEXT("gateB"))), &PT, TEXT("gateB"));
	const TCHAR* Ent[] = { TEXT("A_main"), TEXT("A_garden"), TEXT("A_short"), TEXT("B_main"), TEXT("B_garden"), TEXT("B_short") };
	for (const TCHAR* E : Ent) Row(FString::Printf(TEXT("attack -> entrance %s"), E), 17, FString(E).EndsWith(TEXT("garden")) ? 21 : 20, At(DT, P(E)), &PT, E);
	Row(TEXT("defence(north) -> site A"), 6, 9, At(DD, P(TEXT("PlantA"))), &PD, TEXT("PlantA"));
	Row(TEXT("defence(south) -> site B"), 6, 9, At(DD2, P(TEXT("PlantB"))), &PD2, TEXT("PlantB"));
	// rotations: through the defence side (mid + short ramps blocked) and through mid (defence side blocked)
	const uint32 MidMask = (1u << 8) | (1u << 12), DefMask = (1u << 9) | (1u << 1);
	Dist(P(TEXT("PlantA")), MidMask, DA); Dist(P(TEXT("PlantA")), DefMask, DM);
	Row(TEXT("rotation A<->B via defence"), 16, 20, At(DA, P(TEXT("PlantB"))), nullptr, nullptr);
	Row(TEXT("rotation A<->B via mid"), 14, 17, At(DM, P(TEXT("PlantB"))), nullptr, nullptr);

	// defence spawn slots to both sites: near site 6-9 s, far site 6-10 s (north row = world Y < 0)
	{
		TArray<float> DPA, DPB; Dist(P(TEXT("PlantA")), 0u, DPA); Dist(P(TEXT("PlantB")), 0u, DPB);
		float Mn[4] = { FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX }, Mx[4] = { 0, 0, 0, 0 };
		for (const FTransform& S : SpawnSlots[1])
		{
			const bool bNorth = S.GetLocation().Y < 0.f;
			const float TA = At(DPA, S.GetLocation()), TB = At(DPB, S.GetLocation());
			const float V[4] = { bNorth ? TA : TB, bNorth ? TB : TA, 0, 0 };   // near, far of this slot
			const int32 K = bNorth ? 0 : 2;
			for (int32 i = 0; i < 2; ++i) { const float T = Secs(V[i]); Mn[K + i] = FMath::Min(Mn[K + i], T); Mx[K + i] = FMath::Max(Mx[K + i], T); }
		}
		static const TCHAR* Nm[4] = { TEXT("north row -> A (near)"), TEXT("north row -> B (far)"), TEXT("south row -> B (near)"), TEXT("south row -> A (far)") };
		static const float Hi[4] = { 9.f, 10.f, 9.f, 10.f };
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bOk = Mn[i] >= 6.f - 0.01f && Mx[i] <= Hi[i] + 0.01f; if (!bOk) ++Fails;
			Say(FString::Printf(TEXT("defence spawn slots %-22s target 6.0-%.1f s  measured %.1f..%.1f s  %s"), Nm[i], Hi[i], Mn[i], Mx[i], bOk ? TEXT("ok") : TEXT("MISS")));
		}
	}

	// ---- 3. choke widths
	for (const FOPMapChoke& C : Chokes)
	{
		int32 Wd = 0;
		for (int32 y = C.Y0; y <= C.Y1; ++y) for (int32 x = C.X0; x <= C.X1; ++x) if (CellWalkable(x, y)) ++Wd;
		const bool bOk = Wd >= 3 && Wd <= 4; if (!bOk) ++Fails;
		Say(FString::Printf(TEXT("choke %-10s width %d m (target 3-4) %s"), *C.Name.ToString(), Wd, bOk ? TEXT("ok") : TEXT("MISS")));
	}

	// ---- 4. sight lines (grid, 24 directions from every 3rd cell)
	struct FLine { float R; int32 X, Y; float A; };
	TArray<FLine> Best;
	for (int32 y = 1; y < GH; y += 3) for (int32 x = 1; x < GW; x += 3)
	{
		if (!CellWalkable(x, y)) continue;
		for (int32 k = 0; k < 24; ++k)
		{
			const float A = 2.f * PI * k / 24.f, dx = FMath::Cos(A), dy = FMath::Sin(A);
			float R = 0.f;
			for (; R < 90.f; R += 0.5f)
			{
				const int32 cx = FMath::FloorToInt(x + 0.5f + dx * (R + 0.5f)), cy = FMath::FloorToInt(y + 0.5f + dy * (R + 0.5f));
				const char Ch = GetCell(cx, cy);
				if (Ch == '#' || Ch == 'C' || Ch == 'w' || Ch == 'k') break;
			}
			Best.Add({ R, x, y, FMath::RadiansToDegrees(A) });
		}
	}
	Best.Sort([](const FLine& A, const FLine& B) { return A.R > B.R; });
	TArray<FLine> Places;
	for (const FLine& L : Best)
	{
		bool bNear = false;
		for (const FLine& Q : Places) if (FMath::Abs(Q.X - L.X) < 14 && FMath::Abs(Q.Y - L.Y) < 14) { bNear = true; break; }
		if (!bNear) Places.Add(L);
		if (Places.Num() >= 8) break;
	}
	int32 Over = 0, Misplaced = 0;
	static const TCHAR* LongOk[] = { TEXT("rynek"), TEXT("plac"), TEXT("zjazd"), TEXT("a_long"), TEXT("targ"), TEXT("dziedziniec") };  // mid market lane and A long
	for (const FLine& L : Places)
	{
		const float Rad = FMath::DegreesToRadians(L.A);
		const int32 EX = FMath::Clamp(FMath::FloorToInt(L.X + 0.5f + FMath::Cos(Rad) * L.R), 0, GW - 1), EY = FMath::Clamp(FMath::FloorToInt(L.Y + 0.5f + FMath::Sin(Rad) * L.R), 0, GH - 1);
		const FName KS = AreaKeyById(AreaId(L.X, L.Y)), KE = AreaKeyById(AreaId(EX, EY));
		bool bOkArea = false; for (const TCHAR* K : LongOk) if (KS == FName(K) || KE == FName(K)) bOkArea = true;
		const bool bLong = L.R > 45.5f;
		if (L.R > 51.5f) ++Over;
		if (bLong && !bOkArea) ++Misplaced;
		Say(FString::Printf(TEXT("sight line %.0f m from cell (%d,%d) heading %.0f deg, %s -> %s%s"), L.R, L.X, L.Y, L.A, *KS.ToString(), *KE.ToString(), (bLong && !bOkArea) ? TEXT("  <<< long line outside mid / A long") : TEXT("")));
	}
	if (Over > 0) { Fails += Over; Say(FString::Printf(TEXT("FAIL %d places with a sight line above 51 m"), Over)); }
	if (Misplaced > 0) { Fails += Misplaced; Say(FString::Printf(TEXT("FAIL %d long lines (> 45 m) outside mid and A long"), Misplaced)); }

	// ---- 5. spawn exposure: no line from a spawn room to any choke or gate, none from spawn to spawn
	int32 Expo = 0;
	{
		TArray<FIntPoint> TC, DC;
		for (int32 y = 0; y < GH; ++y) for (int32 x = 0; x < GW; ++x) { if (((x + y) & 1) == 0) { if (GetCell(x, y) == 'T') TC.Add(FIntPoint(x, y)); else if (GetCell(x, y) == 'D') DC.Add(FIntPoint(x, y)); } }
		TArray<FIntPoint> Targets;
		for (const FOPMapChoke& C : Chokes) for (int32 y = C.Y0; y <= C.Y1; ++y) for (int32 x = C.X0; x <= C.X1; ++x) Targets.Add(FIntPoint(x, y));
		for (const TCHAR* E : Ent) { int32 X, Y; CellOf(P(E), X, Y); Targets.Add(FIntPoint(X, Y)); }
		TArray<FIntPoint> Gates; for (const TCHAR* G : { TEXT("gateA"), TEXT("gateM"), TEXT("gateB") }) { int32 X, Y; CellOf(P(G), X, Y); Gates.Add(FIntPoint(X, Y)); }
		for (const FIntPoint& C : TC) for (const FIntPoint& Tg : Targets) if (GridLOS(C.X, C.Y, Tg.X, Tg.Y)) ++Expo;
		for (const FIntPoint& C : TC) for (const FIntPoint& Tg : Gates) if (GridLOS(C.X, C.Y, Tg.X, Tg.Y)) ++Expo;
		for (const FIntPoint& C : DC) for (const FIntPoint& Tg : Targets) if (GridLOS(C.X, C.Y, Tg.X, Tg.Y)) ++Expo;
		int32 S2S = 0;
		for (int32 i = 0; i < TC.Num(); i += 2) for (int32 j = 0; j < DC.Num(); j += 2) if (GridLOS(TC[i].X, TC[i].Y, DC[j].X, DC[j].Y)) ++S2S;
		// real traces at eye height, spawn slots to spawn slots and to the choke cells
		int32 TraceHits = 0, Traces = 0;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(OPMapCheck), true);
		auto Clear = [&](const FVector& A, const FVector& B) { FHitResult H; ++Traces; return !World->LineTraceSingleByChannel(H, A, B, ECC_Visibility, Q); };
		for (const FTransform& A : SpawnSlots[0])
		{
			const FVector EA = A.GetLocation() + FVector(0, 0, 170.f);
			for (const FTransform& B : SpawnSlots[1]) if (Clear(EA, B.GetLocation() + FVector(0, 0, 170.f))) ++TraceHits;
			for (const FIntPoint& Tg : Targets) if (Clear(EA, CellCenter(Tg.X, Tg.Y) + FVector(0, 0, 170.f))) ++TraceHits;
		}
		for (const FTransform& B : SpawnSlots[1])
			for (const FIntPoint& Tg : Targets) if (Clear(B.GetLocation() + FVector(0, 0, 170.f), CellCenter(Tg.X, Tg.Y) + FVector(0, 0, 170.f))) ++TraceHits;
		Expo += S2S + TraceHits;
		Say(FString::Printf(TEXT("spawn exposure: grid spawn<->spawn pairs %d, trace hits %d of %d traces (spawn slot -> other spawn / any choke cell) %s"), S2S, TraceHits, Traces, Expo == 0 ? TEXT("ok") : TEXT("FAIL")));
		if (Expo) ++Fails;
	}

	// ---- 5b. symmetry of the B half against the mirrored A half (cells open in either half; open/height/cover must be equal) and spawn view
	{
		int32 EqAll = 0, TotAll = 0, EqOpen = 0, TotOpen = 0;
		auto Sig = [this](int32 X, int32 Y) { const char Ch = GetCell(X, Y); const bool bOpen = Ch != '#'; const bool bCov = Ch == 'c' || Ch == 'C' || Ch == 'F' || Ch == 'w' || Ch == 'k'; return (int64)(bOpen ? 1 : 0) | ((int64)(bCov ? 1 : 0) << 1) | ((int64)(bOpen ? FMath::RoundToInt(FloorZ(X, Y)) : 0) << 2); };
		for (int32 y = GH / 2; y < GH; ++y) for (int32 x = 0; x < GW; ++x)
		{
			const int64 A = Sig(x, GH - 1 - y), B = Sig(x, y);
			++TotAll; if (A == B) ++EqAll;
			if ((A & 1) || (B & 1)) { ++TotOpen; if (A == B) ++EqOpen; }
		}
		const float Strict = 100.f * EqOpen / FMath::Max(1, TotOpen);
		const bool bOk = Strict < 60.f; if (!bOk) ++Fails;
		Say(FString::Printf(TEXT("symmetry: B half equals mirrored A half in %.1f %% of all cells, %.1f %% of cells open in either half (target < 60 %%) %s"), 100.f * EqAll / FMath::Max(1, TotAll), Strict, bOk ? TEXT("ok") : TEXT("MISS")));

		int32 ViewBad = 0; float MinFree = FLT_MAX;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(OPMapView), true);
		for (int32 T = 0; T < 2; ++T) for (const FTransform& S : SpawnSlots[T])
		{
			const FVector Eye = S.GetLocation() + FVector(0, 0, 170.f), Dir = S.GetRotation().GetForwardVector();
			FHitResult H; const bool bHit = World->LineTraceSingleByChannel(H, Eye, Eye + Dir * 1500.f, ECC_Visibility, Q);
			const float Free = bHit ? H.Distance : 1500.f; MinFree = FMath::Min(MinFree, Free);
			if (Free < 700.f) { if (ViewBad < 4) Say(FString::Printf(TEXT("spawn view detail team %d slot at %s yaw %.0f hit %s at %.1f m"), T, *S.GetLocation().ToString(), S.GetRotation().Rotator().Yaw, *GetNameSafe(H.GetComponent()), Free / 100.f)); ++ViewBad; }
		}
		if (ViewBad) ++Fails;
		Say(FString::Printf(TEXT("spawn view: %d slots look into a wall closer than 7 m, shortest free view %.1f m %s"), ViewBad, MinFree / 100.f, ViewBad ? TEXT("MISS") : TEXT("ok")));

		TArray<int32> Cnt; Cnt.Init(0, AreaCount() + 1);
		for (int32 i = 0; i < GW * GH; ++i) Cnt[AreaGrid[i]]++;
		int32 Named = 0; for (int32 i = 1; i < AreaCount(); ++i) if (Cnt[i] >= 4) ++Named;
		const bool bAreas = Named >= 14; if (!bAreas) ++Fails;
		Say(FString::Printf(TEXT("callouts: %d areas with cells (target >= 14); plant A = %s, plant B = %s, defence spawn = %s, mid = %s %s"), Named, *AreaName(P(TEXT("PlantA"))).ToString(), *AreaName(P(TEXT("PlantB"))).ToString(), *AreaName(P(TEXT("D"))).ToString(), *AreaName(P(TEXT("gateM"))).ToString(), bAreas ? TEXT("ok") : TEXT("MISS")));
		Say(FString::Printf(TEXT("dressing slots: %d"), GetSlots().Num()));
	}

	// ---- 6. capsule sweeps: every cell A* may stand on and every step it may take
	{
		const FCollisionShape Cap = FCollisionShape::MakeCapsule(32.f, 90.f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(OPMapCheckSweep), false);
		for (TActorIterator<APawn> It(World); It; ++It) Q.AddIgnoredActor(*It); // players standing in the way are not geometry
		int32 CellFail = 0, StepFail = 0, Steps = 0; FIntPoint FirstC(-1, -1), FirstS(-1, -1);
		for (int32 y = 0; y < GH; ++y) for (int32 x = 0; x < GW; ++x)
		{
			if (!CellWalkable(x, y)) continue;
			const FVector C = CellCenter(x, y);
			const bool bBlocked = World->OverlapBlockingTestByChannel(C + FVector(0, 0, 90.f + 4.f), FQuat::Identity, ECC_Pawn, Cap, Q);
			FHitResult H;
			const bool bFloor = World->LineTraceSingleByChannel(H, C + FVector(0, 0, 60.f), C - FVector(0, 0, 40.f), ECC_Pawn, Q) && FMath::Abs(H.ImpactPoint.Z - C.Z) < 3.f;
			if (bBlocked || !bFloor)
			{
				if (CellFail < 3) Say(FString::Printf(TEXT("capsule detail cell (%d,%d) char %c floor %.0f blocked %d floor-ok %d hit %s z %.1f"), x, y, GetCell(x, y), C.Z, bBlocked ? 1 : 0, bFloor ? 1 : 0, *GetNameSafe(H.GetComponent()), H.ImpactPoint.Z));
				if (!CellFail) FirstC = FIntPoint(x, y); ++CellFail;
			}
			static const int32 DX[4] = { 1, 0, 1, -1 }, DY[4] = { 0, 1, 1, 1 };
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = x + DX[d], NY = y + DY[d];
				if (!CanStep(x, y, NX, NY) && !CanStep(NX, NY, x, y)) continue;
				++Steps;
				const FVector A = C, B = CellCenter(NX, NY);
				const float Z = FMath::Max(A.Z, B.Z) + StepUpCm + 1.f + 90.f; // capsule bottom just above the highest step it may climb
				FHitResult SH;
				if (World->SweepSingleByChannel(SH, FVector(A.X, A.Y, Z), FVector(B.X, B.Y, Z), FQuat::Identity, ECC_Pawn, Cap, Q)) { if (StepFail < 4) Say(FString::Printf(TEXT("capsule detail step (%d,%d)->(%d,%d) hit %s at %s"), x, y, NX, NY, *GetNameSafe(SH.GetComponent()), *SH.ImpactPoint.ToString())); if (!StepFail) FirstS = FIntPoint(x, y); ++StepFail; }
			}
		}
		const bool bOk = CellFail == 0 && StepFail == 0; if (!bOk) ++Fails;
		Say(FString::Printf(TEXT("capsule: %d walkable cells blocked or without floor %s, %d of %d steps blocked %s -> %s"), CellFail, CellFail ? *FirstC.ToString() : TEXT("-"), StepFail, Steps, StepFail ? *FirstS.ToString() : TEXT("-"), bOk ? TEXT("ok") : TEXT("FAIL")));
	}

	Say(FString::Printf(TEXT("RESULT %s (%d misses) in %.0f ms"), Fails == 0 ? TEXT("PASS") : TEXT("FAIL"), Fails, (FPlatformTime::Seconds() - T0) * 1000.0));
	if (bQuitAfter) FPlatformMisc::RequestExit(false);
#endif
}

void AOPMap::MonitorTick()
{
#if !UE_BUILD_SHIPPING
	UWorld* World = GetWorld();
	AOPGameState* GS = World ? World->GetGameState<AOPGameState>() : nullptr;
	if (!GS) return;
	struct FBotMon { FVector Ref = FVector::ZeroVector; double Since = 0; bool bLogged = false; };
	static TMap<TWeakObjectPtr<AOPCharacter>, FBotMon> Mon;
	static EOPRoundPhase LastPhase = EOPRoundPhase::Warmup; static int32 LastRound = -1;
	static double LiveStart = 0; static bool bPlantLogged = false; static int32 MaxInSite[2] = { 0, 0 };
	static int32 SuspectStuck = 0, OpenStill = 0, AliveNow[3] = { 0, 0, 0 };   // attack bots, attack humans, defence
	const double Now = World->GetTimeSeconds();
	const bool bLive = GS->Phase == EOPRoundPhase::Live || GS->Phase == EOPRoundPhase::Planted;
	if (GS->Phase != LastPhase || GS->Round != LastRound)
	{
		if (LastPhase == EOPRoundPhase::Live || LastPhase == EOPRoundPhase::Planted)
			if (GS->Phase == EOPRoundPhase::RoundEnd || GS->Phase == EOPRoundPhase::MatchEnd || GS->Round != LastRound)
				UE_LOG(LogTemp, Display, TEXT("OPMATCH round %d ended after %.1f s of play, winner %d, bomb planted %d, max attackers on site A/B %d/%d, score %d:%d, alive at the end: attack bots %d humans %d, defence %d"), LastRound, Now - LiveStart, (int32)GS->LastWinner, bPlantLogged ? 1 : 0, MaxInSite[0], MaxInSite[1], GS->ScoreAttack, GS->ScoreDefend, AliveNow[0], AliveNow[1], AliveNow[2]);
		if (GS->Phase == EOPRoundPhase::Live) { LiveStart = Now; bPlantLogged = false; MaxInSite[0] = MaxInSite[1] = 0; Mon.Reset(); }
		UE_LOG(LogTemp, Display, TEXT("OPMATCH phase %d round %d score %d:%d at %.1f"), (int32)GS->Phase, GS->Round, GS->ScoreAttack, GS->ScoreDefend, Now);
		LastPhase = GS->Phase; LastRound = GS->Round;
	}
	if (!bLive) return;
	if (AOPGameMode* GM = World->GetAuthGameMode<AOPGameMode>())
		if (AOPBomb* B = GM->GetBomb()) if (B->bPlanted && !bPlantLogged) { bPlantLogged = true; UE_LOG(LogTemp, Display, TEXT("OPMATCH bomb planted on site %c after %.1f s of play"), B->Site == 0 ? 'A' : 'B', Now - LiveStart); }
	int32 InSite[2] = { 0, 0 };
	AliveNow[0] = AliveNow[1] = AliveNow[2] = 0;
	for (TActorIterator<AOPCharacter> It(World); It; ++It)
	{
		AOPCharacter* C = *It;
		if (!C || !C->IsAlive()) continue;
		int32 X, Y; ToCell(C->GetActorLocation(), X, Y);
		++AliveNow[C->GetTeam() != EOPTeam::Attack ? 2 : (Cast<AOPBotController>(C->GetController()) ? 0 : 1)];
		if (C->GetTeam() == EOPTeam::Attack) { const char Ch = GetCell(X, Y); if (Ch == 'A') ++InSite[0]; else if (Ch == 'B') ++InSite[1]; }
		if (!Cast<AOPBotController>(C->GetController())) continue;
		FBotMon& M = Mon.FindOrAdd(C);
		const FVector L = C->GetActorLocation();
		if (M.Since == 0 || FVector::Dist2D(L, M.Ref) > 40.f)
		{
			if (M.bLogged) UE_LOG(LogTemp, Display, TEXT("OPSTUCK end %s moved on after %.1f s"), *C->GetName(), Now - M.Since);
			M.Ref = L; M.Since = Now; M.bLogged = false; continue;
		}
		if (!M.bLogged && Now - M.Since >= 3.0)
		{
			M.bLogged = true;
			bool bObstacle = false; FString What;
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				const char Ch = GetCell(X + dx, Y + dy);
				if (Ch == 'w' || Ch == 'k') { if (CellBreakable(X + dx, Y + dy)) What += FString::Printf(TEXT(" breakable(%d,%d)"), X + dx, Y + dy); bObstacle = true; }
				else if (Ch == '#' && (dx == 0 || dy == 0)) bObstacle = true;
			}
			if (bObstacle) ++SuspectStuck; else ++OpenStill;
			UE_LOG(LogTemp, Display, TEXT("OPSTUCK %s team %d cell (%d,%d) char %c zone %d still >= 3 s at %.1f s of play; %s%s (suspects %d, open-still %d)"), *C->GetName(), (int32)C->GetTeam(), X, Y, GetCell(X, Y), GetZone(X, Y), Now - LiveStart, bObstacle ? TEXT("next to a wall, ") : TEXT("in the open, "), *(FString(OPStandName(Cast<AOPBotController>(C->GetController())->StandReason(C))) + What), SuspectStuck, OpenStill);
		}
	}
	for (int32 i = 0; i < 2; ++i) MaxInSite[i] = FMath::Max(MaxInSite[i], InSite[i]);
#endif
}
