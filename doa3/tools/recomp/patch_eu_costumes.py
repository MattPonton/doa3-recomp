"""Apply repeatable EUROPE (3.2) costume / TDATA / DOA2U-cloth patches to gen_eu/.

Idempotent: safe to re-run after regenerating src/game/recomp/gen_eu/.
Does three things:
  1. Ensures all 26 EUROPE costume & DOA2U-cloth override functions are defined
     as `sub_XXXXXXXX_gen(void)` in gen_eu/recomp_*.c.
  2. Removes their `P(XXXXXXXX, ...)` wrappers from gen_eu/recomp_probes.c so
     recomp_manual_eu.c provides the single `eu_sub_XXXXXXXX` entry point.
  3. Applies the TDATA table-relocation edits (g_tdata_*) in gen_eu/recomp_0001.c
     and the shared-costume confirm mask hook in gen_eu/recomp_0002.c.
"""
import glob
import os
import re
import sys

GEN_EU = os.path.join(
    os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
    "src", "game", "recomp", "gen_eu",
)

OVERRIDES = [
    "00011980", "00086BF0", "00086D40", "00086DE0",
    "000CCA20", "000CD910", "000CD860", "000D1880",
    "0006DCA0", "000CD1B0", "000CD9A0", "000CCD10",
    "000769B0", "0007DCA0", "000B3A00", "000B3B90",
    "000456F0", "0003B0F0", "0003B820", "00041D90",
    "00043780", "0003DE60", "00043CA0", "0001E080",
    "00040E50", "0004A160",
]


def ensure_gen_defs():
    found = {}
    for path in sorted(glob.glob(os.path.join(GEN_EU, "recomp_[0-9]*.c"))):
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            text = f.read()
        orig = text
        for va in OVERRIDES:
            pat_gen = f"void sub_{va}_gen(void)"
            pat_raw = f"void sub_{va}(void)"
            if pat_gen in text:
                found[va] = (os.path.basename(path), "already _gen")
            elif pat_raw in text:
                text = text.replace(pat_raw, pat_gen, 1)
                found[va] = (os.path.basename(path), "renamed -> _gen")
        if text != orig:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    missing = [va for va in OVERRIDES if va not in found]
    for va in OVERRIDES:
        info = found.get(va, ("MISSING", "ERROR"))
        print(f"  {va}: {info[0]} ({info[1]})")
    if missing:
        sys.exit(f"ERROR: missing override functions in gen_eu: {missing}")


