#include "OPBreakable.h"
#include "OPFx.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "OPKit.h"
#include "OPSettings.h"
#include "OPMap.h"
#include "OPTypes.h"
#include "OPVisuals.h"
#include "OPSound.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AOPBreakable::AOPBreakable()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetMobility(EComponentMobility::Movable); // the mesh is set and rebuilt at runtime
	Mesh->SetCastShadow(true);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->bFillCollisionUnderneathForNavmesh = false;
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetCollisionObjectType(ECC_WorldStatic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Mesh->SetCollisionResponseToChannel(OP_PAWN_ATTACK, ECR_Block);
	Mesh->SetCollisionResponseToChannel(OP_PAWN_DEFEND, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Mesh->SetCollisionResponseToChannel(OP_TRACE_SHOT, ECR_Ignore);
}

void AOPBreakable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOPBreakable, Size);
	DOREPLIFETIME(AOPBreakable, Color);
	DOREPLIFETIME(AOPBreakable, RemovedBits);
}

void AOPBreakable::Init(const FVector& InSize, const FLinearColor& InColor)
{
	Size = FVector_NetQuantize(InSize);
	Color = InColor;
	EnsureGrid();
	RemovedBits = Bits;
}

void AOPBreakable::EnsureGrid()
{
	if (bGridReady) return;
	const FVector S(Size);
	if (S.X < 1.f || S.Y < 1.f || S.Z < 1.f) return;
	Nx = FMath::Max(1, FMath::RoundToInt(S.X / Block));
	Ny = FMath::Max(1, FMath::RoundToInt(S.Y / Block));
	Nz = FMath::Max(1, FMath::RoundToInt(S.Z / Block));
	const int32 N = Nx * Ny * Nz;
	Bits.Init(0u, (N + 31) / 32);
	bGridReady = true;
}

double AOPBreakable::ServerNow() const
{
	const UWorld* W = GetWorld();
	if (!W) return 0;
	if (const AGameStateBase* GS = W->GetGameState()) return GS->GetServerWorldTimeSeconds();
	return W->GetTimeSeconds();
}

void AOPBreakable::BeginPlay()
{
	Super::BeginPlay();
	EnsureGrid();
	if (Mesh)
	{
		Mesh->SetStaticMesh(OPCube());
		FOPPaintSpec S; S.Style = EOPPaint::Breakable; S.C1 = FMath::Lerp(Color, FLinearColor(0.86f, 0.66f, 0.40f), 0.7f); S.C2 = FLinearColor(0.98f, 0.88f, 0.62f); S.Edge = 1.f;
		Mesh->SetMaterial(0, OPPaint(this, S));
		if (UMaterialInterface* KM = FOPKit::Material(TEXT("WallPlank"))) Mesh->SetMaterial(0, KM);
		// one design for every breakable thing (dark frame, iron bands, festival sign), in three colours. The pattern is bound to the
		// wall's own centre and size (material parameters), so holes never move it; the faces opened by damage show raw timber.
		static const bool bOldLook = FParse::Param(FCommandLine::Get(), TEXT("OPOldBreak"));   // cost comparison
		if (UMaterialInterface* BM = bOldLook ? nullptr : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kit/Materials/M_Breakable.M_Breakable"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			const FVector At = GetActorLocation(), Half = FVector(Size) * 0.5f;
			const int32 Variant = (int32)(((uint32)FMath::RoundToInt(At.X / 100.f) / 5u + (uint32)FMath::RoundToInt(At.Y / 100.f) / 3u) % 3u);
			if (UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(BM, this))
			{
				D->SetVectorParameterValue(TEXT("Center"), FLinearColor((float)At.X, (float)At.Y, (float)At.Z, 0.f));
				D->SetVectorParameterValue(TEXT("Half"), FLinearColor((float)Half.X, (float)Half.Y, (float)Half.Z, 0.f));
				D->SetScalarParameterValue(TEXT("Variant"), (float)Variant);
				Mesh->SetMaterial(0, D);
			}
		}
	}
	MakeShell();
	if (HasAuthority())
	{
		if (RemovedBits.Num() != Bits.Num()) RemovedBits = Bits;
		if (UWorld* W = GetWorld()) W->GetTimerManager().SetTimer(DormantTimer, this, &AOPBreakable::GoDormant, 2.f, false);
	}
	else
	{
		// state may have arrived with the spawn bunch
		OnRep_Removed();
	}
	RebuildVisual();
	TryRegister();
}

