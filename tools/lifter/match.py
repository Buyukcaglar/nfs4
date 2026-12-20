"""Finds routines of one exe in another by their code with relocated addresses and call targets masked.

usage: python -I tools/lifter/match.py <from exe> <to exe> <address>...
Prints, for each address, every place in the second exe with the same instructions (best first).
Used to carry addresses known in NFS3's exe over to NFS4's.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analysis  # noqa: E402


def words(an, e, limit=400):
    """The routine's straight-line instructions from its entry, operands without addresses"""
    out, a = [], e
    while len(out) < limit:
        ins = an.decode(a)
        if ins is None:
            break
        mn = ins.mn
        ops = []
        for o in ins.ops:
            if o[0] == "r":
                ops.append(o[1])
            elif o[0] == "i":
                ops.append("rel" if mn == "call" or mn.startswith("j") or ins.imm_reloc else o[1])
            else:
                ops.append((o[1:5], "abs" if ins.disp_reloc else o[5], o[6]))
        out.append((mn, tuple(ops)))
        a = ins.next
        if mn in ("ret", "int3"):
            break
    return out


def main():
    analysis.PATCHES = []
    src = analysis.Analysis(analysis.Image(sys.argv[1]))
    dst = analysis.analyse(sys.argv[2])
    sigs = {e: words(dst, e) for e in dst.functions}
    first = {}
    for e, s in sigs.items():
        first.setdefault(tuple(s[:3]), []).append(e)
    for arg in sys.argv[3:]:
        a = int(arg, 16)
        s = words(src, a)
        best = []
        for e in sigs:
            d = sigs[e]
            n = 0
            while n < min(len(s), len(d)) and s[n] == d[n]:
                n += 1
            bag = len(set(s) & set(d)) / max(1, len(set(s) | set(d)))
            best.append((n / len(s), bag, e, n))
        best.sort(key=lambda t: (-max(t[0], t[1]), t[2]))
        print(f"{a:#x} ({len(s)} instructions): " + "; ".join(
            f"{e:#x} prefix {n}/{len(s)} similarity {b:.2f}" for p, b, e, n in best[:3]))


if __name__ == "__main__":
    main()
