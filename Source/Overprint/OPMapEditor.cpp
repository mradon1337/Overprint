// Map editor: camera, picking, moving, adding, undo, saving. The screen is in OPMapEditorUi.cpp, the data in OPMapEdit.cpp.
#include "OPMapEditor.h"
#include "OPAir.h"
#include "Components/PointLightComponent.h"
#include "Engine/Texture2D.h"
#include "OPMapNames.h"
#include "OPMap.h"
#include "OPEnv.h"
#include "OPKit.h"
#include "OPKitNature.h"
#include "OPLight.h"
#include "OPLoading.h"
#include "OPPlayerController.h"
#include "OPSettings.h"
#include "OPVisuals.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "StaticMeshResources.h"

using namespace OPMapEdit;

namespace
{
	TUniquePtr<FOPMapEditor> GEditor3; TWeakObjectPtr<UWorld> GEditorWorld;
	FVector GLastEye = FVector::ZeroVector; FRotator GLastDir = FRotator::ZeroRotator; bool GHasLast = false;
}

FOPMapEditor* FOPMapEditor::Get(const UWorld* W) { return GEditor3 && W && GEditorWorld.Get() == W ? GEditor3.Get() : nullptr; }

void FOPMapEditor::Open(UWorld* W, AOPMap* InMap, const FString& LoadError, bool bFromAutosave)
{
	static bool bExitHook = false;
	if (!bExitHook) { bExitHook = true; FCoreDelegates::OnEnginePreExit.AddLambda([]() { FOPMapEditor::Close(); }); }
	GEditor3 = MakeUnique<FOPMapEditor>(); GEditorWorld = W;
	FOPMapEditor& E = *GEditor3;
	E.World = W; E.Map = InMap; E.bEverLost = bFromAutosave;
	if (!LoadError.IsEmpty()) E.Say(FString::Printf(TEXT("Nie wczytano zapisu: %s. Pokazuję oryginalną mapę."), *LoadError), true);
	else if (!bFromAutosave && FPaths::FileExists(AutoPath())) E.AskAutosave();
}

void FOPMapEditor::Close()
{
	if (!GEditor3) return;
	FOPMapEditor& E = *GEditor3;
	E.DropGhost(); E.CancelGrab();
	GLastEye = E.Eye; GLastDir = E.Dir; GHasLast = true;
	FString Err; if (E.bBuilt && E.Dirty()) OPMapEdit::Save(AutoPath(), false, Err);
	GEditor3.Reset(); GEditorWorld = nullptr;
}

void FOPMapEditor::Built()
{
	if (!GEditor3) return;
	FOPMapEditor& E = *GEditor3; AOPMap* M = E.Map.Get(); if (!M) return;
	E.bBuilt = true; E.bFirst = !HasSave();
	int32 N = 0, Nc = 0; for (const FItem& I : Doc()) { N += I.Cover >= 0; Nc += I.Layer == LCover; }
	for (const FOPNatPiece& P : OPKitNaturePieces()) if (OPMapNames::CategoryOf(FName(P.Name)) >= 0) { FPal& A = E.Pal.AddDefaulted_GetRef(); A.Piece = FName(P.Name); }
	for (const FOPKitPiece& P : FOPKit::All()) if (OPMapNames::CategoryOf(P.Name) >= 0) { FPal& A = E.Pal.AddDefaulted_GetRef(); A.Piece = P.Name; }
	{ FPal& A = E.Pal.AddDefaulted_GetRef(); A.Piece = NLight; }
	for (FPal& A : E.Pal) { A.Name = OPMapNames::Piece(A.Piece); A.Cat = OPMapNames::CategoryOf(A.Piece); A.Find = OPMapNames::Plain(A.Name + TEXT(" ") + OPMapNames::Category(A.Cat) + TEXT(" ") + A.Piece.ToString()); }
	E.Pal.StableSort([](const FPal& A, const FPal& B) { return A.Cat != B.Cat ? A.Cat < B.Cat : OPMapNames::Plain(A.Name) < OPMapNames::Plain(B.Name); });
	const FTransform Sp = M->GetSpawn(EOPTeam::Attack, 0);
	E.Eye = GHasLast ? GLastEye : Sp.GetLocation() + FVector(0, 0, 260.f); E.Dir = GHasLast ? GLastDir : FRotator(-8.f, Sp.Rotator().Yaw, 0.f);
	if (LayoutNotice()) E.Say(FString::Printf(TEXT("Zapis pochodzi ze starszej mapy (układ %d); położenia przeliczono na nową."), LayoutNotice()));
	UE_LOG(LogTemp, Display, TEXT("OPEDITOR ready: %d parts, %d covers of %d parts, palette %d"), Doc().Num(), Nc, N, E.Pal.Num());
}

// ------------------------------------------------------------------------------------------------ camera

void FOPMapEditor::ApplyCamera()
{
	ACameraActor* C = Cam.Get();
	if (!C)
	{
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		C = World->SpawnActor<ACameraActor>(Eye, Dir, P); if (!C) return;
		C->GetCameraComponent()->SetConstraintAspectRatio(false); Cam = C;
	}
	C->GetCameraComponent()->SetFieldOfView(OPFov(false));
	C->SetActorLocationAndRotation(Eye, Dir);
	if (PC->GetViewTarget() != C) PC->SetViewTarget(C);
	Focal = W * 0.5f / FMath::Tan(FMath::DegreesToRadians(OPFov(false) * 0.5f));
}

bool FOPMapEditor::Project(const FVector& P, FVector2D& Out) const
{
	const FVector V = Dir.UnrotateVector(P - Eye); if (V.X < 4.0) return false;
	Out = FVector2D(W * 0.5 + V.Y / V.X * Focal, H * 0.5 - V.Z / V.X * Focal); return true;
}
bool FOPMapEditor::ProjectLine(FVector A, FVector B, FVector2D& Pa, FVector2D& Pb) const
{
	FVector Va = Dir.UnrotateVector(A - Eye), Vb = Dir.UnrotateVector(B - Eye);
	if (Va.X < 5.0 && Vb.X < 5.0) return false;
	if (Va.X < 5.0) Va = FMath::Lerp(Vb, Va, (Vb.X - 5.0) / (Vb.X - Va.X)); else if (Vb.X < 5.0) Vb = FMath::Lerp(Va, Vb, (Va.X - 5.0) / (Va.X - Vb.X));
	auto P = [&](const FVector& V) { return FVector2D(W * 0.5 + V.Y / V.X * Focal, H * 0.5 - V.Z / V.X * Focal); };
	Pa = P(Va); Pb = P(Vb);
	const double Far = 4.0 * FMath::Max(W, H);
	if (Pa.GetAbsMax() > Far || Pb.GetAbsMax() > Far) return false;
	return !(FMath::Max(Pa.X, Pb.X) < 0 || FMath::Min(Pa.X, Pb.X) > W || FMath::Max(Pa.Y, Pb.Y) < 0 || FMath::Min(Pa.Y, Pb.Y) > H);
}
void FOPMapEditor::Ray(const FVector2D& M, FVector& O, FVector& D) const
{
	O = Eye; D = Dir.RotateVector(FVector(1.0, (M.X - W * 0.5) / Focal, (H * 0.5 - M.Y) / Focal)).GetSafeNormal();
}

void FOPMapEditor::Look(float DX, float DY)
{
	if (!bLook) return;
	const float K = 0.022f * OPS().Sens;
	Dir.Yaw = FRotator::NormalizeAxis(Dir.Yaw + DX * K);
	Dir.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Dir.Pitch) + DY * K * (OPS().bInvertY ? -1.f : 1.f), -89.f, 89.f);
}

void FOPMapEditor::FocusSel()
{
	if (!Sel.Num()) return;
	FBox B(ForceInit); for (int32 Id : Sel) B += WorldBox(Doc()[Id]);
	if (!B.IsValid) return;
	Eye = B.GetCenter() - Dir.Vector() * FMath::Clamp(B.GetExtent().Size() * 2.6, 120.0, 4000.0);
}

// ------------------------------------------------------------------------------------------------ geometry of parts

UStaticMesh* FOPMapEditor::MeshOf(FName P) const
{
	if (P == FName(TEXT("$cube")) || P == NCord) return OPCube();
	if (P == FName(TEXT("$cyl"))) return OPCylinder();
	if (P == FName(TEXT("$cone"))) return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (const FOPKitPiece* K = FOPKit::Find(P)) return FOPKit::LoadMesh(*K);
	if (const FOPNatPiece* N = OPKitFind(*P.ToString())) return OPKitLoadMesh(*N);
	return nullptr;
}

const FOPMapEditor::FSoup* FOPMapEditor::SoupOf(UStaticMesh* M)
{
	if (!M) return nullptr;
	if (const TSharedPtr<FSoup>* F = Soups.Find(M)) return F->Get();
	TSharedPtr<FSoup> Sp = MakeShared<FSoup>(); Soups.Add(M, Sp);
	const FStaticMeshRenderData* RD = M->GetRenderData();
	if (!RD || !RD->LODResources.Num()) return Sp.Get();
	const FStaticMeshLODResources& L = RD->LODResources[FMath::Min(1, RD->LODResources.Num() - 1)];
	const FPositionVertexBuffer& V = L.VertexBuffers.PositionVertexBuffer; const FIndexArrayView I = L.IndexBuffer.GetArrayView();
	if (!V.GetNumVertices() || !V.GetVertexData() || !I.Num()) return Sp.Get();   // no CPU copy: the bounds box is used
	TMap<FIntVector, int32> Weld; TArray<int32> Re; Re.SetNumUninitialized(V.GetNumVertices());
	for (uint32 i = 0; i < V.GetNumVertices(); ++i)
	{
		const FVector3f P = V.VertexPosition(i); const FIntVector Q(FMath::RoundToInt(P.X * 20.f), FMath::RoundToInt(P.Y * 20.f), FMath::RoundToInt(P.Z * 20.f));
		int32& Ix = Weld.FindOrAdd(Q, -1); if (Ix < 0) Ix = Sp->V.Add(P); Re[i] = Ix;
	}
	TMap<uint64, int32> Ed;
	for (int32 i = 0; i + 2 < I.Num(); i += 3)
	{
		const FIntVector T(Re[I[i]], Re[I[i + 1]], Re[I[i + 2]]); if (T.X == T.Y || T.Y == T.Z || T.X == T.Z) continue;
		const int32 Ti = Sp->T.Add(T);
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 A = FMath::Min(T[k], T[(k + 1) % 3]), B = FMath::Max(T[k], T[(k + 1) % 3]); const uint64 Key = ((uint64)A << 32) | (uint32)B;
			if (int32* F = Ed.Find(Key)) { if (Sp->E[*F].T1 < 0) Sp->E[*F].T1 = Ti; } else Ed.Add(Key, Sp->E.Add({ A, B, Ti, -1 }));
		}
	}
	return Sp.Get();
}