void AOPBreakable::TryRegister()
{
	if (bRegistered) return;
	UWorld* W = GetWorld();
	if (!W) return;
	if (AOPMap* Map = AOPMap::Get(W))
	{
		Map->RegisterBreakable(this);
		bRegistered = true;
		if (bAnyRemoved) Map->OnBreakableChanged(this);
	}
	else
	{
		W->GetTimerManager().SetTimer(RegisterTimer, this, &AOPBreakable::TryRegister, 0.25f, false);
	}
}

void AOPBreakable::GoDormant()
{
	if (HasAuthority()) SetNetDormancy(DORM_DormantAll);
}

bool AOPBreakable::IsBlockSolid(int32 X, int32 Y, int32 Z) const
{
	if (!bGridReady || X < 0 || Y < 0 || Z < 0 || X >= Nx || Y >= Ny || Z >= Nz) return false;
	return !IsRemoved(Idx(X, Y, Z));
}

void AOPBreakable::MarkChanged()
{
	bRebuildPending = true;
	SetActorTickEnabled(true);
	if (UWorld* W = GetWorld())
	{
		if (AOPMap* Map = AOPMap::Get(W)) Map->OnBreakableChanged(this);
	}
}

void AOPBreakable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bRebuildPending) RebuildVisual();
	SetActorTickEnabled(false);
}

