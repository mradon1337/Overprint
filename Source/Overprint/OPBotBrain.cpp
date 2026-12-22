#include "OPBotBrain.h"
#include "OPBotController.h"
#include "OPPath.h"
#include "OPMap.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "OPBomb.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/CapsuleComponent.h"

const FOPLevel& OPLevel(int32 L)
{
	static const FOPLevel T[3] = {
		//  react          turn  ease  base  /dist   /spd   decay min  comp  head  burst pre  call  hear util  perc  strafe slop
		{ 0.55f, 0.90f, 220.f, 12.f, 4.5f, 0.0014f, 0.006f, 0.6f, 1.2f, 0.20f, 0.08f, 1.4f, 0.15f, 1.6f, 0.50f, 0.35f, 0.20f, 0.15f, 2.5f },
		{ 0.25f, 0.45f, 420.f, 22.f, 3.0f, 0.0009f, 0.004f, 1.1f, 0.6f, 0.55f, 0.20f, 1.0f, 0.50f, 1.0f, 0.75f, 0.70f, 0.13f, 0.35f, 1.f },
		{ 0.16f, 0.30f, 720.f, 40.f, 1.8f, 0.0005f, 0.0025f, 1.8f, 0.3f, 0.85f, 0.35f, 0.85f, 0.85f, 0.6f, 0.95f, 0.95f, 0.10f, 0.50f, 1.f },
	};
	return T[FMath::Clamp(L, 0, 2)];
}

FOPTeamBrain& FOPTeamBrain::Get(EOPTeam T)
{
	static FOPTeamBrain B[3];
	FOPTeamBrain& R = B[FMath::Clamp((int32)T, 0, 2)];
	R.Team = T;
	return R;
}

void FOPTeamBrain::ResetAll()
{
	// a new match restarts world time at zero: nothing may survive
	for (int32 i = 0; i < 3; ++i) { FOPTeamBrain& B = Get((EOPTeam)i); B = FOPTeamBrain(); B.Team = (EOPTeam)i; B.Rnd.GenerateNewSeed(); }
}

static int32 SiteOfCell(const FOPNav& Nav, int32 C, float MaxCells = 34.f)
{
	if (C < 0 || Nav.DistSite[0].Num() == 0) return -1;
	const float a = Nav.DistSite[0][C], b = Nav.DistSite[1][C];
	if (FMath::Min(a, b) > MaxCells) return -1;
	return a <= b ? 0 : 1;
}

void FOPTeamBrain::AddIntel(const FVector& Pos, double Now, double Delay, bool bSound, int32 Who, bool bCarrier)
{
	FOPNav& Nav = FOPNav::Get();
	for (FIntel& I : Intel)
		if (I.Who == Who && Now - I.Seen < 2.5 && FVector::DistSquared2D(I.Pos, Pos) < 900.f * 900.f)
		{ I.Pos = Pos; I.Seen = Now; I.Site = SiteOfCell(Nav, Nav.CellOf(Pos)); if (!bSound) I.bSound = false; I.bCarrier |= bCarrier; return; }
	FIntel I; I.Pos = Pos; I.Seen = Now; I.Avail = Now + Delay; I.bSound = bSound; I.Who = Who; I.bCarrier = bCarrier;
	I.Site = SiteOfCell(Nav, Nav.CellOf(Pos));
	Intel.Add(I);
	if (Intel.Num() > 24) Intel.RemoveAt(0);
	// this team learns where danger is
	if (!bSound) Nav.AddDanger((int32)Team, Nav.CellOf(Pos), 4, 140);
}

bool FOPTeamBrain::ContactNear(const FVector& Pos, double Now, float Radius, double MaxAge) const
{
	for (const FIntel& I : Intel)
		if (I.Avail <= Now && Now - I.Seen <= MaxAge && FVector::DistSquared2D(I.Pos, Pos) < Radius * Radius) return true;
	return false;
}

// ---------------------------------------------------------------- planning

void FOPTeamBrain::PlanBuy(UWorld* W, AOPGameState* GS)
{
	int32 Sum = 0, N = 0;
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get())
			if (AOPPlayerState* P = B->GetPlayerState<AOPPlayerState>()) { Sum += P->Money; ++N; }
	const int32 Avg = N ? Sum / N : 800;
	if (Avg <= 1000) BuyType = EOPBuy::Pistol;
	else if (Avg >= 3300) BuyType = EOPBuy::Full;
	else if (Avg >= 2100) BuyType = EOPBuy::Half;
	else BuyType = EOPBuy::Eco;
	SniperTaken = SmokesBought = ChargesBought = 0;
	if (FOPBotStats::bOn) FOPBotStats::BuyCount[(int32)BuyType]++;
}