FBox FOPMapEditor::WorldBox(const FItem& I) const
{
	if (I.Layer == LCover)
	{
		TArray<FIntVector> Cs; CoverCells(I.Cur, Cs); FBox B(ForceInit);
		for (const FIntVector& C : Cs) { FVector P = AOPMap::GetCellCenter(C.X, C.Y); P.Z = I.Cur.T.GetLocation().Z; B += FBox(P - FVector(50, 50, 0), P + FVector(50, 50, C.Z == 'C' ? 200 : (C.Z == 'F' ? 120 : 100))); }
		return B;
	}
	FVector Mn, Mx; if (!Bounds(I.Piece, Mn, Mx)) return FBox(I.Cur.T.GetLocation() - FVector(20), I.Cur.T.GetLocation() + FVector(20));
	return FBox(Mn, Mx).TransformBy(I.Cur.T);
}

/** Ray against one part: its box first, then its triangles. */
bool FOPMapEditor::RayItem(const FItem& I, const FVector& O, const FVector& D, double MaxT, double& T, FVector& N)
{
	FVector Mn, Mx; if (!Bounds(I.Piece, Mn, Mx)) return false;
	const FVector Sc = I.Cur.T.GetScale3D(); if (Sc.GetAbsMin() < 1e-5) return false;
	{
		const FVector C = I.Cur.T.TransformPosition((Mn + Mx) * 0.5) - O; const double R = ((Mx - Mn) * 0.5 * Sc.GetAbs()).Size() + 6.0, A = FVector::DotProduct(C, D);
		if (A < -R || A - R > MaxT || C.SizeSquared() - A * A > R * R) return false;
	}
	// into the part's own frame; the parameter along the ray stays in world cm because the direction is not normalised again
	const FVector Lo = I.Cur.T.InverseTransformPosition(O), Ld = I.Cur.T.InverseTransformVector(D);
	const FVector Pad = FVector(2.5) / Sc.GetAbs();   // thin things (cords, painted signs) can still be hit
	double T0 = 0, T1 = MaxT; int32 Ax = -1; double Sg = 1;
	for (int32 a = 0; a < 3; ++a)
	{
		const double Lw = Mn[a] - Pad[a], Hi = Mx[a] + Pad[a];
		if (FMath::Abs(Ld[a]) < 1e-12) { if (Lo[a] < Lw || Lo[a] > Hi) return false; continue; }
		double A = (Lw - Lo[a]) / Ld[a], B = (Hi - Lo[a]) / Ld[a]; double Sn = -1; if (A > B) { Swap(A, B); Sn = 1; }
		if (A > T0) { T0 = A; Ax = a; Sg = Sn; } T1 = FMath::Min(T1, B); if (T0 > T1) return false;
	}
	auto BoxHit = [&]() { T = T0; FVector L = FVector::ZeroVector; if (Ax >= 0) L[Ax] = Sg; else L = -Ld.GetSafeNormal(); N = I.Cur.T.GetRotation().RotateVector(L); return Ax >= 0; };
	const FVector Sz = (Mx - Mn) * Sc.GetAbs();
	const FSoup* Sp = SoupOf(MeshOf(I.Piece));
	if (!Sp || !Sp->T.Num() || Sz.GetMin() < 6.0 || (Sz.X < 25.0) + (Sz.Y < 25.0) + (Sz.Z < 25.0) >= 2) return BoxHit();
	bool bAny = false; double Best = T1 + 1e-6;
	const FVector3f Of(Lo), Df(Ld); const float Eps = 1e-12f;
	for (const FIntVector& Tr : Sp->T)
	{
		const FVector3f& A = Sp->V[Tr.X]; const FVector3f E1 = Sp->V[Tr.Y] - A, E2 = Sp->V[Tr.Z] - A, Pv = FVector3f::CrossProduct(Df, E2);
		const float Det = FVector3f::DotProduct(E1, Pv); if (FMath::Abs(Det) < Eps) continue;
		const float Inv = 1.f / Det; const FVector3f Tv = Of - A; const float U = FVector3f::DotProduct(Tv, Pv) * Inv; if (U < 0.f || U > 1.f) continue;
		const FVector3f Qv = FVector3f::CrossProduct(Tv, E1); const float V = FVector3f::DotProduct(Df, Qv) * Inv; if (V < 0.f || U + V > 1.f) continue;
		const double Tt = FVector3f::DotProduct(E2, Qv) * Inv; if (Tt < 0.5 || Tt >= Best) continue;
		Best = Tt; bAny = true;
		const FVector Ln = FVector(FVector3f::CrossProduct(E1, E2)) / Sc;   // normals take the inverse scale
		N = I.Cur.T.GetRotation().RotateVector(Ln).GetSafeNormal(); if (FVector::DotProduct(N, D) > 0) N = -N;
	}
	if (bAny) T = Best;
	return bAny;
}

static bool OPEdBackground(const FItem& I)   // painted house fronts, paving: not meant to be grabbed by a click
{
	return !I.bAdded && (I.Piece == FName(TEXT("$cube")) || I.Piece == FName(TEXT("$cyl"))) && I.Cur.T.GetScale3D().GetAbsMax() > 1.3;
}

FOPMapEditor::FRayHit FOPMapEditor::Cast(const FVector& O, const FVector& D, const TSet<int32>& Skip, bool bWorld)
{
	FRayHit R;
	if (bWorld)
	{
		FHitResult Hr; FCollisionQueryParams Q(SCENE_QUERY_STAT(OPMapEditor), false);
		if (World->LineTraceSingleByChannel(Hr, O, O + D * 30000.0, ECC_Visibility, Q)) { R.bHit = true; R.T = Hr.Distance; R.P = Hr.ImpactPoint; R.N = Hr.ImpactNormal; }
	}
	const TArray<FItem>& Dc = Doc();
	for (int32 i = 0; i < Dc.Num(); ++i)
	{
		const FItem& I = Dc[i]; if (I.Cur.bGone || I.Layer == LLight || I.Layer == LCover || I.Piece == NCord || Skip.Contains(i)) continue;
		double T; FVector N; if (!RayItem(I, O, D, FMath::Min(R.T, 30000.0), T, N) || T >= R.T) continue;
		R.bHit = true; R.T = T; R.N = N; R.P = O + D * T; R.Id = i;
	}
	return R;
}

int32 FOPMapEditor::PickAt(const FVector2D& M)
{
	const TArray<FItem>& Dc = Doc(); FVector O, D; Ray(M, O, D);
	double Wall = 1e12;
	{ FHitResult Hr; FCollisionQueryParams Q(SCENE_QUERY_STAT(OPMapEditor), false); if (World->LineTraceSingleByChannel(Hr, O, O + D * 30000.0, ECC_Visibility, Q)) Wall = Hr.Distance + 30.0; }
	if (bIcons)   // light marks lie over everything
	{
		int32 Best = -1; double Bd = FMath::Square(13.0 * S);
		for (int32 i = 0; i < Dc.Num(); ++i)
		{
			if (Dc[i].Layer != LLight || Dc[i].Cur.bGone) continue;
			const FVector P = Dc[i].Cur.T.GetLocation(); FVector2D Sp; if (FVector::DistSquared(P, Eye) > FMath::Square(2000.0) || !Project(P, Sp)) continue;
			const double Q = FVector2D::DistSquared(Sp, M); if (Q < Bd) { Bd = Q; Best = i; }
		}
		if (Best >= 0)   // the dot in the middle of a lantern: the lantern is meant (its light has a button of its own)
		{
			int32 Lan = -1; double Lt = 1e12;
			for (int32 i = 0; i < Dc.Num(); ++i) { double T; FVector N; if (!Dc[i].Cur.bGone && Dc[i].Cover < 0 && IsLantern(Dc[i].Piece) && RayItem(Dc[i], O, D, FMath::Min(Lt, 2500.0), T, N) && T < Lt) { Lt = T; Lan = i; } }
			return Lan >= 0 && Lt < Wall ? Lan : Best;
		}
	}
	int32 Best = -1; double Bt = FMath::Min(Wall, 30000.0);
	for (int32 i = 0; i < Dc.Num(); ++i)
	{
		const FItem& I = Dc[i]; if (I.Cur.bGone || I.Layer == LLight || I.Layer == LCover) continue;
		double T; FVector N; if (RayItem(I, O, D, Bt, T, N) && T < Bt) { Bt = T; Best = i; }
	}
	if (Best >= 0 && Dc[Best].Cover >= 0) return Dc[Best].Cover;   // a crate is taken with everything that lies on it
	return Best >= 0 && OPEdBackground(Dc[Best]) ? -1 : Best;
}

bool FOPMapEditor::IsLantern(FName P) const
{
	const FString N = P.ToString();
	return N == TEXT("lan_round") || N == TEXT("lan_tall") || N == TEXT("lan_box") || N == TEXT("nb_box") || N == TEXT("nb_mini") || N == TEXT("lan_string") || N == TEXT("candles") || N == TEXT("na_great_lantern") || N == TEXT("wall_lamp")
		|| N == TEXT("nb_wheel") || N == TEXT("nb_fish") || N == TEXT("nb_lotus") || N == TEXT("lamp_span_a") || N == TEXT("dt_drying") || N == TEXT("stall_market") || N == TEXT("cv_rack") || N.StartsWith(TEXT("Lights_"));
}

bool FOPMapEditor::OutAxis(FName P, FVector& A) const
{
	if (const FOPKitPiece* K = FOPKit::Find(P))
	{
		if (!K->Has(EOPKitTag::Wall) || K->Has(EOPKitTag::Cover | EOPKitTag::Roof | EOPKitTag::Arch | EOPKitTag::Bridge) || K->BMin.Y < -30.0) return false;
		A = FVector::YAxisVector; return true;
	}
	if (const FOPNatPiece* N = OPKitFind(*P.ToString())) if (N->Has(OPKit_Wall)) { A = FVector::XAxisVector; return true; }
	return false;
}

// ------------------------------------------------------------------------------------------------ document

void FOPMapEditor::Hide(FItem& I)
{
	if (UInstancedStaticMeshComponent* C = I.Comp.Get())
	{
		C->UpdateInstanceTransform(I.Inst, FTransform(FQuat::Identity, I.Cur.T.GetLocation(), FVector(0.0001)), true, true, true);
		if (I.bOwnComp) Free.FindOrAdd(C->ComponentTags.Num() ? C->ComponentTags[0].ToString() : FString()).Add(I.Inst);
	}
}

