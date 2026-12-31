// Map editor: everything drawn on the screen (panels, handles, outlines) and the clicks on it.
#include "OPMapEditor.h"
#include "OPMapNames.h"
#include "OPHUD.h"
#include "OPMap.h"
#include "OPKitNature.h"
#include "OPLight.h"
#include "OPLoading.h"
#include "OPPlayerController.h"
#include "OPSettings.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"

using namespace OPMapEdit;

namespace
{
	const FLinearColor EdAxis[3] = { OPUi::Col(255, 96, 60), OPUi::Col(120, 224, 96), OPUi::Col(96, 160, 255) };
	const TCHAR* const EdAxisName[3] = { TEXT("X"), TEXT("Y"), TEXT("Z") };
	FString EdNum(double V, int32 Dec) { FString S = FString::Printf(TEXT("%.*f"), Dec, FMath::Abs(V) < 0.5 * FMath::Pow(10.0, -Dec) ? 0.0 : V); return S.Replace(TEXT("."), TEXT(",")); }
}

// ------------------------------------------------------------------------------------------------ building blocks

void FOPMapEditor::Say(const FString& T, bool bBad) { Note = T; bNoteBad = bBad; NoteUntil = (World.IsValid() ? World->GetRealTimeSeconds() : 0.0) + (bBad ? 6.0 : 4.0); }
bool FOPMapEditor::OverUi() const { if (Ask.bOn) return true; for (const FBox2D& B : Solid) if (B.IsInside(Mouse)) return true; return false; }

void FOPMapEditor::Panel(float X, float Y, float Bw, float Bh, float Alpha)
{
	Hud->Panel(X, Y, Bw, Bh, OPUi::Col(17, 14, 42, Alpha), OPUi::BrassDim);
	Solid.Add(FBox2D(FVector2D(X, Y), FVector2D(X + Bw, Y + Bh)));
}
void FOPMapEditor::Txt(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align, OPUi::EFace F) { Hud->TextBox(T, X, Y, Bw, Bh, Size, C, Align, F); }

void FOPMapEditor::Btn(FName Name, const FString& T, float X, float Y, float Bw, float Bh, TFunction<void()> Fn, bool bOn, bool bEnabled, int32 Size)
{
	OPUi::FState St; St.bSelected = bOn; St.bEnabled = bEnabled; St.bHover = bEnabled && Over(X, Y, Bw, Bh); St.bPress = St.bHover && bLmb;
	const OPUi::FStyle L = OPUi::Control(St);
	Hud->Rect(X, Y, Bw, Bh, L.Fill);
	const float Th = FMath::Max(1.f, S); Hud->Rect(X, Y, Bw, Th, L.Line); Hud->Rect(X, Y + Bh - Th, Bw, Th, L.Line); Hud->Rect(X, Y, Th, Bh, L.Line); Hud->Rect(X + Bw - Th, Y, Th, Bh, L.Line);
	Txt(T, X + 4.f * S, Y, Bw - 8.f * S, Bh, Size, L.Text, 1, bOn ? OPUi::EFace::Bold : OPUi::EFace::Medium);
	if (bEnabled) Hits.Add({ X, Y, Bw, Bh, Name, MoveTemp(Fn) });
}

/** Label and a value that can be clicked and typed over. */
void FOPMapEditor::Field(FName Name, const FString& Label, const FString& Value, float X, float Y, float Bw, TFunction<void(const FString&)> Set)
{
	const float Lw = Label.IsEmpty() ? 0.f : 22.f * S, Bh = 28.f * S; const bool bEd = TypeIn == Name;
	if (Lw > 0) Txt(Label, X, Y, Lw, Bh, 16, Label == TEXT("X") ? EdAxis[0] : (Label == TEXT("Y") ? EdAxis[1] : (Label == TEXT("Z") ? EdAxis[2] : OPUi::Muted)), 0, OPUi::EFace::Bold);
	OPUi::FState St; St.bFocus = bEd; St.bHover = Over(X + Lw, Y, Bw - Lw, Bh); const OPUi::FStyle L = OPUi::Control(St);
	Hud->Rect(X + Lw, Y, Bw - Lw, Bh, L.Fill); Hud->Rect(X + Lw, Y + Bh - FMath::Max(1.f, S), Bw - Lw, FMath::Max(1.f, S), L.Line);
	const bool bCaret = FMath::Fmod(World->GetRealTimeSeconds(), 1.0) < 0.5;
	Txt(bEd ? Typed + (bCaret ? TEXT("|") : TEXT("")) : Value, X + Lw + 6.f * S, Y, Bw - Lw - 10.f * S, Bh, 16, bEd ? OPUi::AmberHi : OPUi::Text);
	Hits.Add({ X + Lw, Y, Bw - Lw, Bh, Name, [this, Name, Set]() { TypeIn = Name; Typed.Reset(); TypeFn = Set; } });
}

void FOPMapEditor::EndType(bool bUse)
{
	if (TypeIn.IsNone()) return;
	const bool bSearch = TypeIn == FName(TEXT("pal.search")); TFunction<void(const FString&)> F = MoveTemp(TypeFn); const FString T = Typed;
	TypeIn = NAME_None; TypeFn = nullptr; Typed.Reset();
	if (F && (bSearch ? !bUse : bUse && !T.IsEmpty())) F(bSearch ? FString() : T);   // the search works while typing; Esc clears it
}

