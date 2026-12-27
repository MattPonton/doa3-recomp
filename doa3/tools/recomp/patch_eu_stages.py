"""Idempotently patch doa3/src/game/recomp/gen_eu/ for EUROPE DOA2U stages & Sparring.

Applies:
  1. Renames all 63 stage/Sparring overridden EU functions in gen_eu/recomp_*.c
     to sub_XXXXXXXX_gen and strips their wrappers from gen_eu/recomp_probes.c.
  2. Relocates the 10 stage tables + g_d2s_hscale across gen_eu/recomp_*.c:
     g_stage_rows, g_sprite_rects, g_stage_cams, g_stage_rooms, g_i3dl2_rooms,
     g_stage_envs, g_tier_partner, g_trans_defs, g_file_ids_high, g_tag_jumpins.
  3. Expands the stage slot .dat buffer (0x48000 -> 0x100000, 0x88000 -> 0x140000).
  4. Adds the 5 Stage Select variant-array bounds checks (>= 0x10 ? 0).
  5. Applies all targeted d2s_* / nk_* / cursor / cliff-throw edits in
     recomp_0001.c and recomp_0002.c.
"""
import glob
import os
import re
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
GEN_EU = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "..", "src", "game", "recomp", "gen_eu"))

OVERRIDES_EU = [
    "00012B60", "00016860", "00189E10",
    "00021D00", "00051130", "00051770", "00076D00", "00077240", "00077580",
    "00077920", "00077C70", "0007DFB0", "0007E150", "0007F060", "000833D0",
    "00085D30", "00098290", "00099B90", "00099C80", "00099E50", "000A2050",
    "000A2950", "000A2C40", "000A70C0", "000A78F0", "000A7AD0", "000A8650",
    "000AB680", "000ABC20", "000ABC80", "000AC090", "000AE4D0", "000AE8A0",
    "000B14E0", "000B52D0", "000B73C0", "000B9380", "000B9BC0", "000BC770",
    "000BC8C0", "000BDA70", "000CB3B0", "000CD6C0", "000CD800", "000CD830",
    "000D3650", "000D6660", "000D7720", "000D8470", "000D8530", "000DBAD0",
    "000DBEB0", "000DC860", "000DCD30", "000DCF60", "000DDE80", "000E8220",
    "000E8520", "000E8A00", "000E8D50", "000E8DF0", "000E8EF0", "000E8F60",
    "0017ECF0", "00181010", "00181880", "001C8330", "00049B80",
]


def patch_once(text, old, new, label):
    if new in text:
        print(f"  [ok]    {label} (already patched)")
        return text
    cnt = text.count(old)
    if cnt != 1:
        raise RuntimeError(f"Patch '{label}' expected 1 match, found {cnt}")
    print(f"  [patch] {label}")
    return text.replace(old, new, 1)


def rename_overrides_and_strip_probes():
    c_files = sorted(glob.glob(os.path.join(GEN_EU, "recomp_[0-9]*.c")))
    texts = {p: open(p, encoding="utf-8").read() for p in c_files}
    dirty = set()
    renamed = 0
    for va in OVERRIDES_EU:
        found = False
        for p, txt in texts.items():
            if f"void sub_{va}_gen(void)" in txt:
                found = True
                break
            pat = f"void sub_{va}(void)"
            if pat in txt:
                texts[p] = txt.replace(pat, f"void sub_{va}_gen(void)", 1)
                dirty.add(p)
                renamed += 1
                found = True
                break
        if not found:
            raise RuntimeError(f"EU function sub_{va} not found in gen_eu/recomp_*.c")
    for p in dirty:
        open(p, "w", encoding="utf-8", newline="").write(texts[p])
    print(f"  Overrides: {len(OVERRIDES_EU)} verified ({renamed} newly renamed -> _gen)")

    probes_path = os.path.join(GEN_EU, "recomp_probes.c")
    probes = open(probes_path, encoding="utf-8").read()
    lines = probes.splitlines(keepends=True)
    ov_set = set(OVERRIDES_EU)
    out = []
    removed = 0
    for line in lines:
        m = re.match(r"^P\(([0-9A-Fa-f]{8}),", line)
        if m and m.group(1).upper() in ov_set:
            out.append(f"/* 0x{m.group(1).upper()}: overridden in recomp_manual_eu.c (Phase B) */\n")
            removed += 1
        else:
            out.append(line)
    if removed:
        open(probes_path, "w", encoding="utf-8", newline="").write("".join(out))
    print(f"  recomp_probes.c: removed {removed} probe wrapper(s)")


