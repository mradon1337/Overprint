#include "OPLanterns.h"
#include "OPMapEdit.h"
#include "OPWall.h"
#include "OPMap.h"
#include "OPMapRemap.h"
#include "OPCover.h"
#include "OPKit.h"
#include "OPVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	struct FLanItem { FName Piece; FVector Loc; float Yaw; float Scale; FName Paper; bool bShadow; bool bExtra; };   // bExtra: skipped on the lowest effects setting
	struct FCord { FVector A, B; float W = 0.011f; };
	struct FLayout { TArray<FLanItem> Items; TArray<FCord> Cords; TArray<FOPLampDesc> Lamps; };

	const FName PAmber(TEXT("PaperAmber")), POrange(TEXT("PaperOrange")), PCream(TEXT("PaperCream"));
	const FLinearColor LAmber(1.00f, 0.68f, 0.26f), LOrange(1.00f, 0.58f, 0.18f), LCream(1.00f, 0.78f, 0.45f);
	uint32 Hs(uint32 A, uint32 B = 0) { uint32 H = A * 73856093u ^ B * 19349663u; H ^= H >> 13; H *= 0x5bd1e995u; return H ^ (H >> 15); }

	struct FKeep { FVector Face, N; float HalfW, Z0, Z1; };
	TArray<FKeep> GKeep;

	/** Does a lantern-like blob (centre P, radius R, half height H) cover a kept painting, seen by someone in front of it: straight on or walking
	 *  along the wall (up to 45 degrees to either side), eye height, 6 m away. */
	bool Covers(AOPMap* Map, const FVector& P, float R, float H)
	{
		for (const FOPMapCam& Cam : Map->GetCams())          // the first thing a player sees: from the spawns nothing hides a sign, however far
			if (Cam.Name.ToString().StartsWith(TEXT("spawn")))
				for (const FKeep& K : GKeep)
				{
					const FVector Dv = P - Cam.Loc;
					const float Den = FVector::DotProduct(Dv, K.N), Num = FVector::DotProduct(K.Face - Cam.Loc, K.N);
					if (Num > -100.f || Den > -1.f || Num < -6000.f) continue;
					const float S = Num / Den; if (S < 1.f) continue;
					const FVector Hit = Cam.Loc + Dv * S;
					if (FMath::Abs(FVector::DotProduct(Hit - K.Face, FVector(-K.N.Y, K.N.X, 0.f))) > K.HalfW + R * S) continue;
					if (Hit.Z + H * S < K.Z0 || Hit.Z - H * S > K.Z1) continue;
					return true;
				}
		for (const FKeep& K : GKeep)
		{
			const float D = FVector::DotProduct(P - K.Face, K.N);
			if (D < -10.f || D > 450.f) continue;
			const FVector T(-K.N.Y, K.N.X, 0.f);
			const float U = FVector::DotProduct(P - K.Face, T);
			const FVector Front = K.Face + K.N * 100.f;
			const float Eye = Map->FloorZ(FMath::FloorToInt(Front.X / 100.f + AOPMap::GW * 0.5f), FMath::FloorToInt(Front.Y / 100.f + AOPMap::GH * 0.5f)) + 165.f;
			const float Qz = P.Z + (P.Z - Eye) * FMath::Max(D, 0.f) / (1000.f - D);
			if (Qz + H < K.Z0 || Qz - H > K.Z1) continue;
			const float Side = FMath::Clamp(D, 0.f, 260.f);   // tan 45 degrees
			if (U + Side + R < -K.HalfW || U - Side - R > K.HalfW) continue;
			return true;
		}
		return false;
	}

	struct FMaker
	{
		AOPMap* Map; FLayout& L;
		/** layout 1 cell coordinates (all hand-made tables), moved to the present layout */
		FVector W(float Cx, float Cy, float Z) const { return WN(OPMapRemap::X(Cx), OPMapRemap::Y(Cy), Z); }
		FVector WN(float Cx, float Cy, float Z) const   // cell coordinates (continuous) + height above that cell's floor
		{
			return FVector((Cx - AOPMap::GW * 0.5f) * 100.f, (Cy - AOPMap::GH * 0.5f) * 100.f, Map->FloorZ(FMath::FloorToInt(Cx), FMath::FloorToInt(Cy)) + Z);
		}
		/** The same for a point on a wall face: the east and the south face of a room fall into the wall cell, whose floor is 0. */
		FVector WF(float Cx, float Cy, float Z, const FVector& N) const
		{
			const FVector P = WN(Cx, Cy, 0.f), In = WN(Cx + N.X * 0.3f, Cy + N.Y * 0.3f, Z); return FVector(P.X, P.Y, In.Z);
		}
		void Item(const TCHAR* Piece, const FVector& P, float Yaw = 0.f, float Scale = 1.f, FName Paper = NAME_None, bool bExtra = false, bool bShadow = false)
		{
			// every hanging lantern of both sides goes through here: none of them in front of a mural or a direction sign
			const FString Nm(Piece);
			if ((Nm == TEXT("lan_round") || Nm == TEXT("lan_tall") || Nm == TEXT("lan_box") || Nm == TEXT("nb_box") || Nm == TEXT("nb_mini")) && Covers(Map, P - FVector(0, 0, 38.f * Scale), 28.f * Scale, 36.f * Scale)) return;
			if (Nm == TEXT("na_drape") && Covers(Map, P - FVector(0, 0, 80.f * Scale), 70.f * Scale, 80.f * Scale)) return;
			const auto Hung = [](const FName N) { return N == FName(TEXT("lan_round")) || N == FName(TEXT("lan_tall")) || N == FName(TEXT("lan_box")); };
			if (Hung(FName(Piece))) for (const FLanItem& I : L.Items) if (Hung(I.Piece) && FVector::DistSquared(I.Loc, P) < 9.f) return;   // two lanterns on one hook
			L.Items.Add({ FName(Piece), P, Yaw, Scale, Paper, bShadow, bExtra });
		}
		void Lamp(const FVector& P, const FLinearColor& C, float Power, float Radius) { L.Lamps.Add({ FVector3f(P), C * Power, Radius }); }
		/** A hanging lantern of kind 0 round, 1 tall, 2 box; P = hang point. */
		void Hang(const FVector& P, int32 Kind, float Scale, float Yaw)
		{
			static const TCHAR* const N[3] = { TEXT("lan_round"), TEXT("lan_tall"), TEXT("lan_box") };
			const int32 K = Kind % 3;
			Item(N[K], P, Yaw, Scale, K == 0 ? PAmber : (K == 1 ? POrange : PCream));
		}
		/** Would any lantern of this cord hang in front of a painting? */
		bool StringCovers(const FVector& A, const FVector& B, float Sag, float Step) const
		{
			const int32 N = FMath::Max(1, FMath::FloorToInt((B - A).Size() / Step));
			for (int32 i = 1; i <= N; ++i)
			{
				const float T = (i - 0.5f) / N;
				const FVector P = A + (B - A) * T - FVector(0, 0, Sag * 4.f * T * (1.f - T));
				if (Covers(Map, P - FVector(0, 0, 38.f), 28.f, 36.f)) return true;
			}
			return false;
		}
		/** A cord that would cover a painting takes another route instead of losing lanterns: hung higher or tighter, or both ends moved
		 *  along their walls. Ends that sit on a wall stay on a wall and below its top. */
		void Reroute(FVector& A, FVector& B, float& Sag, float Step) const
		{
			if (!StringCovers(A, B, Sag, Step)) return;
			const FVector D = (B - A).GetSafeNormal2D(), Side = FMath::Abs(D.X) > FMath::Abs(D.Y) ? FVector(0.f, 1.f, 0.f) : FVector(1.f, 0.f, 0.f);   // along the walls, so the ends stay on them
			auto Wall = [&](const FVector& P, int32& X, int32& Y) { return Map->WorldToCell(P, X, Y) && Map->GetCell(X, Y) == '#'; };
			auto Anchored = [&](const FVector& End, const FVector& Out, const FVector& New)
			{
				int32 X, Y, Nx, Ny, Ix, Iy;
				if (!Wall(End + Out * 60.f, X, Y)) return false;          // a post or a roof: its place is fixed
				if (!Wall(New + Out * 60.f, Nx, Ny) || Wall(New - Out * 10.f, Ix, Iy) || !Map->WorldToCell(New - Out * 10.f, Ix, Iy)) return false;
				return New.Z <= FMath::Max((float)End.Z, Map->FloorZ(Ix, Iy) + Map->BuildingHeightM(Nx, Ny) * 100.f - 20.f);
			};
			static const float Shift[9] = { 0.f, 100.f, -100.f, 200.f, -200.f, 300.f, -300.f, 400.f, -400.f };
			static const float Lift[7] = { 0.f, 50.f, 100.f, 150.f, 200.f, 260.f, 320.f };
			for (const float S : Shift) for (const float Z : Lift) for (int32 Tight = 0; Tight < 2; ++Tight)
			{
				const FVector Move = Side * S + FVector(0, 0, Z), A2 = A + Move, B2 = B + Move;
				const float Sag2 = Tight ? Sag * 0.4f : Sag;
				if (!Move.IsZero() && (!Anchored(A, -D, A2) || !Anchored(B, D, B2))) continue;
				if (StringCovers(A2, B2, Sag2, Step)) continue;
				A = A2; B = B2; Sag = Sag2; return;
			}
			UE_LOG(LogTemp, Display, TEXT("OPLANTERNS no free route for the string at (%.0f,%.0f)-(%.0f,%.0f)"), A.X, A.Y, B.X, B.Y);
		}
		/** Sagging cord from A to B with lanterns every Step cm and Lights baked lamps spread along it. */
		void String(FVector A, FVector B, float Sag, float Step, uint32 Seed, int32 NLight, float Power, float Radius)
		{
			Reroute(A, B, Sag, Step);
			const FVector D = B - A; const float Len = D.Size(); const int32 N = FMath::Max(1, FMath::FloorToInt(Len / Step));
			auto At = [&](float T) { return A + D * T - FVector(0, 0, Sag * 4.f * T * (1.f - T)); };
			const int32 NSeg = FMath::Max(2, N + 1);
			for (int32 i = 0; i < NSeg; ++i) L.Cords.Add({ At((float)i / NSeg), At((float)(i + 1) / NSeg) });
			for (int32 i = 1; i <= N; ++i)
			{
				const float T = (i - 0.5f) / N; const uint32 H = Hs(Seed, i);
				const int32 Kind = (H % 5 < 3) ? 0 : (H % 5 == 3 ? 1 : 2);
				// the cord is a chain of straight pieces: hang from the chord, not from the ideal curve
				const float S = T * NSeg; const int32 I0 = FMath::Min((int32)S, NSeg - 1); const FVector P = FMath::Lerp(At((float)I0 / NSeg), At((float)(I0 + 1) / NSeg), S - I0);
				Hang(P, Kind, 0.82f + (H >> 8 & 255) / 900.f, (float)(H % 360));
			}
			for (int32 i = 0; i < NLight; ++i)
			{
				const float T = (i + 0.5f) / NLight;
				Lamp(At(T) - FVector(0, 0, 50.f), Hs(Seed, 40 + i) % 3 ? LAmber : LOrange, Power, Radius);
			}
		}
		/** Wall bracket with a lantern. Face = point on the wall, N = out of the wall. */
		/** Slides a wall-hung thing sideways along its wall to the nearest spot that covers no painting (so it lights the painting from the side). */
		bool Beside(FVector& Face, const FVector& N, float Out, float Drop, float R, float H) const
		{
			auto At = [&](const FVector& F) { return F + N * Out - FVector(0, 0, Drop); };
			if (!Covers(Map, At(Face), R, H)) return true;
			const FVector T(-N.Y, N.X, 0.f);
			auto Cell = [&](const FVector& Q) { return FIntPoint(FMath::FloorToInt(Q.X / 100.f + AOPMap::GW * 0.5f), FMath::FloorToInt(Q.Y / 100.f + AOPMap::GH * 0.5f)); };
			const FIntPoint F0 = Cell(Face + N * 50.f);
			for (int32 i = 1; i <= 16; ++i) for (int32 s = -1; s <= 1; s += 2)
			{
				const FVector F = Face + T * (25.f * i * s);
				const FIntPoint In = Cell(F + N * 50.f), Back = Cell(F - N * 50.f);
				if (Map->GetCell(Back.X, Back.Y) != '#' || Map->GetCell(In.X, In.Y) == '#' || Map->FloorZ(In.X, In.Y) != Map->FloorZ(F0.X, F0.Y)) continue;
				if (!Covers(Map, At(F), R, H)) { Face = F; return true; }
			}
			return false;
		}
		/** Is there still a wall behind this face (layout 2 opened some of the walls the tables were written for). */
		bool OnWall(const FVector& Face, const FVector& N) const { int32 X, Y; Map->WorldToCell(Face - N * 30.f, X, Y); const char C = Map->GetCell(X, Y); return C == '#' || C == 'w'; }
		/** The bracket with its lantern takes a clear place on the wall (or none). */
		bool ClaimBracket(FVector& Face, const FVector& N) const
		{
			if (!OnWall(Face, N)) return false;
			const FVector T(FMath::Abs(N.Y), FMath::Abs(N.X), 0.f);
			FBox W(ForceInit); W += Face - T * 30.f - FVector(0, 0, 78.f); W += Face + T * 30.f + N * 78.f + FVector(0, 0, 14.f);
			FVector Move; float Sz; if (!OPWall::Claim(TEXT("lan_bracket"), W, N, Move, Sz)) return false;
			Face += Move;
			return !Covers(Map, Face + N * 49.f - FVector(0, 0, 38.f), 28.f, 36.f);   // moved in front of a sign: no bracket without its lantern
		}
		bool ClaimBanner(FVector& Face, const FVector& N) const
		{
			if (!OnWall(Face, N)) return false;
			const FOPKitPiece* Bk = FOPKit::Find(TEXT("banner_fest")); if (!Bk) return true;
			const float Yw = FMath::RadiansToDegrees(FMath::Atan2(-N.X, N.Y));
			const FBox W = FBox(Bk->BMin, Bk->BMax).TransformBy(FTransform(FRotator(0.f, Yw, 0.f), Face + N * 9.f));
			FVector Move; float Sz; if (!OPWall::Claim(TEXT("banner_fest"), W, N, Move, Sz)) return false;
			Face += Move;
			return !Covers(Map, Face + N * 9.f - FVector(0, 0, 90.f), 45.f, 95.f);
		}
		void Bracket(const FVector& Face0, const FVector& N, int32 Kind, float Power = 2.4f)
		{ FVector Face = Face0; if (!Beside(Face, N, 49.f, 38.f, 30.f, 40.f)) return;
		  if (FParse::Param(FCommandLine::Get(), TEXT("OPFacadeDump"))) UE_LOG(LogTemp, Display, TEXT("OPFD B %.0f %.0f %.0f %.0f %.0f"), Face.X, Face.Y, Face.Z, N.X, N.Y);
			if (!ClaimBracket(Face, N)) return;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-N.X, N.Y));   // local +Y = out of the wall
			Item(TEXT("lan_bracket"), Face, Yaw);
			Hang(Face + N * 49.f + FVector(0, 0, 0.f), Kind, 1.f, Yaw);
			Lamp(Face + N * 62.f - FVector(0, 0, 40.f), Kind % 3 == 2 ? LCream : LAmber, Power, 6.5f);
		}
		void Banner(const FVector& Face0, const FVector& N, bool bWarm)
		{ FVector Face = Face0; if (!Beside(Face, N, 9.f, 90.f, 45.f, 95.f)) return;
		  if (FParse::Param(FCommandLine::Get(), TEXT("OPFacadeDump"))) UE_LOG(LogTemp, Display, TEXT("OPFD A %.0f %.0f %.0f %.0f %.0f"), Face.X, Face.Y, Face.Z, N.X, N.Y);
			if (!ClaimBanner(Face, N)) return;
			Item(TEXT("banner_fest"), Face + N * 9.f, FMath::RadiansToDegrees(FMath::Atan2(-N.X, N.Y)), 1.f, bWarm ? FName(TEXT("BannerWarm")) : FName(TEXT("Banner")));
		}
		void Candles(const FVector& P, float Yaw)
		{
			// flat floor under the whole plate (never on a ramp, a step or a ledge) and something solid beside it; else the nearest such place along the wall
			auto Good = [&](const FVector& Q)
			{
				int32 X, Y; if (!OPLanterns::HasSupport(Map, Q) || !Map->WorldToCell(Q, X, Y)) return false;
				const bool bOnCrate = Q.Z - Map->FloorZ(X, Y) > 30.f; if (bOnCrate) return true;
				const float Z = Map->FloorZ(X, Y); if (FMath::Abs(Z - Q.Z) > 1.f) return false;
				bool bWall = false;
				for (int32 i = 0; i < 8; ++i)
				{
					int32 Nx, Ny; if (!Map->WorldToCell(Q + FRotator(0.f, i * 45.f, 0.f).Vector() * 45.f, Nx, Ny)) return false;
					const char C = Map->GetCell(Nx, Ny);
					if (C == '#' || C == 'w' || C == 'c' || C == 'C' || C == 'k') { bWall = true; continue; }
					if (Map->IsRampCell(Nx, Ny) || FMath::Abs(Map->FloorZ(Nx, Ny) - Z) > 1.f) return false;
				}
				return bWall && !Map->IsRampCell(X, Y);
			};
			static const float Off[9] = { 0.f, 60.f, -60.f, 120.f, -120.f, 180.f, -180.f, 240.f, -240.f };
			for (const float O : Off) for (int32 Ax = 0; Ax < (O == 0.f ? 1 : 2); ++Ax)
			{
				const FVector Q = P + (Ax ? FVector(0, O, 0) : FVector(O, 0, 0));
				if (!Good(Q)) continue;
				Item(TEXT("candles"), Q + FVector(0.f, 0.f, 0.6f), Yaw, 1.f, NAME_None, true);   // not in the plane of the kerb
				Lamp(Q + FVector(0, 0, 45.f), LOrange, 0.55f, 2.6f);
				return;
			}
		}
	};

	// hand-made areas, in cells: courtyard A and the lane towards it
	bool InCourt(float X, float Y) { return X >= 52.f && X < 64.f && Y >= 12.f && Y < 25.f; }
	bool InLane(float X, float Y) { return X >= 18.f && X < 45.f && Y >= 14.f && Y < 26.f; }

	void Courtyard(FMaker& M)
	{
		const FVector PX(1, 0, 0), MX(-1, 0, 0), PY(0, 1, 0), MY(0, -1, 0);
		// two long strings across the yard and two short ones: a canopy of light over the site entrance, dark corners in between stay readable by the moon
		M.String(M.W(54.0f, 12.05f, 480.f), M.W(54.6f, 24.95f, 470.f), 75.f, 165.f, 11, 3, 1.5f, 6.f);
		M.String(M.W(61.2f, 12.05f, 595.f), M.W(60.4f, 24.95f, 610.f), 50.f, 165.f, 12, 3, 1.5f, 6.f);
		M.String(M.W(52.05f, 14.2f, 430.f), M.W(57.4f, 18.4f, 460.f), 45.f, 150.f, 13, 1, 1.3f, 5.5f);
		M.String(M.W(57.6f, 18.6f, 460.f), M.W(62.95f, 23.4f, 420.f), 45.f, 150.f, 14, 1, 1.3f, 5.5f);
		// wall lanterns
		M.Bracket(M.W(52.0f, 14.6f, 285.f), PX, 0);
		M.Bracket(M.W(52.0f, 17.9f, 285.f), PX, 1);
		M.Bracket(M.W(63.0f, 17.8f, 290.f), MX, 2);
		M.Bracket(M.W(63.0f, 21.0f, 290.f), MX, 0);
		M.Bracket(M.W(54.9f, 25.0f, 285.f), MY, 0);
		M.Bracket(M.W(58.1f, 25.0f, 290.f), MY, 1, 1.8f);
		M.Bracket(M.W(54.6f, 12.0f, 285.f), PY, 2);
		M.Bracket(M.W(60.2f, 12.0f, 285.f), PY, 0);
		// banners high on the plain walls
		M.Banner(M.W(56.4f, 12.0f, 500.f), PY, false);
		M.Banner(M.W(58.4f, 12.0f, 500.f), PY, true);
		M.Banner(M.W(52.0f, 16.4f, 470.f), PX, true);
		M.Banner(M.W(63.0f, 20.9f, 460.f), MX, false);
		// floor candles hugging the walls (never in the walking line)
		M.Candles(M.W(52.18f, 13.4f, 0.f), 90.f);
		M.Candles(M.W(52.18f, 18.7f, 0.f), 80.f);
		M.Candles(M.W(62.82f, 15.3f, 0.f), 95.f);
		M.Candles(M.W(62.82f, 23.6f, 0.f), 88.f);
		M.Candles(M.W(57.7f, 24.8f, 0.f), 4.f);
		M.Candles(M.W(53.2f, 24.8f, 0.f), -6.f);
		// festival posts in the corners, arm towards the yard
		M.Item(TEXT("lan_post"), M.W(52.2f, 12.35f, 0.f), -90.f, 1.f, NAME_None, false, true); M.Hang(M.W(52.65f, 12.35f, 300.f), 1, 0.9f, 0.f);
		M.Item(TEXT("lan_post"), M.W(62.75f, 12.35f, 0.f), 90.f, 1.f, NAME_None, false, true); M.Hang(M.W(62.30f, 12.35f, 300.f), 0, 0.9f, 0.f);
		M.Lamp(M.W(52.8f, 12.6f, 245.f), LOrange, 1.2f, 4.5f); M.Lamp(M.W(62.2f, 12.6f, 245.f), LAmber, 1.2f, 4.5f);
		// the crates: cloths, seals and a small garland, so no two stacks look the same (all inside the crate's own footprint)
		M.Item(TEXT("crate_cloth"), M.W(55.5f, 22.5f, 0.f), 0.f, 1.f, TEXT("Banner"));
		M.Item(TEXT("crate_seal"), M.W(56.5f, 22.5f, 0.f), 0.f);
		M.Item(TEXT("crate_cloth"), M.W(60.5f, 20.5f, 0.f), 90.f, 1.f, TEXT("BannerWarm"));
		M.Item(TEXT("crate_seal"), M.W(54.5f, 14.5f, 0.f), 90.f);
		M.Item(TEXT("crate_seal"), M.W(57.5f, 15.5f, 100.f), 90.f);
		M.Item(TEXT("crate_cloth"), M.W(57.5f, 16.5f, 100.f), 0.f, 1.f, TEXT("FabricSand"));
		M.Item(TEXT("crate_seal"), M.W(52.5f, 20.5f, 0.f), 90.f);
	}

	void Lane(FMaker& M)
	{
		const FVector PY(0, 1, 0), MY(0, -1, 0);
		// strings across the lane, spaced so that pools of light alternate with darker stretches
		auto Wall = [&](int32 X, int32 Y) { return M.Map->GetCell(X, Y) == '#'; };
		int32 i = 0; const int32 Ym = (int32)OPMapRemap::Y(20.f);
		const float XEnd = OPMapRemap::X(43.f);
		for (float X = 20.5f; X < XEnd; X += 4.6f, ++i)
		{
			const int32 Cx = (int32)X; int32 Y0 = Ym, Y1 = Ym;
			while (Y0 > 8 && !Wall(Cx, Y0 - 1)) --Y0;
			while (Y1 < Ym + 14 && !Wall(Cx, Y1 + 1)) ++Y1;
			const FVector A = M.WN(X, (float)Y0 + 0.05f, 0.f), B = M.WN(X + ((i & 1) ? 1.2f : -1.2f), (float)Y1 + 0.95f, 0.f);
			const float Fz = M.WN(X, (float)Ym, 0.f).Z;
			M.String(FVector(A.X, A.Y, Fz + 455.f), FVector(B.X, B.Y, Fz + 440.f), 65.f, 170.f, 100 + i, 2, 1.4f, 6.f);
			// a bracket at alternating sides between the strings
			const float Bx = X + 2.3f; if (Bx > XEnd) continue;
			int32 By0 = Ym, By1 = Ym; const int32 Bc = (int32)Bx;
			while (By0 > 8 && !Wall(Bc, By0 - 1)) --By0;
			while (By1 < Ym + 14 && !Wall(Bc, By1 + 1)) ++By1;
			const bool bNorth = (i & 1) != 0;
			const FVector Face = M.WN(Bx, bNorth ? (float)By0 : (float)By1 + 1.f, 0.f); const FVector Fz3(Face.X, Face.Y, Fz);
			M.Bracket(Fz3 + FVector(0, 0, 285.f), bNorth ? PY : MY, i);
			M.Candles(Fz3 + (bNorth ? PY : MY) * 18.f + FVector(70.f, 0, 0), bNorth ? 3.f : 183.f);
			M.Banner(Fz3 + FVector(-90.f, 0, 500.f), bNorth ? PY : MY, (i % 3) == 1);
		}
	}

