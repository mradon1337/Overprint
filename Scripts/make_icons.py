# make_icons.py - silhouettes of our own weapon models for the buy wheel (/Game/UI/T_Icon_<name>).
# The pictures come from the same geometry as the game's meshes (weapon_design.py), so rerun after a model changes:
#   bash Scripts/pyrun.sh Scripts/make_icons.py
# Plain "python Scripts/make_icons.py" only writes the PNG files (Saved/Icons) for a look, without importing.
import sys, os, zlib, struct, importlib
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
ROOT = os.path.abspath(os.path.join(HERE, ".."))
try:
    import unreal
except ImportError:
    unreal = None
import kit_lib, char_lib, weapon_lib, weapon_design
for mod in (kit_lib, char_lib, weapon_lib, weapon_design): importlib.reload(mod)

W, H, SS = 384, 160, 3                      # picture size and supersampling
NAMES = ["pistol", "heavypistol", "smg", "quietrifle", "heavyrifle", "sniper", "smoke", "flash", "charge"]
# view: (horizontal axis, vertical axis, depth axis). Guns from the right side (muzzle to the right), the charge from the front.
VIEW = {"charge": (0, 2, 1)}
TONE = [0.80, 1.0, 0.92, 0.70]              # body, accent, steel, glass

def render(name):
    parts, meta = weapon_design.WEAPONS[name]()
    ax, ay, az = VIEW.get(name, (1, 2, 0))
    tris = []
    for m in parts.values():
        for (a, b, c), mat in zip(m.T, m.M):
            p = (m.P[a], m.P[b], m.P[c])
            facing = abs(m.N[a][az] + m.N[b][az] + m.N[c][az]) / 3.0
            tris.append((p, TONE[mat % 4] * (0.72 + 0.28 * min(1.0, facing))))
    xs = [v[ax] for p, _ in tris for v in p]; ys = [v[ay] for p, _ in tris for v in p]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    cw, ch = W * SS, H * SS
    fit = min((cw - 8 * SS) / (x1 - x0), (ch - 8 * SS) / (y1 - y0))
    ox = (cw - (x1 - x0) * fit) * 0.5; oy = (ch - (y1 - y0) * fit) * 0.5
    lum = bytearray(cw * ch); depth = [-1e9] * (cw * ch)
    for p, tone in tris:
        q = [(ox + (v[ax] - x0) * fit, oy + (y1 - v[ay]) * fit, v[az]) for v in p]
        (ax_, ay_, az_), (bx, by, bz), (cx, cy, cz) = q
        area = (bx - ax_) * (cy - ay_) - (by - ay_) * (cx - ax_)
        if abs(area) < 1e-9: continue
        val = max(1, int(255 * tone))
        for y in range(max(0, int(min(ay_, by, cy))), min(ch, int(max(ay_, by, cy)) + 2)):
            py = y + 0.5
            for x in range(max(0, int(min(ax_, bx, cx))), min(cw, int(max(ax_, bx, cx)) + 2)):
                px = x + 0.5
                wa = ((bx - px) * (cy - py) - (by - py) * (cx - px)) / area
                wb = ((cx - px) * (ay_ - py) - (cy - py) * (ax_ - px)) / area
                wc = 1.0 - wa - wb
                if wa < 0 or wb < 0 or wc < 0: continue
                z = wa * az_ + wb * bz + wc * cz
                i = y * cw + x
                if z > depth[i]: depth[i] = z; lum[i] = val
    rows = []
    for y in range(H):
        row = bytearray([0])
        for x in range(W):
            s = [lum[(y * SS + j) * cw + x * SS + i] for j in range(SS) for i in range(SS)]
            on = [v for v in s if v]
            g = sum(on) // len(on) if on else 255
            row += bytes((g, g, g, 255 * len(on) // len(s)))
        rows.append(bytes(row))
    def chunk(tag, data): return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
    out = os.path.join(ROOT, "Saved", "Icons"); os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "T_Icon_%s.png" % name)
    open(path, "wb").write(png)
    return path

def bring_in(path):
    task = unreal.AssetImportTask()
    task.filename = path; task.destination_path = "/Game/UI"
    task.destination_name = os.path.splitext(os.path.basename(path))[0]
    task.automated = True; task.replace_existing = True; task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = unreal.EditorAssetLibrary.load_asset("/Game/UI/" + task.destination_name)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("never_stream", True)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)

try:
    for n in NAMES:
        p = render(n)
        if unreal: bring_in(p)
        print("PY: OK icon " + n)
except Exception as e:
    import traceback; traceback.print_exc(); print("PY: ERROR " + str(e))