void AOPBreakable::ServerBreak(const FVector& Point, float Radius)
{
	if (!HasAuthority()) return;
	EnsureGrid();
	if (!bGridReady) return;
	const FVector LP = Point - GetActorLocation();
	const float R2 = Radius * Radius;
	TArray<int32> Now;

	// nearest solid block for the guaranteed hit
	int32 Nearest = INDEX_NONE; float NearestD2 = FLT_MAX;
	for (int32 Z = 0; Z < Nz; ++Z) for (int32 Y = 0; Y < Ny; ++Y) for (int32 X = 0; X < Nx; ++X)
	{
		const int32 I = Idx(X, Y, Z);
		if (IsRemoved(I)) continue;
		const float D2 = FVector::DistSquared(BlockCenterLocal(X, Y, Z), LP);
		if (D2 <= R2) { Now.Add(I); }
		else if (D2 < NearestD2) { NearestD2 = D2; Nearest = I; }
	}
	if (Now.Num() == 0)
	{
		if (Nearest == INDEX_NONE || NearestD2 > 35.f * 35.f) return;
		Now.Add(Nearest);
	}
	if (RemovalTime.Num() != Nx * Ny * Nz) RemovalTime.Init(0.0, Nx * Ny * Nz);
	const double T = ServerNow();
	for (int32 I : Now) { SetRemoved(I, true); RemovalTime[I] = T; }

	// support: flood fill from the bottom row through solid blocks
	TArray<uint8> Reached; Reached.Init(0, Nx * Ny * Nz);
	TArray<int32> Stack;
	for (int32 Y = 0; Y < Ny; ++Y) for (int32 X = 0; X < Nx; ++X)
	{
		const int32 I = Idx(X, Y, 0);
		if (!IsRemoved(I)) { Reached[I] = 1; Stack.Add(I); }
	}
	while (Stack.Num())
	{
		const int32 I = Stack.Pop(EAllowShrinking::No);
		const int32 X = I % Nx, Y = (I / Nx) % Ny, Z = I / (Nx * Ny);
		const int32 D[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
		for (const auto& d : D)
		{
			const int32 NX = X + d[0], NY = Y + d[1], NZ = Z + d[2];
			if (NX < 0 || NY < 0 || NZ < 0 || NX >= Nx || NY >= Ny || NZ >= Nz) continue;
			const int32 J = Idx(NX, NY, NZ);
			if (Reached[J] || IsRemoved(J)) continue;
			Reached[J] = 1; Stack.Add(J);
		}
	}
	for (int32 I = 0; I < Reached.Num(); ++I)
	{
		if (!Reached[I] && !IsRemoved(I)) { SetRemoved(I, true); RemovalTime[I] = T; Now.Add(I); }
	}

	bAnyRemoved = true;
	RemovedBits = Bits;
	SpawnDebris(Now);
	MarkChanged();
	FlushNetDormancy();
	ForceNetUpdate();
	if (UWorld* W = GetWorld()) W->GetTimerManager().SetTimer(DormantTimer, this, &AOPBreakable::GoDormant, 1.5f, false);
}

void AOPBreakable::ServerReset()
{
	if (!HasAuthority()) return;
	EnsureGrid();
	if (!bGridReady) return;
	if (!bAnyRemoved) return;
	for (uint32& W : Bits) W = 0u;
	RemovalTime.Reset();
	bAnyRemoved = false;
	RemovedBits = Bits;
	MarkChanged();
	FlushNetDormancy();
	ForceNetUpdate();
	if (UWorld* W = GetWorld()) W->GetTimerManager().SetTimer(DormantTimer, this, &AOPBreakable::GoDormant, 1.5f, false);
}

void AOPBreakable::OnRep_Removed()
{
	EnsureGrid();
	if (!bGridReady || RemovedBits.Num() != Bits.Num()) return;
	TArray<int32> NewlyRemoved;
	bool bChanged = false;
	for (int32 W = 0; W < Bits.Num(); ++W)
	{
		const uint32 Diff = Bits[W] ^ RemovedBits[W];
		if (!Diff) continue;
		bChanged = true;
		uint32 Added = RemovedBits[W] & ~Bits[W];
		while (Added) { const int32 b = FMath::CountTrailingZeros(Added); NewlyRemoved.Add(W * 32 + b); Added &= Added - 1; }
	}
	if (!bChanged) return;
	Bits = RemovedBits;
	bAnyRemoved = false;
	for (uint32 W : Bits) if (W) { bAnyRemoved = true; break; }
	if (NewlyRemoved.Num() && bVisualInit) SpawnDebris(NewlyRemoved);
	if (bVisualInit) MarkChanged();
}

void AOPBreakable::SpawnDebris(const TArray<int32>& RemovedNow) const
{
	UWorld* W = GetWorld();
	if (!W || W->GetNetMode() == NM_DedicatedServer || RemovedNow.Num() == 0) return;
	{
		// one break sound per event, at the centre of the removed blocks
		FVector Sum = FVector::ZeroVector;
		for (int32 I : RemovedNow) Sum += BlockCenterLocal(I % Nx, (I / Nx) % Ny, I / (Nx * Ny));
		OPPlaySound(this, EOPSound::Break, GetActorLocation() + Sum / (double)RemovedNow.Num());
	}
	{
		// bullet marks on removed blocks disappear; dust along the broken edge and chips in the wall material (inside the OPFx pools)
		FBox Bounds(ForceInit);
		for (int32 I : RemovedNow)
		{
			const FVector C = GetActorLocation() + BlockCenterLocal(I % Nx, (I / Nx) % Ny, I / (Nx * Ny));
			const FBox One(C - FVector(Block * 0.5f + 1.5f), C + FVector(Block * 0.5f + 1.5f));
			OPFx::RemoveMarksIn(W, One);
			Bounds += One;
		}
		const APlayerController* PC0 = W->GetFirstPlayerController();
		const FVector From = (PC0 && PC0->PlayerCameraManager) ? PC0->PlayerCameraManager->GetCameraLocation() : Bounds.GetCenter() - FVector(200, 0, 0);
		OPFx::WallBreak(W, Bounds.GetCenter(), Bounds.GetExtent(), From, EOPSurface::Wood, RemovedNow.Num());
	}
	UOPDebrisSubsystem* Sub = W->GetSubsystem<UOPDebrisSubsystem>();
	if (!Sub) return;
	const int32 Total = RemovedNow.Num();
	const int32 Per = Total <= 15 ? 4 : (Total <= 30 ? 2 : 1);
	const int32 Stride = FMath::Max(1, FMath::DivideAndRoundUp(Total * Per, 60));
	int32 Budget = 60;
	const FVector Loc = GetActorLocation();
	for (int32 k = 0; k < Total && Budget > 0; k += Stride)
	{
		const int32 I = RemovedNow[k];
		const int32 X = I % Nx, Y = (I / Nx) % Ny, Z = I / (Nx * Ny);
		const FVector C = Loc + BlockCenterLocal(X, Y, Z);
		const int32 Cnt = FMath::Min(Per, Budget);
		Sub->Burst(C, Loc, Cnt);
		Budget -= Cnt;
	}
}

void AOPBreakable::RebuildVisual()
{
	bRebuildPending = false;
	bVisualInit = true;
	if (!Mesh || !bGridReady) return;
	// greedy merge of solid blocks into boxes
	TArray<uint8> Used; Used.Init(0, Nx * Ny * Nz);
	TArray<FTransform> Boxes;
	const FVector Half = FVector(Size) * 0.5f;
	auto Free = [&](int32 X, int32 Y, int32 Z) { const int32 I = Idx(X, Y, Z); return !Used[I] && !IsRemoved(I); };
	for (int32 Z = 0; Z < Nz; ++Z) for (int32 Y = 0; Y < Ny; ++Y) for (int32 X = 0; X < Nx; ++X)
	{
		if (!Free(X, Y, Z)) continue;
		int32 DX = 1; while (X + DX < Nx && Free(X + DX, Y, Z)) ++DX;
		int32 DY = 1;
		for (; Y + DY < Ny; ++DY)
		{
			bool bOk = true; for (int32 i = 0; i < DX; ++i) if (!Free(X + i, Y + DY, Z)) { bOk = false; break; }
			if (!bOk) break;
		}
		int32 DZ = 1;
		for (; Z + DZ < Nz; ++DZ)
		{
			bool bOk = true;
			for (int32 j = 0; j < DY && bOk; ++j) for (int32 i = 0; i < DX; ++i) if (!Free(X + i, Y + j, Z + DZ)) { bOk = false; break; }
			if (!bOk) break;
		}
		for (int32 k = 0; k < DZ; ++k) for (int32 j = 0; j < DY; ++j) for (int32 i = 0; i < DX; ++i) Used[Idx(X + i, Y + j, Z + k)] = 1;
		const FVector Ext(DX * Block, DY * Block, DZ * Block);
		const FVector Center = FVector(X * Block, Y * Block, Z * Block) + Ext * 0.5f - Half;
		Boxes.Add(FTransform(FRotator::ZeroRotator, Center, Ext / 100.f));
	}
	Mesh->ClearInstances();
	if (Boxes.Num()) Mesh->AddInstances(Boxes, false, false, false);
	UpdateShell();
}

void AOPBreakable::MakeShell()
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OPOldBreak")) || FParse::Param(FCommandLine::Get(), TEXT("OPBoxBreak"));   // boxes with the drawn pattern (cost comparison)
	UWorld* W = GetWorld();
	if (bOld || !bGridReady || !W || W->GetNetMode() == NM_DedicatedServer) return;
	const FVector S(Size);
	const bool bAlongY = S.Y > S.X;
	const FString Nm = S.Z <= 100.5f ? FString(TEXT("SM_bk_k")) : FString::Printf(TEXT("SM_bk_w%d"), FMath::RoundToInt32(FMath::Max(S.X, S.Y) / 100.0));
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Kit/Meshes/%s.%s"), *Nm, *Nm), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* A = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kit/Materials/M_BreakShell.M_BreakShell"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kit/Materials/M_BreakShellCut.M_BreakShellCut"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInstanceDynamic* Core = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
	if (!SM || !A || !B || !Core) return;   // no model of this size: the boxes keep the drawn pattern
	ShellWhole = UMaterialInstanceDynamic::Create(A, this); ShellCut = UMaterialInstanceDynamic::Create(B, this);
	if (!ShellWhole || !ShellCut) return;
	for (UMaterialInstanceDynamic* D : { ShellWhole.Get(), ShellCut.Get() })
	{
		D->SetVectorParameterValue(TEXT("Center"), Core->K2_GetVectorParameterValue(TEXT("Center")));
		D->SetVectorParameterValue(TEXT("Half"), Core->K2_GetVectorParameterValue(TEXT("Half")));
		D->SetScalarParameterValue(TEXT("Variant"), Core->K2_GetScalarParameterValue(TEXT("Variant")));
	}
	ShellCut->SetVectorParameterValue(TEXT("Grid"), FLinearColor((float)Nx, (float)Ny, (float)Nz, 0.f));
	Core->SetScalarParameterValue(TEXT("Inset"), 3.f);   // the raw core stays under the boards of the model
	Shell = NewObject<UStaticMeshComponent>(this, TEXT("Shell"));
	Shell->SetStaticMesh(SM);
	Shell->SetMaterial(0, ShellWhole);
	Shell->SetMobility(EComponentMobility::Movable);
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->SetGenerateOverlapEvents(false);
	Shell->SetCanEverAffectNavigation(false);
	Shell->SetCastShadow(true);
	Shell->SetupAttachment(GetRootComponent());
	Shell->SetRelativeLocationAndRotation(FVector(0, 0, -S.Z * 0.5f), FRotator(0.f, bAlongY ? 90.f : 0.f, 0.f));
	Shell->RegisterComponent();
}

