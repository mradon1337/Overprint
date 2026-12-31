#include "OPDeathmatch.h"
#include "OPBotController.h"
#include "OPBreakable.h"
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPGrenade.h"
#include "OPLoading.h"
#include "OPMap.h"
#include "OPPath.h"
#include "OPPlayerController.h"
#include "OPWeaponComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

static int32 GDmGoals = 0, GDmNoWay = 0;   // for the report: goals the bots took, and those no way led to

void AOPDeathmatchMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	StatMatches = 0;
	FParse::Value(FCommandLine::Get(), TEXT("OPDmStats="), StatMatches);
	if (StatMatches > 0) AOPBotController::bStatsMode = true;   // the local player only watches
}

void AOPDeathmatchMode::InitGameState()
{
	Super::InitGameState();
	if (AOPGameState* G = GS()) G->bDeathmatch = true;
}

EOPTeam AOPDeathmatchMode::SmallerOutfit() const
{
	return CountTeam(EOPTeam::Attack, false) <= CountTeam(EOPTeam::Defend, false) ? EOPTeam::Attack : EOPTeam::Defend;
}

void AOPDeathmatchMode::PostLogin(APlayerController* NewPlayer)
{
	EnsureMap();
	AGameModeBase::PostLogin(NewPlayer);
	AOPGameState* G = GS();
	AOPPlayerState* P = PS(NewPlayer);
	if (!G || !P) return;
	TrimNick(P);
	const double Now = G->GetServerWorldTimeSeconds();
	P->bAlive = false;
	P->Team = AOPBotController::bStatsMode ? EOPTeam::None : SmallerOutfit();
	P->RespawnAt = Now;
	JoinedAt.Add(NewPlayer, Now);
	if (!bWarmupArmed) { bWarmupArmed = true; G->PhaseEnd = Now + 3.0; }
	FillBots(false);
	UE_LOG(LogTemp, Display, TEXT("OPDM join %s phase %d players %d"), *P->GetPlayerName(), (int32)G->Phase, G->PlayerArray.Num());
	// before the match the pawn is there at once (the loading screen draws the world behind it)
	if (G->Phase == EOPRoundPhase::Warmup && P->Team != EOPTeam::None) Respawn(NewPlayer, Now);
}

void AOPDeathmatchMode::Logout(AController* Exiting)
{
	JoinedAt.Remove(Exiting);
	if (const AOPPlayerState* P = PS(Exiting)) UE_LOG(LogTemp, Display, TEXT("OPDM left %s"), *P->GetPlayerName());
	Super::Logout(Exiting);
}

void AOPDeathmatchMode::FillBots(bool)
{
	BotList.RemoveAll([](const TObjectPtr<AOPBotController>& B) { return !B || !IsValid(B); });
	TArray<AController*> M;
	GetMembers(M);
	int32 Total = M.Num();
	while (Total > OPDm::MaxPlayers && BotList.Num() > 0)
	{
		// the one nobody misses: a dead bot, else the one with the fewest kills
		AOPBotController* Out = nullptr; int32 Best = MAX_int32;
		for (const TObjectPtr<AOPBotController>& B : BotList)
		{
			const AOPPlayerState* P = PS(B); if (!P) continue;
			const int32 V = P->Kills + (P->bAlive ? 1000 : 0);
			if (V < Best) { Best = V; Out = B; }
		}
		if (!Out) break;
		RemoveBot(Out);
		--Total;
	}
	if (!bUseBots) return;
	while (Total < OPDm::MaxPlayers)
	{
		AOPBotController* B = AddBot(SmallerOutfit());
		if (!B) break;
		if (AOPPlayerState* P = PS(B)) P->RespawnAt = GS()->GetServerWorldTimeSeconds() + 0.1 * Total;
		++Total;
	}
}

// ---------------------------------------------------------------- weapons

void AOPDeathmatchMode::GiveLoadout(AOPCharacter* Ch, const AOPPlayerState* P)
{
	if (!Ch || !Ch->Weapon || !P) return;
	Ch->Weapon->ServerResetLoadout();
	if (P->DmPistol == EOPWeaponId::HeavyPistol) Ch->Weapon->ServerGive(EOPItem::HeavyPistol);
	if (P->DmPrimary != EOPWeaponId::None) Ch->Weapon->ServerGive((EOPItem)(uint8)P->DmPrimary);
}

