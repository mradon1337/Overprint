// Map editor, development builds only: -OPEditTest (the whole way without graphics, writes OPEDITTEST lines) and -OPEditShots (pictures of the editor).
// Start: <project> "/Engine/Maps/Entry?Bots=0?Edit=1" -game -OPEditTest -OPMapFile=test_edytora -nullrhi
#include "OPMapEditor.h"
#include "OPAir.h"
#include "OPLanterns.h"
#include "OPMapEditor.h"
#if !UE_BUILD_SHIPPING
#include "OPMapNames.h"
#include "OPHUD.h"
#include "OPLight.h"
#include "OPLoading.h"
#include "OPMap.h"
#include "OPPlayerController.h"
#include "OPSettings.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace OPMapEdit;

namespace
{
	int32 EdtPhase = 0, EdtFails = 0; TArray<FEntry> EdtWant; double EdtWait = 0; int32 EdtInst = 0;
	void EdtCheck(const TCHAR* Name, bool bOk, const FString& Info = FString()) { if (!bOk) ++EdtFails; UE_LOG(LogTemp, Display, TEXT("OPEDITTEST %s %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), Name, *Info); }
	UWorld* EdtWorld() { return GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr; }
	/** Instances in the world drawn at this transform. */
	int32 EdtDrawn(UWorld* W, const FTransform& T)
	{
		int32 N = 0;
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Cs(*It);
			for (UInstancedStaticMeshComponent* C : Cs) for (int32 i = 0; i < C->GetInstanceCount(); ++i) { FTransform X; if (C->GetInstanceTransform(i, X, true) && X.GetLocation().Equals(T.GetLocation(), 0.2) && X.GetScale3D().Equals(T.GetScale3D(), 0.01) && X.GetRotation().Equals(T.GetRotation(), 0.002)) ++N; }
		}
		return N;
	}
	int32 EdtAll(UWorld* W) { int32 N = 0; for (TActorIterator<AActor> It(W); It; ++It) { TInlineComponentArray<UInstancedStaticMeshComponent*> Cs(*It); for (UInstancedStaticMeshComponent* C : Cs) N += C->GetInstanceCount(); } return N; }
	bool EdtSame(const FEntry& A, const FEntry& B) { return A.Kind == B.Kind && A.Piece == B.Piece && (A.Kind == 1 || (A.Now.T.GetLocation().Equals(B.Now.T.GetLocation(), 0.03) && A.Now.T.GetRotation().Equals(B.Now.T.GetRotation(), 0.0005) && A.Now.T.GetScale3D().Equals(B.Now.T.GetScale3D(), 0.0005) && A.Now.S0 == B.Now.S0 && A.Now.Tint.Equals(B.Now.Tint, 0.001f))); }
	uint32 EdtGrid(const AOPMap* M) { uint32 H = 0; for (int32 y = 0; y < AOPMap::GH; ++y) for (int32 x = 0; x < AOPMap::GW; ++x) H = H * 31 + (uint8)M->GetCell(x, y); return H; }
	/** A body stands in this cell (what bullets and players feel). */
	bool EdtSolid(UWorld* W, const AOPMap* M, int32 X, int32 Y) { const FVector C = M->CellCenter(X, Y); FHitResult H; return W->LineTraceSingleByChannel(H, C + FVector(0, 0, 260), C + FVector(0, 0, 40), ECC_Visibility); }
	/** Grid and collision say the same everywhere. */
	int32 EdtDisagree(UWorld* W, const AOPMap* M) { int32 N = 0; for (int32 y = 0; y < AOPMap::GH; ++y) for (int32 x = 0; x < AOPMap::GW; ++x) { const char C = M->GetCell(x, y); if (C == '#' || C == 'w' || C == 'k' || M->IsRampCell(x, y)) continue; if (EdtSolid(W, M, x, y) != (C == 'c' || C == 'C' || C == 'F')) ++N; } return N; }
	uint32 EdtHash = 0, EdtHash0 = 0;
	int32 EdtFrom = 0, EdtTurn = 0;   // AimAtPiece starts looking at this item, from this side
	/** Entries of A that have no equal in B (each used once). */
	int32 EdtMissing(const TArray<FEntry>& A, TArray<FEntry> B) { int32 N = 0; for (const FEntry& E : A) { const int32 i = B.IndexOfByPredicate([&](const FEntry& Q) { return EdtSame(E, Q); }); if (i < 0) { ++N; UE_LOG(LogTemp, Display, TEXT("OPEDITTEST   missing: %s layer %d kind %d at %s"), *E.Piece.ToString(), E.Layer, E.Kind, *E.Now.T.ToHumanReadableString()); } else B.RemoveAt(i); } return N; }
}

void FOPMapEditor::Aim(const FVector& From, const FVector& At) { Eye = From; Dir = (At - From).Rotation(); }

/** Camera in front of the Nth part of this name, mouse on it. Only a place from which the part is really picked counts. */
bool FOPMapEditor::AimAtPiece(FName Piece, int32 Nth, float Dist, bool bFront)
{
	for (int32 i = EdtFrom; i < Doc().Num(); ++i)
	{
		if (Doc()[i].Piece != Piece || Doc()[i].Cur.bGone || Doc()[i].Cover >= 0) continue;
		const FVector C = WorldBox(Doc()[i]).GetCenter();
		for (int32 k = 0; k < 16; ++k)
		{
			const double An = 2 * PI * ((k + EdtTurn) % 16) / 16; if (FVector Ax; bFront && OutAxis(Piece, Ax) && FVector::DotProduct(Doc()[i].Cur.T.GetRotation().RotateVector(Ax), FVector(FMath::Cos(An), FMath::Sin(An), 0)) < 0.6) continue;
			Aim(C + FVector(FMath::Cos(An), FMath::Sin(An), 0.45) * Dist, C); FVector2D M;
			FHitResult Hr; if (World->LineTraceSingleByChannel(Hr, C + (Eye - C).GetSafeNormal() * 40.0, Eye, ECC_Visibility)) continue;
			if (Project(C, M) && PickAt(M) == i && Nth-- <= 0) { FakeMouse = Mouse = M; bFake = true; return true; }
			if (Project(C, M) && PickAt(M) == i) break;
		}
	}
	return false;
}

bool FOPMapEditor::AimAtCover()
{
	for (int32 i = 0; i < Doc().Num(); ++i)
	{
		if (Doc()[i].Layer != LCover || Doc()[i].Cur.bGone) continue; const FVector C = WorldBox(Doc()[i]).GetCenter();
		for (int32 k = 0; k < 12; ++k) { const double An = 2 * PI * k / 12; Aim(C + FVector(FMath::Cos(An), FMath::Sin(An), 0.7) * 380.0, C); FVector2D M; if (Project(C, M) && PickAt(M) == i) { FakeMouse = Mouse = M; bFake = true; return true; } }
	}
	return false;
}

void FOPMapEditor::TestTick()
{
	if (!bTestInit) { bTestInit = true; bTest = FParse::Param(FCommandLine::Get(), TEXT("OPEditTest")); bShots = FParse::Param(FCommandLine::Get(), TEXT("OPEditShots")); if (bTest) UE_LOG(LogTemp, Display, TEXT("OPEDITTEST start, phase %d"), EdtPhase); }
	if (!bTest || ++TestWait < 10) return;
	bTest = false; Ask.bOn = false; ApplyCamera();
	auto Press = [&](const FVector2D& M) { FakeMouse = Mouse = M; bFake = true; Hits.Reset(); Solid.Reset(); Key(EKeys::LeftMouseButton, IE_Pressed); };
	auto DragTo = [&](const FVector2D& M) { FakeMouse = Mouse = M; UpdateDrag(); UpdateDrag(); };
	auto Release = [&]() { Key(EKeys::LeftMouseButton, IE_Released); };
	if (EdtPhase == 0)
	{
		IFileManager::Get().Delete(*FilePath(), false, false, true);
		int32 Unbound = 0, Inst = 0; FString Who; for (const FItem& I : Doc()) if (I.Layer < LLight && !I.Cur.bGone) { ++Inst; if (!I.Comp.IsValid() || I.Inst < 0) { if (++Unbound <= 12) Who += FString::Printf(TEXT(" %s(layer %d %s/%s var %d at %s)"), *I.Piece.ToString(), (int32)I.Layer, *I.Cur.S0.ToString(), *I.Cur.S1.ToString(), I.Cur.Var, *I.Cur.T.GetLocation().ToCompactString()); } }
		EdtCheck(TEXT("every part is tied to its instance"), Unbound == 0, FString::Printf(TEXT("%d parts, %d without%s"), Inst, Unbound, *Who));
		int32 Off = 0; for (const FItem& I : Doc()) if (UInstancedStaticMeshComponent* C = I.Comp.Get()) { FTransform X; if (!C->GetInstanceTransform(I.Inst, X, true) || !X.GetLocation().Equals(I.Cur.T.GetLocation(), 0.5)) ++Off; }
		EdtCheck(TEXT("instances stand where the document says"), Off == 0, FString::Printf(TEXT("%d wrong"), Off));
		TArray<FEntry> E; CollectEntries(E); EdtCheck(TEXT("untouched map has no entries"), E.Num() == 0, FString::FromInt(E.Num()));
		const FName What[5] = { TEXT("bench_a"), TEXT("window_a"), TEXT("amphora_a"), TEXT("PotPlantA"), TEXT("cluster_a") }; FName Used = NAME_None;
		// 1. pick by a click and move along an axis
		for (FName P : What) if (AimAtPiece(P, 0, 320.f)) { Used = P; break; }
		EdtCheck(TEXT("part picked with the mouse"), !Used.IsNone(), Used.ToString());
		Press(Mouse); Release(); EdtCheck(TEXT("click selects one"), Sel.Num() == 1 && Doc()[Sel[0]].Piece == Used);
		if (Sel.Num() == 1)
		{
			const int32 Id = Sel[0]; const FVector P0 = Doc()[Id].Cur.T.GetLocation(); GridCm = 5; bLocal = false; Mode = EMode::Move;
			const double L = FVector::Dist(P0, Eye) * 0.17; int32 Done = 0;
			for (int32 a = 0; a < 3; ++a)
			{
				FVector2D A, B; const FVector Ax = AxisDir(a); const FVector Pv = Doc()[Id].Cur.T.GetLocation(); const double F = AxisFrom(a) + L * 0.5; if (!AxisOk(a) || !Project(Pv + Ax * F, A) || !Project(Pv + Ax * (F + 60.0), B) || GizmoAt(A) != a) continue;
				Press(A); DragTo(B); Release(); const FVector D = Doc()[Id].Cur.T.GetLocation() - Pv; ++Done;
				EdtCheck(TEXT("axis handle moves on its axis by 60 cm"), FMath::Abs(D[a] - 60.0) < 5.1 && FMath::Abs(D[(a + 1) % 3]) < 0.01 && FMath::Abs(D[(a + 2) % 3]) < 0.01, D.ToCompactString());
			}
			EdtCheck(TEXT("handles reachable"), Done >= 2, FString::FromInt(Done));
			const FQuat Q0 = Doc()[Id].Cur.T.GetRotation(); TurnBy(15.f); EdtCheck(TEXT("turn by 15 degrees"), FMath::IsNearlyEqual(FMath::RadiansToDegrees(Q0.AngularDistance(Doc()[Id].Cur.T.GetRotation())), 15.0, 0.05));
			SetSel(TEXT("skala"), [](FItem& I) { I.Cur.T.SetScale3D(I.Cur.T.GetScale3D() * 1.25); });
			if (!IsNature(Doc()[Id].Piece)) { SetSel(TEXT("materiał"), [](FItem& I) { I.Cur.S0 = TEXT("PaintTeal"); }); SetSel(TEXT("odcień"), [](FItem& I) { I.Cur.Tint = OPMapNames::Tints()[5].C; }); }
			EdtCheck(TEXT("drawn where it was put"), EdtDrawn(World.Get(), Doc()[Id].Cur.T) == 1);
			Sel = { Id }; Duplicate(true); EdtCheck(TEXT("copy"), Sel.Num() == 1 && Sel[0] != Id && EdtDrawn(World.Get(), Doc()[Sel[0]].Cur.T) == 1);
		}
		// 2. drag along the floor
		if (AimAtPiece(TEXT("bench_a"), 2, 330.f) || AimAtPiece(TEXT("barrel_a"), 0, 300.f) || AimAtPiece(TEXT("candles"), 0, 300.f))
		{
			Press(Mouse); Release(); const int32 Id = Sel.Num() ? Sel[0] : 0; const FVector P0 = Doc()[Id].Cur.T.GetLocation(); FVector2D To; bSurface = true;
			if (Project(P0 + (Eye - P0).GetSafeNormal2D() * 60.0, To)) { Press(Mouse); DragTo(To); Release(); }
			const FVector D = Doc()[Id].Cur.T.GetLocation() - P0; EdtCheck(TEXT("dragging along the surface"), D.Size2D() > 15.0 && D.Size2D() < 200.0 && FMath::Abs(D.Z) < 5.0, Doc()[Id].Piece.ToString() + TEXT(" ") + D.ToCompactString());
		}
		for (int32 Front = 1; Front >= 0; --Front) if (AimAtPiece(TEXT("window_a"), 0, 420.f, Front == 1))   // along the wall it hangs on, seen from the front; then from any side, where it may wait but not jump off the wall
		{
			Press(Mouse); Release(); const int32 Id = Sel.Num() ? Sel[0] : 0; const FTransform T0 = Doc()[Id].Cur.T; const FVector Out = T0.GetRotation().GetAxisY(); FVector2D To;
			if (Project(WorldBox(Doc()[Id]).GetCenter() + T0.GetRotation().GetAxisX() * 45.0, To)) { Press(Mouse); DragTo(To); Release(); }
			const FVector D = Doc()[Id].Cur.T.GetLocation() - T0.GetLocation(); EdtCheck(Front ? TEXT("a window slides along its wall") : TEXT("a window seen from the side stays on its wall"), (!Front || D.Size() > 15.0) && D.Size() < 120.0 && FMath::Abs(FVector::DotProduct(D, Out)) < 6.0, D.ToCompactString() + TEXT(" ") + Doc()[Id].Piece.ToString() + TEXT(" at ") + T0.GetLocation().ToCompactString());
		}
		// the same drag on a few more windows, only logged and taken back: tells a broken rule from one awkward spot
		for (int32 n = 1; n <= 4; ++n) if (AimAtPiece(TEXT("window_a"), n, 420.f, true)) { Press(Mouse); Release(); if (!Sel.Num()) continue; const int32 Id = Sel[0]; const FTransform T0 = Doc()[Id].Cur.T; FVector2D To; const int32 Steps = Undo.Num(); if (Project(WorldBox(Doc()[Id]).GetCenter() + T0.GetRotation().GetAxisX() * 45.0, To)) { Press(Mouse); DragTo(To); Release(); } UE_LOG(LogTemp, Display, TEXT("OPEDITTEST window %d %s moved %s from %s"), n, *Doc()[Id].Piece.ToString(), *(Doc()[Id].Cur.T.GetLocation() - T0.GetLocation()).ToCompactString(), *T0.GetLocation().ToCompactString()); while (Undo.Num() > Steps) DoUndo(); }
		// many windows from any side: none may leave its wall for something that sticks out next to it (which window comes first differs between the editor and a package)
		{
			int32 Tried = 0, Slid = 0, Stuck = 0, Left = 0; FString Names; const FSoup* Sp = SoupOf(MeshOf(TEXT("window_a"))); const bool bMeshes = Sp && Sp->T.Num() > 0;
			if (!bMeshes) UE_LOG(LogTemp, Display, TEXT("OPEDITTEST note: no mesh triangles (a package run with -nullrhi): picks go by boxes, run it with -RenderOffscreen"));
			for (const int32 Turn : { 0, 1, 3, 5, 7, 9, 11, 13, 15 }) for (EdtFrom = 0, EdtTurn = Turn; AimAtPiece(TEXT("window_a"), 0, 420.f); ++EdtFrom)
			{
				const int32 Id = PickAt(Mouse); EdtFrom = FMath::Max(EdtFrom, Id); Press(Mouse); Release(); if (Sel.Num() != 1 || Sel[0] != Id) continue; ++Tried;
				const FTransform T0 = Doc()[Id].Cur.T; const FVector Out = T0.GetRotation().GetAxisY(); FVector2D To; const int32 Steps = Undo.Num(); if (!Project(WorldBox(Doc()[Id]).GetCenter() + T0.GetRotation().GetAxisX() * 45.0, To)) continue;
				Press(Mouse); DragTo(To); Release(); const FVector D = Doc()[Id].Cur.T.GetLocation() - T0.GetLocation(); FVector O, Dr; Ray(To, O, Dr); const bool bEdge = FMath::Abs(FVector::DotProduct(Dr, Out)) < 0.2; Slid += D.Size() > 15.0; Stuck += !bEdge && D.Size() <= 15.0;   // seen edge-on it may wait
				if (FMath::Abs(FVector::DotProduct(D, Out)) >= 6.0 || D.Size() > 150.0) { ++Left; Names += TEXT(" ") + T0.GetLocation().ToCompactString() + TEXT(" by ") + D.ToCompactString(); }
				while (Undo.Num() > Steps) DoUndo();
			}
			EdtFrom = EdtTurn = 0; EdtCheck(TEXT("windows seen from any side stay on their walls"), !bMeshes || (Tried > 50 && Slid > 25 && Stuck == 0 && Left == 0), FString::Printf(TEXT("%d tried, %d slid, %d stuck, %d left%s"), Tried, Slid, Stuck, Left, *Names.Left(300)));
		}
		// 2b. what a first-time player does: click a hanging lantern, drag it, save
		bool bLan = false; for (int32 n = 0; n < 12 && !bLan; ++n) if (AimAtPiece(TEXT("lan_round"), n, 420.f)) { TArray<int32> At; Attached({ PickAt(Mouse) }, At); bLan = At.Num() > 0; }
		if (bLan)
		{
			Press(Mouse); Release(); const int32 Id = Sel.Num() ? Sel[0] : 0; const FVector P0 = Doc()[Id].Cur.T.GetLocation(); TArray<int32> At; Attached({ Id }, At); const FVector L0 = At.Num() ? Doc()[At[0]].Cur.T.GetLocation() : P0; const FVector2D M0 = Mouse;
			Press(M0); DragTo(M0 + FVector2D(120, 40)); Release(); const FVector D = Doc()[Id].Cur.T.GetLocation() - P0; FVector2D Q0, Q1; Project(P0, Q0); Project(P0 + D, Q1);
			EdtCheck(TEXT("a hanging lantern follows the mouse, its light too"), D.Size() > 15.0 && FVector2D::Distance(Q1 - Q0, FVector2D(120, 40)) < 25.0 && At.Num() > 0 && (Doc()[At[0]].Cur.T.GetLocation() - L0).Equals(D, 0.1), FString::Printf(TEXT("%s, %d lights, on screen %s"), *D.ToCompactString(), At.Num(), *(Q1 - Q0).ToString()));
			TArray<FOPLanternGlow> G; OPLanterns::GlowOf(Doc()[Id].Piece, Doc()[Id].Cur.T, G); const bool bOld = OPAir::HasGlowAt(G.Num() ? G[0].Pos - D : P0); OPAir::Refresh(Map.Get()); bGlowDirty = false;
			EdtCheck(TEXT("its glow goes along"), G.Num() == 1 && bOld && OPAir::HasGlowAt(G[0].Pos) && !OPAir::HasGlowAt(G[0].Pos - D));
		}
		else EdtCheck(TEXT("a lantern can be clicked"), false);
		// 3. a lantern takes its light along
		{
			int32 Lan = -1; TArray<int32> At;
			for (int32 i = 0; i < Doc().Num() && Lan < 0; ++i) if (Doc()[i].Piece == FName(TEXT("lan_bracket"))) { At.Reset(); Attached({ i }, At); if (At.Num() == 2) Lan = i; }
			EdtCheck(TEXT("bracket with a lantern and a light"), Lan >= 0);
			if (Lan >= 0) { Sel = { Lan }; const FVector L0 = Doc()[At[1]].Cur.T.GetLocation(); Nudge(FVector(0, 0, 25)); EdtCheck(TEXT("the light moved with it"), FMath::IsNearlyEqual(Doc()[At[1]].Cur.T.GetLocation().Z - L0.Z, 25.0, 0.01) && Doc()[At[1]].Layer == LLight); }
		}
		// 4. add from the palette: a bench on the floor, a picture on a wall, a lantern with its light
		const FVector Sp = Map->GetSpawn(EOPTeam::Attack, 0).GetLocation(); int32 Added = 0;
		for (FName P : { FName(TEXT("bench_a")), FName(TEXT("lan_round")), FName(TEXT("Agave")) })
		{
			Aim(Sp + FVector(0, 0, 300), Sp + FVector(150.0 + 120.0 * Added, 60.0 * Added, 0)); StartAdding(P); FakeMouse = Mouse = FVector2D(W * 0.5, H * 0.5); Hits.Reset(); Solid.Reset(); MoveGhost(); PlaceGhost(false);
			const FItem& I = Doc()[Sel.Num() ? Sel[0] : 0]; const bool bOk = Sel.Num() == 1 && I.Piece == P && !I.Cur.bGone && I.bAdded; Added += bOk;
			EdtCheck(TEXT("added on the surface"), bOk && FMath::Abs(WorldBox(I).Min.Z - Sp.Z) < (P == FName(TEXT("lan_round")) ? 260.0 : 25.0), FString::Printf(TEXT("%s bottom %.1f floor %.1f"), *P.ToString(), WorldBox(I).Min.Z, Sp.Z));
		}
		{
			FVector O = Sp + FVector(0, 0, 200); FRayHit Wl; for (int32 k = 0; k < 8 && !(Wl.bHit && FMath::Abs(Wl.N.Z) < 0.1); ++k) { const FVector D(FMath::Cos(k * PI / 4), FMath::Sin(k * PI / 4), 0); Wl = Cast(O, D, {}, true); if (Wl.bHit) Aim(O, Wl.P); }
			StartAdding(TEXT("nb_clock")); FakeMouse = Mouse = FVector2D(W * 0.5, H * 0.5); MoveGhost(); PlaceGhost(false); const FItem& I = Doc()[Sel.Num() ? Sel[0] : 0];
			EdtCheck(TEXT("wall piece faces out of the wall"), Sel.Num() == 1 && FVector::DotProduct(I.Cur.T.GetRotation().GetAxisY(), Wl.N) > 0.95, Wl.N.ToCompactString());
		}
		// 5. remove, undo, redo
		if (AimAtPiece(TEXT("shutters_open"), 0, 350.f) || AimAtPiece(TEXT("window_b"), 0, 350.f))
		{
			Press(Mouse); Release(); const int32 Id = Sel.Num() ? Sel[0] : 0; const FTransform T = Doc()[Id].Cur.T; const int32 B = EdtDrawn(World.Get(), T);
			Remove(); const int32 A = EdtDrawn(World.Get(), T); DoUndo(); const int32 C = EdtDrawn(World.Get(), T); DoRedo(); EdtCheck(TEXT("remove, undo, redo"), A == B - 1 && C == B && Doc()[Id].Cur.bGone, FString::Printf(TEXT("%d %d %d"), B, A, C));
		}
		// 5b. covers: grid, collision, refusals
		{
			AOPMap* M = Map.Get(); EdtHash0 = EdtGrid(M); int32 U0 = -1, Moved = 0;
			EdtCheck(TEXT("covers: grid and collision agree"), EdtDisagree(World.Get(), M) == 0, FString::FromInt(EdtDisagree(World.Get(), M)));
			if (AimAtCover()) { const int32 P = PickAt(Mouse); Press(Mouse); Release(); U0 = CoverSel(); EdtCheck(TEXT("click takes the whole cover"), U0 >= 0 && U0 == P); }
			if (U0 < 0) { for (const FItem& I : Doc()) if (I.Layer == LCover) { U0 = I.Id; break; } EdtCheck(TEXT("cover picked with the mouse"), false); }
			for (int32 i = 0; i < Doc().Num() && Moved < 4; i += 7)
			{
				if (Doc()[i].Layer != LCover || Doc()[i].Cur.bGone) continue; Sel = { i }; TArray<FIntVector> A, B; CoverCells(Doc()[i].Cur, A); const int32 Un = Undo.Num();
				for (const FVector& D : { FVector(1, 0, 0), FVector(0, 1, 0), FVector(-1, 0, 0), FVector(0, -1, 0) }) { Nudge(D); if (Undo.Num() > Un) break; }
				if (Undo.Num() == Un) continue; ++Moved; CoverCells(Doc()[i].Cur, B); TArray<int32> Mb; Members(i, Mb);
				int32 Lost = 0; for (int32 m : Mb) if (Doc()[m].Layer != LLight && EdtDrawn(World.Get(), Doc()[m].Cur.T) < 1) ++Lost;
				EdtCheck(TEXT("cover moved by a cell"), Mb.Num() > 0 && Lost == 0 && M->GetCell(B[0].X, B[0].Y) == (char)B[0].Z && EdtSolid(World.Get(), M, B[0].X, B[0].Y) && EdtDisagree(World.Get(), M) == 0, FString::Printf(TEXT("%s, %d parts, %d not drawn, cell %d,%d -> %d,%d"), *NameOf(i), Mb.Num(), Lost, A[0].X, A[0].Y, B[0].X, B[0].Y));
				if (Moved == 2) { TurnBy(90.f); Duplicate(true); EdtCheck(TEXT("cover turned and copied"), CoverSel() >= 0 && CoverSel() != i && Doc()[CoverSel()].bAdded && EdtDisagree(World.Get(), M) == 0); }
				if (Moved == 3) { Remove(); EdtCheck(TEXT("cover removed"), Doc()[i].Cur.bGone && M->GetCell(B[0].X, B[0].Y) != (char)B[0].Z && !EdtSolid(World.Get(), M, B[0].X, B[0].Y)); }
			}
			EdtCheck(TEXT("covers could be moved"), Moved == 4, FString::FromInt(Moved));
			// a new crate from the palette, in front of the attackers' spawn, wherever it is allowed
			bool bPut = false; for (FName P : { FName(TEXT("cv_tea")), FName(TEXT("cv_drum")), FName(TEXT("crate_d")) })
				for (int32 k = 0; k < 400; ++k)
				{
					const FVector R = M->GetRandomWalkable(); Aim(R + FVector(-180, 0, 320), R); StartAdding(P); FakeMouse = Mouse = FVector2D(W * 0.5, H * 0.5); Hits.Reset(); Solid.Reset(); MoveGhost(); PlaceGhost(false);
					if (CoverSel() >= 0) { bPut = true; TArray<FIntVector> C; CoverCells(Doc()[CoverSel()].Cur, C); EdtCheck(TEXT("new cover has collision and stands in the grid"), M->GetCell(C[0].X, C[0].Y) == (char)C[0].Z && EdtSolid(World.Get(), M, C[0].X, C[0].Y), P.ToString()); break; }
					DropGhost();
				}
			// refusals: a spawn, a wall, every cell one by one until one would close a way
			{
				const uint32 Before = EdtGrid(M); TMap<FString, int32> Why; int32 Ok = 0; TArray<FIntVector> All; for (const FItem& I : Doc()) if (I.Layer == LCover && !I.Cur.bGone) CoverCells(I.Cur, All);
				for (int32 y = 0; y < AOPMap::GH; ++y) for (int32 x = 0; x < AOPMap::GW; ++x) { TArray<FIntVector> T = All; T.Add(FIntVector(x, y, 'c')); FString W2; if (M->SetCovers(T, W2)) ++Ok; else Why.FindOrAdd(W2)++; }
				FString S1, W3; for (const auto& K : Why) S1 += FString::Printf(TEXT("%s: %d; "), *K.Key, K.Value); RefreshCovers();
				EdtCheck(TEXT("places that would close a way are refused"), Why.FindRef(TEXT("to zamknęłoby przejście")) > 0 && Why.FindRef(TEXT("tu zaczynają gracze")) > 0 && EdtGrid(M) == Before, FString::Printf(TEXT("free %d; %s"), Ok, *S1));
			}
			EdtHash = EdtGrid(M); EdtCheck(TEXT("grid changed, collision agrees"), EdtHash != EdtHash0 && EdtDisagree(World.Get(), M) == 0);
		}
		{
			TArray<FEntry> Now; CollectEntries(Now); const int32 N = Undo.Num(); while (Undo.Num()) DoUndo(); TArray<FEntry> Zero; CollectEntries(Zero); EdtCheck(TEXT("undone: original grid"), EdtGrid(Map.Get()) == EdtHash0); while (Redo.Num()) DoRedo(); EdtCheck(TEXT("redone: same grid"), EdtGrid(Map.Get()) == EdtHash && EdtDisagree(World.Get(), Map.Get()) == 0); CollectEntries(EdtWant);
			EdtCheck(TEXT("everything undone and redone"), Zero.Num() == 0 && Undo.Num() == N && EdtMissing(Now, EdtWant) == 0 && Now.Num() == EdtWant.Num(), FString::Printf(TEXT("%d steps, %d left, %d entries"), N, Zero.Num(), EdtWant.Num()));
		}
		// 6. save; then the generator "changes a little": every remembered place is 8 cm off, and one entry points to a part that is gone
		SaveNow(); EdtCheck(TEXT("saved"), !Dirty() && HasSave(), FilePath()); SaveNow(); EdtCheck(TEXT("copy of the previous save"), FPaths::FileExists(FPaths::GetPath(FilePath()) / FPaths::GetBaseFilename(FilePath()) + TEXT(".poprzednia.json")));
		TArray<FEntry> Fl; int32 Lay = 0; FString Err, Text; FFileHelper::LoadFileToString(Text, *FilePath()); const bool bRead = ReadEntries(Text, Fl, Lay, Err); EdtCheck(TEXT("file reads back"), bRead && EdtMissing(EdtWant, Fl) == 0 && Fl.Num() == EdtWant.Num(), FString::Printf(TEXT("%d entries, layout %d %s"), Fl.Num(), Lay, *Err));
		for (FEntry& E1 : Fl) if (E1.Kind != 2) E1.Was.T.AddToTranslation(FVector(6, -5, 2));
		FEntry Lost; Lost.Kind = 0; Lost.Piece = TEXT("bench_a"); Lost.Was.T.SetLocation(FVector(0, 0, 9000)); Lost.Now = Lost.Was; Fl.Add(Lost);
		FFileHelper::SaveStringToFile(WriteEntries(Fl, {}), *FilePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		EdtPhase = 1; PC->OpenMapEditor(); return;
	}
	if (EdtPhase == 1)
	{
		TArray<FEntry> Got; CollectEntries(Got);
		EdtCheck(TEXT("second start: same changes in spite of moved originals"), EdtMissing(EdtWant, Got) == 0 && Got.Num() == EdtWant.Num(), FString::Printf(TEXT("want %d, got %d, missing %d"), EdtWant.Num(), Got.Num(), EdtMissing(EdtWant, Got)));
		EdtCheck(TEXT("the lost entry is reported and kept"), Orphans().Num() == 1);
		SaveNow(); FString Text, Err; TArray<FEntry> Fl; int32 Lay = 0; FFileHelper::LoadFileToString(Text, *FilePath()); ReadEntries(Text, Fl, Lay, Err); EdtCheck(TEXT("it stays in the file"), Fl.Num() == EdtWant.Num() + 1, FString::FromInt(Fl.Num()));
		EdtInst = EdtAll(World.Get()); EdtCheck(TEXT("second start: same covers"), EdtGrid(Map.Get()) == EdtHash && EdtDisagree(World.Get(), Map.Get()) == 0);
		// a normal match on this map
		EdtPhase = 2; OPS().bMapEdits = true; EdtWait = 0; UGameplayStatics::OpenLevel(PC, FName(TEXT("/Engine/Maps/Entry")), true, TEXT("Bots=0"));
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt) -> bool
		{
			UWorld* Wd = EdtWorld(); if (!Wd || Editing() || !AOPMap::Get(Wd)) return true;
			EdtWait += Dt; if (EdtWait < 4.0) return true;
			if (EdtPhase == 2)
			{
				EdtCheck(TEXT("match: the changes are active, no editor"), Active() && !FOPMapEditor::Get(Wd) && Doc().Num() == 0);
				int32 Bad = 0, Seen = 0; for (const FEntry& E : EdtWant) { if (E.Layer == LLight || E.Layer == LCover) continue; ++Seen; if (E.Kind == 1 ? EdtDrawn(Wd, E.Was.T) > 0 : EdtDrawn(Wd, E.Now.T) != 1) { ++Bad; UE_LOG(LogTemp, Display, TEXT("OPEDITTEST   not as saved: %s kind %d at %s, drawn %d"), *E.Piece.ToString(), E.Kind, *E.Now.T.GetLocation().ToCompactString(), EdtDrawn(Wd, E.Kind == 1 ? E.Was.T : E.Now.T)); } }
				EdtCheck(TEXT("match: every change is on the map"), Bad == 0, FString::Printf(TEXT("%d checked, %d wrong, %d instances"), Seen, Bad, EdtAll(Wd)));
				int32 Gl = 0, GlBad = 0; for (const FEntry& E : EdtWant) { TArray<FOPLanternGlow> G; if (E.Kind == 1 || E.Now.bGone || (E.Layer != LLantern && !(E.Layer == LTown && E.Kind == 2)) || !OPLanterns::GlowOf(E.Piece, E.Now.T, G)) continue; ++Gl; GlBad += !OPAir::HasGlowAt(G[0].Pos); }
				EdtCheck(TEXT("match: moved and added lanterns glow in their new place"), Gl > 0 && GlBad == 0, FString::Printf(TEXT("%d lanterns, %d wrong"), Gl, GlBad));
				EdtCheck(TEXT("match: covers stand in the grid and have collision"), EdtGrid(AOPMap::Get(Wd)) == EdtHash && EdtDisagree(Wd, AOPMap::Get(Wd)) == 0);
				FString Err; EdtCheck(TEXT("original restored"), Forget(Err) && !HasSave(), Err);
				EdtPhase = 3; EdtWait = 0; UGameplayStatics::OpenLevel(Wd, FName(TEXT("/Engine/Maps/Entry")), true, TEXT("Bots=0")); return true;
			}
			EdtCheck(TEXT("without a file nothing runs"), !Active()); int32 Back = 0; for (const FEntry& E : EdtWant) if (E.Layer < LLight && E.Kind != 2 && EdtDrawn(Wd, E.Was.T) >= 1) ++Back; int32 Need = 0; for (const FEntry& E : EdtWant) Need += E.Layer < LLight && E.Kind != 2;
			EdtCheck(TEXT("the original parts are back"), Back == Need && EdtGrid(AOPMap::Get(Wd)) == EdtHash0, FString::Printf(TEXT("%d of %d"), Back, Need));
			UE_LOG(LogTemp, Display, TEXT("OPEDITTEST RESULT %s (%d failed)"), EdtFails ? TEXT("FAIL") : TEXT("PASS"), EdtFails); FPlatformMisc::RequestExit(false); return false;
		}));
	}
}

