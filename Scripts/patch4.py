p='Source/Overprint/OPDress.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b,cnt=1):
    global s
    assert a in s, a[:90]
    s=s.replace(a,b,cnt)
rep('DistSquared2D(Pq, S.Loc) < 250.f * 250.f','DistSquared2D(Pq, S.Loc) < 600.f * 600.f')
rep('const bool bShort = (U1 - U0) < 250.f && !bLow;','const bool bShort = (U1 - U0) < 330.f && !bLow;')
rep('if (bOwn && Len > 250.f && !bLow) Column','if (bOwn && Len > 330.f && !bLow) Column')
# floors
rep('Tn = Grp == 2 ? FLinearColor(0.50f, 0.54f, 0.56f) : (Grp == 1 ? FLinearColor(0.56f, 0.50f, 0.44f) : FLinearColor(0.56f, 0.52f, 0.46f));','Tn = Grp == 2 ? FLinearColor(0.34f, 0.37f, 0.40f) : (Grp == 1 ? FLinearColor(0.38f, 0.37f, 0.37f) : FLinearColor(0.40f, 0.38f, 0.36f));   // grey cobble in lanes')
rep('else if (St == 1) Tn = Grp == 2 ? FLinearColor(0.48f, 0.48f, 0.47f) : FLinearColor(0.52f, 0.47f, 0.40f);','else if (St == 1) Tn = Grp == 2 ? FLinearColor(0.60f, 0.62f, 0.62f) : FLinearColor(0.66f, 0.63f, 0.55f);   // light limestone on squares')
# arrow colour like the letter
rep('F.X * Dir, FVector::UpVector, F.N, 0.7f, 26.f, 4.f, 0.f, FName("WoodDark"), CCore);','F.X * Dir, FVector::UpVector, F.N, 0.7f, 30.f, 3.f, 0.f, Sp.Site == 0 ? FName("PaintTeal") : FName("Terracotta"), CCore);')
# planter -> sacks on plinth
i=s.index('\t\t\t\tBox(Cc + FVector(0, 0, 42.f), 0.f, FVector(100.f, 100.f, 84.f), FName("Stone")'); j=s.index('\t\t\t\tBox(Cc + FVector(0, 0, 97.f), 0.f, FVector(82.f, 82.f, 6.f), FName("Soil"), White, CCore, false);')
j=s.index('\n',j)
s=s[:i]+'''				Box(Cc + FVector(0, 0, 24.f), 0.f, FVector(100.f, 100.f, 48.f), FName("Stone"), FLinearColor(0.62f, 0.58f, 0.52f), CCore, true, AGround);
				Box(Cc + FVector(0, 0, 49.f), 0.f, FVector(104.f, 104.f, 6.f), FName("Trim"), FLinearColor(0.75f, 0.72f, 0.66f), CCore, true);
				Box(Cc + FVector(0, 0, 76.f), 0.f, FVector(92.f, 92.f, 48.f), FName("Sack"), White, CCore, true);
				Put(FName("sacks_a"), Cc + FVector(0, 0, 52.f), 90.f * (int32)(H01(Idx, i, j) * 4.f), FVector(1.f, 0.98f, 0.66f), White, NAME_None, NAME_None, CCore, true, AFree, GNone, -1);'''+s[j:]
# richness: niche/vent + shop sign, inserted before roof section
rep('		// ---- roof: cap, tiles, ridge, chimney or terrace','''		// ---- richness: wall niche, vent grille, hanging shop sign (all within 15 cm of the wall or above 2.6 m)
		if (!bLow && H >= 400.f)
		{
			auto Free = [&](float U, float Half) { for (const FKid& Kd : AllKids) if (FMath::Abs(Kd.U - U) < Half + 100.f) return false; return U - Half > U0 + 60.f && U + Half < U1 - 60.f; };
			if (Len >= 400.f && H01(Hs, 21) < 0.5f)
			{
				const float Un = U0 + 120.f + H01(Hs, 22) * (Len - 240.f);
				if (Free(Un, 50.f)) Put(FName("wall_niche_a"), F.P(Un, 0.f, Base + 120.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GOpen, Idx);
			}
			if (Len >= 300.f && H01(Hs, 23) < 0.35f)
			{
				const float Uv = U0 + 100.f + H01(Hs, 24) * (Len - 200.f);
				if (Free(Uv, 40.f)) Put(FName("vent_grille_a"), F.P(Uv, 0.f, Base + 45.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GOpen, Idx);
			}
			if (!bAwn)
				for (const FKid& Kd : AllKids)
				{
					const FOPMapSlot& Dk = (*C.Slots)[Kd.I];
					if (Dk.Kind == TEXT("door") && Dk.Tag == FName(TEXT("shop")) && Kd.U > U0 + 220.f && Kd.U < U1 - 120.f && H01(Hs, 25) < 0.8f)
					{
						static const char* const Sg[4] = { "sign_bread", "sign_fish", "sign_key", "sign_scissors" };
						const FName Sn = Pick({ Sg[(Idx + Kd.I) & 3] });
						if (!Sn.IsNone()) Put(Sn, F.P(Kd.U + 130.f, 0.f, Base + 280.f), Psi, FVector(1.f), White, NAME_None, NAME_None, CSmall, false, AWall, GOpen, Idx);
					}
				}
		}

		// ---- roof: cap, tiles, ridge, chimney or terrace''')
open(p,'w',encoding='utf-8').write(s)
