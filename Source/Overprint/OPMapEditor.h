#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "OPMapEdit.h"
#include "OPUi.h"
#include "OPUiDraw.h"
class AOPHUD; class AOPPlayerController; class UStaticMesh; class ACameraActor; class UTextureRenderTarget2D; class USceneCaptureComponent2D; class UStaticMeshComponent;

/**
 * Map editor inside the game (menu: "Edytor mapy"): free camera, picking parts, moving, turning, scaling, adding, undo, saving. See Docs/stan/edytor.md.
 * One object that exists only in the editor's world (Get returns null everywhere else); driven by the player controller (Tick, Key, Look) and the HUD (Draw).
 */
class FOPMapEditor
{
public:
	static FOPMapEditor* Get(const UWorld* World);
	static void Open(UWorld* World, AOPMap* Map, const FString& LoadError, bool bFromAutosave);
	static void Built();     // the town stands, the document is complete
	static void Close();     // leaving the world: unsaved changes go to the autosave

	void Tick(AOPPlayerController* InPC, float Dt);
	void Draw(AOPHUD* InHud);
	void Key(const FKey& K, EInputEvent E);
	void Look(float DX, float DY);
	bool Escape();           // true when Esc was used here (otherwise it opens the menu)

private:
	using FItem = OPMapEdit::FItem; using FLook = OPMapEdit::FLook;
	struct FChange { int32 Id; FLook Before, After; };
	struct FStep { TArray<FChange> C; FString Name; };
	enum class EMode : uint8 { Move, Turn, Size };
	enum class EDrag : uint8 { None, Press, Axis, Surface, Ring, SizeAxis, SizeAll, Slider };
	struct FHitRect { float X, Y, W, H; FName Name; TFunction<void()> Fn; };
	struct FSoup { TArray<FVector3f> V; TArray<FIntVector> T; struct FEdge { int32 A, B, T0, T1; }; TArray<FEdge> E; };
	struct FRayHit { bool bHit = false; double T = 1e12; FVector P = FVector::ZeroVector, N = FVector::UpVector; int32 Id = -1; };
	struct FPal { FName Piece; FString Name, Find; int32 Cat = 0; };

	TWeakObjectPtr<UWorld> World; TWeakObjectPtr<AOPMap> Map; TWeakObjectPtr<ACameraActor> Cam;
	AOPPlayerController* PC = nullptr; AOPHUD* Hud = nullptr;
	bool bBuilt = false, bInputSet = false;

	// ---- camera
	FVector Eye = FVector(0, 0, 400); FRotator Dir = FRotator::ZeroRotator;
	float Speed = 900.f; bool bLook = false; FVector2D LookFrom = FVector2D::ZeroVector;
	float W = 1920, H = 1080, S = 1.f, Focal = 960.f;
	void ApplyCamera();
	bool Project(const FVector& P, FVector2D& Out) const;
	bool ProjectLine(FVector A, FVector B, FVector2D& Pa, FVector2D& Pb) const;
	void Ray(const FVector2D& M, FVector& O, FVector& D) const;
	void FocusSel();

	// ---- picking
	TMap<UStaticMesh*, TSharedPtr<FSoup>> Soups;
	const FSoup* SoupOf(UStaticMesh* M);
	UStaticMesh* MeshOf(FName Piece) const;
	bool RayItem(const FItem& I, const FVector& O, const FVector& D, double MaxT, double& T, FVector& N);
	FRayHit Cast(const FVector& O, const FVector& D, const TSet<int32>& Skip, bool bWorld);
	int32 PickAt(const FVector2D& M);
	FBox WorldBox(const FItem& I) const;

	// ---- document
	TArray<int32> Sel; int32 Hover = -1;
	TArray<FStep> Undo, Redo; int32 SavedAt = 0; bool bEverLost = false;
	bool Dirty() const { return bEverLost || Undo.Num() != SavedAt; }
	TMap<FString, TWeakObjectPtr<UInstancedStaticMeshComponent>> Own; TMap<FString, TArray<int32>> Free;
	void Redraw(int32 Id);
	void Hide(FItem& I);
	// ---- covers (one at a time; whole cells, quarter turns, checked against the grid)
	int32 CoverSel() const { return Sel.Num() == 1 && OPMapEdit::Doc()[Sel[0]].Layer == OPMapEdit::LCover ? Sel[0] : -1; }
	void Members(int32 Unit, TArray<int32>& Out) const;
	FString NameOf(int32 Id) const;
	void CarryGrab(const FLook& Unit);                      // the grabbed cover (Grab[0]) to a new place, everything in it follows
	void CoverChange(const FString& Name, TFunctionRef<void(FLook&)> Fn);
	void RefreshCovers();                                   // grid, collision boxes, contact shadows on the floor
	bool AxisOk(int32 A) const;
	double AxisFrom(int32 A) const;                         // arrows start outside the part, so that pressing the part always means "take it"
	FString CoverWhy;                                       // why the cover cannot stand where it is being held
	bool IsLantern(FName Piece) const;
	bool OutAxis(FName Piece, FVector& Axis) const;   // wall pieces: local direction that leaves the wall
	void Attached(const TArray<int32>& Of, TArray<int32>& Out) const;   // lights of lanterns, lanterns of brackets
	TArray<int32> Moving() const;
	int32 AddItem(FName Piece, uint8 Layer, const FLook& L);
	void Push(FStep&& St);
	void Apply(const FStep& St, bool bBack);
	void Edit(const FString& Name, TFunctionRef<void(FItem&)> Fn, bool bWithAttached);
	void DoUndo(); void DoRedo();
	void Remove(); void Duplicate(bool bOffset); void ResetSel(); void TurnBy(float Deg); void Nudge(const FVector& D);
	void Select(int32 Id, bool bAdd);

