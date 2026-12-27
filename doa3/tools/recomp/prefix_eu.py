"""Prefix EUROPE generated recomp sources so they link into the same DOA3.exe as JAPAN.

Optionally runs localize_regs.py first (for recomp_NNNN.c chunks), then rewrites:
  - sub_XXXXXXXX[_gen] -> eu_sub_XXXXXXXX[_gen]
  - sub_##va           -> eu_sub_##va          (recomp_probes.c)
  - xbe_entry_point    -> eu_xbe_entry_point
  - recomp_lookup      -> eu_recomp_lookup     (--dispatch only)
  - #include "recomp_funcs.h" -> #include "eu_recomp_funcs.h"

Usage:
  python3 tools/recomp/prefix_eu.py [--localize] [--dispatch] --out OUT FILE
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

SUB_RE = re.compile(r"\bsub_([0-9A-Fa-f]{8}(?:_gen)?)\b")
PROBE_RE = re.compile(r"\bsub_##va\b")
ENTRY_RE = re.compile(r"\bxbe_entry_point\b")
LOOKUP_RE = re.compile(r"\brecomp_lookup\b")


def prefix_text(text, is_dispatch=False):
    text = text.replace('#include "recomp_funcs.h"', '#include "eu_recomp_funcs.h"')
    text = text.replace('RECOMP_FUNCS_H', 'EU_RECOMP_FUNCS_H')
    text = SUB_RE.sub(r"eu_sub_\1", text)
    text = PROBE_RE.sub("eu_sub_##va", text)
    text = ENTRY_RE.sub("eu_xbe_entry_point", text)
    if is_dispatch:
        text = LOOKUP_RE.sub("eu_recomp_lookup", text)
        text = text.replace("recomp_get_count", "eu_recomp_get_count")
        text = text.replace("recomp_call_all", "eu_recomp_call_all")
    return text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--localize", action="store_true")
    ap.add_argument("--dispatch", action="store_true")
    ap.add_argument("--out", required=True)
    ap.add_argument("src")
    args = ap.parse_args()

    src_path = args.src
    tmp_path = None
    try:
        if args.localize:
            loc_script = os.path.join(os.path.dirname(os.path.abspath(__file__)), "localize_regs.py")
            fd, tmp_path = tempfile.mkstemp(suffix=".c", dir=os.path.dirname(os.path.abspath(args.out)))
            os.close(fd)
            r = subprocess.run([sys.executable, loc_script, "--out", tmp_path, src_path])
            if r.returncode != 0:
                sys.exit(r.returncode)
            src_path = tmp_path

        with open(src_path, "r", encoding="utf-8", errors="replace") as f:
            text = f.read()

        out_text = prefix_text(text, is_dispatch=args.dispatch)
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        with open(args.out, "w", encoding="utf-8", newline="\n") as f:
            f.write(out_text)
    finally:
        if tmp_path and os.path.exists(tmp_path):
            try:
                os.remove(tmp_path)
            except OSError:
                pass


if __name__ == "__main__":
    main()
