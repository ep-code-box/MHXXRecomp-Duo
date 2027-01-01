"""The actual Android and desktop startup branches must both start release checking."""
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]
source = (root/'runtime/main.c').read_text()
# Only preprocess this translation unit's conditionals; header types aren't needed to inspect the call site.
source = re.sub(r'^\s*#include[^\n]*$', '', source, flags=re.M)
for platform in ['android', 'desktop']:
    args = ['clang','-E','-P','-x','c']
    if platform == 'android': args += ['-D__ANDROID__']
    result = subprocess.run(args+['-'],input=source,text=True,capture_output=True,check=True)
    assert len(re.findall(r'\bupdate_check_start\s*\(\s*\)\s*;',result.stdout)) == 1, platform
    assert result.stdout.index('update_check_start();') < result.stdout.index('boot(g_game_dir);'), platform
print('PASS: actual Android and desktop startup call update checker before boot')
