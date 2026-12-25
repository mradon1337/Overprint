// Dev checks of the recoil (not in the shipped game): -OPRecoilTest, -OPRecoilDump, -OPRecoilWall.
#include "OPRecoil.h"

#if !UE_BUILD_SHIPPING
#include "OPCharacter.h"
#include "OPGameState.h"
#include "OPLoading.h"
#include "OPPlayerController.h"
#include "OPVisuals.h"
#include "OPWeaponComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	const TCHAR* const RecoilNames[] = { TEXT("-"), TEXT("pistolet"), TEXT("ciezki_pistolet"), TEXT("pm"), TEXT("karabin_cichy"), TEXT("karabin_ciezki"), TEXT("snajperka") };

	float StandSpread(const FOPWeaponStats& W, float Index) { return W.SpreadStand + FMath::Min(Index * W.SpreadPerShot, W.SpreadShotMax); }

	/** Largest distance between two points. */
	double GroupSize(const TArray<FVector2D>& P)
	{
		double D = 0;
		for (int32 i = 0; i < P.Num(); ++i) for (int32 j = i + 1; j < P.Num(); ++j) D = FMath::Max(D, FVector2D::Distance(P[i], P[j]));
		return D;
	}
}

void OPRecoil::SelfTest()
{
	struct FNet { const TCHAR* Name; double Delay, Jitter, Hold; };   // s; Hold: every 2 s the packets of this long arrive together
	const FNet Nets[] = { { TEXT("0 ms"), 0, 0, 0 }, { TEXT("50 ms"), 0.05, 0, 0 }, { TEXT("100 ms +-40"), 0.1, 0.04, 0 }, { TEXT("150 ms +-60, zatory 200 ms"), 0.15, 0.06, 0.2 } };
	const double Fps[] = { 30, 60, 144, 360 };
	double Worst = 0, WorstSpread = 0; int32 Total = 0;
	for (int32 w = 1; w < (int32)EOPWeaponId::MAX; ++w)
	{
		const EOPWeaponId Id = (EOPWeaponId)w;
		const FOPWeaponStats& W = OPWeapon(Id);
		const double Interval = 60.0 / W.RPM;
		double WDeg = 0, WIdx = 0, OldDeg = 0, Spray = 0; int32 Shots = 0;
		for (const double F : Fps)
		{
			// a held trigger: every shot must sit exactly on the table at any frame rate
			{
				FState S; double Next = 0; int32 n = 0;
				for (double T = 1.0; n < W.Mag; T += 1.0 / F)
				{
					if (T < Next) continue;
					FVector2D Off; float Idx; S.Shoot(Id, Tick(T), Off, Idx);
					if (W.bAuto) Spray = FMath::Max(Spray, FVector2D::Distance(Off, W.Recoil[n]));
					Next = (Next > T - 1.0 / F) ? Next + Interval : T + Interval; ++n;
				}
			}
			for (const FNet& N : Nets)
			{
				FRandomStream Rs(w * 1000 + (int32)F);
				FState Cl, Sv, Old; FClock Clock;
				double Next = 0, Arr = 0, TriggerFlip = 1.0; bool bDown = false;
				for (double T = 1.0; T < 121.0; T += 1.0 / F)
				{
					if (T >= TriggerFlip) { bDown = !bDown; TriggerFlip = T + (bDown ? Rs.FRandRange(0.03f, 1.2f) : Rs.FRandRange(0.02f, 0.7f)); }
					if (!bDown || T < Next) continue;
					Next = (Next > T - 1.0 / F) ? Next + Interval : T + Interval;
					FVector2D Oc, Os, Oo; float Ic, Is, Io;
					const uint32 Tk = Tick(T);
					Cl.Shoot(Id, Tk, Oc, Ic);
					double A = T + N.Delay + Rs.FRandRange(-(float)N.Jitter, (float)N.Jitter);
					if (N.Hold > 0 && FMath::Fmod(T, 2.0) < N.Hold) A = FMath::FloorToDouble(T / 2.0) * 2.0 + N.Hold + N.Delay;
					Arr = FMath::Max(Arr, FMath::CeilToDouble(A * 128.0) / 128.0);   // reliable: in order, read once per server frame
					Sv.Shoot(Id, Clock.Accept(Tk, 1000.0 + Arr), Os, Is);
					Old.Shoot(Id, Tick(1000.0 + Arr), Oo, Io);                         // what v0.7.0 did: time between arrivals
					WDeg = FMath::Max(WDeg, FVector2D::Distance(Oc, Os)); WIdx = FMath::Max(WIdx, (double)FMath::Abs(Ic - Is));
					WorstSpread = FMath::Max(WorstSpread, (double)FMath::Abs(StandSpread(W, Ic) - StandSpread(W, Is)));
					OldDeg = FMath::Max(OldDeg, FVector2D::Distance(Oc, Oo)); ++Shots;
				}
			}
		}
		Worst = FMath::Max(Worst, FMath::Max(WDeg, Spray)); Total += Shots;
		UE_LOG(LogTemp, Display, TEXT("OPRECOILTEST %s: %d shots, client-server max %.6f deg, %.6f index | held trigger vs table max %.6f deg | by arrival time (before) %.3f deg"), RecoilNames[w], Shots, WDeg, WIdx, Spray, OldDeg);
	}
	// a shooter who lies about his clock (every shot 1 s after the last one)
	{
		FState S; FClock Clock; FVector2D O; float Idx = 0; uint32 T = 0; double Now = 10;
		for (int32 i = 0; i < 30; ++i) { T += 10000; Now += 0.1; S.Shoot(EOPWeaponId::HeavyRifle, Clock.Accept(T, Now), O, Idx); }
		UE_LOG(LogTemp, Display, TEXT("OPRECOILTEST faked clock: pattern position of shot 30 is %.1f (honest 29.0)"), Idx);
		if (Idx < 24.f) Worst = 99;
	}
	// mouse pulled along the pattern during a full spray, then let go: where the view ends up
	for (const double F : Fps)
	{
		const FOPWeaponStats& W = OPWeapon(EOPWeaponId::HeavyRifle);
		FState S; FPull P; FVector2D Ctrl(0, 0), Prev(0, 0); double Next = 0, MaxDrop = 0; int32 n = 0;
		for (double T = 1.0; T < 6.0; T += 1.0 / F)
		{
			const float K = S.KeepAt(Tick(T));
			const FVector2D Mouse = n < 30 && K >= 1.f ? -(S.Punch - Prev) : FVector2D::ZeroVector;
			Prev = n < 30 ? S.Punch : Prev;
			Ctrl += Mouse; Ctrl += P.Step(Mouse, S.Punch, K);
			MaxDrop = FMath::Max(MaxDrop, -(Ctrl.Y + S.Punch.Y * K));
			if (n < 30 && T >= Next) { FVector2D O; float I; P.Shot(); S.Shoot(EOPWeaponId::HeavyRifle, Tick(T), O, I); Next = T + 60.0 / W.RPM; ++n; }
		}
		UE_LOG(LogTemp, Display, TEXT("OPRECOILTEST pulled spray at %.0f fps: view ends %.3f, %.3f deg from the target, largest drop below it %.3f deg"), F, Ctrl.X, Ctrl.Y, MaxDrop);
		if (MaxDrop > 0.05) Worst = FMath::Max(Worst, MaxDrop);
	}
	UE_LOG(LogTemp, Display, TEXT("OPRECOILTEST %s: %d shots, largest difference %.6f deg, spread %.6f deg"), Worst < 0.001 && WorstSpread < 0.001 ? TEXT("PASS") : TEXT("FAIL"), Total, Worst, WorstSpread);
}