void AOPBreakable::UpdateShell()
{
	if (!Shell) return;
	Mesh->SetVisibility(bAnyRemoved);   // whole: only the model is drawn; the boxes keep the collision
	UMaterialInstanceDynamic* Want = bAnyRemoved ? ShellCut.Get() : ShellWhole.Get();
	if (bAnyRemoved)
	{
		const int32 TW = Nx * Ny, TH = Nz;
		if (!Occ)
		{
			Occ = UTexture2D::CreateTransient(TW, TH, PF_G8);
			if (!Occ) { Shell->SetVisibility(false); return; }
			Occ->SRGB = false; Occ->Filter = TF_Nearest; Occ->NeverStream = true; Occ->CompressionSettings = TC_Grayscale;
			Occ->UpdateResource();
			ShellCut->SetTextureParameterValue(TEXT("Occ"), Occ);
		}
		uint8* Data = new uint8[TW * TH];
		for (int32 I = 0; I < TW * TH; ++I) Data[I] = IsRemoved(I) ? 0 : 255;   // block index = x + Nx * (y + Ny * z): exactly the texel order
		FUpdateTextureRegion2D* Rg = new FUpdateTextureRegion2D(0, 0, 0, 0, TW, TH);
		Occ->UpdateTextureRegions(0, 1, Rg, TW, 1, Data, [](uint8* D, const FUpdateTextureRegion2D* R) { delete[] D; delete R; });
	}
	if (Shell->GetMaterial(0) != Want) { Shell->SetMaterial(0, Want); Shell->SetCastShadow(!bAnyRemoved); }
}