/** Brings the drawn instance in line with the document. */
void FOPMapEditor::Redraw(int32 Id)
{
	FItem& I = Doc()[Id];
	if (I.Layer == LLight || I.Layer == LLantern || IsLantern(I.Piece)) bGlowDirty = true;
	if (I.Layer == LLight || I.Layer == LCover) return;
	UInstancedStaticMeshComponent* C = I.Comp.Get();
	const bool bNat = IsNature(I.Piece);
	const bool bSame = C && I.DrawnS0 == I.Cur.S0 && I.DrawnS1 == I.Cur.S1 && I.DrawnVar == I.Cur.Var;
	if (C && bSame && !(I.Cur.bGone && I.bOwnComp))
	{
		C->UpdateInstanceTransform(I.Inst, I.Cur.bGone ? FTransform(FQuat::Identity, I.Cur.T.GetLocation(), FVector(0.0001)) : I.Cur.T, true, true, true);
		if (C->NumCustomDataFloats >= 3) { const float D[3] = { I.Cur.Tint.R, I.Cur.Tint.G, I.Cur.Tint.B }; C->SetCustomData(I.Inst, MakeArrayView(D, 3), true); }
		return;
	}
	if (C) { Hide(I); I.Comp = nullptr; I.Inst = -1; }
	if (I.Cur.bGone) return;
	// other materials, or a new part: components of the editor, one per look
	const FString Key = FString::Printf(TEXT("%s|%s|%s|%d"), *I.Piece.ToString(), *I.Cur.S0.ToString(), *I.Cur.S1.ToString(), I.Cur.Var);
	C = Own.FindRef(Key).Get(); int32 Inst = -1;
	AActor* Owner = nullptr; for (TActorIterator<AOPEnv> It(World.Get()); It; ++It) { Owner = *It; break; }
	if (!Owner) return;
	if (!C)
	{
		if (bNat)
		{
			FOPKitScatter Sc(Owner, Owner->GetRootComponent());
			if (!Sc.Add(*I.Piece.ToString(), I.Cur.T, I.Cur.Var, 0)) return;
			Sc.Flush(); C = Sc.Created[0].Num() ? Sc.Created[0][0] : nullptr; Inst = 0;
		}
		else if (UStaticMesh* M = MeshOf(I.Piece))
		{
			C = NewObject<UInstancedStaticMeshComponent>(Owner);
			C->SetStaticMesh(M); C->SetLODDistanceScale(FOPKit::FullLodRange(I.Piece.ToString()) ? 1.f : 0.5f);
			if (I.Piece == NCord) C->SetMaterial(0, OPFlat(Owner, FLinearColor(0.10f, 0.08f, 0.12f, 0.f)));
			if (!I.Cur.S0.IsNone()) if (UMaterialInterface* Mt = FOPKit::Material(I.Cur.S0)) C->SetMaterial(0, Mt);
			if (!I.Cur.S1.IsNone()) if (UMaterialInterface* Mt = FOPKit::Material(I.Cur.S1)) C->SetMaterial(1, Mt);
			C->SetMobility(EComponentMobility::Static); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->bDisableCollision = true;
			C->SetGenerateOverlapEvents(false); C->SetCastShadow(I.Layer == LTown); C->SetCanEverAffectNavigation(false); C->NumCustomDataFloats = 3;
			C->SetupAttachment(Owner->GetRootComponent()); C->RegisterComponent();
		}
		if (!C) return;
		C->ComponentTags = { FName(*Key) }; Own.Add(Key, C);
	}
	if (Inst < 0)
	{
		TArray<int32>* Fr = Free.Find(FName(*Key).ToString());
		if (Fr && Fr->Num()) { Inst = Fr->Pop(); C->UpdateInstanceTransform(Inst, I.Cur.T, true, true, true); }
		else Inst = C->AddInstance(I.Cur.T, true);
	}
	if (C->NumCustomDataFloats >= 3) { const float D[3] = { I.Cur.Tint.R, I.Cur.Tint.G, I.Cur.Tint.B }; C->SetCustomData(Inst, MakeArrayView(D, 3), true); }
	Bind(Id, C, Inst); I.bOwnComp = true;
}

// ---- covers

void FOPMapEditor::Members(int32 U, TArray<int32>& Out) const { const TArray<FItem>& Dc = Doc(); for (int32 i = 0; i < Dc.Num(); ++i) if (Dc[i].Cover == U && !Dc[i].Cur.bGone) Out.Add(i); }

FString FOPMapEditor::NameOf(int32 Id) const
{
	const FItem& I = Doc()[Id]; if (I.Layer != LCover) return OPMapNames::Piece(I.Piece);
	TArray<int32> M; Members(Id, M); FName Best; double Bv = 0;
	for (int32 m : M) { const FItem& P = Doc()[m]; const double V = WorldBox(P).GetVolume(); if (OPMapNames::CategoryOf(P.Piece) >= 0 && V > Bv) { Bv = V; Best = P.Piece; } }
	return Best.IsNone() ? FString(TEXT("Osłona")) : OPMapNames::Piece(Best);
}

bool FOPMapEditor::AxisOk(int32 A) const
{
	if (Mode != EMode::Turn && Drag == EDrag::None) { FVector P; if (PivotOf(P) && FMath::Abs(FVector::DotProduct(AxisDir(A), (P - Eye).GetSafeNormal())) > 0.9) return false; }   // points at the eye: a dot over the part
	if (CoverSel() < 0) return true;
	return Mode == EMode::Move ? A < 2 : (Mode == EMode::Turn && A == 2);
}

double FOPMapEditor::AxisFrom(int32 A) const
{
	FVector P; if (!PivotOf(P)) return 0; const FVector D = AxisDir(A); double M = 0;
	for (int32 Id : Sel) { const FBox B = WorldBox(Doc()[Id]); if (!B.IsValid) continue; for (int32 k = 0; k < 8; ++k) M = FMath::Max(M, FVector::DotProduct(FVector((k & 1) ? B.Max.X : B.Min.X, (k & 2) ? B.Max.Y : B.Min.Y, (k & 4) ? B.Max.Z : B.Min.Z) - P, D)); }
	return FMath::Min(M, FVector::Dist(P, Eye) * 0.45);
}

void FOPMapEditor::CarryGrab(const FLook& Unit)
{
	const FLook Was = Grab[0].Was; FLook N = Unit; FitCover(Map.Get(), N);
	if (N.Same(Doc()[Grab[0].Id].Cur)) return;
	Doc()[Grab[0].Id].Cur = N;
	for (int32 i = 1; i < Grab.Num(); ++i) { FItem& I = Doc()[Grab[i].Id]; I.Cur = Grab[i].Was; I.Cur.T = Carry(Grab[i].Was.T, Was.T, N.T); I.Cur.bGone = N.bGone; Redraw(Grab[i].Id); }
	CoverWhy.Reset(); ApplyCovers(Map.Get(), CoverWhy);
}

void FOPMapEditor::RefreshCovers()
{
	FString Why; if (!ApplyCovers(Map.Get(), Why)) UE_LOG(LogTemp, Warning, TEXT("OPEDITOR covers not applied: %s"), *Why);
	Map->BuildCovers();
	for (TActorIterator<AOPEnv> It(World.Get()); It; ++It) { It->BuildAOTexture(); break; }
}

void FOPMapEditor::CoverChange(const FString& Name, TFunctionRef<void(FLook&)> Fn)
{
	BeginGrab(); FLook N = Grab[0].Was; Fn(N); CoverWhy.Reset(); CarryGrab(N); Drag = EDrag::Surface; EndGrab(Name);
}

int32 FOPMapEditor::AddItem(FName Piece, uint8 Layer, const FLook& L)
{
	FItem I; I.Piece = Piece; I.Layer = Layer; I.bAdded = true; I.Base = L; I.Cur = L; I.Cur.bGone = true; I.Id = Doc().Num();
	return Doc().Add(I);
}

/** Things that go along: the lights of a lantern (each light belongs to the nearest one), the lantern on a bracket. */
void FOPMapEditor::Attached(const TArray<int32>& Of, TArray<int32>& Out) const
{
	const TArray<FItem>& Dc = Doc(); TSet<int32> In(Of);
	auto Centre = [&](int32 i) { return WorldBox(Dc[i]).GetCenter(); };
	TArray<int32> Lan, More;
	for (int32 i = 0; i < Dc.Num(); ++i) if (!Dc[i].Cur.bGone && IsLantern(Dc[i].Piece)) Lan.Add(i);
	for (int32 b : Of)
		if (Dc[b].Piece == FName(TEXT("lan_bracket")) || Dc[b].Piece == FName(TEXT("lan_post")))
		{
			const FVector Hook = Dc[b].Cur.T.TransformPosition(Dc[b].Piece == FName(TEXT("lan_post")) ? FVector(0, 45, 300) : FVector(0, 48, 0));
			for (int32 l : Lan) if (!In.Contains(l) && FVector::Dist(Dc[l].Cur.T.GetLocation(), Hook) < 25.0) { More.Add(l); In.Add(l); break; }
		}
	Out.Append(More);
	bool bAny = false; for (int32 i : In) if (IsLantern(Dc[i].Piece)) { bAny = true; break; }
	if (!bAny) return;
	for (int32 i = 0; i < Dc.Num(); ++i)
	{
		if (Dc[i].Layer != LLight || Dc[i].Cur.bGone || In.Contains(i)) continue;
		const FVector P = Dc[i].Cur.T.GetLocation(); int32 Best = -1; double Bd = FMath::Square(170.0);
		for (int32 l : Lan) { const double Q = FVector::DistSquared(Centre(l), P); if (Q < Bd) { Bd = Q; Best = l; } }
		if (Best >= 0 && In.Contains(Best)) Out.Add(i);
	}
}
TArray<int32> FOPMapEditor::Moving() const
{
	TArray<int32> R = Sel, A; if (CoverSel() >= 0) Members(Sel[0], R);
	Attached(R, A); R.Append(A); return R;
}

