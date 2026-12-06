#!/usr/bin/env python3
"""Build a private offline quest index from the player's MHXX 1.5.1 + Korean patch.
No game data is downloaded. Output is generated, not a distributable source asset.
"""
import argparse, hashlib, json, re, struct, zlib
from pathlib import Path

def archive(path):
 b=path.read_bytes(); assert b[:4]==b'ARC\0',path
 result={}
 for i in range(struct.unpack_from('<H',b,6)[0]):
  e=b[12+i*80:92+i*80]; name=e[:64].split(b'\0')[0].decode('utf-8');_,size,rawsize,off=struct.unpack_from('<4I',e,64);raw=b[off:off+size]
  data=zlib.decompress(raw) if size!=(rawsize&0x1fffffff) or raw[:1]==b'\x78' else raw
  assert len(data)==rawsize&0x1fffffff,(path,name)
  result[name]=data
 return result

def strings(b):
 assert b[:4]==b'GMD\0'; count=struct.unpack_from('<I',b,24)[0];size=struct.unpack_from('<I',b,32)[0]
 return [s.decode('utf-8') for s in b[-size:].split(b'\0')[:count]]

def build(game,patch):
 base=game/'nativeNX/arc';kr=patch/'nativeNX/arc';r=archive(kr/'resident.arc');font=r['GUI\\02_common\\font\\font_festa'];count=struct.unpack_from('<I',font,28)[0]
 codes=[struct.unpack_from('<I',font,len(font)-20*count+i*20)[0] for i in range(count)];start=codes.index(0x7a00)
 mapping={chr(codes[start+i]):bytes([0xb0+i//94,0xa1+i%94]).decode('cp949') for i in range(2350)}
 def text(s):
  s=''.join(mapping.get(c,c) for c in s).replace('\r\n','\n');s=re.sub(r'<[^>]*>','',s)
  return s.strip()
 places=[text(s) for s in strings(r['GUI\\06_msg\\questMessage_jpn'])]
 stage_entries={1:4,101:5,2:6,102:7,3:8,103:9,4:10,104:11,5:12,6:13,7:14,8:15,9:26,10:27,11:16,12:19,13:17,14:18,15:28,16:21,17:20,18:24,19:22,20:23,21:25,22:114,23:115,24:116,25:117,26:118,27:119}
 groups={};alternatives={};save_indices={};g=archive(base/'village/common.arc')
 for key,b in g.items():
  if key.endswith('quest_group'):
   n=struct.unpack_from('<I',b,4)[0];assert len(b)==8+n*7
   for i in range(n):
    q,group=struct.unpack_from('<IB',b,8+i*7);groups.setdefault(q,group);alternatives.setdefault(q,b[8+i*7+5]);save_indices.setdefault(q,i)
 assert groups.get(107)==1 and groups.get(206)==25, 'MHXX key-group validation'
 quests=[]; disabled=[]
 for path in sorted((base/'quest').glob('q*.arc')):
  if not re.fullmatch(r'q\d{7}',path.stem):continue
  qid=int(path.stem[1:]);data=archive(path);local=kr/'quest'/path.name
  if local.exists():
   if not any(local.read_bytes()):disabled.append(qid);continue
   data.update(archive(local))
  k='quest\\questData\\questData_%07d'%qid
  if k not in data or k+'_jpn' not in data:continue
  b=data[k];assert len(b)==249,(qid,len(b));assert struct.unpack_from('<I',b,12)[0]==qid
  t=[text(s) for s in strings(data[k+'_jpn'])]
  if not t or not t[0] or 'DUMMY' in t[0] or qid==0:continue
  assert len(t)==7,(qid,len(t))
  cat='마을' if qid<10000 else '집회소' if qid<100000 else '마을 냥타' if qid<110000 else '집회소 냥타' if qid<120000 else '기타·이벤트'
  stars=b[18];stage=b[20];group=groups.get(qid,0)
  # A group identifies related keys/urgent, not whether this specific quest is urgent.
  quests.append(dict(id=qid,title=t[0],client=t[1],description=t[2],others=t[3],goal=t[4],failure=t[5],sub=t[6],category=cat,stars=stars,stage=places[stage_entries[stage]] if stage in stage_entries else '지역 %d'%stage,minutes=b[22],group=group,alternative=alternatives.get(qid,0),saveIndex=save_indices.get(qid,-1),kind='key' if 1<=group<=23 else 'urgent' if 24<=group<=46 else 'normal'))
 assert len(quests)>1000
 for id,needle in [(107,'쟈기'),(206,'무법자')]:assert needle in next(q for q in quests if q['id']==id)['title']
 rules=json.loads((Path(__file__).resolve().parents[1]/'android/res/raw/dex_progress.json').read_text())
 for q in quests:
  if str(q['id']) in rules['keys']:
   q['gameGroup']=q['group'];q['group']=rules['keys'][str(q['id'])];q['kind']='key'
 return dict(format=1,game='MHXX 일본판 1.5.1 · 한글패치 v2',quests=quests,disabled_by_patch=disabled)

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--romfs',type=Path,required=True);p.add_argument('--patch-romfs',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();data=build(a.romfs,a.patch_romfs);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(data,ensure_ascii=False,separators=(',',':'))+'\n');print(len(data['quests']),'quests',hashlib.sha256(a.output.read_bytes()).hexdigest())