void FOPTeamBrain::PlanRound(UWorld* W, AOPGameState* GS, double Now)
{
	FOPNav& Nav = FOPNav::Get();
	AOPMap* Map = AOPMap::Get(W);
	Roles.Reset(); Intel.Reset(); bGo = false; PushAt = 0; CommitSite = -1; bRetakeGo = false; RetakeSince = 0; Defuser = -1; BreachCell = -1; NextRot = 0; DistBomb.Reset();
	FMemory::Memzero(bLaneSmoked); FMemory::Memzero(bFlashed);
	PlanBuy(W, GS);
	// members sorted by player id
	TArray<AOPBotController*> M;
	for (int32 i = 0; i < NumBots; ++i) if (AOPBotController* B = Bots[i].Get()) M.Add(B);
	M.Sort([](const AOPBotController& A, const AOPBotController& B) { return A.GetUniqueID() < B.GetUniqueID(); });
	const int32 N = M.Num();
	if (!Nav.bValid || N == 0 || Nav.Sites[0].AtkRoutes.Num() == 0 || Nav.Sites[1].AtkRoutes.Num() == 0) return;
	const int32 Level = M[0]->GetLevel();
	auto Lane = [&](int32 Site, int32 Idx, int32 Cnt) { const int32 nr = Nav.Sites[Site].AtkRoutes.Num(); return FMath::Clamp(Idx * nr / FMath::Max(1, Cnt), 0, nr - 1); };

	if (Team == EOPTeam::Attack)
	{
		const float R = Rnd.FRand();
		Plan = R < 0.30f ? 1 : (R < 0.60f ? 2 : (R < 0.80f ? 3 : 0));
		if (Plan == 3 && N < 3) Plan = 1;
		PlanSite = Plan == 2 ? 1 : (Plan == 1 ? 0 : Rnd.RandRange(0, 1));
		if (Plan == 1 || Plan == 2) { if (PlanSite == LastPlanSite && ++SiteRepeat >= 3) { PlanSite = 1 - PlanSite; SiteRepeat = 0; } else if (PlanSite != LastPlanSite) SiteRepeat = 0; LastPlanSite = PlanSite; }
		GoAt = Plan == 0 ? Rnd.FRandRange(38.f, 50.f) : Rnd.FRandRange(7.f, 14.f);
		if (Plan == 3) GoAt = Rnd.FRandRange(9.f, 16.f);
		// who carries: dynamic. Lurker: last bot that is not the carrier
		int32 Lurk = -1, Breacher = -1;
		for (int32 i = N - 1; i >= 0 && Lurk < 0; --i) { AOPCharacter* C = Cast<AOPCharacter>(M[i]->GetPawn()); if (N >= 4 && (Plan == 1 || Plan == 2) && C && !C->bHasBomb) Lurk = i; }
		// shortcut through a breakable
		if (Map && Rnd.FRand() < (Level == 0 ? 0.10f : (Level == 1 ? 0.25f : 0.35f)))
		{
			const int32 s = Rnd.RandRange(0, 1);
			FOPPathResult Br, Nm;
			const FVector From = Nav.CellPos(Nav.AtkSpawnCells[0]);
			if (Nav.FindSync(From, Nav.Sites[s].Center, 1, OPPF_Breakables, Br) && Br.FirstBreakCell >= 0 && Nav.FindSync(From, Nav.Sites[s].Center, 1, 0, Nm) && Br.Len < Nm.Len * 0.85f)
			{
				const int32 bi = Br.Cells.Find(Br.FirstBreakCell);
				BreachCell = Br.FirstBreakCell; BreachFrom = Br.Cells[FMath::Max(0, bi - 1)]; BreachSite = s; BreachDeadline = Now + 12.0 + 30.0;
				for (int32 i = N - 1; i >= 0; --i) { AOPCharacter* C = Cast<AOPCharacter>(M[i]->GetPawn()); if (i != Lurk && C && !C->bHasBomb) { Breacher = i; break; } }
				if (Breacher < 0) BreachCell = -1;
			}
		}
		int32 Idx[2] = { 0, 0 }, Cnt[2] = { 0, 0 };
		TArray<int32> SiteOf; SiteOf.Init(0, N);
		for (int32 i = 0; i < N; ++i)
		{
			int32 s = PlanSite;
			if (Plan == 3) s = (i < (N * 3 + 4) / 5) ? PlanSite : 1 - PlanSite;
			if (Plan == 0) s = i & 1;
			if (i == Lurk) s = 1 - PlanSite;
			if (i == Breacher) s = BreachSite;
			SiteOf[i] = s; Cnt[s]++;
		}
		for (int32 i = 0; i < N; ++i)
		{
			FRole Ro; Ro.Id = M[i]->GetUniqueID(); Ro.Site = SiteOf[i]; Ro.Rank = Idx[Ro.Site]++;
			Ro.Lane = Lane(Ro.Site, Ro.Rank, Cnt[Ro.Site]);
			Ro.Kind = i == Lurk ? 1 : (i == Breacher ? 3 : 0);
			Roles.Add(Ro);
		}
	}
	else
	{
		const int32 nM = (N >= 3 && Rnd.FRand() < 0.8f && Nav.MidSpots.Num()) ? 1 : 0;
		const int32 Rm = N - nM; int32 nA = Rm / 2 + ((Rm & 1) ? Rnd.RandRange(0, 1) : 0), nB = Rm - nA;
		if (Rm >= 4 && Rnd.FRand() < 0.2f) { if (nA <= nB) { ++nA; --nB; } else { --nA; ++nB; } }
		int32 Used[2] = { 0, 0 }; TArray<int32> Taken[2]; int32 MidUsed = 0;
		for (int32 i = 0; i < N; ++i)
		{
			FRole Ro; Ro.Id = M[i]->GetUniqueID();
			if (i < nM) { Ro.Kind = 2; Ro.Site = 0; const FOPSpot& Sp = Nav.MidSpots[MidUsed++ % Nav.MidSpots.Num()]; Ro.SpotCell = Sp.Cell; Ro.SpotTarget = Sp.Target; }
			else
			{
				const int32 j = i - nM; const int32 s = j < nA ? 0 : 1; Ro.Site = s; Ro.Rank = Used[s]++;
				const TArray<FOPSpot>& Sp = Nav.Sites[s].DefSpots;
				// first spot whose target differs from the ones already taken, else the next free
				int32 Pick = -1;
				for (int32 k = 0; k < Sp.Num() && Pick < 0; ++k) { if (Taken[s].Contains(k)) continue; bool bSame = false; for (int32 t : Taken[s]) if (Sp[t].Target == Sp[k].Target) bSame = true; if (!bSame) Pick = k; }
				for (int32 k = 0; k < Sp.Num() && Pick < 0; ++k) if (!Taken[s].Contains(k)) Pick = k;
				if (Pick >= 0) { Taken[s].Add(Pick); Ro.SpotCell = Sp[Pick].Cell; Ro.SpotTarget = Sp[Pick].Target; }
			}
			Roles.Add(Ro);
		}
	}
	bRoundPlanned = true;
	for (const FRole& Ro : Roles) UE_LOG(LogTemp, Display, TEXT("OPBOT role team=%d id=%d site=%d lane=%d rank=%d kind=%d spot=%d target=%d"), (int32)Team, Ro.Id, Ro.Site, Ro.Lane, Ro.Rank, Ro.Kind, Ro.SpotCell, Ro.SpotTarget);
	UE_LOG(LogTemp, Display, TEXT("OPBOT plan team=%d round=%d plan=%d site=%d buy=%d go=%.0fs breach=%d"), (int32)Team, Round, Plan, PlanSite, (int32)BuyType, GoAt, BreachCell);
}

