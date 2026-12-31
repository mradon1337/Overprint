// Covers moved, added or removed in the map editor: collision, grid of the bots, lines of sight (see OPMapEdit.h, Docs/stan/edytor.md).
// Nothing here runs without a saved change of a cover, except BuildCovers(), which makes the collision boxes of every map.
#include "OPMap.h"
#include "OPMapEdit.h"
#include "OPVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/Compression.h"
#include "Net/UnrealNetwork.h"

namespace
{
	bool OPIsCover(uint8 C) { return C == 'c' || C == 'C' || C == 'F'; }
	float OPCoverCm(uint8 C) { return C == 'c' ? 100.f : (C == 'C' ? 200.f : (C == 'F' ? 120.f : 0.f)); }
}

/** Collision boxes of the covers: greedy rectangles of equal cells (the environment draws the look). */
void AOPMap::BuildCovers()
{
	for (UStaticMeshComponent* C : CoverPieces) if (C) { Pieces.Remove(C); C->DestroyComponent(); }
	CoverPieces.Reset();
	TArray<uint8> Used; Used.Init(0, GW * GH);
	auto Key = [&](int32 x, int32 y) -> int64 { const char C = GetCell(x, y); return OPIsCover(C) ? ((int64)(FloorZ(x, y) + 1000.f) << 8 | (uint8)C) : -1; };
	for (int32 y = 0; y < GH; ++y)
		for (int32 x = 0; x < GW; ++x)
		{
			const int64 K = Key(x, y); if (K < 0 || Used[y * GW + x]) continue;
			int32 W = 1; while (x + W < GW && !Used[y * GW + x + W] && Key(x + W, y) == K) ++W;
			int32 H = 1; for (; y + H < GH; ++H) { bool bRow = true; for (int32 i = 0; i < W && bRow; ++i) bRow = !Used[(y + H) * GW + x + i] && Key(x + i, y + H) == K; if (!bRow) break; }
			for (int32 j = 0; j < H; ++j) for (int32 i = 0; i < W; ++i) Used[(y + j) * GW + x + i] = 1;
			const FVector A = CellCenterFlat(x, y), B = CellCenterFlat(x + W - 1, y + H - 1); const float Hc = OPCoverCm((uint8)K);
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("OPBlk_%d"), PieceCounter++));
			C->SetNetAddressable(); C->SetIsReplicated(false); C->SetMobility(EComponentMobility::Static); C->SetStaticMesh(OPCube()); C->SetCastShadow(false); C->SetCanEverAffectNavigation(false);
			C->SetupAttachment(MapRoot); C->SetRelativeLocation(FVector((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, FloorZ(x, y) + Hc * 0.5f)); C->SetRelativeScale3D(FVector(W * Cell, H * Cell, Hc) / 100.f);
			C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); C->SetCollisionObjectType(ECC_WorldStatic); C->SetCollisionResponseToAllChannels(ECR_Block); C->SetVisibility(false);
			C->RegisterComponent(); Pieces.Add(C); CoverPieces.Add(C);
		}
}

void AOPMap::SetCoverCollision(bool bOn) { for (UStaticMeshComponent* C : CoverPieces) if (C) C->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); }

void AOPMap::ComputeReach()
{
	// cells connected to the attack spawn with every breakable intact
	Reach.Init(0, GW * GH); if (!SpawnSlots[0].Num()) return;
	int32 SX, SY; ToCell(SpawnSlots[0][0].GetLocation(), SX, SY);
	TArray<int32> Q; Q.Add(SY * GW + SX); Reach[SY * GW + SX] = 1;
	for (int32 H = 0; H < Q.Num(); ++H)
	{
		const int32 CX = Q[H] % GW, CY = Q[H] / GW;
		for (int32 dy = -1; dy <= 1; ++dy)
			for (int32 dx = -1; dx <= 1; ++dx)
			{
				if (!dx && !dy) continue;
				const int32 NX = CX + dx, NY = CY + dy;
				if (NX < 0 || NY < 0 || NX >= GW || NY >= GH || Reach[NY * GW + NX] || !CanStep(CX, CY, NX, NY)) continue;
				Reach[NY * GW + NX] = 1; Q.Add(NY * GW + NX);
			}
	}
}

/** The map without any cover: under each stands the kind of floor around it (site, spawn or plain). */
void AOPMap::KeepBaseGrid()
{
	if (BaseGrid.Num()) return;
	BaseGrid = Grid; BareGrid = Grid; BaseReach = Reach;
	for (bool bMore = true; bMore;)
	{
		bMore = false; TArray<uint8> Next = BareGrid;
		for (int32 y = 0; y < GH; ++y) for (int32 x = 0; x < GW; ++x)
		{
			const int32 I = y * GW + x; if (!OPIsCover(BareGrid[I])) continue;
			int32 N[5] = { 0 }; static const char Ch[5] = { '.', 'A', 'B', 'T', 'D' };
			for (int32 dy = -1; dy <= 1; ++dy) for (int32 dx = -1; dx <= 1; ++dx)
			{
				const int32 X = x + dx, Y = y + dy; if (X < 0 || Y < 0 || X >= GW || Y >= GH) continue;
				for (int32 k = 0; k < 5; ++k) if (BareGrid[Y * GW + X] == (uint8)Ch[k]) N[k] += dx && dy ? 1 : 2;
			}
			int32 Best = -1; for (int32 k = 0; k < 5; ++k) if (N[k] > 0 && (Best < 0 || N[k] > N[Best])) Best = k;
			if (Best >= 0) { Next[I] = (uint8)Ch[Best]; bMore = true; }
		}
		BareGrid = Next;
	}
	for (uint8& C : BareGrid) if (OPIsCover(C)) C = '.';
}