void FOPMapEditor::ShotTick()
{
	if (!bShots || OPLightBusy(World.Get()) || ++TestWait < 40) return;
	const int32 Every = 240, At = 200; if ((TestWait - 40) % Every != 0 && (TestWait - 40) % Every != At) return;
	const bool bShoot = (TestWait - 40) % Every == At; const int32 i = (TestWait - 40) / Every;
	static const TCHAR* const Nm[] = { TEXT("01_start"), TEXT("02_zaznaczona_lawka"), TEXT("03_obrot"), TEXT("04_paleta_szukanie"), TEXT("05_dodawanie"), TEXT("06_material"), TEXT("07_lampion_i_swiatlo"), TEXT("08_klawisze"), TEXT("09_menu"), TEXT("10_po_swietle"), TEXT("11_oslona"), TEXT("12_nowa_oslona"), TEXT("13_swieto"), TEXT("14_swiatla"), TEXT("15_sciany"), TEXT("16_rosliny_cyprys"), TEXT("17_ulica") };
	if (i >= UE_ARRAY_COUNT(Nm)) { FPlatformMisc::RequestExit(false); bShots = false; return; }
	if (bShoot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/edytor_%s.png"), Nm[i]), true, false); return; }
	bFake = true; Ask.bOn = false; ApplyCamera();
	auto Pick = [&](FName P, int32 N, float D) { if (AimAtPiece(P, N, D)) Select(PickAt(Mouse), false); };
	switch (i)
	{
	case 0: FakeMouse = FVector2D(W * 0.55, H * 0.5); break;
	case 1: Pick(TEXT("bench_a"), 0, 380.f); if (!Sel.Num()) Pick(TEXT("cluster_a"), 0, 380.f); break;
	case 2: Mode = EMode::Turn; TurnBy(30.f); break;
	case 3: Sel.Reset(); Mode = EMode::Move; Search = TEXT("lampion"); bRefilter = true; break;
	case 4: Search.Reset(); Cat = OPMapNames::CGreen; bRefilter = true; { const FVector Sp = Map->GetSpawn(EOPTeam::Attack, 0).GetLocation(); Aim(Sp + FVector(0, 0, 240), Sp + FVector(420, 60, 40)); } StartAdding(TEXT("Agave")); FakeMouse = FVector2D(W * 0.55, H * 0.55); break;
	case 5: DropGhost(); Cat = OPMapNames::CStreet; bRefilter = true; Pick(TEXT("bench_a"), 0, 380.f); if (!Sel.Num()) Pick(TEXT("window_a"), 0, 380.f); Pop = 1; PopY = H * 0.45f; SetSel(TEXT("materiał"), [](FItem& I) { I.Cur.S0 = TEXT("PaintTeal"); }); break;
	case 6: Pop = 0; Cat = OPMapNames::CLight; bRefilter = true; Pick(TEXT("lan_round"), 2, 420.f); if (Sel.Num()) { TArray<int32> A; Attached(Sel, A); if (A.Num()) Select(A[0], false); } break;
	case 7: bHelp = true; break;
	case 8: bHelp = false; PC->SetMenuOpen(true); break;
	case 10: Mode = EMode::Move; if (AimAtCover()) Select(PickAt(Mouse), false); break;
	case 11: Cat = OPMapNames::CGoods; bRefilter = true; { const FVector Sp = Map->GetSpawn(EOPTeam::Attack, 0).GetLocation(); Aim(Sp + FVector(-150, 0, 260), Sp + FVector(500, 0, 60)); } StartAdding(TEXT("cv_tea")); FakeMouse = FVector2D(W * 0.5, H * 0.55); break;
	case 12: DropGhost(); Cat = OPMapNames::CFest; bRefilter = true; break;
	case 13: Cat = OPMapNames::CLight; bRefilter = true; break;
	case 14: Cat = OPMapNames::CWall; bRefilter = true; break;
	case 15: Cat = OPMapNames::CGreen; bRefilter = true; { const FVector Sp = Map->GetSpawn(EOPTeam::Attack, 0).GetLocation(); Aim(Sp + FVector(0, 0, 240), Sp + FVector(700, 60, 140)); for (const FPal& P : Pal) if (P.Name == TEXT("Cyprys")) { StartAdding(P.Piece); break; } } break;
	case 16: DropGhost(); Cat = OPMapNames::CStreet; bRefilter = true; break;
	default: PC->SetMenuOpen(false); { const FVector Sp = Map->GetSpawn(EOPTeam::Attack, 0).GetLocation(); Aim(Sp + FVector(-150, 0, 260), Sp + FVector(500, 0, 60)); StartAdding(TEXT("lan_round")); FakeMouse = Mouse = FVector2D(W * 0.5, H * 0.55); Hits.Reset(); Solid.Reset(); MoveGhost(); PlaceGhost(false); Light(); } break;
	}
}
#endif
