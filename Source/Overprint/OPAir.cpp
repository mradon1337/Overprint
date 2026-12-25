#include "OPAir.h"
#include "OPLanterns.h"
#include "OPMapEdit.h"
#include "OPMap.h"
#include "OPSettings.h"
#include "OPVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace OPAirImpl
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> GCards[2];   // 0 lantern glow, 1 haze

	struct FCard { FVector C; FVector2D Half; FLinearColor Col; float Seed; };

	void Fill(UInstancedStaticMeshComponent* I, const TArray<FCard>& Cards)
	{
		TArray<FTransform> T; T.Reserve(Cards.Num());
		for (const FCard& C : Cards) T.Add(FTransform(FQuat::Identity, C.C, FVector(C.Half.X / 50.f, C.Half.X / 50.f, 1.f)));
		I->AddInstances(T, false, true, false);
		for (int32 i = 0; i < Cards.Num(); ++i)
		{
			const FCard& C = Cards[i];
			const float D[9] = { (float)C.C.X, (float)C.C.Y, (float)C.C.Z, (float)C.Half.X, (float)C.Half.Y, C.Col.R, C.Col.G, C.Col.B, C.Seed };
			I->SetCustomData(i, MakeArrayView(D, 9), false);
		}
		I->MarkRenderStateDirty();
	}

	UInstancedStaticMeshComponent* MakeCards(AActor* Owner, USceneComponent* Root, const TCHAR* Mat, const TArray<FCard>& Cards)
	{
		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Mat, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Plane || !M || !Cards.Num()) return nullptr;
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Owner);
		I->SetStaticMesh(Plane); I->SetMaterial(0, M);
		I->SetMobility(EComponentMobility::Static);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->bDisableCollision = true;
		I->SetGenerateOverlapEvents(false); I->SetCastShadow(false); I->SetCanEverAffectNavigation(false); I->bFillCollisionUnderneathForNavmesh = false;
		I->NumCustomDataFloats = 9;
		I->SetupAttachment(Root); I->RegisterComponent();
		Fill(I, Cards);
		return I;
	}

	/** Azimuth x elevation picture of what the water at C sees: sky, moon, lit house fronts with windows, lanterns. */
	UTexture2D* PaintMirror(AOPMap* Map, const FVector& C, const TArray<FOPLanternGlow>& Glows, const TArray<FOPLampDesc>& Lamps)
	{
		constexpr int32 W = 512, H = 128;
		TArray<FLinearColor> Px; Px.SetNumUninitialized(W * H);
		TArray<float> WallTop, WallDist; WallTop.Init(0.f, W); WallDist.Init(1e9f, W);
		const FVector Moon = -FRotator(-30.f, 188.f, 0.f).Vector();
		auto Hash = [](uint32 A, uint32 B) { uint32 K = A * 73856093u ^ B * 19349663u; K ^= K >> 13; K *= 0x5bd1e995u; K ^= K >> 15; return (K & 0xFFFF) / 65536.f; };
		for (int32 x = 0; x < W; ++x)
		{
			const float Az = (x + 0.5f) / W * 2.f * PI - PI; const FVector D(FMath::Cos(Az), FMath::Sin(Az), 0.f);
			float Floor = C.Z - 100.f, Top = 0.f, Dist = 1e9f;   // the first wall and its height; higher houses behind it are left to the town
			for (float S = 100.f; S < 4500.f; S += 25.f)
			{
				int32 X, Y; if (!Map->WorldToCell(C + D * S, X, Y)) break;
				if (Map->GetCell(X, Y) != '#') { Floor = Map->FloorZ(X, Y); continue; }
				Dist = S; Top = Floor + FMath::Max(4, Map->BuildingHeightM(X, Y)) * 100.f; break;
			}
			WallDist[x] = Dist; WallTop[x] = Dist < 1e8f ? FMath::Atan2(Top - C.Z, Dist) : 0.f;
			TArray<const FOPLampDesc*, TInlineAllocator<64>> Near;
			const FVector Hit = C + D * Dist;
			if (Dist < 1e8f) for (const FOPLampDesc& L : Lamps) if (FVector::DistSquaredXY(FVector(L.Pos), Hit) < FMath::Square(L.RadiusM * 100.f)) Near.Add(&L);
			for (int32 y = 0; y < H; ++y)
			{
				const float El = (y + 0.5f) / H * PI * 0.5f; FLinearColor Q;
				if (El < WallTop[x])
				{
					const float Z = C.Z + FMath::Tan(El) * Dist;
					const FVector P(Hit.X, Hit.Y, Z);
					FLinearColor E(0.035f, 0.045f, 0.105f);
					for (const FOPLampDesc* L : Near)
					{
						const float R = FVector::Dist(FVector(L->Pos), P) / (L->RadiusM * 100.f);
						if (R < 1.f) E += L->Color * (FMath::Square(1.f - R) * 0.09f);
					}
					Q = FLinearColor(0.42f, 0.38f, 0.36f) * E * 0.35f;   // the lit walls stay in the background: navy water, golden lanterns
					// windows: one amber opening in some 3 x 3 m bays
					const float U = (FMath::Abs(D.X) > FMath::Abs(D.Y) ? Hit.Y : Hit.X) / 300.f, V = (Z - Floor) / 300.f;
					const float Fu = FMath::Frac(U), Fv = FMath::Frac(V);
					if (V > 1.f && Fu > 0.34f && Fu < 0.66f && Fv > 0.22f && Fv < 0.70f && Hash(FMath::FloorToInt(U) + 500, FMath::FloorToInt(V)) > 0.55f) Q = FLinearColor(0.80f, 0.34f, 0.07f);
				}
				else if (El > 1.08f) Q = FLinearColor(0.020f, 0.017f, 0.022f);   // the little roof over the well
				else
				{
					const FVector Dir(D.X * FMath::Cos(El), D.Y * FMath::Cos(El), FMath::Sin(El));
					const float Ang = FMath::Acos(FMath::Clamp((float)FVector::DotProduct(Dir, Moon), -1.f, 1.f));
					Q = FMath::Lerp(FLinearColor(0.060f, 0.075f, 0.19f), FLinearColor(0.012f, 0.020f, 0.080f), FMath::SmoothStep(0.f, 1.2f, El));
					Q += FLinearColor(0.16f, 0.20f, 0.36f) * FMath::Exp(-FMath::Max(Ang - 0.07f, 0.f) * 9.f);
					if (Ang < 0.075f) Q = FLinearColor(1.5f, 1.6f, 1.8f);
				}
				Q.A = 1.f; Px[y * W + x] = Q;
			}
		}
		int32 NDrawn = 0;
		for (const FOPLanternGlow& G : Glows)
		{
			const FVector D = G.Pos - C; const float Flat = D.Size2D(), Len = D.Size();
			if (D.Z < 20.f || Len > 3500.f || D.Z > Flat * 1.85f) continue;   // too far, or hidden by the roof of the well
			const float Az = FMath::Atan2(D.Y, D.X), El = FMath::Atan2(D.Z, Flat);
			const int32 Cx = FMath::Clamp(FMath::FloorToInt((Az + PI) / (2.f * PI) * W), 0, W - 1), Cy = FMath::FloorToInt(El / (PI * 0.5f) * H);
			if (Flat > WallDist[Cx] && El < WallTop[Cx]) continue;   // behind a house
			const float Ry = FMath::Max(G.Radius * 2.6f / Len / (PI * 0.5f) * H, 1.6f), Rx = FMath::Min(FMath::Max(G.Radius * 1.6f / FMath::Max(Flat, 30.f) / (2.f * PI) * W, 1.0f), W * 0.5f);
			const int32 Bx = FMath::Min(FMath::CeilToInt(Rx * 3.f), W / 2 - 1), By = FMath::CeilToInt(Ry * 3.f);
			for (int32 j = -By; j <= By; ++j) for (int32 i = -Bx; i <= Bx; ++i)
			{
				const int32 Y = Cy + j; if (Y < 0 || Y >= H) continue;
				const float R = FMath::Sqrt(FMath::Square(i / Rx) + FMath::Square(j / Ry));
				FLinearColor& Q = Px[Y * W + ((Cx + i + W) % W)];
				const float Core = 1.f - FMath::SmoothStep(0.75f, 1.25f, R);
				Q = FMath::Lerp(Q, FLinearColor(1.f, 0.24f + 0.45f * G.Color.G, 0.35f * G.Color.B) * 2.6f, Core) + G.Color * (0.07f * FMath::Square(FMath::Max(0.f, 1.f - R / 3.f)) * (1.f - Core));
			}
			++NDrawn;
		}
		UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_FloatRGBA);
		if (!T) return nullptr;
		T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = TA_Wrap; T->AddressY = TA_Clamp; T->NeverStream = true;
		FFloat16Color* Data = (FFloat16Color*)T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		for (int32 i = 0; i < W * H; ++i) Data[i] = FFloat16Color(Px[i]);
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		T->UpdateResource();
		UE_LOG(LogTemp, Display, TEXT("OPAIR mirror %dx%d at (%.0f,%.0f,%.0f): %d lanterns"), W, H, C.X, C.Y, C.Z, NDrawn);
		return T;
	}
}