void FOPTeamBrain::Update(UWorld* W, AOPGameState* GS, double Now)
{
	if (LastFrame == GFrameCounter) return;
	LastFrame = GFrameCounter;
	NumBots = 0; Alive = 0;
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* OP = Cast<AOPPlayerState>(P);
		if (!OP || OP->Team != Team) continue;
		AOPBotController* B = Cast<AOPBotController>(OP->GetOwningController());
		if (!B || NumBots >= 5) continue;
		Bots[NumBots++] = B;
		if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) ++Alive;
	}
	if (GS->Round != Round && (GS->Phase == EOPRoundPhase::Buy))
	{
		Round = GS->Round; bRoundPlanned = false;
		FOPNav::Get().ClearLearned(); // what a bot "learned" about the grid lasts one round
	}
	FOPNav& Nav = FOPNav::Get();
	if (!bRoundPlanned && Round == GS->Round && Nav.bValid) { const double T0 = FPlatformTime::Seconds(); PlanRound(W, GS, Now); UE_LOG(LogTemp, Display, TEXT("OPBOT planning took %.2f ms"), (FPlatformTime::Seconds() - T0) * 1000.0); }
	if (GS->Phase != EOPRoundPhase::Live && GS->Phase != EOPRoundPhase::Planted) return;
	const double Elapsed = 100.0 - GS->GetTimeLeft();
	AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const bool bPlanted = Bomb && Bomb->bPlanted;
	for (int32 i = Intel.Num() - 1; i >= 0; --i) if (Now - Intel[i].Seen > 30.0) Intel.RemoveAt(i);

	if (Team == EOPTeam::Attack)
	{
		bool bStaged = true;
		if (!bGo && GS->Phase == EOPRoundPhase::Live && Elapsed >= GoAt && Elapsed < GoAt + 18.0 && Nav.bValid)
		{
			int32 Tot = 0, In = 0;
			for (const FRole& R : Roles)
			{
				if (R.Kind == 1 || R.Kind == 3) continue;
				AOPBotController* B = nullptr; for (int32 i = 0; i < NumBots; ++i) if (Bots[i].IsValid() && Bots[i]->GetUniqueID() == R.Id) B = Bots[i].Get();
				AOPCharacter* C = B ? Cast<AOPCharacter>(B->GetPawn()) : nullptr; if (!C || !C->IsAlive()) continue;
				const int32 s = Plan == 0 ? R.Site : R.Site; const FOPSiteNav& SN = Nav.Sites[s]; if (SN.AtkRoutes.Num() == 0) continue;
				const FOPRoute& Rt = SN.AtkRoutes[FMath::Clamp(R.Lane, 0, SN.AtkRoutes.Num() - 1)]; const int32 Ci = FMath::Max(0, Rt.Cells.Find(Rt.Choke));
				const float StageD = Nav.DistSite[s][Rt.Cells[FMath::Max(0, Ci - 9)]]; const int32 mc = Nav.CellOf(C->GetActorLocation());
				++Tot; if (mc >= 0 && Nav.DistSite[s][mc] <= StageD + 10.f) ++In;
			}
			bStaged = Tot == 0 || In * 10 >= Tot * 7;
		}
		if (!bGo && GS->Phase == EOPRoundPhase::Live && Elapsed >= GoAt && bStaged)
		{
			bGo = true; PushAt = Now + 1.8;
			if (Plan == 0)
			{
				// choose the site where we heard less
				int32 C[2] = { 0, 0 }; for (const FIntel& I : Intel) if (I.Site >= 0 && Now - I.Seen < 25.0) C[I.Site] += I.bSound ? 1 : 2;
				CommitSite = C[0] == C[1] ? Rnd.RandRange(0, 1) : (C[0] < C[1] ? 0 : 1);
				int32 Idx = 0, Cnt = 0; for (FRole& R : Roles) if (R.Kind != 1) ++Cnt;
				for (FRole& R : Roles)
					if (R.Kind != 1) { R.Site = CommitSite; R.Rank = Idx; const int32 nr = Nav.Sites[CommitSite].AtkRoutes.Num(); R.Lane = FMath::Clamp(Idx * nr / FMath::Max(1, Cnt), 0, nr - 1); ++Idx; }
			}
		}
	}
	else if (bPlanted && Round == GS->Round)
	{
		if (RetakeSince <= 0)
		{
			RetakeSince = Now; RetakeSite = Bomb->Site >= 0 ? Bomb->Site : 0; bRetakeGo = false; Defuser = -1;
			Nav.DistFrom(Nav.Snap(Nav.CellOf(Bomb->GetActorLocation()), 6), DistBomb);
			if (FOPBotStats::bOn) FOPBotStats::Retakes++;
		}
		const double Left = Bomb->ExplodeAt - Now;
		if (!bRetakeGo)
		{
			int32 Staged = 0, Al = 0;
			for (int32 i = 0; i < NumBots; ++i)
				if (AOPBotController* B = Bots[i].Get())
					if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive())
					{ ++Al; const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && Nav.DistSite[RetakeSite][c] < 40.f) ++Staged; }
			if ((Staged >= FMath::Min(Al, 3) && Now - RetakeSince > 2.0) || Left < 27.0 || Now - RetakeSince > 14.0) { bRetakeGo = true; }
		}
		if (bRetakeGo) PickDefuser(Left);
	}
	if (Team == EOPTeam::Defend && !bPlanted && Nav.bValid && GS->Phase == EOPRoundPhase::Live) Rotate(GS, Now);
}

// one defuser: the shortest way to the bomb, kept while he lives and gets there
void FOPTeamBrain::PickDefuser(double Left)
{
	FOPNav& Nav = FOPNav::Get();
	int32 BestId = -1; float Best = 1e9f, CurD = -1.f; bool bCurStuck = false, bCurOnIt = false;
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get())
			if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive())
			{
				const int32 c = Nav.CellOf(C->GetActorLocation());
				const float d = c >= 0 && DistBomb.IsValidIndex(c) ? DistBomb[c] : 1e8f;
				if ((int32)B->GetUniqueID() == Defuser) { CurD = d; bCurStuck = B->IsStuck(); bCurOnIt = C->bUsing; }
				if (!B->IsStuck() && d < Best) { Best = d; BestId = B->GetUniqueID(); }
			}
	auto Need = [](float d) { return FOPNav::CellsToSeconds(d) + OPBotDefuseTime; };
	const bool bLost = CurD < 0.f || (!bCurOnIt && (bCurStuck || (Need(CurD) > Left && Need(Best) <= Left)));
	if (bLost && BestId >= 0) Defuser = BestId;
}

