#include "OPBotBrain.h"
#include "EngineUtils.h"
#include "OPBotController.h"
#include "OPPath.h"
#include "OPMap.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "OPBomb.h"
#include "OPCharacter.h"
#include "OPWeaponComponent.h"
#include "OPGrenade.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/CapsuleComponent.h"

const FOPLevel& OPLevel(int32 L)
{
	static const FOPLevel T[3] = {
		//  react          turn  ease  base  /dist   /spd   decay min  comp  head  burst pre  call  hear util  perc  strafe slop
		{ 0.39f, 0.66f, 300.f, 17.f, 3.6f, 0.00112f, 0.0048f, 0.85f, 0.85f, 0.36f, 0.14f, 1.18f, 0.15f, 1.6f, 0.50f, 0.35f, 0.20f, 0.15f, 1.75f },
		{ 0.25f, 0.45f, 420.f, 22.f, 3.0f, 0.0009f, 0.004f, 1.1f, 0.6f, 0.55f, 0.20f, 1.0f, 0.50f, 1.0f, 0.75f, 0.70f, 0.13f, 0.35f, 1.f },
		{ 0.22f, 0.40f, 500.f, 27.f, 2.6f, 0.0008f, 0.0036f, 1.3f, 0.5f, 0.65f, 0.26f, 0.95f, 0.65f, 0.6f, 0.95f, 0.95f, 0.12f, 0.50f, 1.f },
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
	// dev: -benchmark always starts from the same random numbers, so every measured series needs its own -OPBotSeed=N
	static bool bSeeded = false; int32 Seed = 0;
	if (!bSeeded && FParse::Value(FCommandLine::Get(), TEXT("OPBotSeed="), Seed)) { FMath::RandInit(Seed * 7919 + 1); FMath::SRandInit(Seed * 7919 + 1); }
	bSeeded = true;
	for (int32 i = 0; i < 3; ++i) { FOPTeamBrain& B = Get((EOPTeam)i); B = FOPTeamBrain(); B.Team = (EOPTeam)i; B.Rnd.GenerateNewSeed(); }
}

// dev: -OPBotOff=<bits> turns behaviours off to measure what each is worth
// 1 attackers' mid, 2 defender in mid, 4 trade, 16 regroup, 32 saving
static bool Off(int32 Bit)
{
	static int32 Mask = -1;
	if (Mask < 0) { Mask = 0; FParse::Value(FCommandLine::Get(), TEXT("OPBotOff="), Mask); }
	return (Mask & Bit) != 0;
}

bool OPBotOff(int32 Bit) { return Off(Bit); }

// seconds before the end at which an attack of two or more has to be on the site: fight, plant (3.2 s) and a second try
static constexpr float EnterLeft = 35.f;

static int32 SiteOfCell(const FOPNav& Nav, int32 C, float MaxCells = 41.f)   // 34 on the smaller map of layout 1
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
	Deaths.Reset(); Living.Reset(); LastPos.Reset(); EnemyAlive = OwnAlive = 0; EnemyDiedAt = -100;
	Trader = -1; TradeUntil = 0; bRegrouped = bRegroupRolled = bDefuseSeen = bHumanOn = false; ContactAt = 0; LaneWaitUntil = 0; NextWatch = 0; DefuseUntil = 0; GroupWait = 0; GroupTick = 0; bLone = false; NextLoneAt = 0; bLate = false; NextLateAt = 0;
	BombTaker = -1; DropCell = -1; NextTakerAt = 0; DistDrop.Reset(); BombSpot.Reset(); SpotOf.Reset(); bSpotsDone = false; Savers.Reset();
	PlanBuy(W, GS);
	// members sorted by player id
	TArray<AOPBotController*> M;
	for (int32 i = 0; i < NumBots; ++i) if (AOPBotController* B = Bots[i].Get()) M.Add(B);
	M.Sort([](const AOPBotController& A, const AOPBotController& B) { return A.GetUniqueID() < B.GetUniqueID(); });
	const int32 N = M.Num();
	if (!Nav.bValid || N == 0 || Nav.Sites[0].AtkRoutes.Num() == 0 || Nav.Sites[1].AtkRoutes.Num() == 0) return;
	const int32 Level = M[0]->GetLevel();
	// no more than two ways into a site at once, so that nobody walks in without a mate near enough to trade him
	const int32 LaneSkip = Rnd.RandRange(0, 2);
	auto Lane = [&](int32 Site, int32 Idx, int32 Cnt)
	{
		const int32 nr = Nav.Sites[Site].AtkRoutes.Num();
		if (nr < 3 || Cnt < 3 || Off(512)) return FMath::Clamp(Idx * nr / FMath::Max(1, Cnt), 0, nr - 1);
		const int32 Way = Idx < (Cnt + 1) / 2 ? 0 : 1;
		return Way < LaneSkip % 3 ? Way : Way + 1; // the lane left out changes from round to round
	};

	if (Team == EOPTeam::Attack)
	{
		const float R = Rnd.FRand();
		Plan = R < 0.28f ? 1 : (R < 0.60f ? 2 : (R < 0.67f ? 3 : (R < 0.70f ? 0 : 4))); // the slow default plants least often: rare
		if (Plan == 3 && N < 3) Plan = 1;
		if (Plan == 4 && (N < 4 || !Nav.MidAtk.Num() || Off(1))) Plan = Rnd.RandRange(1, 2);
		PlanSite = Plan == 2 ? 1 : (Plan == 1 ? 0 : Rnd.RandRange(0, 1));
		if (Plan == 1 || Plan == 2) { if (PlanSite == LastPlanSite && ++SiteRepeat >= 3) { PlanSite = 1 - PlanSite; SiteRepeat = 0; } else if (PlanSite != LastPlanSite) SiteRepeat = 0; LastPlanSite = PlanSite; }
		GoAt = Plan == 0 ? Rnd.FRandRange(18.f, 26.f) : Rnd.FRandRange(7.f, 14.f);
		if (Plan == 3) GoAt = Rnd.FRandRange(9.f, 16.f);
		if (Plan == 4) GoAt = Rnd.FRandRange(22.f, 32.f);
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
		// default: the team works one side, a single man listens on the other
		int32 Probe = -1;
		for (int32 i = N - 1; i >= 0 && Probe < 0; --i) { AOPCharacter* C = Cast<AOPCharacter>(M[i]->GetPawn()); if (Plan == 0 && N >= 4 && C && !C->bHasBomb && i != Breacher) Probe = i; }
		for (int32 i = 0; i < N; ++i)
		{
			int32 s = PlanSite;
			if (i == Probe) s = 1 - PlanSite;
			if (i == Lurk) s = 1 - PlanSite;
			if (i == Breacher) s = BreachSite;
			SiteOf[i] = s; Cnt[s]++;
		}
		for (int32 i = 0; i < N; ++i)
		{
			FRole Ro; Ro.Id = M[i]->GetUniqueID(); Ro.Site = SiteOf[i]; Ro.Rank = Idx[Ro.Site]++;
			Ro.Lane = Lane(Ro.Site, Ro.Rank, Cnt[Ro.Site]);
			// split: three by one way, two by the way farthest from it, onto the same site
			if (Plan == 3) Ro.Lane = Ro.Rank < (N * 3 + 4) / 5 ? 0 : FMath::Max(0, Nav.Sites[Ro.Site].AtkRoutes.Num() - 1);
			Ro.Kind = i == Lurk ? 1 : (i == Breacher ? 3 : 0);
			Roles.Add(Ro);
		}
		// mid control: three men take the middle and later come in from there; in the default one man holds it
		const int32 WantMid = Plan == 4 ? FMath::Min(3, N - 2) : (Plan == 0 && N >= 4 ? 1 : 0);
		if (WantMid > 0 && Nav.MidAtk.Num() && !Off(1))
		{
			int32 Mid = 0; const int32 First = Rnd.RandRange(0, Nav.MidAtk.Num() - 1);
			for (int32 i = 0; i < N && Mid < WantMid; ++i)
			{
				AOPCharacter* C = Cast<AOPCharacter>(M[i]->GetPawn()); FRole& Ro = Roles[i];
				if (!C || C->bHasBomb || Ro.Kind != 0) continue;
				const FOPSpot& Sp = Nav.MidAtk[(First + Mid) % Nav.MidAtk.Num()];
				Ro.Kind = 2; Ro.Rank = Mid++; Ro.SpotCell = Sp.Cell; Ro.SpotTarget = Sp.Target;
				if (Plan == 4) Ro.Site = PlanSite;
			}
			if (Plan == 4)
			{
				int32 Rk = 0; for (FRole& Ro : Roles) if (Ro.Kind != 2) { Ro.Site = PlanSite; Ro.Rank = Rk; Ro.Lane = Lane(PlanSite, Rk, N - Mid); ++Rk; }
				if (FOPBotStats::bOn) FOPBotStats::MidPlans++;
			}
		}
	}
	else
	{
		const int32 nM = (N >= 3 && Rnd.FRand() < 0.8f && Nav.MidDef.Num() && !Off(2)) ? 1 : 0;
		const int32 Rm = N - nM; int32 nA = Rm / 2 + ((Rm & 1) ? Rnd.RandRange(0, 1) : 0), nB = Rm - nA;
		if (Rm >= 4 && Rnd.FRand() < 0.2f) { if (nA <= nB) { ++nA; --nB; } else { --nA; ++nB; } }
		int32 Used[2] = { 0, 0 }; TArray<int32> Taken[2]; const int32 MidFirst = Nav.MidDef.Num() ? Rnd.RandRange(0, Nav.MidDef.Num() - 1) : 0;
		for (int32 i = 0; i < N; ++i)
		{
			FRole Ro; Ro.Id = M[i]->GetUniqueID();
			if (i < nM) { Ro.Kind = 2; Ro.Site = 0; const FOPSpot& Sp = Nav.MidDef[MidFirst]; Ro.SpotCell = Sp.Cell; Ro.SpotTarget = Sp.Target; }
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
		if (AOPBotController::IsIdleHuman(B)) continue;
		Bots[NumBots++] = B;
		if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) ++Alive;
	}
	if (GS->Round != Round && (GS->Phase == EOPRoundPhase::Buy))
	{
		Round = GS->Round; bRoundPlanned = false;
		FOPNav::Get().ClearLearned(); // what a bot "learned" about the grid lasts one round
	}
	FOPNav& Nav = FOPNav::Get();
	static const bool bIdleTest = FParse::Param(FCommandLine::Get(), TEXT("OPIdleHuman"));
	if (bIdleTest && Team == EOPTeam::Attack && GS->Phase != EOPRoundPhase::Warmup)
	{
		AOPBotController* Low = nullptr;
		for (APlayerState* P : GS->PlayerArray)
			if (AOPPlayerState* OP = Cast<AOPPlayerState>(P)) if (OP->Team == Team)
				if (AOPBotController* B = Cast<AOPBotController>(OP->GetOwningController())) if (!Low || B->GetUniqueID() < Low->GetUniqueID()) Low = B;
		AOPBotController::Idle = Low;
		// he is the one with the bomb, as long as he lives and the round is young
		AOPCharacter* Me = Low ? Cast<AOPCharacter>(Low->GetPawn()) : nullptr;
		if (Me && Me->IsAlive() && !Me->bHasBomb && GS->Phase == EOPRoundPhase::Live && GS->GetTimeLeft() > 98.0)
			for (int32 i = 0; i < NumBots; ++i)
				if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->bHasBomb) { C->bHasBomb = false; Me->bHasBomb = true; }
	}
	if (!bRoundPlanned && Round == GS->Round && Nav.bValid) { const double T0 = FPlatformTime::Seconds(); PlanRound(W, GS, Now); UE_LOG(LogTemp, Display, TEXT("OPBOT planning took %.2f ms"), (FPlatformTime::Seconds() - T0) * 1000.0); }
	if (GS->Phase != EOPRoundPhase::Live && GS->Phase != EOPRoundPhase::Planted) return;
	Watch(W, GS, Now);
	const double Elapsed = 100.0 - GS->GetTimeLeft();
	AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const bool bPlanted = Bomb && Bomb->bPlanted;
	for (int32 i = Intel.Num() - 1; i >= 0; --i) if (Now - Intel[i].Seen > 30.0) Intel.RemoveAt(i);

	if (Team == EOPTeam::Attack)
	{
		if (bPlanted) { AssignBombSpots(Bomb); return; }
		if (Bomb && GS->Phase == EOPRoundPhase::Live) PickTaker(Bomb, Now); else BombTaker = -1;
		if (GS->Phase == EOPRoundPhase::Live && OwnAlive == 1 && EnemyAlive >= 1 && Nav.bValid && !Off(128)) LoneAttack(GS, Bomb, Now);
		if (GS->Phase == EOPRoundPhase::Live && Nav.bValid) CheckClock(GS, Bomb, Now);
		// a man down in the middle split: the numbers are there, go now
		if (Plan == 4 && !bGo && !bRegrouped && Elapsed > 14.0 && EnemyDiedAt > 0 && GoAt > Elapsed) GoAt = Elapsed;
		bool bStaged = true;
		if (!bGo && GS->Phase == EOPRoundPhase::Live && Elapsed >= GoAt && Elapsed < GoAt + 18.0 && Nav.bValid)
		{
			int32 Tot = 0, In = 0;
			for (const FRole& R : Roles)
			{
				if (R.Kind != 0) continue;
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
			if (Plan == 4 && !bRegrouped && Nav.Cross.Num())
			{
				// the lane group holds until the men from the middle can be there at about the same time
				const float MidS = FOPNav::CellsToSeconds(Nav.DistSite[PlanSite][Nav.Cross[0]]);
				LaneWaitUntil = Now + FMath::Clamp(MidS - 4.f, 0.f, 7.f);
			}
			if (Plan == 0 && !bRegrouped)
			{
				// choose the site where we heard less
				int32 C[2] = { 0, 0 }; for (const FIntel& I : Intel) if (I.Site >= 0 && Now - I.Seen < 25.0) C[I.Site] += I.bSound ? 1 : 2;
				CommitSite = C[PlanSite] >= C[1 - PlanSite] + 3 ? 1 - PlanSite : PlanSite; // walking across costs time: only for a clear reason
				int32 Idx = 0, Cnt = 0; for (FRole& R : Roles) if (R.Kind != 1) ++Cnt;
				PlanSite = CommitSite;
				// whoever was listening on the other side needs time to come over
				float Far = 0.f;
				for (int32 i = 0; i < NumBots; ++i)
					if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* Ch = Cast<AOPCharacter>(B->GetPawn())) if (Ch->IsAlive()) { const int32 c = Nav.CellOf(Ch->GetActorLocation()); if (c >= 0 && Nav.DistSite[CommitSite].IsValidIndex(c)) Far = FMath::Max(Far, Nav.DistSite[CommitSite][c]); }
				LaneWaitUntil = Now + FMath::Clamp(FOPNav::CellsToSeconds(Far) - 6.f, 0.f, 8.f);
				for (FRole& R : Roles)
					if (R.Kind != 1) { R.Site = CommitSite; R.Rank = Idx; const int32 nr = Nav.Sites[CommitSite].AtkRoutes.Num(); R.Lane = nr ? FMath::Min(Idx < (Cnt + 1) / 2 ? 0 : 1, nr - 1) : 0; ++Idx; }
			}
		}
		if (bGo && GS->Phase == EOPRoundPhase::Live)
		{
			const int32 Tgt = CommitSite >= 0 ? CommitSite : PlanSite;
			// the lurker comes in once the others have made contact (or it has taken too long)
			if (ContactAt <= 0) for (const FIntel& I : Intel) if (!I.bSound && I.Site == Tgt && I.Avail <= Now && Now - I.Seen < 3.0) { ContactAt = Now; break; }
			if ((ContactAt > 0 && Now - ContactAt > 4.0) || Elapsed > GoAt + 16.0)
				for (FRole& R : Roles)
					if (R.Kind == 1)
					{
						R.Kind = 5; R.Site = Tgt;
						UE_LOG(LogTemp, Display, TEXT("OPBOT lurk join -> site %d at %.0fs (contact=%d)"), Tgt, Elapsed, ContactAt > 0 ? 1 : 0);
						if (FOPBotStats::bOn) FOPBotStats::LurkJoins++;
					}
			Regroup(GS, Now);
		}
	}
	else if (bPlanted && Round == GS->Round)
	{
		bLone = OwnAlive == 1 && EnemyAlive >= 2 && !Off(128);
		if (RetakeSince <= 0)
		{
			RetakeSince = Now; RetakeSite = Bomb->Site >= 0 ? Bomb->Site : 0; bRetakeGo = false; Defuser = -1;
			Nav.DistFrom(Nav.Snap(Nav.CellOf(Bomb->GetActorLocation()), 6), DistBomb);
			if (FOPBotStats::bOn) FOPBotStats::Retakes++;
		}
		AssignBombSpots(Bomb);
		const double Left = Bomb->ExplodeAt - Now;
		if (!bRetakeGo)
		{
			int32 Staged = 0, Al = 0;
			for (int32 i = 0; i < NumBots; ++i)
				if (AOPBotController* B = Bots[i].Get())
					if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive())
					{ ++Al; const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && Nav.DistSite[RetakeSite][c] < 40.f) ++Staged; }
			if ((Staged >= FMath::Min(Al, 3) && Now - RetakeSince > 2.0) || Left < 27.0 || Now - RetakeSince > 14.0) { bRetakeGo = true; }
			// alone against several he plays the clock: in when they are known to be away, else when it is time
			if (bLone) bRetakeGo = EnemiesAway(Bomb->GetActorLocation(), Now) || Left < LoneNeed() + 9.0;
		}
		if (bRetakeGo) PickDefuser(Left);
	}
	if (Team == EOPTeam::Defend && !bPlanted && Nav.bValid && GS->Phase == EOPRoundPhase::Live) Rotate(GS, Now);
}

