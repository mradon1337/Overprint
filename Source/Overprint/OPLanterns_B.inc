// Hand-made lantern layout of the south half of the map (cell y >= 50) plus the plaza, the passage and the garage. Included by OPLanterns.cpp after FMaker.
// Side B speaks in cream paper box lanterns with teal frames, lotus lights, paper umbrellas and a great lantern wheel (side A: amber and orange rounds).
// InHandB: cells composed here (the general rules skip them). -OPNoB switches the whole layer off (A-B measurements).
bool NoB() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OPNoB")); return b; }
bool InHandB(float X, float Y)
{
	if (NoB()) return false;
	if ((X >= 2.f && X < 18.f && Y >= 40.f && Y < 60.f) || (X >= 18.f && X < 31.f && Y >= 47.f && Y < 53.f) || (X >= 36.f && X < 68.f && Y >= 41.f && Y < 46.f)) return false;   // side A (attack base, Zjazd ramp)
	return Y >= 50.f || (X >= 67.f && X < 79.f && Y >= 41.f) || (X >= 78.f && Y >= 44.f);
}

struct FB
{
	FMaker& M;
	const FVector PX{ 1, 0, 0 }, MX{ -1, 0, 0 }, PY{ 0, 1, 0 }, MY{ 0, -1, 0 };
	FVector At(float X, float Y, float Z) const { return M.W(X, Y, Z); }
	/** World point with the height above a floor taken from another cell (strings that end over walls or stairs). */
	FVector On(float X, float Y, float Z, float Fx, float Fy) const { FVector P = M.W(X, Y, 0.f); P.Z = M.W(Fx, Fy, 0.f).Z + Z; return P; }
	void Box(const FVector& P, float Scale = 1.f, float Yaw = 0.f) { M.Item(TEXT("nb_box"), P, Yaw, Scale); }
	/** Wall bracket with a box lantern: Face = point on the wall surface (cells), N = out of the wall. */
	void Br(float X, float Y, const FVector& N, float Z = 290.f, float Power = 2.2f)
	{
		FVector Face = At(X + N.X * 0.3f, Y + N.Y * 0.3f, Z) - N * 30.f;
		if (!M.Beside(Face, N, 49.f, 38.f, 30.f, 40.f) || !M.ClaimBracket(Face, N)) return;
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-N.X, N.Y));
		M.Item(TEXT("lan_bracket"), Face, Yaw);
		Box(Face + N * 49.f, 0.95f, Yaw);
		M.Lamp(Face + N * 62.f - FVector(0, 0, 40.f), LCream, Power, 6.5f);
	}
	/** Sagging cord with lanterns every Step cm. Kind 0 = cream boxes and a few cream rounds (side B), 1 = market mix (orange, amber, cream), 2 = shoes. */
	void Str(FVector A, FVector B, float Sag, float Step, uint32 Seed, int32 NLight, float Power, float Radius, int32 Kind = 0)
	{
		if (Kind != 2) M.Reroute(A, B, Sag, Step);
		const FVector D = B - A; const float Len = D.Size(); const int32 N = FMath::Max(1, FMath::FloorToInt(Len / Step));
		auto P = [&](float T) { return A + D * T - FVector(0, 0, Sag * 4.f * T * (1.f - T)); };
		const int32 NSeg = FMath::Max(2, FMath::Min(N + 1, 8));
		for (int32 i = 0; i < NSeg; ++i) M.L.Cords.Add({ P((float)i / NSeg), P((float)(i + 1) / NSeg) });
		for (int32 i = 1; i <= N; ++i)
		{
			const float T = (i - 0.5f) / N; const uint32 H = Hs(Seed, i);
			const float S = T * NSeg; const int32 I0 = FMath::Min((int32)S, NSeg - 1); const FVector At0 = FMath::Lerp(P((float)I0 / NSeg), P((float)(I0 + 1) / NSeg), S - I0);
			const float Sc = 0.8f + (H >> 8 & 255) / 900.f;
			if (Kind == 2) { M.Item(TEXT("nb_shoes"), At0, 90.f + (float)(H % 40) - 20.f, 1.15f); continue; }
			if (Kind == 1) M.Hang(At0, (H % 5 < 2) ? 0 : (H % 5 == 2 ? 2 : 1), Sc, (float)(H % 360));
			else if (H % 4) Box(At0, Sc * 0.95f, (float)(H % 90));
			else M.Item(TEXT("lan_round"), At0, (float)(H % 360), Sc * 0.85f, PCream);
		}
		for (int32 i = 0; i < NLight; ++i)
		{
			const float T = (i + 0.5f) / NLight;
			M.Lamp(P(T) - FVector(0, 0, 55.f), Kind == 1 ? (i & 1 ? LAmber : LOrange) : LCream, Power, Radius);
		}
	}
	void Cord(const FVector& A, const FVector& B) { M.L.Cords.Add({ A, B }); }
	void Umbrella(float X, float Y, float Z, float Scale, float Yaw, bool bLit)
	{
		const FVector P = At(X, Y, Z);
		// deep teal, indigo and orange cloth in turn (the striped cloth read as salmon under the moon, too close to the enemy colour)
		static const TCHAR* const Cloth[5] = { TEXT("BannerWarm"), TEXT("PaintTeal"), TEXT("BannerWarm"), TEXT("Banner"), TEXT("PaintTeal") };
		M.Item(TEXT("nb_umbrella"), P, Yaw, Scale, FName(Cloth[(int32)(Yaw / 37.f) % 5]));
		if (bLit) { M.Item(TEXT("nb_mini"), P - FVector(0, 0, 40.f * Scale), Yaw, 1.f); if ((int32)(Yaw / 37.f) % 2 == 0) M.Lamp(P - FVector(0, 0, 90.f), LCream, 1.9f, 6.f); else M.Lamp(P - FVector(0, 0, 90.f), LAmber, 1.1f, 4.5f); }
	}
	/** Small lanterns hanging in the crown of a tree at cell (X, Y). */
	void TreeLights(float X, float Y, uint32 Seed, int32 N, float ZLo, float ZHi, float R0, float R1)
	{
		for (int32 i = 0; i < N; ++i)
		{
			const uint32 H = Hs(Seed, i); const float A = 2.f * PI * i / N + (H & 63) * 0.01f;
			const float R = FMath::Lerp(R0, R1, (H >> 6 & 255) / 255.f), Z = FMath::Lerp(ZLo, ZHi, (H >> 14 & 255) / 255.f);
			const FVector P = At(X, Y, Z) + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.f);
			M.Item(TEXT("nb_mini"), P, (float)(H % 90), 1.15f);
		}
		M.Lamp(At(X, Y, ZLo - 60.f), LCream, 1.3f, 5.f);
	}
	void Candle(float X, float Y, float Yaw) { M.Candles(At(X, Y, 0.f), Yaw); }
	void Banner(float X, float Y, float Z, const FVector& N, const TCHAR* Cloth)
	{
		FVector P = At(X + N.X * 0.3f, Y + N.Y * 0.3f, Z) - N * 30.f;
		if (!M.Beside(P, N, 9.f, 90.f, 45.f, 95.f) || !M.ClaimBanner(P, N)) return;
		M.Item(TEXT("banner_fest"), P + N * 9.f, FMath::RadiansToDegrees(FMath::Atan2(-N.X, N.Y)), 1.f, FName(Cloth));
	}
};

