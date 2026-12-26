"""Compare two dumps (REFramework il2cpp_dump.json or `re9kit dump`, in any combination).

py diff_dump.py old.json new.json [--prefix app.] [--profile profiles\\base.txt]
"""
import argparse
import json


def load(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return {k: v for k, v in json.load(f).items() if isinstance(v, dict) and "crc" in v}


def fields(t):
    return {n: (f.get("type", ""), int(f.get("offset_from_fieldptr", "0x0"), 16)) for n, f in (t.get("fields") or {}).items()}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("old")
    ap.add_argument("new")
    ap.add_argument("--prefix", default="app.")
    ap.add_argument("--profile", help="only report types used as roots in this profile, plus everything they reference")
    a = ap.parse_args()
    old, new = load(a.old), load(a.new)

    keep = None
    if a.profile:
        todo = [line.split("|")[2].strip() for line in open(a.profile, encoding="utf-8") if line.count("|") == 6 and not line.lstrip().startswith("#")]
        keep = set()
        for _ in range(4):
            nxt = []
            for t in todo:
                if t in keep or t not in old:
                    continue
                keep.add(t)
                nxt += [x[0] for x in fields(old[t]).values() if x[0].startswith(a.prefix)] + [old[t].get("parent", "")]
            todo = nxt

    def wanted(n):
        return n in keep if keep is not None else n.startswith(a.prefix)

    added = sorted(n for n in new.keys() - old.keys() if n.startswith(a.prefix))
    removed = sorted(n for n in old.keys() - new.keys() if wanted(n))
    print(f"# types: {len(old)} -> {len(new)}; new {len(added)}, removed {len(removed)}")
    for n in added:
        print(f"+ {n}  (parent {new[n].get('parent', '-')})")
    for n in removed:
        print(f"- {n}")

    changed = 0
    for n in sorted(old.keys() & new.keys()):
        if not wanted(n):
            continue
        fo, fn = fields(old[n]), fields(new[n])
        lines = [f"    - {k}: {fo[k][0]}" for k in fo.keys() - fn.keys()]
        lines += [f"    + {k}: {fn[k][0]} @0x{fn[k][1]:x}" for k in fn.keys() - fo.keys()]
        lines += [f"    ~ {k}: {fo[k][0]} @0x{fo[k][1]:x} -> {fn[k][0]} @0x{fn[k][1]:x}" for k in fo.keys() & fn.keys() if fo[k] != fn[k]]
        if lines:
            changed += 1
            print(f"~ {n}  crc {old[n]['crc']} -> {new[n]['crc']}")
            print("\n".join(sorted(lines)))
    print(f"# changed types: {changed}")


if __name__ == "__main__":
    main()
