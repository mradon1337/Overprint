#include "OPGameMode.h"
#include "OPRange.h"
#include "OPLoading.h"
#include "OPBench.h"
#include "OPGameState.h"
#include "OPBomb.h"
#include "OPMap.h"
#include "OPBreakable.h"
#include "OPCharacter.h"
#include "OPPlayerController.h"
#include "OPBotController.h"
#include "OPSettings.h"
#include "OPHUD.h"
#include "OPWeaponComponent.h"
#include "OPGrenade.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	const TCHAR* GBotNames[] = { TEXT("Kuba"), TEXT("Ola"), TEXT("Wojtek"), TEXT("Basia"), TEXT("Staszek"), TEXT("Zosia"), TEXT("Tomek"), TEXT("Magda"), TEXT("Rysiek"), TEXT("Kasia"), TEXT("Darek"), TEXT("Jola") };
	constexpr int32 TeamSize = 5;
	constexpr int32 MoneyCap = 16000;
	constexpr int32 MoneyStart = 800;
}

AOPGameMode::AOPGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	DefaultPawnClass = AOPCharacter::StaticClass();
	PlayerControllerClass = AOPPlayerController::StaticClass();
	PlayerStateClass = AOPPlayerState::StaticClass();
	GameStateClass = AOPGameState::StaticClass();
	HUDClass = AOPHUD::StaticClass();
	bUseSeamlessTravel = false;
}

AOPGameState* AOPGameMode::GS() const { return GetGameState<AOPGameState>(); }

AOPPlayerState* AOPGameMode::PS(const AController* C)
{
	return C ? Cast<AOPPlayerState>(C->PlayerState) : nullptr;
}

void AOPGameMode::EnsureMap()
{
	if (Map && IsValid(Map)) return;
	UWorld* W = GetWorld();
	if (!W) return;
	Map = AOPMap::Get(W);
	if (!Map)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Map = W->SpawnActor<AOPMap>(AOPMap::StaticClass(), FTransform::Identity, P);
	}
}

void AOPGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bUseSeamlessTravel = false;
	// a match not started from the menu (first start of the game) uses the remembered bot level as well
	AOPBotController::InitFlags(UGameplayStatics::HasOption(Options, TEXT("BotLevel")) ? Options : FString::Printf(TEXT("%s?BotLevel=%d"), *Options, OPS().BotLevel));
	bUseBots = true;
	bEditMap = UGameplayStatics::HasOption(Options, TEXT("Edit"));
	if (UGameplayStatics::HasOption(Options, TEXT("Bots")))
	{
		bUseBots = UGameplayStatics::GetIntOption(Options, TEXT("Bots"), 1) != 0;
	}
	// only alone on this computer and only over the plain mode: never while hosting, never in a deathmatch
	bRange = GetNetMode() == NM_Standalone && GetClass() == AOPGameMode::StaticClass() && UGameplayStatics::GetIntOption(Options, AOPRange::Url, 0) != 0;
	if (bRange) bUseBots = false;
}

void AOPGameMode::StartPlay()
{
	EnsureMap();
	Super::StartPlay();
	if (bRange) GetWorld()->SpawnActor<AOPRange>();
	if (AOPGameState* G = GS())
	{
		G->Phase = EOPRoundPhase::Warmup;
		if (!bWarmupArmed) G->PhaseEnd = 0;
	}
}

void AOPGameMode::GetMembers(TArray<AController*>& Out) const
{
	Out.Reset();
	if (UWorld* W = GetWorld())
	{
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			if (AController* C = It->Get())
			{
				if (AOPPlayerState* P = PS(C)) { if (P->Team != EOPTeam::None) Out.Add(C); }
			}
		}
	}
	for (const TObjectPtr<AOPBotController>& B : BotList)
	{
		if (B && IsValid(B))
		{
			if (AOPPlayerState* P = PS(B)) { if (P->Team != EOPTeam::None) Out.Add(B); }
		}
	}
}