// with two or more alive the attack has to be on the site EnterLeft seconds before the end: when the bomb's way there leaves no more
// time than that, the call goes out whatever the plan was waiting for
void FOPTeamBrain::CheckClock(AOPGameState* GS, const AOPBomb* Bomb, double Now)
{
	if (bLate || Now < NextLateAt || OwnAlive < 2 || Off(32768)) return;
	NextLateAt = Now + 0.5;
	const FOPNav& Nav = FOPNav::Get();
	const int32 Tgt = CommitSite >= 0 ? CommitSite : PlanSite;
	if (!Nav.DistSite[Tgt].Num()) return;
	float Way = 0.f;   // cells the bomb still has to go; without it the longest way of a bot
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive())
		{
			const int32 c = Nav.CellOf(C->GetActorLocation()); if (c < 0) continue;
			const float Own = Nav.DistSite[Tgt][c];
			if (C->bHasBomb) { Way = Own; break; }
			if (Bomb) { if ((int32)B->GetUniqueID() == BombTaker && DistDrop.IsValidIndex(c) && DropCell >= 0) { Way = DistDrop[c] + Nav.DistSite[Tgt][DropCell]; break; } }
			else if (Own < 1000.f) Way = FMath::Max(Way, Own);
		}
	const float Secs = FOPNav::CellsToSeconds(Way);
	if (GS->GetTimeLeft() > Secs + EnterLeft + 3.f) return;   // 3 s: they do not run in a straight line and look round corners
	bLate = true; bGo = true; PushAt = 0; LaneWaitUntil = 0; BreachCell = -1;
	if (Plan == 0 && CommitSite < 0) { CommitSite = Tgt; for (FRole& R : Roles) if (R.Kind != 1) R.Site = Tgt; }
	int32 Rk = 0; const int32 nr = Nav.Sites[Tgt].AtkRoutes.Num();
	for (FRole& R : Roles) { if (R.Kind == 1 || R.Kind == 3) R.Kind = 5; if (R.Site != Tgt) { R.Site = Tgt; R.Lane = nr ? Rk % nr : 0; } ++Rk; }
	UE_LOG(LogTemp, Display, TEXT("OPBOT clock -> site %d left=%.0fs way=%.0fs alive %d:%d"), Tgt, GS->GetTimeLeft(), Secs, OwnAlive, EnemyAlive);
}

// every living enemy seen lately, and all of them far from here
bool FOPTeamBrain::EnemiesAway(const FVector& Pos, double Now) const
{
	TSet<int32> Far;
	for (const FIntel& I : Intel)
	{
		if (I.Avail > Now || Now - I.Seen > 6.0) continue;
		if (FVector::DistSquared2D(I.Pos, Pos) < 2500.f * 2500.f) return false;
		if (!I.bSound) Far.Add(I.Who);
	}
	return EnemyAlive > 0 && Far.Num() >= EnemyAlive;
}

