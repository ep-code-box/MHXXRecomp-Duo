"""Compare a fetched GU ref with the Duo checkout. Address candidates are never installed."""
from collections import Counter
from pathlib import Path
import argparse
import re
import subprocess

root = Path(__file__).resolve().parents[1]
base = 0x200000


def git(*args):
    return subprocess.check_output(['git', *args], cwd=root, text=True).strip()


def ranges(section):
    text = (root / 'runtime/game/gu2xx.h').read_text().split(section + '[] = {', 1)[1].split('};', 1)[0]
    return [tuple(int(x, 16) for x in fields)
            for fields in re.findall(r'\{(0x\w+),\s*(0x\w+),\s*(0x\w+)\}', text)]


def audit(ref, table):
    ref = git('rev-parse', '--verify', ref + '^{commit}')
    shared = git('merge-base', 'HEAD', ref)
    print('GU tip', ref, 'common ancestor', shared)
    print('GU commits since common ancestor (includes cherry-picked changes):',
          git('rev-list', '--count', shared + '..' + ref))
    print('Changed runtime paths (includes Duo-specific changes):',
          dict(Counter(row.split()[0] for row in git('diff', '--name-status', '--no-renames', 'HEAD', ref,
                                                    '--', 'runtime').splitlines())))
    source = git('show', ref + ':runtime/hle/latejoin.c')
    code, data = ranges('GU2XX_CODE'), ranges('GU2XX_GLOBAL')
    starts = {int(x, 16) for x in re.findall(r'^void f_([a-f0-9]+)\(', table.read_text(), re.M)}

    def addresses(text):
        entries = dict(re.findall(r'^#define\s+((?:FN|G|VT)_\w+)\s+(0x[0-9a-fA-F]+)', text, re.M))
        for i, addr in enumerate(re.findall(r'\bCALL\((0x[0-9a-fA-F]+)', text)):
            entries[f'FN_inline_{i}'] = addr
        return entries

    def compare(label, upstream, local):
        outcomes = Counter()
        mismatches = set(upstream) ^ set(local)
        for name, value in upstream.items():
            off = int(value, 16) - base
            result = None
            status = 'unmapped'
            if name.startswith('FN_'):
                for gu, xx, size in code:
                    if gu <= off < gu + size:
                        result = base + xx + off - gu
                        status = 'function entry' if result in starts else 'not an entry'
                        break
            else:
                for gu, last, xx in data:
                    if gu <= off <= last:
                        result = base + xx + off - gu
                        status = 'data candidate'
                        break
            if result != int(local.get(name, '0'), 16) or status not in ('function entry', 'data candidate'):
                mismatches.add(name)
            outcomes[status] += 1
            print(f'{name:18} {value}  {hex(result) if result else "-":12} {status}')
        print(label, dict(outcomes))
        if mismatches:
            raise SystemExit('Check mappings: ' + ', '.join(sorted(mismatches)))

    compare('Late join:', addresses(source), addresses((root / 'runtime/hle/latejoin.c').read_text()))

    def hit_addresses(text):
        entries = addresses(text)
        selected = {key: entries[key] for key in ('FN_HIT', 'FN_EN_APPLY', 'FN_AGGRO', 'FN_RANK',
                                                  'G_SPLAYER', 'G_MEMBER', 'G_SQUEST')}
        shells = text.split('SHOT_VT[] = {', 1)[1].split('}', 1)[0]
        for i, addr in enumerate(re.findall(r'0x[0-9a-fA-F]+', shells)):
            selected[f'VT_shell_{i}'] = addr
        return selected

    compare('Hit sync:', hit_addresses(git('show', ref + ':runtime/net/hitsync.c')),
            hit_addresses((root / 'runtime/net/hitsync.c').read_text()))
    print('A candidate does not verify the function signature, object layout, message or quest state.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ref', default='mhgu/master')
    parser.add_argument('--table', type=Path, default=root / 'generated/main/main_table.c')
    args = parser.parse_args()
    audit(args.ref, args.table)
