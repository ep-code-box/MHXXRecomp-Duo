#!/usr/bin/env python3
"""Exercise the real C PNG writer, including the zero-length IEND that Android rejects with a bad CRC."""
from pathlib import Path
import importlib.util,subprocess,tempfile,struct,zlib
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('ui',ROOT/'tools/build_dex_ui_assets.py');ui=importlib.util.module_from_spec(spec);spec.loader.exec_module(ui)
with tempfile.TemporaryDirectory(prefix='mhxx-png-test-') as tmp:
 tmp=Path(tmp);c=tmp/'probe.c';out=tmp/'probe';png=tmp/'result.png'
 c.write_text('#define main extractor_main\n#include "'+str(ROOT/'tools/texextract/texextract.c')+'"\n#undef main\nint main(int argc,char**argv){unsigned char p[16]={255,0,0,255,0,255,0,255,0,0,255,255,255,255,255,255};return save_png(argv[1],p,2,2)?0:1;}\n')
 subprocess.run(['clang','-O2','-pthread',str(c),*[str(ROOT/f'runtime/nvn/{n}.c') for n in ['tegra','formats','bcn','astc']],'-lz','-o',str(out)],check=True)
 subprocess.run([str(out),str(png)],check=True);ui.validate_png(png,(2,2))
 data=png.read_bytes();assert data[-4:]==bytes.fromhex('ae426082')
 # Reproduce the old writer's zero CRC. The packaging validator must reject it.
 png.write_bytes(data[:-4]+bytes(4))
 try:ui.validate_png(png,(2,2))
 except ValueError as e:assert 'CRC IEND' in str(e)
 else:raise AssertionError('Bad IEND CRC accepted')
 print('PASS: real C PNG writer emits valid CRCs; packaging rejects the previous broken IEND.')