// seconds the last defender needs to walk to the bomb and defuse it
double FOPTeamBrain::LoneNeed() const
{
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive())
		{
			const int32 c = FOPNav::Get().CellOf(C->GetActorLocation());
			return FOPNav::CellsToSeconds(c >= 0 && DistBomb.IsValidIndex(c) ? DistBomb[c] : 40.f) + OPBotDefuseTime;
		}
	return OPBotDefuseTime;
}

// the last attacker picks his own site: the one with fewer defenders seen there, if the clock still allows it
void FOPTeamBrain::LoneAttack(AOPGameState* GS, const AOPBomb* Bomb, double Now)
{
	if (Now < NextLoneAt) return;
	NextLoneAt = Now + 2.0;
	FOPNav& Nav = FOPNav::Get();
	AOPCharacter* Man = nullptr;
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) Man = C;
	if (!Man || Nav.DistSite[0].Num() == 0 || Nav.DistSite[1].Num() == 0 || (!Man->bHasBomb && !Bomb)) return;
	const int32 Here = Nav.CellOf(Man->GetActorLocation());
	// the walk goes by way of the bomb when it lies somewhere
	const int32 From = Man->bHasBomb ? Here : Nav.Snap(Nav.CellOf(Bomb->GetActorLocation()), 6);
	if (Here < 0 || From < 0) return;
	const float Fetch = Man->bHasBomb || !DistDrop.IsValidIndex(Here) ? 0.f : DistDrop[Here];
	TSet<int32> Seen[2];
	for (const FIntel& I : Intel) if (!I.bSound && I.Site >= 0 && I.Avail <= Now && Now - I.Seen < 25.0) Seen[I.Site].Add(I.Who);
	float Score[2]; bool bCan[2];
	for (int32 s = 0; s < 2; ++s)
	{
		const float D = Fetch + Nav.DistSite[s][From];
		bCan[s] = FOPNav::CellsToSeconds(D) + OPBotPlantTime + 3.f < GS->GetTimeLeft();
		Score[s] = 1.f * Seen[s].Num() + 0.03f * D + (bCan[s] ? 0.f : 100.f);
	}
	const int32 Old = CommitSite >= 0 ? CommitSite : PlanSite;
	const int32 Pick = Score[1 - Old] + 0.8f < Score[Old] ? 1 - Old : Old;
	if (bLone && Pick == Old) return;
	bLone = true; CommitSite = Pick; PlanSite = Pick; bGo = true; PushAt = 0; LaneWaitUntil = 0; BreachCell = -1;
	// the way in whose narrow place is farthest from where somebody was seen
	const TArray<FOPRoute>& Routes = Nav.Sites[Pick].AtkRoutes;
	int32 Lane = 0; float Best = -1.f;
	for (int32 k = 0; k < Routes.Num(); ++k)
	{
		if (Routes[k].Choke < 0) continue;
		float Near = 1e9f;
		for (const FIntel& I : Intel) if (!I.bSound && I.Avail <= Now && Now - I.Seen < 15.0) Near = FMath::Min(Near, (float)FVector::Dist2D(Nav.CellPos(Routes[k].Choke), I.Pos));
		const float V = FMath::Min(Near, 3000.f) - 20.f * Routes[k].Len;
		if (V > Best || Best < 0.f) { Best = V; Lane = k; }
	}
	for (FRole& R : Roles) { R.Kind = 0; R.Site = Pick; R.Rank = 0; R.Lane = Lane; }
	UE_LOG(LogTemp, Display, TEXT("OPBOT clutch attack 1v%d site %d (seen %d/%d) left=%.0fs bomb=%d"), EnemyAlive, Pick, Seen[0].Num(), Seen[1].Num(), GS->GetTimeLeft(), Man->bHasBomb ? 1 : 0);
}

// one defuser: the shortest way to the bomb, kept while he lives and gets there
void FOPTeamBrain::PickDefuser(double Left)
{
	FOPNav& Nav = FOPNav::Get();
	int32 BestId = -1; float Best = 1e9f, CurD = -1.f; bool bCurStuck = false, bCurOnIt = false;
	// a human team mate is defusing: he keeps it, the bots cover
	if (HumanUser())
	{
		if (!bHumanOn) { bHumanOn = true; UE_LOG(LogTemp, Display, TEXT("OPBOT a human defuses: the bots cover")); if (FOPBotStats::bOn) FOPBotStats::HumanDefuses++; }
		Defuser = -1; return;
	}
	bHumanOn = false;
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

static bool IsRifle(const AOPCharacter* C)
{
	const UOPWeaponComponent* W = C ? C->Weapon.Get() : nullptr;
	return W && (W->Primary == EOPWeaponId::QuietRifle || W->Primary == EOPWeaponId::HeavyRifle || W->Primary == EOPWeaponId::Sniper);
}

// the player holding E, when he is a human of this team
APlayerState* FOPTeamBrain::HumanUser() const
{
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get())
		{
			const AOPGameState* GS = B->GetWorld()->GetGameState<AOPGameState>();
			AOPPlayerState* U = GS ? Cast<AOPPlayerState>(GS->UsePlayer) : nullptr;
			return U && U->Team == Team && !Cast<AOPBotController>(U->GetOwningController()) ? U : nullptr;
		}
	return nullptr;
}

// deaths and living counts (the scoreboard every player sees); a death picks the man who goes to trade it
void FOPTeamBrain::Watch(UWorld* W, AOPGameState* GS, double Now)
{
	if (Now < NextWatch) return;
	NextWatch = Now + 0.1;
	TSet<int32> NowAlive; int32 Enemy = 0;
	for (APlayerState* P : GS->PlayerArray)
	{
		AOPPlayerState* OP = Cast<AOPPlayerState>(P); if (!OP) continue;
		AOPCharacter* C = Cast<AOPCharacter>(OP->GetPawn()); if (!C || !C->IsAlive()) continue;
		if (OP->Team == Team) { const int32 Id = C->GetUniqueID(); NowAlive.Add(Id); LastPos.Add(Id, C->GetActorLocation()); }
		else if (OP->Team != EOPTeam::None) ++Enemy;
	}
	if (EnemyAlive > 0 && Enemy < EnemyAlive) EnemyDiedAt = Now;
	EnemyAlive = Enemy;
	for (int32 Id : Living)
	{
		if (NowAlive.Contains(Id)) continue;
		const FVector At = LastPos.FindRef(Id);
		FDeath D; D.Pos = At; D.T = Now; Deaths.Add(D);
		// the nearest free bot goes in behind him
		if (GS->Phase == EOPRoundPhase::Planted && Team == EOPTeam::Attack) continue;
		AOPBotController* Best = nullptr; float BestD = Team == EOPTeam::Attack ? 1600.f : 1200.f;
		for (int32 i = 0; i < NumBots; ++i)
		{
			AOPBotController* B = Bots[i].Get(); AOPCharacter* C = B ? Cast<AOPCharacter>(B->GetPawn()) : nullptr;
			if (!C || !C->IsAlive() || C->bHasBomb || (int32)B->GetUniqueID() == Defuser || Savers.Contains(B->GetUniqueID())) continue;
			const FRole* R = RoleOf(B->GetUniqueID()); if (!R || R->Kind == 1 || R->Kind == 3) continue;
			if (FMath::Abs(C->GetActorLocation().Z - At.Z) > 250.f) continue;
			const float Dd = FVector::Dist2D(C->GetActorLocation(), At);
			if (Dd < BestD) { BestD = Dd; Best = B; }
		}
		static const float Chance[3] = { 0.35f, 0.75f, 0.9f };
		if (!Best || Off(4) || Rnd.FRand() > Chance[FMath::Clamp(Best->GetLevel(), 0, 2)]) continue;
		Trader = Best->GetUniqueID(); TradePos = At; TradeUntil = Now + 3.5; TradeLook = FVector::ZeroVector;
		double Newest = -100;
		for (const FIntel& I : Intel) if (I.Avail <= Now && Now - I.Seen < 6.0 && I.Seen > Newest && FVector::DistSquared2D(I.Pos, At) < 2500.f * 2500.f) { Newest = I.Seen; TradeLook = I.Pos; }
		UE_LOG(LogTemp, Display, TEXT("OPBOT trade team=%d %s goes in after a mate %.0f m away, enemy known=%d"), (int32)Team, *Best->GetName(), BestD / 100.f, Newest > 0 ? 1 : 0);
		if (FOPBotStats::bOn) FOPBotStats::TradeOrders++;
	}
	Living = MoveTemp(NowAlive);
	OwnAlive = Living.Num();
}

// the push ran into a stacked site, or its first man died for nothing: take the other site while the clock allows
void FOPTeamBrain::Regroup(AOPGameState* GS, double Now)
{
	FOPNav& Nav = FOPNav::Get();
	if (bRegroupRolled || Off(16)) return;
	const int32 Tgt = CommitSite >= 0 ? CommitSite : PlanSite, Other = 1 - Tgt;
	TSet<int32> Seen;
	for (const FIntel& I : Intel) if (!I.bSound && I.Site == Tgt && I.Avail <= Now && Now - I.Seen < 10.0) Seen.Add(I.Who);
	const bool bStacked = Seen.Num() >= 3;
	bool bEntry = false;
	for (FDeath& D : Deaths)
	{
		if (D.bJudged || Now - D.T < 4.0) continue;
		D.bJudged = true;
		const int32 c = Nav.CellOf(D.Pos);
		if (c >= 0 && Nav.DistSite[Tgt][c] < 30.f && EnemyDiedAt < D.T - 1.0 && EnemyAlive >= OwnAlive) bEntry = true;
	}
	if ((!bStacked && !bEntry) || OwnAlive < 3) return;
	// only with a bot that carries the bomb, is not on the site yet and can still get to the other one
	AOPCharacter* Carrier = nullptr; int32 Level = 1;
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) { Level = B->GetLevel(); if (C->bHasBomb) Carrier = C; }
	if (!Carrier) return;
	const int32 cc = Nav.CellOf(Carrier->GetActorLocation());
	if (cc < 0 || Nav.SiteId[cc] == Tgt) return;
	if (FOPNav::CellsToSeconds(Nav.DistSite[Other][cc]) + (Off(32768) ? 16.f : EnterLeft) > GS->GetTimeLeft()) return;
	bRegroupRolled = true;
	static const float Chance[3] = { 0.25f, 0.65f, 0.85f };
	if (Rnd.FRand() > Chance[FMath::Clamp(Level, 0, 2)]) return;
	const double Elapsed = 100.0 - GS->GetTimeLeft();
	bRegrouped = true; CommitSite = Other; PlanSite = Other; bGo = false; GoAt = Elapsed + 6.0; ContactAt = 0; LaneWaitUntil = 0; BreachCell = -1;
	int32 Rk = 0; const int32 nr = Nav.Sites[Other].AtkRoutes.Num();
	for (FRole& R : Roles) { R.Kind = 0; R.Site = Other; R.Rank = Rk; R.Lane = nr ? Rk % nr : 0; ++Rk; }
	UE_LOG(LogTemp, Display, TEXT("OPBOT regroup -> site %d (stacked=%d entryDied=%d seen=%d alive %d:%d left=%.0fs)"), Other, bStacked ? 1 : 0, bEntry ? 1 : 0, Seen.Num(), OwnAlive, EnemyAlive, GS->GetTimeLeft());
	if (FOPBotStats::bOn) FOPBotStats::Regroups++;
}

