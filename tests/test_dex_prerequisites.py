#!/usr/bin/env python3
import json, pathlib, hashlib, zipfile
root=pathlib.Path(__file__).resolve().parents[1]
rules=json.loads((root/'android/res/raw/dex_progress.json').read_text())
quests={q['id']:q for q in json.loads((root/'android/res/raw/dex_quests.json').read_text())['quests']}
def closure(qid, cleared=frozenset(), stack=()):
 assert qid not in stack, ('dependency cycle', stack, qid)
 result=[]
 for options in rules['requires'].get(str(qid),{}).get('needs',[]):
  assert options and all(x in quests and quests[x]['saveIndex']>=0 for x in options)
  if any(x in cleared for x in options):continue
  candidate=options[0]
  result+=closure(candidate,cleared,(*stack,qid))+[candidate]
 return result
for qid in rules['requires']:closure(int(qid))
assert closure(504)==[220,219,318,319]
assert closure(508)==[225,224,323,324]
assert closure(510)==[230,229,328,329]
assert closure(504,{320})==[] # second variant clears the same prerequisite
assert closure(504,{220,219})==[318,319]
assert closure(107)==[106]
assert closure(716,{717})==[709,710]
assert closure(804,{807,802})==[809,811]
assert closure(901,{907,908,909,910})==[916]
assert closure(901,{916})==[]
assert closure(332)==[304,311,308]
for qid,group in rules['keys'].items():
 q=quests[int(qid)];assert q['kind']=='key' and q['group']==group
assert quests[308]['alternative']==quests[309]['alternative']!=0
for targets in ([504,508,510],[308,309]):assert all(quests[q]['saveIndex']>=0 for q in targets)
print('PASS: three village chief unlock chains, shared quest variants, intra-key prerequisites, repaired key classification, valid completion indices, acyclic rules')