bool AOPDeathmatchMode::TryBuy(AController* Buyer, EOPItem Item)
{
	AOPGameState* G = GS();
	AOPPlayerState* P = PS(Buyer);
	if (!G || !P || Item == EOPItem::None || Item > EOPItem::Sniper) return false;   // weapons only: no grenades, no charge
	const EOPWeaponId Id = (EOPWeaponId)(uint8)Item;
	const bool bSide = Id == EOPWeaponId::Pistol || Id == EOPWeaponId::HeavyPistol;
	if ((bSide ? P->DmPistol : P->DmPrimary) == Id) return false;
	(bSide ? P->DmPistol : P->DmPrimary) = Id;
	AOPCharacter* Ch = Cast<AOPCharacter>(Buyer->GetPawn());
	if (Ch && Ch->IsAlive() && G->DmCanChangeNow(P)) GiveLoadout(Ch, P);
	return true;
}

void AOPDeathmatchMode::ChooseBotWeapons(AOPPlayerState* P) const
{
	const float R = FMath::FRand();
	P->DmPrimary = R < 0.34f ? EOPWeaponId::HeavyRifle : (R < 0.67f ? EOPWeaponId::QuietRifle : (R < 0.88f ? EOPWeaponId::SMG : (R < 0.96f ? EOPWeaponId::Sniper : EOPWeaponId::None)));
	P->DmPistol = FMath::FRand() < 0.5f ? EOPWeaponId::HeavyPistol : EOPWeaponId::Pistol;
}

// ---------------------------------------------------------------- respawn