void OPRecoil::Dump()
{
	const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OPRecoilOld"));
	FString Pts = TEXT("weapon,shot,yaw,pitch,spread\n"), Grp = TEXT("weapon,dist_m,shots,none_cm,perfect_cm,human_cm,random_rms_cm,pattern_rms_cm\n");
	for (int32 w = 1; w < (int32)EOPWeaponId::MAX; ++w)
	{
		const EOPWeaponId Id = (EOPWeaponId)w;
		const FOPWeaponStats& W = OPWeapon(Id);
		for (int32 i = 0; i <= W.Mag; ++i) { const FVector2D P = At(W, (float)i); Pts += FString::Printf(TEXT("%s,%d,%.3f,%.3f,%.3f\n"), RecoilNames[w], i + 1, P.X, P.Y, StandSpread(W, (float)i)); }
		for (const double Dist : { 10.0, 25.0 })
			for (const int32 Want : { 1, 3, 10, 99 })
			{
				const int32 N = FMath::Min(Want, W.Mag);
				double Sum[3] = {}, R2 = 0, P2 = 0; int32 Cnt = 0; constexpr int32 Trials = 400;
				FRandomStream Rs(w * 77 + N);
				for (int32 t = 0; t < Trials; ++t)
				{
					TArray<FVector2D> H[3];
					// a trained hand: pulls the pattern as it was 60 ms ago, up to 8 % too much or too little, and wanders by 0.12 deg
					const double Gain = 1.0 + Rs.FRandRange(-0.08f, 0.08f);
					FVector2D Wander(0, 0);
					FState S; double T = 1.0;
					for (int32 i = 0; i < N; ++i, T += 60.0 / W.RPM)
					{
						const double Lag = T - 0.06;
						const FVector2D Seen = i > 0 ? S.Punch * (Lag >= S.Last * 1e-4 ? S.KeepAt(Tick(Lag)) : 1.0) : FVector2D::ZeroVector;
						FVector2D Off; float Idx; S.Shoot(Id, Tick(T), Off, Idx);
						Wander = Wander * 0.8 + FVector2D(Rs.FRandRange(-0.12f, 0.12f), Rs.FRandRange(-0.12f, 0.12f)) * 0.75;
						const FRotator R = Rs.VRandCone(FVector::ForwardVector, FMath::DegreesToRadians(StandSpread(W, Idx))).Rotation();
						const FVector2D Rnd(R.Yaw, R.Pitch);
						const FVector2D A[3] = { Off + Rnd, Rnd, Off - Seen * Gain + (i > 0 ? Wander : FVector2D::ZeroVector) + Rnd };
						for (int32 m = 0; m < 3; ++m) H[m].Add(FVector2D(FMath::Tan(FMath::DegreesToRadians(A[m].X)), FMath::Tan(FMath::DegreesToRadians(A[m].Y))) * Dist * 100.0);
						R2 += FMath::Square(Rnd.Size() * Dist * 1.7453); P2 += FMath::Square(Off.Size() * Dist * 1.7453); ++Cnt;
					}
					for (int32 m = 0; m < 3; ++m) Sum[m] += N > 1 ? GroupSize(H[m]) : 2.0 * H[m][0].Size();   // one shot: twice its distance from the aim point
				}
				Grp += FString::Printf(TEXT("%s,%.0f,%d,%.1f,%.1f,%.1f,%.1f,%.1f\n"), RecoilNames[w], Dist, N, Sum[0] / Trials, Sum[1] / Trials, Sum[2] / Trials, FMath::Sqrt(R2 / Cnt), FMath::Sqrt(P2 / Cnt));
			}
	}
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Recoil"), Tag = bOld ? TEXT("przed") : TEXT("po");
	const bool bOk = FFileHelper::SaveStringToFile(Pts, *(Dir / FString::Printf(TEXT("wzory_%s.csv"), *Tag))) && FFileHelper::SaveStringToFile(Grp, *(Dir / FString::Printf(TEXT("skupienia_%s.csv"), *Tag)));
	UE_LOG(LogTemp, Display, TEXT("OPRECOILDUMP %s saved=%d"), *Tag, bOk ? 1 : 0);
}

