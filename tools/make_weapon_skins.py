#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
AssaultCube 武器皮肤生成器。

原理：不改模型、不改代码，只替换 md3skin 指向的贴图。
按原贴图的明度做重映射（保住 UV 细节和体积感），再叠加图案，
所以任何皮肤都能正确贴合模型，不会出现接缝错位。

用法:
  python make_weapon_skins.py                 # 生成全部预置皮肤包
  python make_weapon_skins.py --preview       # 额外输出对比图
"""

import argparse
import io
import os
import random
import zipfile

import numpy as np
from PIL import Image

GAME = r"C:\Users\Administrator\Desktop\ds\AC-中文版"
WEAPONS = os.path.join(GAME, "packages", "models", "weapons")
OUT = os.path.join(os.path.dirname(__file__), "..", "out", "skins")

# 每把枪需要替换的贴图；skin_hands 是手部，保持原样
TARGETS = ["skin_weapon.jpg", "world/skin.jpg", "menu/skin.jpg"]

# 风格定义：阴影色 / 中间色 / 高光色 + 明度曲线
STYLES = {
    "沙漠迷彩": {
        "stops": [(0.00, (24, 20, 14)), (0.45, (146, 122, 78)), (0.75, (192, 168, 116)), (1.00, (238, 224, 190))],
        "gamma": 1.05,
        "camo": {"colors": [(84, 72, 44), (138, 116, 74), (58, 50, 32)], "blobs": 90, "strength": 0.55},
        "desc": "沙漠数码迷彩：沙黄与褐绿斑块，适合 arid / desert 系列地图。",
    },
    "黑金": {
        "stops": [(0.00, (8, 8, 10)), (0.55, (38, 36, 34)), (0.82, (178, 142, 70)), (1.00, (242, 208, 130))],
        "gamma": 1.45,
        "camo": None,
        "desc": "黑金：哑光枪身、金色磨损边缘，夜战与室内图最显眼。",
    },
    "寒霜合金": {
        "stops": [(0.00, (26, 30, 36)), (0.50, (128, 138, 150)), (0.80, (204, 214, 224)), (1.00, (246, 250, 252))],
        "gamma": 1.12,
        "camo": {"colors": [(70, 78, 88), (150, 160, 172)], "blobs": 40, "strength": 0.22},
        "desc": "寒霜合金：冷灰镀层配拉丝高光，雪地图（arctic / snow）最搭。",
    },
    "紫电刀": {
        "stops": [(0.00, (22, 14, 40)), (0.32, (86, 58, 168)), (0.58, (146, 124, 232)), (0.82, (198, 194, 250)), (1.00, (250, 252, 255))],
        "gamma": 0.85,
        "camo": None,
        "glow": {"color": (140, 196, 255), "strength": 0.85},
        "desc": "紫电：暗紫刀身配青蓝刃口。",
    },
    "朱砂": {
        "stops": [(0.00, (18, 10, 9)), (0.50, (132, 46, 36)), (0.80, (204, 78, 54)), (1.00, (244, 202, 168))],
        "gamma": 1.30,
        "camo": None,
        "desc": "朱砂：暗红枪身配素色高光，跟这一版的汉化配色同源。",
    },
}


def load_rgb(path):
    im = Image.open(path).convert("RGB")
    return np.asarray(im).astype(np.float32) / 255.0


def gradient_map(lum, stops):
    """按明度在若干色标之间插值。"""
    out = np.zeros(lum.shape + (3,), dtype=np.float32)
    for i in range(len(stops) - 1):
        p0, c0 = stops[i]
        p1, c1 = stops[i + 1]
        mask = (lum >= p0) & (lum <= p1)
        t = np.zeros_like(lum)
        span = max(p1 - p0, 1e-6)
        t[mask] = (lum[mask] - p0) / span
        for k in range(3):
            out[..., k][mask] = (c0[k] / 255.0) * (1 - t[mask]) + (c1[k] / 255.0) * t[mask]
    # 边界兜底
    out[lum < stops[0][0]] = np.array(stops[0][1], dtype=np.float32) / 255.0
    out[lum > stops[-1][0]] = np.array(stops[-1][1], dtype=np.float32) / 255.0
    return out


def camo_mask(h, w, spec, seed):
    """程序化斑块遮罩，返回每点的亮度系数。"""
    rng = random.Random(seed)
    mask = np.ones((h, w), dtype=np.float32)
    colors = spec["colors"]
    layer = np.zeros((h, w), dtype=np.int32) - 1
    yy, xx = np.mgrid[0:h, 0:w]
    for i in range(spec["blobs"]):
        cx, cy = rng.randrange(w), rng.randrange(h)
        rx, ry = rng.randint(w // 22, w // 7), rng.randint(h // 22, h // 7)
        inside = ((xx - cx) ** 2) / max(rx * rx, 1) + ((yy - cy) ** 2) / max(ry * ry, 1) <= 1.0
        layer[inside] = i % len(colors)
    for idx, col in enumerate(colors):
        shade = (sum(col) / 3.0) / 128.0
        mask[layer == idx] = 1.0 + (shade - 1.0) * spec["strength"]
    return mask


def apply_style(src, style, seed):
    lum = src[..., 0] * 0.299 + src[..., 1] * 0.587 + src[..., 2] * 0.114

    # 原贴图整体偏暗（大多落在 0.05~0.35），先按分位数拉伸到 0..1，
    # 否则任何配色都会被压成黑色
    lo, hi = np.percentile(lum, 2), np.percentile(lum, 98)
    if hi - lo < 1e-4:
        hi = lo + 1e-4
    lum = np.clip((lum - lo) / (hi - lo), 0, 1) ** style["gamma"]

    out = gradient_map(lum, style["stops"])
    if style.get("camo"):
        h, w = lum.shape
        out *= camo_mask(h, w, style["camo"], seed)[..., None]
    # 刃口发光：用梯度幅值当遮罩，模拟参考图里的电光描边
    if style.get("glow"):
        g = np.abs(np.gradient(lum)[0]) + np.abs(np.gradient(lum)[1])
        g = np.clip(g * 2.2, 0, 1)
        col = np.array(style["glow"]["color"], dtype=np.float32) / 255.0
        out = out + g[..., None] * col * style["glow"]["strength"]

    # 保留一点原始色偏，避免整体发灰
    out = out * 0.9 + src * 0.1
    return Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8))


def build_style(name, style, preview_only=False):
    seed = abs(hash(name)) % 99991
    files = {}
    for gun in sorted(os.listdir(WEAPONS)):
        gdir = os.path.join(WEAPONS, gun)
        if not os.path.isdir(gdir):
            continue
        for rel in TARGETS:
            src_path = os.path.join(gdir, rel.replace("/", os.sep))
            if not os.path.exists(src_path):
                continue
            img = apply_style(load_rgb(src_path), style, seed)
            files[f"packages/models/weapons/{gun}/{rel}"] = img

    if preview_only:
        return files

    os.makedirs(OUT, exist_ok=True)
    zip_path = os.path.join(OUT, f"皮肤-{name}.zip")
    desc = (
        f"AC 中文版 · {name} 武器皮肤\n"
        f"作者：本地自制\n"
        f"概述：替换全部武器的枪身贴图，不改模型、不改代码。\n"
        f"{style['desc']}\n"
        f"用法：把 zip 放进 mods/ 目录，游戏内 设置 → 模组包设置 里启用；\n"
        f"      或启动时加 --mod=mods/皮肤-{name}.zip\n"
        f"还原：停用该模组即可，原贴图未被修改。\n"
    )
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("desc.txt", desc)
        for path, img in files.items():
            buf = io.BytesIO()
            img.save(buf, "JPEG", quality=95, subsampling=0)
            z.writestr(path, buf.getvalue())
    return zip_path, len(files)


def preview_sheet():
    """把各风格的 AR 枪身拼成一张对比图。"""
    src = os.path.join(WEAPONS, "assault", "skin_weapon.jpg")
    base = load_rgb(src)
    tiles = [("原版", Image.open(src).convert("RGB"))]
    for name, style in STYLES.items():
        tiles.append((name, apply_style(base, style, abs(hash(name)) % 99991)))

    w, h = tiles[0][1].size
    sheet = Image.new("RGB", (w, h * len(tiles) + 8 * (len(tiles) - 1)), (20, 20, 22))
    for i, (label, img) in enumerate(tiles):
        sheet.paste(img.resize((w, h)), (0, i * (h + 8)))
    out = os.path.join(OUT, "武器皮肤对比.png")
    os.makedirs(OUT, exist_ok=True)
    sheet.save(out)
    return out, [t[0] for t in tiles]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", action="store_true")
    args = ap.parse_args()

    if args.preview:
        path, names = preview_sheet()
        print("对比图:", path)
        print("顺序:", " / ".join(names))
        return

    for name, style in STYLES.items():
        zip_path, count = build_style(name, style)
        size = os.path.getsize(zip_path) // 1024
        print(f"{name}: {count} 张贴图 -> {os.path.basename(zip_path)} ({size} KB)")


if __name__ == "__main__":
    main()