bool AOPBreakable::LineHit(const FVector& Start, const FVector& End, double Time, FVector& OutHit) const
{
	if (!bGridReady) return false;
	const FVector Half = FVector(Size) * 0.5f;
	const FVector O = Start - GetActorLocation();
	const FVector D = End - Start;
	double T0 = 0, T1 = 1;
	for (int32 a = 0; a < 3; ++a)
	{
		if (FMath::IsNearlyZero(D[a]))
		{
			if (O[a] < -Half[a] || O[a] > Half[a]) return false;
		}
		else
		{
			double A = (-Half[a] - O[a]) / D[a], B = (Half[a] - O[a]) / D[a];
			if (A > B) Swap(A, B);
			T0 = FMath::Max(T0, A); T1 = FMath::Min(T1, B);
			if (T0 > T1) return false;
		}
	}
	if (!bAnyRemoved && RemovalTime.Num() == 0)
	{
		OutHit = Start + D * T0;
		return true;
	}
	auto Solid = [&](int32 I) { return !IsRemoved(I) || (RemovalTime.IsValidIndex(I) && RemovalTime[I] > Time); };
	// 3D DDA in grid space
	const FVector P = O + D * T0 + Half;
	int32 C[3] = { FMath::Clamp(FMath::FloorToInt(P.X / Block), 0, Nx - 1), FMath::Clamp(FMath::FloorToInt(P.Y / Block), 0, Ny - 1), FMath::Clamp(FMath::FloorToInt(P.Z / Block), 0, Nz - 1) };
	const int32 N[3] = { Nx, Ny, Nz };
	int32 Step[3]; double TMax[3], TDelta[3];
	for (int32 a = 0; a < 3; ++a)
	{
		if (FMath::IsNearlyZero(D[a])) { Step[a] = 0; TMax[a] = DBL_MAX; TDelta[a] = DBL_MAX; continue; }
		Step[a] = D[a] > 0 ? 1 : -1;
		const double NextB = (C[a] + (Step[a] > 0 ? 1 : 0)) * (double)Block;
		TMax[a] = T0 + (NextB - P[a]) / D[a];
		TDelta[a] = Block / FMath::Abs(D[a]);
	}
	double T = T0;
	for (int32 It = 0; It < Nx + Ny + Nz + 3; ++It)
	{
		if (Solid(Idx(C[0], C[1], C[2]))) { OutHit = Start + D * T; return true; }
		int32 a = (TMax[0] < TMax[1]) ? (TMax[0] < TMax[2] ? 0 : 2) : (TMax[1] < TMax[2] ? 1 : 2);
		T = TMax[a];
		if (T > T1) return false;
		C[a] += Step[a];
		if (C[a] < 0 || C[a] >= N[a]) return false;
		TMax[a] += TDelta[a];
	}
	return false;
}