def relocate_tables_all():
    c_files = sorted(glob.glob(os.path.join(GEN_EU, "recomp_[0-9]*.c")))
    # Table specs: (extern_decl, regex_replacer_fn)
    sprite_lo = 0x3053B8
    sprite_hi = 0x3053B8 + 0x616 * 12  # 0x309CC0

    def repl_sprite(m):
        v = int(m.group(1), 16)
        if sprite_lo <= v < sprite_hi:
            off = v - sprite_lo
            return "g_sprite_rects" if off == 0 else f"(g_sprite_rects + 0x{off:X})"
        return m.group(0)

    def repl_stage_rows(m):
        v = int(m.group(1), 16)
        off = v - 0x29D370
        if 0 <= off <= 15:
            return "g_stage_rows" if off == 0 else f"(g_stage_rows + {off})"
        return m.group(0)

    def repl_stage_rooms(m):
        v = int(m.group(1), 16)
        off = v - 0x29A4E8
        if off == 0:
            return "g_stage_rooms"
        if off == 4:
            return "(g_stage_rooms + 4u)"
        return m.group(0)

    for p in c_files:
        bn = os.path.basename(p)
        txt = open(p, encoding="utf-8").read()
        orig = txt
        need = set()

        # Simple single-base tables
        simple = [
            ("0x3ED368", "g_stage_cams", "extern uint32_t g_stage_cams;"),
            ("0x3ED1DC", "(g_stage_cams - 0x18Cu)", "extern uint32_t g_stage_cams;"),
            ("0x2D48B8", "g_i3dl2_rooms", "extern uint32_t g_i3dl2_rooms;"),
            ("0x304548", "g_stage_envs", "extern uint32_t g_stage_envs, g_stage_env_last;"),
            ("0x300218", "g_tier_partner", "extern uint32_t g_tier_partner, g_tier_partner_last;"),
            ("0x220598", "g_trans_defs", "extern uint32_t g_trans_defs;"),
            ("0x3031F8", "g_file_ids_high", "extern uint32_t g_file_ids_high;"),
            ("0x2202E0", "g_tag_jumpins", "extern uint32_t g_tag_jumpins;"),
        ]
        for hx, sym, decl in simple:
            txt2, n = re.subn(rf"\b{hx}u?\b", sym, txt)
            if n:
                txt = txt2
                need.add(decl)

        # g_stage_rows (+0..+15)
        txt2, n = re.subn(r"\b0x(29D37[0-9A-Fa-f])u?\b", repl_stage_rows, txt)
        if txt2 != txt:
            txt = txt2
            need.add("extern uint32_t g_stage_rows;")

        # g_stage_rooms (+0, +4)
        txt2, n = re.subn(r"\b0x(29A4E[8C])u?\b", repl_stage_rooms, txt)
        if txt2 != txt:
            txt = txt2
            need.add("extern uint32_t g_stage_rooms;")

        # g_sprite_rects ([0x3053B8, 0x309CC0))
        txt2 = re.sub(r"\b0x(30[5-9][0-9A-Fa-f]{3})u?\b", repl_sprite, txt)
        if txt2 != txt:
            txt = txt2
            need.add("extern uint32_t g_sprite_rects;")

        # g_d2s_hscale: MEMF(0x251B9C) -> g_d2s_hscale
        txt2, n = re.subn(r"\bMEMF\(0x251B9Cu?\)", "g_d2s_hscale", txt)
        if n:
            txt = txt2
            need.add("extern float g_d2s_hscale;")

        # Add needed extern decls after #include "recomp_funcs.h"
        add_decls = [d for d in sorted(need) if d not in txt]
        if add_decls:
            anchor = '#include "recomp_funcs.h"\n'
            assert anchor in txt, f"Missing recomp_funcs.h in {bn}"
            txt = txt.replace(anchor, anchor + "\n".join(add_decls) + "\n", 1)

        if txt != orig:
            open(p, "w", encoding="utf-8", newline="").write(txt)
            print(f"  [reloc] {bn}: {len(need)} table(s) ({', '.join(d.split()[-1].rstrip(';') for d in sorted(need))})")


