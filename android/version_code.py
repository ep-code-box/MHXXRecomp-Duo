"""Android's positive, monotonic version code for release and Duo builds."""
import re
import subprocess
import sys


def version_code(version):
    match = re.fullmatch(r'(\d+)\.(\d+)\.(\d+)(?:-duo\.(\d+))?(?:-.*)?', version)
    if match:
        major, minor, patch, duo = (int(part or 0) for part in match.groups())
        if major > 20 or minor > 99 or patch > 99 or duo > 9999:
            raise ValueError('version fields exceed Android version-code ranges')
        code = major * 100_000_000 + minor * 1_000_000 + patch * 10_000 + duo
        return max(1, code)
    # Non-release developer labels keep the historical fallback.
    result = subprocess.run(['git', 'rev-list', '--count', 'HEAD'], capture_output=True, text=True)
    return int(result.stdout.strip() or 1)


if __name__ == '__main__':
    print(version_code(sys.argv[1]))