/** A place far from everybody and out of everybody's sight, from all open cells of the map. */
bool AOPDeathmatchMode::PickSpawn(const AController* For, FVector& OutFloor, float& OutYaw)
{
	const double T0 = FPlatformTime::Seconds();
	FOPNav& Nav = FOPNav::Get();
	if (!Map || !Nav.EnsureCurrent(Map)) return false;
	if (SpawnCells.Num() == 0 || SpawnCellsVer != Map->GridVersion())
	{
		SpawnCellsVer = Map->GridVersion();
		SpawnCells.Reset();
		for (int32 i = 0; i < Nav.N; ++i)
		{
			const int32 X = i % Nav.W, Y = i / Nav.W;
			if (X < 1 || Y < 1 || X >= Nav.W - 1 || Y >= Nav.H - 1 || !Nav.IsWalk(i) || Map->IsRampCell(X, Y) || !Map->IsReachable(Nav.CellPos(i))) continue;
			bool bOpen = true;   // room for the capsule on level ground
			for (int32 dy = -1; dy <= 1 && bOpen; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				const int32 c = i + dy * Nav.W + dx;
				if (!Nav.IsWalk(c) || FMath::Abs(Nav.Zc[c] - Nav.Zc[i]) > 20) { bOpen = false; break; }
			}
			if (bOpen) SpawnCells.Add(i);
		}
	}
	if (SpawnCells.Num() == 0) return false;

	const double Now = GetWorld()->GetTimeSeconds();
	struct FFoe { FVector Eye, Next; int32 Cell, NextCell; };
	TArray<FFoe, TInlineAllocator<16>> Foes;
	for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlive() || It->GetController() == For) continue;
		FFoe F; F.Eye = It->GetEye(); F.Cell = Nav.CellOf(F.Eye);
		F.Next = F.Eye + It->GetVelocity() * 1.0f; F.NextCell = Nav.CellOf(F.Next);   // where he will look from in a second
		if (!Nav.IsWalk(F.NextCell)) F.NextCell = F.Cell;
		Foes.Add(F);
	}
	Recent.RemoveAll([Now](const FRecent& R) { return Now - R.T > 12.0; });

	struct FCand { int32 Cell; float Score; };
	TArray<FCand, TInlineAllocator<64>> Cand;
	const int32 Tries = 64;
	for (int32 k = 0; k < Tries; ++k)
	{
		const int32 c = SpawnCells[FMath::RandRange(0, SpawnCells.Num() - 1)];
		const FVector P = Nav.CellPos(c);
		float D = OPDm::SpawnFar, Sc = 0.f;
		for (const FFoe& F : Foes) D = FMath::Min(D, (float)FVector::Dist2D(P, F.Eye));
		Sc += D;
		if (D < OPDm::SpawnNear) Sc -= 6000.f;
		for (const FRecent& R : Recent) if (FVector::DistSquared2D(R.Pos, P) < 900.f * 900.f) Sc -= 1200.f;
		for (const FFoe& F : Foes)
		{
			if (F.Cell >= 0 && Nav.GridLOS(F.Cell, c)) { Sc -= 4000.f; break; }
			if (F.NextCell >= 0 && F.NextCell != F.Cell && Nav.GridLOS(F.NextCell, c)) Sc -= 900.f;
		}
		Cand.Add({ c, Sc + FMath::FRandRange(0.f, 300.f) });
	}
	Cand.Sort([](const FCand& A, const FCand& B) { return A.Score > B.Score; });
	// the best ones are looked at in the real world as well (holes in walls, crates, props)
	int32 Pick = -1;
	for (int32 k = 0; k < FMath::Min(16, Cand.Num()); ++k)
	{
		const FVector P = Nav.CellPos(Cand[k].Cell);
		bool bSeen = false, bRoom = true;
		for (const FFoe& F : Foes)
			if (AOPSmoke::HasLineOfSight(GetWorld(), F.Eye, P + FVector(0, 0, 160.f), true) || AOPSmoke::HasLineOfSight(GetWorld(), F.Eye, P + FVector(0, 0, 60.f), true)) { bSeen = true; break; }
		if (bSeen) continue;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(OPDmRoom), false);
		bRoom = !GetWorld()->OverlapBlockingTestByChannel(P + FVector(0, 0, 96.f), FQuat::Identity, OP_PAWN_ATTACK, FCollisionShape::MakeCapsule(34.f, 88.f), Q);
		if (bRoom) { Pick = Cand[k].Cell; break; }
	}
	if (Pick < 0) { Pick = Cand[0].Cell; ++Stat.Fallback; }
	OutFloor = Nav.CellPos(Pick);
	// face the longest open view
	float BestLen = -1.f; const float Off0 = FMath::FRandRange(0.f, 22.5f);
	for (int32 a = 0; a < 16; ++a)
	{
		const float Yaw = Off0 + a * 22.5f; const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		float Len = 0.f;
		for (float L = 100.f; L <= 3000.f; L += 100.f) { if (!Nav.IsWalk(Nav.CellOf(OutFloor + Dir * L))) break; Len = L; }
		if (Len > BestLen) { BestLen = Len; OutYaw = Yaw; }
	}
	Recent.Add({ OutFloor, Now });

	// ---- measurement
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	Stat.PickMs += Ms; Stat.PickMax = FMath::Max(Stat.PickMax, Ms);
	if (Foes.Num() > 0 && GS()->Phase == EOPRoundPhase::Live)
	{
		++Stat.Spawns;
		float D = 1e9f; bool bSeen = false, bInView = false;
		for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->IsAlive() || It->GetController() == For) continue;
			D = FMath::Min(D, (float)FVector::Dist(It->GetActorLocation(), OutFloor + FVector(0, 0, 90.f)));
			const FVector Eye = It->GetEye(), Tgt = OutFloor + FVector(0, 0, 150.f);
			if (!AOPSmoke::HasLineOfSight(GetWorld(), Eye, Tgt, true) && !AOPSmoke::HasLineOfSight(GetWorld(), Eye, OutFloor + FVector(0, 0, 90.f), true)) continue;
			bSeen = true;
			if (FVector::DotProduct((Tgt - Eye).GetSafeNormal(), It->GetBaseAimRotation().Vector()) > 0.6f) bInView = true;
		}
		Stat.DistSum += D; Stat.DistMin = FMath::Min<double>(Stat.DistMin, D); Stat.Dists.Add(D);
		if (bSeen) ++Stat.Seen; if (bInView) ++Stat.SeenInView; if (D < OPDm::SpawnNear) ++Stat.Close;
		Stat.SpawnArea.FindOrAdd(Map->AreaKey(OutFloor))++;
	}
	return true;
}

void AOPDeathmatchMode::Respawn(AController* C, double Now)
{
	AOPPlayerState* P = PS(C);
	FVector Floor; float Yaw = 0.f;
	if (!P || !PickSpawn(C, Floor, Yaw)) return;
	if (APawn* Old = C->GetPawn())
	{
		C->UnPossess();
		if (AOPCharacter* Dead = Cast<AOPCharacter>(Old); Dead && !Dead->IsAlive()) Dead->SetLifeSpan(OPDm::CorpseTime); else Old->Destroy();
	}
	if (Cast<AOPBotController>(C)) ChooseBotWeapons(P);
	AOPCharacter* Ch = SpawnPawnAt(C, Floor, FRotator(0.f, Yaw, 0.f));
	if (!Ch) return;
	P->SpawnedAt = Now;
	Ch->bProtected = true;
	GiveLoadout(Ch, P);
}

