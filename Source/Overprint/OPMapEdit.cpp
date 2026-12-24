// The player's changes of the map: file, identity of parts, matching (see OPMapEdit.h, Docs/stan/edytor.md).
#include "OPMapEdit.h"
#include "OPMapEditor.h"
#include "OPMapNames.h"
#include "OPMap.h"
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
	const FName NLight(TEXT("$lampa")), NCord(TEXT("$linka"));

	namespace
	{
		struct FEditState
		{
			bool bOn = false, bEdit = false, bLights = false;
			TArray<FEntry> Entries; TArray<bool> Used;
			TArray<FItem> Doc; TArray<FEntry> Orphans;
			TWeakObjectPtr<AOPMap> Map;
			int32 Notice = 0;
		};
		FEditState GEdit;
		bool GFromAuto = false;
		const TCHAR* const LayerIds[LCount] = { TEXT("miasto"), TEXT("zielen"), TEXT("lampiony"), TEXT("swiatla") };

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
		FString Place(const FTransform& T)
		{
			const FRotator R = T.Rotator(); const FVector L = T.GetLocation(), S = T.GetScale3D();
			return FString::Printf(TEXT("{ \"poz\": %s, \"obrot\": %s, \"skala\": %s }"), *Three(L.X, L.Y, L.Z, 2), *Three(R.Pitch, R.Yaw, R.Roll, 4), *Three(S.X, S.Y, S.Z, 4));
		}
		bool ReadThree(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, FVector& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
			if (!O->TryGetArrayField(Key, A) || A->Num() != 3) return false;
			for (int32 i = 0; i < 3; ++i) { double V = 0; if (!(*A)[i]->TryGetNumber(V) || !FMath::IsFinite(V)) return false; Out[i] = V; }
			return true;
		}
		bool ReadPlace(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, FTransform& T)
		{
			const TSharedPtr<FJsonObject>* P = nullptr; FVector L, R, S;
			if (!O->TryGetObjectField(Key, P) || !ReadThree(*P, TEXT("poz"), L) || !ReadThree(*P, TEXT("obrot"), R) || !ReadThree(*P, TEXT("skala"), S)) return false;
			if (L.GetAbsMax() > 1.0e6 || S.GetAbsMax() > 1000.0) return false;
			T = FTransform(FRotator(R.X, R.Y, R.Z), L, S);
			return true;
		}
		/** How far a part is from the place an entry remembers; < 0 = not the same part. */
		float MatchCost(const FEntry& E, const FItem& I)
		{
			if (E.Piece != I.Piece) return -1.f;
			const double D = FVector::Dist(E.Was.T.GetLocation(), I.Base.T.GetLocation());
			if (D > MatchCm) return -1.f;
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

	void ConvertLayout(int32 From, FLook& L)
	{
		// Layout 1: 112 x 100 cells of 1 m, origin in the middle. When the map changes, add a step here, for example:
		//   if (From < 2) { L.T.SetLocation(L.T.GetLocation() * FVector(1.5, 1.5, 1.0)); }
		(void)From; (void)L;
	}

	bool IsNature(FName Piece) { return OPKitFind(*Piece.ToString()) != nullptr; }
	bool Bounds(FName Piece, FVector& Mn, FVector& Mx)
	{
		static TMap<FName, TPair<FVector, FVector>> Known;
		if (const TPair<FVector, FVector>* K = Known.Find(Piece)) { Mn = K->Key; Mx = K->Value; return true; }
		if (Piece == NLight) { Mn = FVector(-12.f); Mx = FVector(12.f); }
		else if (Piece == NCord) { Mn = FVector(-50.f); Mx = FVector(50.f); }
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
			if (E.Kind != 2) L += TEXT(", \"bylo\": ") + Place(E.Was.T);
			if (E.Kind != 1)
			{
				L += TEXT(", \"jest\": ") + Place(E.Now.T);
				if (!E.Now.S0.IsNone()) L += FString::Printf(TEXT(", \"material\": \"%s\""), *E.Now.S0.ToString());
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
				if (E.Kind != 2 && !ReadPlace(O, TEXT("bylo"), E.Was.T)) { ++Bad; continue; }
				if (E.Kind != 1)
				{
					if (!ReadPlace(O, TEXT("jest"), E.Now.T)) { ++Bad; continue; }
					if (O->TryGetStringField(TEXT("material"), Str)) E.Now.S0 = FName(*Str.Left(64));
					if (O->TryGetStringField(TEXT("material2"), Str)) E.Now.S1 = FName(*Str.Left(64));
					FVector C; if (ReadThree(O, TEXT("kolor"), C)) E.Now.Tint = FLinearColor((float)FMath::Clamp(C.X, 0.0, 20.0), (float)FMath::Clamp(C.Y, 0.0, 20.0), (float)FMath::Clamp(C.Z, 0.0, 20.0));
					O->TryGetNumberField(TEXT("wariant"), E.Now.Var);
					double Rd = 0; if (O->TryGetNumberField(TEXT("zasieg_m"), Rd)) E.Now.Radius = (float)FMath::Clamp(Rd, 0.5, 20.0);
				}
				else E.Now.bGone = true;
				if (Layout < LayoutVersion) { ConvertLayout(Layout, E.Was); ConvertLayout(Layout, E.Now); }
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
			FEntry E; E.Kind = I.bAdded ? 2 : (I.Cur.bGone ? 1 : 0); E.Layer = I.Layer; E.Piece = I.Piece; E.Was = I.Base; E.Now = I.Cur;
			Out.Add(E);
		}
	}

	bool Save(const FString& Path, bool bBackup, FString& Error)
	{
		TArray<FEntry> E; CollectEntries(E);
		const FString Text = WriteEntries(E, GEdit.Orphans);
		IFileManager& FM = IFileManager::Get();
		FM.MakeDirectory(*FPaths::GetPath(Path), true);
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
		if (!IFileManager::Get().Move(*(Dir() / FileName() + TEXT(".przed_przywroceniem.json")), *FilePath(), true, true)) { Error = TEXT("nie można odłożyć pliku z zapisem"); return false; }
		return true;
	}

	// ------------------------------------------------------------------------------------------------ building a world
	void BeginWorld(UWorld* World, AOPMap* Map)
	{
		if (GEdit.bEdit) FOPMapEditor::Close();   // writes the autosave of the world that is left
		GEdit = FEditState(); GEdit.Map = Map;
		if (!World || World->GetNetMode() == NM_Client) return;   // another player's game shows that player's map
		GEdit.bEdit = World->GetNetMode() == NM_Standalone && World->URL.HasOption(TEXT("Edit"));
		const bool bAuto = GEdit.bEdit && GFromAuto; GFromAuto = false;
		if (!GEdit.bEdit && (!OPS().bMapEdits || FParse::Param(FCommandLine::Get(), TEXT("OPNoMapEdit")))) return;
		FString Text, Err; int32 Lay = LayoutVersion;
		if (LoadText(bAuto ? AutoPath() : FilePath(), Text))
		{
			if (ReadEntries(Text, GEdit.Entries, Lay, Err)) { if (Lay < LayoutVersion) GEdit.Notice = Lay; }
			else UE_LOG(LogTemp, Warning, TEXT("OPMAPEDIT file not used: %s"), *Err);
		}
		GEdit.Used.Init(false, GEdit.Entries.Num());
		GEdit.bOn = GEdit.bEdit || GEdit.Entries.Num() > 0;
		if (GEdit.bEdit) FOPMapEditor::Open(World, Map, Err, bAuto);
		if (GEdit.bOn) UE_LOG(LogTemp, Display, TEXT("OPMAPEDIT on: %d entries, editor %d"), GEdit.Entries.Num(), GEdit.bEdit ? 1 : 0);
	}

	void Pass(uint8 Layer, TArray<FItem>& Items)
	{
		if (!GEdit.bOn) return;
		for (FItem& I : Items) { I.Layer = Layer; I.Cur = I.Base; }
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
			Items.Add(I);
		}
		if (GEdit.bEdit) for (FItem& I : Items) { I.Id = GEdit.Doc.Num(); GEdit.Doc.Add(I); }
	}

	void PassLights(TArray<FOPLampDesc>& Lamps)
	{
		if (!GEdit.bOn) return;
		TArray<FItem> Tmp; const TArray<FItem>* Src = &Tmp;
		if (GEdit.bEdit && GEdit.bLights) Src = &GEdit.Doc;
		else
		{
			for (const FOPLampDesc& L : Lamps) { FItem I; I.Piece = NLight; I.Base.T.SetLocation(FVector(L.Pos)); I.Base.Tint = L.Color; I.Base.Radius = L.RadiusM; Tmp.Add(I); }
			Pass(LLight, Tmp); GEdit.bLights = true;
		}
		Lamps.Reset();
		for (const FItem& I : *Src)
			if (I.Layer == LLight && !I.Cur.bGone) { FOPLampDesc D; D.Pos = FVector3f(I.Cur.T.GetLocation()); D.Color = I.Cur.Tint; D.Color.A = 1.f; D.RadiusM = FMath::Max(0.5f, I.Cur.Radius); Lamps.Add(D); }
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
