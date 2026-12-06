#!/usr/bin/env python3
"""Build the mprotect regression harness for Android. Run its result on the target device."""
import argparse, os, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parent.parent
p=argparse.ArgumentParser();p.add_argument('--cc',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args()
source=(root/'runtime/platform/linux.c').read_text();start=source.index('int64_t plat_pread_guest(');end=source.index('\nbool plat_committed(',start)
with tempfile.TemporaryDirectory(prefix='mhxx-write-watch-') as tmp:
 impl=Path(tmp)/'pread.inc';impl.write_text(source[start:end])
 subprocess.run([str(a.cc),'-O2','-pthread','-DWW_PREAD_IMPL="'+str(impl)+'"',str(root/'tests/test_write_watch.c'),'-o',str(a.output)],check=True)
print(a.output)
