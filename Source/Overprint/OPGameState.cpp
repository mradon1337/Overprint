#include "OPGameState.h"
#include "OPDeathmatch.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"

AOPGameState::AOPGameState()
{
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(20.f);
}

void AOPGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPGameState, Phase);
	DOREPLIFETIME(AOPGameState, PhaseEnd);
	DOREPLIFETIME(AOPGameState, ScoreAttack);
	DOREPLIFETIME(AOPGameState, ScoreDefend);
	DOREPLIFETIME(AOPGameState, Round);
	DOREPLIFETIME(AOPGameState, bDeathmatch);
	DOREPLIFETIME(AOPGameState, LastWinner);
	DOREPLIFETIME(AOPGameState, UseProgress);
	DOREPLIFETIME(AOPGameState, UsePlayer);
}

float AOPGameState::GetTimeLeft() const
{
	return (float)FMath::Max(0.0, PhaseEnd - GetServerWorldTimeSeconds());
}

void AOPGameState::MulticastKill_Implementation(const FString& Killer, const FString& Victim, const FString& Weapon, EOPTeam KillerTeam, EOPTeam VictimTeam, bool bHead)
{
	FOPKill K;
	K.Killer = Killer; K.Victim = Victim; K.Weapon = Weapon;
	K.KillerTeam = KillerTeam; K.VictimTeam = VictimTeam; K.bHead = bHead;
	K.Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Kills.Add(K);
	while (Kills.Num() > 6) Kills.RemoveAt(0);
}

AOPPlayerState::AOPPlayerState()
{
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(20.f);
}

void AOPPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPPlayerState, Team);
	DOREPLIFETIME(AOPPlayerState, Money);
	DOREPLIFETIME(AOPPlayerState, Kills);
	DOREPLIFETIME(AOPPlayerState, Deaths);
	DOREPLIFETIME(AOPPlayerState, bAlive);
	DOREPLIFETIME_CONDITION(AOPPlayerState, DmPrimary, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOPPlayerState, DmPistol, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOPPlayerState, RespawnAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOPPlayerState, SpawnedAt, COND_OwnerOnly);
}

bool AOPGameState::DmCanChangeNow(const AOPPlayerState* P) const
{
	return bDeathmatch && P && P->bAlive && GetServerWorldTimeSeconds() - P->SpawnedAt < OPDm::ChangeTime;
}

bool OPIsDeathmatch(const UWorld* World)
{
	const AOPGameState* G = World ? World->GetGameState<AOPGameState>() : nullptr;
	return G && G->bDeathmatch;
}

bool OPSameSide(const APlayerState* A, const APlayerState* B)
{
	const AOPPlayerState* Pa = Cast<AOPPlayerState>(A);
	const AOPPlayerState* Pb = Cast<AOPPlayerState>(B);
	if (!Pa || !Pb) return false;
	if (OPIsDeathmatch(Pa->GetWorld())) return Pa == Pb;
	return Pa->Team != EOPTeam::None && Pa->Team == Pb->Team;
}

bool OPIsEnemy(const APlayerState* A, const APlayerState* B)
{
	const AOPPlayerState* Pa = Cast<AOPPlayerState>(A);
	const AOPPlayerState* Pb = Cast<AOPPlayerState>(B);
	return Pa && Pb && Pa->Team != EOPTeam::None && Pb->Team != EOPTeam::None && !OPSameSide(Pa, Pb);
}

void OPDmRanking(const AOPGameState* GS, TArray<AOPPlayerState*>& Out)
{
	Out.Reset();
	if (!GS) return;
	for (APlayerState* P : GS->PlayerArray)
		if (AOPPlayerState* O = Cast<AOPPlayerState>(P)) if (O->Team != EOPTeam::None) Out.Add(O);
	Out.Sort([](const AOPPlayerState& A, const AOPPlayerState& B)
	{
		if (A.Kills != B.Kills) return A.Kills > B.Kills;
		if (A.Deaths != B.Deaths) return A.Deaths < B.Deaths;
		return A.GetPlayerId() < B.GetPlayerId();
	});
}