#include "OPLanterns_A.inc"
#include "OPLanterns_B.inc"
#include "OPLanterns_2.inc"

	/** Cells composed by hand in the tables. Columns and rows added in layout 2 are not: the general rules light them. */
	bool ByHand(const AOPMap* Map, int32 X, int32 Y)
	{
		static const FName New[] = { TEXT("schodki"), TEXT("przesmyk"), TEXT("warsztat"), TEXT("taras") };
		const FName Ar = AOPMap::AreaKeyById(Map->AreaId(X, Y)); for (const FName& N : New) if (Ar == N) return true;   // Hand2
		int32 Ox, Oy; if (!OPMapRemap::OldCell(X, Y, Ox, Oy)) return false;
		const float Cx = Ox + 0.5f, Cy = Oy + 0.5f;
		return InCourt(Cx, Cy) || InLane(Cx, Cy) || InHandA(Cx, Cy) || InHandB(Cx, Cy);
	}

	void Rules(FMaker& M)
	{
		AOPMap* Map = M.Map;
		auto Wall = [&](int32 x, int32 y) { return Map->GetCell(x, y) == '#'; };
		auto Open = [&](int32 x, int32 y) { const char C = Map->GetCell(x, y); return C == '.' || C == 'A' || C == 'B' || C == 'T' || C == 'D'; };
		TArray<FVector> Used;
		auto Far = [&](const FVector& P, float D) { for (const FVector& U : Used) if (FVector::Dist2D(U, P) < D) return false; return true; };
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			if (!Open(x, y) || ByHand(Map, x, y)) continue;
			const FVector C = Map->CellCenter(x, y);
			if (!Far(C, 560.f)) continue;
			for (int32 Ax = 0; Ax < 2; ++Ax)
			{
				const int32 dx = Ax == 0 ? 1 : 0, dy = Ax == 1 ? 1 : 0;
				int32 a = 1, b = 1;
				while (a < 11 && !Wall(x - dx * a, y - dy * a)) ++a;
				while (b < 11 && !Wall(x + dx * b, y + dy * b)) ++b;
				if (a >= 11 || b >= 11 || a + b - 1 < 2 || a + b - 1 > 11) continue;
				const FVector D(dx, dy, 0);
				M.String(C - D * (a * 100.f - 52.f) + FVector(0, 0, 440.f), C + D * (b * 100.f - 52.f) + FVector(0, 0, 440.f), 55.f, 175.f, Hs(x, y), 1 + (a + b > 7 ? 1 : 0), 1.7f, 6.5f);
				Used.Add(C);
				break;
			}
		}
		for (int32 y = 2; y < AOPMap::GH - 2; ++y) for (int32 x = 2; x < AOPMap::GW - 2; ++x)
		{
			if (!Open(x, y) || ByHand(Map, x, y)) continue;
			const FVector C = Map->CellCenter(x, y);
			if (!Far(C, 600.f)) continue;
			static const int32 D4[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
			for (auto& d : D4)
				if (Wall(x + d[0], y + d[1]))
				{
					M.Bracket(C + FVector(d[0] * 50.f, d[1] * 50.f, 285.f), FVector(-d[0], -d[1], 0.f), Hs(x, y) % 3, 2.7f);
					Used.Add(C); break;
				}
		}
	}

	/** Every cord ends on something: its free ends are carried on to the wall in front of them, to a pole on the roof edge when the wall is
	 *  lower, or to the end of another cord. The lanterns already hung keep their places. */
	void AnchorCords(FMaker& M)
	{
		AOPMap* Map = M.Map; TArray<FCord>& Cs = M.L.Cords; const int32 N0 = Cs.Num();
		TSet<int32> Cut; for (const FOPMapSlot& K : Map->GetSlots()) if (K.Kind == TEXT("cut")) { int32 X, Y; if (Map->WorldToCell(K.Loc, X, Y)) Cut.Add(Y * AOPMap::GW + X); }
		struct FEnd { FVector P, Out; bool bDone; }; TArray<FEnd> Ends;
		for (int32 i = 0; i < N0; ++i) for (int32 e = 0; e < 2; ++e)
		{
			const FVector P = e ? Cs[i].B : Cs[i].A, Q = e ? Cs[i].A : Cs[i].B;
			FVector Out = (P - Q).GetSafeNormal2D(); if (Out.IsNearlyZero() || FMath::Abs(P.Z - Q.Z) > (P - Q).Size2D() * 1.5f) continue;   // a hanger, not a cord
			bool bJoined = false;
			for (int32 k = 0; k < N0 && !bJoined; ++k) if (k != i) bJoined = FVector::DistSquared(Cs[k].A, P) < 25.f || FVector::DistSquared(Cs[k].B, P) < 25.f || FVector::DistSquared(FMath::ClosestPointOnSegment(P, Cs[k].A, Cs[k].B), P) < 9.f;
			for (const FLanItem& I : M.L.Items) if (!bJoined && !I.Piece.ToString().StartsWith(TEXT("lan_b")) && !I.Piece.ToString().StartsWith(TEXT("lan_r")) && !I.Piece.ToString().StartsWith(TEXT("lan_t")) && FVector::Dist2D(I.Loc, P) < 30.f && P.Z >= I.Loc.Z - 5.f && P.Z - I.Loc.Z < 420.f) bJoined = true;   // on a post
			if (!bJoined) Ends.Add({ P, Out, false });
		}
		auto TopOf = [&](int32 X, int32 Y) -> float
		{
			const int32 H = Map->BuildingHeightM(X, Y); if (H <= 0) return 1.e6f;   // inside a block: the house in front is hit first
			float Z = -1.e6f;
			for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) }) if (Map->GetCell(X + D.X, Y + D.Y) != '#') Z = FMath::Max(Z, Map->FloorZ(X + D.X, Y + D.Y));
			return Z < -1.e5f ? 1.e6f : Z + H * 100.f;
		};
		int32 NWall = 0, NPole = 0, NTied = 0, NOpen = 0;
		auto Reach = [&](FEnd& E, const FVector& Out, float Max) -> bool
		{
			for (float T = 0.f; T <= Max; T += 5.f)
			{
				int32 X, Y; if (!Map->WorldToCell(E.P + Out * T, X, Y)) return false;
				if (Map->GetCell(X, Y) != '#') continue;
				const float Top = TopOf(X, Y); if (E.P.Z - Top > 320.f) return false;
				const float In = Cut.Contains(Y * AOPMap::GW + X) ? 60.f : 6.f;
				if (Top - 15.f >= E.P.Z)
				{
					if (T + In > 3.f) Cs.Add({ E.P, E.P + Out * (T + In) + FVector(0, 0, FMath::Min(T * 0.06f, Top - 15.f - E.P.Z)) });
					++NWall; return true;
				}
				const FVector Foot = E.P + Out * (T + 24.f);   // a pole standing behind the eaves
				Cs.Add({ E.P, FVector(Foot.X, Foot.Y, E.P.Z + 4.f) });
				Cs.Add({ FVector(Foot.X, Foot.Y, Top - 40.f), FVector(Foot.X, Foot.Y, E.P.Z + 14.f), 0.07f });
				++NPole; return true;
			}
			return false;
		};
		for (FEnd& E : Ends) if (Reach(E, E.Out, 60.f)) E.bDone = true;
		for (int32 i = 0; i < Ends.Num(); ++i)
		{
			if (Ends[i].bDone) continue;
			int32 Best = -1; float D = 260.f;
			for (int32 k = 0; k < Ends.Num(); ++k) if (k != i && !Ends[k].bDone && FVector::Dist(Ends[k].P, Ends[i].P) < D && FVector::DotProduct(Ends[k].Out, Ends[i].Out) < 0.f) { D = FVector::Dist(Ends[k].P, Ends[i].P); Best = k; }
			if (Best >= 0) { Cs.Add({ Ends[i].P, Ends[Best].P }); Ends[i].bDone = Ends[Best].bDone = true; NTied += 2; continue; }
			if (Reach(Ends[i], Ends[i].Out, 700.f)) { Ends[i].bDone = true; continue; }
			for (int32 a = 1; a < 8 && !Ends[i].bDone; ++a) if (Reach(Ends[i], Ends[i].Out.RotateAngleAxis((a & 1 ? 1.f : -1.f) * ((a + 1) / 2) * 22.5f, FVector::UpVector), 500.f)) Ends[i].bDone = true;
			if (!Ends[i].bDone) { ++NOpen; UE_LOG(LogTemp, Display, TEXT("OPLANTERNS cord end without a support at %.0f %.0f %.0f"), Ends[i].P.X, Ends[i].P.Y, Ends[i].P.Z); }
		}
		UE_LOG(LogTemp, Display, TEXT("OPLANTERNS cord ends: %d on walls, %d on roof poles, %d tied together, %d without support"), NWall, NPole, NTied, NOpen);
	}

	void MakeLayout(AOPMap* Map, FLayout& L)
	{
		if (!Map) return;
		FMaker M{ Map, L };
		// every site sign and arrow of the wall registry: no lantern, banner or bracket in front of it
		OPWall::ForEachSign([](const FVector& Face, const FVector& N, float HalfW, float Z0, float Z1) { OPLanterns::KeepClear(Face, N, HalfW, Z0, Z1); });
		Courtyard(M); Lane(M); HandA(M); HandB(M); Hand2(M); Rules(M);
		// the cellar yard was dark: two warm wall lanterns
		M.Bracket(M.W(24.0f, 36.0f, 290.f), FVector(1, 0, 0), 0, 2.8f);
		M.Bracket(M.W(28.6f, 40.0f, 290.f), FVector(0, -1, 0), 1, 2.8f);
		// the ramp lane between the cellar yard and the square had one lantern on its south side only: the north side gets its own light
		M.Bracket(M.WF(41.0f, 48.0f, 285.f, FVector(0, 1, 0)), FVector(0, 1, 0), 0, 2.8f);
		M.Bracket(M.WF(48.4f, 48.0f, 285.f, FVector(0, 1, 0)), FVector(0, 1, 0), 2, 2.8f);
		// lane crates get cloths and seals too (inside their own footprint), so the cover reads as goods of the festival, not as identical blocks
		for (const FOPMapSlot& S : Map->GetSlots())
		{
			if (!(S.Kind == TEXT("prop") && (S.Tag == TEXT("crate") || S.Tag == TEXT("crate2")))) continue;
			const float Cx = S.Loc.X / 100.f + AOPMap::GW * 0.5f, Cy = S.Loc.Y / 100.f + AOPMap::GH * 0.5f;
			{ int32 Ox, Oy; OPMapRemap::OldCell((int32)Cx, (int32)Cy, Ox, Oy); if (InCourt(Ox + 0.5f, Oy + 0.5f)) continue; }
			const uint32 H = Hs((uint32)Cx, (uint32)Cy);
			const FVector At = S.Loc + FVector(0, 0, S.Tag == TEXT("crate2") ? 100.f : 0.f);
			if (H % 3 == 0) M.Item(TEXT("crate_cloth"), At, (H & 8) ? 90.f : 0.f, 1.f, (H & 16) ? FName(TEXT("Banner")) : FName(TEXT("BannerWarm")));
			else if (H % 3 == 1) M.Item(TEXT("crate_seal"), At, (H & 8) ? 90.f : 0.f);
		}
		// cloths and seals belong to plain crates only; the other cover models have their own decoration
		L.Items.RemoveAll([&](const FLanItem& I) { return (I.Piece == FName(TEXT("crate_cloth")) || I.Piece == FName(TEXT("crate_seal"))) && !OPCover::IsPlainCrate(Map, I.Loc); });
		// every market stall carries its own lanterns (modelled in the piece): light under the canopy
		for (const FOPMapSlot& S : Map->GetSlots())
			if (S.Kind == TEXT("prop") && S.Tag == TEXT("stall"))
			{
				M.Lamp(S.Loc + FVector(0, 0, 180.f), LAmber, 1.1f, 4.2f);
			}
		AnchorCords(M);
	}
}