void SiteB(FB& B)
{
	FMaker& M = B.M;
	// ---- the landmark: a great lantern wheel over the well, tied to the four corners of the yard by lantern strings
	const FVector Hub = B.On(81.4f, 77.f, 905.f, 80.f, 71.f) + FVector(60.f, 0, 0);   // 81.4: the well lies on the cell where the remap jumps
	M.Item(TEXT("nb_wheel"), Hub, 11.f, 1.15f);
	M.Lamp(Hub - FVector(0, 0, 430.f), LCream, 2.6f, 9.f);
	M.Lamp(Hub + FVector(220.f, 0, -350.f), LCream, 1.0f, 6.f);
	M.Lamp(Hub - FVector(220.f, 0, 350.f), LCream, 1.0f, 6.f);
	B.Str(Hub, B.On(75.1f, 69.1f, 520.f, 80.f, 71.f), 70.f, 210.f, 201, 3, 1.1f, 6.f);
	B.Str(Hub, B.On(91.9f, 69.1f, 560.f, 80.f, 71.f), 70.f, 210.f, 202, 3, 1.1f, 6.f);
	B.Str(Hub, B.On(75.1f, 89.9f, 540.f, 80.f, 71.f), 70.f, 210.f, 203, 3, 1.1f, 6.f);
	B.Str(Hub, B.On(91.9f, 89.9f, 620.f, 80.f, 71.f), 70.f, 210.f, 204, 3, 1.1f, 6.f);
	// ---- the floating lantern basin on the well
	const FVector Well = B.On(81.4f, 77.f, 120.f, 79.f, 76.f) + FVector(60.f, 0, 0);
	M.Item(TEXT("nb_basin"), Well, 0.f, 1.f);
	{
		static const float L[9][2] = { {-72,-70}, {-20,-76}, {44,-68}, {78,-22}, {72,58}, {18,74}, {-40,70}, {-76,26}, {-78,-24} };
		for (int32 i = 0; i < 9; ++i) M.Item(TEXT("nb_lotus"), Well + FVector(L[i][0], L[i][1], 4.f), i * 47.f, i % 3 == 0 ? 0.85f : 0.7f);
		M.Lamp(Well + FVector(0, -90.f, 40.f), LAmber, 0.8f, 3.5f); M.Lamp(Well + FVector(0, 90.f, 40.f), LAmber, 0.8f, 3.5f);
	}
	// ---- the sunken yard is where people fight: warm pools at its four sides, no black corners
	M.Lamp(B.On(78.2f, 74.2f, 230.f, 79.f, 76.f), LCream, 1.5f, 6.f); M.Lamp(B.On(84.8f, 74.2f, 230.f, 79.f, 76.f), LAmber, 1.3f, 6.f);
	M.Lamp(B.On(78.2f, 79.8f, 230.f, 79.f, 76.f), LAmber, 1.3f, 6.f); M.Lamp(B.On(84.8f, 79.8f, 230.f, 79.f, 76.f), LCream, 1.5f, 6.f);
	// ---- box lanterns on every wall at the places people hold (never next to the B signs)
	B.Br(76.3f, 68.f, B.PY); B.Br(80.3f, 68.f, B.PY); B.Br(87.f, 68.f, B.PY); B.Br(91.f, 68.f, B.PY);
	B.Br(75.f, 69.4f, B.PX); B.Br(75.f, 76.2f, B.PX); B.Br(75.f, 80.f, B.PX); B.Br(75.f, 86.8f, B.PX); B.Br(75.f, 89.4f, B.PX);
	B.Br(77.8f, 90.f, B.MY); B.Br(81.2f, 90.f, B.MY); B.Br(84.2f, 90.f, B.MY); B.Br(91.f, 90.f, B.MY, 270.f);
	B.Br(92.f, 72.6f, B.MX); B.Br(92.f, 75.2f, B.MX); B.Br(92.f, 79.7f, B.MX, 270.f); B.Br(92.f, 83.6f, B.MX, 270.f); B.Br(92.f, 87.f, B.MX, 270.f);
	// ---- the garden trees carry small lanterns
	B.TreeLights(76.6f, 88.4f, 31, 11, 270.f, 420.f, 60.f, 150.f);
	B.TreeLights(90.4f, 69.6f, 32, 11, 270.f, 420.f, 60.f, 150.f);
	B.TreeLights(89.5f, 87.5f, 33, 8, 270.f, 380.f, 50.f, 130.f);
	// ---- candles along the walls and at the corners of the sunken yard (never in a walking line)
	B.Candle(75.18f, 74.7f, 92.f); B.Candle(75.18f, 81.6f, 88.f); B.Candle(91.82f, 74.9f, 92.f); B.Candle(91.82f, 80.4f, 86.f);
	B.Candle(76.9f, 89.82f, 3.f); B.Candle(83.6f, 89.82f, -4.f); B.Candle(87.6f, 68.18f, 182.f);
	// ---- banners high on the plain stretches
	B.Banner(75.f, 84.f, 520.f, B.PX, TEXT("FabricSand")); B.Banner(84.f, 90.f, 500.f, B.MY, TEXT("Banner")); B.Banner(92.f, 71.f, 520.f, B.MX, TEXT("FabricSand"));
}

