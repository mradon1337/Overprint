// -OPCoverShot (development only): close-ups of every cover model and pictures of the breakable walls, whole and half destroyed.
// Files go to Saved/Shots/cv_*.png and br_*.png, then the game quits.
#include "OPCoverShot.h"
#include "OPMap.h"
#include "OPMapRemap.h"
#include "OPKit.h"
#include "OPBreakable.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void UOPCoverShot::Plan(AOPMap* Map)
{
	// every cover model, one at a time, on the open floor of the garage
	const float Sx = OPMapRemap::X(101.f), Sy = OPMapRemap::Y(50.f);
	const FVector Spot((Sx - AOPMap::GW * 0.5f) * 100.f, (Sy - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ((int32)Sx, (int32)Sy));
	for (const FOPKitPiece& P : FOPKit::All())
	{
		const FString N = P.Name.ToString();
		if (!N.StartsWith(TEXT("cv_")) && N != TEXT("crate_a") && N != TEXT("crate_d") && N != TEXT("crate_e") && N != TEXT("barrel_a") && N != TEXT("stall_market")) continue;
		const FVector S = P.Size();
		const float Far = 200.f + S.X * 0.5f;   // the eye 2 m from the piece, at standing height
		FShot A; A.Name = TEXT("cv_") + N; A.Piece = P.Name; A.At = Spot + FVector(0, 0, S.Z * 0.45f);
		A.Eye = Spot + FVector(Far * 0.88f, Far * 0.52f, 165.f);
		Shots.Add(A);
	}
	// breakables: one long wall of each colour and one box
	bool Have[4] = { false, false, false, false };
	for (AOPBreakable* B : Map->GetBreakables())
	{
		if (!B) continue;
		const FVector At = B->GetActorLocation(), Sz = B->GetSize();
		const bool bBox = Sz.X < 150.f && Sz.Y < 150.f;
		const int32 V = (int32)(((uint32)FMath::RoundToInt(At.X / 100.f) / 5u + (uint32)FMath::RoundToInt(At.Y / 100.f) / 3u) % 3u);
		const int32 Slot = bBox ? 3 : V;
		if (Have[Slot]) continue;
		const FVector Thin = Sz.X < Sz.Y ? FVector(1, 0, 0) : FVector(0, 1, 0);
		FVector N = FVector::ZeroVector; float Room = 0.f;
		for (int32 s = -1; s <= 1; s += 2)
		{
			float R = 0.f;
			for (float D = 80.f; D <= 2000.f; D += 50.f)
			{
				int32 X, Y; const FVector Q = At + Thin * (float)s * D;
				if (!Map->WorldToCell(Q, X, Y)) break;
				const char C = Map->GetCell(X, Y);
				if (C != '.' && C != 'A' && C != 'B') break;
				R = D;
			}
			if (R > Room) { Room = R; N = Thin * (float)s; }
		}
		if (Room < 250.f) continue;
		Have[Slot] = true;
		const float Fz = At.Z - Sz.Z * 0.5f;
		const int32 Wi = Walls.Add(B);
		const FVector Along(Thin.Y, Thin.X, 0.f);
		const FVector Face = FVector(At.X, At.Y, 0.f);
		auto Add = [&](const TCHAR* Suf, float Dist, float Side, float EyeH, float AtH, bool bBreak)
		{
			FShot S; S.Name = FString::Printf(TEXT("br_%d%s_%s"), Slot, bBreak ? TEXT("b_broken") : TEXT("a_whole"), Suf); S.Wall = Wi; S.bBreak = bBreak;
			S.Eye = Face + N * (Dist + 12.f) + Along * Side + FVector(0, 0, Fz + EyeH); S.At = Face + FVector(0, 0, Fz + AtH); Shots.Add(S);
		};
		const float Far = FMath::Min(Room, 2000.f);
		for (int32 b = 0; b < 2; ++b)
		{
			Add(TEXT("1m"), 100.f, 0.f, 165.f, bBox ? 50.f : 160.f, b == 1);
			Add(TEXT("4m"), FMath::Min(Room, 420.f), 150.f, 165.f, bBox ? 60.f : 180.f, b == 1);
			if (!bBox) Add(TEXT("far"), Far, 60.f, 165.f, 180.f, b == 1);
		}
	}
}

void UOPCoverShot::Tick(float Dt)
{
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || W->GetTimeSeconds() < 8.f) return;
	AOPMap* Map = AOPMap::Get(W);
	if (!Map) return;
	if (!Cam)
	{
		Plan(Map);
		Cam = W->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		Cam->GetCameraComponent()->SetFieldOfView(80.f);
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	if (Index >= Shots.Num()) { T += Dt; if (T > 2.f) FPlatformMisc::RequestExit(false); return; }
	const FShot& S = Shots[Index];
	if (!bSet)
	{
		bSet = true; T = 0.f;
		if (Shown) { Shown->Destroy(); Shown = nullptr; }
		if (!S.Piece.IsNone())
			if (const FOPKitPiece* P = FOPKit::Find(S.Piece))
			{
				const FVector At(S.At.X, S.At.Y, Map->FloorZ(101, 50));
				Shown = W->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
				Shown->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Shown->GetStaticMeshComponent()->SetStaticMesh(FOPKit::LoadMesh(*P));
				Shown->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		if (S.bBreak && Walls.IsValidIndex(S.Wall))   // every time: a new round puts the walls back
			if (AOPBreakable* B = Walls[S.Wall].Get())
			{
				const FVector Sz = B->GetSize(), At = B->GetActorLocation();
				const FVector Along = Sz.X < Sz.Y ? FVector(0, 1, 0) : FVector(1, 0, 0);
				const float L = FMath::Max(Sz.X, Sz.Y);
				const float Z0 = At.Z - Sz.Z * 0.5f;
				const float H = Sz.Z;
				if (H <= 200.f) { B->ServerBreak(At + FVector(Sz.X * 0.4f, Sz.Y * 0.4f, Sz.Z * 0.35f), 45.f); B->ServerBreak(At + FVector(-Sz.X * 0.4f, Sz.Y * 0.4f, -Sz.Z * 0.1f), 30.f); B->ServerBreak(At + FVector(Sz.X * 0.4f, -Sz.Y * 0.4f, Sz.Z * 0.1f), 30.f); }
				else
				B->ServerBreak(FVector(At.X, At.Y, Z0 + FMath::Min(150.f, H * 0.6f)) + Along * (L * 0.04f), FMath::Min(62.f, L * 0.3f));
				if (H > 200.f)
				{
					B->ServerBreak(FVector(At.X, At.Y, Z0 + 250.f) - Along * (L * 0.3f), 70.f);
					B->ServerBreak(FVector(At.X, At.Y, Z0 + 60.f) + Along * (L * 0.3f), 85.f);
				}
			}
		Cam->SetActorLocationAndRotation(S.Eye, (S.At - S.Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
		return;
	}
	PC->SetViewTarget(Cam);   // the game keeps taking the view back to the pawn
	if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
	T += Dt;
	const float Wait = Index == 0 ? 8.f : (S.bBreak ? 3.5f : 1.2f);   // first picture: textures and shaders; broken walls: let the dust settle
	if (!bShot && T > Wait)
	{
		bShot = true;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (S.Name + TEXT(".png")), false, false);
	}
	if (T > Wait + 0.4f) { ++Index; bSet = false; bShot = false; T = 0.f; }
}
