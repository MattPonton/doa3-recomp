"""Use 3.1's original D: archive loader without the Xbox Z: cache copy.

D: is already backed by the user's installed HDD/D files. Skip the cache
validator (including cache deletion), leave the copy-request flag clear,
and select CRI's existing direct-source branch. Do not alter kernel I/O,
streaming buffers, save paths, or the user's existing cache files.
"""
import re
from pathlib import Path

CONFIGS = {
    '3.1': (
        '000A4300',
        'loc_000A4300: ;\n',
        'loc_000A4300: ;\n'
        '    /* Host D: is already on disk; no Xbox cache validation/copy. */\n'
        '    MEM32(0x73C0A4) = 0;\n'
        '    eax = 0;\n'
        '    esp += 4; return; /* direct AFS source */\n',
        '001C79F0',
        'loc_001C7A86: ;\n    if (CMP_NE(MEM32(0x73C0A4), esi)) goto loc_001C7B3B;',
        'loc_001C7A86: ;\n    goto loc_001C7B3B; /* Host: always mount the D: originals. */',
    ),
    '3.2': (
        '000A4450',
        'loc_000A4450: ;\n',
        'loc_000A4450: ;\n'
        '    /* Host D: is already on disk; no Xbox cache validation/copy. */\n'
        '    MEM32(0x6F7104) = 0;\n'
        '    eax = 0;\n'
        '    esp += 4; return; /* direct AFS source */\n',
        '001C8330',
        'loc_001C83C6: ;\n    if (CMP_NE(MEM32(0x6F7104), esi)) goto loc_001C847B;',
        'loc_001C83C6: ;\n    goto loc_001C847B; /* Host: always mount the D: originals. */',
    ),
}


def patch_function(source, address, old, new):
    pattern = re.compile(rf'void sub_{address}(?:_gen)?\(void\)\n\{{\n.*?\n\}}', re.S)
    matches = list(pattern.finditer(source))
    if len(matches) != 1:
        raise ValueError(f'Expected one sub_{address} for direct AFS hook')
    match = matches[0]
    body = match[0]
    if body.count(new) == 1:
        return source
    if body.count(old) != 1:
        raise ValueError(f'Direct AFS boundary changed: sub_{address}')
    return source[:match.start()] + body.replace(old, new, 1) + source[match.end():]


def patch_sources(validator, init, version='3.1'):
    v_addr, v_old, v_new, i_addr, i_old, i_new = CONFIGS[version]
    return (patch_function(validator, v_addr, v_old, v_new),
            patch_function(init, i_addr, i_old, i_new))


def _find_chunk(address):
    needle = f'void sub_{address}'
    for p in sorted(Path('src/game/recomp/gen').glob('recomp_[0-9]*.c')):
        if needle in p.read_text():
            return p
    raise ValueError(f'Could not find sub_{address} in src/game/recomp/gen')


def main():
    from tools import xbe_layout as layout
    if layout.VERSION not in CONFIGS:
        return
    v_addr, _, _, i_addr, _, _ = CONFIGS[layout.VERSION]
    vp, ip = _find_chunk(v_addr), _find_chunk(i_addr)
    vs, is_ = vp.read_text(), ip.read_text()
    vr, ir = patch_sources(vs, is_, layout.VERSION)
    if vs != vr:
        vp.write_text(vr)
    if is_ != ir:
        ip.write_text(ir)
    print(f'AFS ({layout.VERSION}): skip Xbox cache validation/copy and mount D: originals directly')


if __name__ == '__main__':
    main()