bool FOPMapEditor::TypeKey(const FKey& K, EInputEvent)
{
	const bool bSearch = TypeIn == FName(TEXT("pal.search"));
	if (K == EKeys::BackSpace) { if (!Typed.IsEmpty()) Typed.LeftChopInline(1); }
	else if (K == EKeys::Enter || K == EKeys::Tab) { if (bSearch) { TypeIn = NAME_None; TypeFn = nullptr; } else EndType(true); return true; }
	else if (Typed.Len() < 24)
	{
		const FString N = K.GetFName().ToString(); TCHAR C = 0;
		static const TCHAR* const Dg[] = { TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine") };
		for (int32 i = 0; i < 10; ++i) if (N == Dg[i] || N == FString(TEXT("NumPad")) + Dg[i]) C = TEXT('0') + i;
		if (K == EKeys::Period || K == EKeys::Decimal || K == EKeys::Comma) C = TEXT('.');
		else if (K == EKeys::Hyphen || K == EKeys::Subtract) C = TEXT('-');
		else if (bSearch && K == EKeys::SpaceBar) C = TEXT(' ');
		else if (bSearch && N.Len() == 1 && FChar::IsAlpha(N[0])) C = FChar::ToLower(N[0]);
		if (C) Typed.AppendChar(C);
	}
	if (bSearch && TypeFn) TypeFn(Typed);
	return true;
}

bool FOPMapEditor::ClickUi(const FVector2D& M)
{
	for (int32 i = Hits.Num() - 1; i >= 0; --i)
	{
		const FHitRect& R = Hits[i];
		if (M.X < R.X || M.X > R.X + R.W || M.Y < R.Y || M.Y > R.Y + R.H) continue;
		TFunction<void()> F = R.Fn; const FName Nm = R.Name;   // the callback may rebuild the list
		if (TypeIn != Nm) { if (TypeIn == FName(TEXT("pal.search"))) { TypeIn = NAME_None; TypeFn = nullptr; } else EndType(true); }
		if (F) F();
		return true;
	}
	return OverUi();
}

// ------------------------------------------------------------------------------------------------ over the world

/** Outline: the edges between a face that looks at the camera and one that does not. */
void FOPMapEditor::OutlineOf(OPDraw::FTris& T, const FItem& I, const FLinearColor& C, float Th)
{
	auto Ln = [&](const FVector& A, const FVector& B) { FVector2D Pa, Pb; if (ProjectLine(A, B, Pa, Pb)) OPDraw::Line(T, Pa, Pb, Th, C); };
	if (I.Layer == LCover) { const int32 U = (int32)(&I - Doc().GetData()); for (const FItem& M : Doc()) if (M.Cover == U && !M.Cur.bGone && M.Layer != LLight) OutlineOf(T, M, C, Th); return; }
	const FSoup* Sp = I.Layer == LLight ? nullptr : SoupOf(MeshOf(I.Piece));
	if (Sp && Sp->T.Num() && Sp->T.Num() < 9000 && !IsNature(I.Piece))   // leaves are cut out of large cards: their edges are not the shape one sees
	{
		const FVector3f Cl(I.Cur.T.InverseTransformPosition(Eye)); TArray<uint8> Fr; Fr.SetNumUninitialized(Sp->T.Num());
		for (int32 t = 0; t < Sp->T.Num(); ++t) { const FVector3f& A = Sp->V[Sp->T[t].X]; Fr[t] = FVector3f::DotProduct(FVector3f::CrossProduct(Sp->V[Sp->T[t].Y] - A, Sp->V[Sp->T[t].Z] - A), Cl - A) > 0.f; }
		TArray<const FSoup::FEdge*> Ed; for (const FSoup::FEdge& E : Sp->E) if (E.T1 < 0 || Fr[E.T0] != Fr[E.T1]) Ed.Add(&E);
		if (Ed.Num() < 700) { for (const FSoup::FEdge* E : Ed) Ln(I.Cur.T.TransformPosition(FVector(Sp->V[E->A])), I.Cur.T.TransformPosition(FVector(Sp->V[E->B]))); return; }
	}   // a finely carved part would drown in its own lines: one line round it
	if (Sp && Sp->T.Num())   // one line round the whole part
	{
		TArray<FVector2D> Q; const int32 St = 1 + Sp->T.Num() / 6000; const float In = IsNature(I.Piece) ? 0.35f : 1.f; FVector2D A;   // leaves fill only the middle of their cards
		for (int32 k = 0; k < Sp->T.Num(); k += St)
		{
			const FIntVector& Tr = Sp->T[k]; const FVector3f Md = (Sp->V[Tr.X] + Sp->V[Tr.Y] + Sp->V[Tr.Z]) / 3.f;
			for (int32 c = 0; c < 3; ++c) if (Project(I.Cur.T.TransformPosition(FVector(FMath::Lerp(Md, Sp->V[Tr[c]], In))), A)) Q.Add(A);
		}
		Q.Sort([](const FVector2D& L, const FVector2D& R) { return L.X < R.X || (L.X == R.X && L.Y < R.Y); });
		TArray<FVector2D> Hl; if (Q.Num() < 3) return;
		for (int32 Ps = 0; Ps < 2; ++Ps)
		{
			const int32 F = Hl.Num();
			for (int32 k = 0; k < Q.Num(); ++k) { const FVector2D& N = Q[Ps ? Q.Num() - 1 - k : k]; while (Hl.Num() >= F + 2 && FVector2D::CrossProduct(Hl.Last() - Hl.Last(1), N - Hl.Last(1)) <= 0) Hl.Pop(); Hl.Add(N); }
			Hl.Pop();
		}
		for (int32 k = 0; k < Hl.Num(); ++k) OPDraw::Line(T, Hl[k], Hl[(k + 1) % Hl.Num()], Th, C);
		return;
	}
	FVector Mn, Mx; if (!Bounds(I.Piece, Mn, Mx)) return;
	FVector P[8]; for (int32 k = 0; k < 8; ++k) P[k] = I.Cur.T.TransformPosition(FVector((k & 1) ? Mx.X : Mn.X, (k & 2) ? Mx.Y : Mn.Y, (k & 4) ? Mx.Z : Mn.Z));
	for (int32 k = 0; k < 8; ++k) for (int32 b = 1; b < 8; b <<= 1) if (!(k & b)) Ln(P[k], P[k | b]);
}

void FOPMapEditor::DrawWorld()
{
	OPDraw::FTris T; const TArray<FItem>& Dc = Doc();
	if (bIcons)
		for (int32 i = 0; i < Dc.Num(); ++i)
		{
			if (Dc[i].Layer != LLight || Dc[i].Cur.bGone) continue;
			const FVector P = Dc[i].Cur.T.GetLocation(); const double D = FVector::Dist(P, Eye); FVector2D Sp; if (D > 2000.0 || !Project(P, Sp)) continue;
			const bool bOn = Sel.Contains(i) || Hover == i; const float R = (bOn ? 9.f : 6.f) * S, Al = bOn ? 1.f : FMath::Clamp(1.4f - (float)D / 1600.f, 0.25f, 0.8f);
			OPDraw::Ellipse(T, Sp, R + 2.f * S, R + 2.f * S, FLinearColor(0.01f, 0.01f, 0.03f, 0.7f * Al), 14); OPDraw::Ellipse(T, Sp, R, R, OPUi::A(OPUi::AmberHi, Al), 14);
		}
	if (Hover >= 0 && !Sel.Contains(Hover) && Drag == EDrag::None) OutlineOf(T, Dc[Hover], OPUi::A(OPUi::Text, 0.75f), FMath::Max(1.f, 1.2f * S));
	int32 N = 0; for (int32 Id : Sel) if (++N <= 40) OutlineOf(T, Dc[Id], OPUi::Amber, FMath::Max(1.f, 1.8f * S));
	if (Ghost.Num() && bGhostShown) OutlineOf(T, Dc[Ghost[0]], CoverWhy.IsEmpty() ? OPUi::AmberHi : EdAxis[0], FMath::Max(1.f, 1.6f * S));
	const int32 Cv = Ghost.Num() && bGhostShown && Dc[Ghost[0]].Layer == LCover ? Ghost[0] : CoverSel();
	if (Cv >= 0 && !Dc[Cv].Cur.bGone)   // the cells it takes
	{
		TArray<FIntVector> Cs; CoverCells(Dc[Cv].Cur, Cs); const FLinearColor Co = CoverWhy.IsEmpty() ? OPUi::Amber : EdAxis[0];
		for (const FIntVector& Cc : Cs) { FVector Q = AOPMap::GetCellCenter(Cc.X, Cc.Y); Q.Z = Dc[Cv].Cur.T.GetLocation().Z + 2.0; for (int32 k = 0; k < 4; ++k) { static const double Ox[5] = { -50, 50, 50, -50, -50 }, Oy[5] = { -50, -50, 50, 50, -50 }; FVector2D Pa, Pb; if (ProjectLine(Q + FVector(Ox[k], Oy[k], 0), Q + FVector(Ox[k + 1], Oy[k + 1], 0), Pa, Pb)) OPDraw::Line(T, Pa, Pb, 2.5f * S, Co); } }
	}
	for (int32 Id : Sel)   // reach of a selected light
		if (Dc[Id].Layer == LLight) for (int32 a = 0; a < 3; ++a) for (int32 k = 0; k < 48; ++k)
		{
			auto P = [&](int32 q) { const double An = 2 * PI * q / 48; FVector V = FVector::ZeroVector; V[(a + 1) % 3] = FMath::Cos(An); V[(a + 2) % 3] = FMath::Sin(An); return Dc[Id].Cur.T.GetLocation() + V * Dc[Id].Cur.Radius * 100.0; };
			FVector2D Pa, Pb; if (ProjectLine(P(k), P(k + 1), Pa, Pb)) OPDraw::Line(T, Pa, Pb, S, OPUi::A(OPUi::Amber, 0.4f));
		}
	FVector P;
	if (PivotOf(P) && !Ghost.Num() && Drag != EDrag::Surface)
	{
		const double L = FVector::Dist(P, Eye) * 0.17; const int32 Hot = Drag != EDrag::None && Drag != EDrag::Press ? (Drag == EDrag::SizeAll ? 3 : Axis) : HotAxis;
		FVector2D C, E, Pa, Pb;
		for (int32 a = 0; a < 3 && !(Mode == EMode::Size && Sel.Num() > 1); ++a)
		{
			if (!AxisOk(a)) continue;
			const FVector A = AxisDir(a); const FLinearColor Co = Hot == a ? OPUi::AmberHi : EdAxis[a]; const float Th = (Hot == a ? 5.f : 3.5f) * S;
			if (Mode == EMode::Turn)
			{
				FVector U, V; A.FindBestAxisVectors(U, V); V = FVector::CrossProduct(A, U);
				for (int32 k = 0; k < 64; ++k) { auto Q = [&](int32 q) { const double An = 2 * PI * q / 64; return P + (U * FMath::Cos(An) + V * FMath::Sin(An)) * L; }; if (ProjectLine(Q(k), Q(k + 1), Pa, Pb)) OPDraw::Line(T, Pa, Pb, Th, Co); }
				continue;
			}
			if (ProjectLine(P, P + A * (AxisFrom(a) + L * 0.15), Pa, Pb)) OPDraw::Line(T, Pa, Pb, 1.5f * S, OPUi::A(Co, 0.6f));
			if (!ProjectLine(P + A * (AxisFrom(a) + L * 0.15), P + A * (AxisFrom(a) + L * 0.7), Pa, Pb)) continue;
			OPDraw::Line(T, Pa, Pb, Th, Co);
			if (Mode == EMode::Move) { const FVector2D Dn = (Pb - Pa).GetSafeNormal(), Nr(-Dn.Y, Dn.X); const FVector2D Tr[3] = { Pb + Dn * 16.0 * S, Pb + Nr * 7.0 * S, Pb - Nr * 7.0 * S }; OPDraw::Poly(T, Tr, 3, Co); }
			else { const FVector2D Sq[4] = { Pb + FVector2D(-7, -7) * S, Pb + FVector2D(7, -7) * S, Pb + FVector2D(7, 7) * S, Pb + FVector2D(-7, 7) * S }; OPDraw::Poly(T, Sq, 4, Co); }
		}
		if (Project(P, C)) { const float R = (Hot == 3 ? 10.f : 7.f) * S; OPDraw::Ellipse(T, C, R + 2.f * S, R + 2.f * S, FLinearColor(0.01f, 0.01f, 0.03f, 0.8f), 16); OPDraw::Ellipse(T, C, R, R, Hot == 3 ? OPUi::AmberHi : OPUi::Text, 16); }
		(void)E;
	}
	if (T.Num()) OPDraw::Draw(Hud->Canvas, T);
	if (PivotOf(P) && !Ghost.Num() && Drag != EDrag::Surface && Mode != EMode::Turn && !(Mode == EMode::Size && Sel.Num() > 1))
	{
		const double L = FVector::Dist(P, Eye) * 0.17; FVector2D Q;
		for (int32 a = 0; a < 3; ++a) if (AxisOk(a) && Project(P + AxisDir(a) * (AxisFrom(a) + L * 0.92), Q)) Hud->Text(EdAxisName[a], Q.X, Q.Y - 9.f * S, 16, EdAxis[a], 1, OPUi::EFace::Bold);
	}
	// what is under the mouse
	if (Hover >= 0 && Drag == EDrag::None && !Ghost.Num())
	{
		const FString Nm = NameOf(Hover) + (Dc[Hover].Layer == LCover ? TEXT("  (osłona z kolizją)") : TEXT("")); const float Bw = Hud->TextW(Nm, 17) + 24.f * S, Bx = FMath::Min(Mouse.X + 18.f * S, W - Bw - 8.f * S), By = Mouse.Y + 20.f * S;
		Hud->Rect(Bx, By, Bw, 28.f * S, OPUi::HudPanel); Txt(Nm, Bx + 12.f * S, By, Bw - 20.f * S, 28.f * S, 17, OPUi::Text);
	}
	if (!CoverWhy.IsEmpty() && (Ghost.Num() ? bGhostShown : Grab.Num() > 0))
	{
		const FString Tx = TEXT("Nie można: ") + CoverWhy; const float Bw = Hud->TextW(Tx, 18) + 24.f * S; Hud->Rect(Mouse.X + 18.f * S, Mouse.Y + 18.f * S, Bw, 30.f * S, OPUi::HudPanel); Txt(Tx, Mouse.X + 30.f * S, Mouse.Y + 18.f * S, Bw - 20.f * S, 30.f * S, 18, EdAxis[0], 0, OPUi::EFace::Bold);
	}
	// live measure while dragging
	if (Grab.Num() && Drag != EDrag::Press && Drag != EDrag::None)
	{
		const FTransform &A = Grab[0].Was.T, &B = Dc[Grab[0].Id].Cur.T; const FVector D = B.GetLocation() - A.GetLocation(); FString M;
		if (Drag == EDrag::Ring) { const float An = FMath::RadiansToDegrees(A.GetRotation().AngularDistance(B.GetRotation())); M = FString::Printf(TEXT("%s°"), *EdNum(FMath::Min(An, 360.f - An), 0)); }
		else if (Drag == EDrag::SizeAxis || Drag == EDrag::SizeAll) M = FString::Printf(TEXT("× %s"), *EdNum(B.GetScale3D()[Drag == EDrag::SizeAll ? 0 : Axis] / A.GetScale3D()[Drag == EDrag::SizeAll ? 0 : Axis], 2));
		else M = FString::Printf(TEXT("X %s   Y %s   Z %s cm"), *EdNum(D.X, 0), *EdNum(D.Y, 0), *EdNum(D.Z, 0));
		const float Bw = Hud->TextW(M, 18) + 24.f * S; Hud->Rect(Mouse.X + 18.f * S, Mouse.Y - 40.f * S, Bw, 30.f * S, OPUi::HudPanel); Txt(M, Mouse.X + 30.f * S, Mouse.Y - 40.f * S, Bw - 20.f * S, 30.f * S, 18, OPUi::AmberHi, 0, OPUi::EFace::Bold);
	}
}

// ------------------------------------------------------------------------------------------------ panels

void FOPMapEditor::DrawTop()
{
	const float Bh = 36.f * S, Y = 8.f * S, Gp = 4.f * S, Lh = 52.f * S;
	Hud->Rect(0, 0, W, Lh, OPUi::Col(17, 14, 42, 0.94f)); Hud->Rect(0, Lh - FMath::Max(1.f, S), W, FMath::Max(1.f, S), OPUi::BrassDim); Solid.Add(FBox2D(FVector2D(0, 0), FVector2D(W, Lh)));
	float X = 10.f * S;
	auto B = [&](FName N, const TCHAR* T, float Wd, TFunction<void()> F, bool bOn = false, bool bEn = true) { Btn(N, T, X, Y, Wd * S, Bh, MoveTemp(F), bOn, bEn); X += Wd * S + Gp; };
	auto Lab = [&](const TCHAR* T, float Wd) { X += 8.f * S; Txt(T, X, Y, Wd * S, Bh, 15, OPUi::Muted); X += Wd * S; };
	B(TEXT("top.pal"), TEXT("Dodaj część"), 118, [this]() { bPalette = !bPalette; }, bPalette);
	X += 8.f * S;
	B(TEXT("top.move"), TEXT("1 Przesuń"), 96, [this]() { Mode = EMode::Move; }, Mode == EMode::Move);
	B(TEXT("top.turn"), TEXT("2 Obróć"), 84, [this]() { Mode = EMode::Turn; }, Mode == EMode::Turn);
	B(TEXT("top.size"), TEXT("3 Skaluj"), 84, [this]() { Mode = EMode::Size; }, Mode == EMode::Size);
	Lab(TEXT("Siatka"), 52);
	static const int32 Gs[4] = { 0, 1, 5, 25 }; static const TCHAR* const Gn[4] = { TEXT("wył."), TEXT("1"), TEXT("5"), TEXT("25") };
	for (int32 i = 0; i < 4; ++i) B(FName(*FString::Printf(TEXT("top.grid%d"), Gs[i])), Gn[i], i ? 36 : 44, [this, i]() { GridCm = Gs[i]; }, GridCm == Gs[i]);
	Txt(TEXT("cm"), X, Y, 26.f * S, Bh, 15, OPUi::Muted); X += 26.f * S;
	Lab(TEXT("Kąt"), 32);
	static const int32 As[4] = { 0, 5, 15, 45 }; static const TCHAR* const An[4] = { TEXT("wył."), TEXT("5°"), TEXT("15°"), TEXT("45°") };
	for (int32 i = 0; i < 4; ++i) B(FName(*FString::Printf(TEXT("top.ang%d"), As[i])), An[i], i ? 40 : 44, [this, i]() { TurnStep = As[i]; }, TurnStep == As[i]);
	X += 8.f * S;
	B(TEXT("top.surf"), TEXT("Do powierzchni"), 128, [this]() { bSurface = !bSurface; }, bSurface);
	B(TEXT("top.local"), bLocal ? TEXT("Osie części") : TEXT("Osie mapy"), 100, [this]() { bLocal = !bLocal; }, bLocal);
	B(TEXT("top.undo"), TEXT("Cofnij"), 70, [this]() { DoUndo(); }, false, Undo.Num() > 0);
	B(TEXT("top.redo"), TEXT("Ponów"), 70, [this]() { DoRedo(); }, false, Redo.Num() > 0);
	// right side
	const float Rw = 8.f * S; float Rx = W - 10.f * S;
	auto R = [&](FName N, const TCHAR* T, float Wd, TFunction<void()> F, bool bOn = false, bool bEn = true) { Rx -= Wd * S; Btn(N, T, Rx, Y, Wd * S, Bh, MoveTemp(F), bOn, bEn); Rx -= Gp; };
	R(TEXT("top.menu"), TEXT("Menu"), 66, [this]() { PC->SetMenuOpen(true); });
	R(TEXT("top.reset"), TEXT("Przywróć oryginał"), 142, [this]() { AskReset(); });
	R(TEXT("top.play"), TEXT("Graj na tej mapie"), 146, [this]() { PlayNow(); });
	R(TEXT("top.save"), Dirty() ? TEXT("Zapisz *") : TEXT("Zapisz"), 86, [this]() { SaveNow(); }, Dirty());
	const bool bBusy = OPLightBusy(World.Get());
	R(TEXT("top.light"), bBusy ? TEXT("Liczę światło…") : TEXT("Przelicz światło"), 134, [this]() { Light(); }, bLightOld && !bBusy, !bBusy);
	(void)Rw;
}

void FOPMapEditor::DrawPalette()
{
	ScrollArea = FBox2D(ForceInit); if (!bPalette) return;
	const float X = 10.f * S, Y = 62.f * S, Wd = 372.f * S, Ht = H - Y - 62.f * S, In = 10.f * S;
	Panel(X, Y, Wd, Ht);
	const bool bEd = TypeIn == FName(TEXT("pal.search")); const float Sx = X + In, Sy = Y + In, Sw = Wd - 2 * In, Sh = 34.f * S;
	OPUi::FState St; St.bFocus = bEd; St.bHover = Over(Sx, Sy, Sw, Sh); const OPUi::FStyle L = OPUi::Control(St);
	Hud->Rect(Sx, Sy, Sw, Sh, L.Fill); Hud->Rect(Sx, Sy + Sh - S, Sw, FMath::Max(1.f, S), L.Line);
	const FString Qs = bEd ? Typed : Search;
	Txt(Qs.IsEmpty() && !bEd ? FString(TEXT("Szukaj części (Ctrl+F)")) : Qs + (bEd && FMath::Fmod(World->GetRealTimeSeconds(), 1.0) < 0.5 ? TEXT("|") : TEXT("")), Sx + 10.f * S, Sy, Sw - 46.f * S, Sh, 18, Qs.IsEmpty() ? OPUi::Muted : OPUi::Text);
	Hits.Add({ Sx, Sy, Sw, Sh, TEXT("pal.search"), [this]() { if (TypeIn != FName(TEXT("pal.search"))) { TypeIn = TEXT("pal.search"); Typed = Search; TypeFn = [this](const FString& T) { Search = T; bRefilter = true; Scroll = 0; }; } } });
	if (!Qs.IsEmpty()) Btn(TEXT("pal.clear"), TEXT("×"), Sx + Sw - 34.f * S, Sy + 3.f * S, 30.f * S, Sh - 6.f * S, [this]() { TypeIn = NAME_None; TypeFn = nullptr; Typed.Reset(); Search.Reset(); bRefilter = true; Scroll = 0; });
	// categories, two in a row
	float Cy = Sy + Sh + 8.f * S; const float Cw = (Sw - 4.f * S) * 0.5f, Ch = 27.f * S;
	for (int32 c = -1; c < OPMapNames::CNum; ++c)
	{
		const int32 k = c + 1; Btn(FName(*FString::Printf(TEXT("pal.cat%d"), c)), OPMapNames::Category(c), Sx + (k % 2) * (Cw + 4.f * S), Cy + (k / 2) * (Ch + 3.f * S), Cw, Ch, [this, c]() { Cat = c; bRefilter = true; Scroll = 0; }, Cat == c, true, 15);
	}
	Cy += ((OPMapNames::CNum + 2) / 2) * (Ch + 3.f * S) + 6.f * S;
	if (bRefilter)
	{
		bRefilter = false; Shown.Reset(); TArray<FString> Ws; OPMapNames::Plain(Search).ParseIntoArray(Ws, TEXT(" "));
		for (int32 i = 0; i < Pal.Num(); ++i)
		{
			if (Cat >= 0 && Pal[i].Cat != Cat) continue;
			bool bOk = true; for (const FString& Wd1 : Ws) bOk &= Pal[i].Find.Contains(Wd1); if (bOk) Shown.Add(i);
		}
	}
	// pictures
	const float Ay = Cy, Ah = Y + Ht - In - Ay, Tw = (Sw - 16.f * S) / 3.f, Th = Tw + 38.f * S; const int32 Rows = (Shown.Num() + 2) / 3;
	ScrollMax = FMath::Max(0.f, Rows * (Th + 6.f * S) - Ah); Scroll = FMath::Clamp(Scroll, 0.f, ScrollMax); ScrollArea = FBox2D(FVector2D(X, Ay), FVector2D(X + Wd, Ay + Ah));
	if (!Shown.Num()) Txt(TEXT("Nic nie pasuje do wyszukiwania."), Sx, Ay, Sw, 40.f * S, 17, OPUi::Muted, 1);
	PicQueue.Reset();
	const int32 R0 = FMath::FloorToInt(Scroll / (Th + 6.f * S));   // whole rows only: the canvas has no clipping
	for (int32 r = R0; r < Rows; ++r)
	{
		const float Ty = Ay + (r - R0) * (Th + 6.f * S); if (Ty + Th > Ay + Ah) break;
		for (int32 c = 0; c < 3; ++c)
		{
			const int32 i = r * 3 + c; if (i >= Shown.Num()) break;
			const FPal& P = Pal[Shown[i]]; const float Tx = Sx + c * (Tw + 5.f * S); const bool bHov = Over(Tx, Ty, Tw, Th), bUsed = Ghost.Num() && Doc()[Ghost[0]].Piece == P.Piece;
			Hud->Rect(Tx, Ty, Tw, Th, bUsed ? OPUi::AmberDim : (bHov ? OPUi::RowAlt : OPUi::Row));
			if (const TStrongObjectPtr<UTexture2D>* Pc = Pics.Find(P.Piece))
			{
				if (Pc->IsValid() && (*Pc)->GetResource()) { FCanvasTileItem It(FVector2D(Tx + 2 * S, Ty + 2 * S), (*Pc)->GetResource(), FVector2D(Tw - 4 * S, Tw - 4 * S), FLinearColor::White); It.BlendMode = SE_BLEND_Opaque; Hud->Canvas->DrawItem(It); }
				else Txt(TEXT("bez podglądu"), Tx, Ty, Tw, Tw, 14, OPUi::Muted, 1);
			}
			else PicQueue.Insert(P.Piece, 0);
			if (!CoverShape(P.Piece).IsNone()) { Hud->Rect(Tx + 4 * S, Ty + 4 * S, 54 * S, 19 * S, OPUi::HudPanel); Txt(TEXT("osłona"), Tx + 4 * S, Ty + 4 * S, 54 * S, 19 * S, 13, OPUi::AmberHi, 1); }
			// name in up to two lines
			FString A = P.Name, B; if (Hud->TextW(A, 14) > Tw - 6 * S) { int32 Cut = INDEX_NONE; for (int32 q = A.Len() - 3; q > 0; --q) if (A[q] == TEXT(' ') && Hud->TextW(A.Left(q), 14) <= Tw - 6 * S) { Cut = q; break; } if (Cut > 0) { B = A.Mid(Cut + 1); A.LeftInline(Cut); } }
			Txt(A, Tx + 3 * S, Ty + Tw - 1 * S, Tw - 6 * S, B.IsEmpty() ? 38 * S : 19 * S, 14, bHov ? OPUi::AmberHi : OPUi::Text, 1); if (!B.IsEmpty()) Txt(B, Tx + 3 * S, Ty + Tw + 16 * S, Tw - 6 * S, 19 * S, 14, bHov ? OPUi::AmberHi : OPUi::Text, 1);
			const FName Pn = P.Piece; Hits.Add({ Tx, Ty, Tw, Th, FName(*(TEXT("pal.") + Pn.ToString())), [this, Pn]() { StartAdding(Pn); } });
		}
	}
	if (ScrollMax > 0) { const float Bh = FMath::Max(30.f * S, Ah * Ah / (Ah + ScrollMax)), By = Ay + (Ah - Bh) * Scroll / ScrollMax; Hud->Rect(X + Wd - 6 * S, Ay, 3 * S, Ah, OPUi::Track); Hud->Rect(X + Wd - 6 * S, By, 3 * S, Bh, OPUi::Amber); }
}

void FOPMapEditor::DrawProps()
{
	const float Wd = 330.f * S, X = W - Wd - 10.f * S, Y0 = 62.f * S, In = 12.f * S; float Y = Y0 + In; const float Iw = Wd - 2 * In, Ix = X + In;
	const TArray<FItem>& Dc = Doc();
	if (!Sel.Num())
	{
		if (Orphans().Num())
		{
			Panel(X, Y0, Wd, 132.f * S);
			Txt(FString::Printf(TEXT("Niedopasowane zmiany: %d"), Orphans().Num()), Ix, Y, Iw, 26.f * S, 18, OPUi::Amber, 0, OPUi::EFace::Bold);
			Txt(TEXT("Mapa zmieniła się i nie ma tych części."), Ix, Y + 28.f * S, Iw, 22.f * S, 15, OPUi::Text); Txt(TEXT("Zostają w pliku, nic nie zginęło."), Ix, Y + 48.f * S, Iw, 22.f * S, 15, OPUi::Text);
			Btn(TEXT("orph.drop"), TEXT("Usuń je z pliku"), Ix, Y + 76.f * S, Iw, 30.f * S, [this]() { Ask = FAsk(); Ask.bOn = true; Ask.Title = TEXT("Usunąć niedopasowane zmiany?"); Ask.Text = TEXT("Znikną z pliku przy następnym zapisie."); Ask.Yes = TEXT("Usuń"); Ask.No = TEXT("Zostaw"); Ask.OnYes = [this]() { Orphans().Reset(); bEverLost = true; }; });
		}
		return;
	}
	const FItem& I = Dc[Sel.Last()]; const bool bOne = Sel.Num() == 1, bLamp = I.Layer == LLight, bNat = IsNature(I.Piece);
	const bool bCover = I.Layer == LCover;
	int32 Own1 = -1; if (bOne && IsLantern(I.Piece)) { TArray<int32> A; Attached(Sel, A); for (int32 a : A) if (Dc[a].Layer == LLight) { Own1 = a; break; } }
	const FOPNatPiece* Np = bNat ? OPKitFind(*I.Piece.ToString()) : nullptr; const int32 Vars = Np ? OPKitVariantCount(*Np) : 1;
	float Ht = 0.f; if (!bOne) Ht = 150.f; else if (bCover) Ht = 246.f; else Ht = 408.f + (bLamp ? 66.f : (bNat ? (Vars > 1 ? 44.f : 0.f) : 126.f + (Own1 >= 0 ? 36.f : 0.f)));
	Panel(X, Y0, Wd, Ht * S);
	if (!bOne)
	{
		Txt(FString::Printf(TEXT("Zaznaczono: %d"), Sel.Num()), Ix, Y, Iw, 30.f * S, 22, OPUi::Text, 0, OPUi::EFace::Bold);
		Txt(TEXT("Shift + klik dodaje lub odejmuje"), Ix, Y + 30.f * S, Iw, 22.f * S, 15, OPUi::Muted);
		Btn(TEXT("sel.dup"), TEXT("Duplikuj"), Ix, Y + 62.f * S, Iw * 0.5f - 3 * S, 32.f * S, [this]() { Duplicate(true); }); Btn(TEXT("sel.del"), TEXT("Usuń"), Ix + Iw * 0.5f + 3 * S, Y + 62.f * S, Iw * 0.5f - 3 * S, 32.f * S, [this]() { Remove(); });
		return;
	}
	FVector Mn, Mx; Bounds(I.Piece, Mn, Mx); const FVector Sz = bCover ? WorldBox(I).GetSize() : (Mx - Mn) * I.Cur.T.GetScale3D().GetAbs();
	Txt(NameOf(Sel[0]), Ix, Y, Iw, 30.f * S, 22, OPUi::Text, 0, OPUi::EFace::Bold); Y += 30.f * S;
	Txt(bLamp ? FString::Printf(TEXT("światło, zasięg %s m"), *EdNum(I.Cur.Radius, 1)) : FString::Printf(TEXT("%s × %s × %s cm  (szer. × gł. × wys.)"), *EdNum(Sz.X, 0), *EdNum(Sz.Y, 0), *EdNum(Sz.Z, 0)), Ix, Y, Iw, 22.f * S, 15, OPUi::Muted); Y += 22.f * S;
	if (bCover) { 
		Txt(TEXT("Osłona: zatrzymuje strzały i graczy."), Ix, Y, Iw, 20.f * S, 15, OPUi::AmberHi); Txt(TEXT("Stoi co metr, obraca się co 90°."), Ix, Y + 20.f * S, Iw, 20.f * S, 15, OPUi::Muted); Y += 48.f * S;
		const float Hb = Iw * 0.5f - 3 * S;
		Btn(TEXT("cov.l"), TEXT("Obróć −90°"), Ix, Y, Hb, 30 * S, [this]() { TurnBy(-90.f); }, false, true, 16); Btn(TEXT("cov.r"), TEXT("Obróć +90°"), Ix + Hb + 6 * S, Y, Hb, 30 * S, [this]() { TurnBy(90.f); }, false, true, 16); Y += 36.f * S;
		Btn(TEXT("sel.dup"), TEXT("Duplikuj (Ctrl+D)"), Ix, Y, Hb, 30 * S, [this]() { Duplicate(true); }, false, true, 16); Btn(TEXT("sel.del"), TEXT("Usuń (Delete)"), Ix + Hb + 6 * S, Y, Hb, 30 * S, [this]() { Remove(); }, false, true, 16); Y += 36.f * S;
		Btn(TEXT("sel.focus"), TEXT("Pokaż z bliska (F)"), Ix, Y, Hb, 30 * S, [this]() { FocusSel(); }, false, true, 16); Btn(TEXT("sel.reset"), TEXT("Przywróć"), Ix + Hb + 6 * S, Y, Hb, 30 * S, [this]() { ResetSel(); }, false, !I.bAdded && !I.Cur.Same(I.Base), 16);
		return;
	}
	Txt(FString(I.bAdded ? TEXT("dodana przez Ciebie") : (I.Cur.Same(I.Base) ? TEXT("część oryginalnej mapy") : TEXT("zmieniona"))) + (bLamp ? TEXT("") : (Own1 >= 0 ? TEXT("; światło jedzie razem z nią") : TEXT("; ozdoba, bez kolizji"))), Ix, Y, Iw, 20.f * S, 15, I.bAdded || !I.Cur.Same(I.Base) ? OPUi::Amber : OPUi::Faint); Y += 26.f * S;
	const float F3 = (Iw - 12.f * S) / 3.f; static const TCHAR* const Pn[3] = { TEXT("pos0"), TEXT("pos1"), TEXT("pos2") }; static const TCHAR* const Sn[3] = { TEXT("scl0"), TEXT("scl1"), TEXT("scl2") };
	auto Head = [&](const TCHAR* T) { Txt(T, Ix, Y, Iw, 20.f * S, 14, OPUi::Muted, 0, OPUi::EFace::Bold); Y += 20.f * S; };
	Head(TEXT("POŁOŻENIE (cm)"));
	for (int32 a = 0; a < 3; ++a) Field(Pn[a], EdAxisName[a], EdNum(I.Cur.T.GetLocation()[a], 1), Ix + a * (F3 + 6 * S), Y, F3, [this, a](const FString& T)
	{
		if (!Sel.Num()) return; const double D = FCString::Atod(*T) - Doc()[Sel[0]].Cur.T.GetLocation()[a]; if (FMath::Abs(D) > 20000.0) return; FVector V = FVector::ZeroVector; V[a] = D; Nudge(V);
	});
	Y += 36.f * S;
	if (!bLamp)
	{
		Head(TEXT("OBRÓT (stopnie)"));
		const FRotator R = I.Cur.T.Rotator(); const double Rv[3] = { R.Yaw, R.Pitch, R.Roll }; static const TCHAR* const Rn[3] = { TEXT("rot0"), TEXT("rot1"), TEXT("rot2") };
		for (int32 a = 0; a < 3; ++a) Field(Rn[a], FString(), (a == 0 ? TEXT("w poziomie ") : (a == 1 ? TEXT("pochył ") : TEXT("na bok "))) + EdNum(Rv[a], 0), Ix + (a == 0 ? 0.f : (a == 1 ? 0.40f : 0.71f)) * Iw, Y, (a == 0 ? 0.385f : (a == 1 ? 0.295f : 0.29f)) * Iw, [this, a](const FString& T)
		{
			SetSel(TEXT("obrót"), [a, V = FCString::Atod(*T)](FItem& It) { FRotator Q = It.Cur.T.Rotator(); (a == 0 ? Q.Yaw : (a == 1 ? Q.Pitch : Q.Roll)) = FRotator::NormalizeAxis(V); It.Cur.T.SetRotation(Q.Quaternion()); });
		});
		Y += 32.f * S;
		for (int32 k = 0; k < 4; ++k) { static const float Dg[4] = { -90, -15, 15, 90 }; Btn(FName(*FString::Printf(TEXT("turn%d"), k)), FString::Printf(TEXT("%s%.0f°"), Dg[k] > 0 ? TEXT("+") : TEXT("−"), FMath::Abs(Dg[k])), Ix + k * (Iw + 4 * S) / 4, Y, (Iw - 12 * S) / 4, 26.f * S, [this, k]() { TurnBy(Dg[k]); }, false, true, 15); }
		Y += 34.f * S;
		Head(TEXT("SKALA"));
		for (int32 a = 0; a < 3; ++a) Field(Sn[a], EdAxisName[a], EdNum(I.Cur.T.GetScale3D()[a], 2), Ix + a * (F3 + 6 * S), Y, F3, [this, a](const FString& T)
		{
			const double V = FMath::Clamp(FCString::Atod(*T), 0.01, 50.0); SetSel(TEXT("skala"), [a, V](FItem& It) { FVector Q = It.Cur.T.GetScale3D(); Q[a] = V; It.Cur.T.SetScale3D(Q); });
		});
		Y += 36.f * S;
	}
	auto Swatch = [&](const TArray<OPMapNames::FCol>& Cs, const TCHAR* Pre, TFunctionRef<bool(const FLinearColor&)> IsOn, TFunction<void(const FLinearColor&)> Set)
	{
		const float Sw = FMath::Min(26.f * S, (Iw - (Cs.Num() - 1) * 3 * S) / Cs.Num());
		for (int32 c = 0; c < Cs.Num(); ++c)
		{
			const float Bx = Ix + c * (Sw + 3 * S); const bool bOn = IsOn(Cs[c].C), bHov = Over(Bx, Y, Sw, Sw);
			if (bOn || bHov) Hud->Rect(Bx - 2 * S, Y - 2 * S, Sw + 4 * S, Sw + 4 * S, bOn ? OPUi::Amber : OPUi::BrassHi);
			FLinearColor Co = Cs[c].C * 0.55f; Co.A = 1.f; Hud->Rect(Bx, Y, Sw, Sw, Co);
			const FLinearColor Cc = Cs[c].C; Hits.Add({ Bx, Y, Sw, Sw, FName(*FString::Printf(TEXT("%s%d"), Pre, c)), [Set, Cc]() { Set(Cc); } });
			if (bHov) { const float Tw = Hud->TextW(Cs[c].Name, 15) + 16 * S; Hud->Rect(Bx + Sw - Tw, Y + Sw + 4 * S, Tw, 24 * S, OPUi::Panel); Txt(Cs[c].Name, Bx + Sw - Tw, Y + Sw + 4 * S, Tw, 24 * S, 15, OPUi::Text, 1); }
		}
		Y += Sw + 12.f * S;
	};
	if (bLamp)
	{
		const float Pow = I.Cur.Tint.GetMax();
		Head(TEXT("KOLOR ŚWIATŁA"));
		Swatch(OPMapNames::LightColours(), TEXT("lc"), [&](const FLinearColor& C) { return (I.Cur.Tint * (1.f / FMath::Max(Pow, 1e-3f))).Equals(C * (1.f / C.GetMax()), 0.03f); },
			[this](const FLinearColor& C) { SetSel(TEXT("kolor światła"), [C](FItem& It) { It.Cur.Tint = C * (It.Cur.Tint.GetMax() / C.GetMax()); It.Cur.Tint.A = 1.f; }); });
		Head(TEXT("MOC I ZASIĘG"));
		auto Pm = [&](const TCHAR* N, const FString& T, float Px, TFunction<void(float)> Fn) { const float Hw = Iw * 0.5f - 4 * S; Btn(FName(*FString::Printf(TEXT("%s-"), N)), TEXT("−"), Ix + Px, Y, 30 * S, 30 * S, [Fn]() { Fn(-1.f); }); Txt(T, Ix + Px + 30 * S, Y, Hw - 60 * S, 30 * S, 16, OPUi::Text, 1); Btn(FName(*FString::Printf(TEXT("%s+"), N)), TEXT("+"), Ix + Px + Hw - 30 * S, Y, 30 * S, 30 * S, [Fn]() { Fn(1.f); }); };
		Pm(TEXT("pow"), FString::Printf(TEXT("moc %s"), *EdNum(Pow, 1)), 0, [this](float Sg) { SetSel(TEXT("moc światła"), [Sg](FItem& It) { const float P = It.Cur.Tint.GetMax(), Q = FMath::Clamp(P + Sg * 0.3f, 0.2f, 8.f); It.Cur.Tint = It.Cur.Tint * (Q / FMath::Max(P, 1e-3f)); It.Cur.Tint.A = 1.f; }); });
		Pm(TEXT("rad"), FString::Printf(TEXT("%s m"), *EdNum(I.Cur.Radius, 1)), Iw * 0.5f + 4 * S, [this](float Sg) { SetSel(TEXT("zasięg światła"), [Sg](FItem& It) { It.Cur.Radius = FMath::Clamp(It.Cur.Radius + Sg * 0.5f, 1.f, 15.f); }); });
		Y += 40.f * S; Txt(TEXT("Efekt widać po „Przelicz światło”."), Ix, Y, Iw, 20.f * S, 15, OPUi::Muted); Y += 26.f * S;
	}
	else if (!bNat)
	{
		if (I.Piece != NCord)
		{
			Head(TEXT("ODCIEŃ"));
			Swatch(OPMapNames::Tints(), TEXT("tint"), [&](const FLinearColor& C) { return I.Cur.Tint.Equals(C, 0.01f); }, [this](const FLinearColor& C) { SetSel(TEXT("odcień"), [C](FItem& It) { It.Cur.Tint = C; }); });
			Head(TEXT("MATERIAŁ"));
			for (int32 k = 1; k <= 2; ++k)
			{
				const FName Cur = k == 1 ? I.Cur.S0 : I.Cur.S1; Btn(k == 1 ? TEXT("mat1") : TEXT("mat2"), FString::Printf(TEXT("%s: %s"), k == 1 ? TEXT("główny") : TEXT("dodatkowy"), *OPMapNames::Material(Cur)), Ix, Y, Iw, 30 * S, [this, k, Yp = Y]() { Pop = Pop == k ? 0 : k; PopY = Yp; }, Pop == k, true, 16);
				Y += 34.f * S;
			}
		}
	}
	if (Own1 >= 0) { Btn(TEXT("own.light"), TEXT("Kolor i moc jej światła"), Ix, Y, Iw, 30 * S, [this, Own1]() { Select(Own1, false); }, false, true, 16); Y += 36.f * S; }
	if (bNat && Vars > 1) Btn(TEXT("var"), FString::Printf(TEXT("Wariant %d z %d"), I.Cur.Var % Vars + 1, Vars), Ix, Y, Iw, 30 * S, [this, Vars]() { SetSel(TEXT("wariant"), [Vars](FItem& It) { It.Cur.Var = (It.Cur.Var + 1) % Vars; }); });
	// the row of buttons at the bottom
	const float By = Y0 + Ht * S - In - 66.f * S, Hw = Iw * 0.5f - 3 * S;
	Btn(TEXT("sel.dup"), TEXT("Duplikuj (Ctrl+D)"), Ix, By, Hw, 30 * S, [this]() { Duplicate(true); }, false, true, 16); Btn(TEXT("sel.del"), TEXT("Usuń (Delete)"), Ix + Hw + 6 * S, By, Hw, 30 * S, [this]() { Remove(); }, false, true, 16);
	Btn(TEXT("sel.focus"), TEXT("Pokaż z bliska (F)"), Ix, By + 35 * S, Hw, 30 * S, [this]() { FocusSel(); }, false, true, 16); Btn(TEXT("sel.reset"), TEXT("Przywróć tę część"), Ix + Hw + 6 * S, By + 35 * S, Hw, 30 * S, [this]() { ResetSel(); }, false, !I.bAdded && !I.Cur.Same(I.Base), 16);
}

void FOPMapEditor::DrawPop()
{
	if (!Pop || Sel.Num() != 1) { Pop = 0; return; }
	const TArray<OPMapNames::FMat>& Ms = OPMapNames::Materials(); const float Cw = 152.f * S, Rh = 28.f * S; const int32 Rows = (Ms.Num() + 2) / 2;
	const float Pw = 2 * Cw + 24.f * S, Ph = Rows * Rh + 20.f * S, X = W - 340.f * S - Pw - 8.f * S, Y = FMath::Clamp(PopY - Ph * 0.4f, 60.f * S, H - Ph - 60.f * S);
	Panel(X, Y, Pw, Ph, 0.97f);
	for (int32 i = -1; i < Ms.Num(); ++i)
	{
		const int32 k = i + 1; const FName Id = i < 0 ? NAME_None : FName(Ms[i].Id); const FItem& I = Doc()[Sel[0]]; const int32 Slot = Pop;
		Btn(FName(*FString::Printf(TEXT("m.%s"), i < 0 ? TEXT("none") : Ms[i].Id)), i < 0 ? TEXT("Oryginalny") : Ms[i].Name, X + 10 * S + (k % 2) * (Cw + 4 * S), Y + 10 * S + (k / 2) * Rh, Cw, Rh - 3 * S,
			[this, Id, Slot]() { SetSel(TEXT("materiał"), [Id, Slot](FItem& It) { (Slot == 1 ? It.Cur.S0 : It.Cur.S1) = Id.IsNone() && !It.bAdded ? (Slot == 1 ? It.Base.S0 : It.Base.S1) : Id; }); }, (Slot == 1 ? I.Cur.S0 : I.Cur.S1) == Id, true, 15);
	}
}

void FOPMapEditor::DrawBottom()
{
	const float Bh = 44.f * S, Y = H - Bh; Hud->Rect(0, Y, W, Bh, OPUi::Col(17, 14, 42, 0.92f)); Hud->Rect(0, Y, W, FMath::Max(1.f, S), OPUi::BrassDim); Solid.Add(FBox2D(FVector2D(0, Y), FVector2D(W, H)));
	struct FK { const TCHAR* K; const TCHAR* T; }; TArray<FK> L;
	if (Ghost.Num()) L = { { TEXT("Lewy"), TEXT("postaw") }, { TEXT("Shift+Lewy"), TEXT("postaw i dalej") }, { TEXT("Kółko / R"), TEXT("obróć") }, { TEXT("PgUp PgDn"), TEXT("wysokość wiszących") }, { TEXT("Prawy"), TEXT("rozglądaj się") }, { TEXT("Esc"), TEXT("rezygnuj") } };
	else if (Sel.Num()) L = { { TEXT("Ciągnij"), TEXT("po powierzchni") }, { TEXT("Strzałki"), TEXT("o krok siatki") }, { TEXT("R"), TEXT("obróć") }, { TEXT("Alt+ciągnij"), TEXT("kopia") }, { TEXT("Ctrl+D"), TEXT("duplikuj") }, { TEXT("Delete"), TEXT("usuń") }, { TEXT("F"), TEXT("z bliska") }, { TEXT("Ctrl+Z"), TEXT("cofnij") }, { TEXT("Esc"), TEXT("odznacz") } };
	else L = { { TEXT("Prawy"), TEXT("trzymaj i rozglądaj się") }, { TEXT("W A S D"), TEXT("lot") }, { TEXT("E Q"), TEXT("góra, dół") }, { TEXT("Kółko"), TEXT("prędkość") }, { TEXT("Shift"), TEXT("szybciej") }, { TEXT("Lewy"), TEXT("zaznacz") }, { TEXT("Tab"), TEXT("paleta") }, { TEXT("Ctrl+S"), TEXT("zapisz") }, { TEXT("Esc"), TEXT("menu") } };
	float X = 14.f * S;
	for (const FK& K : L) { X += Hud->KeyCap(K.K, X, Y + 10 * S, 25 * S, 15, OPUi::AmberHi) + 7 * S; const float Tw = Hud->TextW(K.T, 16); Txt(K.T, X, Y, Tw + 4 * S, Bh, 16, OPUi::Text); X += Tw + 18 * S; }
	Btn(TEXT("help"), TEXT("Wszystkie klawisze (H)"), W - 200 * S, Y + 7 * S, 190 * S, 30 * S, [this]() { bHelp = !bHelp; }, bHelp, true, 16);
	int32 X1, Y1; if (Map.IsValid() && Map->WorldToCell(Eye, X1, Y1)) Txt(Map->AreaText(Eye).ToString(), W - 390 * S, Y, 180 * S, Bh, 16, OPUi::Muted, 2);
	if (World->GetRealTimeSeconds() < NoteUntil)
	{
		const float Nw = FMath::Min(Hud->TextW(Note, 19) + 40 * S, W * 0.7f), Nx = (W - Nw) * 0.5f, Ny = Y - 54 * S;
		Hud->Panel(Nx, Ny, Nw, 40 * S, OPUi::Panel, bNoteBad ? OPUi::Danger : OPUi::Amber); Txt(Note, Nx + 16 * S, Ny, Nw - 32 * S, 40 * S, 19, bNoteBad ? OPUi::Text : OPUi::AmberHi, 1);
	}
}

/** For someone who sees the editor for the first time: four steps, ticked off as they are done. */
void FOPMapEditor::DrawFirst()
{
	if (!bFirst || bHelp || Ask.bOn) return;
	struct FL { const TCHAR* T; bool bDone; };
	const FL L[4] = { { TEXT("Trzymaj prawy przycisk myszy i leć: W A S D"), bDidFly }, { TEXT("Kliknij lampion lub inną część, dostanie obrys"), bDidPick }, { TEXT("Chwyć ją lewym przyciskiem i przeciągnij"), bDidMove && Undo.Num() > 0 }, { TEXT("Kliknij „Zapisz” na górze po prawej"), false } };
	int32 Now = 0; while (Now < 3 && L[Now].bDone) ++Now;
	const float Pw = 430 * S, Rh = 30 * S, Ph = 4 * Rh + 56 * S, X = (W - Pw) * 0.5f, Y = 62 * S;
	Panel(X, Y, Pw, Ph, 0.93f); Txt(TEXT("Pierwsze kroki"), X + 16 * S, Y + 10 * S, 260 * S, 30 * S, 20, OPUi::Text, 0, OPUi::EFace::Bold);
	Btn(TEXT("first.x"), TEXT("Ukryj"), X + Pw - 82 * S, Y + 11 * S, 70 * S, 26 * S, [this]() { bFirst = false; }, false, true, 15);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Ly = Y + 46 * S + i * Rh; const FLinearColor C = L[i].bDone ? OPUi::Faint : (i == Now ? OPUi::AmberHi : OPUi::Muted);
		if (i == Now) Hud->Rect(X + 8 * S, Ly, Pw - 16 * S, Rh, OPUi::RowAlt);
		if (L[i].bDone) { OPDraw::FTris T; const FVector2D Q(X + 27 * S, Ly + 16 * S); OPDraw::Line(T, Q + FVector2D(-6, 0) * S, Q + FVector2D(-1, 5) * S, 2.5f * S, OPUi::Amber); OPDraw::Line(T, Q + FVector2D(-1, 5) * S, Q + FVector2D(8, -6) * S, 2.5f * S, OPUi::Amber); OPDraw::Draw(Hud->Canvas, T); }
		Txt(L[i].bDone ? FString() : FString::Printf(TEXT("%d"), i + 1), X + 16 * S, Ly, 22 * S, Rh, 18, C, 1, OPUi::EFace::Bold); Txt(L[i].T, X + 46 * S, Ly, Pw - 60 * S, Rh, 18, C, 0, i == Now ? OPUi::EFace::Bold : OPUi::EFace::Medium);
	}
}