def patch_recomp_0001():
    p = os.path.join(GEN_EU, "recomp_0001.c")
    txt = open(p, encoding="utf-8").read()

    # Extern declarations for custom calls in recomp_0001.c
    ext_anchor = '#include "recomp_funcs.h"\n'
    ext_block = (
        '/* Phase B: DOA2U stages custom hooks (EUROPE) */\n'
        'extern uint32_t g_tier_partner, g_tier_partner_last;\n'
        'extern uint32_t g_stage_envs, g_stage_env_last;\n'
        'uint32_t d2s_start_row(uint32_t id);\n'
        'void d2s_before_load(uint32_t id);\n'
        'int d2s_trans_index(int tier);\n'
        'int d2s_fall_damage(uint32_t f);\n'
        'int d2s_immediate_switch(void);\n'
        'int d2s_switch_waits(void);\n'
        'int d2s_stage_fall_throw_off(void);\n'
        'void d2s_jump_anchor_for(uint32_t j);\n'
        'int d2s_prop_reaction(uint32_t f);\n'
        'int d2s_move_bounds(uint32_t *begin, uint32_t *end);\n'
        'int d2s_secondary(void);\n'
        'int nk_fall_band(uint32_t f);\n'
        'int nk_fall_kept(uint32_t f);\n'
        'int d2s_fall_kept(uint32_t f);\n'
        'int nk_stage_fall_throw_off(void);\n'
        'void d2s_slam_wall_seen(uint32_t player);\n'
        'int d2s_low_rail(uint32_t type);\n'
        'int d2s_rail_stage(void);\n'
        'int d2s_danger_stage(void);\n'
    )
    if "/* Phase B: DOA2U stages custom hooks (EUROPE) */" not in txt:
        txt = txt.replace(ext_anchor, ext_anchor + ext_block, 1)
        print("  [patch] recomp_0001.c stage externs")

    # 1. Start rows (5 sites: 00076130, 0007A220, 0007AA2E, 0007C3C0, 0007C400)
    # Replace ONLY the fallback branch (esi/edx = 0x304560) with d2s_start_row(LO8(eax)),
    # matching gen/recomp_0001.c so DOA3 stages 0x32..0x4D keep their normal multi-spawn rows.
    def patch_start_rows(s):
        # Clean up earlier buggy join-label placement if present
        s = re.sub(
            r"\n    (?:esi|edx) = d2s_start_row\(LO8\(eax\)\); /\* Phase B: DOA2U start row \*/",
            "",
            s
        )
        pat_esi = re.compile(
            r"(    esi = esi \* 8 \+ 0x3042F0;\n"
            r"    goto loc_([0-9A-F]{8});\n\n"
            r"loc_[0-9A-F]{8}: ;\n)"
            r"    esi = 0x304560;"
        )
        s2, n1 = pat_esi.subn(
            r"\1    esi = d2s_start_row(LO8(eax)); /* Phase B: DOA2U start row (fallback) */",
            s
        )
        pat_edx = re.compile(
            r"(    edx = edx \* 8 \+ 0x3042F0;\n"
            r"    goto loc_([0-9A-F]{8});\n\n"
            r"loc_[0-9A-F]{8}: ;\n)"
            r"    edx = 0x304560;"
        )
        s3, n2 = pat_edx.subn(
            r"\1    edx = d2s_start_row(LO8(eax)); /* Phase B: DOA2U start row (fallback) */",
            s2
        )
        if "d2s_start_row(LO8(eax)); /* Phase B: DOA2U start row (fallback) */" in s:
            print("  [ok]    recomp_0001.c d2s_start_row (already patched)")
            return s
        assert n1 == 4 and n2 == 1, f"Expected 4 esi + 1 edx start_row sites, got {n1} + {n2}"
        print(f"  [patch] recomp_0001.c d2s_start_row ({n1} esi + {n2} edx)")
        return s3

    txt = patch_start_rows(txt)

    # 2. g_tier_partner_last (2 sites: sub_00076C40, sub_00076D00_gen)
    txt = patch_once(
        txt,
        "loc_00076CBE: ;\n    eax++;\n    if (CMP_LE(eax, 0x4D)) goto loc_00076CB3;",
        "loc_00076CBE: ;\n    eax++;\n    if (CMP_LE(eax, g_tier_partner_last)) goto loc_00076CB3;",
        "sub_00076C40 g_tier_partner_last"
    )
    txt = patch_once(
        txt,
        "loc_00076EE9: ;\n    eax++;\n    if (CMP_B(eax, 0x4E)) goto loc_00076EE1;",
        "loc_00076EE9: ;\n    eax++;\n    if (CMP_B(eax, g_tier_partner_last + 1u)) goto loc_00076EE1;",
        "sub_00076D00_gen g_tier_partner_last"
    )

    # 3. g_stage_env_last (6 sites right before g_stage_envs)
    env_sites = [
        ("loc_0007B9F1: ;\n    if (CMP_A(LO8(eax), 0x4D)) goto loc_0007BA02;",
         "loc_0007B9F1: ;\n    if (CMP_A(LO8(eax), g_stage_env_last)) goto loc_0007BA02;",
         "sub_0007B820_gen g_stage_env_last"),
        ("loc_0007BD7C: ;\n    if (CMP_A(LO8(eax), 0x4D)) goto loc_0007BD96;",
         "loc_0007BD7C: ;\n    if (CMP_A(LO8(eax), g_stage_env_last)) goto loc_0007BD96;",
         "sub_0007BC10 g_stage_env_last"),
        ("loc_0007BE58: ;\n    if (CMP_A(LO8(eax), 0x4D)) goto loc_0007BE6B;",
         "loc_0007BE58: ;\n    if (CMP_A(LO8(eax), g_stage_env_last)) goto loc_0007BE6B;",
         "sub_0007BE50_gen g_stage_env_last"),
        ("loc_0007BEE8: ;\n    if (CMP_A(LO8(eax), 0x4D)) goto loc_0007BF51;",
         "loc_0007BEE8: ;\n    if (CMP_A(LO8(eax), g_stage_env_last)) goto loc_0007BF51;",
         "sub_0007BEE0_gen g_stage_env_last"),
        ("loc_0007BF66: ;\n    if (CMP_A(LO8(eax), 0x4D)) goto loc_0007BF79;",
         "loc_0007BF66: ;\n    if (CMP_A(LO8(eax), g_stage_env_last)) goto loc_0007BF79;",
         "sub_0007BF60_gen g_stage_env_last"),
        ("loc_000810CD: ;\n    if (CMP_A(LO8(ecx), 0x4D)) goto loc_000810DE;",
         "loc_000810CD: ;\n    if (CMP_A(LO8(ecx), g_stage_env_last)) goto loc_000810DE;",
         "sub_000810A0_gen g_stage_env_last"),
    ]
    for old, new, lbl in env_sites:
        txt = patch_once(txt, old, new, lbl)

    # 4. Buffer-size expansions (rollback.485: 0x48000 -> 0x100000, 0x88000 -> 0x140000)
    txt = patch_once(
        txt,
        "    MEM32(edi + 8) = 0x48000;",
        "    MEM32(edi + 8) = 0x100000; /* Phase B: DOA2U stage .dat cap */",
        "sub_00083FB0_gen dat preload cap"
    )
    txt = patch_once(
        txt,
        "    PUSH32(esp, 0x88000);",
        "    PUSH32(esp, 0x140000); /* Phase B: DOA2U stage slot block */",
        "sub_0008ABB0 slot block size"
    )
    txt = patch_once(
        txt,
        "    eax = eax + 0x48000;",
        "    eax = eax + 0x100000; /* Phase B: work area after 0x100000 .dat */",
        "sub_0008ABB0 work area offset"
    )

    # 5. d2s_before_load (sub_00086210_gen)
    txt = patch_once(
        txt,
        "loc_00086210: ;\n    /* cmp LO8(eax), 0x32 - flags set for next jcc */",
        "loc_00086210: ;\n    { uint32_t _r[3] = { eax, ecx, edx }; d2s_before_load(LO8(eax)); eax = _r[0]; ecx = _r[1]; edx = _r[2]; }\n    /* cmp LO8(eax), 0x32 - flags set for next jcc */",
        "sub_00086210_gen d2s_before_load"
    )

    # 6. d2s_fall_damage (sub_000A6A00_gen)
    txt = patch_once(
        txt,
        "loc_000A6A00: ;\n    eax = ZX8(MEM8(0xC148DD));",
        "loc_000A6A00: ;\n    { int _d = d2s_fall_damage(ecx); if (_d >= 0) { SET_LO8(eax, (uint8_t)_d); esp += 4; return; } }\n    eax = ZX8(MEM8(0xC148DD));",
        "sub_000A6A00_gen d2s_fall_damage"
    )

    # 7. d2s_jump_anchor_for (sub_000A70C0_gen)
    txt = patch_once(
        txt,
        "loc_000A72C0: ;\n    if (CMP_EQ(MEM8(0x96D892), 0xFF)) goto loc_000A7332;",
        "loc_000A72C0: ;\n    d2s_jump_anchor_for(ebx);\n    if (CMP_EQ(MEM8(0x96D892), 0xFF)) goto loc_000A7332;",
        "sub_000A70C0_gen d2s_jump_anchor_for"
    )

    # 8. d2s_immediate_switch & d2s_switch_waits (sub_000A73E0_gen)
    txt = patch_once(
        txt,
        "loc_000A7512: ;\n    if (CMP_EQ(LO8(eax), 0x29)) goto loc_000A754A;",
        "loc_000A7512: ;\n    if (CMP_EQ(LO8(eax), 0x29) || d2s_immediate_switch()) goto loc_000A754A;",
        "sub_000A73E0_gen d2s_immediate_switch"
    )
    txt = patch_once(
        txt,
        "loc_000A751F: ;\n    ecx = esi;",
        "loc_000A751F: ;\n    if (d2s_switch_waits()) goto loc_000A77E3;\n    ecx = esi;",
        "sub_000A73E0_gen d2s_switch_waits"
    )

    # 9. nk_fall_band (sub_000A78F0_gen)
    txt = patch_once(
        txt,
        "loc_000A7960: ;\n    if (CMP_EQ(MEM8(ebp + 1), 0xF)) goto loc_000A79F2;",
        "loc_000A7960: ;\n    if (CMP_EQ(MEM8(ebp + 1), 0xF) && !nk_fall_band(edi)) goto loc_000A79F2;",
        "sub_000A78F0_gen nk_fall_band"
    )

    # 10. d2s_prop_reaction & d2s_secondary (sub_000A7AD0_gen)
    txt = patch_once(
        txt,
        "loc_000A7B04: ;\n    ecx = ZX8(MEM8(0xC148DD));\n    SET_LO8(eax, MEM8(ecx + 0x59DAC4));\n    ecx = ZX8(LO8(eax));",
        "loc_000A7B04: ;\n    ecx = ZX8(MEM8(0xC148DD));\n    SET_LO8(eax, MEM8(ecx + 0x59DAC4));\n    if (d2s_prop_reaction(ebx) || d2s_secondary()) goto loc_000A7B2E;\n    ecx = ZX8(LO8(eax));",
        "sub_000A7AD0_gen d2s_prop_reaction/secondary #1"
    )
    txt = patch_once(
        txt,
        "loc_000A7D22: ;\n    eax = ZX8(LO8(ecx));\n    eax = eax + 0xFFFFFFC9u;",
        "loc_000A7D22: ;\n    if (d2s_prop_reaction(ebx)) goto loc_000A7F30;\n    eax = ZX8(LO8(ecx));\n    eax = eax + 0xFFFFFFC9u;",
        "sub_000A7AD0_gen d2s_prop_reaction #2"
    )

    # 11. d2s_trans_index (sub_000A84B0)
    txt = patch_once(
        txt,
        "loc_000A84ED: ;\n    eax = ZX8(MEM8(0xC148DB));\n    PUSH32(esp, esi);",
        "loc_000A84ED: ;\n    eax = (uint32_t)d2s_trans_index(MEM8(0xC148DB));\n    PUSH32(esp, esi);",
        "sub_000A84B0 d2s_trans_index"
    )

    # 12. sub_000A8C50 (d2s_slam_wall_seen, d2s_danger_stage, d2s_secondary, nk_fall_kept/d2s_fall_kept)
    txt = patch_once(
        txt,
        "loc_000A8C79: ;\n    esi = ZX8(MEM8(0xC148DD));\n    SET_LO8(eax, MEM8(esi + 0x59DAC4));\n    ecx = ZX8(LO8(eax));",
        "loc_000A8C79: ;\n    esi = ZX8(MEM8(0xC148DD));\n    SET_LO8(eax, MEM8(esi + 0x59DAC4));\n    d2s_slam_wall_seen(edi);\n    if (d2s_danger_stage()) goto loc_000A8CA7;\n    ecx = ZX8(LO8(eax));",
        "sub_000A8C50 d2s_slam_wall_seen/danger"
    )
    txt = patch_once(
        txt,
        "    eax = esi + -55;\n    if (CMP_A(eax, 0x15)) goto loc_000A8DCD;",
        "    eax = esi + -55;\n    if (d2s_secondary()) goto loc_000A8DA7;\n    if (CMP_A(eax, 0x15)) goto loc_000A8DCD;",
        "sub_000A8C50 d2s_secondary"
    )
    txt = patch_once(
        txt,
        "    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */\n"
        "    PUSH32(esp, 0); sub_000ABC20(); /* call 0x000ABC20 */\n\n"
        "loc_000A8DDC: ;\n"
        "    esp = esp + 4;\n"
        "    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_000A8DF9;",
        "    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */\n"
        "    if (d2s_danger_stage()) SET_LO8(eax, 1);\n"
        "    else { PUSH32(esp, 0); sub_000ABC20(); } /* call 0x000ABC20 */\n\n"
        "loc_000A8DDC: ;\n"
        "    esp = esp + 4;\n"
        "    { int _nk = nk_fall_kept(MEM32(esp + 0x14)); if (_nk < 0) _nk = d2s_fall_kept(MEM32(esp + 0x14)); if (_nk > 0) goto loc_000A8EF8; if (_nk == 0) goto loc_000A8EF4; }\n"
        "    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_000A8DF9;",
        "sub_000A8C50 danger/fall_kept"
    )

    # 13. sub_000A97E0_gen (nk_stage_fall_throw_off, d2s_rail_stage, cliff-throw guard)
    txt = patch_once(
        txt,
        "loc_000A9838: ;\n    if (CMP_NE(LO8(eax), 0x13)) goto loc_000A9849;",
        "loc_000A9838: ;\n    if (nk_stage_fall_throw_off() || d2s_stage_fall_throw_off()) goto loc_000A9952;\n    if (CMP_NE(LO8(eax), 0x13)) goto loc_000A9849;",
        "sub_000A97E0_gen stage_fall_throw_off"
    )
    txt = patch_once(
        txt,
        "loc_000A98CE: ;\n    if (CMP_NE(MEM8(esp + 0x24), 0x34)) goto loc_000A98E7;",
        "loc_000A98CE: ;\n    if (CMP_NE(MEM8(esp + 0x24), 0x34) && !d2s_rail_stage()) goto loc_000A98E7;",
        "sub_000A97E0_gen d2s_rail_stage"
    )
    txt = patch_once(
        txt,
        "    MEM8(eax + 0x96D71C) = 1;\n    MEM8(edi + 0x96D71C) = 1;",
        "    MEM8(eax + 0x96D71C) = 1;\n    if (MEM16(MEM32(esp + 0x14) + 6u) != 0xFFFFu)\n    MEM8(edi + 0x96D71C) = 1;",
        "sub_000A97E0_gen cliff-throw thrower FALLING guard"
    )

    # 14. sub_000A9D10_gen (d2s_low_rail & d2s_rail_stage)
    txt = patch_once(
        txt,
        "loc_000AA197: ;\n    if (CMP_NE(MEM8(esp + 0xF), 0x34)) goto loc_000AA1B0;",
        "loc_000AA197: ;\n    if (CMP_NE(MEM8(esp + 0xF), 0x34) && !(d2s_low_rail(ebx) && d2s_rail_stage())) goto loc_000AA1B0;",
        "sub_000A9D10_gen d2s_low_rail/rail_stage"
    )

    # 15. sub_000AAA00_gen (d2s_move_bounds)
    txt = patch_once(
        txt,
        "loc_000AAB69: ;\n"
        "    eax = ZX8(MEM8(0xC148DD));\n"
        "    eax = ZX8(MEM8(eax + 0x59DAC4));\n"
        "    eax = eax + 0xFFFFFFCCu;",
        "loc_000AAB69: ;\n"
        "    eax = ZX8(MEM8(0xC148DD));\n"
        "    eax = ZX8(MEM8(eax + 0x59DAC4));\n"
        "    { uint32_t _mb_b, _mb_e; if (d2s_move_bounds(&_mb_b, &_mb_e)) {\n"
        "      ecx = (uint32_t)((int32_t)ecx * (int32_t)0x68); edi = ecx + 0x59D998; ecx = 0x2D3948; PUSH32(esp, 0); sub_000ACBE0();\n"
        "      if (CMP_NE(LO8(eax), 1)) { ecx = 0x2D3998; PUSH32(esp, 0); sub_000ACBE0(); if (CMP_NE(LO8(eax), 1)) goto loc_000AADE9; }\n"
        "      PUSH32(esp, _mb_e); PUSH32(esp, _mb_b); goto loc_000AAF4A; } }\n"
        "    eax = eax + 0xFFFFFFCCu;",
        "sub_000AAA00_gen d2s_move_bounds"
    )

    # 16. sub_000AB380_gen, sub_000AB420, sub_000AB4C0 (d2s_low_rail)
    txt = patch_once(
        txt,
        "loc_000AB399: ;\n    eax = ZX8(MEM8(0xC148DD));",
        "loc_000AB399: ;\n    if (d2s_low_rail(eax)) goto loc_000AB3E2;\n    eax = ZX8(MEM8(0xC148DD));",
        "sub_000AB380_gen d2s_low_rail"
    )
    txt = patch_once(
        txt,
        "loc_000AB439: ;\n    eax = ZX8(MEM8(0xC148DD));",
        "loc_000AB439: ;\n    if (d2s_low_rail(eax)) goto loc_000AB482;\n    eax = ZX8(MEM8(0xC148DD));",
        "sub_000AB420 d2s_low_rail"
    )
    txt = patch_once(
        txt,
        "loc_000AB4E2: ;\n    ecx = ZX8(MEM8(0xC148DD));",
        "loc_000AB4E2: ;\n    if (d2s_low_rail(ecx)) goto loc_000AB4CC;\n    ecx = ZX8(MEM8(0xC148DD));",
        "sub_000AB4C0 d2s_low_rail"
    )

    # 17. sub_000ABB90 (d2s_secondary)
    txt = patch_once(
        txt,
        "loc_000ABB90: ;\n    eax = ZX8(MEM8(0xC148DD));\n    SET_LO8(ecx, MEM8(eax + 0x59DAC4));\n    eax = ZX8(LO8(ecx));",
        "loc_000ABB90: ;\n    eax = ZX8(MEM8(0xC148DD));\n    SET_LO8(ecx, MEM8(eax + 0x59DAC4));\n    if (d2s_secondary()) goto loc_000ABBB6;\n    eax = ZX8(LO8(ecx));",
        "sub_000ABB90 d2s_secondary"
    )

    open(p, "w", encoding="utf-8", newline="").write(txt)


