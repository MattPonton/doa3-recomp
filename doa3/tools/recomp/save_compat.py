"""Keep native 3.1 save validation, accepting authenticated older signing keys."""
import re
from pathlib import Path

CONFIGS = {
    '3.1': ('00020DE0', 'loc_0002151D'),
    '3.2': ('00020E00', 'loc_0002144D'),
}

def patch(source, version='3.1'):
    fn_addr, fail_loc = CONFIGS[version]
    old = f'    if ((g_str_a != g_str_b)) goto {fail_loc}; /* jne: not equal / not zero */'
    new = (f'    if ((g_str_a != g_str_b)) {{\n'
           f'        extern int doa3_save_accept_compatible(const void *, size_t);\n'
           f'        if (!doa3_save_accept_compatible(XBOX_PTR(ebp), 0x3C48)) goto {fail_loc};\n'
           f'    }} /* Verified alternate signature; native format checks remain. */')
    pattern = re.compile(rf'void sub_{fn_addr}(?:_gen)?\(void\)\n\{{\n.*?\n\}}', re.S)
    matches = list(pattern.finditer(source))
    if len(matches) != 1:
        raise ValueError(f'Expected one {version} save loader (sub_{fn_addr})')
    match = matches[0]
    body = match[0]
    if body.count(new) == 1: return source
    if body.count(old) != 1: raise ValueError('Save signature comparison changed')
    return source[:match.start()] + body.replace(old, new, 1) + source[match.end():]

def main():
    from tools import xbe_layout as layout
    if layout.VERSION not in CONFIGS: return
    path = Path('src/game/recomp/gen/recomp_0000.c')
    source = path.read_text()
    result = patch(source, layout.VERSION)
    if result != source: path.write_text(result)
    print(f'Saves ({layout.VERSION}): authenticated retail, zero-root title-derived and legacy PC signatures')

if __name__ == '__main__': main()
