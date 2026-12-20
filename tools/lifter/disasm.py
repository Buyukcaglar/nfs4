"""Disassembles one routine of an exe with strings and call targets: disasm.py <exe> <address> [--linear N] | --refs <address>"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analysis  # noqa: E402

analysis.PATCHES = []
img = analysis.Image(sys.argv[1])
an = analysis.Analysis(img)


def text(a):
    for _, va, size, data, _ in img.sections:
        if va <= a < va + len(data):
            s = data[a - va:a - va + 60].split(b"\0")[0]
            if len(s) >= 3 and all(32 <= b < 127 for b in s):
                return s.decode()
    return None


if sys.argv[2] == "--refs":
    an = analysis.analyse(sys.argv[1])
    want = {int(x, 16) for x in sys.argv[3:]}
    owner = {}
    for e in sorted(an.functions):
        for a in an.functions[e]:
            owner.setdefault(a, e)
    for a, i in sorted(an.ins.items()):
        for o in i.ops:
            v = o[1] if o[0] == "i" else o[5] if o[0] == "m" else None
            if v in want:
                print(f"{a:#x} in {owner.get(a, 0):#x}: {i.text}")
                break
    sys.exit()
a = int(sys.argv[2], 16)
n = int(sys.argv[4]) if len(sys.argv) > 4 else 400
far = a
for _ in range(n):
    i = an.decode(a)
    if i is None:
        break
    note = ""
    for o in i.ops:
        v = o[1] if o[0] == "i" else o[5] if o[0] == "m" else None
        if v in img.imports:
            note = " ; " + "!".join(img.imports[v])
        elif v and text(v) and (i.imm_reloc or i.disp_reloc):
            note = f' ; "{text(v)}"'
    print(f"{a:#x}  {i.text}{note}")
    if i.mn.startswith("j") and i.ops[0][0] == "i":
        far = max(far, i.ops[0][1])
    a = i.next
    if i.mn == "ret" and a > far and len(sys.argv) <= 4:
        break
