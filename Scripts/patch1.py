p='Source/Overprint/OPDress.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b,cnt=1):
    global s
    assert a in s, a[:90]
    s=s.replace(a,b,cnt)
rep('const FName Co = (Hs % 3 == 0) ? FName("cornice_a") : ((Hs % 3 == 1) ? FName("cornice_c") : FName("cornice_b"));','const FName Co = bLow ? FName("cornice_a") : FName("cornice_b");   // one type, dentils run unbroken')
rep('Put(Win, F.P(K.U, 0.f, Oz),','Put(Win, F.P(K.U, 4.f, Oz),')
rep('Put(FName("shutters_closed"), F.P(K.U, 0.f, Oz)','Put(FName("shutters_closed"), F.P(K.U, 4.f, Oz)')
rep('Put(FName("shutters_open"), F.P(K.U, 0.f, Oz)','Put(FName("shutters_open"), F.P(K.U, 4.f, Oz)')
rep('Put(FName("window_b"), F.P(K.U, 0.f, Zb + 4.f)','Put(FName("window_b"), F.P(K.U, 4.f, Zb + 4.f)')
rep('Q.RotateVector(FVector(0.f, -4.f, 0.f))','Q.RotateVector(FVector(0.f, -8.f, 0.f))')
rep('const FName Plaster(Cl.Slot); const FLinearColor Tint(Cl.R, Cl.G, Cl.B);','FName Plaster(Cl.Slot); FLinearColor Tint(Cl.R, Cl.G, Cl.B);\n\t\tconst bool bShort = (U1 - U0) < 250.f && !bLow;\n\t\tif (bShort) { Plaster = FName("Stone"); Tint = FLinearColor(0.78f, 0.74f, 0.68f); }   // short pillars: full stone, one material')
rep('if (bOwn && Len > 150.f && !bLow) Column(U, false, bRight);','if (bOwn && Len > 250.f && !bLow) Column(U, false, bRight);')
i=s.index('\t\tstatic const FCol Tab[4][4] = {'); j=s.index('\t\treturn Tab[FMath::Clamp(Grp, 0, 3)][K & 3];')
s=s[:i]+'''		static const FCol Tab[4][4] = {
			{ { TEXT("Plaster"), 0.98f, 0.96f, 1.12f }, { TEXT("PlasterTerra"), 1.10f, 1.06f, 1.08f }, { TEXT("Plaster"), 0.94f, 0.92f, 1.22f }, { TEXT("PlasterRose"), 1.06f, 1.04f, 1.04f } },
			{ { TEXT("PlasterTerra"), 1.08f, 1.05f, 1.06f }, { TEXT("PlasterRose"), 1.04f, 1.03f, 1.03f }, { TEXT("Plaster"), 0.96f, 0.93f, 1.18f }, { TEXT("PlasterTerra"), 1.14f, 1.1f, 1.1f } },
			{ { TEXT("Plaster"), 0.92f, 0.96f, 1.2f }, { TEXT("PlasterRose"), 0.98f, 1.03f, 1.05f }, { TEXT("PlasterTerra"), 1.1f, 1.12f, 1.16f }, { TEXT("Plaster"), 0.9f, 0.96f, 1.12f } },
			{ { TEXT("Plaster"), 0.96f, 0.95f, 1.2f }, { TEXT("PlasterRose"), 1.02f, 1.02f, 1.03f }, { TEXT("Plaster"), 0.94f, 0.94f, 1.15f }, { TEXT("PlasterRose"), 1.04f, 1.04f, 1.05f } } };
'''+s[j:]
rep('''				const float Aw = FMath::Min(Ks.Len * 100.f, Len - 140.f); if (Aw < 150.f) continue;
				const int32 N = FMath::Max(1, FMath::RoundToInt(Aw / 260.f));
				const float W = Aw / N;
				const bool bAvoidDoor = false; (void)bAvoidDoor;
				for (int32 i = 0; i < N; ++i)
					Put(FName("awning_a"), F.P(K.U + (i - (N - 1) * 0.5f) * W, 0.f, Fl + 326.f), Psi, FVector(W / 256.f, 1.f, 1.f), White, AwningOf(AreaId), NAME_None, CMid, false, AWall, GOpen, Idx, Link);''','''				float DoorU = 1e9f;
				for (const FKid& D : AllKids) { const FOPMapSlot& Dk = (*C.Slots)[D.I]; if (Dk.Kind == TEXT("door") && Dk.Tag == FName(TEXT("shop")) && D.U > U0 + 140.f && D.U < U1 - 140.f && FMath::Abs(D.U - K.U) < FMath::Abs(DoorU - K.U)) DoorU = D.U; }
				if (DoorU > 1e8f) continue;   // the modelled awning only above a shop door
				Put(FName("awning_a"), F.P(DoorU, 0.f, Fl + 326.f), Psi, FVector(1.f), White, AwningOf(AreaId), NAME_None, CMid, false, AWall, GOpen, Idx, Link);''')
