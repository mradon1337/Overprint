p='Source/Overprint/OPDress.cpp'; s=open(p,encoding='utf-8').read()
i=s.index('\t\t\t// roof top of the run: use the middle cell'); j=s.index('\t\t\t// letters sit 4 cm into the board')
j=s.index('\n',j)
s=s[:i]+'''			// enamel letter medallion on the wall at 3-5 m, plus a painted arrow towards the site
			const float Fl = W.Loc.Z;
			const FName Med = Sp.Site == 0 ? FName("wall_letter_A_200") : FName("wall_letter_B_200");
			Put(Med, F.P(-Dir * 120.f, 0.f, Fl + 300.f), F.Psi, FVector(1.f), FLinearColor::White, NAME_None, NAME_None, CCore, false, AWall, GNone, -1);
			Letter(TEXT('>'), F.P(Dir * 60.f, 0.f, Fl + 400.f), F.X * Dir, FVector::UpVector, F.N, 0.7f, 26.f, 4.f, 0.f, FName("WoodDark"), CCore);
'''+s[j:]
s=s.replace('W.Len < 4.f || W.Height < 5.f || Done.Contains(i)','W.Len < 4.f || W.Height < 6.f || Done.Contains(i)')
s=s.replace('{ Done.Add(Best); C.ForceTerrace.Add(Best); GSigns.Add','{ Done.Add(Best); GSigns.Add')
open(p,'w',encoding='utf-8').write(s)