// defenders rotate on information, the way players call it:
//   one noise or one man seen = only the mid player goes (fakes work);
//   two seen, or the bomb seen = mid and then one from the other site, whose last man stays as anchor;
//   the anchor leaves only when (nearly) all living attackers are known to be here, or three of them with the bomb.
// A moved player stays at least 12 s and only goes again on news that is younger than his move.
void FOPTeamBrain::Rotate(AOPGameState* GS, double Now)
{
	if (Now < NextRot) return;
	NextRot = Now + 0.5;
	FOPNav& Nav = FOPNav::Get();
	// who is alive is on the screen of every player; a human team mate standing on a site counts there
	TSet<int32> Atk; int32 Humans[2] = { 0, 0 };
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* OP = Cast<AOPPlayerState>(P); if (!OP) continue;
		AOPCharacter* C = Cast<AOPCharacter>(OP->GetPawn()); if (!C || !C->IsAlive()) continue;
		if (OP->Team == EOPTeam::Attack) Atk.Add(C->GetUniqueID());
		else if (!Cast<AOPBotController>(C->GetController()))
		{
			const int32 c = Nav.CellOf(C->GetActorLocation());
			for (int32 s = 0; s < 2; ++s) if (c >= 0 && Nav.DistSite[s][c] < 30.f) { ++Humans[s]; break; }
		}
	}
	// the newest report about each living attacker
	TMap<int32, const FIntel*> Newest;
	for (const FIntel& I : Intel)
	{
		if (I.Avail > Now || !Atk.Contains(I.Who) || Now - I.Seen > (I.bSound ? 5.0 : 8.0)) continue;
		const FIntel** Old = Newest.Find(I.Who);
		if (!Old || (*Old)->Seen < I.Seen) Newest.Add(I.Who, &I);
	}
	int32 Seen[2] = { 0, 0 }, Heard[2] = { 0, 0 }; bool bBomb[2] = { false, false }; double News[2] = { -100, -100 };
	for (const auto& KV : Newest)
	{
		const FIntel& I = *KV.Value; if (I.Site < 0) continue;
		if (I.bSound) ++Heard[I.Site]; else ++Seen[I.Site];
		if (I.bCarrier) bBomb[I.Site] = true;
		News[I.Site] = FMath::Max(News[I.Site], I.Seen);
	}
	const int32 First = 2 * Seen[0] + Heard[0] + (bBomb[0] ? 3 : 0) >= 2 * Seen[1] + Heard[1] + (bBomb[1] ? 3 : 0) ? 0 : 1;
	for (int32 k = 0; k < 2; ++k)
	{
		const int32 s = k ? 1 - First : First, o = 1 - s;
		const bool bStrong = bBomb[s] || Seen[s] >= 2;
		if (!bStrong && Seen[s] < 1 && Heard[s] < 2) continue;
		const int32 Known = Seen[s] + Heard[s];
		const bool bAllIn = (bBomb[s] && Seen[s] >= 3) || (bStrong && Known >= FMath::Max(2, Atk.Num())); // nobody left to be anywhere else
		// as many as the attackers known here (the bomb counts for one more); weak news only fills up to two
		const int32 Want = bAllIn ? 4 : (bStrong ? FMath::Clamp(Known + (bBomb[s] ? 1 : 0), 1, 3) : 2);

		// living bots by the site they are assigned to
		int32 Have = Humans[s], AtOther = Humans[o];
		FRole* Mid = nullptr; FRole* Side = nullptr; float SideD = 1e9f;
		for (FRole& R : Roles)
		{
			AOPBotController* B = nullptr; for (int32 i = 0; i < NumBots; ++i) if (Bots[i].IsValid() && Bots[i]->GetUniqueID() == R.Id) B = Bots[i].Get();
			AOPCharacter* C = B ? Cast<AOPCharacter>(B->GetPawn()) : nullptr; if (!C || !C->IsAlive()) continue;
			const bool bFree = Now - R.MovedAt > 12.0 && News[s] > R.MovedAt && !B->IsFighting();
			if (R.Kind == 2) { if (bFree) Mid = &R; continue; }
			if (R.Site == s) { ++Have; continue; }
			++AtOther;
			const int32 c = Nav.CellOf(C->GetActorLocation()); const float d = c >= 0 ? Nav.DistSite[s][c] : 1e8f;
			if (bFree && d < SideD) { SideD = d; Side = &R; }
		}
		if (Have >= Want) continue;
		// never pull from a site that has its own visitors
		const bool bOtherBusy = Seen[o] >= Seen[s] && Seen[o] > 0;
		FRole* Pick = Mid;
		if (!Pick && bStrong && (bBomb[s] || Seen[s] >= 2) && !bOtherBusy && (AtOther >= 2 || bAllIn)) Pick = Side;
		if (!Pick) continue;

		const TArray<FOPSpot>& Sp = Nav.Sites[s].DefSpots;
		for (const FOPSpot& S2 : Sp)
		{
			bool bTaken = false; for (const FRole& R : Roles) if (&R != Pick && R.Site == s && R.Kind != 2 && R.SpotCell == S2.Cell) bTaken = true;
			if (bTaken) continue;
			UE_LOG(LogTemp, Display, TEXT("OPBOT rotate %s -> site %d (seen=%d heard=%d bomb=%d want=%d have=%d other=%d)"), Pick->Kind == 2 ? TEXT("mid") : TEXT("site"), s, Seen[s], Heard[s], bBomb[s] ? 1 : 0, Want, Have, AtOther);
			Pick->Site = s; Pick->Kind = 0; Pick->SpotCell = S2.Cell; Pick->SpotTarget = S2.Target; Pick->MovedAt = Now;
			NextRot = Now + 1.5; // one at a time
			if (FOPBotStats::bOn) FOPBotStats::RotateEvents++;
			return;
		}
	}
}