	// ---- dragging
	EMode Mode = EMode::Move; EDrag Drag = EDrag::None; int32 Axis = 0, HotAxis = -1;
	int32 GridCm = 5, TurnStep = 15; bool bSurface = true, bLocal = false;
	FVector2D PressAt = FVector2D::ZeroVector; bool bPressSel = false, bPressNew = false; int32 PressId = -1;
	struct FGrab { int32 Id; FLook Was; };
	TArray<FGrab> Grab; FVector Pivot = FVector::ZeroVector, GrabHit = FVector::ZeroVector, GrabN = FVector::UpVector; double GrabT = 0;
	void BeginGrab(); void EndGrab(const FString& Name); void CancelGrab();
	void UpdateDrag();
	FVector AxisDir(int32 A) const;
	bool PivotOf(FVector& P) const;
	double AxisT(const FVector& P, const FVector& A) const;
	bool OnPlane(const FVector2D& M, const FVector& P, const FVector& N, FVector& Out) const;   // the mouse ray meets a plane
	bool Floats(const FItem& I) const;   // hangs or shines in the air: dragged with the mouse, not over the floor
	int32 GizmoAt(const FVector2D& M);
	double Snap(double V) const { return GridCm > 0 ? FMath::RoundToDouble(V / GridCm) * GridCm : V; }

	// ---- adding
	TArray<int32> Ghost; float GhostYaw = 0.f, GhostHang = 285.f; bool bGhostShown = false, bGlowDirty = false;
	void StartAdding(FName Piece);
	void MoveGhost(); void PlaceGhost(bool bAgain); void DropGhost();
	void PutOn(FItem& I, const FVector& P, const FVector& N, float Yaw, bool bKeepYaw);

	// ---- light, file
	bool bLightOld = false; double AutoAt = 0; int32 AutoSaved = 0;
	void Light(); void SaveNow(); void PlayNow(); void AskReset(); void AskAutosave();

	// ---- pictures of the palette
	TMap<FName, TStrongObjectPtr<UTexture2D>> Pics; TArray<FName> PicQueue;
	TStrongObjectPtr<AActor> Stage; TWeakObjectPtr<USceneCaptureComponent2D> Shot; TWeakObjectPtr<UStaticMeshComponent> Model; TWeakObjectPtr<class UPointLightComponent> Lamp;
	TArray<TPair<FName, double>> Again;                     // a material seen for the first time is not ready in the first picture
	void TakePicture();

	// ---- interface
	FVector2D Mouse = FVector2D(-1, -1); bool bLmb = false;
	TArray<FHitRect> Hits; TArray<FBox2D> Solid;   // buttons; panels that catch the mouse
	bool bFirst = false, bDidFly = false, bDidPick = false, bDidMove = false;   // the first steps card, until the first save
	void DrawFirst();
	bool bPalette = true, bHelp = false, bIcons = true, bUi = true; int32 Cat = -1; float Scroll = 0, ScrollMax = 0; FBox2D ScrollArea = FBox2D(ForceInit);
	TArray<FPal> Pal; TArray<int32> Shown; bool bRefilter = true;
	FName TypeIn; FString Typed; TFunction<void(const FString&)> TypeFn; FString Search;
	int32 Pop = 0; float PopY = 0;   // material list open for slot 1 / 2
	FString Note; double NoteUntil = 0; bool bNoteBad = false;
	struct FAsk { bool bOn = false; FString Title, Text, Yes, No, Other; TFunction<void()> OnYes, OnOther; } Ask;
	bool OverUi() const;
	bool Over(float X, float Y, float Bw, float Bh) const { return Mouse.X >= X && Mouse.X <= X + Bw && Mouse.Y >= Y && Mouse.Y <= Y + Bh; }
	void Say(const FString& T, bool bBad = false);
	void Panel(float X, float Y, float Bw, float Bh, float Alpha = 0.93f);
	void Txt(const FString& T, float X, float Y, float Bw, float Bh, int32 Size, const FLinearColor& C, int32 Align = 0, OPUi::EFace F = OPUi::EFace::Medium);
	void Btn(FName Name, const FString& T, float X, float Y, float Bw, float Bh, TFunction<void()> Fn, bool bOn = false, bool bEnabled = true, int32 Size = 17);
	void Field(FName Name, const FString& Label, const FString& Value, float X, float Y, float Bw, TFunction<void(const FString&)> Set);
	void Click(const FVector2D& M);
	bool ClickUi(const FVector2D& M);
	bool TypeKey(const FKey& K, EInputEvent E);
	void EndType(bool bUse);
	void DrawWorld(); void DrawTop(); void DrawPalette(); void DrawProps(); void DrawBottom(); void DrawHelp(); void DrawAsk(); void DrawPop();
	void OutlineOf(OPDraw::FTris& T, const FItem& I, const FLinearColor& C, float Th);
	void SetSel(const FString& Name, TFunction<void(FItem&)> Fn);

#if !UE_BUILD_SHIPPING
	// -OPEditTest (no graphics) and -OPEditShots (pictures), see OPMapEditorTest.cpp
	bool bTestInit = false, bTest = false, bShots = false; int32 TestStep = 0, TestWait = 0; FVector2D FakeMouse = FVector2D(-1, -1); bool bFake = false;
	void TestTick();
	void ShotTick();
	void Aim(const FVector& From, const FVector& At);
	bool AimAtCover();
	bool AimAtPiece(FName Piece, int32 Nth, float Dist, bool bFront = false);
#endif
};
