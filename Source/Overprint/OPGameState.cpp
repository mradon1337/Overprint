#include "OPGameState.h"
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
}