rep('''					Put(FName("crate_a"), Cell(i, j) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Hs, k, 5) * 4.f), FVector(100.f / 99.f, 100.f / 101.f, 100.f / 102.5f), Tn, S0, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);''','''					if (R < 0.6f) Put(FName("crate_d"), Cell(i, j) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Hs, k, 5) * 4.f), FVector(1.f), Tn, S0, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
					else Put(FName("crate_a"), Cell(i, j) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Hs, k, 5) * 4.f), FVector(100.f / 99.f, 100.f / 101.f, 100.f / 102.5f), Tn, S0, NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);''')
i=s.index('\t\t\t\tBox(Cc + FVector(0, 0, 4.f), 0.f, FVector(100.f, 100.f, 8.f), FName("Wood"), White, CCore, true, AGround);')
j=s.index('\t\t\t\tPut(FName("barrel_a"), Cc + FVector(0, 0, 8.f)')
k=s.index('\n',j)
s=s[:i]+'''				Box(Cc + FVector(0, 0, 20.f), 0.f, FVector(100.f, 100.f, 40.f), FName("WoodDark"), White, CCore, true, AGround);   // solid pallet box
				Box(Cc + FVector(0, 0, 41.f), 0.f, FVector(104.f, 104.f, 4.f), FName("Wood"), White, CCore, true);
				for (int32 a = 0; a < 2; ++a) for (int32 b = 0; b < 2; ++b)
					Put(FName("barrel_a"), Cc + FVector((a - 0.5f) * 50.f, (b - 0.5f) * 50.f, 43.f), 90.f * (int32)(H01(Idx, i + a, j + b) * 4.f), FVector(0.68f, 0.68f, 0.6f), White, NAME_None, NAME_None, CCore, true, AFree, GNone, -1);
				Box(Cc + FVector(0, 0, 90.f), 0.f, FVector(96.f, 96.f, 20.f), FName("WoodDark"), White, CCore, false);'''+s[k:]
rep('''				Box(Cc + FVector(0, 0, 46.f), 0.f, FVector(100.f, 100.f, 92.f), FName("Stone"), FLinearColor(0.78f, 0.74f, 0.66f), CCore, true, AGround);
				Box(Cc + FVector(0, 0, 96.f), 0.f, FVector(100.f, 100.f, 8.f), FName("Trim"), FLinearColor(0.9f, 0.88f, 0.84f), CCore, true);''','''				Box(Cc + FVector(0, 0, 42.f), 0.f, FVector(100.f, 100.f, 84.f), FName("Stone"), FLinearColor(0.62f, 0.58f, 0.52f), CCore, true, AGround);
				Box(Cc + FVector(0, 0, 88.f), 0.f, FVector(100.f, 100.f, 8.f), FName("Trim"), FLinearColor(0.75f, 0.72f, 0.66f), CCore, true);
				for (int32 s2 = 0; s2 < 4; ++s2) { const float Yw = s2 * 90.f; const FVector Dr(FMath::Cos(FMath::DegreesToRadians(Yw)), FMath::Sin(FMath::DegreesToRadians(Yw)), 0.f); Box(Cc + Dr * 45.f + FVector(0, 0, 94.f), Yw, FVector(10.f, 100.f, 12.f), FName("Trim"), FLinearColor(0.75f, 0.72f, 0.66f), CCore, true); }
				Box(Cc + FVector(0, 0, 97.f), 0.f, FVector(82.f, 82.f, 6.f), FName("Soil"), White, CCore, false);''')
i=s.index('\t\telse if (Tag == TEXT("tent"))'); j=s.index('\t\telse if (Tag == TEXT("well"))')
s=s[:i]+'''		else if (Tag == TEXT("tent"))
		{
			for (int32 j2 = 0; j2 < Hh; ++j2) for (int32 i2 = 0; i2 < W; ++i2)
				for (int32 k = 0; k < FMath::RoundToInt(Hc / 100.f); ++k)
					Put(FName("crate_d"), Cell(i2, j2) + FVector(0, 0, k * 100.f), 90.f * (int32)(H01(Idx, i2 + k, j2) * 4.f), FVector(1.f), White, FName(Wd[(i2 + j2 + k) % 3]), NAME_None, CCore, true, k == 0 ? AGround : AFree, GNone, -1);
			Box(Ctr + FVector(0, 0, Hc + 3.f), 0.f, FVector(W * 100.f - 6.f, Hh * 100.f - 6.f, 6.f), FName("Fabric"), White, CCore, false);
		}
'''+s[j:]
rep('		const FVector L = S.Loc;\n		const bool bAlongY','		static TArray<FVector> Placed; if (Idx == 0 || Placed.Num() > 400) Placed.Reset();\n		for (const FVector& Pq : Placed) if (FVector::DistSquared2D(Pq, S.Loc) < 250.f * 250.f) return;   // one arch per opening\n		Placed.Add(S.Loc);\n		const FVector L = S.Loc;\n		const bool bAlongY')
open(p,'w',encoding='utf-8').write(s)
