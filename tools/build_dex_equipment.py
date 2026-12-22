#!/usr/bin/env python3
"""Private MHXX builder data from local game + Korean patch, no network inputs."""
import sys,struct,json,re,argparse
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from build_dex_data import archive,strings

def records(b,n):
 count=struct.unpack_from('<I',b,4)[0];assert len(b)==8+count*n,(len(b),count,n)
 return [b[i:i+n] for i in range(8,len(b),n)]
def reach(sources,quests):
 """Per material, the earliest progress whose quests reward it: [village star, hub level] (99: none). Hub levels
 count 1..7 then G1.. as 8..; event quests count as the hub's. Items no quest rewards (gathered, bought) are left out."""
 q={x['id']:x for x in quests};out={}
 for iid,rows in sources.items():
  v=h=99
  for row in rows:
   x=q.get(row[0])
   if not x:continue
   c,st=x['category'],x['stars']
   if c.startswith('마을'):v=min(v,max(1,st))
   elif st<100:h=min(h,max(1,st if st<=7 else st-3))
  if v<99 or h<99:out[iid]=[v,h]
 return out
def main(game,patch,questfile,out):
 r=archive(game/'nativeNX/arc/resident.arc');kr=archive(patch/'nativeNX/arc/resident.arc');f=kr['GUI\\02_common\\font\\font_festa'];n=struct.unpack_from('<I',f,28)[0];cs=[struct.unpack_from('<I',f,len(f)-20*n+i*20)[0] for i in range(n)];start=cs.index(0x7a00);mp={chr(cs[start+i]):bytes([176+i//94,161+i%94]).decode('cp949') for i in range(2350)}
 equip=archive(game/'nativeNX/arc/ui/equipMsgData.arc');equip_patch=archive(patch/'nativeNX/arc/ui/equipMsgData.arc') if (patch/'nativeNX/arc/ui/equipMsgData.arc').exists() else {}
 def clean(s):return re.sub('<[^>]*>','', ''.join(mp.get(c,c) for c in s)).replace('\r\n','\n').strip()
 def text(name):
  key='table\\'+name+'_jpn'
  if key in equip:
   # The equipment UI loads these bundled messages, not the unused loose GMDs.
   original=equip[key];patched=equip_patch.get(key,original)
  else:
   original_path=game/'nativeNX/table'/(name+'_jpn.gmd')
   original=original_path.read_bytes() if original_path.exists() else r.get(key)
   patched_path=patch/'nativeNX/table'/(name+'_jpn.gmd')
   patched=patched_path.read_bytes() if patched_path.exists() else kr.get(key,original)
  assert original is not None and patched is not None,name
  original_strings=strings(original);patched_strings=strings(patched)
  assert len(original_strings)==len(patched_strings),(name,'string count mismatch')
  # Patch archives also contain untouched Japanese tables. Their Unicode code
  # points overlap the custom Hangul glyph range; never transcode those entries.
  return [clean(new) if new!=old else re.sub('<[^>]*>','',new).replace('\r\n','\n').strip()
          for old,new in zip(original_strings,patched_strings)]
 itemnames=text('itemData');trees=text('skillTypeData');effects=text('skillData');armorname=text('armorSeriesData');b=archive(game/'nativeNX/arc/facility/blacksmith.arc')
 armor=[];skills=[];decos=[];recipes={};weapons=[];provisions={}
 def recipe(key,row,offset,stride,prov_at=None):
  mats=[]
  for j in range(4):
   iid,c=struct.unpack_from('<HB',row,offset+j*stride)
   if iid and c:mats.append([iid,c])
  prov=list(struct.unpack_from('<HB',row,prov_at)) if prov_at is not None else [0,0]
  recipes.setdefault(key,[]).append(dict(items=mats,group=prov[0],points=prov[1]))
 for part in range(1,6):
  for row in records(b['table\\armorCreateA%02d'%(part-1)],42):
   for id in struct.unpack_from('<4H',row):
    if id:recipe('a:%d:%d'%(part,id),row,10,4,26)
 for i,row in enumerate(records(r['table\\armorSeriesData'],127)):
  for p in range(1,6):
   if not row[5+p]:continue
   pts=[list(struct.unpack_from('<Hb',row,28+15*(p-1)+j*3)) for j in range(5)];pts=[x for x in pts if x[0]]
   armor.append(dict(id=i,part=p,name=armorname[10*i+p-1],rarity=row[103]+1,male=row[13],female=row[14],blade=1 if p==1 else row[15],gunner=1 if p==1 else row[16],slots=row[107+p],skills=pts))
 for i,row in enumerate(records(r['table\\skillTypeData'],19)):
  ids=struct.unpack_from('<7H',row,5);assert struct.unpack_from('<I',row)[0]==i
  skills.append(dict(id=i,name=trees[2*i],tiers=[dict(at=t,id=k,name=effects[2*k] if 2*k<len(effects) else '',description=effects[2*k+1] if 2*k+1<len(effects) else '') for t,k in zip([-20,-15,-10,10,15,20],ids[:6]) if k]))
 for i,row in enumerate(records(r['table\\decoData'],5)):
  id=2638+i;pts=[list(struct.unpack_from('<Bb',row,1+j*2)) for j in range(2)];decos.append(dict(id=id,name=itemnames[2*id],slots=row[0],rarity=records(r['table\\itemData'],44)[id][5]+1,skills=[p for p in pts if p[0]]))
 for row in records(b['table\\decoCreate'],16):recipe('d:%d'%struct.unpack_from('<H',row)[0],row,4,3)
 classes=[0,1,2,3,4,6,7,8,9,10,11,12,13,14]
 for cls in classes:
  names=text('weapon%02dMsgData'%cls)[::2];base=r['table\\weapon%02dBaseData'%cls];count=struct.unpack_from('<I',base,4)[0];stride=(len(base)-8)//count
  slots={};level=r['table\\weapon%02dLevelData'%cls];ls=(len(level)-8)//struct.unpack_from('<I',level,4)[0]
  # the slot count: the last byte of a blade's level row, byte 12 of a bow's, 10 of a bowgun's (checked against MHGenDatabase)
  si={10:12,4:10,6:10}.get(cls,ls-1)
  for row in records(level,ls):slots.setdefault(row[4],{})[row[5]]=row[si]
  parents={}
  for row in records(base,stride):
   pid=struct.unpack_from('<I',row)[0]
   for j in range(5):
    lv,child=row[-10+2*j:-8+2*j] if j<4 else row[-2:]
    if child:parents[child]=[pid,lv]
  for id,row in enumerate(records(base,stride)):
   if 3*id>=len(names):continue
   weapons.append(dict(cls=cls,id=id,name=names[3*id],final=names[min(3*id+2,len(names)-1)],rarity=row[11]+1,max=row[9],slots=slots.get(id,{}),parent=parents.get(id)))
  for row in records(b['table\\weaponCreateW%02d'%cls],38):recipe('w:%d:%d:1'%(cls,struct.unpack_from('<H',row,2)[0]),row,6,4,22)
  for row in records(b['table\\weaponProcessW%02d'%cls],32):
   id,lv=struct.unpack_from('<HH',row);recipe('u:%d:%d:%d'%(cls,id,lv),row,4,3,16)
 for i,row in enumerate(records(r['table\\itemData'],44)):
  value,*groups=struct.unpack_from('<B3H',row,27)
  for g in set(groups)-{0}:
   if value:provisions.setdefault(str(g),[]).append([i,value])
 # Quest-specific reward tables give verified hunt/quest routes for materials.
 questdata=json.loads(questfile.read_text());valid={q['id']:q for q in questdata['quests']};sources={}
 for p in sorted((game/'nativeNX/arc/quest').glob('q*.arc')):
  if not p.stem[1:].isdigit():continue
  id=int(p.stem[1:])
  if id not in valid:continue
  a=archive(p);pp=patch/'nativeNX/arc/quest'/p.name
  if pp.exists() and any(pp.read_bytes()):a.update(archive(pp))
  link=a.get('quest\\questLink\\questLink_%07d'%id,b'');tables=re.findall(rb'rem_(\d{6})',link)
  for slot,rem in enumerate(tables):
   if rem==b'000000':continue
   k='quest\\rem\\rem_'+rem.decode();raw=a.get(k)
   if raw is None:continue
   for j in range(raw[9]):
    iid,count,chance=struct.unpack_from('<HBB',raw,24+4*j)
    if iid and count and chance:sources.setdefault(str(iid),[]).append([id,slot,count,chance])
 items=[dict(id=i,name=itemnames[2*i],description=itemnames[2*i+1]) for i in range(len(itemnames)//2)]
 result=dict(format=1,nameSource='게임 장비 메시지: nativeNX/arc/ui/equipMsgData.arc',armor=armor,skills=skills,decos=decos,weapons=weapons,recipes=recipes,items=items,sources=sources,reach=reach(sources,questdata['quests']),provisions=provisions)
 assert len(armor)>4000 and len(skills)==206 and len(decos)==251
 out.write_text(json.dumps(result,ensure_ascii=False,separators=(',',':'))+'\n');print('armor',len(armor),'weapons',len(weapons),'recipes',len(recipes),'material source items',len(sources),'bytes',out.stat().st_size)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--romfs',type=Path,required=True);p.add_argument('--patch',type=Path,required=True);p.add_argument('--quests',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();main(a.romfs,a.patch,a.quests,a.output)