int32 AOPGameMode::CountTeam(EOPTeam Team, bool bHumansOnly) const
{
	TArray<AController*> M;
	GetMembers(M);
	int32 N = 0;
	for (AController* C : M)
	{
		if (bHumansOnly && !Cast<APlayerController>(C)) continue;
		if (PS(C)->Team == Team) ++N;
	}
	return N;
}

AOPBotController* AOPGameMode::AddBot(EOPTeam Team)
{
	UWorld* W = GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOPBotController* B = W->SpawnActor<AOPBotController>(AOPBotController::StaticClass(), FTransform::Identity, P);
	if (!B) return nullptr;
	AOPPlayerState* P2 = PS(B);
	if (!P2)
	{
		B->Destroy();
		return nullptr;
	}
	const int32 NameCount = UE_ARRAY_COUNT(GBotNames);
	P2->SetPlayerName(FString::Printf(TEXT("%s"), GBotNames[BotNameCounter % NameCount]));
	++BotNameCounter;
	P2->Team = Team;
	P2->Money = MoneyStart;
	P2->bAlive = false;
	BotList.Add(B);
	return B;
}

void AOPGameMode::RemoveBot(AOPBotController* B)
{
	if (!B) return;
	bool bCarrier = false;
	if (AOPCharacter* Ch = Cast<AOPCharacter>(B->GetPawn()))
	{
		bCarrier = Ch->bHasBomb;
		Ch->Destroy();
	}
	BotList.Remove(B);
	Saved.Remove(B);
	B->Destroy();
	if (bCarrier) AssignBomb();
}

void AOPGameMode::FillBots(bool bTrimOnly)
{
	BotList.RemoveAll([](const TObjectPtr<AOPBotController>& B) { return !B || !IsValid(B); });
	if (!bUseBots) return;
	for (EOPTeam T : { EOPTeam::Attack, EOPTeam::Defend })
	{
		int32 Total = CountTeam(T, false);
		while (Total > TeamSize)
		{
			AOPBotController* Found = nullptr;
			for (const TObjectPtr<AOPBotController>& B : BotList)
			{
				AOPPlayerState* P = PS(B);
				if (B && P && P->Team == T) { Found = B; break; }
			}
			if (!Found) break;
			RemoveBot(Found);
			--Total;
		}
		if (!bTrimOnly)
		{
			while (Total < TeamSize)
			{
				if (!AddBot(T)) break;
				++Total;
			}
		}
	}
	// which level the bots of this match really play with (checked from the log)
	FString Levels;
	for (const TObjectPtr<AOPBotController>& B : BotList) if (B) Levels.AppendInt(B->GetLevel());
	if (Levels != LoggedBotLevels)
	{
		LoggedBotLevels = Levels;
		UE_LOG(LogTemp, Display, TEXT("OPBOTLEVEL option=%d bots=%d levels=%s"), AOPBotController::DefaultLevel, Levels.Len(), *Levels);
	}
}

void AOPGameMode::SpawnPawnFor(AController* C, EOPTeam Team, int32 Index)
{
	if (!C || !Map) return;
	const FTransform T = Map->GetSpawn(Team, Index);
	SpawnPawnAt(C, T.GetLocation(), FRotator(0.f, T.Rotator().Yaw, 0.f));
}

AOPCharacter* AOPGameMode::SpawnPawnAt(AController* C, const FVector& Floor, const FRotator& Rot)
{
	UWorld* W = GetWorld();
	const FVector Loc = Floor + FVector(0, 0, 92.f);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOPCharacter* Ch = W->SpawnActor<AOPCharacter>(AOPCharacter::StaticClass(), Loc, Rot, P);
	if (!Ch) return nullptr;
	C->Possess(Ch);
	C->SetControlRotation(Rot);
	if (APlayerController* PC = Cast<APlayerController>(C)) PC->ClientSetRotation(Rot);
	if (AOPPlayerState* PSt = PS(C)) PSt->bAlive = true;
	return Ch;
}

