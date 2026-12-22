p='Source/Overprint/OPDress.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b,cnt=1):
    global s
    assert a in s, a[:90]
    s=s.replace(a,b,cnt)
rep('Tn = Grp == 2 ? FLinearColor(0.80f, 0.86f, 0.90f) : (Grp == 1 ? FLinearColor(0.88f, 0.82f, 0.74f) : FLinearColor(0.88f, 0.84f, 0.76f));','Tn = Grp == 2 ? FLinearColor(0.50f, 0.54f, 0.56f) : (Grp == 1 ? FLinearColor(0.56f, 0.50f, 0.44f) : FLinearColor(0.56f, 0.52f, 0.46f));')
rep('else if (St == 1) Tn = Grp == 2 ? FLinearColor(0.80f, 0.80f, 0.78f) : FLinearColor(0.84f, 0.79f, 0.70f);','else if (St == 1) Tn = Grp == 2 ? FLinearColor(0.48f, 0.48f, 0.47f) : FLinearColor(0.52f, 0.47f, 0.40f);')
rep('else if (St == 4) Tn = FLinearColor(1.0f, 0.98f, 0.94f);','else if (St == 4) Tn = FLinearColor(0.6f, 0.58f, 0.55f);')
rep('Bk.Rot, FVector(Bk.Size.X, Bk.Size.Y, 0.6f) / 100.f, FLinearColor(1.f, 0.98f, 0.94f), FName("Stone")','Bk.Rot, FVector(Bk.Size.X, Bk.Size.Y, 0.6f) / 100.f, FLinearColor(0.55f, 0.52f, 0.47f), FName("Stone")')
# medallions + drain covers
rep('		// drains: iron grates on the lane centre every ~9 m (small detail)','''		// floor medallions in the middle of the big open squares (cell with the largest clear radius)
		for (const TCHAR* An : { TEXT("rynek"), TEXT("plac"), TEXT("dziedziniec"), TEXT("studnia"), TEXT("targ") })
		{
			int32 BX = -1, BY = -1, BR = 0;
			for (int32 y = 3; y < AOPMap::GH - 3; ++y) for (int32 x = 3; x < AOPMap::GW - 3; ++x)
			{
				if (M->AreaKeyById(M->AreaId(x, y)) != An || M->GetCell(x, y) != '.') continue;
				const float Z0 = M->FloorZ(x, y); int32 R = 0;
				for (; R < 6; ++R)
				{
					bool bOk = true;
					for (int32 dy = -R; dy <= R && bOk; ++dy) for (int32 dx = -R; dx <= R && bOk; ++dx) { const char Ch = M->GetCell(x + dx, y + dy); if (Ch != '.' || M->IsRampCell(x + dx, y + dy) || FMath::Abs(M->FloorZ(x + dx, y + dy) - Z0) > 1.f) bOk = false; }
					if (!bOk) break;
				}
				if (R > BR) { BR = R; BX = x; BY = y; }
			}
			if (BR >= 2 && BX >= 0) { const FVector P = M->CellCenter(BX, BY); Put(FName("floor_medallion_400"), FVector(P.X, P.Y, P.Z + 1.f), 0.f, FVector(1.f), FLinearColor(0.8f, 0.78f, 0.74f), NAME_None, NAME_None, CMid, false, AFlat, GNone, -1); }
		}
		// drains: iron grates on the lane centre every ~9 m (small detail)''')
rep('Put(NCyl, FVector(P.X, P.Y, P.Z + 1.2f), 0.f, FVector(0.4f, 0.4f, 0.012f), FLinearColor::White, FName("Iron"), NAME_None, CSmall, false, AFree, GNone, -1);','{ const FName Dc = Pick({ "drain_cover_100" }); if (!Dc.IsNone()) Put(Dc, FVector(P.X, P.Y, P.Z + 0.6f), (H01(x, y, 5) < 0.5f) ? 0.f : 90.f, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CSmall, false, AFlat, GNone, -1); else Put(NCyl, FVector(P.X, P.Y, P.Z + 1.2f), 0.f, FVector(0.4f, 0.4f, 0.012f), FLinearColor::White, FName("Iron"), NAME_None, CSmall, false, AFlat, GNone, -1); }')
open(p,'w',encoding='utf-8').write(s)
