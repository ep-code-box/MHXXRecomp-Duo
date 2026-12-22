#!/usr/bin/env python3
"""Monster rewards in dex_field.json from tables proven against the game's own files (run after build_dex_field).

The MHGU database names each table (monster, rank, condition); the game's result.arc holds the numbers:
enemy\\hagi (carves, shinies), quest\\bui (captures, breaks), table\\MonNyanRewardEnemy (Meownster Hunters) and
quest\\rem (an invader's reward). A table goes in only when the game has the very same one for that rank; guide sites round
these rates (a list there can add up to 110%). Conditions stay the database's (the companion names them). Gathering and fishing are checked the same way.
"""
import argparse,collections,json,re,sqlite3,struct
from pathlib import Path
from build_dex_data import archive
STEP={'LR':1,'HR':2,'G':4}  # the game's reward sets: 0 low (first villages), 1 low, 2 high, 3 unused, 4 G

def runs(b,start):
 """The [chance, count, item] lists from start on, each ended by a row whose chance is 255."""
 out=[];cur=[]
 for p in range(start,len(b)-3,4):
  c,n,i=struct.unpack_from('<BBH',b,p)
  if c==255:
   if cur:out.append(frozenset(cur));cur=[]
  elif c:cur.append((i,n,c))
 return out+([frozenset(cur)] if cur else [])
def ends_at_100(b):
 """Every list of a stage file whose chances make 100, read back from its end mark (the lists are not aligned)."""
 out=set()
 for m in re.finditer(b'\xff\0\0\0',b):
  p=m.start();cur=[];total=0
  while p>=4 and total<100:
   p-=4;c,n,i=struct.unpack_from('<BBH',b,p)
   if not(c<=100 and 0<n<100 and 0<i<3000):break
   if c:cur.append((i,n,c));total+=c  # (a few lists hold a row of no chance)
  if total==100:out.add(frozenset(cur))
 return out
def carve_counts(pages,monsters):
 """How often a body / a tail is carved, from the cached guide pages: the one number here the game's tables do not hold.
 Only the "about N a hunt" estimates use it."""
 out={}
 for m in monsters:
  path=pages/m['source']['url'].rsplit('/',1)[1] if pages and 'source' in m and m['source'].get('url') else None
  if path is None or not path.exists():continue
  t=re.sub(r'<[^>]*>|\s','',path.read_bytes().decode('cp932','replace'))
  body=re.search(r'本体剥ぎ取り(\d+)回',t);tail=re.search(r'尻尾剥ぎ取り(\d+)回',t)
  if body:out[m['id']]=int(body[1]),int(tail[1]) if tail else 1
 return out