void AOPGameMode::TrimNick(AOPPlayerState* P)
{
	FString Nick = P->GetPlayerName();
	int32 Dash = INDEX_NONE;
	if (Nick.FindLastChar(TEXT('-'), Dash) && Dash > 0 && Nick.Len() - Dash > 12) Nick.LeftInline(Dash);
	P->SetPlayerName(Nick.Left(16));
}

void AOPGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	int32 Max = TeamSize * 2;
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("OPMaxHumans="), Max); // test of the refusal with two machines
#endif
	if (ErrorMessage.IsEmpty() && GetNumPlayers() >= Max) ErrorMessage = TEXT("OP_SERVER_FULL");
}

void AOPGameMode::PostLogin(APlayerController* NewPlayer)
{
	EnsureMap();
	Super::PostLogin(NewPlayer);
	AOPGameState* G = GS();
	AOPPlayerState* P = PS(NewPlayer);
	if (!G || !P) return;
	TrimNick(P);

	const int32 A = CountTeam(EOPTeam::Attack, true);
	const int32 D = CountTeam(EOPTeam::Defend, true);
	P->Team = (A <= D) ? EOPTeam::Attack : EOPTeam::Defend;
	P->Money = MoneyStart;
	P->bAlive = false;
	if (bEditMap) { P->Team = EOPTeam::None; return; }
	if (AOPBotController::bStatsMode)
	{
		P->Team = EOPTeam::None;
		if (!bWarmupArmed) { bWarmupArmed = true; G->PhaseEnd = G->GetServerWorldTimeSeconds() + 1.0; }
		FillBots(false);
		return;
	}

	const double Now = G->GetServerWorldTimeSeconds();
	if (G->Phase == EOPRoundPhase::Warmup)
	{
		if (!bWarmupArmed)
		{
			bWarmupArmed = true;
			G->PhaseEnd = Now + 3.0;
		}
		FillBots(false);
	}
	else if (G->Phase == EOPRoundPhase::Buy)
	{
		FillBots(true);
	}

	if (G->Phase == EOPRoundPhase::Warmup || G->Phase == EOPRoundPhase::Buy)
	{
		int32 Index = 0;
		TArray<AController*> M;
		GetMembers(M);
		for (AController* C : M)
		{
			if (C != NewPlayer && PS(C)->Team == P->Team && C->GetPawn()) ++Index;
		}
		SpawnPawnFor(NewPlayer, P->Team, Index);
	}
}

void AOPGameMode::OnPawnLeaving(AOPCharacter* Ch)
{
	if (!Ch || !GetWorld() || GetWorld()->bIsTearingDown) return;
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPBombToHuman"))) Ch->bHasBomb = Ch->IsAlive(); // test: whoever leaves counts as the carrier
#endif
	if (Ch->bHasBomb) { UE_LOG(LogTemp, Display, TEXT("OPBOMB carrier left the game, bomb dropped")); DropBomb(Ch); }
	if (UseChar.Get() == Ch) CancelUse();
}

void AOPGameMode::Logout(AController* Exiting)
{
	if (Exiting)
	{
		Saved.Remove(Exiting);
	}
	Super::Logout(Exiting);
}

void AOPGameMode::AddMoney(AController* C, int32 Amount)
{
	if (AOPPlayerState* P = PS(C)) P->Money = FMath::Clamp(P->Money + Amount, 0, MoneyCap);
}

bool AOPGameMode::TryBuy(AController* Buyer, EOPItem Item)
{
	AOPGameState* G = GS();
	AOPPlayerState* P = PS(Buyer);
	AOPCharacter* Ch = Buyer ? Cast<AOPCharacter>(Buyer->GetPawn()) : nullptr;
	if (!G || !P || !Ch || !Ch->IsAlive() || !Map || !Ch->Weapon) return false;
	if (Item == EOPItem::None || Item >= EOPItem::MAX) return false;
	if (!G->IsBuyTime()) return false;
	if (!Map->IsInBuyZone(P->Team, Ch->GetActorLocation())) return false;
	const int32 Price = OPItemPrice(Item);
	if (P->Money < Price) return false;
	if (!Ch->Weapon->ServerGive(Item)) return false;
	P->Money -= Price;
	return true;
}