def patch_recomp_0002():
    p = os.path.join(GEN_EU, "recomp_0002.c")
    txt = open(p, encoding="utf-8").read()

    ext_anchor = '#include "recomp_funcs.h"\n'
    ext_block = (
        '/* Phase B: DOA2U stages custom hooks (EUROPE) */\n'
        'int d2s_head_hit(int f);\n'
        'extern int g_stage_cursor_keep;\n'
        'extern uint8_t doa3_stage_initial_cursor(uint8_t cur);\n'
        'uint32_t d2s_select_name_pos(uint32_t sprite, uint32_t pos);\n'
        'uint32_t d2s_select_map(uint32_t row);\n'
        'int d2s_select_arrow(int pos, int dir);\n'
        'void d2s_stage_list(void);\n'
        'int d2s_tier_next(uint32_t f);\n'
        'uint32_t d2s_water_stage(uint32_t doa3_id);\n'
        'float d2s_water_crown_k(void);\n'
    )
    if "/* Phase B: DOA2U stages custom hooks (EUROPE) */" not in txt:
        txt = txt.replace(ext_anchor, ext_anchor + ext_block, 1)
        print("  [patch] recomp_0002.c stage externs")

    # 1. d2s_head_hit (sub_000B73C0_gen)
    txt = patch_once(
        txt,
        "loc_000B7788: ;\n    edx = ZX8(LO8(ebx));",
        "loc_000B7788: ;\n    if (d2s_head_hit(0)) goto loc_000B77B0;\n    edx = ZX8(LO8(ebx));",
        "sub_000B73C0_gen d2s_head_hit(0)"
    )
    txt = patch_once(
        txt,
        "loc_000B77C3: ;\n    eax = ZX8(LO8(ebx));",
        "loc_000B77C3: ;\n    if (d2s_head_hit(1)) goto loc_000B77EB;\n    eax = ZX8(LO8(ebx));",
        "sub_000B73C0_gen d2s_head_hit(1)"
    )

    # 2. g_stage_cursor_keep (sub_000CAB40_gen)
    txt = patch_once(
        txt,
        "    SET_LO8(eax, MEM8(esi + 0x1EA));\n"
        "    PUSH32(esp, eax);\n"
        "    _fs12 = (uint32_t)(eax); /* flag operand kept for a later jcc */\n"
        "    PUSH32(esp, 0); sub_000D8530(); /* call 0x000D8530 */",
        "    SET_LO8(eax, MEM8(esi + 0x1EA));\n"
        "    PUSH32(esp, eax);\n"
        "    g_stage_cursor_keep = 1;\n"
        "    _fs12 = (uint32_t)(eax); /* flag operand kept for a later jcc */\n"
        "    PUSH32(esp, 0); sub_000D8530(); /* call 0x000D8530 */",
        "sub_000CAB40_gen g_stage_cursor_keep"
    )

    # 3. d2s_select_map & d2s_select_name_pos (sub_000D1EF0)
    txt = patch_once(
        txt,
        "loc_000D1F77: ;\n    eax = 0x29C53C;",
        "loc_000D1F77: ;\n    eax = d2s_select_map(edi);",
        "sub_000D1EF0 d2s_select_map #1"
    )
    txt = patch_once(
        txt,
        "loc_000D1FA8: ;\n    if (CMP_NE(MEM8(edi), 0)) goto loc_000D2029;",
        "loc_000D1FA8: ;\n    if (CMP_NE(MEM8(edi), 0)) goto loc_000D2029;\n    if (d2s_select_map(edi) != 0x29C53Cu) goto loc_000D2029;",
        "sub_000D1EF0 d2s_select_map #2"
    )
    txt = patch_once(
        txt,
        "    MEM32(esp + 0xC) = edx;\n    MEM32(esp + 0x10) = 0x312C1F6;",
        "    MEM32(esp + 0xC) = edx;\n    MEM32(esp + 0x10) = d2s_select_name_pos(edx, 0x312C1F6u);",
        "sub_000D1EF0 d2s_select_name_pos"
    )

    # 4. Variant array bounds (5 sites) + d2s_select_arrow (2 sites)
    txt = patch_once(
        txt,
        "loc_000D265B: ;\n    eax = SX8(LO8(ecx));\n    edx = (uint32_t)(int32_t)SMEM8(eax + ebp);",
        "loc_000D265B: ;\n    eax = SX8(LO8(ecx));\n    edx = (int32_t)eax >= 0x10 ? 0 : (uint32_t)(int32_t)SMEM8(eax + ebp);",
        "sub_000D25B0_gen variant bounds"
    )
    txt = patch_once(
        txt,
        "loc_000D2842: ;\n    SET_LO8(eax, MEM8(esi + 0x1EA));\n    edx = SX8(LO8(eax));\n    SET_LO8(ecx, MEM8(edx + esi));",
        "loc_000D2842: ;\n    SET_LO8(eax, MEM8(esi + 0x1EA));\n    edx = SX8(LO8(eax));\n    { int _a = d2s_select_arrow((int)edx, -1); if (_a >= 0) { if (_a) goto loc_000D2879; goto loc_000D28B2; } }\n    SET_LO8(ecx, (int32_t)edx >= 0x10 ? 0 : MEM8(edx + esi));",
        "sub_000D2740_gen d2s_select_arrow(-1) & bounds"
    )
    txt = patch_once(
        txt,
        "loc_000D28B2: ;\n    SET_LO8(eax, MEM8(esi + 0x1EA));\n    ecx = SX8(LO8(eax));\n    SET_LO8(ecx, MEM8(ecx + esi));",
        "loc_000D28B2: ;\n    SET_LO8(eax, MEM8(esi + 0x1EA));\n    ecx = SX8(LO8(eax));\n    { int _a = d2s_select_arrow((int)ecx, 1); if (_a >= 0) { if (_a) goto loc_000D28E8; goto loc_000D2921; } }\n    SET_LO8(ecx, (int32_t)ecx >= 0x10 ? 0 : MEM8(ecx + esi));",
        "sub_000D2740_gen d2s_select_arrow(+1) & bounds"
    )
    txt = patch_once(
        txt,
        "    ecx = SX8(LO8(eax));\n    SET_LO8(ebx, MEM8(ecx + edi));\n    SET_LO8(ecx, MEM8(0x29D46A));",
        "    ecx = SX8(LO8(eax));\n    SET_LO8(ebx, (int32_t)ecx >= 0x10 ? 0 : MEM8(ecx + edi));\n    SET_LO8(ecx, MEM8(0x29D46A));",
        "sub_000D5600 variant bounds"
    )
    txt = patch_once(
        txt,
        "    edx = SX8(LO8(ebx));\n    eax = 0; /* xor self */\n    SET_LO8(eax, MEM8(edx + edi));",
        "    edx = SX8(LO8(ebx));\n    eax = 0; /* xor self */\n    SET_LO8(eax, (int32_t)edx >= 0x10 ? 0 : MEM8(edx + edi));",
        "sub_000D79F0_gen variant bounds"
    )

    # 5. sub_000D8530_gen (d2s_stage_list & doa3_stage_initial_cursor)
    txt = patch_once(
        txt,
        "    MEM8(0x29D46A) = LO8(eax);\n\nloc_000D857D: ;\n    SET_LO8(ebx, MEM8(esp + 0xC));\n    SET_LO16(edx, ZX8(MEM8(0x29D46A)));",
        "    MEM8(0x29D46A) = LO8(eax);\n    d2s_stage_list();\n\nloc_000D857D: ;\n    SET_LO8(ebx, MEM8(esp + 0xC));\n    SET_LO8(ebx, doa3_stage_initial_cursor(LO8(ebx)));\n    SET_LO16(edx, ZX8(MEM8(0x29D46A)));",
        "sub_000D8530_gen d2s_stage_list & initial cursor"
    )

    # 6. sub_000DBD50 (d2s_tier_next)
    txt = patch_once(
        txt,
        "loc_000DBD50: ;\n    edx = 0; /* xor self */",
        "loc_000DBD50: ;\n    if (d2s_tier_next(eax)) { esp += 4; return; }\n    edx = 0; /* xor self */",
        "sub_000DBD50 d2s_tier_next"
    )

    # 7. sub_000E56D0_gen & sub_000E6660_gen (d2s_water_stage, d2s_water_crown_k)
    txt = patch_once(
        txt,
        "loc_000E570B: ;\n    eax = ZX8(MEM8(0xC148DD));\n    eax = ZX8(MEM8(eax + 0x59DAC4));\n    eax = eax + 0xFFFFFFC6u;",
        "loc_000E570B: ;\n    eax = ZX8(MEM8(0xC148DD));\n    eax = d2s_water_stage(ZX8(MEM8(eax + 0x59DAC4)));\n    eax = eax + 0xFFFFFFC6u;",
        "sub_000E56D0_gen d2s_water_stage"
    )
    txt = patch_once(
        txt,
        "    PUSH32(esp, 0x3F28F5C3);\n    fp_top() = fp_top() * (double)MEMF(edx + 0x1C); /* fmul mem */\n    PUSH32(esp, 0x3F28F5C3);",
        "    PUSH32(esp, 0x3F28F5C3);\n    fp_top() = fp_top() * (double)MEMF(edx + 0x1C) * (double)d2s_water_crown_k(); /* fmul mem */\n    PUSH32(esp, 0x3F28F5C3);",
        "sub_000E56D0_gen d2s_water_crown_k"
    )
    txt = patch_once(
        txt,
        "loc_000E6706: ;\n    eax = ZX8(MEM8(0xC148DD));\n    SET_LO8(eax, MEM8(eax + 0x59DAC4));\n    ecx = MEM32(0x599AB8);",
        "loc_000E6706: ;\n    eax = ZX8(MEM8(0xC148DD));\n    SET_LO8(eax, (uint8_t)d2s_water_stage(MEM8(eax + 0x59DAC4)));\n    ecx = MEM32(0x599AB8);",
        "sub_000E6660_gen d2s_water_stage"
    )

    open(p, "w", encoding="utf-8", newline="").write(txt)


