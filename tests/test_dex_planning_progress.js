'use strict';
const assert=require('assert'),fs=require('fs'),path=require('path'),zlib=require('zlib'),vm=require('vm');
const root=path.join(__dirname,'..'),read=p=>fs.readFileSync(path.join(root,p));
// A real save (the "system" file of a save folder) whose progress the checks below describe: village 2 stars, hub 1 star,
// the 4 village 1-star key quests cleared. Give your own with MHXX_TEST_SAVE; without one the test is skipped.
const savePath=process.env.MHXX_TEST_SAVE||path.join(root,'local-build/dex4/before-device-test/system');
if(!fs.existsSync(savePath)){console.log('SKIP: no test save (set MHXX_TEST_SAVE to a save folder\'s system file)');process.exit(0);}
const equipment=JSON.parse(read('android/res/raw/dex_equipment.json')),qdata=JSON.parse(read('android/res/raw/dex_quests.json')),field=JSON.parse(read('android/res/raw/dex_field.json'));
const core=require('../android/res/raw/dex_builder_core.js');
const arc=read('game/romfs/nativeNX/arc/village/common.arc');let group;
for(let i=0;i<arc.readUInt16LE(6);i++){const p=12+80*i,name=arc.subarray(p,p+64).toString().split('\0')[0];if(name==='quest\\quest_group'){const size=arc.readUInt32LE(p+68),raw=arc.readUInt32LE(p+72)&0x1fffffff,off=arc.readUInt32LE(p+76),bytes=arc.subarray(off,off+size);group=size===raw?bytes:zlib.inflateSync(bytes);}}
assert(group);const indices=new Map();for(let i=0;i<group.readUInt32LE(4);i++){const id=group.readUInt32LE(8+7*i);if(!indices.has(id))indices.set(id,i);}
for(const q of qdata.quests)assert.equal(q.saveIndex,indices.get(q.id)??-1);
assert.equal(qdata.quests.find(q=>q.id===107).saveIndex,7);
const save=fs.readFileSync(savePath),base=36+save.readUInt32LE(52+save[43]*4),cleared=[];
for(let i=1;i<1509;i++)if(save[base+0x2c77+(i>>3)]&(1<<(i&7)))cleared.push(i);
const key=qdata.quests.filter(q=>q.group===1);assert.equal(key.filter(q=>cleared.includes(q.saveIndex)).length,4);assert.equal(key.length,4);
const gear=[];for(let i=0;i<2000;i++){const p=base+0x62ee+i*36,w=save.readUInt16LE(p),type=w&31;if(!type)continue;gear.push({box:i,type,id:save.readUInt16LE(p+2),level:((w>>>5)&31)+1,decos:[0,1,2].map(j=>save.readUInt16LE(p+6+j*2)).filter(x=>x>0)});}
const inventory={name:'Hunter',saved:1,gear,equipped:Array.from({length:7},(_,i)=>save.readUInt16LE(base+0x23b39+2*i)),cls:7,style:5,gender:1,items:{},decoAvailable:{},villageStars:2,hubStars:1,clearedIndices:cleared};
assert.equal(core.progressRarity(inventory,qdata),3);assert.equal(core.progressRarity({...inventory,hubStars:4},qdata),7);
const g=qdata.quests.find(q=>q.category==='집회소'&&q.stars>=11&&q.saveIndex>0);assert(g);assert.equal(core.progressRarity({...inventory,clearedIndices:[g.saveIndex]},qdata),10);
const jp=/[\u3041-\u3096\u30a1-\u30fa\u4e00-\u9fff]/;for(const k of ['armor','weapons'])for(const r of equipment[k])assert(!jp.test(r.name),r.name);
const ix=core.makeIndex(equipment),baseline=core.equippedBuild(inventory),summary=core.buildSummary(baseline,baseline,ix,inventory);assert.equal(summary.changed.length,0);assert.equal(summary.newArmor,0);
for(const p of [1,2,3,4,5])assert(/[가-힣]/.test(ix.armor[p+':'+baseline.armor[p-1]].name));
const storage=new Map(),element={innerHTML:'',textContent:''};const ctx={console,setTimeout,document:{getElementById:()=>element},localStorage:{getItem:k=>storage.get(k)||null,setItem:(k,v)=>storage.set(k,v)},window:{scrollTo(){}},EQUIPMENT:equipment,QUEST_DATA:qdata,FIELD_DATA:field,MAP_DATA:null,fixture:inventory};vm.createContext(ctx);
let html=read('android/res/raw/dex_builder.html').toString().split('<script>')[1].split('</script>')[0];html=html.slice(html.indexOf('const ix='));
vm.runInContext(read('android/res/raw/dex_builder_core.js')+'\n'+read('android/res/raw/dex_field_core.js')+'\n'+html,ctx);
assert.equal(vm.runInContext('CLASSES.find(x=>x[0]===4)[1]',ctx),'헤비보우건');assert.equal(vm.runInContext('CLASSES.find(x=>x[0]===6)[1]',ctx),'라이트보우건');
vm.runInContext("window.setInventory(fixture);view='build';render()",ctx);assert(element.innerHTML.includes('체인 헤드'));assert(element.innerHTML.includes('추천 범위 하위'));
vm.runInContext("suggestedTargets('starter')",ctx);
(async()=>{await vm.runInContext('runSearch()',ctx);assert(element.innerHTML.includes('후보 비교'));assert(element.innerHTML.includes('바뀌는 장비'));assert(element.innerHTML.includes('부족 소재부터 보기'));
vm.runInContext('applyCandidate(0,true);trackMissing()',ctx);assert(element.innerHTML.includes('필요 소재'));assert(storage.has('mhxx-farm-goals'));
assert.equal(fs.readFileSync(savePath).equals(save),true);
console.log('PASS: MHXX quest index/duplicate handling, real saved key completion, progression range, patch equipment names without Japanese leftovers, candidate comparison, material tracking, immutable save');})().catch(e=>{console.error(e);process.exit(1)});