void FOPMapEditor::Push(FStep&& St)
{
	St.C.RemoveAll([](const FChange& C) { return C.Before.Same(C.After); });
	if (!St.C.Num()) return;
	if (Undo.Num() < SavedAt) bEverLost = true;   // the saved state lies on a branch that is gone now
	Redo.Reset(); Undo.Add(MoveTemp(St)); bLightOld = true; bDidMove = true;
}
void FOPMapEditor::Apply(const FStep& St, bool bBack)
{
	bool bCov = false; for (const FChange& C : St.C) { Doc()[C.Id].Cur = bBack ? C.Before : C.After; Redraw(C.Id); bCov |= Doc()[C.Id].Layer == LCover; }
	if (bCov) RefreshCovers();
	Sel.RemoveAll([](int32 Id) { return Doc()[Id].Cur.bGone; }); Hover = -1; bLightOld = true;
}
void FOPMapEditor::DoUndo() { DropGhost(); CancelGrab(); if (!Undo.Num()) { Say(TEXT("Nie ma czego cofać.")); return; } FStep St = Undo.Pop(); Apply(St, true); Say(TEXT("Cofnięto: ") + St.Name); Redo.Add(MoveTemp(St)); }
void FOPMapEditor::DoRedo() { DropGhost(); CancelGrab(); if (!Redo.Num()) { Say(TEXT("Nie ma czego ponowić.")); return; } FStep St = Redo.Pop(); Apply(St, false); Say(TEXT("Ponowiono: ") + St.Name); Undo.Add(MoveTemp(St)); }

/** One change of the selection as one undo step. */
void FOPMapEditor::Edit(const FString& Name, TFunctionRef<void(FItem&)> Fn, bool bWithAttached)
{
	if (!Sel.Num() || CoverSel() >= 0) return;
	FStep St; St.Name = Name;
	for (int32 Id : (bWithAttached ? Moving() : Sel)) { FItem& I = Doc()[Id]; const FLook Was = I.Cur; Fn(I); if (I.Cur.Same(Was)) continue; St.C.Add({ Id, Was, I.Cur }); Redraw(Id); }
	Push(MoveTemp(St));
}
void FOPMapEditor::SetSel(const FString& Name, TFunction<void(FItem&)> Fn) { Edit(Name, [&](FItem& I) { Fn(I); }, false); }

void FOPMapEditor::Select(int32 Id, bool bAdd)
{
	Pop = 0; EndType(true);
	const bool bCov = CoverSel() >= 0 || (Id >= 0 && Doc()[Id].Layer == LCover);
	if (bAdd && bCov && Sel.Num() && Id >= 0) { Say(TEXT("Osłony zaznacza się pojedynczo.")); bAdd = false; }
	if (!bAdd) { Sel.Reset(); if (Id >= 0) Sel.Add(Id); return; }
	if (Id < 0) return;
	if (Sel.Contains(Id)) Sel.Remove(Id); else Sel.Add(Id);
}

void FOPMapEditor::Remove()
{
	const int32 N = Sel.Num(); if (!N) return;
	const FString Nm = N == 1 ? NameOf(Sel[0]) : FString::Printf(TEXT("%d elementów"), N);
	const int32 Before = Undo.Num();
	if (CoverSel() >= 0) CoverChange(TEXT("usunięcie osłony"), [](FLook& L) { L.bGone = true; }); else
	Edit(TEXT("usunięcie"), [](FItem& I) { I.Cur.bGone = true; }, true);
	if (Undo.Num() > Before) { Sel.Reset(); Hover = -1; Say(FString::Printf(TEXT("Usunięto: %s (Ctrl+Z cofa)"), *Nm)); }
}

void FOPMapEditor::Duplicate(bool bOffset)
{
	if (!Sel.Num()) return;
	const int32 Cv = CoverSel(); if (Cv >= 0) bOffset = false;
	const TArray<int32> From = Moving(); const int32 Own1 = Sel.Num();
	FVector Off = FVector::ZeroVector;
	if (bOffset)
	{
		const FVector R = FRotationMatrix(FRotator(0.f, Dir.Yaw, 0.f)).GetUnitAxis(EAxis::Y);   // along the axis closest to "right"
		const FVector A = FMath::Abs(R.X) > FMath::Abs(R.Y) ? FVector(FMath::Sign(R.X), 0, 0) : FVector(0, FMath::Sign(R.Y), 0);
		FBox B(ForceInit); for (int32 Id : Sel) B += WorldBox(Doc()[Id]);
		Off = A * FMath::Clamp(FVector::DotProduct(B.GetSize(), A.GetAbs()) + 10.0, 30.0, 600.0);
	}
	FStep St; St.Name = TEXT("kopia"); TArray<int32> New;
	for (int32 i = 0; i < From.Num(); ++i)
	{
		const FItem Src = Doc()[From[i]]; FLook L = Src.Cur; L.T.AddToTranslation(Off);
		const uint8 Lay = Src.Layer == LLight || Src.Layer == LCover ? Src.Layer : (Src.Piece == NCord ? LLantern : (IsNature(Src.Piece) ? LGreen : LTown));
		const int32 Id = AddItem(Src.Piece, Lay, L); FLook Gone = L; Gone.bGone = true;
		if (Cv >= 0 && Src.Cover == Cv) { Doc()[Id].bCov = true; Doc()[Id].Cover = New[0]; }   // a light above it stays an ordinary light
		Doc()[Id].Cur = L; St.C.Add({ Id, Gone, L }); if (Cv < 0) Redraw(Id); if (i < Own1) New.Add(Id);
	}
	if (Cv >= 0)   // the nearest place where it may stand
	{
		const FVector R = FRotationMatrix(FRotator(0.f, Dir.Yaw, 0.f)).GetUnitAxis(EAxis::Y); TArray<FVector> Try;
		for (int32 y = -7; y <= 7; ++y) for (int32 x = -7; x <= 7; ++x) if (x || y) Try.Add(FVector(x, y, 0) * 100.0);
		Try.Sort([&](const FVector& A, const FVector& B) { return A.Size() - 0.4 * FVector::DotProduct(A, R) < B.Size() - 0.4 * FVector::DotProduct(B, R); });
		const FLook Was = St.C[0].After; FString Why; bool bOk = false;
		for (const FVector& T : Try) { FLook N = Was; N.T.AddToTranslation(T); FitCover(Map.Get(), N); Doc()[New[0]].Cur = N; if (ApplyCovers(Map.Get(), Why)) { bOk = true; break; } }
		if (!bOk) { for (const FChange& C : St.C) Doc()[C.Id].Cur.bGone = true; Say(TEXT("W pobliżu nie ma miejsca na kopię tej osłony."), true); return; }
		for (int32 i = 0; i < St.C.Num(); ++i) { FItem& I = Doc()[St.C[i].Id]; if (i) I.Cur.T = Carry(St.C[i].After.T, Was.T, Doc()[New[0]].Cur.T); St.C[i].After = I.Cur; I.Base = I.Cur; Redraw(St.C[i].Id); }
		RefreshCovers();
	}
	Push(MoveTemp(St)); Sel = New;
}

void FOPMapEditor::ResetSel()
{
	if (const int32 C = CoverSel(); C >= 0) { if (!Doc()[C].bAdded) { const FLook B = Doc()[C].Base; CoverChange(TEXT("przywrócenie osłony"), [&](FLook& L) { L = B; }); } return; }
	Edit(TEXT("przywrócenie części"), [](FItem& I) { if (!I.bAdded) I.Cur = I.Base; }, true);
}

void FOPMapEditor::TurnBy(float Deg)
{
	if (Ghost.Num()) { GhostYaw = FRotator::NormalizeAxis(Doc()[Ghost[0]].Layer == LCover ? FMath::RoundToFloat(GhostYaw / 90.f) * 90.f + (Deg > 0 ? 90.f : -90.f) : GhostYaw + Deg); return; }
	if (CoverSel() >= 0) { CoverChange(TEXT("obrót osłony"), [&](FLook& L) { L.T.SetRotation(FQuat(FRotator(0.0, L.T.Rotator().Yaw + (Deg > 0 ? 90.0 : -90.0), 0.0))); }); return; }
	FVector P; if (!PivotOf(P)) return;
	const FQuat Q(FVector::UpVector, FMath::DegreesToRadians(Deg));
	Edit(TEXT("obrót"), [&](FItem& I) { I.Cur.T.SetLocation(P + Q.RotateVector(I.Cur.T.GetLocation() - P)); I.Cur.T.SetRotation((Q * I.Cur.T.GetRotation()).GetNormalized()); }, true);
}
void FOPMapEditor::Nudge(const FVector& D)
{
	if (CoverSel() >= 0)
	{
		if (FMath::Abs(D.Z) > 0.0) Say(TEXT("Osłona zawsze stoi na podłodze.")); else CoverChange(TEXT("przesunięcie osłony"), [&](FLook& L) { L.T.AddToTranslation(D.GetSafeNormal() * 100.0); });
		return;
	}
	Edit(TEXT("przesunięcie"), [&](FItem& I) { I.Cur.T.AddToTranslation(D); }, true);
}

// ------------------------------------------------------------------------------------------------ dragging

bool FOPMapEditor::PivotOf(FVector& P) const
{
	if (!Sel.Num()) return false;
	if (Sel.Num() == 1) { P = Doc()[Sel[0]].Cur.T.GetLocation(); return true; }
	P = FVector::ZeroVector; for (int32 Id : Sel) P += Doc()[Id].Cur.T.GetLocation(); P /= Sel.Num(); return true;
}
FVector FOPMapEditor::AxisDir(int32 A) const
{
	FVector D = FVector::ZeroVector; D[A] = 1.0;
	return (bLocal || Mode == EMode::Size) && Sel.Num() == 1 ? (Drag == EDrag::None || Drag == EDrag::Press || !Grab.Num() ? Doc()[Sel[0]].Cur.T.GetRotation() : Grab[0].Was.T.GetRotation()).RotateVector(D) : D;
}
/** Where along the axis line the mouse is. */
double FOPMapEditor::AxisT(const FVector& P, const FVector& A) const
{
	FVector O, D; Ray(Mouse, O, D);
	const FVector R = O - P; const double B = FVector::DotProduct(A, D), Den = 1.0 - B * B; if (Den < 1e-4) return 0.0;
	return (FVector::DotProduct(R, A) - FVector::DotProduct(R, D) * B) / Den;
}

bool FOPMapEditor::OnPlane(const FVector2D& M, const FVector& P, const FVector& N, FVector& Out) const
{
	FVector O, D; Ray(M, O, D); const double Dn = FVector::DotProduct(D, N); if (FMath::Abs(Dn) < 0.03) return false;
	const double T = FVector::DotProduct(P - O, N) / Dn; if (T < 0 || T > 20000.0) return false;
	Out = O + D * T; return true;
}
bool FOPMapEditor::Floats(const FItem& I) const
{
	FVector Ax, Mn, Mx; if (I.Layer == LLight || I.Piece == NCord) return true;
	return !OutAxis(I.Piece, Ax) && Bounds(I.Piece, Mn, Mx) && Mx.Z < 6.0 && Mn.Z < -20.0;
}

