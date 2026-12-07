#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
为 AssaultCube 生成中文字形图集 + fontcharat 定义。

输出:
  out/chars_cn.png    白色字形 + alpha，供引擎按纹理调制上色
  out/font_cn.cfg     font / fontcharat 定义，需配合打过 CJK 补丁的引擎

用法:
  python make_cjk_font.py                     # GB2312 一级字 + ASCII + 中文标点
  python make_cjk_font.py --chars corpus.txt  # 只生成语料里出现过的字，图集更宽松
"""

import argparse
import os
import sys
from PIL import Image, ImageDraw, ImageFont

DEFAULT_FONT = r"C:\Windows\Fonts\msyh.ttc"
ATLAS_W = 4096
ATLAS_H = 4096
CELL_W = 56
CELL_H = 64
FONT_SIZE = 52
DEFAULT_W = 32      # 空格与未知字符宽度
OFFSET_Y = 2        # 与官方 font_default.cfg 保持一致
OFFSET_H = -2


def gb2312_level1():
    """GB2312 一级汉字（3755 字，覆盖日常用字 99%）。"""
    out = []
    for hi in range(0xB0, 0xD8):
        for lo in range(0xA1, 0xFF):
            try:
                ch = bytes([hi, lo]).decode("gb2312")
            except UnicodeDecodeError:
                continue
            out.append(ch)
    return out


def base_chars():
    chars = [chr(c) for c in range(32, 127)]           # 可打印 ASCII
    chars += list("　、。，．·；：？！…—～《》〈〉「」『』【】（）〔〕“”‘’％＋－×÷＝")
    chars += list("①②③④⑤⑥⑦⑧⑨⑩★☆←→↑↓■□●○◆◇▲▼")
    return chars


def load_font(path, size):
    try:
        return ImageFont.truetype(path, size)
    except Exception as e:
        print(f"字体加载失败 {path}: {e}", file=sys.stderr)
        sys.exit(2)


def build(charset, font_path, out_png, out_cfg):
    font = load_font(font_path, FONT_SIZE)
    cols = ATLAS_W // CELL_W
    rows = ATLAS_H // CELL_H
    capacity = cols * rows
    if len(charset) > capacity:
        print(f"警告: 字形数 {len(charset)} 超过图集容量 {capacity}，将截断", file=sys.stderr)
        charset = charset[:capacity]

    atlas = Image.new("RGBA", (ATLAS_W, ATLAS_H), (255, 255, 255, 0))
    draw = ImageDraw.Draw(atlas)

    entries = []
    for idx, ch in enumerate(charset):
        col = idx % cols
        row = idx // cols
        x = col * CELL_W
        y = row * CELL_H

        # 以左上角为锚点绘制，保证同行字形在 64px 行框内基线一致
        draw.text((x, y), ch, font=font, fill=(255, 255, 255, 255), anchor="la")

        # 裁到实际墨迹宽度，窄字形（i、l、标点）不会占满格
        box = atlas.crop((x, y, x + CELL_W, y + CELL_H)).getbbox()
        w = (box[2] - box[0]) if box else DEFAULT_W
        w = max(1, min(CELL_W, w))

        cp = ord(ch)
        entries.append((cp, x, y, w, CELL_H, ch))

    os.makedirs(os.path.dirname(out_png), exist_ok=True)
    atlas.save(out_png, "PNG", optimize=True)

    with open(out_cfg, "w", encoding="utf-8", newline="\n") as f:
        f.write("// 自动生成，勿手改\n")
        f.write(f'// 字形数 {len(entries)}  图集 {ATLAS_W}x{ATLAS_H}  格 {CELL_W}x{CELL_H}\n')
        # default / mono / serif 三个字体共用同一张中文字形图集，
        # 否则 HUD 切到 mono、菜单切到 altfont 时中文会变成空白
        for name, dw in (("default", DEFAULT_W), ("mono", 24), ("serif", 28)):
            f.write(f'font {name} "packages/misc/chars_cn.png" {dw} {CELL_H} 0 {OFFSET_Y} 0 {OFFSET_H}\n')
            f.write("fontskip 0\n")
            for cp, x, y, w, h, ch in entries:
                f.write(f"fontcharat {cp} {x} {y} {w} {h}\t// {ch}\n")

    size_kb = os.path.getsize(out_png) // 1024
    print(f"图集: {out_png}  {ATLAS_W}x{ATLAS_H}  {size_kb} KB")
    print(f"定义: {out_cfg}  字形 {len(entries)} 个  占用 {rows} 行 x {cols} 列")
    print(f"容量上限 {capacity}，剩余 {capacity - len(entries)}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default=DEFAULT_FONT)
    ap.add_argument("--chars", help="语料文件（UTF-8），只生成其中出现的字")
    ap.add_argument("--outdir", default=os.path.join(os.path.dirname(__file__), "..", "out"))
    args = ap.parse_args()

    if args.chars:
        with open(args.chars, encoding="utf-8") as f:
            seen = []
            got = set()
            for line in f:
                for ch in line:
                    if ord(ch) < 32 or ch in got:
                        continue
                    got.add(ch)
                    seen.append(ch)
        charset = seen
    else:
        seen, charset = set(), []
        for ch in base_chars() + gb2312_level1():
            if ch not in seen:
                seen.add(ch)
                charset.append(ch)

    out_png = os.path.abspath(os.path.join(args.outdir, "chars_cn.png"))
    out_cfg = os.path.abspath(os.path.join(args.outdir, "font_cn.cfg"))
    build(charset, args.font, out_png, out_cfg)


if __name__ == "__main__":
    main()