void BShort(FB& B)
{
	B.Str(B.On(74.1f, 64.f, 470.f, 76.f, 64.f), B.On(85.9f, 63.6f, 480.f, 76.f, 64.f), 70.f, 200.f, 211, 3, 1.3f, 6.f);
	B.Banner(78.f, 61.5f, 440.f, B.MX, TEXT("FabricSand")); B.Banner(74.f, 61.5f, 440.f, B.PX, TEXT("Banner")); B.Banner(86.f, 64.f, 470.f, B.MX, TEXT("BannerWarm"));
	B.Br(78.f, 59.5f, B.MX, 300.f); B.Br(74.f, 62.f, B.PX, 300.f); B.Br(86.f, 66.2f, B.MX); B.Br(76.6f, 67.f, B.MY); B.Br(83.6f, 63.f, B.PY);
	B.Candle(74.18f, 66.5f, 90.f); B.Candle(85.82f, 66.6f, 86.f);
}

void Rynek(FB& B)
{
	// the night market: garlands zigzag over the whole street, warm and colourful, and a giant koi swims above the middle
	const float Xs[] = { 38.3f, 43.4f, 48.8f, 54.6f, 60.2f, 65.6f };
	for (int32 i = 0; i < 6; ++i)
	{
		const float D = (i & 1) ? -1.5f : 1.5f;
		B.Str(B.On(Xs[i] - D, 50.08f, 455.f, 45.f, 54.f), B.On(Xs[i] + D, 58.92f, 470.f, 45.f, 54.f), 75.f, 150.f, 300 + i, 3, 1.25f, 6.f, 1);
	}
	B.Str(B.On(38.f, 54.4f, 520.f, 45.f, 54.f), B.On(53.f, 54.f, 800.f, 45.f, 54.f), 90.f, 260.f, 320, 0, 0.f, 1.f, 1);
	const FVector Fish = B.On(53.f, 54.2f, 800.f, 45.f, 54.f);
	B.M.Item(TEXT("nb_fish"), Fish, 6.f, 1.45f);
	B.Cord(Fish, B.On(55.5f, 50.1f, 860.f, 45.f, 54.f)); B.Cord(Fish, B.On(56.f, 58.9f, 860.f, 45.f, 54.f));
	B.M.Lamp(Fish - FVector(0, 0, 330.f), LOrange, 2.2f, 8.f);
	const FVector Fish2 = B.On(42.6f, 53.f, 650.f, 45.f, 54.f);
	B.M.Item(TEXT("nb_fish"), Fish2, 168.f, 0.75f);
	B.Cord(Fish2, B.On(41.f, 50.1f, 690.f, 45.f, 54.f)); B.Cord(Fish2, B.On(44.f, 58.9f, 690.f, 45.f, 54.f));
	B.Br(40.f, 50.f, B.PY); B.Br(46.8f, 50.f, B.PY); B.Br(55.f, 50.f, B.PY); B.Br(62.6f, 50.f, B.PY); B.Br(66.f, 50.f, B.PY);
	B.Br(40.8f, 59.f, B.MY); B.Br(46.5f, 59.f, B.MY); B.Br(55.2f, 59.f, B.MY); B.Br(63.f, 59.f, B.MY);
	B.Br(37.f, 57.f, B.PX);
	B.Candle(39.6f, 58.82f, 2.f); B.Candle(51.f, 58.82f, -3.f); B.Candle(60.f, 58.82f, 4.f); B.Candle(53.5f, 50.18f, 180.f); B.Candle(63.8f, 50.18f, 176.f);
	// the niches off the street keep a light so nobody sits in the dark there
	B.Br(48.5f, 61.f, B.MY, 250.f, 1.6f); B.Br(61.f, 61.f, B.MY, 250.f, 1.6f);
}