void FOPMapEditor::BeginGrab()
{
	Grab.Reset(); PivotOf(Pivot);
	for (int32 Id : Moving()) Grab.Add({ Id, Doc()[Id].Cur });
	CoverWhy.Reset(); if (CoverSel() >= 0) Map->SetCoverCollision(false);   // its own box must not be in the way of the mouse
}
void FOPMapEditor::CancelGrab()
{
	const bool bCov = Grab.Num() && Doc()[Grab[0].Id].Layer == LCover;
	for (const FGrab& G : Grab) { Doc()[G.Id].Cur = G.Was; Redraw(G.Id); }
	Grab.Reset(); Drag = EDrag::None; CoverWhy.Reset(); if (bCov) RefreshCovers();
}
void FOPMapEditor::EndGrab(const FString& Name)
{
	const bool bCov = Grab.Num() && Doc()[Grab[0].Id].Layer == LCover;
	if (bCov && !CoverWhy.IsEmpty()) { Say(TEXT("Osłona nie może tu stać: ") + CoverWhy + TEXT("."), true); CancelGrab(); return; }
	FStep St; St.Name = Name; for (const FGrab& G : Grab) St.C.Add({ G.Id, G.Was, Doc()[G.Id].Cur });
	Grab.Reset(); Drag = EDrag::None; Push(MoveTemp(St)); if (bCov) RefreshCovers();
}

void FOPMapEditor::PutOn(FItem& I, const FVector& P0, const FVector& N, float Yaw, bool bKeepYaw)
{
	FVector Mn(-10), Mx(10), Ax, P = P0; Bounds(I.Piece, Mn, Mx);
	const FVector Sc = I.Cur.T.GetScale3D(); const bool bWallPiece = OutAxis(I.Piece, Ax), bHang = !bWallPiece && Mx.Z < 6.0 && Mn.Z < -20.0;
	FQuat Q = bKeepYaw ? I.Cur.T.GetRotation() : FQuat(FRotator(0.f, Yaw, 0.f));
	const double Low = Mn.Z * Sc.Z;
	if (FMath::Abs(N.Z) < 0.6)   // on a wall
	{
		const FVector Nh = FVector(N.X, N.Y, 0).GetSafeNormal(), T(-Nh.Y, Nh.X, 0);
		if (GridCm > 0) { const double U = FVector::DotProduct(P, T); P += T * (Snap(U) - U); P.Z = Snap(P.Z); }
		if (bWallPiece) Q = FQuat(FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(Nh.Y, Nh.X) - FMath::Atan2(Ax.Y, Ax.X)), 0.0));
		else
		{
			double Back = 0; for (int32 k = 0; k < 4; ++k) Back = FMath::Max(Back, -FVector::DotProduct(Q.RotateVector(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, 0) * Sc), Nh));
			P += Nh * (Back + 1.0);
			if (!bHang && I.Layer != LLight)   // stands on the floor in front of the wall
			{
				FHitResult Hr; FCollisionQueryParams Qp(SCENE_QUERY_STAT(OPMapEditor), false);
				if (World->LineTraceSingleByChannel(Hr, P + FVector(0, 0, 5), P - FVector(0, 0, 3000), ECC_Visibility, Qp)) P.Z = Hr.ImpactPoint.Z;
				P.Z -= Low;
			}
		}
	}
	else
	{
		P.X = Snap(P.X); P.Y = Snap(P.Y);
		if (N.Z < 0) P.Z -= bHang ? 0.0 : Mx.Z * Sc.Z;
		else if (I.Layer == LLight) P.Z += 200.0;
		else P.Z += bHang ? FMath::Max((double)GhostHang, -Low + 5.0) : -Low;
	}
	I.Cur.T.SetLocation(P); I.Cur.T.SetRotation(Q.GetNormalized());
}

void FOPMapEditor::UpdateDrag()
{
	if (Drag == EDrag::Press)
	{
		if (!bPressSel || FVector2D::Distance(Mouse, PressAt) < (bPressNew ? 10.0 : 5.0) * S) return;
		if (PC->IsInputKeyDown(EKeys::LeftAlt)) Duplicate(false);
		Drag = EDrag::Surface; BeginGrab();
		TSet<int32> Skip; for (const FGrab& G : Grab) Skip.Add(G.Id);
		FVector O, D; Ray(PressAt, O, D); const FRayHit R = Cast(O, D, Skip, true);
		// it is held by the surface it stands on (or hangs on), not by whatever is seen behind it
		const FItem& Lead0 = Doc()[Sel[0]]; FVector Ax; const FTransform& Lt = Lead0.Cur.T;
		GrabN = OutAxis(Lead0.Piece, Ax) ? Lt.GetRotation().RotateVector(Ax) : FVector::UpVector;
		FVector Base = Pivot; if (GrabN.Z > 0.9 && Lead0.Layer != LCover) Base.Z = WorldBox(Lead0).Min.Z;
		if (R.bHit && FVector::DotProduct(R.N, GrabN) > 0.9 && FMath::Abs(FVector::DotProduct(R.P - Base, GrabN)) < 25.0) GrabHit = R.P;
		else if (!OnPlane(PressAt, Base, GrabN, GrabHit)) GrabHit = R.bHit ? R.P : Pivot;
	}
	if (!Grab.Num()) return;
	auto Each = [&](TFunctionRef<void(FItem&, const FLook&)> Fn) { for (const FGrab& G : Grab) { FItem& I = Doc()[G.Id]; Fn(I, G.Was); Redraw(G.Id); } };
	const FVector A = AxisDir(Axis);
	if (CoverSel() >= 0)
	{
		FLook N = Grab[0].Was; FVector O, D; Ray(Mouse, O, D);
		if (Drag == EDrag::Axis) N.T.AddToTranslation(A * (AxisT(Pivot, A) - GrabT));
		else if (Drag == EDrag::Surface) { TSet<int32> Skip; for (const FGrab& G : Grab) Skip.Add(G.Id); const FRayHit R = Cast(O, D, Skip, true); if (!R.bHit) return; const FVector Mv = R.P - GrabHit; N.T.AddToTranslation(FVector(Mv.X, Mv.Y, 0)); }
		else if (Drag == EDrag::Ring)
		{
			const double Dn = FVector::DotProduct(D, A); if (FMath::Abs(Dn) < 0.02) return; const FVector V = O + D * (FVector::DotProduct(Pivot - O, A) / Dn) - Pivot;
			FVector U, Vv; A.FindBestAxisVectors(U, Vv); const double Dg = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(V, FVector::CrossProduct(A, U)), FVector::DotProduct(V, U)) - GrabT);
			N.T.SetRotation(FQuat(FRotator(0.0, N.T.Rotator().Yaw + FMath::RoundToDouble(Dg / 90.0) * 90.0, 0.0)));
		}
		CarryGrab(N); return;
	}
	if (Drag == EDrag::Axis)
	{
		const double D = Snap(AxisT(Pivot, A) - GrabT);
		Each([&](FItem& I, const FLook& Was) { I.Cur.T.SetLocation(Was.T.GetLocation() + A * D); });
	}
	else if (Drag == EDrag::Surface)
	{
		FVector O, D; Ray(Mouse, O, D);
		if (!bSurface || Floats(Doc()[Sel[0]]))   // in its own plane: a wall piece along the wall, everything else at its height
		{
			FVector Ax, N = FVector::UpVector; if (Sel.Num() == 1 && OutAxis(Doc()[Sel[0]].Piece, Ax)) N = Grab[0].Was.T.GetRotation().RotateVector(Ax);
			else if (Floats(Doc()[Sel[0]]) && FMath::Abs((Pivot - Eye).GetSafeNormal().Z) < 0.6) N = -Dir.Vector().GetSafeNormal2D();   // seen from the side: left, right, up and down
			FVector P1, P0; if (!OnPlane(Mouse, Pivot, N, P1) || !OnPlane(PressAt, Pivot, N, P0)) return;
			FVector Mv = P1 - P0; for (int32 k = 0; k < 3; ++k) Mv[k] = Snap(Mv[k]);
			Each([&](FItem& I, const FLook& Was) { I.Cur.T.SetLocation(Was.T.GetLocation() + Mv); });
			return;
		}
		TSet<int32> Skip; for (const FGrab& G : Grab) Skip.Add(G.Id);
		FRayHit R = Cast(O, D, Skip, true); if (!R.bHit) return;
		// a lamp, a ledge or the side of a pilaster on the same wall is not a new surface: a wall part goes on sliding along its own wall
		if (Sel.Num() == 1 && FMath::Abs(GrabN.Z) < 0.5 && FMath::Abs(FVector::DotProduct(R.P - GrabHit, GrabN)) < (R.Id >= 0 && !OPEdBackground(Doc()[R.Id]) ? 60.0 : 30.0))
		{
			FVector P1; if (!OnPlane(Mouse, GrabHit, GrabN, P1) || FVector::Dist(P1, R.P) > 300.0) return;   // seen edge-on: the mouse says nothing about the place on the wall, so the part waits
			R.P = P1; R.N = GrabN;
		}
		if (Sel.Num() > 1 || FVector::DotProduct(R.N, GrabN) > 0.9)   // the same kind of surface: the part keeps its distance to it
		{
			FVector Mv = R.P - GrabHit; for (int32 k = 0; k < 3; ++k) if (FMath::Abs(R.N[k]) < 0.5) Mv[k] = Snap(Mv[k]);
			Each([&](FItem& I, const FLook& Was) { I.Cur.T = Was.T; I.Cur.T.SetLocation(Was.T.GetLocation() + Mv); });
			return;
		}
		// round a corner, from the floor to a wall: it turns to the new surface; its light goes along
		FItem& Lead = Doc()[Grab[0].Id]; Lead.Cur = Grab[0].Was; PutOn(Lead, R.P, R.N, Lead.Cur.T.Rotator().Yaw, true);
		const FTransform Rel = Lead.Cur.T, Was0 = Grab[0].Was.T;
		Each([&](FItem& I, const FLook& Was)
		{
			if (&I == &Lead) return;
			const FQuat Dq = Rel.GetRotation() * Was0.GetRotation().Inverse();
			I.Cur.T.SetLocation(Rel.GetLocation() + Dq.RotateVector(Was.T.GetLocation() - Was0.GetLocation())); I.Cur.T.SetRotation((Dq * Was.T.GetRotation()).GetNormalized());
		});
	}
	else if (Drag == EDrag::Ring)
	{
		FVector O, D; Ray(Mouse, O, D); const double Dn = FVector::DotProduct(D, A); if (FMath::Abs(Dn) < 0.02) return;
		const FVector V = O + D * (FVector::DotProduct(Pivot - O, A) / Dn) - Pivot;
		FVector U, Vv; A.FindBestAxisVectors(U, Vv);
		double Deg = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(V, FVector::CrossProduct(A, U)), FVector::DotProduct(V, U)) - GrabT);
		if (TurnStep > 0) Deg = FMath::RoundToDouble(Deg / TurnStep) * TurnStep;
		const FQuat Q(A, FMath::DegreesToRadians(Deg));
		Each([&](FItem& I, const FLook& Was) { I.Cur.T.SetLocation(Pivot + Q.RotateVector(Was.T.GetLocation() - Pivot)); I.Cur.T.SetRotation((Q * Was.T.GetRotation()).GetNormalized()); });
	}
	else if (Drag == EDrag::SizeAxis || Drag == EDrag::SizeAll)
	{
		const double Len = FVector::Dist(Pivot, Eye) * 0.17;
		double F = Drag == EDrag::SizeAxis ? 1.0 + (AxisT(Pivot, A) - GrabT) / Len : FMath::Pow(2.0, ((Mouse.X - PressAt.X) + (PressAt.Y - Mouse.Y)) / (220.0 * S));
		F = FMath::Clamp(F, 0.05, 20.0); if (GridCm > 0) F = FMath::Max(0.05, FMath::RoundToDouble(F * 20.0) / 20.0);
		Each([&](FItem& I, const FLook& Was)
		{
			if (I.Layer == LLight) { I.Cur.T.SetLocation(Drag == EDrag::SizeAll ? Pivot + (Was.T.GetLocation() - Pivot) * F : Was.T.GetLocation()); return; }
			FVector Sc = Was.T.GetScale3D(); if (Drag == EDrag::SizeAll) { Sc *= F; I.Cur.T.SetLocation(Pivot + (Was.T.GetLocation() - Pivot) * F); } else Sc[Axis] *= F;
			for (int32 k = 0; k < 3; ++k) Sc[k] = FMath::Clamp(FMath::Abs(Sc[k]), 0.005, 100.0) * (Sc[k] < 0 ? -1.0 : 1.0);
			I.Cur.T.SetScale3D(Sc);
		});
	}
}

