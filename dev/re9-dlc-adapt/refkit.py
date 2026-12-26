"""REFramework day-one adaptation helper (standard library only).

py refkit.py snapshot <game_dir> <out.json>            hash exe/dll, list every .pak
py refkit.py snapdiff <old.json> <new.json>            branch 1 (exe same) or branch 2 (exe changed)
py refkit.py assets   <IntegrityCheckBypass.cpp> <out.md>   list byte patterns with line and function
py refkit.py classify <log> [--baseline <good log>]    group log lines, compare with a good run
py refkit.py sigcheck <dump.bin> "<pattern>" [...]     count matches; supports ? and *[n] (up to n bytes)
"""
import hashlib
import json
import re
import sys
from pathlib import Path

GROUPS = [  # first match wins
    ("WRONG_FAMILY", r"injecting .* as native-form '[^']*re_dlc"),
    ("PAK_NOT_INJECTED", r"no archive family matched|slot array holder was empty|already occupied by a real pak"),
    ("PAK_REJECTED", r"hook returned false for string: .*(pak_mods|re_dlc)"),
    ("PAK_ABSENT_PATCH", r"hook returned false for string|Could not read flags from"),
    ("LEGACY_FALLBACK", r"patch_version_(hook|reg_index)"),
    ("HEARTBEAT", r"[Hh]eartbeat"),
    ("NOT_FOUND", r"Could not|[Cc]annot|Failed to|not a conditional branch"),
    ("JOB_GUARD", r"Caught integrity check job|Restored descriptor|Hooked call site"),
    ("PAK_INJECT", r"injecting .* as native-form|injected \d+ custom pak|Cached custom pak|redirecting open"),
    ("PAK_HOOK", r"Found pak_load_(check|patch_load)_function|Created sha3_rsa_code_midhook|Hooked DirectStorage"),
    ("PAK_NAME", r"Pak name:"),
    ("PATCHED", r"Patched|NOP'd out"),
]
# Lines a healthy run of current master contains; several failures are silent, so absence matters.
REQUIRED = {
    "Found pak_load_check_function": "restore_unencrypted_paks",
    "Found pak_load_patch_load_function": "restore_unencrypted_paks (a miss logs no IntegrityCheckBypass error)",
    "Created sha3_rsa_code_midhook": "restore_unencrypted_paks",
    "NOP'd out conditional jump": "restore_unencrypted_paks",
    "Hooked call site at": "immediate_patch_re9 job guard",
    "Pak name: re_chunk_000.pak": "hooks were in place before the engine mounted its paks",
    "Found heartbeat cluster": "re9_heartbeat_bypass (a miss is silent)",
}