void AOPGameMode::AssignBomb()
{
	IdleWho = nullptr; IdleDropper = nullptr;
	TArray<AOPCharacter*> Atk;
	for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
	{
		AOPCharacter* Ch = *It;
		Ch->bHasBomb = false;
		if (Ch->IsAlive() && Ch->GetTeam() == EOPTeam::Attack) Atk.Add(Ch);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("OPBombFirstHuman")))   // test of the idle carrier
		if (AOPCharacter** H = Atk.FindByPredicate([](const AOPCharacter* C) { return C->IsPlayerControlled(); })) { (*H)->bHasBomb = true; return; }
	if (Atk.Num() > 0) Atk[FMath::RandRange(0, Atk.Num() - 1)]->bHasBomb = true;
}

void AOPGameMode::DropBomb(AOPCharacter* Carrier)
{
	if (!Carrier) return;
	Carrier->bHasBomb = false;
	if (Bomb && IsValid(Bomb)) Bomb->Destroy();
	Bomb = nullptr;
	const float HH = Carrier->GetCapsuleComponent() ? Carrier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	FVector Loc = Carrier->GetActorLocation();
	FVector Floor = Loc - FVector(0, 0, HH);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(OPBombDrop), false, Carrier);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc - FVector(0, 0, 600.f), ECC_Visibility, Q)) Floor = Hit.ImpactPoint;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Bomb = GetWorld()->SpawnActor<AOPBomb>(AOPBomb::StaticClass(), Floor, FRotator(0, Carrier->GetActorRotation().Yaw, 0), P);
}

void AOPGameMode::OnKilled(AOPCharacter* Victim, AController* Killer, EOPWeaponId WeaponId, bool bHead)
{
	if (!Victim) return;
	FOPBotStats::OnKill(Victim, Killer, WeaponId, bHead);
	AController* VC = Victim->GetController();
	AOPPlayerState* VP = PS(VC);
	if (Victim->bHasBomb) DropBomb(Victim);
	if (UseChar.Get() == Victim) CancelUse();

	AOPPlayerState* KP = (Killer && Killer != VC) ? PS(Killer) : nullptr;
	if (VP)
	{
		VP->Deaths++;
		VP->bAlive = false;
	}
	if (KP && VP)
	{
		if (!OPSameSide(KP, VP))
		{
			KP->Kills++;
			AddMoney(Killer, 300);
		}
		else
		{
			KP->Kills--;
		}
	}
	if (AOPGameState* G = GS())
	{
		FString Wep = (WeaponId != EOPWeaponId::None && WeaponId < EOPWeaponId::MAX) ? OPWeapon(WeaponId).Name : FString(TEXT("Bomba"));
		const FString KName = KP ? KP->GetPlayerName() : FString();
		const FString VName = VP ? VP->GetPlayerName() : FString();
		G->MulticastKill(KName, VName, Wep, KP ? KP->Team : EOPTeam::None, VP ? VP->Team : EOPTeam::None, bHead);
	}
	// round end is checked in Tick, never inside this call stack
}

void AOPGameMode::CancelUse()
{
	UseMode = 0;
	UseChar = nullptr;
	if (AOPGameState* G = GS())
	{
		G->UseProgress = 0;
		G->UsePlayer = nullptr;
	}
}

bool AOPGameMode::CanUseConditions(AOPCharacter* Ch, int32 Mode) const
{
	if (!Ch || !Ch->bUsing) return false;
	UCharacterMovementComponent* Mv = Ch->GetCharacterMovement();
	// moving cancels (a predicting client stops by itself while it holds the key, see UOPMovementComponent::bUseHold)
	if (!Mv || !Mv->IsMovingOnGround() || Ch->GetVelocity().SizeSquared2D() >= 25.f * 25.f) return false;
	return Ch->UseModeHere() == Mode;
}

