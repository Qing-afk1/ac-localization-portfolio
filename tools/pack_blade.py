"""把混元的底色贴图导出成 AC 能用的单张 skin_weapon.jpg，并铺好模型目录。"""
import bpy
import os
import shutil

BLEND = r"C:\Users\Administrator\Desktop\ds\ac-loc\blade\blade_lowpoly.blend"
BLADE_OUT = r"C:\Users\Administrator\Desktop\ds\ac-loc\blade\out"
GAME = r"C:\Users\Administrator\Desktop\ds\AC-中文版"
DST = os.path.join(GAME, "packages", "models", "weapons", "purple_blade")

bpy.ops.wm.open_mainfile(filepath=BLEND)

os.makedirs(DST, exist_ok=True)

# 找底色贴图（名字里没有 metallic/normal/roughness 的那张）
base = None
for im in bpy.data.images:
    low = im.name.lower()
    if any(k in low for k in ("metallic", "normal", "roughness")):
        continue
    if im.size[0] > 0:
        base = im
        break

print("BASE_IMAGE", base.name if base else None, list(base.size) if base else None)

if base:
    # 缩到 1024，转成 jpg
    img = base.copy()
    img.scale(1024, 1024)
    img.filepath_raw = os.path.join(DST, "skin_weapon.jpg")
    img.file_format = "JPEG"
    img.save()
    print("SAVED_TEX", img.filepath_raw, os.path.getsize(img.filepath_raw))

# 手套贴图沿用原刀
shutil.copy2(
    os.path.join(GAME, "packages", "models", "weapons", "knife", "skin_hands.jpg"),
    os.path.join(DST, "skin_hands.jpg"),
)
# md3 搬过去
shutil.copy2(os.path.join(BLADE_OUT, "purple_blade.md3"), os.path.join(DST, "purple_blade.md3"))

cfg = (
    "md3load purple_blade.md3\n"
    "md3skin weapon skin_weapon.jpg\n"
    "md3skin hands skin_hands.jpg\n"
    "md3anim \"gun idle\" 0 1\n"
    "md3anim \"gun shoot\" 8 12\n"
    "md3anim \"gun reload\" 0 1\n"
)
with open(os.path.join(DST, "md3.cfg"), "w", encoding="utf-8", newline="\n") as f:
    f.write(cfg)
print("DONE", DST, os.listdir(DST))