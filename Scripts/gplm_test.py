# Variant B experiment: a small walled yard written to /Game/Test/L_Bake as static mesh actors and baked with GPU Lightmass.
# Run (full editor, offscreen):
#   UnrealEditor.exe Overprint.uproject -RenderOffscreen -unattended -nosplash -nosound -ExecCmds="py Scripts/gplm_test.py" \
#     -ini:Engine:[/Script/Engine.RendererSettings]:r.AllowStaticLighting=True,[/Script/Engine.RendererSettings]:r.RayTracing=True
import unreal, time

LEVEL = "/Game/Test/L_Bake"
cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
mat = unreal.load_asset("/Engine/EngineMaterials/WorldGridMaterial")
eal = unreal.EditorLevelLibrary

def box(name, loc, scale, static=True):
    a = eal.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc))
    a.set_actor_label(name)
    c = a.static_mesh_component
    c.set_static_mesh(cube)
    c.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(*scale))
    c.set_mobility(unreal.ComponentMobility.STATIC)
    return a

ok = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
unreal.log("OPGPLM world %s" % eal.get_editor_world().get_name())
unreal.log("OPGPLM new_level %s" % ok)
box("Floor", (0, 0, -10), (30, 30, 0.2))
box("WallN", (0, -1500, 200), (30, 0.5, 4))
box("WallS", (0, 1500, 200), (30, 0.5, 4))
box("WallW", (-1500, 0, 200), (0.5, 30, 4))
box("Mid", (200, 0, 200), (0.5, 12, 4))
box("Crate", (-600, 400, 50), (1, 1, 1))
box("Crate2", (-600, -500, 100), (2, 2, 2))
sun = eal.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(0, -50, 35))
sun.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.STATIONARY)
sun.get_component_by_class(unreal.DirectionalLightComponent).set_editor_property("intensity", 9.0)
sky = eal.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 600))
sc = sky.get_component_by_class(unreal.SkyLightComponent)
sc.set_mobility(unreal.ComponentMobility.STATIONARY)
sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
sc.set_editor_property("cubemap", unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap"))
sc.set_editor_property("intensity", 2.0)
ps = eal.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-1300, -1300, 170), unreal.Rotator(0, 0, 40))
unreal.log("OPGPLM actors spawned")

w = eal.get_editor_world()
sub = unreal.get_editor_subsystem  # placeholder to keep the name visible in logs
gl = unreal.get_world_subsystem(w, unreal.GPULightmassSubsystem)
unreal.log("OPGPLM subsystem %s" % gl)
state = {"t0": time.time(), "started": False, "done": False}

def tick(dt):
    if state["done"]:
        return
    g = unreal.get_world_subsystem(eal.get_editor_world(), unreal.GPULightmassSubsystem)
    if g is None:
        unreal.log("OPGPLM no subsystem"); state["done"] = True; unreal.SystemLibrary.quit_editor(); return
    if not state["started"]:
        g.launch(); state["started"] = True; state["t0"] = time.time(); unreal.log("OPGPLM launched"); return
    if g.is_running():
        if int(time.time() - state["t0"]) % 5 == 0:
            unreal.log("OPGPLM progress %d%%" % g.get_percentage())
        if time.time() - state["t0"] > 600:
            unreal.log("OPGPLM timeout"); g.stop(); state["done"] = True; unreal.SystemLibrary.quit_editor()
        return
    state["done"] = True
    unreal.log("OPGPLM bake finished in %.1f s" % (time.time() - state["t0"]))
    unreal.log("OPGPLM save_map %s" % unreal.EditorLoadingAndSavingUtils.save_map(eal.get_editor_world(), LEVEL))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.log("OPGPLM saved")
    unreal.SystemLibrary.quit_editor()

unreal.register_slate_post_tick_callback(tick)