def patch_recomp_0000():
    p = os.path.join(GEN_EU, "recomp_0000.c")
    txt = open(p, encoding="utf-8").read()

    ext_anchor = '#include "recomp_funcs.h"\n'
    ext_line = 'void training_stagger_dummy(void);   /* Sparring Stagger Escape (EUROPE) */\n'
    if "training_stagger_dummy(void);" not in txt:
        txt = txt.replace(ext_anchor, ext_anchor + ext_line, 1)
        print("  [patch] recomp_0000.c training_stagger_dummy extern")

    txt = patch_once(
        txt,
        "loc_00012AB3: ;\n    PUSH32(esp, 0); sub_001820C0(); /* call 0x001820C0 */",
        "loc_00012AB3: ;\n    PUSH32(esp, 0); sub_001820C0(); /* call 0x001820C0 */\n    training_stagger_dummy(); /* Sparring Stagger Escape hold */",
        "sub_00012980_gen training_stagger_dummy"
    )
    open(p, "w", encoding="utf-8", newline="").write(txt)


def main():
    print("Patching gen_eu/ for EUROPE DOA2U stages & Sparring...")
    rename_overrides_and_strip_probes()
    relocate_tables_all()
    patch_recomp_0000()
    patch_recomp_0001()
    patch_recomp_0002()
    print("Done.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
