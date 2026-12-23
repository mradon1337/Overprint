# make_far.py - rebuilds only M_Far (the distant town) from make_materials_nature.py, so that the other nature assets are not rewritten.
# Run: bash Scripts/kitrun_py.sh Scripts/make_far.py
import os, sys, unreal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
_src = open(os.path.join(HERE, "make_materials_nature.py"), encoding="utf-8").read()
exec(compile(_src[:_src.index("\nfn = make_ambient_function()")], "make_materials_nature.py", "exec"), globals())
make_far()
lib.recompile_material(unreal.load_asset(PATH + "/M_Far"))
print("PY: ERREXPR M_Far " + str(lib.get_material_error_expressions(unreal.load_asset(PATH + "/M_Far"))))
