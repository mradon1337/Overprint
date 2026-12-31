#pragma once
#include "CoreMinimal.h"
class AOPMap; class UWorld; class UInstancedStaticMeshComponent; struct FOPLampDesc; struct FOPLanternGlow;

/**
 * The player's own changes to the look of the map (see Docs/stan/edytor.md): data, file, matching. The editor itself is FOPMapEditor.
 *
 * The town is still made by the generators (OPDress, OPDressNature, OPLanterns). Just before they create their components they hand their list of
 * parts to Pass(), which moves, removes and adds parts according to the saved file. Without a saved file (or with the option off) Active() is false
 * and nothing here runs. No tick, no components of its own.
 *
 * Identity of a part = kit name + where the generator put it (position, rotation, scale). An entry takes the nearest part of that name within
 * MatchCm, so small changes of the generator do not lose it. Entries that find no part are kept, reported in the log and shown in the editor.
 */
namespace OPMapEdit
{
	constexpr int32 FileVersion = 1;
	/** Layout of the map the coordinates belong to. Raise it when the map changes its size or shape, and convert old coordinates in ConvertLayout(). */
	constexpr int32 LayoutVersion = 2;   // 1 = 112 x 100 cells (up to v0.8.0), 2 = 134 x 120
	constexpr float MatchCm = 60.f;

	enum ELayer : uint8 { LTown = 0, LGreen = 1, LLantern = 2, LLight = 3, LCover = 4, LCount = 5 };

	/** Everything about a part that can be edited. For a light: Tint = radiance, Radius in metres. */
	struct FLook
	{
		FTransform T = FTransform::Identity;
		FLinearColor Tint = FLinearColor::White;
		FName S0, S1;          // materials of slots 0 and 1 (kit names), none = the model's own
		int32 Var = 0;         // variant of a nature piece
		float Radius = 0.f;
		float Floor = 0.f;     // read from the file only: floor height under it on the map it was saved on (for ConvertLayout)
		bool bGone = false;
		bool Same(const FLook& O) const
		{
			return bGone == O.bGone && T.GetLocation().Equals(O.T.GetLocation(), 0.02) && T.GetScale3D().Equals(O.T.GetScale3D(), 0.0005) && T.GetRotation().Equals(O.T.GetRotation(), 0.00005)
				&& Tint.Equals(O.Tint, 0.002f) && S0 == O.S0 && S1 == O.S1 && Var == O.Var && FMath::IsNearlyEqual(Radius, O.Radius, 0.01f);
		}
	};
	struct FItem
	{
		FName Piece;
		uint8 Layer = LTown, Cls = 0;
		bool bShadow = true, bAdded = false;
		FLook Base, Cur;       // Base = what the generator made (identity)
		int32 Id = -1;         // index in Doc() (editor only)
		int32 Cover = -1;      // the cover (item of LCover) it is a piece of: it goes where the cover goes
		bool bCov = false;     // added as a piece of an added cover
		// editor only: where it is drawn now
		TWeakObjectPtr<UInstancedStaticMeshComponent> Comp; int32 Inst = -1; FName DrawnS0, DrawnS1; int32 DrawnVar = 0; bool bOwnComp = false;
	};
	/** One line of the file. */
	struct FEntry { uint8 Kind = 0; uint8 Layer = 0; bool bCov = false; FName Piece; FLook Was, Now; };   // Kind: 0 changed, 1 removed, 2 added

	extern const FName NLight, NCord, NCover;   // "$lampa", "$linka", "$oslona"

	/** Called when the environment of a world is about to be built: decides whether there is anything to do and reads the file. */
	void BeginWorld(UWorld* World, AOPMap* Map);
	/** After the last Pass: reports entries that found no part. */
	void EndWorld();
	/** True when the generators must hand their parts over (saved changes exist or the editor is open). */
	bool Active();
	/** The editor is open in this world. */
	bool Editing();
	/** Items come as made by the generator (Cur is ignored) and leave with Cur set; added parts of the layer are appended. */
	void Pass(uint8 Layer, TArray<FItem>& Items);
	/** Lights for the bake: the first call matches the file, later calls (editor) give the current state. */
	void PassLights(TArray<FOPLampDesc>& Lamps);
	/** For the glow cards (OPAir): paper lanterns and lights as they are now. False = nothing is edited, take the generator's. */
	bool EditedGlows(TArray<FOPLanternGlow>& Out);
	bool EditedLamps(TArray<FOPLampDesc>& Out);
	/**
	 * Covers (crates, stalls, planters: they have collision and stand in the grid of the bots). A cover is one item of LCover: a group of touching
	 * cover cells, S0 = its shape ("2x1:12": 1 = 1 m, 2 = 2 m, f = 1.2 m, '-' = empty; names do not tell c from C), position = middle of its rectangle on the floor. It moves by
	 * whole cells and quarter turns; the parts that stand in it follow and are not written to the file. The generators always see the original grid.
	 * PassCovers() before the dressing, FinishCovers() after it (true when the grid has changed).
	 */
	void PassCovers(AOPMap* Map);
	bool FinishCovers();
	void CoverCells(const FLook& L, TArray<FIntVector>& Out);          // X, Y = cell, Z = character
	void FitCover(const AOPMap* Map, FLook& L);                        // to whole cells and quarter turns, on the floor
	bool ApplyCovers(AOPMap* Map, FString& Why);                       // puts all covers into the grid; false = not allowed, grid unchanged
	FName CoverShape(FName Piece);                                     // shape of a kit piece that is a cover, none for others
	/** Where a part goes when its cover goes from Was to Now. */
	FTransform Carry(const FTransform& Part, const FTransform& Was, const FTransform& Now);
	/** Editor: the part Id is drawn as instance Inst of Comp. */
	void Bind(int32 Id, UInstancedStaticMeshComponent* Comp, int32 Inst);

	// ---- document (editor)
	TArray<FItem>& Doc();
	TArray<FEntry>& Orphans();
	int32 LayoutNotice();                     // layout version of the file when it was older than this map, else 0
	FString FilePath();                       // Saved/Mapy/moja_mapa.json
	FString AutoPath();                       // unsaved changes, written now and then
	bool HasSave();
	/** A file of an older map layout is copied aside once (moja_mapa.uklad1.json) before anything may replace or delete it. False = the copy could not be made. */
	bool KeepOld(const FString& Path);
	bool Save(const FString& Path, bool bBackup, FString& Error);
	/** Puts the saved file aside (moja_mapa.przed_przywroceniem.json): the map is the original again. */
	bool Forget(FString& Error);
	void UseAutosaveNext();                   // the next editor world starts from the autosave
	// file <-> entries (also used by the test)
	bool ReadEntries(const FString& Text, TArray<FEntry>& Out, int32& Layout, FString& Error);
	FString WriteEntries(const TArray<FEntry>& Entries, const TArray<FEntry>& Unmatched);
	void CollectEntries(TArray<FEntry>& Out);
	/** The only place that turns coordinates of an older layout into today's (map growing, moved origin). L.Floor = floor under it on the old map. */
	void ConvertLayout(int32 From, const AOPMap* Map, FLook& L);

	/** Local bounds of any part (kit, nature, blocks, cord, light). */
	bool Bounds(FName Piece, FVector& Mn, FVector& Mx);
	bool IsNature(FName Piece);
}