/** Which handle of the gizmo is under the mouse: 0..2 axes / rings, 3 the middle (scale), -1 none. */
int32 FOPMapEditor::GizmoAt(const FVector2D& M)
{
	FVector P; if (!PivotOf(P)) return -1;
	const double L = FVector::Dist(P, Eye) * 0.17; int32 Best = -1; double Bd = 11.0 * S;
	auto Seg = [&](const FVector& A, const FVector& B, int32 Id)
	{
		FVector2D Pa, Pb; if (!ProjectLine(A, B, Pa, Pb)) return;
		const FVector2D Ab = Pb - Pa; const double T = FMath::Clamp(FVector2D::DotProduct(M - Pa, Ab) / FMath::Max(1e-6, Ab.SizeSquared()), 0.0, 1.0), Q = FVector2D::Distance(M, Pa + Ab * T);
		if (Q < Bd) { Bd = Q; Best = Id; }
	};
	if (Mode == EMode::Size && CoverSel() >= 0) return -1;
	if (Mode == EMode::Size) { FVector2D C; if (Project(P, C) && FVector2D::Distance(C, M) < 16.0 * S) return 3; if (Sel.Num() > 1) return -1; }
	for (int32 a = 0; a < 3; ++a)
	{
		if (!AxisOk(a)) continue;
		const FVector A = AxisDir(a);
		if (Mode != EMode::Turn) { const double F = AxisFrom(a); Seg(P + A * (F + L * 0.15), P + A * (F + L * 0.85), a); continue; }
		FVector U, V; A.FindBestAxisVectors(U, V); V = FVector::CrossProduct(A, U);
		for (int32 k = 0; k < 40; ++k) { const double T0 = 2 * PI * k / 40, T1 = 2 * PI * (k + 1) / 40; Seg(P + (U * FMath::Cos(T0) + V * FMath::Sin(T0)) * L, P + (U * FMath::Cos(T1) + V * FMath::Sin(T1)) * L, a); }
	}
	return Best;
}

// ------------------------------------------------------------------------------------------------ adding

void FOPMapEditor::StartAdding(FName Piece)
{
	DropGhost(); Sel.Reset(); Pop = 0; EndType(true);
	bGhostShown = false; GhostHang = 285.f; CoverWhy.Reset();
	if (const FName Sh = CoverShape(Piece); !Sh.IsNone())   // a crate is a cover: collision, grid of the bots
	{
		FLook U; U.S0 = Sh; Ghost.Add(AddItem(NCover, LCover, U)); Ghost.Add(AddItem(Piece, LTown, FLook()));
		for (int32 i = 1; i < Ghost.Num(); ++i) { Doc()[Ghost[i]].bCov = true; Doc()[Ghost[i]].Cover = Ghost[0]; }
		return;
	}
	const bool bNat = IsNature(Piece); FLook L; if (Piece == NLight) { L.Tint = OPMapNames::LightColours()[0].C * 2.4f; L.Tint.A = 1.f; L.Radius = 6.f; }
	Ghost.Add(AddItem(Piece, Piece == NLight ? LLight : (bNat ? LGreen : LTown), L));
	if (IsLantern(Piece) && Piece != FName(TEXT("cv_rack")) && Piece != FName(TEXT("stall_market")))   // a lantern brings its light
	{
		const bool bBig = Piece == FName(TEXT("na_great_lantern")) || Piece == FName(TEXT("nb_wheel")), bLow = Piece == FName(TEXT("candles")) || Piece == FName(TEXT("nb_lotus")) || Piece == FName(TEXT("nb_mini"));
		FLook G; G.Tint = OPMapNames::LightColours()[bLow ? 1 : 0].C * (bBig ? 4.f : (bLow ? 0.6f : 2.2f)); G.Tint.A = 1.f; G.Radius = bBig ? 9.f : (bLow ? 2.8f : 6.f);
		Ghost.Add(AddItem(NLight, LLight, G));
	}
}

void FOPMapEditor::MoveGhost()
{
	if (!Ghost.Num()) return;
	FRayHit R; if (!OverUi() && !bLook) { FVector O, D; Ray(Mouse, O, D); TSet<int32> Skip(Ghost); R = Cast(O, D, Skip, true); } else if (bLook) return;
	FItem& I = Doc()[Ghost[0]];
	if (!R.bHit || R.T > 12000.0) { if (bGhostShown) { bGhostShown = false; for (int32 G : Ghost) { Doc()[G].Cur.bGone = true; Redraw(G); } } return; }
	bGhostShown = true;
	if (I.Layer == LCover)
	{
		FLook N = I.Cur; N.bGone = false; N.T = FTransform(FRotator(0.0, FMath::RoundToDouble(GhostYaw / 90.0) * 90.0, 0.0), R.P + R.N * (FMath::Abs(R.N.Z) < 0.5 ? 40.0 : 0.0)); FitCover(Map.Get(), N);
		if (N.Same(I.Cur)) return;
		I.Cur = N; CoverWhy.Reset(); ApplyCovers(Map.Get(), CoverWhy);
		for (int32 k = 1; k < Ghost.Num(); ++k) { FItem& P = Doc()[Ghost[k]]; P.Cur.bGone = false; P.Cur.T = Carry(P.Base.T, FTransform::Identity, N.T); Redraw(Ghost[k]); }
		return;
	}
	I.Cur.bGone = false; PutOn(I, R.P, R.N, GhostYaw, false); Redraw(Ghost[0]);
	if (Ghost.Num() > 1)
	{
		FVector Mn, Mx; Bounds(I.Piece, Mn, Mx); FItem& L = Doc()[Ghost[1]]; L.Cur.bGone = false;
		FVector C = (Mn + Mx) * 0.5; if (Mn.Z >= -1.0) C.Z = Mx.Z + 15.0;   // over a candle, in the middle of a hanging lantern
		FVector Ax; if (OutAxis(I.Piece, Ax)) C += Ax * 14.0;
		L.Cur.T.SetLocation(I.Cur.T.TransformPosition(C));
	}
}

void FOPMapEditor::PlaceGhost(bool bAgain)
{
	if (!Ghost.Num() || !bGhostShown) return;
	const bool bCov = Doc()[Ghost[0]].Layer == LCover;
	if (bCov && !CoverWhy.IsEmpty()) { Say(TEXT("Osłona nie może tu stać: ") + CoverWhy + TEXT("."), true); return; }
	FStep St; const FName Piece = Doc()[Ghost[bCov ? 1 : 0]].Piece; St.Name = TEXT("dodanie: ") + OPMapNames::Piece(Piece);
	for (int32 G : Ghost) { FLook Gone = Doc()[G].Cur; Gone.bGone = true; Doc()[G].Base = Doc()[G].Cur; St.C.Add({ G, Gone, Doc()[G].Cur }); }
	const int32 First = Ghost[0]; const float Yw = GhostYaw, Hg = GhostHang; Ghost.Reset(); Push(MoveTemp(St)); if (bCov) RefreshCovers();
	if (bAgain) { StartAdding(Piece); GhostYaw = Yw; GhostHang = Hg; } else { Sel = { First }; Mode = EMode::Move; }
}
void FOPMapEditor::DropGhost()
{
	const bool bCov = Ghost.Num() && Doc()[Ghost[0]].Layer == LCover;
	for (int32 G : Ghost) { Doc()[G].Cur.bGone = true; Redraw(G); }
	Ghost.Reset(); bGhostShown = false; CoverWhy.Reset(); if (bCov) RefreshCovers();
}

// ------------------------------------------------------------------------------------------------ light and file

void FOPMapEditor::Light()
{
	if (OPLightBusy(World.Get())) { Say(TEXT("Światło jeszcze się liczy, spróbuj za chwilę.")); return; }
	for (TActorIterator<AOPEnv> It(World.Get()); It; ++It) { It->RebakeLight(); break; }
	bLightOld = false; Say(TEXT("Przeliczam światło lampionów w tle, to potrwa kilka sekund."));
}

