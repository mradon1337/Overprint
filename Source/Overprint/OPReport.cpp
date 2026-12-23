#include "OPReport.h"
#include "OPPlayerController.h"
#include "OPMap.h"
#include "OPSettings.h"
#include "OPLoading.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"

namespace
{
	uint64 GSavedFrame = 0;
	double GSavedTime = -100.0;
	int32 GNumber = 0;
	bool GFailed = false;
	TWeakObjectPtr<ACameraActor> GViewCam;

	/** Distance along the ray to the box of this mesh placed like this, or a negative number when it misses or the camera is inside. */
	float RayBox(const FVector& O, const FVector& D, const FTransform& T, const FBox& Local)
	{
		const FVector Lo = T.InverseTransformPosition(O);
		const FVector Ld = T.InverseTransformPosition(O + D) - Lo;   // one world unit along the ray, so the parameter stays a world distance
		double Near = 0.0, Far = 1.0e9;
		if (Local.IsInsideOrOn(Lo)) return -1.f;
		for (int32 A = 0; A < 3; ++A)
		{
			if (FMath::Abs(Ld[A]) < 1.0e-9) { if (Lo[A] < Local.Min[A] || Lo[A] > Local.Max[A]) return -1.f; continue; }
			double T0 = (Local.Min[A] - Lo[A]) / Ld[A], T1 = (Local.Max[A] - Lo[A]) / Ld[A];
			if (T0 > T1) Swap(T0, T1);
			Near = FMath::Max(Near, T0); Far = FMath::Min(Far, T1);
			if (Near > Far) return -1.f;
		}
		return (float)Near;
	}

	struct FSeen { float Dist; FString What; };

	/** Mesh, size, material and place: enough to find the line of code or of the scene file that put it there. */
	FString PieceName(const UStaticMeshComponent* C, int32 Instance, const FTransform& T)
	{
		const FBox Local = C->GetStaticMesh()->GetBoundingBox();
		const FVector Size = Local.GetSize() * T.GetScale3D().GetAbs(), At = T.TransformPosition(Local.GetCenter());
		const UMaterialInterface* M = C->GetMaterial(0);
		return FString::Printf(TEXT("%s %.0fx%.0fx%.0f cm, %s, w %.0f,%.0f,%.0f [%s%s]"), *GetNameSafe(C->GetStaticMesh()), Size.X, Size.Y, Size.Z,
			*GetNameSafe(M ? M->GetMaterial() : nullptr), At.X, At.Y, At.Z, *C->GetName(), Instance >= 0 ? *FString::Printf(TEXT("#%d"), Instance) : TEXT(""));
	}

	/** What is drawn under the crosshair. Most of the dressing has no collision, so this goes by the boxes of the meshes, not by a trace. */
	FString Looked(UWorld* W, const AActor* Self, const FVector& O, const FVector& D)
	{
		TArray<FSeen> Hits;
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			UStaticMeshComponent* C = *It;
			if (C->GetWorld() != W || !C->IsRegistered() || !C->IsVisible() || !C->GetStaticMesh()) continue;
			// not the player's own body, gun and what else only they see
			if (C->bOnlyOwnerSee || (C->GetOwner() && (C->GetOwner() == Self || C->GetOwner()->GetOwner() == Self || C->GetOwner()->IsHidden()))) continue;
			if (C->FirstPersonPrimitiveType == EFirstPersonPrimitiveType::FirstPerson) continue;
			// effect pools: their shader draws something else than the mesh, so the box says nothing
			if (const UMaterialInterface* Fx = C->GetMaterial(0); Fx && Fx->GetMaterial() && Fx->GetMaterial()->GetName() == TEXT("M_Fx")) continue;
			const FBox Local = C->GetStaticMesh()->GetBoundingBox();
			if (const UInstancedStaticMeshComponent* M = Cast<UInstancedStaticMeshComponent>(C))
				for (int32 i = 0; i < M->GetInstanceCount(); ++i)
				{
					FTransform T;
					if (!M->GetInstanceTransform(i, T, true)) continue;
					const float Dist = RayBox(O, D, T, Local);
					if (Dist >= 0.f) Hits.Add({ Dist, PieceName(C, i, T) });
				}
			else
			{
				const float Dist = RayBox(O, D, C->GetComponentTransform(), Local);
				if (Dist >= 0.f) Hits.Add({ Dist, PieceName(C, -1, C->GetComponentTransform()) });
			}
		}
		Hits.Sort([](const FSeen& A, const FSeen& B) { return A.Dist < B.Dist; });
		FString Out;
		for (int32 i = 0; i < Hits.Num() && i < 3; ++i) Out += FString::Printf(TEXT("%s%s %.2f m"), i ? TEXT("; ") : TEXT(""), *Hits[i].What, Hits[i].Dist / 100.f);
		if (Out.IsEmpty()) Out = TEXT("-");
		FHitResult H;
		FCollisionQueryParams Q(TEXT("OPReport"), true, Self);
		if (W->LineTraceSingleByChannel(H, O, O + D * 100000.f, ECC_Visibility, Q))
			Out += FString::Printf(TEXT(" | kolizja: %s/%s %.2f m"), *GetNameSafe(H.GetActor() ? H.GetActor()->GetClass() : nullptr), *GetNameSafe(H.GetComponent()), H.Distance / 100.f);
		return Out;
	}
}

