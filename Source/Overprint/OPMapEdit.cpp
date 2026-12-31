// The player's changes of the map: file, identity of parts, matching (see OPMapEdit.h, Docs/stan/edytor.md).
#include "OPMapEdit.h"
#include "OPMapEditor.h"
#include "OPMapNames.h"
#include "OPMap.h"
#include "OPMapRemap.h"
#include "OPKit.h"
#include "OPKitNature.h"
#include "OPLanterns.h"
#include "OPSettings.h"
#include "OPDressInternal.h"
#include "Engine/World.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace OPMapEdit
{
	const FName NLight(TEXT("$lampa")), NCord(TEXT("$linka")), NCover(TEXT("$oslona"));

	namespace
	{
		struct FEditState
		{
			bool bOn = false, bEdit = false, bLights = false, bCovers = false;
			TArray<FItem> Units; TMap<int32, int32> Under, Added;   // covers; cell -> cover (generated place / added covers)
			TArray<FEntry> Entries; TArray<bool> Used;
			TArray<FItem> Doc; TArray<FEntry> Orphans;
			TWeakObjectPtr<AOPMap> Map;
			int32 Notice = 0;
			TArray<FOPLanternGlow> Glows; TArray<FOPLampDesc> Lamps;   // as built, for OPAir
		};
		FEditState GEdit;
		bool GFromAuto = false;
		const TCHAR* const LayerIds[LCount] = { TEXT("miasto"), TEXT("zielen"), TEXT("lampiony"), TEXT("swiatla"), TEXT("oslony") };

		FString Dir() { return FPaths::ProjectSavedDir() / TEXT("Mapy"); }
		FString FileName()
		{
			FString N(TEXT("moja_mapa"));
#if !UE_BUILD_SHIPPING
			FParse::Value(FCommandLine::Get(), TEXT("OPMapFile="), N);   // tests must not touch the player's file
#endif
			return N;
		}
		FString Num(double V, int32 Dec)
		{
			FString S = FString::Printf(TEXT("%.*f"), Dec, V);
			while (S.EndsWith(TEXT("0"))) S.LeftChopInline(1);
			if (S.EndsWith(TEXT("."))) S.LeftChopInline(1);
			return S == TEXT("-0") ? FString(TEXT("0")) : S;
		}
		FString Three(double A, double B, double C, int32 Dec) { return FString::Printf(TEXT("[%s, %s, %s]"), *Num(A, Dec), *Num(B, Dec), *Num(C, Dec)); }
		double FloorAt(const FVector& P) { int32 X, Y; const AOPMap* M = GEdit.Map.Get(); return M && M->WorldToCell(P, X, Y) ? M->FloorZ(X, Y) : 0.0; }
		FString Place(const FTransform& T)
		{
			const FRotator R = T.Rotator(); const FVector L = T.GetLocation(), S = T.GetScale3D();
			return FString::Printf(TEXT("{ \"poz\": %s, \"podloga\": %s, \"obrot\": %s, \"skala\": %s }"), *Three(L.X, L.Y, L.Z, 2), *Num(FloorAt(L), 1), *Three(R.Pitch, R.Yaw, R.Roll, 4), *Three(S.X, S.Y, S.Z, 4));
		}
		bool ReadThree(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, FVector& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
			if (!O->TryGetArrayField(Key, A) || A->Num() != 3) return false;
			for (int32 i = 0; i < 3; ++i) { double V = 0; if (!(*A)[i]->TryGetNumber(V) || !FMath::IsFinite(V)) return false; Out[i] = V; }
			return true;
		}
		bool ReadPlace(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, FLook& Out)
		{
			const TSharedPtr<FJsonObject>* P = nullptr; FVector L, R, S;
			if (!O->TryGetObjectField(Key, P) || !ReadThree(*P, TEXT("poz"), L) || !ReadThree(*P, TEXT("obrot"), R) || !ReadThree(*P, TEXT("skala"), S)) return false;
			if (L.GetAbsMax() > 1.0e6 || S.GetAbsMax() > 1000.0) return false;
			Out.T = FTransform(FRotator(R.X, R.Y, R.Z), L, S); double Fl = 0; (*P)->TryGetNumberField(TEXT("podloga"), Fl); Out.Floor = (float)Fl;
			return true;
		}
		/** How far a part is from the place an entry remembers; < 0 = not the same part. */
		float MatchCost(const FEntry& E, const FItem& I)
		{
			if (E.Piece != I.Piece) return -1.f;
			const double D = FVector::Dist(E.Was.T.GetLocation(), I.Base.T.GetLocation());
			if (I.Layer == LCover ? E.Was.S0 != I.Base.S0 || D > 145.0 : D > MatchCm) return -1.f;   // covers stand in whole cells: one cell further is the same cover
			const float Ang = FMath::RadiansToDegrees(E.Was.T.GetRotation().AngularDistance(I.Base.T.GetRotation()));
			return (float)D + 0.2f * FMath::Min(Ang, 360.f - Ang) + 20.f * (float)(E.Was.T.GetScale3D() - I.Base.T.GetScale3D()).Size();
		}
		bool LoadText(const FString& Path, FString& Text) { return FPaths::FileExists(Path) && FFileHelper::LoadFileToString(Text, *Path); }
	}

	bool Active() { return GEdit.bOn; }
	bool Editing() { return GEdit.bOn && GEdit.bEdit; }
	TArray<FItem>& Doc() { return GEdit.Doc; }
	TArray<FEntry>& Orphans() { return GEdit.Orphans; }
	int32 LayoutNotice() { return GEdit.Notice; }
	FString FilePath() { return Dir() / FileName() + TEXT(".json"); }
	FString AutoPath() { return Dir() / FileName() + TEXT(".autozapis.json"); }
	bool HasSave() { return FPaths::FileExists(FilePath()); }
	void UseAutosaveNext() { GFromAuto = true; }

	static_assert(LayoutVersion == OPMapData::LayoutVersion, "the map has a new layout: raise OPMapEdit::LayoutVersion and add a step to ConvertLayout()");
	bool KeepOld(const FString& Path)
	{
		FString Text; TSharedPtr<FJsonObject> Root; int32 Lay = LayoutVersion;
		if (!LoadText(Path, Text) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid() || !Root->TryGetNumberField(TEXT("uklad_mapy"), Lay) || Lay >= LayoutVersion) return true;
		const FString Stem = FPaths::GetPath(Path) / FPaths::GetBaseFilename(Path) + FString::Printf(TEXT(".uklad%d"), Lay);
		for (int32 i = 1; i < 100; ++i)   // another old file (put back by hand) gets a copy of its own
		{
			const FString To = i == 1 ? Stem + TEXT(".json") : FString::Printf(TEXT("%s_%d.json"), *Stem, i); FString Had;
			if (LoadText(To, Had)) { if (Had == Text) return true; continue; }
			const bool bOk = IFileManager::Get().Copy(*To, *Path, false, true) == COPY_OK;
			UE_LOG(LogTemp, Display, TEXT("OPMAPEDIT file of layout %d kept as %s: %d"), Lay, *To, bOk ? 1 : 0);
			return bOk;
		}
		return false;
	}

	void ConvertLayout(int32 From, const AOPMap* Map, FLook& L)
	{
		// Layout 1: 112 x 100 cells of 1 m, origin in the middle. Layout 2: 134 x 120, the same places further apart (OPMapRemap.h). When the map changes again, add a step.
		if (From < 2)
		{
			FVector P = OPMapRemap::World(L.T.GetLocation()); int32 X, Y;
			if (Map && Map->WorldToCell(P, X, Y)) P.Z += Map->FloorZ(X, Y) - L.Floor;   // the height above the floor stays, ramps became longer
			L.T.SetLocation(P);
		}
	}

	bool IsNature(FName Piece) { return OPKitFind(*Piece.ToString()) != nullptr; }
	bool Bounds(FName Piece, FVector& Mn, FVector& Mx)
	{
		static TMap<FName, TPair<FVector, FVector>> Known;
		if (const TPair<FVector, FVector>* K = Known.Find(Piece)) { Mn = K->Key; Mx = K->Value; return true; }
		if (Piece == NLight) { Mn = FVector(-12.f); Mx = FVector(12.f); }
		else if (Piece == NCord || Piece == NCover) { Mn = FVector(-50.f); Mx = FVector(50.f); }
		else if (!OPDr::PieceBounds(Piece, Mn, Mx))
		{
			const FOPNatPiece* N = OPKitFind(*Piece.ToString());
			if (!N) return false;
			Mn = N->BoundsMin; Mx = N->BoundsMin + N->Size;
		}
		Known.Add(Piece, TPair<FVector, FVector>(Mn, Mx));
		return true;
	}

	// ------------------------------------------------------------------------------------------------ file
	FString WriteEntries(const TArray<FEntry>& Entries, const TArray<FEntry>& Unmatched)
	{
		FString S;
		S += TEXT("{\n");
		S += TEXT("  \"opis\": \"Overprint: zmiany mapy z edytora w grze. Kazdy wpis to jedna czesc: 'bylo' = gdzie stoi w oryginale, 'jest' = gdzie ma stac. Jednostki: cm i stopnie.\",\n");
		S += FString::Printf(TEXT("  \"wersja_pliku\": %d,\n  \"uklad_mapy\": %d,\n  \"pola\": [%d, %d],\n"), FileVersion, LayoutVersion, AOPMap::GW, AOPMap::GH);
		auto Line = [](const FEntry& E, bool bKind)
		{
			FString L = FString::Printf(TEXT("    { \"czesc\": \"%s\", \"nazwa\": \"%s\", \"warstwa\": \"%s\""), *E.Piece.ToString(), *OPMapNames::Piece(E.Piece), LayerIds[FMath::Min<int32>(E.Layer, LCount - 1)]);
			if (bKind) L += FString::Printf(TEXT(", \"rodzaj\": %d"), E.Kind);
			if (E.bCov) L += TEXT(", \"czesc_oslony\": true");
			if (E.Layer == LCover) L += FString::Printf(TEXT(", \"ksztalt\": \"%s\""), *(E.Kind == 2 ? E.Now : E.Was).S0.ToString());
			if (E.Kind != 2) L += TEXT(", \"bylo\": ") + Place(E.Was.T);
			if (E.Kind != 1)
			{
				L += TEXT(", \"jest\": ") + Place(E.Now.T);
				if (!E.Now.S0.IsNone() && E.Layer != LCover) L += FString::Printf(TEXT(", \"material\": \"%s\""), *E.Now.S0.ToString());
				if (!E.Now.S1.IsNone()) L += FString::Printf(TEXT(", \"material2\": \"%s\""), *E.Now.S1.ToString());
				if (!E.Now.Tint.Equals(FLinearColor::White, 0.0005f)) L += FString::Printf(TEXT(", \"kolor\": %s"), *Three(E.Now.Tint.R, E.Now.Tint.G, E.Now.Tint.B, 4));
				if (E.Now.Var) L += FString::Printf(TEXT(", \"wariant\": %d"), E.Now.Var);
				if (E.Now.Radius > 0.f) L += FString::Printf(TEXT(", \"zasieg_m\": %s"), *Num(E.Now.Radius, 2));
			}
			return L + TEXT(" }");
		};
		auto Block = [&](const TCHAR* Key, int32 Kind, bool bLast)
		{
			TArray<FString> Ls;
			if (Kind < 0) { for (const FEntry& E : Unmatched) Ls.Add(Line(E, true)); }
			else for (const FEntry& E : Entries) if (E.Kind == Kind) Ls.Add(Line(E, false));
			S += FString::Printf(TEXT("  \"%s\": ["), Key);
			if (Ls.Num()) S += TEXT("\n") + FString::Join(Ls, TEXT(",\n")) + TEXT("\n  ");
			S += bLast ? TEXT("]\n") : TEXT("],\n");
		};
		Block(TEXT("zmienione"), 0, false); Block(TEXT("usuniete"), 1, false); Block(TEXT("dodane"), 2, false); Block(TEXT("niedopasowane"), -1, true);
		return S + TEXT("}\n");
	}

	bool ReadEntries(const FString& Text, TArray<FEntry>& Out, int32& Layout, FString& Error)
	{
		Out.Reset(); Layout = LayoutVersion;
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()) { Error = TEXT("plik nie jest poprawnym JSON-em"); return false; }
		int32 Ver = 0; Root->TryGetNumberField(TEXT("wersja_pliku"), Ver); Root->TryGetNumberField(TEXT("uklad_mapy"), Layout);
		if (Ver < 1 || Ver > FileVersion) { Error = FString::Printf(TEXT("nieznana wersja pliku %d"), Ver); return false; }
		if (Layout > LayoutVersion) { Error = FString::Printf(TEXT("plik pochodzi z nowszej wersji mapy (%d)"), Layout); return false; }
		static const TCHAR* const Keys[4] = { TEXT("zmienione"), TEXT("usuniete"), TEXT("dodane"), TEXT("niedopasowane") };
		int32 Bad = 0;
		for (int32 k = 0; k < 4; ++k)
		{
			const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
			if (!Root->TryGetArrayField(Keys[k], A)) continue;
			for (const TSharedPtr<FJsonValue>& V : *A)
			{
				const TSharedPtr<FJsonObject>* Op = nullptr;
				if (!V.IsValid() || !V->TryGetObject(Op)) { ++Bad; continue; }
				const TSharedPtr<FJsonObject>& O = *Op;
				FEntry E; FString Str;
				int32 Kd = k; if (k == 3) { Kd = 0; O->TryGetNumberField(TEXT("rodzaj"), Kd); }
				E.Kind = (uint8)FMath::Clamp(Kd, 0, 2);
				if (!O->TryGetStringField(TEXT("czesc"), Str) || Str.IsEmpty() || Str.Len() > 64) { ++Bad; continue; }
				E.Piece = FName(*Str);
				if (O->TryGetStringField(TEXT("warstwa"), Str)) for (int32 l = 0; l < LCount; ++l) if (Str == LayerIds[l]) E.Layer = (uint8)l;
				O->TryGetBoolField(TEXT("czesc_oslony"), E.bCov);
				if (E.Kind != 2 && !ReadPlace(O, TEXT("bylo"), E.Was)) { ++Bad; continue; }
				if (E.Kind != 1)
				{
					if (!ReadPlace(O, TEXT("jest"), E.Now)) { ++Bad; continue; }
					if (O->TryGetStringField(TEXT("material"), Str)) E.Now.S0 = FName(*Str.Left(64));
					if (O->TryGetStringField(TEXT("material2"), Str)) E.Now.S1 = FName(*Str.Left(64));
					FVector C; if (ReadThree(O, TEXT("kolor"), C)) E.Now.Tint = FLinearColor((float)FMath::Clamp(C.X, 0.0, 20.0), (float)FMath::Clamp(C.Y, 0.0, 20.0), (float)FMath::Clamp(C.Z, 0.0, 20.0));
					O->TryGetNumberField(TEXT("wariant"), E.Now.Var);
					double Rd = 0; if (O->TryGetNumberField(TEXT("zasieg_m"), Rd)) E.Now.Radius = (float)FMath::Clamp(Rd, 0.5, 20.0);
				}
				else E.Now.bGone = true;
				if (E.Layer == LCover) { if (!O->TryGetStringField(TEXT("ksztalt"), Str) || Str.Len() > 80) { ++Bad; continue; } E.Was.S0 = E.Now.S0 = FName(*Str); }
				if (Layout < LayoutVersion) { ConvertLayout(Layout, GEdit.Map.Get(), E.Was); ConvertLayout(Layout, GEdit.Map.Get(), E.Now); }
				Out.Add(E);
			}
		}
		if (Bad) UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT %d unreadable entries skipped"), Bad);
		return true;
	}

	void CollectEntries(TArray<FEntry>& Out)
	{
		Out.Reset();
		for (const FItem& I : GEdit.Doc)
		{
			if (I.bAdded ? I.Cur.bGone : I.Cur.Same(I.Base)) continue;
			if (!I.bAdded && GEdit.Doc.IsValidIndex(I.Cover))   // a piece of a cover: only the cover itself is written
			{
				const FItem& U = GEdit.Doc[I.Cover]; FLook L = I.Base; L.T = Carry(I.Base.T, U.Base.T, U.Cur.T); L.bGone = U.Cur.bGone;
				if (I.Cur.bGone == L.bGone && (L.bGone || I.Cur.Same(L))) continue;
			}
			FEntry E; E.Kind = I.bAdded ? 2 : (I.Cur.bGone ? 1 : 0); E.Layer = I.Layer; E.Piece = I.Piece; E.Was = I.Base; E.Now = I.Cur; E.bCov = I.bCov;
			Out.Add(E);
		}
	}

	bool Save(const FString& Path, bool bBackup, FString& Error)
	{
		TArray<FEntry> E; CollectEntries(E);
		const FString Text = WriteEntries(E, GEdit.Orphans);
		IFileManager& FM = IFileManager::Get();
		FM.MakeDirectory(*FPaths::GetPath(Path), true);
		if (!KeepOld(Path)) { Error = TEXT("nie można odłożyć kopii zapisu ze starszej mapy"); return false; }
		const FString Tmp = Path + TEXT(".nowy");   // written aside first: a full disk never destroys the old file
		if (!FFileHelper::SaveStringToFile(Text, *Tmp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { Error = FString::Printf(TEXT("nie można zapisać pliku %s"), *FPaths::ConvertRelativePathToFull(Path)); return false; }
		if (bBackup && FM.FileExists(*Path)) FM.Copy(*(Dir() / FileName() + TEXT(".poprzednia.json")), *Path, true, true);
		if (!FM.Move(*Path, *Tmp, true, true)) { Error = FString::Printf(TEXT("nie można zastąpić pliku %s"), *FPaths::ConvertRelativePathToFull(Path)); return false; }
		UE_LOG(LogTemp, Display, TEXT("OPMAPEDIT saved %d entries (%d unmatched kept) to %s"), E.Num(), GEdit.Orphans.Num(), *Path);
		return true;
	}

	bool Forget(FString& Error)
	{
		if (!HasSave()) return true;
		if (!KeepOld(FilePath())) { Error = TEXT("nie można odłożyć kopii zapisu ze starszej mapy"); return false; }
		if (!IFileManager::Get().Move(*(Dir() / FileName() + TEXT(".przed_przywroceniem.json")), *FilePath(), true, true)) { Error = TEXT("nie można odłożyć pliku z zapisem"); return false; }
		return true;
	}

	// ------------------------------------------------------------------------------------------------ building a world
	void BeginWorld(UWorld* World, AOPMap* Map)
	{
		if (GEdit.bEdit) FOPMapEditor::Close();   // writes the autosave of the world that is left
		GEdit = FEditState(); GEdit.Map = Map;
		if (!World || !Map) return;
		const bool bClient = World->GetNetMode() == NM_Client;   // another player's game: that player's map, never the own file
		GEdit.bEdit = World->GetNetMode() == NM_Standalone && World->URL.HasOption(TEXT("Edit"));
		if (GEdit.bEdit) { KeepOld(FilePath()); KeepOld(AutoPath()); }
		const bool bAuto = GEdit.bEdit && GFromAuto; GFromAuto = false;
		if (!bClient && !GEdit.bEdit && (!OPS().bMapEdits || FParse::Param(FCommandLine::Get(), TEXT("OPNoMapEdit")))) return;
		FString Text, Err; int32 Lay = LayoutVersion;
		if (bClient ? !(Text = Map->NetEdits.Text).IsEmpty() : LoadText(bAuto ? AutoPath() : FilePath(), Text))
		{
			if (ReadEntries(Text, GEdit.Entries, Lay, Err)) { if (Lay < LayoutVersion) GEdit.Notice = Lay; }
			else UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT file not used: %s"), *Err);
		}
		if (!bClient && !GEdit.bEdit && GEdit.Entries.Num())   // joining players get the same map; when it is too much for one packet, only what matters for the fight
		{
			FString Net = WriteEntries(GEdit.Entries, {});
			if (FOPMapNetText::PackedSize(Net) > FOPMapNetText::MaxPacked)
			{
				TArray<FEntry> Few; for (const FEntry& E : GEdit.Entries) if (E.Layer == LCover || E.bCov) Few.Add(E);
				Net = WriteEntries(Few, {}); UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT large save: joining players get the covers only"));
				if (FOPMapNetText::PackedSize(Net) > FOPMapNetText::MaxPacked) { Net.Reset(); GEdit.Entries.RemoveAll([](const FEntry& E) { return E.Layer == LCover || E.bCov; }); UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT too many covers changed: left out")); }
			}
			Map->NetEdits.Text = Net;
		}
		GEdit.Used.Init(false, GEdit.Entries.Num());
		GEdit.bOn = GEdit.bEdit || GEdit.Entries.Num() > 0;
		if (GEdit.bEdit) FOPMapEditor::Open(World, Map, Err, bAuto);
		if (GEdit.bOn) UE_LOG(LogTemp, Display, TEXT("OPMAPEDIT on: %d entries, editor %d"), GEdit.Entries.Num(), GEdit.bEdit ? 1 : 0);
	}

	// ------------------------------------------------------------------------------------------------ covers
	FTransform Carry(const FTransform& Part, const FTransform& Was, const FTransform& Now)
	{
		const FQuat D = (Now.GetRotation() * Was.GetRotation().Inverse()).GetNormalized();
		return FTransform((D * Part.GetRotation()).GetNormalized(), Now.GetLocation() + D.RotateVector(Part.GetLocation() - Was.GetLocation()), Part.GetScale3D());
	}
	namespace
	{
		bool Shape(FName S, int32& W, int32& H, FString& C)
		{
			FString D, A, B; if (!S.ToString().Split(TEXT(":"), &D, &C) || !D.Split(TEXT("x"), &A, &B)) return false;
			W = FCString::Atoi(*A); H = FCString::Atoi(*B); return W > 0 && H > 0 && W <= 8 && H <= 8 && C.Len() == W * H;
		}
		int32 Quarter(const FTransform& T) { return ((FMath::RoundToInt(T.Rotator().Yaw / 90.0) % 4) + 4) % 4; }
		/** A generated part standing in the cells of a cover goes along with it. */
		void Follow(FItem& I)
		{
			const FVector P = I.Base.T.GetLocation(); int32 X, Y; const AOPMap* M = GEdit.Map.Get();
			if (!M || I.Piece == NCord || !M->WorldToCell(P, X, Y)) return;
			const int32* U = GEdit.Under.Find(Y * AOPMap::GW + X); if (!U) return;
			const FItem& Un = GEdit.Units[*U]; const double Fl = Un.Base.T.GetLocation().Z; int32 Uw, Uh; FString Uc; const bool bTall = Shape(Un.Base.S0, Uw, Uh, Uc) && Uc.Contains(TEXT("2"));
			if (P.Z < Fl - 20.0 || P.Z > Fl + (bTall ? 260.0 : 170.0)) return;
			if (const FOPKitPiece* K = FOPKit::Find(I.Piece)) if (K->Has(EOPKitTag::Wall) && !K->Has(EOPKitTag::Cover)) return;   // hangs on the house behind it
			FVector Mn, Mx; if (I.Piece != NLight && Bounds(I.Piece, Mn, Mx) && (FBox(Mn, Mx).TransformBy(I.Base.T).Max.Z < Fl + 8.0 || I.Base.T.GetScale3D().GetAbs().GetMax() * 100.0 > 460.0)) return;   // paving
			I.Cover = *U; I.Cur.T = Carry(I.Base.T, Un.Base.T, Un.Cur.T); I.Cur.bGone = Un.Cur.bGone;
		}
	}
	FName CoverShape(FName Piece)
	{
		const FOPKitPiece* K = FOPKit::Find(Piece); FVector Mn, Mx; if (!K || !K->Has(EOPKitTag::Cover) || !Bounds(Piece, Mn, Mx)) return NAME_None;
		const FVector S = Mx - Mn; const int32 W = FMath::RoundToInt(S.X / 100.0), H = FMath::RoundToInt(S.Y / 100.0);
		if (W < 1 || H < 1 || W > 3 || H > 3 || FMath::Abs(S.X - W * 100.0) > 8.0 || FMath::Abs(S.Y - H * 100.0) > 8.0 || S.Z < 92.0 || S.Z > 210.0 || (S.Z > 110.0 && S.Z < 190.0)) return NAME_None;   // must fill its cells
		return FName(*FString::Printf(TEXT("%dx%d:%s"), W, H, *FString::ChrN(W * H, S.Z > 150.0 ? TEXT('2') : TEXT('1'))));
	}
	void CoverCells(const FLook& L, TArray<FIntVector>& Out)
	{
		int32 W, H; FString C; if (!Shape(L.S0, W, H, C)) return;
		const FVector P = L.T.GetLocation(); const int32 Q = Quarter(L.T);
		for (int32 j = 0; j < H; ++j) for (int32 i = 0; i < W; ++i)
		{
			const TCHAR S = C[j * W + i]; const char Ch = S == TEXT('1') ? 'c' : (S == TEXT('2') ? 'C' : (S == TEXT('f') || S == TEXT('F') ? 'F' : 0)); if (!Ch) continue;
			double X = i + 0.5 - W * 0.5, Y = j + 0.5 - H * 0.5; for (int32 q = 0; q < Q; ++q) { const double T = X; X = -Y; Y = T; }
			Out.Add(FIntVector(FMath::FloorToInt(P.X / 100.0 + X + AOPMap::GW * 0.5 + 0.001), FMath::FloorToInt(P.Y / 100.0 + Y + AOPMap::GH * 0.5 + 0.001), (int32)Ch));
		}
	}
	void FitCover(const AOPMap* Map, FLook& L)
	{
		int32 W, H; FString C; if (!Map || !Shape(L.S0, W, H, C)) return;
		const int32 Q = Quarter(L.T); if (Q & 1) Swap(W, H);
		FVector P = L.T.GetLocation(); P.X = FMath::RoundToDouble(P.X / 100.0 - W * 0.5) * 100.0 + W * 50.0; P.Y = FMath::RoundToDouble(P.Y / 100.0 - H * 0.5) * 100.0 + H * 50.0;
		L.T = FTransform(FRotator(0.0, Q * 90.0, 0.0), P);
		TArray<FIntVector> Cs; CoverCells(L, Cs); if (Cs.Num()) P.Z = Map->FloorZ(Cs[0].X, Cs[0].Y);
		L.T.SetLocation(P);
	}
	bool ApplyCovers(AOPMap* Map, FString& Why)
	{
		TArray<FIntVector> All;
		for (const FItem& U : (GEdit.bEdit ? GEdit.Doc : GEdit.Units))
		{
			if (U.Layer != LCover || U.Cur.bGone) continue;
			TArray<FIntVector> Cs; CoverCells(U.Cur, Cs);
			for (const FIntVector& C : Cs) if (C.X >= 0 && C.Y >= 0 && C.X < AOPMap::GW && C.Y < AOPMap::GH && !U.Cur.Same(U.Base) && FMath::Abs(Map->FloorZ(C.X, C.Y) - Map->FloorZ(Cs[0].X, Cs[0].Y)) > 1.f) { Why = TEXT("podłoga nie jest tu równa"); return false; }
			All.Append(Cs);
		}
		return Map->SetCovers(All, Why);
	}
	void PassCovers(AOPMap* Map)
	{
		if (!GEdit.bOn || !Map) return;
		GEdit.bCovers = GEdit.bEdit; for (const FEntry& E : GEdit.Entries) GEdit.bCovers |= E.Layer == LCover;
		if (!GEdit.bCovers) return;
		constexpr int32 GW = AOPMap::GW, GH = AOPMap::GH; const TArray<uint8>& G = Map->OriginalGrid();
		auto Is = [&](int32 X, int32 Y) { if (X < 0 || Y < 0 || X >= GW || Y >= GH) return false; const uint8 C = G[Y * GW + X]; return C == 'c' || C == 'C' || C == 'F'; };
		TArray<uint8> Seen; Seen.Init(0, GW * GH); TArray<FItem> Items;
		for (int32 y = 0; y < GH; ++y) for (int32 x = 0; x < GW; ++x)
		{
			if (!Is(x, y) || Seen[y * GW + x]) continue;
			TArray<FIntPoint> Q; Q.Add(FIntPoint(x, y)); Seen[y * GW + x] = 1; FIntPoint A(x, y), B(x, y);
			for (int32 h = 0; h < Q.Num(); ++h)
				for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					const FIntPoint N = Q[h] + D; if (!Is(N.X, N.Y) || Seen[N.Y * GW + N.X] || FMath::Abs(Map->FloorZ(N.X, N.Y) - Map->FloorZ(x, y)) > 1.f) continue;
					Seen[N.Y * GW + N.X] = 1; Q.Add(N); A = A.ComponentMin(N); B = B.ComponentMax(N);
				}
			const int32 W = B.X - A.X + 1, H = B.Y - A.Y + 1; FString C = FString::ChrN(W * H, TEXT('-'));
			for (const FIntPoint& P : Q) { const uint8 Ch = G[P.Y * GW + P.X]; C[(P.Y - A.Y) * W + P.X - A.X] = Ch == 'c' ? TEXT('1') : (Ch == 'C' ? TEXT('2') : TEXT('f')); }
			FItem& I = Items.AddDefaulted_GetRef(); I.Piece = NCover; I.Base.S0 = FName(*FString::Printf(TEXT("%dx%d:%s"), W, H, *C));
			I.Base.T.SetLocation(FVector((A.X + W * 0.5 - GW * 0.5) * 100.0, (A.Y + H * 0.5 - GH * 0.5) * 100.0, Map->FloorZ(x, y)));
			for (const FIntPoint& P : Q) GEdit.Under.Add(P.Y * GW + P.X, Items.Num() - 1);
		}
		const int32 First = GEdit.Doc.Num(); check(First == 0);   // the index of a cover is the same in Units and in Doc
		Pass(LCover, Items); for (FItem& I : Items) if (!I.Cur.bGone && !I.Cur.Same(I.Base)) FitCover(Map, I.Cur);
		for (FItem& I : Items) if (I.bAdded) FitCover(Map, I.Cur);
		GEdit.Units = Items;
		auto Sync = [&]() { if (GEdit.bEdit) for (int32 i = 0; i < GEdit.Units.Num(); ++i) GEdit.Doc[i].Cur = GEdit.Units[i].Cur; };
		auto Refuse = [&](int32 i, const FString& Why)
		{
			FItem& U = GEdit.Units[i]; FEntry E; E.Layer = LCover; E.Piece = NCover; E.Kind = U.bAdded ? 2 : (U.Cur.bGone ? 1 : 0); E.Was = U.Base; E.Now = U.Cur; GEdit.Orphans.Add(E);
			UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT cover %s at %s refused: %s"), *U.Base.S0.ToString(), *U.Cur.T.GetLocation().ToCompactString(), *Why);
			if (U.bAdded) U.Cur.bGone = true; else U.Cur = U.Base;
		};
		FString Why; Sync();
		if (!ApplyCovers(Map, Why))   // the map has changed since: leave out the one that does not fit, or all of them
		{
			TArray<int32> Ch; for (int32 i = 0; i < GEdit.Units.Num(); ++i) { const FItem& U = GEdit.Units[i]; if (U.bAdded || !U.Cur.Same(U.Base)) Ch.Add(i); }
			bool bOk = false;
			for (int32 i : Ch)
			{
				const FLook Keep = GEdit.Units[i].Cur; FString W2; if (GEdit.Units[i].bAdded) GEdit.Units[i].Cur.bGone = true; else GEdit.Units[i].Cur = GEdit.Units[i].Base;
				Sync(); const bool bFits = ApplyCovers(Map, W2); GEdit.Units[i].Cur = Keep; if (bFits) { Refuse(i, Why); bOk = true; break; }
			}
			if (!bOk) for (int32 i : Ch) Refuse(i, Why);
			Sync(); ApplyCovers(Map, Why);
		}
		for (int32 i = 0; i < GEdit.Units.Num(); ++i) if (GEdit.Units[i].bAdded && !GEdit.Units[i].Cur.bGone) { TArray<FIntVector> Cs; CoverCells(GEdit.Units[i].Cur, Cs); for (const FIntVector& C : Cs) GEdit.Added.Add(C.Y * GW + C.X, i); }
		Map->UseOriginalGrid();   // the generators must make the same parts as always
	}
	bool FinishCovers()
	{
		AOPMap* M = GEdit.Map.Get(); FString Why; if (!GEdit.bOn || !GEdit.bCovers || !M) return false;
		const bool bOk = ApplyCovers(M, Why); uint32 H = 0;
		for (int32 y = 0; y < AOPMap::GH; ++y) for (int32 x = 0; x < AOPMap::GW; ++x) H = H * 31 + (uint8)M->GetCell(x, y);
		UE_LOG(LogTemp, Display, TEXT("OPMAPEDIT covers in place: %d, grid %08x, client %d %s"), bOk ? 1 : 0, H, (int32)(M->GetNetMode() == NM_Client), *Why);
		return bOk;
	}

	/** The lanterns of the festival layout and those the player added have a glow; the few of the dressing never had one. */
	static bool Glowing(const FItem& I) { return !I.Cur.bGone && (I.Layer == LLantern || (I.Layer == LTown && I.bAdded)); }

	void Pass(uint8 Layer, TArray<FItem>& Items)
	{
		if (!GEdit.bOn) return;
		for (FItem& I : Items) { I.Layer = Layer; I.Cur = I.Base; }
		if (GEdit.bCovers && Layer != LCover) for (FItem& I : Items) Follow(I);
		// changed and removed parts: every entry takes the closest part of its name, the best pairs first
		TMap<FName, TArray<int32>> ByPiece;
		for (int32 e = 0; e < GEdit.Entries.Num(); ++e) if (!GEdit.Used[e] && GEdit.Entries[e].Kind != 2 && GEdit.Entries[e].Layer == Layer) ByPiece.FindOrAdd(GEdit.Entries[e].Piece).Add(e);
		if (ByPiece.Num())
		{
			struct FPair { float Cost; int32 E, I; };
			TArray<FPair> Pairs;
			for (int32 i = 0; i < Items.Num(); ++i)
				if (const TArray<int32>* L = ByPiece.Find(Items[i].Piece))
					for (int32 e : *L) { const float C = MatchCost(GEdit.Entries[e], Items[i]); if (C >= 0.f) Pairs.Add({ C, e, i }); }
			Pairs.StableSort([](const FPair& A, const FPair& B) { return A.Cost < B.Cost; });
			TArray<bool> Taken; Taken.Init(false, Items.Num());
			for (const FPair& P : Pairs)
			{
				if (GEdit.Used[P.E] || Taken[P.I]) continue;
				GEdit.Used[P.E] = true; Taken[P.I] = true;
				const FEntry& E = GEdit.Entries[P.E]; FItem& I = Items[P.I];
				if (E.Kind == 1) I.Cur.bGone = true; else { I.Cur = E.Now; I.Cur.bGone = false; }
			}
		}
		for (int32 e = 0; e < GEdit.Entries.Num(); ++e)
		{
			const FEntry& E = GEdit.Entries[e];
			if (GEdit.Used[e] || E.Kind != 2 || E.Layer != Layer) continue;
			if ((E.Piece == NCord) != (Items.Num() > 0 && Items[0].Piece == NCord)) continue;   // cords have a pass of their own
			FVector Mn, Mx; if (!Bounds(E.Piece, Mn, Mx)) continue;   // a part this version of the game does not have
			GEdit.Used[e] = true;
			FItem I; I.Piece = E.Piece; I.Layer = Layer; I.bAdded = true; I.Base = E.Now; I.Cur = E.Now;
			if (E.bCov)
			{
				int32 X, Y; const int32* U = GEdit.Map.IsValid() && GEdit.Map->WorldToCell(E.Now.T.GetLocation(), X, Y) ? GEdit.Added.Find(Y * AOPMap::GW + X) : nullptr;
				if (!U) { GEdit.Used[e] = false; continue; }   // its cover was refused: a crate without collision would lie to the players
				I.bCov = true; I.Cover = *U;
			}
			Items.Add(I);
		}
		for (const FItem& I : Items) if (Glowing(I)) OPLanterns::GlowOf(I.Piece, I.Cur.T, GEdit.Glows);
		if (GEdit.bEdit) for (FItem& I : Items) { I.Id = GEdit.Doc.Num(); GEdit.Doc.Add(I); }
	}

	bool EditedGlows(TArray<FOPLanternGlow>& Out)
	{
		if (!GEdit.bOn) return false;
		if (GEdit.bEdit) { Out.Reset(); for (const FItem& I : GEdit.Doc) if (Glowing(I)) OPLanterns::GlowOf(I.Piece, I.Cur.T, Out); }
		else Out = GEdit.Glows;
		return true;
	}

	bool EditedLamps(TArray<FOPLampDesc>& Out)
	{
		if (!GEdit.bOn || !GEdit.bLights) return false;
		if (GEdit.bEdit) PassLights(Out); else Out = GEdit.Lamps;
		return true;
	}

	void PassLights(TArray<FOPLampDesc>& Lamps)
	{
		if (!GEdit.bOn) return;
		TArray<FItem> Tmp; const TArray<FItem>* Src = &Tmp;
		if (GEdit.bEdit && GEdit.bLights) Src = &GEdit.Doc;
		else
		{
			for (const FOPLampDesc& L : Lamps) { FItem I; I.Piece = NLight; I.Base.T.SetLocation(FVector(L.Pos)); I.Base.Tint = L.Color; I.Base.Tint.A = 1.f; I.Base.Radius = L.RadiusM; Tmp.Add(I); }
			Pass(LLight, Tmp); GEdit.bLights = true;
		}
		Lamps.Reset();
		for (const FItem& I : *Src)
			if (I.Layer == LLight && !I.Cur.bGone) { FOPLampDesc D; D.Pos = FVector3f(I.Cur.T.GetLocation()); D.Color = I.Cur.Tint; D.Color.A = 1.f; D.RadiusM = FMath::Max(0.5f, I.Cur.Radius); Lamps.Add(D); }
		GEdit.Lamps = Lamps;
	}

	void Bind(int32 Id, UInstancedStaticMeshComponent* Comp, int32 Inst)
	{
		if (!GEdit.Doc.IsValidIndex(Id)) return;
		FItem& I = GEdit.Doc[Id];
		I.Comp = Comp; I.Inst = Inst; I.DrawnS0 = I.Cur.S0; I.DrawnS1 = I.Cur.S1; I.DrawnVar = I.Cur.Var;
	}

	void EndWorld()
	{
		if (!GEdit.bOn) return;
		int32 N[3] = { 0, 0, 0 };
		for (int32 e = 0; e < GEdit.Entries.Num(); ++e)
		{
			const FEntry& E = GEdit.Entries[e];
			if (GEdit.Used[e]) { ++N[E.Kind]; continue; }
			GEdit.Orphans.Add(E);
			UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT no part for the saved change of %s (%s) at %s"), *E.Piece.ToString(), LayerIds[E.Layer], *(E.Kind == 2 ? E.Now : E.Was).T.GetLocation().ToCompactString());
		}
		UE_LOG(LogTemp, Display, TEXT("OPMAPEDIT applied: %d changed, %d removed, %d added, %d without a part; document %d parts"), N[0], N[1], N[2], GEdit.Orphans.Num(), GEdit.Doc.Num());
		if (GEdit.bEdit) FOPMapEditor::Built(); else { GEdit.Entries.Empty(); GEdit.Used.Empty(); }
	}
}