void FOPMapEditor::SaveNow()
{
	DropGhost(); CancelGrab(); EndType(true);
	FString Err;
	if (!OPMapEdit::Save(FilePath(), true, Err)) { Say(TEXT("Nie zapisano: ") + Err, true); return; }
	SavedAt = Undo.Num(); bEverLost = false; bFirst = false; IFileManager::Get().Delete(*AutoPath(), false, false, true);
	if (bLightOld) { Light(); }
	Say(TEXT("Zapisano. Od teraz mecze są na Twojej mapie. Sprawdź: „Graj na tej mapie”."));
}

void FOPMapEditor::PlayNow() { SaveNow(); if (Dirty()) return; OPS().bMapEdits = true; OPSaveAll(); PC->PlayBots(); }

void FOPMapEditor::AskReset()
{
	Ask = FAsk(); Ask.bOn = true; Ask.Title = TEXT("Przywrócić oryginalną mapę?");
	Ask.Text = TEXT("Wszystkie Twoje zmiany znikną z mapy. Ostatni zapis zostanie odłożony jako kopia w folderze Saved/Mapy.");
	Ask.Yes = TEXT("Przywróć oryginał"); Ask.No = TEXT("Anuluj");
	Ask.OnYes = [this]()
	{
		FString Err; if (!Forget(Err)) { Say(Err, true); return; }
		SavedAt = Undo.Num(); bEverLost = false; IFileManager::Get().Delete(*AutoPath(), false, false, true);
		PC->OpenMapEditor();
	};
}

void FOPMapEditor::AskAutosave()
{
	Ask = FAsk(); Ask.bOn = true; Ask.Title = TEXT("Znaleziono niezapisane zmiany");
	Ask.Text = TEXT("Poprzednio edytor zamknął się bez zapisu. Wczytać te zmiany?");
	Ask.Yes = TEXT("Wczytaj"); Ask.No = TEXT("Później"); Ask.Other = TEXT("Odrzuć je");
	Ask.OnYes = [this]() { SavedAt = Undo.Num(); bEverLost = false; UseAutosaveNext(); PC->OpenMapEditor(); };
	Ask.OnOther = []() { IFileManager::Get().Delete(*AutoPath(), false, false, true); };
}

// ------------------------------------------------------------------------------------------------ pictures of the palette

void FOPMapEditor::TakePicture()
{
	if (!FApp::CanEverRender()) return;
	const double Now = World->GetRealTimeSeconds(); FName Piece;
	if (PicQueue.Num()) { Piece = PicQueue.Pop(); if (Pics.Contains(Piece)) return; for (double D : { 0.4, 1.5, 5.0 }) Again.Add(TPair<FName, double>(Piece, Now + D)); }
	else { const int32 i = Again.IndexOfByPredicate([&](const TPair<FName, double>& A) { return A.Value < Now; }); if (i < 0) return; Piece = Again[i].Key; Again.RemoveAtSwap(i); }
	const int32 Rs = 640, Ps = 176;   // rendered size, size kept
	// the level keeps the actor: a strong pointer here would outlive the world and a packaged game stops with "world leaks" on the next map
	if (!Shot.IsValid())
	{
		FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P); if (!A) return;
		USceneComponent* R = NewObject<USceneComponent>(A); A->SetRootComponent(R); R->RegisterComponent();
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(A); M->SetMobility(EComponentMobility::Movable); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetForcedLodModel(1); M->SetupAttachment(R); M->RegisterComponent();
		// white lamp beside the camera, far above the map: it reaches nothing but the part in the picture
		UPointLightComponent* L = NewObject<UPointLightComponent>(A); L->SetMobility(EComponentMobility::Movable); L->SetCastShadows(false); L->SetIntensityUnits(ELightUnits::Candelas); L->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f)); L->SetAttenuationRadius(20000.f); L->SetupAttachment(R); L->RegisterComponent();
		UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(A); T->RenderTargetFormat = RTF_RGBA16f; T->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f); T->InitAutoFormat(Rs, Rs); T->UpdateResourceImmediate(true);
		USceneCaptureComponent2D* C = NewObject<USceneCaptureComponent2D>(A); C->SetupAttachment(R); C->bCaptureEveryFrame = false; C->bCaptureOnMovement = false; C->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;   // alpha = empty
		C->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList; C->ShowOnlyComponents.Add(M); C->FOVAngle = 26.f; C->TextureTarget = T;
		C->ShowFlags.SetFog(false); C->ShowFlags.SetAtmosphere(false); C->ShowFlags.SetMotionBlur(false); C->ShowFlags.SetBloom(false);
		C->RegisterComponent(); Shot = C; Model = M; Lamp = L;
	}
	UStaticMesh* Ms = Piece == NLight ? MeshOf(FName(TEXT("lan_round"))) : MeshOf(Piece); UStaticMeshComponent* M = Model.Get(); USceneCaptureComponent2D* C = Shot.Get();
	if (!Pics.Contains(Piece)) Pics.Add(Piece, TStrongObjectPtr<UTexture2D>());
	if (!Ms || !M || !C || !Lamp.IsValid()) return;
	M->EmptyOverrideMaterials(); M->SetStaticMesh(Ms);
	const FVector Home(0, 0, 60000); const FBox B = Ms->GetBoundingBox(); FVector Ax; const bool bNatWall = OutAxis(Piece, Ax) && Ax.X > 0.5;
	M->SetWorldLocationAndRotation(Home - B.GetCenter(), FQuat::Identity);
	const FVector Bs = B.GetSize(); const bool bLong = Bs.X > 2.5 * FMath::Max(Bs.Y, Bs.Z);   // garlands and rows from the front
	const FVector View = (bLong ? FVector(0.1, 1.0, 0.12) : bNatWall ? FVector(1.0, 0.42, 0.34) : FVector(0.42, 1.0, 0.34)).GetSafeNormal(), Side = FVector::CrossProduct(FVector::UpVector, View).GetSafeNormal();
	const double Dist = FMath::Max(12.0, B.GetExtent().Size()) / FMath::Sin(FMath::DegreesToRadians(13.0)) * 1.02;
	const FVector Lp = Home + (View + Side * 0.45 + FVector(0, 0, 0.45)) * Dist;
	Lamp->SetWorldLocation(Lp); Lamp->SetIntensity((float)(60.0 * FVector::DistSquared(Lp, Home) / 10000.0));
	C->SetWorldLocationAndRotation(Home + View * Dist, (-View).Rotation()); C->CaptureScene();

	TArray<FLinearColor> Px; FTextureRenderTargetResource* Rr = C->TextureTarget->GameThread_GetRenderTargetResource();
	if (!Rr || !Rr->ReadLinearColorPixels(Px, FReadSurfaceDataFlags(RCM_MinMax)) || Px.Num() != Rs * Rs) return;
	// where the part is and how bright it came out
	FIntRect Bx(Rs, Rs, 0, 0); TArray<float> Lum;
	for (int32 y = 0; y < Rs; ++y) for (int32 x = 0; x < Rs; ++x)
	{
		FLinearColor& Q = Px[y * Rs + x]; Q.A = FMath::Clamp(1.f - Q.A, 0.f, 1.f); if (!(Q.A > 0.3f)) continue;
		Bx.Min.X = FMath::Min(Bx.Min.X, x); Bx.Min.Y = FMath::Min(Bx.Min.Y, y); Bx.Max.X = FMath::Max(Bx.Max.X, x + 1); Bx.Max.Y = FMath::Max(Bx.Max.Y, y + 1);
		if ((x + y) % 3 == 0) Lum.Add(Q.GetLuminance());
	}
	if (Lum.Num() < 8) return;
	Lum.Sort(); const float Gain = 0.55f / (FMath::Pow(FMath::Max(1e-5f, Lum[Lum.Num() * 4 / 5]), 0.7f) * 1.5f);   // dark materials stay a little darker
	// square window round the part; a garland shows its middle and a lamp on a long rope its lower end
	const double Bw = Bx.Width(), Bh = Bx.Height(); double Cx = (Bx.Min.X + Bx.Max.X) * 0.5, Cy = (Bx.Min.Y + Bx.Max.Y) * 0.5, Sz = FMath::Max(Bw, Bh);
	if (Bw > Bh * 1.7) Sz = FMath::Max(Bh * 1.7, Bw * 0.2);
	else if (Bh > Bw * 4.0 && B.Max.Z < 5.0) { Sz = Bw * 4.0; Cy = Bx.Max.Y - Sz * 0.5; }
	Sz = FMath::Max(Sz * 1.1, 24.0);
	const FLinearColor Back = FLinearColor::FromSRGBColor(FColor(52, 50, 92));
	UTexture2D* T = UTexture2D::CreateTransient(Ps, Ps, PF_B8G8R8A8); if (!T) return; T->SRGB = true;
	FColor* Out = (FColor*)T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	for (int32 y = 0; y < Ps; ++y) for (int32 x = 0; x < Ps; ++x)
	{
		FLinearColor Su(0.f, 0.f, 0.f, 0.f);
		for (int32 k = 0; k < 16; ++k)
		{
			const int32 Sx = FMath::FloorToInt(Cx + ((x + ((k & 3) + 0.5) / 4.0) / Ps - 0.5) * Sz), Sy = FMath::FloorToInt(Cy + ((y + ((k >> 2) + 0.5) / 4.0) / Ps - 0.5) * Sz);
			FLinearColor Q = Back; if (Sx >= 0 && Sy >= 0 && Sx < Rs && Sy < Rs) { const FLinearColor& I = Px[Sy * Rs + Sx]; auto Tone = [&](float V) { return 1.f - FMath::Exp(-FMath::Max(0.f, V) * Gain); }; Q = FMath::Lerp(Back, FLinearColor(Tone(I.R), Tone(I.G), Tone(I.B)), I.A); }
			Su += Q;
		}
		Su /= 16.f; Su.A = 1.f; Out[y * Ps + x] = Su.ToFColor(true);
	}
	T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource();
	Pics.Add(Piece, TStrongObjectPtr<UTexture2D>(T));
}

// ------------------------------------------------------------------------------------------------ frame and input

void FOPMapEditor::Tick(AOPPlayerController* InPC, float Dt)
{
	PC = InPC; if (!World.IsValid() || !bBuilt) return;
	int32 Vx = 0, Vy = 0; PC->GetViewportSize(Vx, Vy); if (Vx > 0 && Vy > 0) { W = Vx; H = Vy; } S = FMath::Min(H / 1080.f, W / 1920.f);
	if (OPLoading::IsActive(World.Get())) { ApplyCamera(); return; }
	if (!PC->bMenu && !bLook && !PC->bShowMouseCursor) bInputSet = false;   // back from the menu
	if (!PC->bMenu && !bInputSet)
	{
		bInputSet = true; PC->bShowMouseCursor = true;
		FInputModeGameAndUI M; M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); M.SetHideCursorDuringCapture(false); PC->SetInputMode(M);
		for (TActorIterator<AOPEnv> It(World.Get()); It; ++It) It->SetDecorLevel(2);   // everything that can be edited is visible, whatever the graphics level
	}
	float Mx, My; Mouse = PC->GetMousePosition(Mx, My) ? FVector2D(Mx, My) : FVector2D(-1, -1);