void Lanes(FB& B)
{
	// ---- arcade: a box lantern in the middle of every bay, the walls between them in cool shade
	for (int32 i = 0; i < 4; ++i)
	{
		const float X = 62.5f + 4.f * i - 2.f + (i == 0 ? 0.3f : 0.f);
		const FVector P = B.On(X, 72.f, 395.f, 66.f, 72.f);
		B.Box(P, 1.05f);
		B.Cord(P, P + FVector(0, 0, 80.f));
		B.M.Lamp(P - FVector(0, 0, 70.f), LCream, 1.7f, 5.5f);
	}
	B.Str(B.On(61.5f, 70.1f, 430.f, 66.f, 72.f), B.On(73.5f, 73.9f, 430.f, 66.f, 72.f), 40.f, 240.f, 221, 0, 0.f, 1.f);
	B.Br(64.f, 68.f, B.PY, 270.f, 1.6f); B.Br(70.f, 76.f, B.MY, 270.f, 1.6f); B.Br(68.f, 69.f, B.PX, 270.f, 1.4f);
	B.Candle(64.2f, 75.82f, 3.f); B.Candle(69.f, 68.18f, 182.f);
	// ---- the crooked alley: paper umbrellas overhead
	{
		static const float U[][4] = { {44.6f,83.0f,445,1.05f},{46.2f,84.6f,480,0.9f},{49.6f,84.0f,450,1.0f},{51.6f,82.9f,500,0.85f},{54.3f,84.9f,460,1.1f},{56.6f,83.2f,440,0.9f},
			{58.3f,84.6f,490,1.0f},{61.2f,83.5f,455,1.05f},{63.0f,85.0f,500,0.85f},{65.8f,83.1f,465,0.95f},{67.7f,84.5f,445,1.1f},{70.4f,83.6f,480,0.9f},{72.3f,84.8f,450,1.0f},
			{42.3f,85.3f,470,0.95f},{39.6f,88.0f,450,1.05f},{41.6f,89.6f,480,0.9f},{45.0f,88.4f,445,1.0f},{48.6f,89.4f,475,0.95f},{51.4f,87.6f,455,0.9f},{34.0f,83.4f,450,1.0f},{37.4f,84.4f,485,0.9f} };
		for (int32 i = 0; i < UE_ARRAY_COUNT(U); ++i) B.Umbrella(U[i][0], U[i][1], U[i][2], U[i][3], i * 37.f, true);
		for (float X : { 44.6f, 49.6f, 56.6f, 61.2f, 67.7f, 72.3f }) B.Cord(B.At(X, 82.05f, 500.f), B.At(X + 1.f, 85.95f, 490.f));
	}
	B.Br(34.5f, 82.f, B.PY); B.Br(37.f, 87.7f, B.PX); B.Br(41.f, 85.f, B.MX); B.Br(48.f, 87.f, B.PY); B.Br(52.f, 82.f, B.PY); B.Br(62.f, 86.f, B.MY); B.Br(70.f, 82.f, B.PY); B.Br(49.f, 91.f, B.MY);
	B.Candle(35.f, 85.82f, 2.f); B.Candle(55.f, 82.18f, 180.f); B.Candle(65.5f, 85.82f, -3.f);
	// ---- shoemakers' lane: shoes on wires between the roofs, box lanterns below the signs
	B.Str(B.At(39.4f, 74.08f, 520.f), B.At(40.2f, 79.92f, 510.f), 50.f, 110.f, 231, 0, 0.f, 1.f, 2);
	B.Str(B.At(36.6f, 74.08f, 500.f), B.At(35.8f, 79.92f, 520.f), 60.f, 180.f, 232, 2, 1.3f, 5.5f);
	B.Str(B.At(41.8f, 74.08f, 470.f), B.At(42.4f, 79.92f, 450.f), 50.f, 110.f, 233, 0, 0.f, 1.f, 2);
	B.Str(B.At(32.f, 79.92f, 500.f), B.At(36.f, 74.08f, 520.f), 60.f, 220.f, 234, 1, 1.0f, 5.f);
	{
		const FVector Boot = B.At(37.6f, 77.f, 660.f);
		B.M.Item(TEXT("nb_boot"), Boot, 90.f, 1.15f);
		B.Cord(B.At(37.f, 74.1f, 690.f), Boot); B.Cord(Boot, B.At(37.f, 79.9f, 690.f));
		B.M.Lamp(Boot - FVector(120.f, 0, 120.f), LAmber, 1.3f, 5.f); B.M.Lamp(Boot + FVector(120.f, 0, -120.f), LAmber, 1.3f, 5.f);
	}
	B.Br(32.2f, 74.f, B.PY); B.Br(41.f, 74.f, B.PY); B.Br(34.6f, 80.f, B.MY); B.Br(41.4f, 80.f, B.MY);
	B.Candle(35.f, 74.18f, 180.f); B.Candle(31.8f, 79.82f, 2.f);
	// ---- the elbow
	B.Str(B.At(43.08f, 70.f, 470.f), B.At(48.92f, 72.6f, 450.f), 55.f, 160.f, 241, 2, 1.2f, 5.5f);
	B.Str(B.At(43.08f, 77.6f, 440.f), B.At(48.92f, 74.4f, 470.f), 55.f, 160.f, 242, 2, 1.2f, 5.5f);
	B.Br(43.f, 75.f, B.PX); B.Br(49.f, 78.5f, B.MX); B.Br(45.f, 80.f, B.MY); B.Br(45.4f, 68.f, B.PY);
	B.Candle(43.18f, 73.f, 92.f); B.Candle(48.82f, 78.8f, 88.f);
	// ---- butchers' lane: strings with cream rounds, warm at the S-bend
	B.Str(B.At(51.5f, 68.08f, 460.f), B.At(52.5f, 73.92f, 445.f), 55.f, 170.f, 251, 2, 1.3f, 5.5f);
	B.Str(B.At(56.f, 68.08f, 450.f), B.At(54.8f, 73.92f, 470.f), 55.f, 170.f, 252, 2, 1.3f, 5.5f);
	B.Str(B.At(60.f, 68.08f, 465.f), B.At(60.4f, 73.92f, 450.f), 55.f, 170.f, 253, 2, 1.3f, 5.5f);
	B.Br(49.6f, 74.f, B.MY); B.Br(55.4f, 68.f, B.PY); B.Br(56.f, 74.f, B.MY); B.Br(61.f, 68.6f, B.MX, 270.f);
	B.Candle(50.6f, 68.18f, 180.f); B.Candle(58.f, 73.82f, 3.f);
}