namespace
{
	FLayout GLayout; const AOPMap* GLayoutFor = nullptr;
	/** The layout is made once per dressing: brackets and banners claim their wall places only once, and the lamps follow them. */
	const FLayout& Layout(AOPMap* Map)
	{
		if (GLayoutFor != Map) { GLayout = FLayout(); MakeLayout(Map, GLayout); GLayoutFor = Map; }
		return GLayout;
	}
}

namespace OPLanterns
{
	bool HasSupport(const AOPMap* Map, const FVector& P)
	{
		int32 X, Y; if (!Map->WorldToCell(P, X, Y)) return false;
		auto Solid = [&](int32 Cx, int32 Cy) { const char C = Map->GetCell(Cx, Cy); return C == '#' || C == 'w' || C == 'c' || C == 'C' || C == 'k'; };
		if (Solid(X, Y)) return Map->GetCell(X, Y) != '#' && P.Z - Map->FloorZ(X, Y) > 30.f;   // on a crate
		const float Fz = Map->FloorZ(X, Y);
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector Q = P + FRotator(0.f, i * 45.f, 0.f).Vector() * 45.f;
			int32 Qx, Qy; if (!Map->WorldToCell(Q, Qx, Qy)) continue;
			if (Solid(Qx, Qy) || FMath::Abs(Map->FloorZ(Qx, Qy) - Fz) > 60.f) return true;
		}
		return false;
	}

	void ResetKeepClear() { GKeep.Reset(); GLayoutFor = nullptr; }
	void KeepClear(const FVector& Face, const FVector& N, float HalfW, float Z0, float Z1) { GKeep.Add({ Face, N, HalfW, Z0, Z1 }); }

	void Lamps(AOPMap* Map, TArray<FOPLampDesc>& Out)
	{
		Out = Layout(Map).Lamps;
	}

	bool GlowOf(FName Piece, const FTransform& T, TArray<FOPLanternGlow>& Out)
	{
		static const FLinearColor Am(1.f, 0.50f, 0.15f), Or(1.f, 0.38f, 0.09f), Cr(1.f, 0.70f, 0.38f);
		struct FKind { FName Piece; float Drop, Radius; const FLinearColor* Col; };
		static const FKind Kinds[] = { { TEXT("lan_round"), 29.f, 23.f, &Am }, { TEXT("lan_tall"), 39.f, 21.f, &Or }, { TEXT("lan_box"), 37.f, 19.f, &Cr }, { TEXT("nb_box"), 38.f, 20.f, &Cr },
			{ TEXT("nb_mini"), 42.f, 11.f, &Cr }, { TEXT("na_great_lantern"), 143.f, 105.f, &Am }, { TEXT("nb_fish"), 130.f, 62.f, &Or } };
		const float Sc = (float)T.GetScale3D().GetAbsMax();
		for (const FKind& K : Kinds) if (Piece == K.Piece) { Out.Add({ T.TransformPosition(FVector(0, 0, -K.Drop)), K.Radius * Sc, *K.Col }); return true; }
		static const FName Wheel(TEXT("nb_wheel")); if (Piece != Wheel) return false;
		Out.Add({ T.TransformPosition(FVector(0, 0, -330.0)), 50.f * Sc, Cr });   // sixteen lanterns on the ring and the big one in the middle
		for (int32 k = 0; k < 16; ++k) { const float A = 2.f * PI * k / 16.f; Out.Add({ T.TransformPosition(FVector(FMath::Cos(A) * 210.f, FMath::Sin(A) * 210.f, (k & 1) ? -338.f : -323.f)), 17.f * Sc, Cr }); }
		return true;
	}

	void Glows(AOPMap* Map, TArray<FOPLanternGlow>& Out)
	{
		if (OPMapEdit::EditedGlows(Out)) return;   // lanterns moved, removed or added by the player
		for (const FLanItem& I : Layout(Map).Items) GlowOf(I.Piece, FTransform(FRotator(0.f, I.Yaw, 0.f), I.Loc, FVector(I.Scale)), Out);
	}

	void Build(AActor* Owner, USceneComponent* Root, AOPMap* Map)
	{
		if (!Owner || !Map) return;
		const FLayout& L = Layout(Map);
		const bool bExtras = OPLookLevel() >= 1;
		FOPKitPlacer P(Owner, Root, false), PShadow(Owner, Root, true);
		P.EditLayer = PShadow.EditLayer = OPMapEdit::LLantern;
		P.ChunkCm = PShadow.ChunkCm = 1000.f;   // groups behind walls are skipped as a whole, so small groups are cheaper than one per type for the whole map
		for (const FLanItem& I : L.Items)
		{
			if (I.bExtra && !bExtras) continue;
			if (FParse::Param(FCommandLine::Get(), TEXT("OPWallDump"))) UE_LOG(LogTemp, Display, TEXT("OPWALLALL %s item n-1 %.0f %.0f %.0f %.0f %.0f %.0f"), *I.Piece.ToString(), I.Loc.X - 30.f, I.Loc.Y - 30.f, I.Loc.Z - 30.f, I.Loc.X + 30.f, I.Loc.Y + 30.f, I.Loc.Z + 30.f);
			(I.bShadow ? PShadow : P).Add(I.Piece, FTransform(FRotator(0.f, I.Yaw, 0.f), I.Loc, FVector(I.Piece == FName(TEXT("crate_cloth")) ? I.Scale * 1.006f : I.Scale)), FLinearColor::White, I.Paper);   // two crates side by side: the cloth must not lie in the plane of the other crate
		}
		P.Flush(); P.ChunkCm = 0.f; P.EditLayer = -1;
		// sky lanterns drifting far above the town: few, small, never near head height, so they cannot be confused with players
		FRandomStream R(4321);
		for (int32 i = 0; i < (bExtras ? 260 : 80); ++i)
		{
			const float A = R.FRandRange(0.f, 2.f * PI), D = 6500.f + FMath::Sqrt(R.FRand()) * 24000.f;
			const float Z = 2600.f + FMath::Pow(R.FRand(), 1.5f) * 6500.f + D * 0.10f;
			P.Add(TEXT("sky_lantern"), FTransform(FRotator(R.FRandRange(-6.f, 6.f), R.FRandRange(0.f, 360.f), R.FRandRange(-6.f, 6.f)), FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, Z), FVector(R.FRandRange(1.0f, 2.0f))),
				FLinearColor::White, i % 3 ? PAmber : POrange);
		}
		P.Flush(); PShadow.Flush();
		// cords
		UInstancedStaticMeshComponent* Cord = NewObject<UInstancedStaticMeshComponent>(Owner);
		Cord->SetStaticMesh(OPCube());
		Cord->SetMaterial(0, OPFlat(Owner, FLinearColor(0.10f, 0.08f, 0.12f, 0.f)));
		Cord->SetMobility(EComponentMobility::Static);
		Cord->SetCollisionEnabled(ECollisionEnabled::NoCollision); Cord->bDisableCollision = true;
		Cord->SetCastShadow(false); Cord->SetCanEverAffectNavigation(false);
		Cord->SetupAttachment(Root); Cord->RegisterComponent();
		TArray<OPMapEdit::FItem> Edited;
		for (const FCord& C : L.Cords)
		{
			const FVector D = C.B - C.A;
			const FTransform T(FRotationMatrix::MakeFromX(D.GetSafeNormal()).ToQuat(), (C.A + C.B) * 0.5f, FVector(D.Size() / 100.f, C.W, C.W));
			if (OPMapEdit::Active()) { OPMapEdit::FItem& I = Edited.AddDefaulted_GetRef(); I.Piece = OPMapEdit::NCord; I.bShadow = false; I.Base.T = T; }
			else Cord->AddInstance(T, true);
		}
		if (OPMapEdit::Active())
		{
			OPMapEdit::Pass(OPMapEdit::LLantern, Edited);
			for (const OPMapEdit::FItem& I : Edited) if (!I.Cur.bGone && I.Piece == OPMapEdit::NCord) OPMapEdit::Bind(I.Id, Cord, Cord->AddInstance(I.Cur.T, true));
		}
		UE_LOG(LogTemp, Display, TEXT("OPLANTERNS %d pieces, %d cords, %d lamps"), L.Items.Num(), L.Cords.Num(), L.Lamps.Num());
		if (OPWall::Report() >= 0) FPlatformMisc::RequestExit(false);
	}
}
