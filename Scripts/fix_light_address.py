# The light volume placeholders must be saved with clamp addressing: the default is wrap, UploadStage sets clamp only at run time,
# and a material that already cached the placeholder's sampler keeps wrapping (lit ground bleeds into the top layer).
import unreal
for n in ("T_LightVolR", "T_LightVolG", "T_LightVolB", "T_LightVolF", "T_Contact", "T_ContactWide"):
    p = "/Game/Light/" + n
    t = unreal.load_asset(p)
    was = t.get_editor_property("address_mode")
    t.set_editor_property("address_mode", unreal.TextureAddress.TA_CLAMP)
    ok = unreal.EditorAssetLibrary.save_asset(p, False)
    unreal.log("OK: %s was %s now %s saved %s" % (n, was, t.get_editor_property("address_mode"), ok))