// ---------------------------------------------------------------- thinking

FOPOrder FOPTeamBrain::Think(AOPBotController* Bot, AOPCharacter* Me, double Now)
{
	FOPOrder O;
	FOPNav& Nav = FOPNav::Get();
	const int32 Id = Bot->GetUniqueID();
	const FRole* R = RoleOf(Id);
	if (!R || !Nav.bValid || Nav.Sites[0].AtkRoutes.Num() == 0)
	{
		return O;
	}
	return Team == EOPTeam::Attack ? ThinkAttack(Bot, Me, *R, Now) : ThinkDefend(Bot, Me, *R, Now);
}

static FVector LookPoint(FOPNav& Nav, int32 Cell) { return Cell >= 0 ? Nav.CellPos(Cell) : FVector::ZeroVector; }

FOPOrder FOPTeamBrain::ThinkAttack(AOPBotController* Bot, AOPCharacter* Me, const FRole& R, double Now)
{
	FOPOrder O; FOPNav& Nav = FOPNav::Get(); UWorld* W = Bot->GetWorld();
	AOPGameState* GS = W->GetGameState<AOPGameState>(); AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const bool bPlanted = Bomb && Bomb->bPlanted;
	const FVector My = Me->GetActorLocation(); const int32 MyCell = Nav.CellOf(My);
	const int32 Id = Bot->GetUniqueID();
	const double Left = GS->GetTimeLeft();
	int32 Site = (CommitSite >= 0 && R.Kind != 1) ? CommitSite : R.Site;
	if (R.Kind == 3 && BreachCell >= 0) Site = BreachSite;
	const bool bBreakNow = R.Kind == 3 && BreachCell >= 0 && !(Nav.Walk[BreachCell] & 1) && Now < BreachDeadline;

	if (bPlanted)
	{
		const int32 PS = Bomb->Site >= 0 ? Bomb->Site : Site; const FOPSiteNav& S = Nav.Sites[PS];
		if (S.PostSpots.Num())
		{
			const FOPSpot& Sp = S.PostSpots[(R.Rank + (R.Site != PS ? 2 : 0) + Id) % S.PostSpots.Num()];
			O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(Sp.Cell); O.Look = LookPoint(Nav, Sp.Target); O.Radius = 70.f; O.bClear = true; O.bQuiet = true; O.Tag = 100 + Sp.Cell;
		}
		else { O.Kind = EOPOrderKind::Hold; O.Pos = Bomb->GetActorLocation(); O.Radius = 300.f; O.Look = Bomb->GetActorLocation(); }
		return O;
	}
	// dropped bomb: the nearest attacker takes it
	if (Bomb && !Me->bHasBomb && GS->Phase == EOPRoundPhase::Live)
	{
		const FVector BL = Bomb->GetActorLocation(); const float Md = FVector::DistSquared2D(My, BL); bool bNear = true;
		for (int32 i = 0; i < NumBots; ++i)
			if (AOPBotController* B = Bots[i].Get()) if (B != Bot)
				if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive() && FVector::DistSquared2D(C->GetActorLocation(), BL) < Md) { bNear = false; break; }
		if (bNear) { O.Kind = EOPOrderKind::Pick; O.Pos = BL; O.Radius = 40.f; O.bQuiet = Left > 30.0; O.Tag = 7; return O; }
	}
	const FOPSiteNav& S = Nav.Sites[Site];
	if (S.AtkRoutes.Num() == 0) return O;
	const int32 Lane = FMath::Clamp(R.Lane, 0, S.AtkRoutes.Num() - 1);
	const FOPRoute& Rt = S.AtkRoutes[Lane];
	const int32 ChokeIdx = FMath::Max(0, Rt.Cells.Find(Rt.Choke));
	const int32 StageCell = Rt.Cells[FMath::Max(0, ChokeIdx - 9)];
	const bool bInSite = MyCell >= 0 && Nav.SiteId[MyCell] == Site;
	const float ToSite = MyCell >= 0 ? Nav.DistSite[Site][MyCell] : 99.f;
	const double Need = FOPNav::CellsToSeconds(ToSite) + 3.5 + 9.0;
	const bool bPressure = Left <= Need;
	const double Elapsed = 100.0 - Left;

	// breach: shoot or blast the wall, then go through the gap
	if (bBreakNow)
	{
		O.Kind = EOPOrderKind::Breach; O.Pos = Nav.CellPos(BreachFrom); O.Look = Nav.CellPos(BreachCell) + FVector(0, 0, 120); O.Radius = 60.f; O.Tag = 300; return O;
	}

	// lurker waits on the other site until the push or the plant
	if (R.Kind == 1 && !Me->bHasBomb && !bPressure && Elapsed < GoAt + 22.0)
	{
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(StageCell); O.Look = LookPoint(Nav, Rt.Choke); O.Radius = 80.f; O.bClear = true; O.bQuiet = true; O.QuietDist = 1600.f; O.Tag = 200 + StageCell; return O;
	}

	if (!bGo && !bPressure)
	{
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(StageCell); O.Look = LookPoint(Nav, Rt.Choke); O.Radius = 90.f + 25.f * R.Rank; O.bClear = true; O.bQuiet = true; O.bCrowd = Plan == 0; O.Tag = 200 + StageCell;
		return O;
	}

	// ---- execute
	const bool bCarrier = Me->bHasBomb;
	if (bInSite || bPressure)
	{
		if (bCarrier && S.PlantSpots.Num())
		{
			// a spot the bot could not get to is swapped for the next one; after all of them, plant where it stands
			const int32 Fails = Bot->GetGiveUps();
			const FOPSpot& Pl = S.PlantSpots[Fails % S.PlantSpots.Num()];
			const bool bHere = bInSite && Fails >= 2;
			if (bPressure || Now - Bot->LastEnemySeen > 1.6)
			{
				O.Kind = EOPOrderKind::Plant; O.Pos = bHere ? My : Nav.CellPos(Pl.Cell); O.Radius = 60.f; O.Look = LookPoint(Nav, Pl.Target); O.Tag = 400; return O;
			}
		}
		if (S.SiteSweep.Num() && !(bCarrier && bPressure))
		{
			const FOPSpot& Sw = S.SiteSweep[(R.Rank + (bCarrier ? 1 : 0) + Bot->GetGiveUps()) % S.SiteSweep.Num()];
			O.Kind = EOPOrderKind::Move; O.Pos = Nav.CellPos(Sw.Cell); O.Look = LookPoint(Nav, Sw.Target); O.Radius = 80.f; O.bClear = true; O.bRun = !bInSite || bPressure; O.Tag = 500 + Sw.Cell;
			if (bInSite && FVector::Dist2D(My, O.Pos) < 110.f) { O.Kind = EOPOrderKind::Hold; }
			return O;
		}
		O.Kind = EOPOrderKind::Move; O.Pos = S.Center; O.Radius = 120.f; O.Tag = 600; return O;
	}

	// approaching: push in a line, one after the other, with a flash and a smoke before the entry
	O.Kind = EOPOrderKind::Move; O.Pos = Nav.CellPos(Rt.Entry); O.Radius = 90.f; O.bClear = !bPressure; O.Tag = 700 + Rt.Entry; // the push itself is run
	O.Look = LookPoint(Nav, Rt.Choke);
	// utility at the stage
	const FOPLevel& Lv = OPLevel(Bot->GetLevel());
	UOPWeaponComponent* Wc = Me->Weapon;
	if (Wc && !bPressure && bGo && FVector::Dist2D(My, Nav.CellPos(Rt.Entry)) > 700.f && FVector::Dist2D(My, Nav.CellPos(Rt.Entry)) < 2600.f)
	{
		if (Wc->Smokes > 0 && !bLaneSmoked[Site][Lane] && Bot->Rnd_Util(Lv.UtilChance))
		{ O.ThrowItem = 1; O.ThrowAim = Nav.CellPos(Rt.Entry) + FVector(0, 0, 100); O.ThrowLane = Lane; O.ThrowSite = Site; }
		else if (Wc->Flashes > 0 && !bFlashed[Site][Lane] && Bot->Rnd_Util(Lv.UtilChance))
		{ O.ThrowItem = 2; O.ThrowAim = Nav.CellPos(Rt.Entry) + FVector(0, 0, 180); O.ThrowLane = Lane; O.ThrowSite = Site; }
	}
	// wait for the throw to land
	if (O.ThrowItem == 0 && Now < PushAt && !bPressure && ToSite > 14.f)
	{ O.Kind = EOPOrderKind::Hold; O.Pos = My; O.Radius = 5000.f; O.Look = LookPoint(Nav, Rt.Choke); O.Tag = 800; return O; }
	// stagger and keep together
	if (!bPressure)
	{
		float MinProg = 1e9f; const float MyProg = MyCell >= 0 ? Nav.DistAtk[MyCell] : 0.f;
		for (int32 i = 0; i < NumBots; ++i)
			if (AOPBotController* B = Bots[i].Get()) if (B != Bot)
			{
				const FRole* Ro = RoleOf(B->GetUniqueID());
				AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn());
				if (!Ro || Ro->Kind == 1 || Ro->Kind == 3 || !C || !C->IsAlive() || Ro->Site != R.Site) continue;
				const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && Nav.SiteId[c] != Site) MinProg = FMath::Min(MinProg, Nav.DistAtk[c]);
			}
		const bool bAhead = MyProg > MinProg + 8.f && ToSite > 10.f;
		const bool bTurn = Now < PushAt + 0.45 * R.Rank;
		if (bAhead || bTurn) { O.Kind = EOPOrderKind::Hold; O.Pos = My; O.Radius = 5000.f; O.Tag = 801; O.Look = LookPoint(Nav, Rt.Choke); }
	}
	return O;
}