void AOPGameMode::TickUse(double Now)
{
	AOPGameState* G = GS();
	if (!G) return;
	if (G->Phase != EOPRoundPhase::Live && G->Phase != EOPRoundPhase::Planted)
	{
		if (UseMode) CancelUse();
		return;
	}

	if (UseMode)
	{
		AOPCharacter* Ch = UseChar.Get();
		if (!Ch || !CanUseConditions(Ch, UseMode) || (UseMode == 1 && G->Phase != EOPRoundPhase::Live) || (UseMode == 2 && G->Phase != EOPRoundPhase::Planted))
		{
			CancelUse();
			return;
		}
		const float Dur = UseMode == 1 ? PlantTime : DefuseTime;
		const float Prog = (float)((Now - UseStart) / Dur);
		G->UseProgress = FMath::Clamp(Prog, 0.f, 1.f);
		if (Prog < 1.f) return;

		AController* C = Ch->GetController();
		if (UseMode == 1)
		{
			const float HH = Ch->GetCapsuleComponent() ? Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
			const FVector Floor = Ch->GetActorLocation() - FVector(0, 0, HH);
			Ch->bHasBomb = false;
			if (Bomb && IsValid(Bomb)) Bomb->Destroy();
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Bomb = GetWorld()->SpawnActor<AOPBomb>(AOPBomb::StaticClass(), Floor, FRotator(0, Ch->GetActorRotation().Yaw, 0), P);
			if (Bomb)
			{
				Bomb->bPlanted = true;
				Bomb->Site = UseSite >= 0 ? UseSite : Map->GetBombsite(Ch->GetActorLocation());
				Bomb->ExplodeAt = Now + 35.0;
			}
			UE_LOG(LogTemp, Display, TEXT("OPUSE planted round=%d site=%d"), G->Round, Bomb ? Bomb->Site : -1);
			AddMoney(C, 300);
			G->Phase = EOPRoundPhase::Planted;
			G->PhaseEnd = Now + 35.0;
			CancelUse();
		}
		else
		{
			CancelUse();
			if (Bomb && Now < Bomb->ExplodeAt) { UE_LOG(LogTemp, Display, TEXT("OPUSE defused round=%d"), G->Round); EndRound(EOPTeam::Defend); }
		}
		return;
	}

	// look for a new user
	TArray<AController*> M;
	GetMembers(M);
	for (AController* C : M)
	{
		AOPCharacter* Ch = Cast<AOPCharacter>(C->GetPawn());
		if (!Ch || !Ch->bUsing || !Ch->IsAlive()) continue;
		int32 Mode = (G->Phase == EOPRoundPhase::Live) ? 1 : 2;
		if (CanUseConditions(Ch, Mode))
		{
			UseMode = Mode;
			UseChar = Ch;
			UseStart = Now;
			UseSite = Mode == 1 ? Map->GetBombsite(Ch->GetActorLocation()) : -1;
			G->UsePlayer = C->PlayerState;
			G->UseProgress = 0;
			return;
		}
	}
}

void AOPGameMode::TickIdleCarrier(double Now)
{
	// a man still on the spot he started from is given 12 s of play, one who has been playing 25 s without touching mouse or keys
	constexpr double FromStart = 12.0, Later = 25.0;
	auto Still = [this](const AOPCharacter* C) { return FVector::DistSquared(C->GetActorLocation(), IdlePos) < 25.f && C->GetController() && C->GetController()->GetControlRotation().Equals(IdleRot, 0.05f); };
	if (AOPCharacter* D = IdleDropper.Get()) if (!D->IsAlive() || !Still(D)) IdleDropper = nullptr;
	if (IdleDropper.IsValid() || OPBotOff(16384)) return;
	AOPCharacter* Who = nullptr; bool bBotMate = false;
	TArray<AController*> M; GetMembers(M);
	for (AController* C : M)
	{
		AOPCharacter* Ch = Cast<AOPCharacter>(C->GetPawn()); if (!Ch || !Ch->IsAlive() || Ch->GetTeam() != EOPTeam::Attack) continue;
		const bool bMan = !Cast<AOPBotController>(C) || AOPBotController::IsIdleHuman(C);
		if (!bMan) bBotMate = true; else if (Ch->bHasBomb) Who = Ch;
	}
	if (!Who) { IdleWho = nullptr; return; }
	const bool bNew = IdleWho != Who;
	if (bNew || !Still(Who)) { bIdleMoved = !bNew || GS()->GetTimeLeft() < 95.f; IdleWho = Who; IdlePos = Who->GetActorLocation(); IdleRot = Who->GetController() ? Who->GetController()->GetControlRotation() : FRotator::ZeroRotator; IdleSince = Now; return; }
	if (!bBotMate || Who->bUsing || Now - IdleSince < (bIdleMoved ? Later : FromStart)) return;
	UE_LOG(LogTemp, Display, TEXT("OPBOMB idle carrier %s for %.0f s, bomb dropped"), *GetNameSafe(Who->GetPlayerState()), Now - IdleSince);
	DropBomb(Who); IdleDropper = Who; IdleWho = nullptr;
	if (AOPPlayerController* PC = Cast<AOPPlayerController>(Who->GetController())) PC->ClientBombIdle();
}