// the dropped bomb goes to the bot with the shortest walk, not to the one that is nearest through a wall
void FOPTeamBrain::PickTaker(const AOPBomb* Bomb, double Now)
{
	FOPNav& Nav = FOPNav::Get();
	const int32 Cell = Nav.Snap(Nav.CellOf(Bomb->GetActorLocation()), 6);
	if (Cell < 0) return;
	if (Cell == DropCell && Now < NextTakerAt) return;
	if (Cell != DropCell || DistDrop.Num() != Nav.N) { DropCell = Cell; Nav.DistFrom(Cell, DistDrop); }
	NextTakerAt = Now + 0.5;
	// the man already on his way keeps the job unless somebody is clearly closer: a taker that changes every half second
	// sends two men back and forth between their orders and nobody gets to the bomb
	float Best = 1e9f, Mine = 1e9f; int32 Near = -1; const int32 Old = BombTaker;
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive() && !B->IsStuck() && !Savers.Contains(B->GetUniqueID()))
		{
			const int32 c = Nav.CellOf(C->GetActorLocation()); const float d = c >= 0 ? DistDrop[c] : 1e8f;
			if ((int32)B->GetUniqueID() == Old) Mine = d;
			if (d < Best) { Best = d; Near = B->GetUniqueID(); }
		}
	BombTaker = Mine < 1e8f && Mine < Best + 8.f ? Old : Near;
}

// every bot gets its own spot that sees the bomb; they also spread round it for a crossfire
void FOPTeamBrain::AssignBombSpots(const AOPBomb* Bomb)
{
	if (bSpotsDone || !Bomb) return;
	bSpotsDone = true;
	FOPNav& Nav = FOPNav::Get();
	const double T0 = FPlatformTime::Seconds();
	const int32 BC = Nav.Snap(Nav.CellOf(Bomb->GetActorLocation()), 6);
	Nav.BombSpots(BC, Bomb->Site >= 0 ? Bomb->Site : 0, BombSpot);
	TSet<int32> Used; TArray<float> Angles; SpotOf.Reset();
	TArray<TPair<float, AOPBotController*>> Near;
	for (int32 i = 0; i < NumBots; ++i)
		if (AOPBotController* B = Bots[i].Get()) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive())
			Near.Emplace((float)FVector::DistSquared2D(C->GetActorLocation(), Bomb->GetActorLocation()), B);
	Near.Sort([](const TPair<float, AOPBotController*>& A, const TPair<float, AOPBotController*>& B) { return A.Key < B.Key; });
	for (const TPair<float, AOPBotController*>& E : Near)
	{
		const int32 Mine = Nav.CellOf(E.Value->GetPawn()->GetActorLocation());
		int32 Best = -1; float BestS = -1e9f, BestA = 0;
		for (int32 k = 0; k < BombSpot.Num(); ++k)
		{
			if (Used.Contains(k)) continue;
			const int32 c = BombSpot[k].Cell;
			const float A = FMath::RadiansToDegrees(FMath::Atan2((float)(c / Nav.W - BC / Nav.W), (float)(c % Nav.W - BC % Nav.W)));
			float Sc = BombSpot[k].Score * 2.f - (Mine >= 0 ? Nav.SpaceDist(Mine, c) * 0.2f : 0.f);
			for (float O : Angles) if (FMath::Abs(FMath::FindDeltaAngleDegrees(A, O)) < 60.f) Sc -= 2.f;
			if (Sc > BestS) { BestS = Sc; Best = k; BestA = A; }
		}
		if (Best < 0) break;
		Used.Add(Best); Angles.Add(BestA); SpotOf.Add(E.Value->GetUniqueID(), Best);
		if (Team == EOPTeam::Attack && FOPBotStats::bOn) FOPBotStats::PostSpotPlants++;
	}
	UE_LOG(LogTemp, Display, TEXT("OPBOT bomb spots team=%d found=%d assigned=%d in %.2f ms"), (int32)Team, BombSpot.Num(), SpotOf.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
}

FOPOrder FOPTeamBrain::HoldBombSpot(AOPBotController* Bot)
{
	FOPOrder O; FOPNav& Nav = FOPNav::Get();
	AOPGameMode* GM = Bot->GetWorld()->GetAuthGameMode<AOPGameMode>(); AOPBomb* Bomb = GM ? GM->GetBomb() : nullptr;
	const int32* I = SpotOf.Find(Bot->GetUniqueID());
	if (I && BombSpot.IsValidIndex(*I))
	{
		const FOPSpot& Sp = BombSpot[*I];
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(Sp.Cell); O.Look = Nav.CellPos(Sp.Target); O.Radius = 70.f; O.bClear = true; O.bQuiet = true; O.Tag = 100 + Sp.Cell;
	}
	else if (Bomb) { O.Kind = EOPOrderKind::Hold; O.Pos = Bomb->GetActorLocation(); O.Radius = 300.f; O.Look = Bomb->GetActorLocation(); }
	return O;
}

// a lost round: get the gun (or at least the skin) out of it
bool FOPTeamBrain::SaveOrder(AOPBotController* Bot, AOPCharacter* Me, const AOPBomb* Bomb, double Now, FOPOrder& O)
{
	FOPNav& Nav = FOPNav::Get();
	AOPGameState* GS = Bot->GetWorld()->GetGameState<AOPGameState>();
	const int32 Id = Bot->GetUniqueID(), MyCell = Nav.CellOf(Me->GetActorLocation());
	const bool bPlanted = Bomb && Bomb->bPlanted;
	auto Go = [&](int32 Cell, const FVector& From) { O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(Cell); O.Look = From; O.Radius = 120.f; O.bSave = true; O.Tag = 1600 + Cell; return true; };
	if (const TPair<int32, FVector>* Saved = Savers.Find(Id))
		return Go(Saved->Key, Saved->Value);
	if (MyCell < 0 || Nav.DistSite[0].Num() == 0 || Nav.DistSite[1].Num() == 0 || (GS->Phase != EOPRoundPhase::Live && !bPlanted)) return false;

	bool bHumanMate = false, bHumanCarries = false; const AOPCharacter* Carrier = nullptr;
	for (APlayerState* P : GS->PlayerArray)
		if (AOPPlayerState* OP = Cast<AOPPlayerState>(P)) if (OP->Team == Team)
			if (AOPCharacter* C = Cast<AOPCharacter>(OP->GetPawn())) if (C->IsAlive())
			{
				const bool bMan = !Cast<AOPBotController>(C->GetController()) || AOPBotController::IsIdleHuman(C->GetController());
				if (bMan) bHumanMate = true;
				if (C->bHasBomb) { Carrier = C; bHumanCarries = bMan; }
			}
	const int32 Level = Bot->GetLevel();
	const bool bRifle = IsRifle(Me);
	const TCHAR* Why = nullptr; int32 Threat = -1; float MinDist = 1800.f;

	if (bPlanted)
	{
		const double Left = Bomb->ExplodeAt - Now;
		Threat = Nav.Snap(Nav.CellOf(Bomb->GetActorLocation()), 6);
		if (Team == EOPTeam::Defend)
		{
			AOPPlayerState* U = Cast<AOPPlayerState>(GS->UsePlayer);
			const bool bDefusing = U && U->Team == Team;
			bool bCanMake = bDefusing && (1.f - GS->UseProgress) * OPBotDefuseTime <= Left;
			for (APlayerState* P : GS->PlayerArray)
				if (AOPPlayerState* OP = Cast<AOPPlayerState>(P)) if (OP->Team == Team)
					if (AOPCharacter* C = Cast<AOPCharacter>(OP->GetPawn())) if (C->IsAlive())
					{ const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && DistBomb.IsValidIndex(c) && FOPNav::CellsToSeconds(DistBomb[c]) + OPBotDefuseTime <= Left + 0.5) bCanMake = true; }
			if (!bCanMake) Why = TEXT("no time to defuse");
			else if (bRifle && Level > 0 && !bHumanMate && !bDefusing && OwnAlive <= 2 && EnemyAlive - OwnAlive >= 2) Why = TEXT("outnumbered");
		}
		else if (Left < 5.5 && !GS->UsePlayer && FVector::Dist(Me->GetActorLocation(), Bomb->GetActorLocation()) < 1400.f) Why = TEXT("blast");
	}
	else if (bRifle)
	{
		const double Left = GS->GetTimeLeft();
		Threat = Nav.DistSite[0][MyCell] <= Nav.DistSite[1][MyCell] ? Nav.Sites[0].CenterCell : Nav.Sites[1].CenterCell;
		MinDist = 2800.f;
		if (Team == EOPTeam::Attack)
		{
			// cells still to walk before planting can start (the distances are to the site centres)
			auto ToPlant = [&](int32 c) { return Nav.SiteId[c] >= 0 ? 0.f : FMath::Max(0.f, FMath::Min(Nav.DistSite[0][c], Nav.DistSite[1][c]) - 9.f); };
			float Need = 0.f;
			if (Carrier) { const int32 c = Nav.CellOf(Carrier->GetActorLocation()); if (c >= 0 && !GS->UsePlayer) Need = FOPNav::CellsToSeconds(ToPlant(c)) + OPBotPlantTime; }
			else if (DropCell >= 0 && DistDrop.IsValidIndex(MyCell)) Need = FOPNav::CellsToSeconds(DistDrop[MyCell] + ToPlant(DropCell)) + OPBotPlantTime;
			// with the bomb on a human the bots play on: he may still walk in, and hiding next to him looks broken
			if (Need > Left + 0.5 && (!bHumanCarries || Off(64))) Why = TEXT("no time to plant");
			else if (Level > 0 && !bHumanMate && ((OwnAlive == 1 && EnemyAlive >= 3 && Left < 30.0) || (OwnAlive == 2 && EnemyAlive >= 4 && Left < 22.0) || (OwnAlive == 1 && EnemyAlive >= 4 && Left < 45.0)))
			{
				const int32 cc = Carrier ? Nav.CellOf(Carrier->GetActorLocation()) : -1;
				if (cc < 0 || ToPlant(cc) > 8.f) Why = TEXT("outnumbered"); // with the plant within reach they try it
			}
		}
		else if (Level > 0 && !bHumanMate && OwnAlive == 1 && EnemyAlive >= 4 && Left < 45.0) Why = TEXT("outnumbered");
	}
	if (!Why || Threat < 0 || Off(32)) return false;
	const int32 Cell = Nav.HideCell(MyCell, Threat, MinDist);
	if (Cell < 0) return false;
	Savers.Add(Id, TPair<int32, FVector>(Cell, Nav.CellPos(Threat)));
	const bool bBlast = bPlanted && (!bRifle || Team == EOPTeam::Attack);
	UE_LOG(LogTemp, Display, TEXT("OPBOT save team=%d %s: %s rifle=%d alive %d:%d left=%.0fs from %.0f m to %.0f m"), (int32)Team, *Bot->GetName(), Why, bRifle ? 1 : 0, OwnAlive, EnemyAlive, bPlanted ? Bomb->ExplodeAt - Now : GS->GetTimeLeft(),
		FVector::Dist2D(Me->GetActorLocation(), Nav.CellPos(Threat)) / 100.f, FVector::Dist2D(Nav.CellPos(Cell), Nav.CellPos(Threat)) / 100.f);
	if (FOPBotStats::bOn) { if (bBlast) FOPBotStats::BlastLeaves++; else FOPBotStats::Saves++; }
	return Go(Cell, Nav.CellPos(Threat));
}