FOPOrder FOPTeamBrain::ThinkDefend(AOPBotController* Bot, AOPCharacter* Me, const FRole& R, double Now)
{
	FOPOrder O; FOPNav& Nav = FOPNav::Get(); UWorld* W = Bot->GetWorld();
	AOPGameState* GS = W->GetGameState<AOPGameState>(); AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const bool bPlanted = Bomb && Bomb->bPlanted;
	const FVector My = Me->GetActorLocation(); const int32 MyCell = Nav.CellOf(My);
	const int32 Id = Bot->GetUniqueID();
	if (bPlanted && RetakeSite >= 0)
	{
		const FOPSiteNav& S = Nav.Sites[RetakeSite];
		const FVector BP = Bomb->GetActorLocation();
		if (!bRetakeGo)
		{
			if (S.RetakeStage.Num()) { const FOPSpot& St = S.RetakeStage[(R.Rank + Id) % S.RetakeStage.Num()]; O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(St.Cell); O.Look = LookPoint(Nav, St.Target); O.Radius = 120.f; O.Tag = 900 + St.Cell; } // bomb timer running: no walking
			else { O.Kind = EOPOrderKind::Move; O.Pos = BP; O.Radius = 900.f; }
			return O;
		}
		if (Id == Defuser)
		{
			// wait until a cover mate is ahead of us, unless the clock forces it
			const double Left = Bomb->ExplodeAt - Now; bool bCoverAhead = Now - RetakeSince > 5.0 || Left < 16.0 || GS->UsePlayer == Bot->PlayerState;
			if (!bCoverAhead)
				for (int32 i = 0; i < NumBots; ++i)
					if (AOPBotController* B = Bots[i].Get()) if (B != Bot) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) { const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && MyCell >= 0 && Nav.DistSite[RetakeSite][c] + 4.f < Nav.DistSite[RetakeSite][MyCell]) bCoverAhead = true; }
			if (Alive <= 1) bCoverAhead = true;
			O.Kind = bCoverAhead ? EOPOrderKind::Defuse : EOPOrderKind::Hold; O.Pos = bCoverAhead ? BP : My; O.Radius = 90.f; O.Look = BP; O.Tag = 1000; // never quiet: the clock runs
			if (!bCoverAhead) O.Radius = 5000.f;
			return O;
		}
		if (S.PostSpots.Num())
		{
			const FOPSpot& Sp = S.PostSpots[(R.Rank + Id) % S.PostSpots.Num()];
			O.Kind = EOPOrderKind::Move; O.Pos = Nav.CellPos(Sp.Cell); O.Look = BP; O.Radius = 110.f; O.Tag = 1100 + Sp.Cell;
			// a smoke on the angle that watches the bomb, thrown from the approach
			UOPWeaponComponent* Wc = Me->Weapon;
			if (Wc && Wc->Smokes > 0 && !bLaneSmoked[1][3] && Bot->Rnd_Util(OPLevel(Bot->GetLevel()).UtilChance) && MyCell >= 0 && Nav.DistSite[RetakeSite][MyCell] < 28.f && Nav.DistSite[RetakeSite][MyCell] > 12.f)
			{ O.ThrowItem = 1; O.ThrowAim = Nav.CellPos(Sp.Cell) + FVector(0, 0, 100); O.ThrowLane = 3; O.ThrowSite = 1; } // slot [1][3]: one retake smoke per round
		}
		else { O.Kind = EOPOrderKind::Move; O.Pos = BP; O.Radius = 300.f; }
		return O;
	}
	// holding the assigned angle
	if (R.SpotCell >= 0)
	{
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(R.SpotCell); O.Look = LookPoint(Nav, R.SpotTarget); O.Radius = 60.f; O.bClear = true; O.bQuiet = true; O.Tag = 1200 + R.SpotCell;
		if (R.MovedAt > 0 && FVector::Dist2D(My, O.Pos) > 900.f) { O.bClear = false; O.bQuiet = false; } // on a rotation: run
		return O;
	}
	O.Kind = EOPOrderKind::Hold; O.Pos = Nav.Sites[R.Site].Center; O.Radius = 400.f; O.Tag = 1300;
	return O;
}