void FOPMapEditor::DrawHelp()
{
	if (!bHelp) return;
	static const TCHAR* const L[][2] = {
		{ TEXT("*KAMERA"), TEXT("") }, { TEXT("Prawy przycisk"), TEXT("trzymaj i ruszaj myszą: rozglądanie") }, { TEXT("W A S D"), TEXT("lot do przodu, w lewo, do tyłu, w prawo") }, { TEXT("E / Q"), TEXT("w górę / w dół") }, { TEXT("Kółko"), TEXT("wolniej, szybciej") }, { TEXT("Shift"), TEXT("trzy razy szybciej") }, { TEXT("F"), TEXT("pokaż zaznaczone z bliska") },
		{ TEXT("*ZAZNACZANIE"), TEXT("") }, { TEXT("Lewy przycisk"), TEXT("zaznacz część (jasny obrys = pod myszą)") }, { TEXT("Shift + klik"), TEXT("dodaj do zaznaczenia lub odejmij") }, { TEXT("Esc"), TEXT("odznacz, zamknij okienko, na końcu menu") }, { TEXT("L"), TEXT("pokaż lub ukryj kropki świateł") },
		{ TEXT("*ZMIENIANIE"), TEXT("") }, { TEXT("1  2  3"), TEXT("strzałki przesuwania, pierścienie obrotu, skala") }, { TEXT("Ciągnij część"), TEXT("jedzie po podłodze lub ścianie pod myszą") }, { TEXT("Ciągnij strzałkę"), TEXT("ruch tylko wzdłuż jednej osi") }, { TEXT("Strzałki klawiatury"), TEXT("o jeden krok siatki; PgUp i PgDn w pionie") }, { TEXT("R / Shift+R"), TEXT("obrót w prawo / w lewo") }, { TEXT("Ctrl+D, Alt+ciągnij"), TEXT("kopia") }, { TEXT("Delete"), TEXT("usuń") }, { TEXT("Ctrl+Z / Ctrl+Y"), TEXT("cofnij / ponów") },
		{ TEXT("*POZOSTAŁE"), TEXT("") }, { TEXT("G"), TEXT("siatka: wyłączona, 1, 5, 25 cm") }, { TEXT("T"), TEXT("przyciąganie do powierzchni") }, { TEXT("X"), TEXT("osie mapy albo osie części") }, { TEXT("Tab"), TEXT("paleta części") }, { TEXT("Ctrl+F"), TEXT("szukaj części") }, { TEXT("U"), TEXT("ukryj cały interfejs") }, { TEXT("Ctrl+S"), TEXT("zapisz i przelicz światło") } };
	const int32 N = UE_ARRAY_COUNT(L), Half = 17; const float Rh = 27.f * S, Cw = 520.f * S, Pw = 2 * Cw + 40 * S, Ph = Half * Rh + 96 * S, X = (W - Pw) * 0.5f, Y = (H - Ph) * 0.5f;
	Panel(X, Y, Pw, Ph, 0.97f); Txt(TEXT("Klawisze edytora"), X + 24 * S, Y + 14 * S, 500 * S, 44 * S, 32, OPUi::Text, 0, OPUi::EFace::Cond);
	Btn(TEXT("help.x"), TEXT("Zamknij (H)"), X + Pw - 154 * S, Y + 20 * S, 130 * S, 32 * S, [this]() { bHelp = false; });
	int32 Row = 0, Col = 0;
	for (int32 i = 0; i < N; ++i)
	{
		if (i == 12) { Col = 1; Row = 0; }
		const float Lx = X + 24 * S + Col * Cw, Ly = Y + 74 * S + Row * Rh; ++Row;
		if (L[i][0][0] == TEXT('*')) Txt(L[i][0] + 1, Lx, Ly, Cw, Rh, 16, OPUi::Amber, 0, OPUi::EFace::Bold); else { Txt(L[i][0], Lx, Ly, 172 * S, Rh, 17, OPUi::AmberHi, 0, OPUi::EFace::Bold); Txt(L[i][1], Lx + 178 * S, Ly, Cw - 190 * S, Rh, 17, OPUi::Text); }
	}
}