void Depot(FB& B)
{
	// ---- the night watch depot (defence spawn): two rows of lanterns high over the yard, a bell and a clock carry the wall pieces in the scene table
	B.Str(B.On(95.1f, 46.f, 470.f, 101.f, 50.f), B.On(108.9f, 46.6f, 470.f, 101.f, 50.f), 60.f, 230.f, 401, 4, 1.3f, 6.5f);
	B.Str(B.On(95.1f, 54.f, 470.f, 101.f, 50.f), B.On(108.9f, 53.4f, 470.f, 101.f, 50.f), 60.f, 230.f, 402, 4, 1.3f, 6.5f);
	B.Br(108.9f - 0.0f, 47.f, B.MX); B.Br(109.f, 53.f, B.MX); B.Br(98.f, 45.f, B.PY); B.Br(107.f, 45.f, B.PY); B.Br(95.f, 53.f, B.PX); B.Br(100.f, 55.f, B.MY);
	B.Candle(108.8f, 45.4f, 90.f); B.Candle(96.f, 54.8f, 2.f);
	// ---- the passage to the plaza: pairs of lanterns over the ramp, rising with it
	for (int32 i = 0; i < 4; ++i)
	{
		const float X = 80.f + 4.f * i;
		B.Str(B.At(X, 45.05f, 410.f), B.At(X, 48.95f, 410.f), 30.f, 190.f, 410 + i, 1, 1.6f, 6.f);
	}
	B.Br(78.6f, 45.f, B.PY, 270.f, 1.6f); B.Br(82.5f, 49.f, B.MY, 270.f, 1.8f); B.Br(86.3f, 45.f, B.PY, 270.f, 1.8f); B.Br(90.1f, 49.f, B.MY, 270.f, 1.8f); B.Br(94.f, 45.f, B.PY, 270.f, 1.6f);
	// ---- the back yard of side B: washing and a few lanterns
	B.Str(B.On(100.1f, 59.f, 440.f, 104.f, 58.f), B.On(108.9f, 61.5f, 440.f, 104.f, 58.f), 50.f, 190.f, 421, 2, 1.3f, 6.f);
	B.Str(B.On(100.1f, 68.f, 430.f, 104.f, 68.f), B.On(108.9f, 66.f, 430.f, 104.f, 68.f), 50.f, 190.f, 422, 2, 1.3f, 6.f);
	B.Br(109.f, 57.f, B.MX, 270.f); B.Br(100.f, 71.f, B.PX, 270.f); B.Br(109.f, 72.f, B.MX, 270.f); B.Br(103.f, 75.f, B.MY, 270.f); B.Br(105.f, 58.5f, B.PX, 260.f, 1.5f);
	B.Candle(100.2f, 66.f, 90.f); B.Candle(108.8f, 74.6f, 90.f);
	B.Br(102.f, 63.f, B.PY, 250.f, 1.8f); B.Br(100.f, 62.f, B.PX, 250.f, 1.6f);
	// ---- the gate to site B
	B.Br(94.f, 68.f, B.PY, 270.f, 1.8f); B.Br(97.5f, 72.f, B.MY, 270.f, 1.8f);
}