namespace OPAir
{
	using namespace OPAirImpl;

	void SetLevel(int32 Level)
	{
		for (int32 i = 0; i < 2; ++i) if (UInstancedStaticMeshComponent* I = GCards[i].Get()) I->SetVisibility(Level > i);
	}

	static void Collect(AOPMap* Map, const TArray<FOPLanternGlow>& Glows, const TArray<FOPLampDesc>& Lamps, TArray<FCard>& Glow, TArray<FCard>& Haze)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("OPNoGlow")))
		{
			for (const FOPLanternGlow& G : Glows)
			{
				const float R = FMath::Min(44.f + G.Radius * 2.6f, 300.f);
				Glow.Add({ G.Pos, FVector2D(R, R), FLinearColor(1.f, 0.30f + G.Color.G * 0.52f, 0.05f + G.Color.B * 0.45f) * 0.34f,   // more green than the paper: over the blue sky pure amber would turn rose
					 (float)FMath::Frac(G.Pos.X * 0.0137f + G.Pos.Y * 0.0071f) });
			}
			for (const FOPLampDesc& L : Lamps)   // under the strings: wide, thin, wholly above the players
			{
				const FVector P(L.Pos); int32 X, Y;
				if (L.RadiusM < 5.f || !Map->WorldToCell(P, X, Y) || P.Z - Map->FloorZ(X, Y) < 330.f) continue;
				if (Haze.ContainsByPredicate([&](const FCard& C) { return FVector::Dist(C.C, P) < 420.f; })) continue;
				Haze.Add({ FVector(P.X, P.Y, FMath::Max(P.Z, Map->FloorZ(X, Y) + 420.f)), FVector2D(430.f, 170.f), FLinearColor(1.f, 0.64f, 0.24f) * 0.030f, (float)FMath::Frac(P.X * 0.0031f + P.Y * 0.0057f) });
			}
		}
	}

	void Refresh(AOPMap* Map)
	{
		TArray<FOPLanternGlow> Glows; TArray<FOPLampDesc> Lamps; if (!Map || !OPMapEdit::EditedGlows(Glows) || !OPMapEdit::EditedLamps(Lamps)) return;
		TArray<FCard> C[2]; Collect(Map, Glows, Lamps, C[0], C[1]);
		for (int32 i = 0; i < 2; ++i) if (UInstancedStaticMeshComponent* I = GCards[i].Get()) { I->ClearInstances(); if (C[i].Num()) Fill(I, C[i]); }
	}

	bool HasGlowAt(const FVector& P)
	{
		const UInstancedStaticMeshComponent* I = GCards[0].Get(); FTransform T;
		for (int32 k = 0; I && k < I->GetInstanceCount(); ++k) if (I->GetInstanceTransform(k, T, true) && FVector::DistSquared(T.GetLocation(), P) < 25.0) return true;
		return false;
	}

	void Build(AActor* Owner, USceneComponent* Root, AOPMap* Map)
	{
		if (!Owner || !Root || !Map) return;
		const double T0 = FPlatformTime::Seconds();
		TArray<FOPLanternGlow> Glows; OPLanterns::Glows(Map, Glows);
		TArray<FOPLampDesc> Lamps; OPLanterns::Lamps(Map, Lamps); OPMapEdit::EditedLamps(Lamps);
		TArray<FCard> Glow, Haze; Collect(Map, Glows, Lamps, Glow, Haze);
		GCards[0] = MakeCards(Owner, Root, TEXT("/Game/Kit/Materials/M_Glow.M_Glow"), Glow);
		GCards[1] = MakeCards(Owner, Root, TEXT("/Game/Kit/Materials/M_Glow.M_Glow"), Haze);
		SetLevel(OPLookLevel());

		// water: every surface of the well shares one mirror
		int32 NWater = 0; UMaterialInstanceDynamic* Mid = nullptr;
		TArray<UInstancedStaticMeshComponent*> Comps; Owner->GetComponents(Comps);
		for (UInstancedStaticMeshComponent* I : Comps)
			for (int32 s = 0; s < I->GetNumMaterials(); ++s)
			{
				UMaterialInterface* M = I->GetMaterial(s);
				if (!M || !M->GetName().StartsWith(TEXT("MI_Kit_Water")) || I->GetInstanceCount() < 1) continue;
				if (!Mid)
				{
					FTransform T; I->GetInstanceTransform(0, T, true);
					const FVector C = T.GetLocation() + FVector(0.f, 0.f, 5.f);
					Mid = UMaterialInstanceDynamic::Create(M, Owner);
					if (UTexture2D* Tex = PaintMirror(Map, C, Glows, Lamps)) Mid->SetTextureParameterValue(TEXT("Mirror"), Tex);
					Mid->SetVectorParameterValue(TEXT("MirrorPos"), FLinearColor(C.X, C.Y, C.Z, 1.f));
				}
				I->SetMaterial(s, Mid); ++NWater;
			}
		UE_LOG(LogTemp, Display, TEXT("OPAIR %d glows, %d haze cards, %d water surfaces in %.1f ms"), Glow.Num(), Haze.Num(), NWater, (FPlatformTime::Seconds() - T0) * 1000.0);
	}
}