void FOPMapEditor::DrawAsk()
{
	if (!Ask.bOn) return;
	Hits.Reset(); Hud->Rect(0, 0, W, H, OPUi::Dim);
	const float Pw = 760 * S, Ph = 220 * S, X = (W - Pw) * 0.5f, Y = (H - Ph) * 0.5f; Hud->Panel(X, Y, Pw, Ph, OPUi::Panel, OPUi::Amber);
	Txt(Ask.Title, X + 20 * S, Y + 22 * S, Pw - 40 * S, 44 * S, 32, OPUi::Text, 1, OPUi::EFace::Cond); Txt(Ask.Text, X + 20 * S, Y + 78 * S, Pw - 40 * S, 30 * S, 18, OPUi::Muted, 1);
	const int32 N = Ask.Other.IsEmpty() ? 2 : 3; const float Bw = (Pw - 60 * S - (N - 1) * 14 * S) / N, By = Y + Ph - 70 * S; float Bx = X + 30 * S;
	Btn(TEXT("ask.yes"), Ask.Yes, Bx, By, Bw, 44 * S, [this]() { TFunction<void()> F = Ask.OnYes; Ask.bOn = false; if (F) F(); }, true, true, 20); Bx += Bw + 14 * S;
	if (N == 3) { Btn(TEXT("ask.other"), Ask.Other, Bx, By, Bw, 44 * S, [this]() { TFunction<void()> F = Ask.OnOther; Ask.bOn = false; if (F) F(); }, false, true, 20); Bx += Bw + 14 * S; }
	Btn(TEXT("ask.no"), Ask.No, Bx, By, Bw, 44 * S, [this]() { Ask.bOn = false; }, false, true, 20);
}

void FOPMapEditor::Draw(AOPHUD* InHud)
{
	Hud = InHud; if (!PC || !bBuilt || !Hud->Canvas || !World.IsValid()) return;
	const float OldS = Hud->S; Hud->S = S; Hits.Reset(); Solid.Reset();
	if (!PC->bMenu)
	{
		DrawWorld();
		if (bUi) { DrawTop(); DrawPalette(); DrawProps(); DrawPop(); DrawBottom(); DrawFirst(); }
		DrawHelp(); DrawAsk();
	}
	Hud->S = OldS;
}