void AOPGameMode::TickPickup()
{
	if (!Bomb || !IsValid(Bomb) || Bomb->bPlanted) return;
	TArray<AController*> M;
	GetMembers(M);
	const FVector B = Bomb->GetActorLocation();
	for (AController* C : M)
	{
		AOPCharacter* Ch = Cast<AOPCharacter>(C->GetPawn());
		if (!Ch || !Ch->IsAlive() || Ch->bHasBomb || Ch->GetTeam() != EOPTeam::Attack || Ch == IdleDropper) continue;
		const FVector L = Ch->GetActorLocation();
		if (FVector::Dist2D(L, B) <= 90.f && FMath::Abs((L.Z - 90.f) - B.Z) < 120.f)
		{
			Ch->bHasBomb = true;
			Bomb->Destroy();
			Bomb = nullptr;
			return;
		}
	}
}

void AOPGameMode::Explode()
{
	if (!Bomb) return;
	const FVector Loc = Bomb->GetActorLocation();
	Bomb->MulticastExplode();

	TArray<AOPCharacter*> Victims;
	for (TActorIterator<AOPCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive()) Victims.Add(*It);
	}
	for (AOPCharacter* Ch : Victims)
	{
		const float D = FVector::Dist(Ch->GetActorLocation(), Loc);
		if (D < 1400.f) Ch->ServerDamage(500.f * (1.f - D / 1400.f), nullptr, EOPWeaponId::None, false);
	}
	if (Map)
	{
		TArray<AOPBreakable*> Walls;
		for (const TObjectPtr<AOPBreakable>& W : Map->GetBreakables()) if (W) Walls.Add(W);
		for (AOPBreakable* W : Walls)
		{
			const FVector Half = W->GetSize() * 0.5f;
			const FVector C = W->GetActorLocation();
			const FVector Closest(FMath::Clamp(Loc.X, C.X - Half.X, C.X + Half.X), FMath::Clamp(Loc.Y, C.Y - Half.Y, C.Y + Half.Y), FMath::Clamp(Loc.Z, C.Z - Half.Z, C.Z + Half.Z));
			if (FVector::Dist(Closest, Loc) <= 700.f) W->ServerBreak(Closest, 300.f);
		}
	}
	EndRound(EOPTeam::Attack);
}

void AOPGameMode::EndRound(EOPTeam Winner)
{
	AOPGameState* G = GS();
	if (!G) return;
	if (G->Phase != EOPRoundPhase::Buy && G->Phase != EOPRoundPhase::Live && G->Phase != EOPRoundPhase::Planted) return;
	const double Now = G->GetServerWorldTimeSeconds();
	const EOPTeam Loser = Winner == EOPTeam::Attack ? EOPTeam::Defend : EOPTeam::Attack;
	CancelUse();
	if (Bomb && IsValid(Bomb)) Bomb->bPlanted = false; // defused or the round is over: no more beeping and blinking
	G->LastWinner = Winner;
	if (Winner == EOPTeam::Attack) G->ScoreAttack++; else G->ScoreDefend++;
	const int32 LossBonus = FMath::Min(3100, 1900 + 400 * LossStreak[(int32)Loser]);
	TArray<AController*> M;
	GetMembers(M);
	for (AController* C : M)
	{
		AOPPlayerState* P = PS(C);
		if (P->Team == Winner) AddMoney(C, 3000);
		else if (P->Team == Loser) AddMoney(C, LossBonus);
	}
	LossStreak[(int32)Winner] = 0;
	LossStreak[(int32)Loser]++;
	G->Phase = EOPRoundPhase::RoundEnd;
	G->PhaseEnd = Now + 5.0;
}