// ---------------------------------------------------------------- match

void AOPDeathmatchMode::StartDm(double Now)
{
	AOPGameState* G = GS();
	UWorld* W = GetWorld();
	FillBots(false);
	TArray<AController*> M;
	GetMembers(M);
	for (AController* C : M) if (APawn* Pw = C->GetPawn()) { C->UnPossess(); Pw->Destroy(); }
	for (TActorIterator<AOPCharacter> It(W); It; ++It) It->Destroy();
	if (Map) Map->ResetBreakables();
	BrokenAt.Reset(); Recent.Reset();
	Stat = FStat(); GDmGoals = GDmNoWay = 0;
	StartedAt = Now;
	G->Phase = EOPRoundPhase::Live;
	G->Round++;
	G->PhaseEnd = Now + OPDm::MatchTime;
	for (AController* C : M)
	{
		AOPPlayerState* P = PS(C);
		P->Kills = P->Deaths = 0;
		P->bAlive = false;
		Respawn(C, Now);
	}
	UE_LOG(LogTemp, Display, TEXT("OPDM start match %d players %d spawnCells %d"), G->Round, M.Num(), SpawnCells.Num());
}

void AOPDeathmatchMode::EndDm(double Now)
{
	AOPGameState* G = GS();
	G->Phase = EOPRoundPhase::MatchEnd;
	G->PhaseEnd = Now + OPDm::EndTime;
	Report(Now - StartedAt);
	if (StatMatches > 0 && ++MatchesDone >= StatMatches) FPlatformMisc::RequestExit(false);
}

void AOPDeathmatchMode::Tick(float DeltaSeconds)
{
	AGameModeBase::Tick(DeltaSeconds);
	AOPGameState* G = GS();
	if (!G || !HasAuthority()) return;
	const double Now = G->GetServerWorldTimeSeconds();
	if (Now >= NextSecond)
	{
		NextSecond = Now + 1.0;
		if (G->Phase == EOPRoundPhase::Live) { FillBots(false); TickWalls(Now); }
		if (Now >= NextLearnReset) { NextLearnReset = Now + 60.0; FOPNav::Get().ClearLearned(); }
	}
	switch (G->Phase)
	{
	case EOPRoundPhase::Warmup:
		if (!OPLoading::IsLocalReady(GetWorld())) { if (G->PhaseEnd - Now < 1.0) G->PhaseEnd = Now + 1.5; break; }
		if (bWarmupArmed && Now >= G->PhaseEnd) StartDm(Now);
		break;
	case EOPRoundPhase::Live:
	{
		TArray<AController*> M;
		GetMembers(M);
		int32 Top = 0;
		for (AController* C : M)
		{
			AOPPlayerState* P = PS(C);
			Top = FMath::Max(Top, P->Kills);
			AOPCharacter* Ch = Cast<AOPCharacter>(C->GetPawn());
			if (Ch && Ch->IsAlive())
			{
				if (Ch->bProtected && Now >= P->SpawnedAt + OPDm::ProtectTime) Ch->bProtected = false;
				if (Cast<AOPBotController>(C)) { Stat.AliveSum += DeltaSeconds; if (Ch->GetVelocity().Size2D() < 60.f) Stat.StillSum += DeltaSeconds; }
				continue;
			}
			if (Now < P->RespawnAt) continue;
			if (AOPPlayerController* PC = Cast<AOPPlayerController>(C))
				if (!PC->bWorldReady && Now - JoinedAt.FindRef(C) < OPDm::ReadyTimeout) continue;
			Respawn(C, Now);
		}
		if (Top >= OPDm::KillLimit || Now >= G->PhaseEnd) EndDm(Now);
		break;
	}
	case EOPRoundPhase::MatchEnd:
		if (Now >= G->PhaseEnd) StartDm(Now);
		break;
	default: break;
	}
}