bool FOPTeamBrain::TradeOrder(AOPBotController* Bot, AOPCharacter* Me, double Now, FOPOrder& O)
{
	if ((int32)Bot->GetUniqueID() != Trader || Now >= TradeUntil || Me->bHasBomb) return false;
	O.Kind = EOPOrderKind::Move; O.Pos = TradePos; O.Look = TradeLook; O.Radius = 220.f; O.Tag = 1700;
	return true;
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
		const bool bStrong = bBomb[s] || Seen[s] >= 2 || (!Off(4096) && Seen[s] >= 1 && Heard[s] >= 1);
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
		if (!Pick && bStrong && (bBomb[s] || Seen[s] >= 2 || !Off(4096)) && !bOtherBusy && (AtOther >= 2 || bAllIn)) Pick = Side;
		if (!Pick) continue;

		const TArray<FOPSpot>& Sp = Nav.Sites[s].DefSpots;
		for (const FOPSpot& S2 : Sp)
		{
			bool bTaken = false; for (const FRole& R : Roles) if (&R != Pick && R.Site == s && R.Kind != 2 && R.SpotCell == S2.Cell) bTaken = true;
			if (bTaken) continue;
			UE_LOG(LogTemp, Display, TEXT("OPBOT rotate %s -> site %d (seen=%d heard=%d bomb=%d want=%d have=%d other=%d)"), Pick->Kind == 2 ? TEXT("mid") : TEXT("site"), s, Seen[s], Heard[s], bBomb[s] ? 1 : 0, Want, Have, AtOther);
			Pick->Site = s; Pick->Kind = 0; Pick->FallCell = -1; Pick->SpotCell = S2.Cell; Pick->SpotTarget = S2.Target; Pick->MovedAt = Now;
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

	if (SaveOrder(Bot, Me, Bomb, Now, O)) return O;
	if (bPlanted)
	{
		// someone is defusing: whoever cannot see the bomb goes to where he can, whoever can keeps his eyes on it
		const FVector BL = Bomb->GetActorLocation();
		if (GS->UsePlayer) DefuseUntil = Now + 2.0;
		if (Now < DefuseUntil && FVector::Dist2D(My, BL) < 3500.f)
		{
			const int32 BC = Nav.Snap(Nav.CellOf(BL), 6);
			if (!bDefuseSeen) { bDefuseSeen = true; UE_LOG(LogTemp, Display, TEXT("OPBOT defuse heard: attackers turn on the bomb")); if (FOPBotStats::bOn) FOPBotStats::DefuseResponses++; }
			const bool bSee = MyCell >= 0 && BC >= 0 && Nav.GridLOS(MyCell, BC);
			O.Kind = bSee ? EOPOrderKind::Hold : EOPOrderKind::Move; O.Pos = bSee ? My : BL; O.Look = BL; O.Radius = bSee ? 5000.f : 200.f; O.Tag = 1500;
			return O;
		}
		bDefuseSeen = false;
		return HoldBombSpot(Bot);
	}
	// dropped bomb: the attacker with the shortest walk takes it
	if (Bomb && !Me->bHasBomb && GS->Phase == EOPRoundPhase::Live && Id == BombTaker)
	{ O.Kind = EOPOrderKind::Pick; O.Pos = Bomb->GetActorLocation(); O.Radius = 40.f; O.bQuiet = Left > 30.0; O.Tag = 7; return O; }
	if (GS->Phase == EOPRoundPhase::Live && TradeOrder(Bot, Me, Now, O)) return O;
	const FOPSiteNav& S = Nav.Sites[Site];
	if (S.AtkRoutes.Num() == 0) return O;
	const int32 Lane = FMath::Clamp(R.Lane, 0, S.AtkRoutes.Num() - 1);
	const bool bViaMid = R.Kind == 2 && S.MidRoute.Cells.Num() > 0;
	const FOPRoute& Rt = bViaMid ? S.MidRoute : S.AtkRoutes[Lane];
	const int32 ChokeIdx = FMath::Max(0, Rt.Cells.Find(Rt.Choke));
	const int32 StageCell = Rt.Cells[FMath::Max(0, ChokeIdx - 9)];
	const bool bInSite = MyCell >= 0 && Nav.SiteId[MyCell] == Site;
	const float ToSite = MyCell >= 0 ? Nav.DistSite[Site][MyCell] : 99.f;
	const double Need = FOPNav::CellsToSeconds(ToSite) + 3.5 + 9.0;
	const bool bPressure = Left <= Need;
	// the clock of the team, or this man's own longer way
	const bool bHurry = bPressure || bLate || (!Off(32768) && OwnAlive >= 2 && Left <= FOPNav::CellsToSeconds(ToSite) + EnterLeft);
	const double Elapsed = 100.0 - Left;

	// breach: shoot or blast the wall, then go through the gap
	if (bBreakNow)
	{
		O.Kind = EOPOrderKind::Breach; O.Pos = Nav.CellPos(BreachFrom); O.Look = Nav.CellPos(BreachCell) + FVector(0, 0, 120); O.Radius = 60.f; O.Tag = 300; return O;
	}

	// mid control: take the middle and hold it until the call
	if (R.Kind == 2 && !bGo && !bHurry && !Me->bHasBomb && R.SpotCell >= 0)
	{
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(R.SpotCell); O.Look = LookPoint(Nav, R.SpotTarget); O.Radius = 70.f; O.bClear = true; O.bQuiet = true; O.Tag = 1400 + R.SpotCell; return O;
	}
	// lurker waits on the other site until the team calls him in (Update)
	if (R.Kind == 1 && !Me->bHasBomb && !bHurry)
	{
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(StageCell); O.Look = LookPoint(Nav, Rt.Choke); O.Radius = 80.f; O.bClear = true; O.bQuiet = true; O.QuietDist = 1600.f; O.Tag = 200 + StageCell; return O;
	}

	if (!bGo && !bHurry)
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
			int32 Near = 0; float NearD = 1e9f;
			for (int32 k = 0; k < S.PlantSpots.Num(); ++k) { const float D = FVector::DistSquared2D(My, Nav.CellPos(S.PlantSpots[k].Cell)); if (D < NearD) { NearD = D; Near = k; } }
			const FOPSpot& Pl = S.PlantSpots[(Near + Fails) % S.PlantSpots.Num()];
			const bool bHere = bInSite && Fails >= 2;
			// with a mate already on the site a shorter quiet is enough
			int32 Covered = 0;
			for (int32 i = 0; i < NumBots; ++i)
				if (AOPBotController* B = Bots[i].Get()) if (B != Bot) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) { const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && Nav.SiteId[c] == Site) ++Covered; }
			if (bPressure || Now - Bot->LastEnemySeen > (Covered >= 2 || (bLate && Covered) ? 0.3 : (Covered ? 0.7 : 1.6)))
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
	if (bLone && Left > Need + 10.0) { O.bClear = true; O.bQuiet = true; } // the last man does not rush in
	O.Look = LookPoint(Nav, Rt.Choke);
	// utility at the stage
	const FOPLevel& Lv = OPLevel(Bot->GetLevel());
	UOPWeaponComponent* Wc = Me->Weapon;
	if (Wc && !bHurry && bGo && FVector::Dist2D(My, Nav.CellPos(Rt.Entry)) > 700.f && FVector::Dist2D(My, Nav.CellPos(Rt.Entry)) < 2600.f)
	{
		if (Wc->Smokes > 0 && !bLaneSmoked[Site][Lane] && Bot->Rnd_Util(Lv.UtilChance))
		{ O.ThrowItem = 1; O.ThrowAim = Nav.CellPos(Rt.Entry) + FVector(0, 0, 100); O.ThrowLane = Lane; O.ThrowSite = Site; }
		else if (Wc->Flashes > 0 && !bFlashed[Site][Lane] && Bot->Rnd_Util(Lv.UtilChance))
		{ O.ThrowItem = 2; O.ThrowAim = Nav.CellPos(Rt.Entry) + FVector(0, 0, 180); O.ThrowLane = Lane; O.ThrowSite = Site; }
	}
	// where to wait: the nearest cell behind the narrow place that looks into it, not wherever the call reached him
	auto WaitHere = [&](int32 Tag)
	{
		O.Kind = EOPOrderKind::Hold; O.Pos = My; O.Radius = 5000.f; O.Look = LookPoint(Nav, Rt.Choke); O.Tag = Tag;
		if (Off(65536) || MyCell < 0 || Rt.Choke < 0 || Nav.GridLOS(MyCell, Rt.Choke)) return;
		int32 Best = -1; float BestD = Tag == 800 ? 40.f : 12.f;
		for (int32 k = FMath::Max(0, ChokeIdx - 14); k < ChokeIdx - 2; ++k)
			if (Nav.GridLOS(Rt.Cells[k], Rt.Choke)) { const float D = FMath::Abs(Nav.DistSite[Site][Rt.Cells[k]] - ToSite); if (D < BestD) { BestD = D; Best = Rt.Cells[k]; } }
		if (Best >= 0) { O.Pos = Nav.CellPos(Best); O.Radius = 90.f + 25.f * R.Rank; O.bClear = true; return; }
		// none in reach: he stops where he is and watches the farthest point of the way ahead that he can see
		for (int32 k = Rt.Cells.Num() - 1; k >= 0; --k)
			if (Nav.DistSite[Site][Rt.Cells[k]] < ToSite - 4.f && Nav.GridLOS(MyCell, Rt.Cells[k])) { O.Look = Nav.CellPos(Rt.Cells[k]); return; }
	};
	// wait for the throw to land; in a split the lane group also waits for the men coming through the middle
	if (O.ThrowItem == 0 && (Now < PushAt || (R.Kind == 0 && Now < LaneWaitUntil)) && !bHurry && ToSite > 14.f)
	{ WaitHere(800); return O; }
	// keep together and go in as one group (the lurker coming in is on his own way): whoever is well ahead of the
	// last man of the push waits for him, until somebody is on the site or the team has waited long enough
	if (!bHurry && R.Kind != 5)
	{
		float LastD = ToSite; bool bSomeoneIn = false;
		for (int32 i = 0; i < NumBots; ++i)
			if (AOPBotController* B = Bots[i].Get()) if (B != Bot)
			{
				const FRole* Ro = RoleOf(B->GetUniqueID());
				AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn());
				if (!Ro || (Ro->Kind != 0 && Ro->Kind != 2) || !C || !C->IsAlive() || Ro->Site != R.Site || Savers.Contains(B->GetUniqueID())) continue;
				const int32 c = Nav.CellOf(C->GetActorLocation()); if (c < 0) continue;
				if (Nav.SiteId[c] == Site) { bSomeoneIn = true; continue; }
				const float d = Nav.DistSite[Site][c];
				if (d < ToSite + 35.f) LastD = FMath::Max(LastD, d); // a man far behind (fighting, sent elsewhere) is not waited for
			}
		const bool bAhead = !bSomeoneIn && ToSite > 12.f && LastD - ToSite > 6.f && GroupWait < 7.0;
		if (bAhead && Now - GroupTick > 0.1) { GroupWait += FMath::Min(Now - GroupTick, 0.25); GroupTick = Now; } // one clock for the whole team
		const bool bTurn = Now < PushAt + 0.15 * R.Rank;
		if (bAhead || bTurn) WaitHere(801);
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
	if (SaveOrder(Bot, Me, Bomb, Now, O)) return O;
	if (!bPlanted && GS->Phase == EOPRoundPhase::Live && OwnAlive > 1 && TradeOrder(Bot, Me, Now, O)) return O;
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
				for (APlayerState* P : GS->PlayerArray) // humans count as cover too
					if (AOPPlayerState* OP = Cast<AOPPlayerState>(P)) if (OP->Team == Team && OP != Bot->PlayerState) if (AOPCharacter* C = Cast<AOPCharacter>(OP->GetPawn())) if (C->IsAlive()) { const int32 c = Nav.CellOf(C->GetActorLocation()); if (c >= 0 && MyCell >= 0 && Nav.DistSite[RetakeSite][c] + 4.f < Nav.DistSite[RetakeSite][MyCell]) bCoverAhead = true; }
			if (Alive <= 1) bCoverAhead = true;
			O.Kind = bCoverAhead ? EOPOrderKind::Defuse : EOPOrderKind::Hold; O.Pos = bCoverAhead ? BP : My; O.Radius = 90.f; O.Look = BP; O.Tag = 1000; // never quiet: the clock runs
			if (!bCoverAhead) O.Radius = 5000.f;
			return O;
		}
		// retake together: each to a spot that sees the bomb, with a smoke and a flash on the way in
		const int32* Mine = SpotOf.Find(Id);
		if (Mine && BombSpot.IsValidIndex(*Mine))
		{
			const FOPSpot& Sp = BombSpot[*Mine];
			O.Kind = EOPOrderKind::Move; O.Pos = Nav.CellPos(Sp.Cell); O.Look = BP; O.Radius = 110.f; O.Tag = 1100 + Sp.Cell;
			UOPWeaponComponent* Wc = Me->Weapon;
			const float D = MyCell >= 0 ? Nav.DistSite[RetakeSite][MyCell] : 99.f;
			if (Wc && D < 28.f && D > 12.f)
			{
				const float P = OPLevel(Bot->GetLevel()).UtilChance;
				if (Wc->Smokes > 0 && !bLaneSmoked[1][3] && Bot->Rnd_Util(P))
				{ O.ThrowItem = 1; O.ThrowAim = Nav.CellPos(Sp.Cell) + FVector(0, 0, 100); O.ThrowLane = 3; O.ThrowSite = 1; } // slot [1][3]: one retake smoke per round
				else if (Wc->Flashes > 0 && !bFlashed[0][3] && Bot->Rnd_Util(P))
				{ O.ThrowItem = 2; O.ThrowAim = BP + FVector(0, 0, 220); O.ThrowLane = 3; O.ThrowSite = 0; }                      // slot [0][3]: one retake flash
			}
			// the others wait a moment for it to land
			if (O.ThrowItem == 0 && Now < PushAt && Bomb->ExplodeAt - Now > 18.0 && D > 12.f) { O.Kind = EOPOrderKind::Hold; O.Pos = My; O.Radius = 5000.f; O.Tag = 802; }
		}
		else { O.Kind = EOPOrderKind::Move; O.Pos = BP; O.Radius = 300.f; }
		return O;
	}
	// holding the assigned angle
	if (R.SpotCell >= 0)
	{
		if (!bPlanted && R.FallCell < 0 && R.Kind != 2 && GS->Phase == EOPRoundPhase::Live && OwnAlive > 1 && !Off(8192)) FallBack(Id, R.Site, Now);
		O.Kind = EOPOrderKind::Hold; O.Pos = Nav.CellPos(R.SpotCell); O.Look = LookPoint(Nav, R.SpotTarget); O.Radius = 60.f; O.bClear = true; O.bQuiet = true; O.Tag = 1200 + R.SpotCell;
		if (R.FallCell >= 0) { O.Pos = Nav.CellPos(R.FallCell); O.bClear = false; O.bQuiet = false; O.Tag = 1400 + R.FallCell; }
		if (R.MovedAt > 0 && FVector::Dist2D(My, O.Pos) > 900.f) { O.bClear = false; O.bQuiet = false; } // on a rotation: run
		// a push is coming at this site (two seen there, or the bomb): smoke off the way it comes, once per round and lane
		UOPWeaponComponent* Wc = Me->Weapon;
		if (GS->Phase == EOPRoundPhase::Live && Wc && Wc->Smokes > 0 && R.Kind != 2)
		{
			int32 Men = 0; TSet<int32> Who; bool bBombSeen = false; const FIntel* Last = nullptr;
			for (const FIntel& I : Intel)
				if (!I.bSound && I.Site == R.Site && I.Avail <= Now && Now - I.Seen < 4.0)
				{
					if (!Who.Contains(I.Who)) { Who.Add(I.Who); ++Men; }
					bBombSeen |= I.bCarrier;
					if (!Last || I.Seen > Last->Seen) Last = &I;
				}
			const TArray<FOPRoute>& Routes = Nav.Sites[R.Site].AtkRoutes;
			if (Last && (Men >= 2 || bBombSeen))
			{
				int32 Lane = -1; float Best = 1e18f;
				for (int32 k = 0; k < FMath::Min(3, Routes.Num()); ++k)
					if (Routes[k].Choke >= 0) { const float d = FVector::DistSquared2D(Nav.CellPos(Routes[k].Choke), Last->Pos); if (d < Best) { Best = d; Lane = k; } }
				if (Lane >= 0 && !bLaneSmoked[R.Site][Lane] && Bot->Rnd_Util(OPLevel(Bot->GetLevel()).UtilChance))
				{ O.ThrowItem = 1; O.ThrowAim = Nav.CellPos(Routes[Lane].Choke) + FVector(0, 0, 100); O.ThrowLane = Lane; O.ThrowSite = R.Site; }
			}
		}
		return O;
	}
	O.Kind = EOPOrderKind::Hold; O.Pos = Nav.Sites[R.Site].Center; O.Radius = 400.f; O.Tag = 1300;
	return O;
}

