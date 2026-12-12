#!/usr/bin/env python3
"""Packaging integration: partial mod overlay, missing inputs, cache and atomic output.
Synthetic archives/images only; real decoder/game validation is a separate local build check.
"""
import importlib.util
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('ui',ROOT/'tools/build_dex_ui_assets.py');ui=importlib.util.module_from_spec(spec);spec.loader.exec_module(ui)
DECODER=r'''#!/usr/bin/env python3
import sys,struct,zlib
from pathlib import Path
root,out=map(Path,sys.argv[1:]);out.mkdir()
b=(root/'nativeNX/arc/resident.arc').read_bytes();lines=[]
def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d)&0xffffffff)
for i in range(struct.unpack_from('<H',b,6)[0]):
 e=b[12+80*i:12+80*(i+1)];name=e[:64].split(b'\0')[0].decode();kind,csize,usize,off=struct.unpack_from('<4I',e,64)
 data=zlib.decompress(b[off:off+csize]);color=data[-1:];w=h=1024;key=f'{i+1:016x}'
 png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',w,h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress((b'\0'+color*4*w)*h))+chunk(b'IEND',b'')
 (out/(key+'.png')).write_bytes(png);lines.append(f'{key} {w}x{h} color resident.arc {name}')
(out/'index.txt').write_text('\n'.join(lines)+'\n')
'''
class Packaging(unittest.TestCase):
 def test_overlay_cache_and_failed_build_preserves_assets(self):
  with tempfile.TemporaryDirectory() as tmp:
   p=Path(tmp);rom=p/'romfs';patch=p/'patch';out=p/'assets';decoder=p/'decode';decoder.write_text(DECODER);decoder.chmod(0o755)
   arc=rom/'nativeNX/arc/resident.arc';arc.parent.mkdir(parents=True)
   item=b'ITEM'+struct.pack('<I',1)+bytes(44)
   entries={name:(ui.TEX_TYPE,b'TEX\0\x11') for name in ui.TEXTURES.values()};entries[ui.ITEM_TABLE]=(1,item)
   arc.write_bytes(ui.tiny_archive(entries));pa=patch/'nativeNX/arc/resident.arc';pa.parent.mkdir(parents=True)
   override=next(iter(ui.TEXTURES.values()));pa.write_bytes(ui.tiny_archive({override:(ui.TEX_TYPE,b'TEX\0\x77')}))
   ui.build(rom,patch,decoder,out)
   self.assertEqual((out/'items.bin').read_bytes(),item)
   self.assertEqual(len(list(out.glob('*.png'))),8)
   # Inspect actual PNG IDAT: patched first atlas; all other atlases fall back to original.
   import zlib
   def first_pixel(path):
    b=path.read_bytes();pos=8
    while pos<len(b):
     n=struct.unpack_from('>I',b,pos)[0]
     if b[pos+4:pos+8]==b'IDAT':return zlib.decompress(b[pos+8:pos+8+n])[1]
     pos+=12+n
   self.assertEqual(first_pixel(out/'window.png'),0x77);self.assertEqual(first_pixel(out/'lobby.png'),0x11)
   manifest=(out/'manifest.json').read_bytes();stamp=(out/'window.png').stat().st_mtime_ns
   ui.build(rom,patch,decoder,out);self.assertEqual((out/'window.png').stat().st_mtime_ns,stamp)
   (out/'arts.png').unlink();ui.build(rom,patch,decoder,out);self.assertTrue((out/'arts.png').is_file())
   del entries[ui.TEXTURES['lobby.png']];arc.write_bytes(ui.tiny_archive(entries))
   with self.assertRaisesRegex(ValueError,'missing'):ui.build(rom,patch,decoder,out)
   self.assertEqual((out/'manifest.json').read_bytes(),manifest)
   # Bounds validation prevents reading a truncated archive as a successful build.
   arc.write_bytes(b'ARC\0'+struct.pack('<HHI',7,8,0))
   with self.assertRaisesRegex(ValueError,'Truncated'):ui.build(rom,patch,decoder,out)
if __name__=='__main__':unittest.main()