// ---------------------------------------------------------------- statistics

bool FOPBotStats::bOn = false; int32 FOPBotStats::TargetRounds = 0;
int32 FOPBotStats::Rounds = 0, FOPBotStats::WinsAtk = 0, FOPBotStats::WinsDef = 0, FOPBotStats::Plants = 0, FOPBotStats::Defuses = 0, FOPBotStats::Explosions = 0, FOPBotStats::Elims = 0, FOPBotStats::TimeOuts = 0;
double FOPBotStats::SumRoundLen = 0; int32 FOPBotStats::PlantedRounds = 0;
int32 FOPBotStats::Kills[(int32)EOPWeaponId::MAX] = {}; int32 FOPBotStats::Heads = 0;
int32 FOPBotStats::Stuck = 0, FOPBotStats::StuckOver3 = 0; double FOPBotStats::StuckMax = 0;
int64 FOPBotStats::Shots[3] = {}, FOPBotStats::Hits[3] = {}; int32 FOPBotStats::KillsByLevel[3] = {};
double FOPBotStats::SumReact = 0; int32 FOPBotStats::NReact = 0;
double FOPBotStats::BotMsSum = 0; int64 FOPBotStats::BotFrames = 0; double FOPBotStats::BotMsMax = 0;
int32 FOPBotStats::BuyCount[4] = {}; int32 FOPBotStats::SmokesThrown = 0, FOPBotStats::FlashesThrown = 0, FOPBotStats::Breaches = 0, FOPBotStats::Retakes = 0, FOPBotStats::RotateEvents = 0;
int32 FOPBotStats::LastPhase = -1; double FOPBotStats::RoundStart = 0; bool FOPBotStats::bPlantedThis = false;
double FOPBotStats::FrameAcc = 0; uint64 FOPBotStats::AccFrame = ~0ull;
double FOPBotStats::LastWall = 0, FOPBotStats::WallSum = 0, FOPBotStats::SiteSum = 0, FOPBotStats::PlantAtSum = 0; int64 FOPBotStats::WallFrames = 0;
int32 FOPBotStats::SiteRounds = 0, FOPBotStats::PlantStarts = 0, FOPBotStats::DefuseStarts = 0; bool FOPBotStats::bSiteThis = false, FOPBotStats::bUsingNow = false;

void FOPBotStats::AddBotMs(double Ms)
{
	if (AccFrame != GFrameCounter)
	{
		if (AccFrame != ~0ull) { BotMsSum += FrameAcc; BotMsMax = FMath::Max(BotMsMax, FrameAcc); ++BotFrames; }
		AccFrame = GFrameCounter; FrameAcc = 0;
	}
	FrameAcc += Ms;
}

static int32 LevelOf(AController* C) { const AOPBotController* B = Cast<AOPBotController>(C); return B ? B->GetLevel() : 1; }

void FOPBotStats::OnKill(AOPCharacter* Victim, AController* Killer, EOPWeaponId Id, bool bHead)
{
	if (!bOn) return;
	if (Id < EOPWeaponId::MAX) ++Kills[(int32)Id];
	if (bHead) ++Heads;
	if (Killer && Cast<AOPBotController>(Killer)) ++KillsByLevel[FMath::Clamp(LevelOf(Killer), 0, 2)];
}
void FOPBotStats::OnShot(AOPCharacter* Shooter) { if (bOn && Shooter) if (AController* C = Shooter->GetController()) ++Shots[FMath::Clamp(LevelOf(C), 0, 2)]; }
void FOPBotStats::OnHit(AController* From, float) { if (bOn && From) ++Hits[FMath::Clamp(LevelOf(From), 0, 2)]; }

