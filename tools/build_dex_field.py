#!/usr/bin/env python3
"""Join public MHGU field facts to local MHXX IDs, recording cross-version scope."""
import argparse,collections,hashlib,json,re,sqlite3,struct
from pathlib import Path
from build_dex_data import archive,strings

def build(game,patch,dbpath,quests):
 r=archive(game/'nativeNX/arc/resident.arc');kr=archive(patch/'nativeNX/arc/resident.arc')
 f=kr['GUI\\02_common\\font\\font_festa'];n=struct.unpack_from('<I',f,28)[0];codes=[struct.unpack_from('<I',f,len(f)-20*n+i*20)[0] for i in range(n)];start=codes.index(0x7a00)
 mp={chr(codes[start+i]):bytes([176+i//94,161+i%94]).decode('cp949') for i in range(2350)}
 def clean(x):return re.sub('<[^>]*>','',''.join(mp.get(c,c) for c in x)).replace('\r\n','\n').strip()
 c=sqlite3.connect('file:'+str(dbpath.resolve())+'?mode=ro',uri=True);c.row_factory=sqlite3.Row
 original=strings(r['GUI\\06_msg\\monsterName_jpn']);translated=strings(kr['GUI\\06_msg\\monsterName_jpn']);assert len(original)==len(translated)
 monster_names={a:clean(b) if a!=b else a for a,b in zip(original,translated)}
 oldplaces=strings(r['GUI\\06_msg\\questMessage_jpn']);newplaces=strings(kr['GUI\\06_msg\\questMessage_jpn']);places={}
 for a,b in zip(oldplaces,newplaces):
  if a not in places:places[a]=clean(b) if a!=b else a
 def place(name):
  if name in places:return places[name]
  for a,b in places.items():
   if a.startswith(name+'＜'):return b.split('・')[0]
  raise ValueError('unmapped location '+name)
 locations=[dict(id=x['_id'],name=(places[x['name_ja']+'＜夜＞'] if x['_id'] in (101,102,103,104) else places[x['name_ja']+'＜昼＞'] if x['_id'] in (1,2,3,4) else place(x['name_ja'])),jp=x['name_ja']) for x in c.execute('select * from locations')]
 loc={x['id']:x['name'] for x in locations}
 raw=r['table\\itemData'];itemcount=struct.unpack_from('<I',raw,4)[0]
 ids={x[0] for x in c.execute('select item_id from gathering union select item_id from hunting_rewards')}
 for i in ids:
  assert 0<i<itemcount,i
  db=c.execute('select rarity,carry_capacity,buy,sell from items where _id=?',(i,)).fetchone();row=raw[8+i*44:8+(i+1)*44]
  actual=(row[5]+1,row[6],struct.unpack_from('<I',row,23)[0],struct.unpack_from('<I',row,19)[0]);assert tuple(db)==actual,(i,tuple(db),actual)
 def areas(s):return [int(x) for x in re.findall(r'\d+',str(s))] if s is not None else []
 monsters=[];validq={q['id']:q for q in quests['quests']};questmonsters=collections.defaultdict(set)
 for x in c.execute('select * from monsters'):
  assert x['name_ja'] in monster_names,x['name_ja']
  habitats=[dict(location=h['location_id'],start=areas(h['start_area']),move=areas(h['move_area']),rest=areas(h['rest_area'])) for h in c.execute('select * from monster_habitat where monster_id=?',(x['_id'],))]
  qids=[]
  for q in c.execute('select q.* from quests q join monster_to_quest m on m.quest_id=q._id where m.monster_id=?',(x['_id'],)):
   actual=validq.get(q['_id']);lname=loc.get(q['location_id'],'')
   if actual and actual['minutes']==q['time_limit'] and actual['stars']==q['stars'] and lname and actual['stage'].split('・')[0]==lname.split('・')[0]:qids.append(q['_id']);questmonsters[q['_id']].add(x['_id'])
  monsters.append(dict(id=x['_id'],name=monster_names[x['name_ja']],jp=x['name_ja'],small=x['class']=='1',habitats=habitats,quests=sorted(set(qids))))
 site={'Bug':'곤충 채집','Gather':'채집','Mine':'채광','Fishing (Goldenfish Bait)':'낚시 · 황금어 미끼','Fishing (Mega Fishing Fly)':'낚시 · 대형 미끼','Fishing (No Bait)':'낚시','Fishing (Sushifish Bait)':'낚시 · 회어 미끼','Fishing (Burst Bait)':'낚시 · 파열 미끼'}
 gathering=collections.defaultdict(list);drops=collections.defaultdict(list)
 for x in c.execute('select * from gathering'):
  if not x['percentage']:continue
  assert 0<x['percentage']<=100,x['percentage']
  assert x['site'] in site,x['site']
  gathering[str(x['item_id'])].append(dict(location=x['location_id'],area=x['area'].replace('Area ','구역 ').replace('Secret','비경'),site=site[x['site']],rank=x['rank'],quantity=x['quantity'],chance=x['percentage'],fixed=x['fixed'],rare=x['rare'],group=x['group_num']))
 for x in c.execute('select * from hunting_rewards'):
  if not x['percentage']:continue
  assert 0<x['percentage']<=100,x['percentage']
  drops[str(x['item_id'])].append(dict(monster=x['monster_id'],condition=x['condition'],rank=x['rank'],quantity=x['stack_size'],chance=x['percentage']))
 return dict(format=1,source=dict(name='Gathering Hall Studios MHGU Database',url='https://github.com/gatheringhallstudios/MHGenDatabase',license='MIT',db_sha256=hashlib.sha256(dbpath.read_bytes()).hexdigest(),scope='MHGU 참고 자료 · MHXX 아이템 ID/기본 수치 및 몬스터 일본어명 대조. 퀘스트별 차이 가능. 이동 구역은 고정 순서가 아님.'),locations=locations,monsters=monsters,gathering=gathering,drops=drops,questMonsters={str(k):sorted(v) for k,v in questmonsters.items()},validation=dict(item_ids_checked=len(ids),item_fields=['rarity','carry_capacity','buy','sell']))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--romfs',type=Path,required=True);p.add_argument('--patch',type=Path,required=True);p.add_argument('--database',type=Path,required=True);p.add_argument('--quests',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();d=build(a.romfs,a.patch,a.database,json.loads(a.quests.read_text()));a.output.write_text(json.dumps(d,ensure_ascii=False,separators=(',',':'))+'\n');print('monsters',len(d['monsters']),'gathering',sum(map(len,d['gathering'].values())),'drops',sum(map(len,d['drops'].values())),'quests',len(d['questMonsters']))