// more attackers seen at his site than bots holding it: he steps back to the site spot farthest from them
void FOPTeamBrain::FallBack(int32 Id, int32 Site, double Now)
{
	FOPNav& Nav = FOPNav::Get();
	TSet<int32> Who; const FIntel* Last = nullptr;
	for (const FIntel& I : Intel)
		if (!I.bSound && I.Site == Site && I.Avail <= Now && Now - I.Seen < 4.0) { Who.Add(I.Who); if (!Last || I.Seen > Last->Seen) Last = &I; }
	if (Who.Num() < 2) return;
	int32 Holding = 0; FRole* Me = nullptr;
	for (FRole& R : Roles)
	{
		if (R.Id == Id) Me = &R;
		if (R.Kind != 2 && R.Site == Site)
			for (int32 i = 0; i < NumBots; ++i)
				if (AOPBotController* B = Bots[i].Get()) if ((int32)B->GetUniqueID() == R.Id) if (AOPCharacter* C = Cast<AOPCharacter>(B->GetPawn())) if (C->IsAlive()) ++Holding;
	}
	if (!Me || Holding >= Who.Num() || Holding >= OwnAlive) return; // nobody else to wait for
	int32 Best = -1; float BestD = FVector::DistSquared2D(Nav.CellPos(Me->SpotCell), Last->Pos);
	for (const FOPSpot& S : Nav.Sites[Site].DefSpots)
	{
		bool bTaken = false; for (const FRole& R : Roles) if (&R != Me && R.Site == Site && (R.SpotCell == S.Cell || R.FallCell == S.Cell)) bTaken = true;
		const float D = FVector::DistSquared2D(Nav.CellPos(S.Cell), Last->Pos);
		if (!bTaken && D > BestD) { BestD = D; Best = S.Cell; }
	}
	Me->FallCell = Best >= 0 ? Best : Me->SpotCell;
	if (Best >= 0) UE_LOG(LogTemp, Display, TEXT("OPBOT fall back site %d holding=%d against=%d"), Site, Holding, Who.Num());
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

int32 FOPBotStats::MidPlans = 0, FOPBotStats::TradeOrders = 0, FOPBotStats::Regroups = 0, FOPBotStats::LurkJoins = 0, FOPBotStats::Saves = 0, FOPBotStats::BlastLeaves = 0, FOPBotStats::DefuseResponses = 0, FOPBotStats::RetakeSmokes = 0, FOPBotStats::RetakeFlashes = 0, FOPBotStats::GiveWays = 0, FOPBotStats::HeldFire = 0, FOPBotStats::HumanDefuses = 0, FOPBotStats::PostSpotPlants = 0;
int32 FOPBotStats::Trades = 0, FOPBotStats::AllKills = 0, FOPBotStats::RiflesSaved = 0, FOPBotStats::BombDrops = 0, FOPBotStats::BombPicks = 0; double FOPBotStats::BombPickSum = 0, FOPBotStats::BombDropAt = -1;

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

// where the nearest mate stood when a man went down: is a trade possible from there at all
static void LogDeath(AOPCharacter* V, AOPCharacter* K, double Now)
{
	AOPCharacter* Near = nullptr; float Best = 1e9f; int32 Mates = 0, Seeing = 0;
	for (TActorIterator<AOPCharacter> It(V->GetWorld()); It; ++It)
	{
		AOPCharacter* C = *It;
		if (C == V || !C->IsAlive() || C->GetTeam() != V->GetTeam()) continue;
		++Mates;
		if (AOPSmoke::HasLineOfSight(V->GetWorld(), C->GetEye(), K->GetEye())) ++Seeing;
		const float D = FVector::Dist2D(C->GetActorLocation(), V->GetActorLocation());
		if (D < Best) { Best = D; Near = C; }
	}
	float Ang = -1.f; int32 Los = 0, Fight = 0;
	if (Near)
	{
		Los = AOPSmoke::HasLineOfSight(V->GetWorld(), Near->GetEye(), K->GetEye()) ? 1 : 0;
		Ang = FMath::Abs(FMath::FindDeltaAngleDegrees(Near->GetViewRotation().Yaw, (K->GetActorLocation() - Near->GetActorLocation()).Rotation().Yaw));
		if (AOPBotController* B = Cast<AOPBotController>(Near->GetController())) Fight = B->IsFighting() ? 1 : 0;
	}
	UE_LOG(LogTemp, Display, TEXT("OPDEATH t=%.2f v=%u k=%u vt=%d mates=%d seeing=%d d=%.0f los=%d ang=%.0f fight=%d dk=%.0f"), Now, V->GetUniqueID(), K->GetUniqueID(), (int32)V->GetTeam(), Mates, Seeing, Near ? Best / 100.f : -1.f, Los, Ang, Fight, FVector::Dist2D(V->GetActorLocation(), K->GetActorLocation()) / 100.f);
}

void FOPBotStats::OnKill(AOPCharacter* Victim, AController* Killer, EOPWeaponId Id, bool bHead)
{
	if (!bOn) return;
	if (Id < EOPWeaponId::MAX) ++Kills[(int32)Id];
	if (bHead) ++Heads;
	// a trade: the man who died now had killed a mate of the killer no longer than 5 s ago
	{
		struct FDeath { int32 Killer, VictimTeam; double T; }; static TArray<FDeath> Recent;
		const double Now = Victim->GetWorld()->GetTimeSeconds();
		Recent.RemoveAll([Now](const FDeath& D) { return Now - D.T > 5.0 || D.T > Now + 1.0; });
		AOPCharacter* KC = Killer ? Cast<AOPCharacter>(Killer->GetPawn()) : nullptr;
		if (KC && KC != Victim)
		{
			++AllKills;
			for (const FDeath& D : Recent) if (D.Killer == (int32)Victim->GetUniqueID() && D.VictimTeam == (int32)KC->GetTeam()) { ++Trades; break; }
			Recent.Add({ (int32)KC->GetUniqueID(), (int32)Victim->GetTeam(), Now });
		}
		if (KC && KC != Victim) LogDeath(Victim, KC, Now);
		if (Victim->bHasBomb) { ++BombDrops; BombDropAt = Now; }
	}
	if (Killer && Cast<AOPBotController>(Killer)) ++KillsByLevel[FMath::Clamp(LevelOf(Killer), 0, 2)];
}
void FOPBotStats::OnShot(AOPCharacter* Shooter) { if (bOn && Shooter) if (AController* C = Shooter->GetController()) ++Shots[FMath::Clamp(LevelOf(C), 0, 2)]; }
void FOPBotStats::OnHit(AController* From, float) { if (bOn && From) ++Hits[FMath::Clamp(LevelOf(From), 0, 2)]; }

// what a round looked like, for the reasons of rounds without a plant and for how the entry was made
struct FOPRoundDiag
{
	double Next = 0, EntryAt = -1, Dropped = 0, LoneFrom = -1, BombOnSite = -1, OnSiteQuiet = 0; int32 At35 = -1, On35 = 0; bool bIdleBomb = false; int32 EntryMen = 0, EntryAlive = 0, MaxOn = 0; bool bEntryDone = false;
	void Sample(AOPGameState* GS, double Now, double Start)
	{
		if (Now < Next) return;
		Next = Now + 0.25;
		const FOPNav& Nav = FOPNav::Get(); if (!Nav.bValid || !Nav.DistSite[0].Num()) return;
		int32 Alive = 0, On = 0, Near[2] = { 0, 0 }, FirstSite = -1; bool bCarrier = false;
		for (APlayerState* P : GS->PlayerArray)
			if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team == EOPTeam::Attack)
				if (AOPCharacter* C = Cast<AOPCharacter>(O->GetPawn())) if (C->IsAlive())
				{
					++Alive; if (C->bHasBomb) bCarrier = true;
					const int32 c = Nav.CellOf(C->GetActorLocation()); if (c < 0) continue;
					if (Nav.SiteId[c] >= 0) { ++On; if (FirstSite < 0) FirstSite = Nav.SiteId[c]; }
					for (int32 s = 0; s < 2; ++s) if (Nav.DistSite[s][c] < 22.f) ++Near[s];
				}
		MaxOn = FMath::Max(MaxOn, On);
		if (!bCarrier && Alive > 0) Dropped += 0.25;
		if (At35 < 0 && GS->GetTimeLeft() <= EnterLeft) { At35 = Alive; On35 = On; }
		for (APlayerState* P : GS->PlayerArray)
			if (AOPCharacter* C = P ? Cast<AOPCharacter>(P->GetPawn()) : nullptr) if (C->IsAlive() && C->bHasBomb)
			{
				bIdleBomb = AOPBotController::IsIdleHuman(C->GetController());
				const int32 c = Nav.CellOf(C->GetActorLocation());
				if (c >= 0 && Nav.SiteId[c] >= 0) { if (BombOnSite < 0) BombOnSite = Now - Start; if (!C->bUsing) OnSiteQuiet += 0.25; }
			}
		if (Alive == 1 && LoneFrom < 0) LoneFrom = Now - Start;
		if (FirstSite >= 0 && EntryAt < 0) { EntryAt = Now; EntrySite = FirstSite; }
		// how many are there with him three seconds after the first man set foot on the site
		if (EntryAt >= 0 && !bEntryDone && Now - EntryAt >= 3.0) { bEntryDone = true; EntryMen = Near[EntrySite]; EntryAlive = Alive; }
	}
	int32 EntrySite = 0;
	// ways: the area an attacker came from when he set foot on a site, and the areas each side walked through
	TMap<TWeakObjectPtr<AOPCharacter>, FName> From; TMap<FName, int32> Ways; TSet<FName> Seen[2]; FString First; double PlantAt = -1; int32 PlantSite = -1; double NextWay = 0;
	void SampleWays(AOPMap* Map, AOPGameState* GS, double Now)
	{
		if (!Map || Now < NextWay) return;
		NextWay = Now + 0.1;
		for (APlayerState* P : GS->PlayerArray)
			if (AOPPlayerState* O = Cast<AOPPlayerState>(P))
				if (AOPCharacter* C = Cast<AOPCharacter>(O->GetPawn())) if (C->IsAlive())
				{
					const FName Ar = Map->AreaKey(C->GetActorLocation()); const bool bAtk = O->Team == EOPTeam::Attack;
					Seen[bAtk ? 0 : 1].Add(Ar);
					if (!bAtk) continue;
					const bool bOn = Map->GetBombsite(C->GetActorLocation()) >= 0;
					FName& F = From.FindOrAdd(C);
					if (!bOn) F = Ar;
					else if (F != NAME_None) { Ways.FindOrAdd(F)++; if (First.IsEmpty()) First = F.ToString(); F = NAME_None; }
				}
	}
	void Print(double Now, double Start, bool bAtk, int32 PlanSite) const
	{
		FString S; for (const auto& K : Ways) S += FString::Printf(TEXT(" %s=%d"), *K.Key.ToString(), K.Value);
		FString N; for (const TCHAR* A : { TEXT("schodki"), TEXT("przesmyk"), TEXT("warsztat"), TEXT("taras") }) for (int32 t = 0; t < 2; ++t) if (Seen[t].Contains(FName(A))) N += FString::Printf(TEXT(" %s:%s"), t ? TEXT("def") : TEXT("atk"), A);
		UE_LOG(LogTemp, Display, TEXT("OPWAY win=%d plan=%d entry=%s first=%s plant=%s plantAt=%.1f len=%.1f ways:%s | new:%s"), bAtk ? 1 : 0, PlanSite, EntryAt < 0 ? TEXT("-") : (EntrySite ? TEXT("B") : TEXT("A")), First.IsEmpty() ? TEXT("-") : *First,
			PlantSite < 0 ? TEXT("-") : (PlantSite ? TEXT("B") : TEXT("A")), PlantAt, Now - Start, *S, *N);
	}
};
static FOPRoundDiag GDiag;
static int32 GStand[(int32)EOPStand::MAX] = {}; static double GStandSecs[(int32)EOPStand::MAX] = {};
void OPCountStand(EOPStand Why, bool bNew, double Secs) { if (!FOPBotStats::bOn) return; if (bNew) ++GStand[(int32)Why]; GStandSecs[(int32)Why] += Secs; }

