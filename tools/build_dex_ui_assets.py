#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Extract only companion UI atlases from the owner's game into private APK assets.

Never commit the output. This does not change the game archives. A mod may supply
individual members; missing members fall back to the original resident archive.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

TEXTURES = {
    'window.png': r'GUI\99_texture\HD_window_BM_MQ_NOMIP',
    'lobby.png': r'GUI\99_texture\HD_lobby00_BM_NOMIP',
    'quest.png': r'GUI\99_texture\HD_questCounter_BM_NOMIP',
    'landscape.png': r'GUI\99_texture\HD_load00_BM_NOMIP',
    'icons.png': r'GUI\99_texture\HD_cmn_icon_GSM_NOMIP',
    'arts.png': r'GUI\99_texture\HD_custom_pnl2_BM_NOMIP',
    'monsters0.png': r'GUI\99_texture\HD_cmn_micon00_BM_MQ_NOMIP',
    'monsters1.png': r'GUI\99_texture\HD_cmn_micon01_BM_MQ_NOMIP',
}
ITEM_TABLE = r'table\itemData'
TEX_TYPE = 0x241f5deb
MIN_SIZE = {'window.png': (312,360), 'lobby.png': (424,338), 'quest.png': (1016,1024),
            'landscape.png': (580,556), 'icons.png': (509,944), 'arts.png': (446,73),
            'monsters0.png': (504,1008), 'monsters1.png': (504,72)}


def members(path, wanted):
    """Return only requested, validated uncompressed members (no unbounded extraction)."""
    result = {}
    if not path.is_file():
        return result
    with path.open('rb') as f:
        header = f.read(12)
        if len(header) != 12 or header[:4] != b'ARC\0':
            raise ValueError('Invalid resident archive: ' + str(path))
        count = struct.unpack_from('<H', header, 6)[0]
        entries = f.read(count * 80)
        size = f.seek(0, 2)
        if len(entries) != count * 80:
            raise ValueError('Truncated resident directory')
        for i in range(count):
            e = entries[i*80:(i+1)*80]
            name = e[:64].split(b'\0',1)[0].decode('ascii',errors='replace')
            if name not in wanted:
                continue
            kind, compressed, flags, offset = struct.unpack_from('<4I',e,64)
            length = flags & 0x1fffffff
            if offset < 12+80*count or offset+compressed > size or not 0 < length <= 64*1024*1024:
                raise ValueError('Invalid UI member bounds: '+name)
            f.seek(offset)
            decoder = zlib.decompressobj()
            data = decoder.decompress(f.read(compressed), length+1)
            if len(data) != length or not decoder.eof or decoder.unconsumed_tail or decoder.unused_data:
                raise ValueError('Invalid UI member data: '+name)
            result[name] = (kind,data)
    return result


def tiny_archive(entries):
    table = bytearray(); payload = bytearray(); offset = 12+80*len(entries)
    for name,(kind,data) in entries.items():
        packed = zlib.compress(data)
        table += name.encode('ascii').ljust(64,b'\0') + struct.pack('<4I',kind,len(packed),len(data),offset+len(payload))
        payload += packed
    return b'ARC\0'+struct.pack('<HHI',7,len(entries),0)+table+payload



def validate_png(path, dimensions):
    data=path.read_bytes()
    if data[:8] != b'\x89PNG\r\n\x1a\n': raise ValueError('Invalid PNG signature: '+path.name)
    pos=8; header=False; pixels=False; ended=False
    while pos<len(data):
        if pos+12>len(data): raise ValueError('Truncated PNG: '+path.name)
        length=struct.unpack_from('>I',data,pos)[0];end=pos+12+length
        if end>len(data): raise ValueError('Truncated PNG chunk: '+path.name)
        kind=data[pos+4:pos+8];payload=data[pos+8:pos+8+length]
        actual=zlib.crc32(kind+payload)&0xffffffff
        if struct.unpack_from('>I',data,pos+8+length)[0]!=actual:
            raise ValueError('Invalid PNG CRC '+kind.decode('ascii',errors='replace')+': '+path.name)
        if kind==b'IHDR':
            if pos!=8 or length!=13 or struct.unpack_from('>II',payload)!=dimensions:
                raise ValueError('Invalid PNG dimensions: '+path.name)
            header=True
        if kind==b'IDAT':pixels=True
        if kind==b'IEND':
            if length or end!=len(data): raise ValueError('Invalid PNG ending: '+path.name)
            ended=True
        pos=end
    if not(header and pixels and ended): raise ValueError('Incomplete PNG: '+path.name)


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda:f.read(1024*1024),b''): h.update(block)
    return h.hexdigest()


