'use strict';
const fs=require('fs'),assert=require('assert'),vm=require('vm');
const root=require('path').join(__dirname,'..');
const field=JSON.parse(fs.readFileSync(root+'/android/res/raw/dex_field.json','utf8'));
const quests=JSON.parse(fs.readFileSync(root+'/android/res/raw/dex_quests.json','utf8'));
const equipment=JSON.parse(fs.readFileSync(root+'/android/res/raw/dex_equipment.json','utf8'));
const api=require(root+'/android/res/raw/dex_field_core.js'),ix=api.fieldIndex(field);
assert.equal(field.validation.item_ids_checked,1556);
for(const rows of Object.values(field.gathering))for(const r of rows){assert(ix.locations[r.location]);assert(r.chance>0&&r.chance<=100);assert(['LR','HR','G'].includes(r.rank));}
for(const rows of Object.values(field.drops))for(const r of rows){assert(ix.monsters[r.monster]);assert(r.chance>0&&r.chance<=100);}
for(const rows of Object.values(field.drops))for(const r of rows)assert(!/[A-Za-z]{3}/.test(api.fieldCondition(r.condition)),r.condition);
assert.equal(api.fieldBaseLocation(101),1);assert.equal(api.questFieldRank({id:1011401,stars:14,category:'기타·이벤트'}),'G');
const m=field.monsters.find(m=>m.jp==='ドスマッカォ');assert(m.name.includes('맛카오'));
const h=m.habitats.find(h=>h.location===1);assert.deepEqual(h.start,[5]);assert.deepEqual(h.rest,[8]);
assert(api.fieldGatherRows(field,320,'LR').length);assert(api.fieldGatherRows(field,320,'LR').every(x=>x.rank==='LR'));
assert.equal(api.fieldCondition('Body Carve'),'본체 갈무리');assert.equal(api.fieldCondition('Break Head G1-2'),'머리 파괴 G1-2');
const storage=new Map(),element={innerHTML:'',textContent:''};
const mapsPath=root+'/android/res/raw/dex_maps.json',maps=fs.existsSync(mapsPath)?JSON.parse(fs.readFileSync(mapsPath,'utf8')):null;
const ctx={console,setTimeout,document:{getElementById:()=>element},localStorage:{getItem:k=>storage.get(k)||null,setItem:(k,v)=>storage.set(k,v)},window:{scrollTo(){}},EQUIPMENT:equipment,QUEST_DATA:quests,FIELD_DATA:field,MAP_DATA:maps};vm.createContext(ctx);
let html=fs.readFileSync(root+'/android/res/raw/dex_builder.html','utf8').split('<script>')[1].split('</script>')[0];
html=html.slice(html.indexOf('const ix='));
vm.runInContext(fs.readFileSync(root+'/android/res/raw/dex_builder_core.js','utf8')+'\n'+fs.readFileSync(root+'/android/res/raw/dex_field_core.js','utf8')+'\n'+html,ctx);
vm.runInContext('viewFieldQuest(206)',ctx);assert(element.innerHTML.includes('도스맛카오'));assert(element.innerHTML.includes('시작 구역'));assert(element.innerHTML.includes('정해진 이동 순서는 없어요'));
if(maps){assert(element.innerHTML.includes('data:image/png;base64,'));assert(element.innerHTML.includes('>시작<'));assert(element.innerHTML.includes('>휴식<'));}
vm.runInContext("sourceItem=320;sourceExpanded=true;view='materials';render()",ctx);assert(element.innerHTML.includes('채광'));assert(element.innerHTML.includes('구역 3'));assert(element.innerHTML.includes('src-tabs'));assert(element.innerHTML.includes('퀘스트 '));
assert.equal(vm.runInContext('viewFieldQuest(107);fieldLocation',ctx),101);
vm.runInContext('viewMonster(4130)',ctx);assert(element.innerHTML.includes('구역 단위 출현 자료가 없어요'));assert(element.innerHTML.includes('출현 퀘스트'));
vm.runInContext("fieldMonster=null;fieldLocation=1;view='field';render()",ctx);assert(element.innerHTML.includes('구역별 채집'));assert(element.innerHTML.includes('채광'));
if(maps){assert(element.innerHTML.includes('class="map"'));const mapsOff=vm.runInContext("mapHTML(22,[{area:'11',kind:'gather',tag:'x'},{area:'3',kind:'gather',tag:'y'}])",ctx);assert(mapsOff.includes('지도에 번호가 없는 곳: 구역 11'));assert.equal(vm.runInContext("mapHTML(101,[{area:'6',kind:'start',tag:'시작'}])",ctx).includes('base64'),true);}
console.log('PASS: field references; ranks; verified area facts; quest context; material gathering; missing-area disclosure; region view'+(maps?'; hunting maps (habitat, region, off-map areas, night = day map)':' (no dex_maps.json: maps not checked)')+'');
