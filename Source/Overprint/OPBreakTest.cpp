// -OPBreakTest (development only): one breakable wall and one breakable box are shot through the real server path (ServerFire) and blown up with a real
// demolition charge; every block is compared with its collision and with the shot test, then a new round must bring everything back.
// Lines OPBREAKTEST ... and OPBREAKTEST RESULT PASS / FAIL in the log; with graphics also pictures Saved/Shots/bt_*.png.
// Start: <project> "/Engine/Maps/Entry?Bots=0" -game -OPBreakTest
#include "CoreMinimal.h"
#if !UE_BUILD_SHIPPING
#include "OPBreakable.h"
#include "OPCharacter.h"
#include "OPGameMode.h"
#include "OPGameState.h"
#include "OPGrenade.h"
#include "OPMap.h"
#include "OPWeaponComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace OPBreakTestNs
{
	// the real server functions are protected; a test may call them through a derived name, never by making them public
	struct FWpAcc : UOPWeaponComponent { static auto Fire() { return &FWpAcc::ServerFire; } static auto Select() { return &FWpAcc::ServerSelectSlot; } };
	struct FGmAcc : AOPGameMode { static auto Start() { return &FGmAcc::StartRound; } };
	struct FBt { TWeakObjectPtr<AOPBreakable> B; FVector N = FVector::ZeroVector; const TCHAR* Name = TEXT(""); };
	TArray<FBt> GT; int32 GI = 0, GStep = 0, GShots = 0, GBad = 0, GBefore = 0; double GAt = 0; uint16 GCount = 100; uint32 GTick = 1000; bool GNext = false, bPlaced = false, bRoundSeen = false;

	int32 Missing(const AOPBreakable* B)
	{
		const FIntVector G = B->GetGridSize(); int32 N = 0;
		for (int32 z = 0; z < G.Z; ++z) for (int32 y = 0; y < G.Y; ++y) for (int32 x = 0; x < G.X; ++x) N += !B->IsBlockSolid(x, y, z);
		return N;
	}
	/** Blocks against collision (what a player bumps into), against the shot test, and the state of the two looks. */
	void Check(UWorld* W, const FBt& T, const TCHAR* When)
	{
		AOPBreakable* B = T.B.Get(); const FIntVector G = B->GetGridSize(); const FVector S(B->GetSize());
		int32 Col = 0, Ray = 0, Look = 0; const int32 Gone = Missing(B);
		for (int32 z = 0; z < G.Z; ++z) for (int32 y = 0; y < G.Y; ++y) for (int32 x = 0; x < G.X; ++x)
		{
			const FVector C = B->GetActorLocation() - S * 0.5f + FVector(x + 0.5f, y + 0.5f, z + 0.5f) * AOPBreakable::Block;
			FVector H; const bool bRay = B->LineHit(C - FVector(0, 0, 8), C + FVector(0, 0, 8), W->GetTimeSeconds(), H);
			const bool bSolid = B->IsBlockSolid(x, y, z); Ray += bRay != bSolid;
		}
		// what a player bumps into: rays on the pawn channel through every column of blocks, from both sides; the first hit must lie on the face of the first standing block
		const int32 Ax = FMath::Abs(T.N.X) > 0.5f ? 0 : 1, Bx = 1 - Ax; int32 NCol = 0;
		for (int32 z = 0; z < G.Z; ++z) for (int32 b = 0; b < G[Bx]; ++b) for (int32 s = -1; s <= 1; s += 2)
		{
			int32 First = -1; for (int32 k = 0; k < G[Ax] && First < 0; ++k) { FIntVector I; I[Ax] = s < 0 ? k : G[Ax] - 1 - k; I[Bx] = b; I.Z = z; if (B->IsBlockSolid(I.X, I.Y, I.Z)) First = k; }
			FVector O = B->GetActorLocation() - S * 0.5f; O[Bx] += (b + 0.5f) * AOPBreakable::Block; O.Z += (z + 0.5f) * AOPBreakable::Block; O[Ax] += s < 0 ? -2.f : S[Ax] + 2.f;
			FVector E = O; E[Ax] += -s * (S[Ax] + 2.f); FHitResult H; FCollisionQueryParams Q; if (APlayerController* PC = W->GetFirstPlayerController()) Q.AddIgnoredActor(PC->GetPawn());
			const bool bAny = W->LineTraceSingleByChannel(H, O, E, ECC_Pawn, Q);
			if (bAny && H.Distance < 1.f && H.GetComponent() && H.GetComponent()->GetOwner() != B) continue;   // the target leans on masonry here: no way in from this side
			const bool bHit = bAny && H.GetComponent() && H.GetComponent()->GetOwner() == B;
			++NCol; if (bHit != (First >= 0) || (bHit && FMath::Abs(H.Distance - 2.f - First * AOPBreakable::Block) > 1.f)) ++Col;
		}
		UStaticMeshComponent* Shell = nullptr; UInstancedStaticMeshComponent* Core = B->FindComponentByClass<UInstancedStaticMeshComponent>();
		TArray<UStaticMeshComponent*> Cs; B->GetComponents(Cs); for (UStaticMeshComponent* C : Cs) if (C->GetFName() == TEXT("Shell")) Shell = C;
		const FString Mat = Shell && Shell->GetMaterial(0) && Shell->GetMaterial(0)->GetBaseMaterial() ? Shell->GetMaterial(0)->GetBaseMaterial()->GetName() : TEXT("-");
		if (!Core || Mat != (Gone ? TEXT("M_BreakShellCut") : TEXT("M_BreakShell")) || Core->IsVisible() != (Gone > 0) || B->IsDamaged() != (Gone > 0)) ++Look;
		GBad += Col + Ray + Look;
		UE_LOG(LogTemp, Display, TEXT("OPBREAKTEST %s %s: blocks %d gone %d, collision wrong %d of %d rays, shots wrong %d, look %s %s"), T.Name, When, G.X * G.Y * G.Z, Gone, Col, NCol, Ray, *Mat, Look ? TEXT("WRONG") : TEXT("ok"));
	}
	/** The player himself looks at the target from 3.8 m, for the pictures. */
	void Stand(APlayerController* PC, const FBt& T, float D)
	{
		const FVector S(T.B->GetSize()), P = T.B->GetActorLocation(); const float Fz = P.Z - S.Z * 0.5f;
		PC->GetPawn()->SetActorLocation(P * FVector(1, 1, 0) + T.N * (FMath::Min(S.X, S.Y) * 0.5f + D) + FVector(0, 0, Fz + 95.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	void Face(APlayerController* PC, const FBt& T) { const FVector S(T.B->GetSize()); PC->SetControlRotation((T.B->GetActorLocation() - FVector(0, 0, S.Z * 0.5f - FMath::Min(S.Z * 0.5f, 140.f)) - Cast<AOPCharacter>(PC->GetPawn())->GetEye()).Rotation()); }
	void Need(bool b, const TCHAR* What) { if (!b) { ++GBad; UE_LOG(LogTemp, Display, TEXT("OPBREAKTEST FAIL: %s"), What); } }
	void Shot(const FBt& T, const TCHAR* When) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/bt_%s_%s.png"), T.Name, When), false, false); }

	bool Tick(float)
	{
		UWorld* W = nullptr; for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.World() && C.World()->IsGameWorld()) W = C.World();
		if (!W || W->GetTimeSeconds() < 10.f) return true;
		AOPMap* M = AOPMap::Get(W); APlayerController* PC = W->GetFirstPlayerController(); AOPCharacter* Ch = PC ? Cast<AOPCharacter>(PC->GetPawn()) : nullptr;
		AOPGameState* GS = W->GetGameState<AOPGameState>(); AOPGameMode* GM = W->GetAuthGameMode<AOPGameMode>();
		if (!M || !Ch || !GS || !GM || !Ch->Weapon || !Ch->IsAlive())
		{
			if (W->GetTimeSeconds() > 90.f) { UE_LOG(LogTemp, Display, TEXT("OPBREAKTEST RESULT FAIL (no living player)")); FPlatformMisc::RequestExit(false); return false; }
			return true;
		}
		const double Now = W->GetTimeSeconds();
		if (GT.Num() == 0)
		{
			for (int32 k = 0; k < 2; ++k) for (AOPBreakable* B : M->GetBreakables())
			{
				if (!B || (B->GetSize().Z > 200.f) != (k == 0)) continue;
				const FVector S(B->GetSize()), P = B->GetActorLocation(), Th = S.X < S.Y ? FVector(1, 0, 0) : FVector(0, 1, 0); bool bOk = false;
				for (int32 s = -1; s <= 1 && !bOk; s += 2)
				{
					const FVector A = P + Th * (s * (FMath::Min(S.X, S.Y) * 0.5f + 5.f)); FHitResult H;
					if (W->LineTraceSingleByChannel(H, A, A + Th * (s * 420.f), ECC_Visibility)) continue;
					bool bFloor = true;   // the shooter needs a floor of the same level near the target and 4 m away
					for (float D : { 90.f, 380.f }) { const FVector F = A + Th * (s * D); if (!W->LineTraceSingleByChannel(H, F, F - FVector(0, 0, S.Z * 0.5f + 60.f), ECC_Visibility) || FMath::Abs(H.ImpactPoint.Z - (P.Z - S.Z * 0.5f)) > 25.f) bFloor = false; }
					if (!bFloor) continue;
					GT.Add({ B, Th * (float)s, k == 0 ? TEXT("wall") : TEXT("box") }); bOk = true;
				}
				if (bOk) break;
			}
			Need(GT.Num() == 2, TEXT("no wall or box with free space in front")); if (GT.Num() < 2) { FPlatformMisc::RequestExit(false); return false; }
			Stand(PC, GT[0], 380.f); GAt = Now + 1.0; return true;
		}
		if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
		if (GI >= GT.Num())
		{
			if (GStep == 0) { GStep = 1; GAt = Now + 2.0; (GM->*FGmAcc::Start())(); return true; }   // the real new round, not only the reset call
			if (Now < GAt) return true;
			if (GStep <= 2)
			{
				const FBt& T = GT[GStep - 1]; if (GStep == 1 && !bRoundSeen) for (const FBt& X : GT) { Check(W, X, TEXT("new round")); Need(Missing(X.B.Get()) == 0, TEXT("blocks missing in the new round")); }
				bRoundSeen = true;
				Face(PC, T); if (!bPlaced) { bPlaced = true; Stand(PC, T, 380.f); }
				if (Now < GAt + 1.0) return true;
				Shot(T, TEXT("4round")); ++GStep; bPlaced = false; GAt = Now + 0.5; return true;
			}
			UE_LOG(LogTemp, Display, TEXT("OPBREAKTEST RESULT %s (%d faults)"), GBad ? TEXT("FAIL") : TEXT("PASS"), GBad);
			FPlatformMisc::RequestExit(false); return false;
		}
		const FBt& T = GT[GI]; AOPBreakable* B = T.B.Get(); const FVector P = B->GetActorLocation(), S(B->GetSize());
		const float Out = FMath::Min(S.X, S.Y) * 0.5f, Fz = P.Z - S.Z * 0.5f; const FVector Al(T.N.Y, T.N.X, 0.f);
		Face(PC, T);
		if (GNext && Now > GAt - 0.8) { GNext = false; Stand(PC, T, 380.f); }
		if (Now < GAt) return true;
		switch (GStep)
		{
		case 0:
			Check(W, T, TEXT("whole")); Shot(T, TEXT("1whole"));
			Stand(PC, T, 90.f);
			Ch->Weapon->ServerGive(EOPItem::HeavyRifle); (Ch->Weapon->*FWpAcc::Select())(EOPSlot::Primary);
			GShots = 0; GBefore = Missing(B); GAt = Now + 2.5; GStep = 1; break;
		case 1:
		{
			if (!GS->CanShoot()) { if (Now > 90.0) { Need(false, TEXT("shooting never allowed")); GStep = 2; } return true; }
			const FVector E = Ch->GetEye(); const float Side = ((GShots % 4) - 1.5f) * 18.f;
			const FVector To = P * FVector(1, 1, 0) + Al * Side + FVector(0, 0, Fz + FMath::Min(S.Z * 0.6f, 130.f) + (GShots / 4) * 14.f - 14.f);
			(Ch->Weapon->*FWpAcc::Fire())(Now, FVector_NetQuantize100(E), (To - E).Rotation(), ++GCount, GTick += 40);
			GAt = Now + 0.3; if (++GShots >= 12) { GStep = 2; GAt = Now + 2.0; Stand(PC, T, 380.f); } break;
		}
		case 2:
			Check(W, T, TEXT("after 12 shots")); Need(Missing(B) > GBefore, TEXT("shots removed nothing")); Shot(T, TEXT("2shots"));
			GBefore = Missing(B); GStep = 3; GAt = Now + 0.4; break;
		case 3:
		{
			const FVector E = P * FVector(1, 1, 0) + T.N * (Out + 90.f) + Al * (S.Z > 200.f ? 70.f : 0.f) + FVector(0, 0, Fz + (S.Z > 200.f ? 120.f : 30.f));
			Need(AOPCharge::ServerPlace(Ch, E, -T.N), TEXT("charge not placed")); Stand(PC, T, 380.f);
			GStep = 4; GAt = Now + 5.0; break;
		}
		default:
			Check(W, T, TEXT("after the charge")); Need(Missing(B) > GBefore, TEXT("the charge removed nothing")); Shot(T, TEXT("3charge"));
			++GI; GStep = 0; GAt = Now + 1.5; if (GI < GT.Num()) GNext = true; break;
		}
		return true;
	}
	struct FBtStart { FBtStart() { FCoreDelegates::GetOnPostEngineInit().AddLambda([]() { if (FParse::Param(FCommandLine::Get(), TEXT("OPBreakTest"))) FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&OPBreakTestNs::Tick)); }); } } GBtStart;
}
#endif