def strip_probes():
    probes_path = os.path.join(GEN_EU, "recomp_probes.c")
    with open(probes_path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    ov_set = set(OVERRIDES)
    removed = 0
    kept = []
    for line in lines:
        m = re.match(r"^P\(([0-9A-Fa-f]{8}),", line)
        if m and m.group(1).upper() in ov_set:
            removed += 1
            continue
        kept.append(line)
    if removed:
        with open(probes_path, "w", encoding="utf-8", newline="\n") as f:
            f.writelines(kept)
    print(f"  recomp_probes.c: removed {removed} probe wrapper(s)")


def replace_once(text, old, new, label):
    if new in text:
        print(f"  [ok] {label} (already applied)")
        return text
    cnt = text.count(old)
    if cnt != 1:
        sys.exit(f"ERROR: {label}: expected 1 match, found {cnt}")
    print(f"  [patch] {label}")
    return text.replace(old, new, 1)


def patch_recomp_0001():
    p = os.path.join(GEN_EU, "recomp_0001.c")
    with open(p, "r", encoding="utf-8", errors="replace") as f:
        text = f.read()

    # Header externs
    ext = (
        '#include "recomp_funcs.h"\n'
        'extern uint32_t g_tdata_names, g_tdata_pairs, g_tdata_tmp, '
        'g_tdata_cap, g_tdata_max_files, g_tdata_pair_dwords;\n'
        'void doa3_tdata_alloc(void);\n'
    )
    if "g_tdata_names" not in text:
        text = replace_once(text, '#include "recomp_funcs.h"\n', ext, "recomp_0001 externs")
    else:
        print("  [ok] recomp_0001 externs (already applied)")

    # 1. sub_00083FB0_gen (load costume files)
    text = replace_once(
        text,
        "    ecx = ZX8(MEM8(ecx + 0x300268));\n"
        "    ecx = (uint32_t)((int32_t)ecx * (int32_t)7);\n"
        "    SET_LO8(eax, LO8(eax) - 0x40);\n"
        "    eax = ZX8(LO8(eax));\n"
        "    ecx = ecx + eax;\n"
        "    eax = ecx * 4 + 0x5B28A8;",
        "    ecx = ZX8(MEM8(ecx + 0x300268));\n"
        "    ecx = (uint32_t)((int32_t)ecx * (int32_t)g_tdata_cap);\n"
        "    SET_LO8(eax, LO8(eax) - 0x40);\n"
        "    eax = ZX8(LO8(eax));\n"
        "    ecx = ecx + eax;\n"
        "    eax = ecx * 4 + g_tdata_pairs;",
        "sub_00083FB0_gen TDATA pairs",
    )

    # 2. sub_00085D30_gen (open TDATA file name)
    text = replace_once(
        text,
        "    eax = eax & 0xFFFF7FFFu;\n"
        "    eax = eax << 4;\n"
        "    eax = eax + 0x5B2B90;",
        "    eax = eax & 0xFFFF7FFFu;\n"
        "    eax = eax << 4;\n"
        "    eax = eax + g_tdata_names;",
        "sub_00085D30_gen TDATA names",
    )

    # 3. sub_00086150 (load costume pair)
    text = replace_once(
        text,
        "    esi = ZX8(MEM8(ecx + 0x300268));\n"
        "    esi = (uint32_t)((int32_t)esi * (int32_t)7);\n"
        "    SET_LO8(eax, LO8(eax) - 0x40);\n"
        "    edx = ZX8(LO8(eax));\n"
        "    esi = esi + edx;\n"
        "    esi = esi * 4 + 0x5B28A8;",
        "    esi = ZX8(MEM8(ecx + 0x300268));\n"
        "    esi = (uint32_t)((int32_t)esi * (int32_t)g_tdata_cap);\n"
        "    SET_LO8(eax, LO8(eax) - 0x40);\n"
        "    edx = ZX8(LO8(eax));\n"
        "    esi = esi + edx;\n"
        "    esi = esi * 4 + g_tdata_pairs;",
        "sub_00086150 TDATA pairs",
    )

    # 4. sub_00086BF0_gen (TDATA scan init)
    text = replace_once(
        text,
        "    PUSH32(esp, edi);\n"
        "    ecx = 0x85;\n"
        "    edi = 0x5B28A8;\n"
        "    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }\n"
        "    edi += ecx * 4; ecx = 0; /* rep stosd */\n"
        "    MEM32(0x5B3BC4) = eax;\n"
        "    MEM32(0x5B3BC8) = eax;\n"
        "    MEM32(0x5B3BCC) = eax;\n"
        "    MEM32(0x5B3BD0) = eax;\n"
        "    MEM16(0x5B3BD4) = LO16(eax);\n"
        "    MEM16(0x5B2B90) = LO16(esi);",
        "    PUSH32(esp, edi);\n"
        "    doa3_tdata_alloc();\n"
        "    ecx = g_tdata_pair_dwords;\n"
        "    edi = g_tdata_pairs;\n"
        "    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }\n"
        "    edi += ecx * 4; ecx = 0; /* rep stosd */\n"
        "    MEM32(0x5B3BC4) = eax;\n"
        "    MEM32(0x5B3BC8) = eax;\n"
        "    MEM32(0x5B3BCC) = eax;\n"
        "    MEM32(0x5B3BD0) = eax;\n"
        "    MEM16(0x5B3BD4) = LO16(eax);\n"
        "    MEM16(g_tdata_names) = LO16(esi);",
        "sub_00086BF0_gen TDATA alloc/init",
    )

    # 5. sub_00086C40 (TDATA scan loop: tmp, cap, max_files, names)
    text = replace_once(
        text,
        "loc_00086C86: ;\n"
        "    eax = 0x5B3B9C;\n"
        "    ecx = 7;",
        "loc_00086C86: ;\n"
        "    eax = g_tdata_tmp + 4;\n"
        "    ecx = g_tdata_cap;",
        "sub_00086C40 TDATA tmp/cap",
    )
    text = replace_once(
        text,
        "    esp = esp + 4;\n"
        "    if (CMP_AE(LO16(esi), 0x100)) goto loc_00086CF3; /* jae: above or equal (unsigned >=) */",
        "    esp = esp + 4;\n"
        "    if (CMP_AE(LO16(esi), g_tdata_max_files)) goto loc_00086CF3; /* jae: above or equal (unsigned >=) */",
        "sub_00086C40 TDATA max_files",
    )
    text = replace_once(
        text,
        "    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */\n"
        "    edx = edx + 0x5B2B90;",
        "    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */\n"
        "    edx = edx + g_tdata_names;",
        "sub_00086C40 TDATA names",
    )

    # 6. sub_00086D40_gen (TDATA scan single filename: max_files, tmp, cap)
    text = replace_once(
        text,
        "loc_00086D40: ;\n"
        "    esp = esp - 8;\n"
        "    if (CMP_AE(LO16(ebx), 0x100)) goto loc_00086DD2; /* jae: above or equal (unsigned >=) */",
        "loc_00086D40: ;\n"
        "    esp = esp - 8;\n"
        "    if (CMP_AE(LO16(ebx), g_tdata_max_files)) goto loc_00086DD2; /* jae: above or equal (unsigned >=) */",
        "sub_00086D40_gen TDATA max_files",
    )
    text = replace_once(
        text,
        "    esp = esp + 0xC;\n"
        "    esi = 0x5B3B98;\n"
        "    ecx = 0; /* xor self */",
        "    esp = esp + 0xC;\n"
        "    esi = g_tdata_tmp;\n"
        "    ecx = 0; /* xor self */",
        "sub_00086D40_gen TDATA tmp",
    )
    text = replace_once(
        text,
        "    ecx++;\n"
        "    esi = esi + 6;\n"
        "    if (CMP_L(ecx, 7)) goto loc_00086D84; /* jl: less (signed <) */",
        "    ecx++;\n"
        "    esi = esi + 6;\n"
        "    if (CMP_L(ecx, g_tdata_cap)) goto loc_00086D84; /* jl: less (signed <) */",
        "sub_00086D40_gen TDATA cap",
    )

    with open(p, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def patch_recomp_0002():
    p = os.path.join(GEN_EU, "recomp_0002.c")
    with open(p, "r", encoding="utf-8", errors="replace") as f:
        text = f.read()

    ext = (
        '#include "recomp_funcs.h"\n'
        'uint32_t doa3_costume_confirm_mask(uint32_t cursor, uint32_t port);\n'
    )
    if "doa3_costume_confirm_mask" not in text:
        text = replace_once(text, '#include "recomp_funcs.h"\n', ext, "recomp_0002 extern")
    else:
        print("  [ok] recomp_0002 extern (already applied)")

    text = replace_once(
        text,
        "loc_000CB8DF: ;\n"
        "    if (TEST_Z(MEM16(ebx * 8 + 0x972C6E), 0xD10)) goto loc_000CB929; /* je: equal / zero */",
        "loc_000CB8DF: ;\n"
        "    if (TEST_Z(MEM16(ebx * 8 + 0x972C6E), doa3_costume_confirm_mask(ebp, ebx))) goto loc_000CB929;",
        "sub_000CB800 confirm mask",
    )

    with open(p, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def main():
    print("Patching gen_eu/ for EUROPE costumes & DOA2U cloth...")
    ensure_gen_defs()
    strip_probes()
    patch_recomp_0001()
    patch_recomp_0002()
    print("Done.")


if __name__ == "__main__":
    main()
