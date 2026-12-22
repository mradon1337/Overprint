p='Source/Overprint/OPDress.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b,cnt=1):
    global s
    assert a in s, a[:90]
    s=s.replace(a,b,cnt)
rep('K.CX = FMath::FloorToInt(L.X / ChunkCm); K.CY = FMath::FloorToInt(L.Y / ChunkCm);','{ const float Ck = P.Cls == CSmall ? ChunkCm * 2.4f : (P.Cls == CMid ? ChunkCm * 1.6f : ChunkCm); K.CX = FMath::FloorToInt(L.X / Ck); K.CY = FMath::FloorToInt(L.Y / Ck); }')
rep('I->SetCullDistances(0, 4500)','I->SetCullDistances(0, 3200)')
rep('I->SetCullDistances(0, 9500)','I->SetCullDistances(0, 7500)')
rep('const FLinearColor Tn(0.92f + 0.16f * H01(Hs, k, 2), 0.92f + 0.16f * H01(Hs, k, 3), 0.92f + 0.12f * H01(Hs, k, 4));','const FLinearColor Tn(1.28f + 0.2f * H01(Hs, k, 2), 1.28f + 0.2f * H01(Hs, k, 3), 1.28f + 0.16f * H01(Hs, k, 4));')
rep('if (R > 0.9f) S0 = FName("PaintGreen");','if (R > 0.9f) S0 = FName("PaintTeal"); else if (R > 0.8f) S0 = FName("PaintCream");')
rep('BoxQ(Ctr + FVector(0, s * 32.f, Hc + 262.f), FQuat(FRotator(s * -28.f, 0.f, 0.f))','BoxQ(Ctr + FVector(0, s * 40.f, Hc + 262.f), FQuat(FRotator(0.f, 0.f, s * 28.f))')
rep('Box(Ctr + FVector(0, 0, (Hc - 8.f) * 0.5f), 0.f, FVector(W * 100.f, Hh * 100.f, Hc - 8.f), FName("Stone"), White, CCore, true, AGround);','Box(Ctr + FVector(0, 0, (Hc - 8.f) * 0.5f), 0.f, FVector(W * 100.f, Hh * 100.f, Hc - 8.f), FName("Paving"), FLinearColor(0.5f, 0.5f, 0.52f), CCore, true, AGround);')
rep('TEXT("Paving"), TEXT("Paving"), TEXT("Terracotta"), TEXT("WoodH"), TEXT("StoneDark")','TEXT("Paving"), TEXT("Paving"), TEXT("Paving"), TEXT("WoodH"), TEXT("Paving")')
rep('else if (St == 4) Tn = FLinearColor(0.6f, 0.58f, 0.55f);','else if (St == 4) Tn = FLinearColor(0.33f, 0.34f, 0.37f);\n\t\t\telse if (St == 2) Tn = FLinearColor(0.82f, 0.46f, 0.32f);   // terracotta tiles with joints')
open(p,'w',encoding='utf-8').write(s)
q='Source/Overprint/OPBreakable.cpp'; t=open(q,'rb').read().decode('utf-8')
nl='\r\n' if '\r\n' in t else '\n'
a='\t\tMesh->SetMaterial(0, OPPaint(this, S));'
assert a in t
t=t.replace(a,'\t\tMesh->SetMaterial(0, OPPaint(this, S));'+nl+'\t\tif (UMaterialInterface* KM = FOPKit::Material(TEXT("WallPlank"))) Mesh->SetMaterial(0, KM);   // one recognisable look: framed planks with iron bands',1)
if '#include "OPKit.h"' not in t: t=t.replace('#include "OPBreakable.h"','#include "OPBreakable.h"'+nl+'#include "OPKit.h"',1)
open(q,'wb').write(t.encode('utf-8'))
