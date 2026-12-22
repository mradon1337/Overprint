import sys, unreal
sys.path.insert(0, "D:/Overprint/Saved/Wk_modele/Scripts")
import importlib, kit_lib; importlib.reload(kit_lib)
from kit_lib import *
m = Mesh()
m.box((0,0,50),(100,40,100), r=4, seg=2)
col = Mesh(); col.revolve([(0,0),(25,0),(25,8),(18,10),(17,180),(22,185),(24,200),(0,200)], seg=20, closed=True)
m.add(col, t=(120,0,0))
arch = Mesh()
fr=[]
for i in range(9):
    a=math.radians(180*i/8); fr.append(((math.cos(a)*100,0,math.sin(a)*100+200),(math.cos(a),0,math.sin(a)),(0,1,0)))
arch.loft([(-8,-15),(8,-15),(8,15),(-8,15)], fr, closed=True)
m.add(arch, t=(300,0,0))
mat = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
unreal.EditorAssetLibrary.make_directory("/Game/Kit/Test")
c = save_static_mesh("/Game/Kit/Test", "SM_Test", m, [mat])
print("PY: counts", c, "tris", len(m.T))
sm = unreal.load_asset("/Game/Kit/Test/SM_Test")
print("PY: lods", sm.get_num_lods(), sm.get_bounds().box_extent)