def build(romfs, patch, extractor, output):
    original = romfs/'nativeNX/arc/resident.arc'
    if not original.is_file(): raise ValueError('Missing game resident.arc: '+str(original))
    patch_arc = patch/'nativeNX/arc/resident.arc' if patch else None
    signature = {'format':1,'generator':sha(Path(__file__)),'extractor':sha(extractor),
                 'original':sha(original),'patch':sha(patch_arc) if patch_arc and patch_arc.is_file() else None}
    manifest = output/'manifest.json'
    if manifest.is_file():
        old = json.loads(manifest.read_text())
        if old.get('source') == signature and all((output/n).is_file() and sha(output/n)==v for n,v in old.get('files',{}).items()) and len(old.get('files',{})) == 9:
            print('Companion UI assets verified (8 atlases + item metadata).');return
    wanted = set(TEXTURES.values())|{ITEM_TABLE}
    data = members(original,wanted)
    if patch_arc: data.update(members(patch_arc,wanted))
    missing = wanted-data.keys()
    if missing: raise ValueError('Required companion UI members missing: '+', '.join(sorted(missing)))
    if any(data[n][0] != TEX_TYPE for n in TEXTURES.values()): raise ValueError('Unexpected UI texture type')
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='companion-ui-',dir=output.parent) as tmp:
        tmp = Path(tmp); arc = tmp/'romfs/nativeNX/arc/resident.arc';arc.parent.mkdir(parents=True)
        arc.write_bytes(tiny_archive({n:data[n] for n in TEXTURES.values()}))
        decoded=tmp/'decoded'
        subprocess.run([str(extractor.resolve()),str(tmp/'romfs'),str(decoded)],check=True)
        index={}
        for line in (decoded/'index.txt').read_text().splitlines():
            key, dimensions, kind, archive, name = line.split(' ',4)
            index[name] = (decoded/(key+'.png'),tuple(map(int,dimensions.split('x'))))
        stage=tmp/'assets';stage.mkdir()
        for filename,name in TEXTURES.items():
            if name not in index: raise ValueError('Texture decoder did not produce '+filename)
            src,dimensions=index[name]; minimum=MIN_SIZE[filename]
            if any(a<b for a,b in zip(dimensions,minimum)): raise ValueError('Invalid UI image: '+filename)
            validate_png(src,dimensions)
            shutil.copyfile(src,stage/filename)
        item=data[ITEM_TABLE][1]
        if len(item)<8: raise ValueError('Truncated item icon table')
        count=struct.unpack_from('<I',item,4)[0]
        if not 0<count<=65536 or 8+44*count>len(item): raise ValueError('Invalid item icon records')
        (stage/'items.bin').write_bytes(item)
        hashes={p.name:sha(p) for p in sorted(stage.iterdir())}
        (stage/'manifest.json').write_text(json.dumps({'source':signature,'files':hashes},indent=2)+'\n')
        # Fully decoded/validated before replacing the previous complete asset set.
        previous=output.with_name(output.name+'.previous')
        if previous.exists():shutil.rmtree(previous)
        if output.exists():output.rename(previous)
        try:stage.rename(output)
        except Exception:
            if previous.exists():previous.rename(output)
            raise
        if previous.exists():shutil.rmtree(previous)
    print('Companion UI assets packaged: 8 atlases + item metadata (private game-derived output).')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--romfs',type=Path,required=True);p.add_argument('--patch-romfs',type=Path);p.add_argument('--extractor',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();build(a.romfs,a.patch_romfs,a.extractor,a.output)