void Yards(FB& B)
{
	// ---- the plaza: a ring of garlands around the water tower side
	B.Str(B.At(67.1f, 52.f, 470.f), B.At(77.9f, 55.f, 500.f), 70.f, 200.f, 501, 3, 1.3f, 6.f);
	B.Str(B.At(69.f, 58.9f, 480.f), B.At(77.9f, 50.f, 480.f), 70.f, 200.f, 502, 3, 1.3f, 6.f);
	B.Str(B.At(73.1f, 42.f, 450.f), B.At(77.9f, 46.5f, 450.f), 40.f, 170.f, 503, 1, 1.2f, 5.f);
	B.Br(67.f, 49.f, B.PX); B.Br(69.f, 46.f, B.MX); B.Br(78.f, 51.f, B.MX); B.Br(78.f, 55.5f, B.MX); B.Br(68.f, 59.f, B.MY); B.Br(73.5f, 59.f, B.MY); B.Br(73.f, 45.f, B.PX); B.Br(68.f, 41.f, B.PY);
	B.Candle(77.82f, 41.6f, 90.f); B.Candle(67.2f, 58.7f, 2.f);
	// the landmark of the plaza: one great paper moon lantern on crossed cords, four small boxes around it
	{
		const FVector Moon = B.At(73.5f, 55.5f, 600.f);
		B.M.Item(TEXT("lan_round"), Moon, 0.f, 3.4f, PCream);
		B.M.Lamp(Moon - FVector(0, 0, 230.f), LCream, 2.4f, 10.f);
		static const float E[4][2] = { {68.f, 58.9f}, {77.9f, 58.f}, {77.9f, 51.f}, {72.f, 52.6f} };
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector End = B.At(E[i][0], E[i][1], 700.f);
			B.Cord(Moon, End); B.Box(FMath::Lerp(Moon, End, 0.55f), 0.9f, i * 20.f);
		}
	}
	// warm light on the corner with the A sign (lanterns well clear of the letter) and in the two dim yards
	B.Br(73.f, 45.8f, B.PX, 260.f, 1.6f); B.Br(70.3f, 53.f, B.PY, 260.f, 1.6f); B.M.Lamp(B.At(74.6f, 50.f, 260.f), LAmber, 1.3f, 5.f);
	B.M.Lamp(B.At(101.5f, 61.f, 230.f), LAmber, 1.4f, 5.5f); B.M.Lamp(B.At(101.5f, 72.f, 230.f), LCream, 1.4f, 5.5f); B.M.Lamp(B.At(20.f, 61.f, 240.f), LAmber, 1.2f, 5.f);
	// ---- the warehouse yard
	B.Str(B.At(18.1f, 71.f, 480.f), B.At(30.9f, 79.5f, 500.f), 85.f, 210.f, 601, 4, 1.2f, 6.f);
	B.Str(B.At(30.9f, 71.f, 500.f), B.At(18.1f, 80.f, 470.f), 85.f, 210.f, 602, 4, 1.2f, 6.f);
	B.Br(21.f, 70.f, B.PY); B.Br(27.8f, 70.f, B.PY); B.Br(31.f, 73.6f, B.MX); B.Br(31.f, 80.4f, B.MX); B.Br(18.f, 76.6f, B.PX); B.Br(27.6f, 84.f, B.MY); B.Br(20.5f, 84.f, B.MY);
	B.Candle(18.18f, 83.4f, 90.f); B.Candle(30.82f, 75.f, 90.f);
	// ---- the narrow passage down from the attack spawn
	B.Str(B.At(18.05f, 58.6f, 520.f), B.At(21.95f, 59.4f, 510.f), 30.f, 140.f, 611, 1, 1.2f, 5.f);
	B.Str(B.At(18.05f, 66.f, 500.f), B.At(21.95f, 65.f, 520.f), 30.f, 140.f, 612, 1, 1.2f, 5.f);
	B.Br(18.f, 58.f, B.PX); B.Br(22.f, 63.f, B.MX); B.Br(18.f, 69.f, B.PX);
	// ---- the two rooms: a lantern under the ceiling line and brackets
	B.Br(33.f, 70.f, B.PX, 280.f, 1.8f); B.Br(41.f, 68.5f, B.MX, 280.f, 1.8f); B.Br(34.6f, 73.f, B.MY, 280.f, 1.6f);
	B.M.Lamp(B.At(37.f, 69.5f, 300.f), LAmber, 1.6f, 6.f); B.Box(B.At(37.f, 69.5f, 420.f), 1.2f); B.Cord(B.At(37.f, 69.5f, 420.f), B.At(37.f, 69.5f, 520.f));
	B.Br(23.f, 65.f, B.PX, 280.f, 1.8f); B.Br(31.f, 63.4f, B.MX, 280.f, 1.8f); B.Br(27.f, 67.f, B.MY, 280.f, 1.6f);
}

void HandB(FMaker& M)
{
	if (NoB()) return;
	FB B{ M };
	SiteB(B); BShort(B); Rynek(B); Lanes(B); Depot(B); Yards(B);
}