void FOPBotStats::Tick(UWorld* W, AOPGameState* GS, double Now)
{
	if (!bOn || !GS) return;
	if (GS->Phase == EOPRoundPhase::Live) GDiag.Sample(GS, Now, RoundStart);
	if (GS->Phase == EOPRoundPhase::Live || GS->Phase == EOPRoundPhase::Planted) GDiag.SampleWays(AOPMap::Get(W), GS, Now);
	const int32 Ph = (int32)GS->Phase;
	static const bool bDump = FParse::Param(FCommandLine::Get(), TEXT("OPBotDump")); static double NextDump = 0;
	if (NextDump > Now + 20.0) NextDump = 0; // world time restarted with a new match
	if (bDump && (Ph == (int32)EOPRoundPhase::Live || Ph == (int32)EOPRoundPhase::Planted) && Now >= NextDump) { NextDump = Now + 20.0; AOPBotController::DumpState(Now - RoundStart); }
	const double Wall = FPlatformTime::Seconds();
	if (LastWall > 0 && (Ph == (int32)EOPRoundPhase::Live || Ph == (int32)EOPRoundPhase::Planted)) { WallSum += Wall - LastWall; ++WallFrames; }
	LastWall = Wall;
	if (BombDropAt >= 0 && Ph == (int32)EOPRoundPhase::Live)
		for (APlayerState* P : GS->PlayerArray)
			if (AOPCharacter* C = P ? Cast<AOPCharacter>(P->GetPawn()) : nullptr) if (C->IsAlive() && C->bHasBomb) { ++BombPicks; BombPickSum += Now - BombDropAt; BombDropAt = -1; break; }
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
		if (Ph == (int32)EOPRoundPhase::Planted)
		{
			PlantAtSum += Now - RoundStart; GDiag.PlantAt = Now - RoundStart;
			if (AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>()) if (AOPBomb* Bm = GM->GetBomb()) GDiag.PlantSite = Bm->Site;
		}
		if (Ph == (int32)EOPRoundPhase::Live) { RoundStart = Now; GDiag = FOPRoundDiag(); }
		if (Ph == (int32)EOPRoundPhase::Planted) { ++Plants; bPlantedThis = true; }
		if (Ph == (int32)EOPRoundPhase::RoundEnd && LastPhase >= (int32)EOPRoundPhase::Live)
		{
			++Rounds; SumRoundLen += Now - RoundStart; if (bPlantedThis) ++PlantedRounds;
			BombDropAt = -1;
			for (APlayerState* P : GS->PlayerArray)
				if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->bAlive && O->Team != GS->LastWinner)
					if (AOPCharacter* C = Cast<AOPCharacter>(O->GetPawn())) if (C->IsAlive() && C->Weapon && (C->Weapon->Primary == EOPWeaponId::QuietRifle || C->Weapon->Primary == EOPWeaponId::HeavyRifle || C->Weapon->Primary == EOPWeaponId::Sniper)) ++RiflesSaved;
			const bool bAtk = GS->LastWinner == EOPTeam::Attack; if (bAtk) ++WinsAtk; else ++WinsDef;
			int32 AtkAlive = 0; for (APlayerState* P : GS->PlayerArray) if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team == EOPTeam::Attack && O->bAlive) ++AtkAlive;
			if (bPlantedThis) { if (bAtk) ++Explosions; else ++Defuses; } else if (bAtk) ++Elims; else if (AtkAlive == 0) ++Elims; else ++TimeOuts;
			{ int32 AA = 0, DA = 0; for (APlayerState* P : GS->PlayerArray) if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) { if (O->Team == EOPTeam::Attack && O->bAlive) ++AA; if (O->Team == EOPTeam::Defend && O->bAlive) ++DA; }
			  UE_LOG(LogTemp, Display, TEXT("OPBOT round %d: winner=%s planted=%d len=%.0fs alive atk=%d def=%d plan=%d"), GS->Round, bAtk ? TEXT("ATK") : TEXT("DEF"), bPlantedThis ? 1 : 0, Now - RoundStart, AA, DA, FOPTeamBrain::Get(EOPTeam::Attack).Plan); }
			{
				FOPTeamBrain& TB = FOPTeamBrain::Get(EOPTeam::Attack);
				GDiag.Print(Now, RoundStart, bAtk, TB.PlanSite);
				FString Who; int32 AA = 0, DA = 0;
				for (APlayerState* P : GS->PlayerArray)
					if (AOPPlayerState* O = Cast<AOPPlayerState>(P))
						if (AOPCharacter* C = Cast<AOPCharacter>(O->GetPawn())) if (C->IsAlive())
						{
							if (O->Team == EOPTeam::Defend) ++DA;
							if (O->Team != EOPTeam::Attack) continue;
							++AA;
							if (AOPBotController* B = Cast<AOPBotController>(C->GetController())) Who += FString::Printf(TEXT(" %s%s:%d%s"), C->bHasBomb ? TEXT("C") : TEXT("m"), TB.Savers.Contains(B->GetUniqueID()) ? TEXT("S") : TEXT(""), B->GetOrderTag(), B->IsStuck() ? TEXT("!") : TEXT(""));
						}
				UE_LOG(LogTemp, Display, TEXT("OPDIAG planted=%d time=%d atk=%d def=%d plan=%d go=%d entry=%d/%d maxOn=%d dropped=%.0f lone=%.0f len=%.0f late=%d at35=%d on35=%d idleBomb=%d bombOn=%.0f bombOnFor=%.0f |%s"), bPlantedThis ? 1 : 0, !bPlantedThis && AA > 0 && !bAtk ? 1 : 0, AA, DA, TB.Plan, TB.bGo ? 1 : 0, GDiag.EntryMen, GDiag.EntryAlive, GDiag.MaxOn, GDiag.Dropped, GDiag.LoneFrom, Now - RoundStart, TB.bLate ? 1 : 0, GDiag.At35, GDiag.On35, GDiag.bIdleBomb ? 1 : 0, GDiag.BombOnSite, GDiag.OnSiteQuiet, *Who);
			}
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
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS trades=%d of %d kills (%.1f%%) | rifles kept by losers=%d | bomb drops=%d picked up=%d after avg %.1fs"), Trades, AllKills, AllKills ? 100.0 * Trades / AllKills : 0.0, RiflesSaved, BombDrops, BombPicks, BombPicks ? BombPickSum / BombPicks : 0.0);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS behaviour: midPlans=%d tradeOrders=%d regroups=%d lurkJoins=%d saves=%d blastLeaves=%d defuseResponses=%d retakeSmokes=%d retakeFlashes=%d bombSpotsAtk=%d giveWays=%d heldFire=%d humanDefuses=%d"), MidPlans, TradeOrders, Regroups, LurkJoins, Saves, BlastLeaves, DefuseResponses, RetakeSmokes, RetakeFlashes, PostSpotPlants, GiveWays, HeldFire, HumanDefuses);
	{
		FString S; for (int32 i = 0; i < (int32)EOPStand::MAX; ++i) S += FString::Printf(TEXT(" | %s %d, %.0f s"), OPStandName((EOPStand)i), GStand[i], GStandSecs[i]);
		UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS standing 6 s or longer%s"), *S);
	}
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS ===== rounds=%d attackWins=%d (%.1f%%) defendWins=%d (%.1f%%)"), Rounds, WinsAtk, 100.0 * WinsAtk / R, WinsDef, 100.0 * WinsDef / R);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS plants=%d (%.1f%% of rounds) defuses=%d explosions=%d wins by elimination=%d wins by time=%d avgRoundLen=%.1fs"), Plants, 100.0 * PlantedRounds / R, Defuses, Explosions, Elims, TimeOuts, SumRoundLen / R);
	FString K; int32 Tot = 0; for (int32 i = 1; i < (int32)EOPWeaponId::MAX; ++i) { K += FString::Printf(TEXT(" %s=%d"), *OPWeapon((EOPWeaponId)i).Name, Kills[i]); Tot += Kills[i]; }
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS kills=%d headshots=%d:%s other=%d"), Tot, Heads, *K, Kills[0]);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS stuckEvents=%d over3s=%d longest=%.2fs"), Stuck, StuckOver3, StuckMax);
	for (int32 L = 0; L < 3; ++L) if (Shots[L] > 0) UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS level %d: shots=%lld hits=%lld hitRate=%.1f%% kills=%d"), L, Shots[L], Hits[L], 100.0 * Hits[L] / Shots[L], KillsByLevel[L]);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS avgReaction=%.3fs (n=%d)"), NReact ? SumReact / NReact : 0.0, NReact);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS bots server time per frame (all 10 bots, think+move+aim, without pathfinding pump): avg=%.4f ms worst=%.3f ms over %lld frames"), BotFrames ? BotMsSum / BotFrames : 0.0, BotMsMax, BotFrames);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS pathfinding pump per frame: avg=%.4f ms worst=%.3f ms; searches=%lld avgSearch=%.3f ms worst=%.3f ms cacheHits=%lld rebuilds=%lld analysis=%.1f ms nodesPerMs=%.0f"),
		Nav.Frames ? Nav.SumFrameMs / Nav.Frames : 0.0, Nav.MaxFrameMs, Nav.SearchCount, Nav.SearchCount ? Nav.SumSearchMs / Nav.SearchCount : 0.0, Nav.MaxSearchMs, Nav.CacheHits, Nav.Rebuilds, Nav.AnalysisMs, Nav.SumSearchMs > 0 ? Nav.ExpandedSum / Nav.SumSearchMs : 0.0);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS siteEntries=%d avgTimeToSite=%.1fs avgTimeToPlant=%.1fs plantStarts=%d defuseStarts=%d avgFrameWall=%.3f ms over %lld live frames"),
		SiteRounds, SiteRounds ? SiteSum / SiteRounds : 0.0, Plants ? PlantAtSum / Plants : 0.0, PlantStarts, DefuseStarts, WallFrames ? 1000.0 * WallSum / WallFrames : 0.0, WallFrames);
	UE_LOG(LogTemp, Display, TEXT("OPBOTSTATS buys: pistol=%d eco=%d half=%d full=%d | smokes thrown=%d flashes thrown=%d breaches=%d retakes=%d rotations=%d"), BuyCount[0], BuyCount[1], BuyCount[2], BuyCount[3], SmokesThrown, FlashesThrown, Breaches, Retakes, RotateEvents);
}