void AOPGameMode::SwapSides()
{
	TArray<AController*> M;
	GetMembers(M);
	for (AController* C : M)
	{
		AOPPlayerState* P = PS(C);
		P->Team = P->Team == EOPTeam::Attack ? EOPTeam::Defend : EOPTeam::Attack;
		P->Money = MoneyStart;
	}
	if (AOPGameState* G = GS()) Swap(G->ScoreAttack, G->ScoreDefend);
	LossStreak[1] = LossStreak[2] = 0;
	bResetLoadouts = true;
}

void AOPGameMode::StartMatchFresh()
{
	if (AOPGameState* G = GS())
	{
		G->ScoreAttack = G->ScoreDefend = 0;
		G->Round = 0;
		G->LastWinner = EOPTeam::None;
	}
	TArray<AController*> M;
	GetMembers(M);
	for (AController* C : M)
	{
		AOPPlayerState* P = PS(C);
		P->Money = MoneyStart;
		P->Kills = 0;
		P->Deaths = 0;
	}
	LossStreak[1] = LossStreak[2] = 0;
	bResetLoadouts = true;
	StartRound();
}

void AOPGameMode::StartRound()
{
	AOPGameState* G = GS();
	UWorld* W = GetWorld();
	if (!G || !W) return;
	EnsureMap();
	CancelUse();
	FillBots(false);

	TArray<AController*> M;
	GetMembers(M);

	// save loadouts of the living
	Saved.Reset();
	if (!bResetLoadouts)
	{
		for (AController* C : M)
		{
			AOPCharacter* Ch = Cast<AOPCharacter>(C->GetPawn());
			if (Ch && Ch->IsAlive() && Ch->Weapon)
			{
				FSavedLoadout L;
				L.Primary = Ch->Weapon->Primary;
				L.Pistol = Ch->Weapon->Pistol;
				L.Smokes = Ch->Weapon->Smokes;
				L.Flashes = Ch->Weapon->Flashes;
				L.Charges = Ch->Weapon->Charges;
				Saved.Add(C, L);
			}
		}
	}
	bResetLoadouts = false;

	// cleanup
	for (AController* C : M)
	{
		if (APawn* Pw = C->GetPawn())
		{
			C->UnPossess();
			Pw->Destroy();
		}
	}
	for (TActorIterator<AOPCharacter> It(W); It; ++It) It->Destroy();
	for (TActorIterator<AOPBomb> It(W); It; ++It) It->Destroy();
	for (TActorIterator<AOPGrenade> It(W); It; ++It) It->Destroy();
	for (TActorIterator<AOPSmoke> It(W); It; ++It) It->Destroy();
	for (TActorIterator<AOPCharge> It(W); It; ++It) It->Destroy();
	Bomb = nullptr;
	if (Map) Map->ResetBreakables();

	int32 Idx[3] = {0, 0, 0};
	for (AController* C : M)
	{
		AOPPlayerState* P = PS(C);
		const int32 TI = (int32)P->Team;
		SpawnPawnFor(C, P->Team, Idx[TI]++);
		AOPCharacter* Ch = Cast<AOPCharacter>(C->GetPawn());
		if (!Ch || !Ch->Weapon) continue;
		P->bAlive = true;
		Ch->Weapon->ServerResetLoadout();
		if (const FSavedLoadout* L = Saved.Find(C))
		{
			if (L->Primary != EOPWeaponId::None) Ch->Weapon->ServerGive((EOPItem)(uint8)L->Primary);
			if (L->Pistol != EOPWeaponId::None && L->Pistol != EOPWeaponId::Pistol) Ch->Weapon->ServerGive((EOPItem)(uint8)L->Pistol);
			for (int32 i = 0; i < L->Smokes; ++i) Ch->Weapon->ServerGive(EOPItem::Smoke);
			for (int32 i = 0; i < L->Flashes; ++i) Ch->Weapon->ServerGive(EOPItem::Flash);
			for (int32 i = 0; i < L->Charges; ++i) Ch->Weapon->ServerGive(EOPItem::Charge);
		}
		Ch->Weapon->ServerRefill();
	}
	Saved.Reset();
	AssignBomb();

	const double Now = G->GetServerWorldTimeSeconds();
	G->Round++;
	G->UseProgress = 0;
	G->UsePlayer = nullptr;
	G->Phase = EOPRoundPhase::Buy;
	G->PhaseEnd = Now + 12.0;
}