bool AOPBreakable::IsColumnOpen(const FVector& P) const
{
	if (!bGridReady) return true;
	const FVector Loc = GetActorLocation();
	const FVector Half = FVector(Size) * 0.5f;
	const float R = 35.f;
	// quick reject on the whole box
	if (P.X + R < Loc.X - Half.X || P.X - R > Loc.X + Half.X || P.Y + R < Loc.Y - Half.Y || P.Y - R > Loc.Y + Half.Y) return true;
	const float Base = Loc.Z - Half.Z; // floor under the wall: the walking band is measured from here, not from world zero
	if (Loc.Z + Half.Z <= Base + 45.f || Loc.Z - Half.Z >= Base + 180.f) return true;
	const FVector Org = Loc - Half; // world corner of block (0,0,0)
	const int32 X0 = FMath::Max(0, FMath::FloorToInt((P.X - R - Org.X) / Block)), X1 = FMath::Min(Nx - 1, FMath::FloorToInt((P.X + R - Org.X) / Block));
	const int32 Y0 = FMath::Max(0, FMath::FloorToInt((P.Y - R - Org.Y) / Block)), Y1 = FMath::Min(Ny - 1, FMath::FloorToInt((P.Y + R - Org.Y) / Block));
	for (int32 Z = 0; Z < Nz; ++Z)
	{
		const float ZMin = Org.Z + Z * Block, ZMax = ZMin + Block;
		if (ZMax <= Base + 45.f || ZMin >= Base + 180.f) continue;
		for (int32 Y = Y0; Y <= Y1; ++Y) for (int32 X = X0; X <= X1; ++X)
		{
			if (IsRemoved(Idx(X, Y, Z))) continue;
			const float MinX = Org.X + X * Block, MinY = Org.Y + Y * Block;
			const float CX = FMath::Clamp(P.X, MinX, MinX + Block), CY = FMath::Clamp(P.Y, MinY, MinY + Block);
			if (FMath::Square(CX - P.X) + FMath::Square(CY - P.Y) < R * R) return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------- debris

bool UOPDebrisSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	if (!W || !W->IsGameWorld() || W->GetNetMode() == NM_DedicatedServer) return false;
	return Super::ShouldCreateSubsystem(Outer);
}

void UOPDebrisSubsystem::EnsurePool()
{
	if (PoolISM) return;
	UWorld* W = GetWorld();
	if (!W) return;
	FActorSpawnParameters P; P.ObjectFlags |= RF_Transient;
	PoolActor = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	if (!PoolActor) return;
	USceneComponent* Root = NewObject<USceneComponent>(PoolActor, TEXT("Root"));
	PoolActor->SetRootComponent(Root);
	Root->RegisterComponent();
	PoolISM = NewObject<UInstancedStaticMeshComponent>(PoolActor, TEXT("Debris"));
	PoolISM->SetStaticMesh(OPCube());
	{ FOPPaintSpec S; S.Style = EOPPaint::Wood; S.C1 = FLinearColor(0.92f, 0.62f, 0.26f); S.C2 = FLinearColor(0.75f, 0.45f, 0.2f); S.Edge = 0.f; PoolISM->SetMaterial(0, OPPaint(PoolActor, S)); }
	PoolISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PoolISM->SetCastShadow(false);
	PoolISM->SetGenerateOverlapEvents(false);
	PoolISM->SetCanEverAffectNavigation(false);
	PoolISM->bDisableCollision = true;
	PoolISM->SetupAttachment(Root);
	PoolISM->RegisterComponent();
	Pieces.SetNum(MaxPieces);
	Xforms.Init(FTransform(FRotator::ZeroRotator, FVector(0, 0, -100000.0), FVector(0.001f)), MaxPieces);
	PoolISM->AddInstances(Xforms, false, true, false);
}

void UOPDebrisSubsystem::Burst(const FVector& WorldPos, const FVector& Origin, int32 Count)
{
	EnsurePool();
	if (!PoolISM) return;
	Count = FMath::FloorToInt(Count * OPDebrisScale() + FMath::FRand()); // Effects setting (cosmetic debris only)
	for (int32 n = 0; n < Count; ++n)
	{
		int32 Slot = INDEX_NONE;
		for (int32 k = 0; k < MaxPieces; ++k)
		{
			const int32 I = (Cursor + k) % MaxPieces;
			if (!Pieces[I].bLive) { Slot = I; break; }
		}
		if (Slot == INDEX_NONE) return; // hard cap
		Cursor = (Slot + 1) % MaxPieces;
		FPiece& Pc = Pieces[Slot];
		const FVector Dir = ((WorldPos - Origin).GetSafeNormal() + FMath::VRand() * 0.8f + FVector(0, 0, 0.5f)).GetSafeNormal();
		Pc.Pos = WorldPos + FMath::VRand() * 6.f;
		Pc.Vel = Dir * FMath::FRandRange(150.f, 500.f);
		Pc.Size = FMath::FRandRange(6.f, 12.f) / 100.f;
		Pc.Age = 0; Pc.Life = 1.2f; Pc.bLive = true;
		++Alive;
	}
}

void UOPDebrisSubsystem::WarmUp(const FVector& Where)
{
	EnsurePool();
	if (!PoolISM || Pieces.Num() == 0) return;
	FPiece& Pc = Pieces[0];
	Pc.Pos = Where; Pc.Vel = FVector::ZeroVector; Pc.Size = 0.1f; Pc.Age = 0; Pc.Life = 0.8f; Pc.bLive = true; ++Alive;
}

void UOPDebrisSubsystem::Tick(float DeltaTime)
{
	if (!PoolISM || Alive <= 0) return;
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	for (int32 I = 0; I < Pieces.Num(); ++I)
	{
		FPiece& Pc = Pieces[I];
		if (!Pc.bLive) continue;
		Pc.Age += Dt;
		if (Pc.Age >= Pc.Life)
		{
			Pc.bLive = false; --Alive;
			Xforms[I] = FTransform(FRotator::ZeroRotator, FVector(0, 0, -100000.0), FVector(0.001f));
			continue;
		}
		Pc.Vel.Z -= 980.f * Dt;
		Pc.Pos += Pc.Vel * Dt;
		if (Pc.Pos.Z <= 3.f) { Pc.Pos.Z = 3.f; Pc.Vel = FVector::ZeroVector; }
		const float Shrink = FMath::Clamp((Pc.Life - Pc.Age) / 0.5f, 0.f, 1.f);
		Xforms[I] = FTransform(FRotator(Pc.Age * 400.f, Pc.Age * 300.f + I * 37.f, 0.f), Pc.Pos, FVector(Pc.Size * Shrink));
	}
	Flush();
}

void UOPDebrisSubsystem::Flush()
{
	if (PoolISM) PoolISM->BatchUpdateInstancesTransforms(0, Xforms, true, true, true);
}