/** Puts covers on the bare map. X, Y = cell, Z = its character. False with a reason (Polish, for the player) when a place is taken or a way would be closed; the grid is then unchanged. */
bool AOPMap::SetCovers(const TArray<FIntVector>& Cells, FString& Why)
{
	KeepBaseGrid();
	TArray<uint8> New = BareGrid, Old = Grid;
	for (const FIntVector& C : Cells)
	{
		if (C.X < 0 || C.Y < 0 || C.X >= GW || C.Y >= GH) { Why = TEXT("poza mapą"); return false; }
		const int32 I = C.Y * GW + C.X; const uint8 U = BareGrid[I], B = BaseGrid[I];
		if (New[I] != U) { Why = TEXT("tu stoi już inna osłona"); return false; }
		if (U == '#') { Why = TEXT("tu jest ściana"); return false; }
		if (U == 'w' || U == 'k') { Why = TEXT("tu jest zniszczalna ściana"); return false; }
		if (B == (uint8)C.Z) { New[I] = (uint8)C.Z; continue; }   // where a cover stood from the start another may stand
		if (U == 'T' || U == 'D') { Why = TEXT("tu zaczynają gracze"); return false; }
		if (RampCell[I]) { Why = TEXT("tu jest rampa"); return false; }
		for (int32 T = 0; T < 2; ++T) for (const FTransform& S : SpawnSlots[T]) { int32 X, Y; ToCell(S.GetLocation(), X, Y); if (X == C.X && Y == C.Y) { Why = TEXT("tu zaczynają gracze"); return false; } }
		for (const TPair<FName, FVector>& P : Points) { int32 X, Y; ToCell(P.Value, X, Y); if (X == C.X && Y == C.Y && !OPIsCover(B)) { Why = TEXT("tędy prowadzi główna trasa"); return false; } }
		New[I] = (uint8)C.Z;
	}
	Grid = New; ComputeReach();
	for (int32 i = 0; i < GW * GH; ++i)
		if (BaseReach[i] && !Reach[i] && !OPIsCover(New[i])) { Grid = Old; ComputeReach(); Why = TEXT("to zamknęłoby przejście"); return false; }
	++GridVer;
	return true;
}

// ------------------------------------------------------------------------------------------------ network: everyone plays on the host's map

bool FOPMapNetText::NetSerialize(FArchive& Ar, UPackageMap*, bool& bOk)
{
	bOk = true;
	int32 Raw = 0, Sz = 0; TArray<uint8> Z;
	if (Ar.IsSaving() && !Text.IsEmpty())
	{
		const FTCHARToUTF8 U(*Text); Raw = U.Length(); Sz = FCompression::CompressMemoryBound(NAME_Zlib, Raw); Z.SetNumUninitialized(Sz);
		if (!FCompression::CompressMemory(NAME_Zlib, Z.GetData(), Sz, U.Get(), Raw)) { Raw = Sz = 0; }
	}
	Ar << Raw << Sz;
	if (Ar.IsLoading())
	{
		Text.Reset(); if (Raw == 0) return true;
		if (Raw < 0 || Sz <= 0 || Sz > MaxPacked || Raw > 8 * 1024 * 1024) { bOk = false; Ar.SetError(); return false; }
		Z.SetNumUninitialized(Sz);
	}
	if (Sz > 0) Ar.Serialize(Z.GetData(), Sz);
	if (Ar.IsLoading())
	{
		if (Ar.IsError()) { bOk = false; return false; }
		TArray<uint8> U; U.SetNumUninitialized(Raw);
		if (!FCompression::UncompressMemory(NAME_Zlib, U.GetData(), Raw, Z.GetData(), Sz)) { bOk = false; return false; }
		const FUTF8ToTCHAR T((const ANSICHAR*)U.GetData(), Raw); Text = FString(T.Length(), T.Get());
	}
	return true;
}

int32 FOPMapNetText::PackedSize(const FString& T)
{
	const FTCHARToUTF8 U(*T); int32 Sz = FCompression::CompressMemoryBound(NAME_Zlib, U.Length()); TArray<uint8> Z; Z.SetNumUninitialized(Sz);
	return FCompression::CompressMemory(NAME_Zlib, Z.GetData(), Sz, U.Get(), U.Length()) ? Sz : MAX_int32;
}

void AOPMap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AOPMap, NetEdits, COND_InitialOnly);
}

void AOPMap::PostNetInit()
{
	Super::PostNetInit();
	BuildVisuals();   // the client waited for the host's changes of the map (NetEdits)
}