void AOPGameMode::CheckRoundEnd(double Now)
{
	AOPGameState* G = GS();
	if (!G) return;
	TArray<AController*> M;
	GetMembers(M);
	int32 Tot[3] = {0, 0, 0}, Alive[3] = {0, 0, 0};
	for (AController* C : M)
	{
		AOPPlayerState* P = PS(C);
		Tot[(int32)P->Team]++;
		if (P->bAlive) Alive[(int32)P->Team]++;
	}
	const int32 A = (int32)EOPTeam::Attack, D = (int32)EOPTeam::Defend;
	if (Tot[A] > 0 && Alive[D] == 0 && Tot[D] > 0) { EndRound(EOPTeam::Attack); return; }
	if (G->Phase != EOPRoundPhase::Planted && Tot[D] > 0 && Alive[A] == 0 && Tot[A] > 0) { EndRound(EOPTeam::Defend); return; }
}

void AOPGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AOPGameState* G = GS();
	if (!G || !HasAuthority() || bEditMap || bRange) return;
	const double Now = G->GetServerWorldTimeSeconds();

	switch (G->Phase)
	{
	case EOPRoundPhase::Warmup:
		// the first round waits until the local player's machine finished building its pipelines (loading screen)
		if (!OPLoading::IsLocalReady(GetWorld()) || OPBenchHold()) { if (G->PhaseEnd - Now < 1.0) G->PhaseEnd = Now + 1.5; break; }
		if (bWarmupArmed && Now >= G->PhaseEnd) StartRound();
		break;
	case EOPRoundPhase::Buy:
		TickPickup();
		if (Now >= G->PhaseEnd)
		{
			G->Phase = EOPRoundPhase::Live;
			G->PhaseEnd = Now + AOPGameState::LiveTime;
		}
		break;
	case EOPRoundPhase::Live:
		TickPickup();
		TickUse(Now);
		if (G->Phase == EOPRoundPhase::Live)
		{
			TickIdleCarrier(Now);
			CheckRoundEnd(Now);
			if (G->Phase == EOPRoundPhase::Live && Now >= G->PhaseEnd) EndRound(EOPTeam::Defend);
		}
		break;
	case EOPRoundPhase::Planted:
		if (Bomb && Now >= Bomb->ExplodeAt) { Explode(); break; }
		TickUse(Now);
		if (G->Phase == EOPRoundPhase::Planted) CheckRoundEnd(Now);
		break;
	case EOPRoundPhase::RoundEnd:
		if (Now >= G->PhaseEnd)
		{
			if (G->ScoreAttack >= 13 || G->ScoreDefend >= 13)
			{
				G->Phase = EOPRoundPhase::MatchEnd;
				G->PhaseEnd = Now + 10.0;
			}
			else
			{
				if (G->ScoreAttack + G->ScoreDefend == 12) SwapSides();
				StartRound();
			}
		}
		break;
	case EOPRoundPhase::MatchEnd:
		if (Now >= G->PhaseEnd) StartMatchFresh();
		break;
	}
}