def main(a):
 data=json.loads(a.input.read_text());arc=a.romfs/'nativeNX/arc';result=archive(arc/'result.arc')
 db=sqlite3.connect('file:'+str(a.database.resolve())+'?mode=ro',uri=True)
 own=collections.defaultdict(set);every=collections.defaultdict(set);carves=carve_counts(a.pages,data['monsters'])
 for k,b in result.items():
  m=re.fullmatch(r'enemy\\hagi\\hagi_s(\d)_(ems?)(\d{3})_(\d\d)',k)
  if m:
   key=(int(m[1]),m[2]=='ems',int(m[3]),int(m[4]));own[key]|=set(runs(b,26))
 for s in range(5):
  b=result['quest\\bui\\bui_s%d'%s];n=struct.unpack_from('<I',b,4)[0];assert len(b)==8+462*n
  for i in range(n):
   r=b[8+462*i:8+462*(i+1)];own[(s,False,r[0],r[1])]|=set(runs(r,38))
 for (s,*_),v in own.items():every[s]|=v
 nyan=archive(arc/'village/common.arc')['table\\MonNyanRewardEnemy'];nyanlists=set()
 for i in range(struct.unpack_from('<I',nyan,4)[0]):
  for r in range(3):
   rows=[struct.unpack_from('<IBB',nyan,12+58*i+18*r+6*j) for j in range(3)];nyanlists.add(frozenset(x for x in rows if x[0] and x[2]))
 tables=collections.defaultdict(list)
 for m,rank,cond,item,n,p in db.execute('select monster_id,rank,condition,item_id,stack_size,percentage from hunting_rewards order by _id'):
  if p:tables[(m,rank,cond)].append((item,n,p))
 drops=collections.defaultdict(list);wrong=[];count=collections.Counter()
 for (m,rank,cond),rows in tables.items():
  small=m>=0x1000;key=(STEP[rank],small,m&0xff,(m>>8)&15);rowset=frozenset(rows)
  if cond=='Meowster Hunter':ok=rowset in nyanlists
  elif cond.startswith(('Neset','Break Neset')):ok=rowset in every[STEP[rank]]  # (the structure's own id)
  else:ok=rowset in own[key]
  count['ok' if ok else 'wrong']+=1
  if not ok:wrong.append((m,rank,cond));continue
  body,tail=carves.get(m,(1 if small else 3,1));times=body if cond=='Body Carve' else tail if cond=='Tail Carve' else 1
  for item,n,p in rows:
   row=dict(monster=m,condition=cond,rank=rank,quantity=n,chance=p,source=dict(game='MHXX'))
   if times>1:row['times']=times
   drops[str(item)].append(row)
 # an invader's reward: the old source's list tells which of the game's tables it is (same items and counts), no more
 rem={}
 for k,b in result.items():
  if k.startswith('quest\\rem\\'):rem[k]=[x for x in (struct.unpack_from('<HBB',b,24+4*j) for j in range(b[9])) if x[0] and x[2]]
 old=collections.defaultdict(set);invader={'난입 보상','Invader'}  # (the MHGU database has none: only a list brought in another way)
 for item,rows in data['drops'].items():
  for r in rows:
   if r['condition'] in invader:old[(r['monster'],r['rank'])].add((int(item),r['quantity']))
 for (m,rank),items in old.items():
  hits={tuple(v) for v in rem.values() if {(i,n) for i,n,_ in v}==items and sum(x[2] for x in v)==100}
  count['invader '+('ok' if len(hits)==1 else 'left out')]+=1
  if len(hits)==1:
   for item,n,p in next(iter(hits)):drops[str(item)].append(dict(monster=m,condition='난입 보상',rank=rank,quantity=n,chance=p,source=dict(game='MHXX')))
 # gathering and fishing: checked, not changed
 ground={}
 for path in (arc/'stage/map_com').glob('m*.arc'):
  for k,b in archive(path).items():
   m=re.search(r'\\m(\d\d)[dn]_(low|high|g)$',k)
   if m:ground.setdefault((int(m[1]),{'low':'LR','high':'HR','g':'G'}[m[2]]),set()).update(ends_at_100(b))
 b=archive(arc/'quest.arc')['quest\\fishData'];fish={}
 for i in range(struct.unpack_from('<I',b,4)[0]):
  r=b[8+24*i:32+24*i];fish[tuple(r[:4])]=sorted(x for x in r[4:] if x)
 bait={'No Bait':0,'Goldenfish Bait':1,'Burst Bait':2,'Sushifish Bait':3,'Mega Fishing Fly':4};spots=collections.defaultdict(list)
 for item,loc,area,site,rank,fx,rare,g,n,p in db.execute('select item_id,location_id,area,site,rank,fixed,rare,group_num,quantity,percentage from gathering'):
  if p:spots[(loc-100 if 101<=loc<=104 else loc,loc,area,site,rank,fx,rare,g)].append((item,n,p))
 for (stage,loc,area,site,rank,*_),rows in spots.items():
  f=re.fullmatch(r'Fishing \((.+)\)',site)
  if f:ok=fish.get((stage,int((re.findall(r'\d+',area) or ['0'])[0]),bait[f[1]],STEP[rank]))==sorted(x[2] for x in rows)
  else:ok=frozenset(rows) in ground.get((stage,rank),())
  count['gather ok' if ok else 'gather wrong']+=1
  if not ok:wrong.append((loc,area,site,rank))
 print(dict(count));print('not in the game:',wrong[:20])
 if count['wrong'] or count['gather wrong']:raise SystemExit('a table differs from the game: nothing written')
 data['drops']=dict(drops);data['rewardCheck']=dict(count);data['source']['priority']='Rewards, gathering: every table found in the game files'
 a.output.write_text(json.dumps(data,ensure_ascii=False,separators=(',',':'))+'\n')
if __name__=='__main__':
 p=argparse.ArgumentParser()
 for x in ('input','romfs','database','output'):p.add_argument('--'+x,type=Path,required=True)
 p.add_argument('--pages',type=Path,help='cached guide pages, for how often a body / a tail is carved (without: 3 and 1)')
 main(p.parse_args())
