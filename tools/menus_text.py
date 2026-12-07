#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
AssaultCube 菜单文本抽取 / 回写。

抽取：把 config/menus*.cfg 里所有会显示给玩家的文本标记出来，输出 TSV 供翻译
回写：读 TSV 的译文，只替换显示文本那一段，动作部分原样保留

用法:
  python menus_text.py extract --out ui_strings.tsv
  python menus_text.py apply   --table zh.tsv
"""

import argparse
import glob
import io
import os
import re
import sys

COMMANDS = [
    "menuitem", "menutitle", "menuitemcheckbox", "menuitemradio",
    "menuitemslider", "menuitemtextinput", "menuitemmapload",
    "menuitemaltfont", "menuitemimage",
]

# 只处理真正的文本标记，menuitem "" -1 这种空项跳过
CMD_RE = re.compile(r"^(\s*)(" + "|".join(COMMANDS) + r")(\s+)")
# 文本里允许出现的 CubeScript 转义：\t 制表、\i\N 图标、\fN 颜色、\n 换行
ESC_RE = re.compile(r"\\[tinf1ab]")


def read_text(path):
    with io.open(path, "rb") as f:
        raw = f.read()
    for enc in ("utf-8-sig", "utf-8", "gbk", "latin-1"):
        try:
            return raw.decode(enc), enc
        except UnicodeDecodeError:
            continue
    return raw.decode("latin-1"), "latin-1"


def parse_token(line, pos):
    """从 pos 开始读一个显示文本 token，返回 (内容, 起始, 结束, 形式)。"""
    n = len(line)
    while pos < n and line[pos] in " \t":
        pos += 1
    if pos >= n:
        return None
    ch = line[pos]
    if ch == '"':
        i = pos + 1
        while i < n:
            if line[i] == "\\" and i + 1 < n:
                i += 2
                continue
            if line[i] == '"':
                return line[pos + 1:i], pos, i + 1, "quoted"
            i += 1
        return None
    if ch == "[":
        depth = 0
        i = pos
        while i < n:
            if line[i] == "[":
                depth += 1
            elif line[i] == "]":
                depth -= 1
                if depth == 0:
                    return line[pos + 1:i], pos, i + 1, "bracketed"
            i += 1
        return None
    if ch == "(":
        return None  # concat 表达式，不当作字面文本
    # 裸词，读到空白
    m = re.match(r"\S+", line[pos:])
    if m:
        return m.group(0), pos, pos + m.end(), "bare"
    return None


def split_escapes(text):
    """把转义序列与正文分开，翻译时只动正文。"""
    tokens = ESC_RE.findall(text)
    body = ESC_RE.sub("\x00", text)
    return body, tokens


def iter_files(cfg_dir):
    files = sorted(glob.glob(os.path.join(cfg_dir, "menus*.cfg")))
    for path in files:
        text, enc = read_text(path)
        yield path, text, enc


def cmd_extract(cfg_dir, out_path):
    rows = []
    for path, text, enc in iter_files(cfg_dir):
        base = os.path.basename(path)
        for lineno, line in enumerate(text.splitlines(), 1):
            m = CMD_RE.match(line)
            if not m:
                continue
            tok = parse_token(line, m.end())
            if not tok:
                continue
            content, start, end, form = tok
            stripped = content.strip()
            if not stripped:            # 空标签、分隔行
                continue
            if stripped in ("-1", "-2") or stripped.startswith("$"):
                continue
            body, escs = split_escapes(stripped)
            rows.append((base, lineno, form, stripped, "".join(escs), body))

    with io.open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("file\tline\tform\toriginal\tescapes\tbody\t译文\n")
        for r in rows:
            f.write("\t".join(str(x) for x in r) + "\t\n")

    uniq = {r[3] for r in rows}
    print(f"条目 {len(rows)} 条，去重后 {len(uniq)} 条 -> {out_path}")


def cmd_apply(cfg_dir, table_path):
    table = {}
    with io.open(table_path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line.strip():
                continue
            parts = line.split("\t")
            if len(parts) == 7:                 # 抽取出的完整表
                original, zh = parts[3], parts[6]
            elif len(parts) >= 2:               # 简表：原文 <TAB> 译文
                original, zh = parts[0], parts[1]
            else:
                continue
            if zh.strip():
                table[original] = zh.strip()

    total = applied = 0
    for path, text, enc in iter_files(cfg_dir):
        out_lines = []
        changed = False
        for line in text.splitlines(keepends=True):
            body_line = line.rstrip("\r\n")
            eol = line[len(body_line):]
            m = CMD_RE.match(body_line)
            if m:
                tok = parse_token(body_line, m.end())
                if tok:
                    content, start, end, form = tok
                    stripped = content.strip()
                    zh = table.get(stripped)
                    if zh:
                        total += 1
                        # 保留原有的首尾空格，只换正文
                        lead = content[:len(content) - len(content.lstrip())]
                        trail = content[len(content.rstrip()):]
                        new_content = lead + zh + trail
                        if form == "quoted":
                            new_content = new_content.replace('"', '\\"')
                            wrapped = '"' + new_content + '"'
                        elif form == "bracketed":
                            wrapped = "[" + new_content + "]"
                        else:
                            wrapped = new_content
                        body_line = body_line[:start] + wrapped + body_line[end:]
                        applied += 1
                        changed = True
            out_lines.append(body_line + eol)
        if changed:
            with io.open(path, "w", encoding="utf-8", newline="") as f:
                f.write("".join(out_lines))
            print(f"已回写 {os.path.basename(path)}")
    print(f"命中 {applied} / 待处理 {total}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("action", choices=["extract", "apply"])
    ap.add_argument("--cfg", default=os.path.join(os.path.dirname(__file__), "..", "..", "ac-src", "config"))
    ap.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "out", "ui_strings.tsv"))
    ap.add_argument("--table")
    args = ap.parse_args()

    if args.action == "extract":
        cmd_extract(os.path.abspath(args.cfg), os.path.abspath(args.out))
    else:
        if not args.table:
            print("apply 需要 --table", file=sys.stderr)
            return 2
        cmd_apply(os.path.abspath(args.cfg), os.path.abspath(args.table))


if __name__ == "__main__":
    main()