// ---------------------------------------------------------------- -OPRecoilWall: real shots of the real game at a wall high above the map

static TArray<FVector> GWallHits;
void OPRecoilWallHit(const FVector& P) { GWallHits.Add(P); }

void OPRecoilWallTick(AOPPlayerController* PC)
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("OPRecoilWall"));
	if (!bOn || !PC || !PC->HasAuthority()) return;
	UWorld* W = PC->GetWorld();
	AOPCharacter* Me = Cast<AOPCharacter>(PC->GetPawn());
	AOPGameState* GS = W->GetGameState<AOPGameState>();
	if (!Me || !Me->Weapon || !GS || !OPLoading::IsLocalReady(W)) return;
	const double Now = W->GetTimeSeconds();
	GS->PhaseEnd = GS->GetServerWorldTimeSeconds() + 30.0;   // the warm-up never ends

	struct FCase { EOPWeaponId Id; double Dist; bool bPull; };
	static TArray<FCase> Cases; static int32 Cur = -1, State = 0; static double At = 0, NextClick = 0;
	static TWeakObjectPtr<AActor> Wall; static TWeakObjectPtr<ACameraActor> Cam;
	static const FString Tag = FParse::Param(FCommandLine::Get(), TEXT("OPRecoilOld")) ? TEXT("przed") : TEXT("po");
	if (Cur < 0)
	{
		for (int32 w = 1; w < (int32)EOPWeaponId::MAX; ++w) for (const double D : { 10.0, 25.0 }) for (const bool b : { false, true }) Cases.Add({ (EOPWeaponId)w, D, b });
		Cur = 0; State = 0;
	}
	if (Cur >= Cases.Num()) return;
	const FCase& C = Cases[Cur];
	const FOPWeaponStats& St = OPWeapon(C.Id);
	const FVector Base(0.0, 0.0, 9000.0 + Cur * 1200.0);   // a fresh place each time: bullet marks of the last case stay behind
	const FVector Aim = Base + FVector(C.Dist * 100.0, 0.0, 0.0);   // the point aimed at: middle of the head

	auto Block = [](AActor* A, const FVector& P, const FVector& Size, const FLinearColor& Col, UStaticMesh* M, bool bCollide)
	{
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(A);
		S->SetStaticMesh(M); S->SetMobility(EComponentMobility::Movable);
		S->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bCollide) S->SetCollisionResponseToAllChannels(ECR_Block);
		if (!A->GetRootComponent()) A->SetRootComponent(S); else S->SetupAttachment(A->GetRootComponent());
		S->SetUsingAbsoluteLocation(true); S->SetUsingAbsoluteScale(true);
		S->RegisterComponent(); S->SetWorldLocation(P); S->SetWorldScale3D(Size / 100.0);
		for (int32 i = 0; i < S->GetNumMaterials(); ++i) S->SetMaterial(i, OPFlat(S, Col));
		S->SetCastShadow(false);
	};

	if (State >= 3 && Cam.IsValid()) PC->SetViewTarget(Cam.Get());   // the controller asks for the own view again every frame

	switch (State)
	{
	case 0:
	{
		if (Wall.IsValid()) Wall->Destroy();
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
		Wall = A;
		Block(A, Aim + FVector(10.0, 0.0, 250.0), FVector(20.0, 1400.0, 900.0), FLinearColor(0.30f, 0.31f, 0.40f), OPCube(), true);
		Block(A, Base + FVector(0.0, 0.0, -200.0), FVector(300.0, 300.0, 40.0), FLinearColor(0.2f, 0.2f, 0.25f), OPCube(), true);
		for (int32 i = -6; i <= 6; ++i) Block(A, Aim + FVector(-0.2, i * 100.0, 250.0), FVector(0.4, 1.0, 900.0), FLinearColor(0.42f, 0.44f, 0.55f), OPCube(), false);
		for (int32 i = -1; i <= 6; ++i) Block(A, Aim + FVector(-0.2, 0.0, i * 100.0), FVector(0.4, 1400.0, 1.0), FLinearColor(0.42f, 0.44f, 0.55f), OPCube(), false);
		// a standing man behind the aim point, sizes of the hit boxes
		Block(A, Aim + FVector(-0.5, 0.0, -80.0), FVector(0.5, 54.0, 128.0), FLinearColor(0.16f, 0.17f, 0.24f), OPCube(), false);
		Block(A, Aim + FVector(-0.5, 0.0, 0.0), FVector(0.5, 28.0, 30.0), FLinearColor(0.12f, 0.12f, 0.18f), OPCube(), false);
		Me->SetActorLocation(Base + FVector(0.0, 0.0, -180.0 + 92.0), false, nullptr, ETeleportType::TeleportPhysics);
		if (C.Id == EOPWeaponId::HeavyPistol) { if (Me->Weapon->Pistol != C.Id) Me->Weapon->ServerGive(EOPItem::HeavyPistol); Me->Weapon->SelectSlot(EOPSlot::Pistol); }
		else if (C.Id != EOPWeaponId::Pistol) { if (Me->Weapon->Primary != C.Id) Me->Weapon->ServerGive((EOPItem)(uint8)C.Id); Me->Weapon->SelectSlot(EOPSlot::Primary); }
		Me->Weapon->ServerRefill();
		GWallHits.Reset(); NextClick = 0;
		PC->SetViewTarget(Me);
		At = Now + 1.5; State = 1;
		break;
	}
	case 1:
	{
		if (Now < At) { PC->SetControlRotation((Aim - Me->GetEye()).Rotation()); if (C.Id == EOPWeaponId::Sniper && Now > At - 0.5 && !Me->Weapon->IsScoped()) Me->Weapon->SetScope(true); return; }
		const FVector2D Off = Me->Weapon->GetRecoilOffset();
		if (C.bPull && GWallHits.Num() < St.Mag) PC->SetControlRotation((Aim - Me->GetEye()).Rotation() + FRotator(-Off.Y, -Off.X, 0.0));   // perfect hand: what is left is the random part
		const bool bMore = Me->Weapon->GetAmmo() > 0 && GWallHits.Num() < St.Mag;
		if (St.bAuto) Me->Weapon->SetTrigger(bMore);
		else if (bMore && Now >= NextClick) { Me->Weapon->SetTrigger(true); Me->Weapon->SetTrigger(false); NextClick = Now + 0.02; }   // spamming
		if (!bMore) { Me->Weapon->SetTrigger(false); At = Now + 1.0; State = 2; }
		break;
	}
	case 2:
	{
		if (Now < At) return;
		const FRotator Want = (Aim - Me->GetEye()).Rotation(), Got = PC->GetControlRotation();
		TArray<FVector2D> H; for (const FVector& P : GWallHits) H.Add(FVector2D(P.Y - Aim.Y, P.Z - Aim.Z));
		TArray<FVector2D> H3(H.GetData(), FMath::Min(3, H.Num())), H10(H.GetData(), FMath::Min(10, H.Num()));
		UE_LOG(LogTemp, Display, TEXT("OPRECOILWALL %s %s %.0fm pull=%d shots=%d first=%.1fcm group3=%.1f group10=%.1f all=%.1f cm | view after recovery %.2f, %.2f deg from the target"), *Tag, RecoilNames[(int32)C.Id], C.Dist, C.bPull ? 1 : 0,
			H.Num(), H.Num() ? H[0].Size() : -1.0, GroupSize(H3), GroupSize(H10), GroupSize(H), FMath::FindDeltaAngleDegrees(Want.Yaw, Got.Yaw), FMath::FindDeltaAngleDegrees(Want.Pitch, Got.Pitch));
		if (AActor* A = Wall.Get())
		{
			const double R = C.Dist > 15.0 ? 7.0 : 4.5;
			for (const FVector& P : GWallHits) Block(A, P - FVector(1.5, 0, 0), FVector(1.0, R, R), FLinearColor(1.f, 0.70f, 0.25f), OPSphere(), false);
			// the table itself, small and white, without the random part
			for (int32 i = 0; i < FMath::Min(St.Mag, H.Num()); ++i)
			{
				const FVector2D T = C.bPull ? FVector2D::ZeroVector : OPRecoil::At(St, (float)i);
				Block(A, Aim + FVector(-3.0, FMath::Tan(FMath::DegreesToRadians(T.X)) * C.Dist * 100.0, FMath::Tan(FMath::DegreesToRadians(T.Y)) * C.Dist * 100.0), FVector(0.6, R * 0.35, R * 0.35), FLinearColor(1.f, 1.f, 1.f), OPSphere(), false);
			}
		}
		const double Up = FMath::Tan(FMath::DegreesToRadians(St.Recoil.Last().Y)) * C.Dist * 100.0, High = C.bPull ? 230.0 : FMath::Max(230.0, Up + 200.0);
		if (!Cam.IsValid()) Cam = W->SpawnActor<ACameraActor>();
		Cam->GetCameraComponent()->SetFieldOfView(60.f); Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		Cam->SetActorLocationAndRotation(Aim + FVector(-High * 0.5 / FMath::Tan(FMath::DegreesToRadians(18.0)), 0.0, High * 0.5 - 160.0), FRotator::ZeroRotator);
		PC->SetViewTarget(Cam.Get());
		if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
		At = Now + 0.5; State = 3;
		break;
	}
	case 3:
		if (Now < At) return;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Recoil/sciana_%s_%.0fm_%s_%s.png"), RecoilNames[(int32)C.Id], C.Dist, C.bPull ? TEXT("sciaganie") : TEXT("bez"), *Tag), false, false);
		At = Now + 0.5; State = 4;
		break;
	default:
		if (Now < At) return;
		State = 0;
		if (++Cur >= Cases.Num()) { UE_LOG(LogTemp, Display, TEXT("OPRECOILWALL done")); PC->ConsoleCommand(TEXT("quit")); }
	}
}
#endif
