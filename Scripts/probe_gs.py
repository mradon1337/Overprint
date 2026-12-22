import unreal
names=[n for n in dir(unreal) if "eometryScript" in n]
open("D:/Overprint/Saved/Wk_modele/Saved/gs_names.txt","w").write("\n".join(names))
