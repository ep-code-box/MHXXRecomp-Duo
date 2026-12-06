#!/usr/bin/env python3
"""Pin public MHGU Database icons, map their shapes to local MHXX item records.
No game images or binaries are exported. Local game rows supply icon type and color.
"""
import argparse, collections, concurrent.futures, json, re, sqlite3, struct, urllib.request
from pathlib import Path
from build_dex_data import archive
COMMIT='77f44599bc7bfe5c2de93d5621db55e6ca085bee'
BASE=f'https://raw.githubusercontent.com/gatheringhallstudios/MHGenDatabase/{COMMIT}/'
def build(game,db,out,drawables,download=False):
    raw=archive(game/'nativeNX/arc/resident.arc')['table\\itemData'];count=struct.unpack_from('<I',raw,4)[0];assert len(raw)==8+44*count
    c=sqlite3.connect('file:'+str(db.resolve())+'?mode=ro',uri=True);c.row_factory=sqlite3.Row
    votes=collections.defaultdict(collections.Counter)
    for row in c.execute('select * from items'):
        i=row['_id'];name=row['icon_name']
        if not 0<i<count or not name or not re.fullmatch('icon_[a-z0-9_]+',name):continue
        b=raw[8+44*i:8+44*(i+1)]
        actual=(b[5]+1,b[6],struct.unpack_from('<I',b,23)[0],struct.unpack_from('<I',b,19)[0])
        if actual==(row['rarity'],row['carry_capacity'],row['buy'],row['sell']):votes[b[16]][name]+=1
    kinds={k:v.most_common(1)[0][0] for k,v in votes.items()}
    # Palette order is item_colors in the pinned upstream res/values/color.xml.
    palette=['ffffff','f85858','70c888','90b0f8','f8d058','b890c0','98d8f0','f89858','e890a0','c6f29f','a0a0a0','e2a626','5cccff','639929','aa3c3c','4066bb','803a8e']
    data={}
    for i in range(1,count):
        b=raw[8+44*i:8+44*(i+1)];kind=kinds.get(b[16]);color=b[17]
        if kind=='icon_sprout':kind='icon_herb' # Upstream DB names an absent resource; use its herb pictogram.
        if kind=='icon_question_mark':kind=None
        if kind and color<len(palette):data[str(i)]=['dex_item_'+kind,int('ff'+palette[color],16)]
    if download:
        drawables.mkdir(parents=True,exist_ok=True)
        names=sorted({v[0].removeprefix('dex_item_') for v in data.values()})
        def fetch(name):
            b=urllib.request.urlopen(BASE+'app/src/main/icon-res/drawable/'+name+'.png').read();assert b.startswith(b'\x89PNG\r\n\x1a\n')
            (drawables/('dex_item_'+name+'.png')).write_bytes(b)
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:list(pool.map(fetch,names))
        out.parent.mkdir(parents=True,exist_ok=True)
        (out.parent/"dex_item_icons_license.txt").write_bytes(urllib.request.urlopen(BASE+"LICENSE.txt").read())
    out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps({'source':BASE,'items':data},separators=(',',':'))+'\n')
    print(f'{len(data)} items, {len(set(v[0] for v in data.values()))} icon shapes')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--game',type=Path,default=Path('game/romfs'));p.add_argument('--db',type=Path,required=True);p.add_argument('--out',type=Path,default=Path('android/res/raw/dex_item_icons.json'));p.add_argument('--drawables',type=Path,default=Path('android/res/drawable'));p.add_argument('--download',action='store_true');a=p.parse_args();build(a.game,a.db,a.out,a.drawables,a.download)