void FOPBotStats::Tick(UWorld* W, AOPGameState* GS, double Now)
{
	if (!bOn || !GS) return;
	const int32 Ph = (int32)GS->Phase;
	static const bool bDump = FParse::Param(FCommandLine::Get(), TEXT("OPBotDump")); static double NextDump = 0;
	if (NextDump > Now + 20.0) NextDump = 0; // world time restarted with a new match
	if (bDump && (Ph == (int32)EOPRoundPhase::Live || Ph == (int32)EOPRoundPhase::Planted) && Now >= NextDump) { NextDump = Now + 20.0; AOPBotController::DumpState(Now - RoundStart); }
	const double Wall = FPlatformTime::Seconds();
	if (LastWall > 0 && (Ph == (int32)EOPRoundPhase::Live || Ph == (int32)EOPRoundPhase::Planted)) { WallSum += Wall - LastWall; ++WallFrames; }
	LastWall = Wall;
	const bool bUse = GS->UsePlayer != nullptr;
	if (bUse && !bUsingNow) { if (Ph == (int32)EOPRoundPhase::Planted) ++DefuseStarts; else if (Ph == (int32)EOPRoundPhase::Live) ++PlantStarts; }
	bUsingNow = bUse;
	if (Ph == (int32)EOPRoundPhase::Live && LastPhase == Ph && !bSiteThis)
	{
		const FOPNav& Nav = FOPNav::Get();
		for (APlayerState* P : GS->PlayerArray)
			if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team == EOPTeam::Attack)
				if (AOPCharacter* C = Cast<AOPCharacter>(O->GetPawn())) if (C->IsAlive())
				{
					const int32 c = Nav.CellOf(C->GetActorLocation());
					if (!bSiteThis && c >= 0 && Nav.SiteId[c] >= 0) { bSiteThis = true; SiteSum += Now - RoundStart; ++SiteRounds; }
				}
	}
	if (Ph != LastPhase)
	{
		if (Ph == (int32)EOPRoundPhase::Buy) { bPlantedThis = false; bSiteThis = false; }
		if (Ph == (int32)EOPRoundPhase::Planted) PlantAtSum += Now - RoundStart;
		if (Ph == (int32)EOPRoundPhase::Live) RoundStart = Now;
		if (Ph == (int32)EOPRoundPhase::Planted) { ++Plants; bPlantedThis = true; }
		if (Ph == (int32)EOPRoundPhase::RoundEnd && LastPhase >= (int32)EOPRoundPhase::Live)
		{
			++Rounds; SumRoundLen += Now - RoundStart; if (bPlantedThis) ++PlantedRounds;
			const bool bAtk = GS->LastWinner == EOPTeam::Attack; if (bAtk) ++WinsAtk; else ++WinsDef;
			int32 AtkAlive = 0; for (APlayerState* P : GS->PlayerArray) if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team == EOPTeam::Attack && O->bAlive) ++AtkAlive;
			if (bPlantedThis) { if (bAtk) ++Explosions; else ++Defuses; } else if (bAtk) ++Elims; else if (AtkAlive == 0) ++Elims; else ++TimeOuts;
			{ int32 AA = 0, DA = 0; for (APlayerState* P : GS->PlayerArray) if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) { if (O->Team == EOPTeam::Attack && O->bAlive) ++AA; if (O->Team == EOPTeam::Defend && O->bAlive) ++DA; }
			  UE_LOG(LogTemp, Display, TEXT("OPBOT round %d: winner=%s planted=%d len=%.0fs alive atk=%d def=%d plan=%d"), GS->Round, bAtk ? TEXT("ATK") : TEXT("DEF"), bPlantedThis ? 1 : 0, Now - RoundStart, AA, DA, FOPTeamBrain::Get(EOPTeam::Attack).Plan); }
			if (Rounds % 10 == 0) UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS progress rounds=%d atk=%d def=%d"), Rounds, WinsAtk, WinsDef);
			if (Rounds >= TargetRounds) { Report(W); FPlatformMisc::RequestExit(false); }
		}
		LastPhase = Ph;
	}
}

void FOPBotStats::Report(UWorld* W)
{
	FOPNav& Nav = FOPNav::Get();
	const int32 R = FMath::Max(1, Rounds);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS ===== rounds=%d attackWins=%d (%.1f%%) defendWins=%d (%.1f%%)"), Rounds, WinsAtk, 100.0 * WinsAtk / R, WinsDef, 100.0 * WinsDef / R);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS plants=%d (%.1f%% of rounds) defuses=%d explosions=%d wins by elimination=%d wins by time=%d avgRoundLen=%.1fs"), Plants, 100.0 * PlantedRounds / R, Defuses, Explosions, Elims, TimeOuts, SumRoundLen / R);
	FString K; int32 Tot = 0; for (int32 i = 1; i < (int32)EOPWeaponId::MAX; ++i) { K += FString::Printf(TEXT(" %s=%d"), *OPWeapon((EOPWeaponId)i).Name, Kills[i]); Tot += Kills[i]; }
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS kills=%d headshots=%d:%s other=%d"), Tot, Heads, *K, Kills[0]);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS stuckEvents=%d over3s=%d longest=%.2fs"), Stuck, StuckOver3, StuckMax);
	for (int32 L = 0; L < 3; ++L) if (Shots[L] > 0) UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS level %d: shots=%lld hits=%lld hitRate=%.1f%% kills=%d"), L, Shots[L], Hits[L], 100.0 * Hits[L] / Shots[L], KillsByLevel[L]);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS avgReaction=%.3fs (n=%d)"), NReact ? SumReact / NReact : 0.0, NReact);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS bots server time per frame (all 10 bots, think+move+aim, without pathfinding pump): avg=%.4f ms worst=%.3f ms over %lld frames"), BotFrames ? BotMsSum / BotFrames : 0.0, BotMsMax, BotFrames);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS pathfinding pump per frame: avg=%.4f ms worst=%.3f ms; searches=%lld avgSearch=%.3f ms worst=%.3f ms cacheHits=%lld rebuilds=%lld analysis=%.1f ms"),
		Nav.Frames ? Nav.SumFrameMs / Nav.Frames : 0.0, Nav.MaxFrameMs, Nav.SearchCount, Nav.SearchCount ? Nav.SumSearchMs / Nav.SearchCount : 0.0, Nav.MaxSearchMs, Nav.CacheHits, Nav.Rebuilds, Nav.AnalysisMs);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS siteEntries=%d avgTimeToSite=%.1fs avgTimeToPlant=%.1fs plantStarts=%d defuseStarts=%d avgFrameWall=%.3f ms over %lld live frames"),
		SiteRounds, SiteRounds ? SiteSum / SiteRounds : 0.0, Plants ? PlantAtSum / Plants : 0.0, PlantStarts, DefuseStarts, WallFrames ? 1000.0 * WallSum / WallFrames : 0.0, WallFrames);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS buys: pistol=%d eco=%d half=%d full=%d | smokes thrown=%d flashes thrown=%d breaches=%d retakes=%d rotations=%d"), BuyCount[0], BuyCount[1], BuyCount[2], BuyCount[3], SmokesThrown, FlashesThrown, Breaches, Retakes, RotateEvents);
}
