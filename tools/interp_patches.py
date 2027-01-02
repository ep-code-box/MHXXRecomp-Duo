"""Emit MHXX instruction replacements for the runtime, using gen.py's exact patch set.

Adapted from MHGURecomp c618039. Keeping this table in the runtime leaves
the game library ABI intact. The library ID already covers gen.py.
"""
import re
from gen import PATCHES, hx


def emit():
    rows = []
    for (module, address), (word, code) in sorted(PATCHES.items()):
        if module != 'main':
            raise ValueError(f'unhandled patch module: {module}')
        code = re.sub(r'goto L_([0-9a-f]+);', r'return 0x\1u;', code)
        if 'goto ' in code or 'return;' in code:
            raise ValueError(f'unhandled control flow at {address:x}')
        print(f'static uint32_t replace_{address:x}(Cpu *c) {{ {code} return {hx(address + 4)}; }}')
        rows.append(f'    {{{hx(address)}, {hx(word)}, replace_{address:x}}},')
    print('static const Replacement replacements[] = {')
    print('\n'.join(rows))
    print('};')


if __name__ == '__main__':
    emit()
