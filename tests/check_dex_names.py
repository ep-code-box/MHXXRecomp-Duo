#!/usr/bin/env python3
"""Compare the runtime Java text reader against locally generated patch tables."""
import argparse,base64,json,pathlib,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--romfs',type=pathlib.Path,required=True);p.add_argument('--patch',type=pathlib.Path,required=True);p.add_argument('--equipment',type=pathlib.Path,required=True);a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1];data=json.loads(a.equipment.read_text())
with tempfile.TemporaryDirectory(prefix='mhxx-dextext-') as out:
 subprocess.run(['javac','-d',out,str(root/'android/java/io/github/morerokk/mhgurecomp/DexText.java'),str(root/'tests/TestDexText.java')],check=True)
 def names(table):
  raw=subprocess.check_output(['java','-cp',out,'io.github.morerokk.mhgurecomp.TestDexText',str(a.patch.resolve()),str(a.romfs.resolve()),table])
  return [base64.b64decode(line).decode() for line in raw.splitlines()]
 armor=names('armorSeriesData');items=names('itemData');skill=names('skillTypeData')
 for row in data['armor']:assert row['name']==armor[10*row['id']+row['part']-1],row
 for row in data['items']:assert row['name']==items[2*row['id']],row
 for row in data['skills']:assert row['name']==skill[2*row['id']],row
 for cls in [0,1,2,3,4,6,7,8,9,10,11,12,13,14]:
  table=names('weapon%02dMsgData'%cls)
  for row in data['weapons']:
   if row['cls']==cls:assert row['name']==table[6*row['id']] and row['final']==table[6*row['id']+4],row
print('PASS: runtime text reader matches full locally generated equipment/item/skill names')