void AOPDeathmatchMode::OnKilled(AOPCharacter* Victim, AController* Killer, EOPWeaponId WeaponId, bool bHead)
{
	if (!Victim) return;
	AController* VC = Victim->GetController();
	Super::OnKilled(Victim, Killer, WeaponId, bHead);
	AOPGameState* G = GS();
	const double Now = G ? G->GetServerWorldTimeSeconds() : 0.0;
	AOPPlayerState* VP = PS(VC);
	AOPPlayerState* KP = Killer && Killer != VC ? PS(Killer) : nullptr;
	if (KP)
		if (AOPCharacter* Kc = Cast<AOPCharacter>(Killer->GetPawn())) if (Kc->IsAlive() && Kc->Weapon) Kc->Weapon->ServerRefill();
	if (!VP) return;
	VP->RespawnAt = Now + OPDm::RespawnTime;
	const double Life = Now - VP->SpawnedAt;
	++Stat.Deaths; Stat.LifeSum += Life;
	const double Lim[4] = { 2.0, 3.0, 4.0, 6.0 };
	for (int32 i = 0; i < 4; ++i) if (Life < Lim[i]) ++Stat.Early[i];
	Stat.Died.FindOrAdd(VP->GetPlayerName())++;
	if (KP) { ++Stat.Kills; Stat.KilledBy.FindOrAdd(KP->GetPlayerName())++; if (Map) Stat.KillArea.FindOrAdd(Map->AreaKey(Victim->GetActorLocation()))++; }
}

/** Damaged walls come back one by one, each its own time after the damage, never on a player. */
void AOPDeathmatchMode::TickWalls(double Now)
{
	if (!Map) return;
	for (const TObjectPtr<AOPBreakable>& B : Map->GetBreakables())
	{
		if (!B || !B->IsDamaged()) continue;
		const double Since = BrokenAt.FindOrAdd(B.Get(), Now);
		if (Now - Since < OPDm::WallTime) continue;
		const FBox Box = FBox::BuildAABB(B->GetActorLocation(), B->GetSize() * 0.5f + FVector(OPDm::WallClear, OPDm::WallClear, 100.f));
		bool bFree = true;
		for (TActorIterator<AOPCharacter> It(GetWorld()); It && bFree; ++It) if (It->IsAlive() && Box.IsInsideOrOn(It->GetActorLocation())) bFree = false;
		if (!bFree) continue;   // asked again in a second
		B->ServerReset();
		Map->OnBreakableChanged(B);
		BrokenAt.Remove(B.Get());
		UE_LOG(LogTemp, Display, TEXT("OPDM wall back %s after %.0f s"), *B->GetName(), Now - Since);
	}
}

void AOPDeathmatchMode::Report(double MatchLen)
{
	const AOPGameState* G = GS();
	TArray<AOPPlayerState*> R;
	OPDmRanking(G, R);
	FString Tab; for (const AOPPlayerState* P : R) Tab += FString::Printf(TEXT(" %s=%d/%d"), *P->GetPlayerName(), P->Kills, P->Deaths);
	UE_LOG(LogTemp, Display, TEXT("OPDM end match %d after %.0f s:%s"), G->Round, MatchLen, *Tab);
	const int32 N = FMath::Max(1, Stat.Spawns), D = FMath::Max(1, Stat.Deaths);
	Stat.Dists.Sort();
	auto Pc = [&](float F) { return Stat.Dists.Num() ? Stat.Dists[FMath::Clamp((int32)(F * Stat.Dists.Num()), 0, Stat.Dists.Num() - 1)] / 100.f : 0.f; };
	UE_LOG(LogTemp, Display, TEXT("OPDM spawns=%d nearest enemy avg=%.1f m min=%.1f p5=%.1f median=%.1f | seen by an enemy=%d (in his view=%d) closer than %.0f m=%d fallback=%d | pick avg=%.2f ms max=%.2f ms"),
		Stat.Spawns, Stat.DistSum / N / 100.0, Stat.DistMin / 100.0, Pc(0.05f), Pc(0.5f), Stat.Seen, Stat.SeenInView, OPDm::SpawnNear / 100.f, Stat.Close, Stat.Fallback, Stat.PickMs / N, Stat.PickMax);
	UE_LOG(LogTemp, Display, TEXT("OPDM deaths=%d after less than 2 s=%d, 3 s=%d, 4 s=%d, 6 s=%d | average life %.1f s | bots standing still %.0f%% of the time | goals %d, no way to %d"),
		Stat.Deaths, Stat.Early[0], Stat.Early[1], Stat.Early[2], Stat.Early[3], Stat.LifeSum / D, Stat.AliveSum > 0 ? 100.0 * Stat.StillSum / Stat.AliveSum : 0.0, GDmGoals, GDmNoWay);
	auto Areas = [](TMap<FName, int32>& A) { A.ValueSort([](int32 X, int32 Y) { return X > Y; }); FString S; for (const auto& KV : A) S += FString::Printf(TEXT(" %s=%d"), *KV.Key.ToString(), KV.Value); return S; };
	UE_LOG(LogTemp, Display, TEXT("OPDM kill areas:%s"), *Areas(Stat.KillArea));
	UE_LOG(LogTemp, Display, TEXT("OPDM spawn areas:%s"), *Areas(Stat.SpawnArea));
}