def parse(path):
    groups, text, last = {g: [] for g, _ in GROUPS}, [], ""
    for n, raw in enumerate(Path(path).read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        m = re.match(r"\[[\d-]+ ([\d:.]+)\] (?:\[REFramework\] )?\[(\w+)\] (.*)", raw)
        if not m:
            continue
        last = f"{n} {m[1]} {m[3]}"
        text.append(m[3])
        if "[IntegrityCheckBypass]" not in m[3]:
            continue
        msg = m[3].replace("[IntegrityCheckBypass]", "").lstrip(": ")
        for g, rx in GROUPS:
            if re.search(rx, msg):
                groups[g].append((n, m[1], msg))
                break
    return groups, "\n".join(text), last


def normal(msg):
    msg = re.sub(r"[A-Za-z]:\\[^']*\\", "", msg)
    msg = re.sub(r"0x[0-9A-Fa-f]+", "0x#", msg)
    return msg if "Pak name" in msg else re.sub(r"\b\d+\b", "#", msg)


def classify(path, baseline=None):
    groups, text, last = parse(path)
    old = {g: {normal(x[2]) for x in v} for g, v in parse(baseline)[0].items()} if baseline else None
    commit = re.search(r"Commit hash: (\w+)", text)
    print(f"# {path}\ncommit: {commit[1] if commit else '?'}\nlast line: {last[:200]}\n")

    for g, rows in groups.items():
        print(f"== {g}: {len(rows)}")
        if g == "PAK_ABSENT_PATCH":
            print("  (normal: the engine probes patch numbers that do not exist)" if rows else "", end="\n" if rows else "")
            continue
        seen = set()
        for n, t, msg in rows:
            k = normal(msg)
            if k in seen or (g == "PAK_NAME" and "re_dlc" not in msg):
                continue
            seen.add(k)
            tag = "" if old is None or k in old[g] else "NEW "
            print(f"  {tag}{n} {t} {msg[:200]}")
        if old is not None:
            for k in sorted(old[g] - {normal(x[2]) for x in rows}):
                print(f"  GONE {k[:200]}")

    missing = [k for k in REQUIRED if k not in text]
    print("\n== REQUIRED LINES")
    for k, why in REQUIRED.items():
        print(f"  {'MISSING' if k in missing else 'ok     '} {k}  <- {why}")

    new_nf = {normal(x[2]) for x in groups["NOT_FOUND"]} - (old["NOT_FOUND"] if old else set())
    found = []
    if "re_dlc" in last or any("re_dlc" in x[2] for x in groups["PAK_REJECTED"]):
        found.append("A: a DLC pak was rejected or is the last activity (timing only, not proof of cause)")
    if new_nf:
        found.append(f"B: {len(new_nf)} distinct 'not found' message(s) " + ("that the baseline does not have" if old else "- use --baseline, several are normal on RE9"))
    if groups["WRONG_FAMILY"] or groups["PAK_NOT_INJECTED"] or any("pak" in k.lower() or "sha3" in k for k in missing):
        found.append("C: pak pipeline broken" + (" (mods went into a DLC family: base mount was missed)" if groups["WRONG_FAMILY"] else ""))
    if "Found heartbeat cluster" in missing or any("lost" in x[2] for x in groups["HEARTBEAT"]):
        found.append("D: heartbeat never confirmed, or candidates lost")
    print("\n== CLASS\n  " + ("\n  ".join(found) or "no known failure signal"))


def snapshot(game, out):
    game, data = Path(game), {}
    for p in sorted(game.rglob("*")):
        rel = p.relative_to(game).as_posix()
        if not p.is_file() or rel.startswith("_storage_/"):
            continue
        if p.suffix.lower() in (".exe", ".dll"):
            with p.open("rb") as f:
                data[rel] = {"size": p.stat().st_size, "sha256": hashlib.file_digest(f, "sha256").hexdigest()}
        elif p.suffix.lower() == ".pak":
            with p.open("rb") as f:
                data[rel] = {"size": p.stat().st_size, "header": f.read(16).hex()}
    if "re9.exe" not in data:
        raise SystemExit(f"re9.exe not found in {game}")
    Path(out).write_text(json.dumps(data, indent=1), encoding="utf-8")
    print(f"{len(data)} files -> {out}")


def snapdiff(a, b):
    old, new = (json.loads(Path(x).read_text(encoding="utf-8")) for x in (a, b))
    for k in sorted(old.keys() | new.keys()):
        if old.get(k) != new.get(k):
            state = "+" if k not in old else "-" if k not in new else "~"
            print(state, k, old.get(k, {}).get("size", ""), "->", new.get(k, {}).get("size", ""))
    print("BRANCH", "1: re9.exe unchanged" if old["re9.exe"] == new["re9.exe"] else "2: re9.exe changed")


def assets(src, out):
    func, rows = "?", []
    token = r"(?:[0-9A-Fa-f]{2}|\?|\*\[\d+\])"
    for n, line in enumerate(Path(src).read_text(encoding="utf-8").splitlines(), 1):
        if m := re.match(r"\S.*IntegrityCheckBypass::(\w+)\(", line):
            func = m[1]
        for p in re.findall(rf'"({token}(?: {token}){{3,}})"', line):
            tok = p.split()
            wild = [str(i) for i, t in enumerate(tok) if not re.fullmatch("[0-9A-Fa-f]{2}", t)]
            note = "commented out" if line.lstrip().startswith("//") else line.partition(f'{p}"')[2].partition("//")[2].strip()
            rows.append(f"| {n} | {func} | `{p}` | {len(tok)} | {','.join(wild) or '-'} | {note} |")
    head = "| Line | Function | Pattern | Tokens | Wildcard positions | Note |\n|---|---|---|---|---|---|\n"
    Path(out).write_text(head + "\n".join(rows) + "\n", encoding="utf-8")
    print(f"{len(rows)} patterns -> {out}")


def sigcheck(dump, patterns):
    data, bad = Path(dump).read_bytes(), 0
    for p in patterns:
        rx = b""
        for t in p.split():
            g = re.fullmatch(r"\*\[(\d+)\]", t)
            rx += b".{0,%d}?" % int(g[1]) if g else b"." if t == "?" else re.escape(bytes([int(t, 16)]))
        hits = [m.start() for m in re.finditer(b"(?=" + rx + b")", data, re.S)]
        bad += len(hits) != 1
        print(f"{len(hits)} match(es) {'UNIQUE' if len(hits) == 1 else 'CHECK '} {p}\n   offsets: {', '.join(map(hex, hits[:10])) or '-'}")
    return bad


def main(a):
    if len(a) == 3 and a[0] in ("snapshot", "snapdiff", "assets"):
        return globals()[a[0]](a[1], a[2])
    if a[:1] == ["classify"] and (len(a) == 2 or (len(a) == 4 and a[2] == "--baseline")):
        return classify(a[1], a[3] if len(a) == 4 else None)
    if a[:1] == ["sigcheck"] and len(a) > 2:
        return sigcheck(a[1], a[2:])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