#if !UE_BUILD_SHIPPING
	if (bFake) Mouse = FakeMouse;
#endif
	const bool bFree = !PC->bMenu && TypeIn.IsNone() && !Ask.bOn, bCtrl = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
	if (bFree && !bCtrl)
	{
		auto Down = [&](EOPAction A) { return OPS().ActionDown(PC, A) ? 1.f : 0.f; };
		const FRotationMatrix R(Dir); FVector V = R.GetUnitAxis(EAxis::X) * (Down(EOPAction::Forward) - Down(EOPAction::Back)) + R.GetUnitAxis(EAxis::Y) * (Down(EOPAction::Right) - Down(EOPAction::Left));
		V.Z += (PC->IsInputKeyDown(EKeys::E) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Q) ? 1.f : 0.f);
		if (!V.IsNearlyZero()) bDidFly = true, Eye += V.GetClampedToMaxSize(1.0) * Speed * (PC->IsInputKeyDown(EKeys::LeftShift) ? 3.f : 1.f) * FMath::Min(Dt, 0.1f);
		Eye.X = FMath::Clamp(Eye.X, -20000.0, 20000.0); Eye.Y = FMath::Clamp(Eye.Y, -20000.0, 20000.0); Eye.Z = FMath::Clamp(Eye.Z, -800.0, 12000.0);
	}
	ApplyCamera();
	if (Ghost.Num() && bFree) MoveGhost();
	else if (Drag != EDrag::None) UpdateDrag();
	else if (bFree && !bLook && !OverUi()) { HotAxis = GizmoAt(Mouse); Hover = HotAxis >= 0 ? -1 : PickAt(Mouse); }
	else { Hover = -1; HotAxis = -1; }
	if (bGlowDirty) { bGlowDirty = false; OPAir::Refresh(Map.Get()); }
	TakePicture();
	const double Now = World->GetRealTimeSeconds();
	if (AutoAt <= 0) AutoAt = Now + 45.0;
	if (Now > AutoAt && Drag == EDrag::None && !Ghost.Num()) { AutoAt = Now + 45.0; if (Dirty() && AutoSaved != Undo.Num()) { FString Err; AutoSaved = Undo.Num(); OPMapEdit::Save(AutoPath(), false, Err); } }
#if !UE_BUILD_SHIPPING
	TestTick(); ShotTick();
#endif
}

bool FOPMapEditor::Escape()
{
	if (Ask.bOn) { Ask.bOn = false; return true; }
	if (!TypeIn.IsNone()) { EndType(false); return true; }
	if (Pop) { Pop = 0; return true; }
	if (bHelp) { bHelp = false; return true; }
	if (Ghost.Num()) { DropGhost(); return true; }
	if (Grab.Num() || Drag != EDrag::None) { CancelGrab(); return true; }
	if (Sel.Num()) { Sel.Reset(); return true; }
	return false;
}

void FOPMapEditor::Click(const FVector2D& M)
{
	if (ClickUi(M) || Ask.bOn) return;
	EndType(true);
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (Ghost.Num()) { MoveGhost(); PlaceGhost(bShift); return; }
	PressAt = M;
	const int32 G = GizmoAt(M);
	if (G >= 0)
	{
		BeginGrab(); Axis = FMath::Min(G, 2);
		if (Mode == EMode::Move) { Drag = EDrag::Axis; GrabT = AxisT(Pivot, AxisDir(Axis)); }
		else if (Mode == EMode::Size) { Drag = G == 3 ? EDrag::SizeAll : EDrag::SizeAxis; GrabT = AxisT(Pivot, AxisDir(Axis)); }
		else
		{
			Drag = EDrag::Ring; FVector O, D, U, V; Ray(M, O, D); const FVector A = AxisDir(Axis); A.FindBestAxisVectors(U, V);
			const double Dn = FVector::DotProduct(D, A); const FVector P = O + D * (FMath::Abs(Dn) < 0.02 ? 0.0 : FVector::DotProduct(Pivot - O, A) / Dn) - Pivot;
			GrabT = FMath::Atan2(FVector::DotProduct(P, FVector::CrossProduct(A, U)), FVector::DotProduct(P, U));
		}
		return;
	}
	const int32 Id = PickAt(M);
	Drag = EDrag::Press; PressId = Id; bPressSel = Id >= 0 && Sel.Contains(Id) && !bShift; bPressNew = !bPressSel;
	if (!bPressSel) { Select(Id, bShift); bPressSel = Id >= 0 && !bShift; }   // click and drag in one go works too, with a little more play
	bDidPick |= Sel.Num() > 0;
}

void FOPMapEditor::Key(const FKey& K, EInputEvent E)
{
	if (!PC || !bBuilt) return;
	const bool bDown = E == IE_Pressed || E == IE_DoubleClick, bRep = E == IE_Repeat;
	if (K == EKeys::LeftMouseButton)
	{
		if (bDown) { bLmb = true; Click(Mouse); }
		else if (E == IE_Released)
		{
			bLmb = false;
			if (Drag == EDrag::Press) { if (bPressSel && Sel.Num() > 1) Select(PressId, false); Drag = EDrag::None; }
			else if (Drag != EDrag::None) EndGrab(Drag == EDrag::Ring ? TEXT("obrót") : (Drag == EDrag::SizeAll || Drag == EDrag::SizeAxis ? TEXT("skala") : TEXT("przesunięcie")));
		}
		return;
	}
	if (K == EKeys::RightMouseButton)
	{
		if (bDown && !OverUi() && !Ask.bOn) { bLook = true; LookFrom = Mouse; PC->bShowMouseCursor = false; }   // the engine captures the raw mouse because the cursor is off
		else if (E == IE_Released && bLook) { bLook = false; PC->bShowMouseCursor = true; if (LookFrom.X >= 0) PC->SetMouseLocation((int32)LookFrom.X, (int32)LookFrom.Y); }
		return;
	}
	if (K == EKeys::MouseScrollUp || K == EKeys::MouseScrollDown)
	{
		if (!bDown) return;
		const float Sg = K == EKeys::MouseScrollUp ? 1.f : -1.f;
		if (!bLook && ScrollArea.bIsValid && ScrollArea.IsInside(Mouse)) { Scroll = FMath::Clamp(Scroll - Sg * 150.f * S, 0.f, ScrollMax); return; }
		if (!bLook && Ghost.Num()) { TurnBy(Sg * (TurnStep > 0 ? TurnStep : 5)); return; }
		Speed = FMath::Clamp(Speed * (Sg > 0 ? 1.25f : 0.8f), 60.f, 8000.f); Say(FString::Printf(TEXT("Prędkość kamery: %.1f m/s"), Speed / 100.f));
		return;
	}
	if (!(bDown || bRep)) return;
	if (!TypeIn.IsNone()) { TypeKey(K, E); return; }
	if (Ask.bOn) { if (K == EKeys::Enter && bDown) { TFunction<void()> F = Ask.OnYes; Ask.bOn = false; if (F) F(); } return; }
	const bool bCtrl = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl), bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (bCtrl)
	{
		if (K == EKeys::Z) { if (bShift) DoRedo(); else DoUndo(); }
		else if (K == EKeys::Y) DoRedo();
		else if (bRep) return;
		else if (K == EKeys::S) SaveNow();
		else if (K == EKeys::D) Duplicate(true);
		else if (K == EKeys::F) { bPalette = bUi = true; TypeIn = TEXT("pal.search"); Typed = Search; TypeFn = [this](const FString& T) { Search = T; bRefilter = true; Scroll = 0; }; }
		return;
	}
	const double St = GridCm > 0 ? GridCm : 1.0;
	const FVector R = FRotationMatrix(FRotator(0.f, Dir.Yaw, 0.f)).GetUnitAxis(EAxis::Y), Rt = FMath::Abs(R.X) > FMath::Abs(R.Y) ? FVector(FMath::Sign(R.X), 0, 0) : FVector(0, FMath::Sign(R.Y), 0), Fw(Rt.Y, -Rt.X, 0);
	if (K == EKeys::Up) Nudge(Fw * St); else if (K == EKeys::Down) Nudge(-Fw * St); else if (K == EKeys::Right) Nudge(Rt * St); else if (K == EKeys::Left) Nudge(-Rt * St);
	else if (K == EKeys::PageUp) { if (Ghost.Num()) GhostHang += 10.f; else Nudge(FVector(0, 0, St)); }
	else if (K == EKeys::PageDown) { if (Ghost.Num()) GhostHang = FMath::Max(20.f, GhostHang - 10.f); else Nudge(FVector(0, 0, -St)); }
	else if (K == EKeys::R) TurnBy((bShift ? -1.f : 1.f) * (TurnStep > 0 ? TurnStep : 5));
	else if (bRep) return;
	else if (K == EKeys::One) Mode = EMode::Move; else if (K == EKeys::Two) Mode = EMode::Turn; else if (K == EKeys::Three) Mode = EMode::Size;
	else if (K == EKeys::Delete || K == EKeys::BackSpace) Remove();
	else if (K == EKeys::F) FocusSel();
	else if (K == EKeys::G) { static const int32 Gs[4] = { 0, 1, 5, 25 }; int32 i = 0; while (i < 3 && Gs[i] != GridCm) ++i; GridCm = Gs[(i + 1) % 4]; Say(GridCm ? FString::Printf(TEXT("Siatka: %d cm"), GridCm) : FString(TEXT("Siatka wyłączona"))); }
	else if (K == EKeys::T) { bSurface = !bSurface; Say(bSurface ? TEXT("Przyciąganie do powierzchni włączone") : TEXT("Przyciąganie do powierzchni wyłączone")); }
	else if (K == EKeys::X) { bLocal = !bLocal; Say(bLocal ? TEXT("Osie części") : TEXT("Osie mapy")); }
	else if (K == EKeys::L) { bIcons = !bIcons; Say(bIcons ? TEXT("Znaczniki świateł widoczne") : TEXT("Znaczniki świateł ukryte")); }
	else if (K == EKeys::Tab) bPalette = !bPalette;
	else if (K == EKeys::H) bHelp = !bHelp;
	else if (K == EKeys::U) bUi = !bUi;
}