// ---------------------------------------------------------------- bots

FOPOrder AOPDeathmatchMode::BotOrder(AOPBotController* Bot, AOPCharacter* Me, FOPDmGoal& Goal, FRandomStream& Rnd, double Now)
{
	FOPOrder O;
	FOPNav& Nav = FOPNav::Get();
	const FVector Loc = Me->GetActorLocation();
	const int32 Mine = Nav.Snap(Nav.CellOf(Loc));
	if (!Nav.bValid || Mine < 0) return O;
	auto Set = [&](int32 Cell, double For, bool bHunt) { Goal.Cell = Cell; Goal.Until = Now + For; Goal.bHunt = bHunt; ++Goal.Serial; ++GDmGoals; };

	// the man he just lost sight of, else a noise: go and look, once per report
	FVector Lead; double LeadT = -100;
	if (Now - Bot->LastEnemySeen < 5.0) { Lead = Bot->GetLastSeenPos(); LeadT = Bot->LastEnemySeen; }
	else if (Now - Bot->HeardTime < 3.0 && FVector::Dist2D(Bot->Heard, Loc) < 4500.f) { Lead = Bot->Heard; LeadT = Bot->HeardTime; }
	if (LeadT > Goal.HuntedAt + 2.5)
	{
		const int32 c = Nav.Snap(Nav.CellOf(Lead), 6);
		Goal.HuntedAt = LeadT;
		if (c >= 0 && Rnd.FRand() < 0.8f) Set(c, 9.0, true);
	}
	const bool bThere = Goal.Cell >= 0 && FVector::Dist2D(Loc, Nav.CellPos(Goal.Cell)) < 220.f;
	// arrived without being there: no way leads to it
	if (Goal.Cell < 0 || bThere || Bot->HasArrived() || Now >= Goal.Until || !Nav.IsWalk(Goal.Cell))
	{
		if (Goal.Cell >= 0 && !bThere && Bot->HasArrived()) ++GDmNoWay;
		// somewhere else on the map: far enough to cross other people's ways, not where he has just been
		if (Goal.Cell >= 0) { Goal.Past.Add(Goal.Cell); if (Goal.Past.Num() > 4) Goal.Past.RemoveAt(0); }
		const AOPMap* Map = AOPMap::Get(Bot->GetWorld());
		int32 Best = -1; float BestS = -1e9f;
		for (int32 k = 0; k < 8 && Map; ++k)
		{
			const FVector P = Map->GetRandomWalkable();
			const int32 c = Nav.CellOf(P); if (!Nav.IsWalk(c) || (Nav.DistSite[0].IsValidIndex(c) && Nav.DistSite[0][c] > 1e5f)) continue;   // nor a closed pocket
			const float D = FVector::Dist2D(P, Loc);
			float Sc = Rnd.FRandRange(0.f, 1000.f) - FMath::Abs(D - 3500.f) * 0.5f;
			for (int32 q : Goal.Past) if (FVector::DistSquared2D(Nav.CellPos(q), P) < 1500.f * 1500.f) Sc -= 1000.f;
			if (Map->IsInBuyZone(EOPTeam::Attack, P) || Map->IsInBuyZone(EOPTeam::Defend, P)) Sc -= 2500.f;   // dead ends
			if (Sc > BestS) { BestS = Sc; Best = c; }
		}
		if (Best >= 0) Set(Best, 25.0, false);
	}
	if (Goal.Cell < 0) return O;
	O.Kind = EOPOrderKind::Move; O.Pos = Nav.CellPos(Goal.Cell); O.Radius = 150.f; O.bRun = true; O.bCrowd = true; O.Tag = 5000 + Goal.Serial % 1000;
	return O;
}
