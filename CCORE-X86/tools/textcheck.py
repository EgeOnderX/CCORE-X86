#!/usr/bin/env python3
"""Pixel audit: every gfx_text()/gfx_text_n() call with a literal string must end inside the window.
   8 px per character (the CCORE font).  usage: textcheck.py file.c CLIENT_WIDTH [NAME=VALUE ...]   e.g.  settings.c 304 PX=130"""
import re, sys
path, width = sys.argv[1], int(sys.argv[2])
env = {a.split('=')[0]: int(a.split('=')[1]) for a in sys.argv[3:]}
bad = 0
for ln, line in enumerate(open(path), 1):
    for m in re.finditer(r'gfx_text(_n)?\(\s*([^,]+?)\s*,\s*[^,]+,\s*(.*)', line):
        xs = m.group(2)
        try: x = eval(xs, {}, env)
        except Exception: continue
        rest = m.group(3)
        lits = re.findall(r'"((?:[^"\\]|\\.)*)"', rest)
        if not lits: continue
        n = re.search(r',\s*(\d+)\s*\)\s*;', rest) if m.group(1) else None
        for lit in lits:
            L = len(lit.replace('\\n', '').replace('\\\\', '\\'))
            if n: L = min(L, int(n.group(1)))
            right = x + L * 8
            if right > width:
                bad += 1
                print(f'{path}:{ln}: "{lit}" x={x} len={L} -> right edge {right} > {width}  (over by {right - width}px, max {(width - x) // 8} chars)')
print('OVERFLOWS:', bad)