namespace OPReport
{
	void Save(AOPPlayerController* PC)
	{
		UWorld* W = PC ? PC->GetWorld() : nullptr;
		if (!W || !PC->PlayerCameraManager || GFrameCounter - GSavedFrame < 2) return;
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Zgloszenia"));
		IFileManager::Get().MakeDirectory(*Dir, true);
		int32 N = 1;
		while (FPaths::FileExists(Dir / FString::Printf(TEXT("zgloszenie_%03d.png"), N))) ++N;
		const FString Png = Dir / FString::Printf(TEXT("zgloszenie_%03d.png"), N);
		FScreenshotRequest::RequestScreenshot(Png, true, false);

		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		const FRotator Rot = PC->PlayerCameraManager->GetCameraRotation().GetNormalized();
		const AOPMap* Map = AOPMap::Get(W);
		const FName Area = Map ? Map->AreaName(Eye) : NAME_None;
		FString Version;
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
		const FString Line = FString::Printf(TEXT("%03d | %s | wersja %s (%s) | miejsce: %s | -OPViewAt=%.0f,%.0f,%.0f,%.1f,%.1f | pod celownikiem: %s\r\n"),
			N, *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S")), *Version, *FString(FApp::GetBuildDate()), Area.IsNone() ? TEXT("poza mapą") : *Area.ToString(),
			Eye.X, Eye.Y, Eye.Z, Rot.Pitch, Rot.Yaw, *Looked(W, PC->GetViewTarget(), Eye, Rot.Vector()));
		const bool bOk = FFileHelper::SaveStringToFile(Line, *(Dir / TEXT("zgloszenia.txt")), FFileHelper::EEncodingOptions::ForceUTF8, &IFileManager::Get(), FILEWRITE_Append);
		UE_LOG(LogTemp, Display, TEXT("OPREPORT %s %s"), bOk ? *Png : TEXT("FAILED"), *Line.TrimEnd());
		GSavedFrame = GFrameCounter; GSavedTime = FPlatformTime::Seconds(); GNumber = N; GFailed = !bOk;
	}

	FString Message()
	{
		if (GFrameCounter - GSavedFrame < 3 || FPlatformTime::Seconds() - GSavedTime > 2.5) return FString();
		return GFailed ? FString(TEXT("Nie udało się zapisać zgłoszenia")) : FString::Printf(TEXT("Zapisano zgłoszenie %d"), GNumber);
	}

	bool HoldsView() { return GViewCam.IsValid(); }

	void DevTick(AOPPlayerController* PC)
	{
#if !UE_BUILD_SHIPPING
		static FString At; static bool bAt = FParse::Value(FCommandLine::Get(), TEXT("OPViewAt="), At, false);
		static const bool bOnce = FParse::Param(FCommandLine::Get(), TEXT("OPReportOnce"));
		if (!bAt && !bOnce) return;
		UWorld* W = PC->GetWorld();
		if (!W || OPLoading::IsActive(W) || !AOPMap::Get(W)) return;
		if (bAt)
		{
			TArray<FString> V;
			At.ParseIntoArray(V, TEXT(","));
			if (V.Num() == 5)
			{
				const FVector P(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]));
				const FRotator R(FCString::Atof(*V[3]), FCString::Atof(*V[4]), 0.f);
				if (!GViewCam.IsValid() || GViewCam->GetWorld() != W)
				{
					FActorSpawnParameters S; S.ObjectFlags |= RF_Transient;
					GViewCam = W->SpawnActor<ACameraActor>(P, R, S);
					if (GViewCam.IsValid()) GViewCam->GetCameraComponent()->SetConstraintAspectRatio(false);
				}
				if (GViewCam.IsValid())
				{
					GViewCam->GetCameraComponent()->SetFieldOfView(OPFov(false));
					if (PC->GetViewTarget() != GViewCam.Get()) PC->SetViewTarget(GViewCam.Get());
				}
			}
		}
		static int32 Frames = 0;
		if (bOnce && ++Frames == 240)
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(OPS().Keys[(int32)EOPAction::Report][0], IE_Pressed, 1.f));
#endif
	}
}
