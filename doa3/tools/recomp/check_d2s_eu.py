"""Check that all d2s*.c/h and DOA2U stage .c files are EUROPE-safe.

Verifies:
  1. Every `sub_XXXXXXXX` called in d2s*.c/h and stage .c files has an entry in
     d2s_guest.h.
  2. No unwrapped DOA3 static VA literal (0x1B0000..0xCABFFF) appears inside
     MEM*(...) / XBOX_PTR(...) or a DOA3 `#define A_* / D2S_* / RS_* / G_* / W_* / D3_*`.

Exit code 0 if clean, 1 if any unmapped symbol or unwrapped VA is found.
"""
import glob
import os
import re
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
RECOMP = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "..", "src", "game", "recomp"))
SKIP = {
    "recomp_manual.c", "recomp_manual_eu.c", "recomp_dsound.c",
    "recomp_dispatch.h", "recomp_types.h", "d2s_guest.h",
}
NON_VA_NAMES = {"SLOT_XPR_SIZE", "SW_HI", "SW_LO", "D2S_SW_HI", "D2S_SW_LO"}
MEM_CALL_RE = re.compile(r"\b(MEM(?:8|16|32|F|S8|S16|S32)|XBOX_PTR)\s*\(")
HEX_LIT_RE = re.compile(r"\b0x([0-9A-Fa-f]{5,8})[uU]?\b")
SUB_RE = re.compile(r"\bsub_([0-9A-Fa-f]{8}(?:_gen)?)\b")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    text = re.sub(r"//.*", "", text)
    return text


def main():
    guest_h = open(os.path.join(RECOMP, "d2s_guest.h"), encoding="utf-8", errors="replace").read()
    mapped_subs = set(m.upper() for m in re.findall(r"#define\s+sub_([0-9A-Fa-f]{8}(?:_gen)?)\(\)", guest_h))

    files = sorted(
        f for f in glob.glob(os.path.join(RECOMP, "*.[ch]"))
        if os.path.basename(f) not in SKIP
    )

    errors = []
    for path in files:
        bn = os.path.basename(path)
        raw = open(path, encoding="utf-8", errors="replace").read()
        clean = strip_comments(raw)
        lines = clean.splitlines()

        for lineno, line in enumerate(lines, 1):
            # 1. Check sub_XXXXXXXX calls
            for m in SUB_RE.finditer(line):
                va = m.group(1).upper()
                if va not in mapped_subs:
                    errors.append(f"{bn}:{lineno}: unmapped sub_{va} (add to d2s_guest.h)")

            # 2. Check #define DOA3 VAs
            md = re.match(r"^\s*#\s*define\s+(\w+)\s+(.+)$", line)
            if md:
                name, rhs = md.group(1), md.group(2).strip()
                if name not in NON_VA_NAMES and "D2S_VA" not in rhs and "DOA3_VA" not in rhs and "D3S(" not in rhs:
                    if name.startswith(("A_", "D2S_", "G_", "W_", "D3_")) or (name.startswith("RS_") and re.search(r"0x1[Ee][AaBb]", rhs)):
                        hm = HEX_LIT_RE.search(rhs)
                        if hm and 0x001B0000 <= int(hm.group(1), 16) < 0x00CAC000:
                            errors.append(f"{bn}:{lineno}: unwrapped DOA3 #define {name} = {rhs}")
                continue

            # 3. Check raw MEM*(0x...) / XBOX_PTR(0x...)
            i = 0
            while True:
                mm = MEM_CALL_RE.search(line, i)
                if not mm:
                    break
                depth = 1
                j = mm.end()
                while j < len(line) and depth > 0:
                    if line[j] == "(":
                        depth += 1
                    elif line[j] == ")":
                        depth -= 1
                    j += 1
                arg = line[mm.end():j - 1]
                for hm in HEX_LIT_RE.finditer(arg):
                    prefix = arg[:hm.start()]
                    if re.search(r"(?:D2S_VA|DOA3_VA)\s*\(\s*$", prefix):
                        continue
                    v = int(hm.group(1), 16)
                    if 0x001B0000 <= v < 0x00CAC000:
                        errors.append(f"{bn}:{lineno}: unwrapped DOA3 literal 0x{hm.group(1)} inside {mm.group(1)}(...)")
                i = j

    if errors:
        print(f"check_d2s_eu.py: {len(errors)} issue(s) found:")
        for e in errors[:50]:
            print("  " + e)
        if len(errors) > 50:
            print(f"  ... and {len(errors) - 50} more")
        return 1

    print(f"check_d2s_eu.py: OK ({len(files)} files checked, {len(mapped_subs)} mapped sub_* calls, 0 issues)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
