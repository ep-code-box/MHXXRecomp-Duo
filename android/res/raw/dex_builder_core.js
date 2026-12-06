'use strict';
function makeIndex(data){
 const ix={data,armor:{},weapons:{},decos:{},skills:{},items:{}};
 for(const a of data.armor)ix.armor[a.part+':'+a.id]=a;
 for(const w of data.weapons)ix.weapons[w.cls+':'+w.id]=w;
 for(const d of data.decos)ix.decos[d.id]=d;
 for(const s of data.skills)ix.skills[s.id]=s;
 for(const i of data.items)ix.items[i.id]=i;
 return ix;
}
function addPoints(to,points,m=1){for(const [t,p] of points||[])if(t!==203)to[t]=(to[t]||0)+p*m;}
function weaponSlots(w,ix){const d=w&&ix.weapons[w.cls+':'+w.id];return d?+(d.slots[w.level]||0):0;}
function pieceSlots(build,ix){return [weaponSlots(build.weapon,ix),...build.armor.map((id,p)=>ix.armor[(p+1)+':'+id]?.slots||0),build.charm?.slots||0];}
function calculate(build,ix){
 const totals={},byPart=[],errors=[],cap=pieceSlots(build,ix);let torso=0;
 for(let p=0;p<7;p++){
  const pts={};if(p>=1&&p<=5){const a=ix.armor[p+':'+build.armor[p-1]];if(a){addPoints(pts,a.skills);if(a.skills.some(x=>x[0]===203))torso++;}}
  if(p===6)addPoints(pts,build.charm?.skills);
  let used=0;
  for(const id of build.decos?.[p]||[]){const d=ix.decos[id];if(!d){errors.push('알 수 없는 장식주 '+id);continue;}used+=d.slots;addPoints(pts,d.skills);}
  if(used>cap[p])errors.push((['무기','머리','몸통','팔','허리','다리','호석'][p])+' 슬롯 초과');
  byPart.push(pts);
 }
 for(let p=0;p<6;p++)for(const [t,v] of Object.entries(byPart[p]))totals[t]=(totals[t]||0)+v*(p===2?1+torso:1);
 const raw={...totals};for(const [t,v] of Object.entries(byPart[6]))raw[t]=(raw[t]||0)+v;
 const secret=(raw[204]||0)>=10;
 const boost=(raw[205]||0)+(secret&&(raw[205]||0)!==0?2:0)>=10;
 for(const [t,v] of Object.entries(byPart[6]))totals[t]=(totals[t]||0)+v*(boost?2:1);
 if(secret)for(const t of Object.keys(totals))if(totals[t]!==0&&+t!==203)totals[t]+=2;
 const active=[];
 for(const [t,v] of Object.entries(totals)){
  const sk=ix.skills[t];if(!sk||v===0)continue;
  const list=sk.tiers.filter(x=>v>0?x.at>0&&v>=x.at:x.at<0&&v<=x.at).sort((a,b)=>v>0?b.at-a.at:a.at-b.at);
  if(list.length)active.push({tree:+t,points:v,...list[0]});
 }
 return {totals,active,errors,torso,secret,boost,slots:cap};
}
function deficit(result,targets){return targets.reduce((s,t)=>s+Math.max(0,t.at-(result.totals[t.tree]||0)),0);}
function fillDecos(build,ix,targets,opt={}){
 const b=JSON.parse(JSON.stringify(build));b.decos=Array.from({length:7},()=>[]);let score=deficit(calculate(b,ix),targets);
 for(let step=0;step<21&&score>0;step++){
  let best=null;
  const caps=pieceSlots(b,ix);
  for(let p=0;p<7;p++){
   const free=caps[p]-b.decos[p].reduce((n,id)=>n+ix.decos[id].slots,0);
   for(const d of ix.data.decos){
    if(d.slots<1||d.slots>free||(d.rarity>(opt.rarity||99)&&!(opt.inventory?.decoAvailable?.[d.id]>0))||!d.skills.some(([t,v])=>v>0&&targets.some(x=>x.tree===t)))continue;
    b.decos[p].push(d.id);const r=calculate(b,ix);const s=deficit(r,targets);b.decos[p].pop();
    if(s<score&&(!best||s<best.score||s===best.score&&d.slots<best.slots))best={p,id:d.id,score:s,slots:d.slots};
   }
  }
  if(!best)break;b.decos[best.p].push(best.id);score=best.score;
 }
 return b;
}
function equippedBuild(inv){
 const byBox=Object.fromEntries((inv?.gear||[]).map(g=>[g.box,g]));const e=(inv?.equipped||[]).map(i=>byBox[i]);
 return {cls:inv?.cls===15?7:inv?.cls||7,style:inv?.style||0,weapon:e[0]?{cls:e[0].type-7,id:e[0].id,level:e[0].level}:null,armor:Array.from({length:5},(_,i)=>e[i+1]?.id??null),charm:e[6]||null,decos:Array.from({length:7},(_,i)=>[...(e[i]?.decos||[])])};
}
function buildSummary(candidate,baseline,ix,inv){
 const plan=materialPlan(candidate,ix,inv,{}),changed=[];
 for(let p=1;p<=5;p++)if(candidate.armor[p-1]!==baseline.armor[p-1])changed.push(p);
 return {changed,plan,missingTypes:plan.materials.filter(m=>m.missing>0).length,missingUnits:plan.materials.reduce((n,m)=>n+m.missing,0),newArmor:candidate.armor.filter((id,p)=>id!=null&&!(inv?.gear||[]).some(g=>g.type===p+1&&g.id===id)).length};
}
function progressRarity(inv,data){
 if(!inv)return 3;
 const done=new Set(inv.clearedIndices||[]),cleared=(data?.quests||[]).filter(q=>done.has(q.saveIndex));
 if(cleared.some(q=>q.category==='집회소'&&q.stars>=11))return 10;
 return inv.villageStars>=7||inv.hubStars>=4?7:3;
}
async function searchBuilds(current,ix,targets,opt){
 const owned=new Set((opt.inventory?.gear||[]).filter(g=>g.type>=1&&g.type<=5).map(g=>g.type+':'+g.id));
 const isGunner=[4,6,10].includes(current.cls),gender=opt.inventory?.gender;
 const cand=[];
 for(let p=1;p<=5;p++){
  let list=ix.data.armor.filter(a=>a.part===p&&a.rarity<=opt.rarity&&(isGunner?a.gunner:a.blade)&&(gender===undefined|| (gender===0?a.male:a.female))&&(!opt.ownedOnly||owned.has(p+':'+a.id))&&(owned.has(p+':'+a.id)||ix.data.recipes['a:'+p+':'+a.id]));
  const score=a=>a.skills.reduce((s,[t,n])=>s+Math.max(0,n)*targets.filter(x=>x.tree===t).length*4,0)+a.slots*1.1+(a.skills.some(x=>x[0]===203)?4:0);
  list.sort((a,b)=>score(b)-score(a)||b.rarity-a.rarity);
  const selected=list.find(a=>a.id===current.armor[p-1]);const top=list.slice(0,16);if(selected&&!top.includes(selected))top[15]=selected;
  cand.push(top);if(!list.length)return [];
 }
 let beam=[{armor:[],score:0}];
 for(let p=0;p<5;p++){
  const next=[];
  for(const state of beam)for(const a of cand[p]){
   const armor=[...state.armor,a.id],b={...current,armor:[...armor,...Array(4-p).fill(null)],decos:Array.from({length:7},()=>[])};
   const r=calculate(b,ix);const covered=targets.reduce((s,t)=>s+Math.min(t.at,Math.max(0,r.totals[t.tree]||0)),0);
   next.push({armor,score:covered*10-armor.reduce((n,id,j)=>n+(id===current.armor[j]?0:1),0)*0.5+armor.reduce((n,id,j)=>n+(ix.armor[(j+1)+':'+id]?.slots||0),0)});
  }
  next.sort((a,b)=>b.score-a.score);beam=next.slice(0,180);await new Promise(r=>setTimeout(r,0));
 }
 const results=[];const seen=new Set();
 for(const state of beam.slice(0,25)){
  const b=fillDecos({...current,armor:state.armor},ix,targets,opt);const r=calculate(b,ix),missing=deficit(r,targets);const key=b.armor.join(',');
  if(!seen.has(key)){seen.add(key);results.push({build:b,result:r,missing,summary:buildSummary(b,equippedBuild(opt.inventory),ix,opt.inventory)});}
 }
 results.sort((a,b)=>a.missing-b.missing||a.result.active.filter(s=>s.at<0).length-b.result.active.filter(s=>s.at<0).length||a.summary.changed.length-b.summary.changed.length||a.summary.missingTypes-b.summary.missingTypes||a.summary.missingUnits-b.summary.missingUnits);return results.slice(0,5);
}
function materialPlan(build,ix,inv,choices={}){
 const mats={},steps=[],points=[],warnings=[];const gear=inv?.gear||[];
 function addRecipe(key,mult=1){const list=ix.data.recipes[key];if(!list?.length){warnings.push('제작식 없음: '+key);return;}
  const n=Math.min(choices[key]||0,list.length-1),r=list[n];steps.push({key,mult,alternative:n,alternatives:list.length});for(const [id,c] of r.items)mats[id]=(mats[id]||0)+c*mult;if(r.group&&r.points)points.push({group:r.group,points:r.points*mult});
 }
 for(let p=1;p<=5;p++){const id=build.armor[p-1];if(id!=null&&!gear.some(g=>g.type===p&&g.id===id))addRecipe('a:'+p+':'+id);}
 function weapon(w,seen=new Set()){
  if(!w)return;const k=w.cls+':'+w.id;if(seen.has(k)){warnings.push('무기 강화 경로 확인 필요');return;}seen.add(k);
  const known=gear.filter(g=>g.type===w.cls+7&&g.id===w.id).reduce((n,g)=>Math.max(n,g.level),0);if(known>=w.level)return;
  let start=known;
  if(!start){const forge='w:'+k+':1';if(ix.data.recipes[forge])addRecipe(forge);else{const parent=ix.weapons[k]?.parent;if(!parent){warnings.push('상위 무기 경로 확인: '+k);return;}weapon({cls:w.cls,id:parent[0],level:parent[1]},seen);addRecipe('u:'+k+':1');}start=1;}
  for(let lv=start+1;lv<=w.level;lv++)addRecipe('u:'+k+':'+lv);
 }
 weapon(build.weapon);
 const jewels={};for(const group of build.decos||[])for(const id of group)jewels[id]=(jewels[id]||0)+1;
 for(const [id,n] of Object.entries(jewels)){const lack=Math.max(0,n-(inv?.decoAvailable?.[id]||0));if(lack)addRecipe('d:'+id,lack);}
 return {materials:Object.entries(mats).map(([id,need])=>({id:+id,need,owned:inv?.items?.[id]||0,missing:Math.max(0,need-(inv?.items?.[id]||0))})),steps,points,warnings};
}
if(typeof module!=='undefined')module.exports={makeIndex,calculate,fillDecos,searchBuilds,materialPlan,deficit,pieceSlots,equippedBuild,buildSummary,progressRarity};

// One exact upgrade selected in the running game, rather than a forge route guessed from a base weapon.
// The blacksmith's creation lists pass only the row's materials: the recipe with exactly these (armor, or a weapon made
// from scratch) names the gear; several (a blade and a gunner piece of the same materials) are all offered.
function shopCraft(selection,ix){
 const r=selection.recipe;if(!r||!Array.isArray(r.items)||!r.items.length||r.items.length>4)return null;
 // the creation list: the row names its equipment itself (type 1..5 an armor part, 7..21 a weapon class + 7)
 const t0=selection.type,id0=selection.id;
 if(selection.made===1&&Number.isInteger(t0)&&Number.isInteger(id0)&&id0>0){
  if(t0>=1&&t0<=5)return {kind:'craft',found:[{kind:'armor',part:t0,id:id0}],items:r.items};
  if(t0>=7&&t0<=21&&ix.weapons[(t0-7)+':'+id0])return {kind:'craft',found:[{kind:'weapon',cls:t0-7,id:id0,level:1}],items:r.items};
 }
 const want=r.items.map(x=>x[0]+'x'+x[1]).sort().join(',');const found=[];
 for(const [key,list] of Object.entries(ix.data.recipes)){
  const m=/^a:(\d):(\d+)$/.exec(key)||/^w:(\d+):(\d+):1$/.exec(key);if(!m||!list?.length)continue;
  if(list[0].items.map(x=>x[0]+'x'+x[1]).sort().join(',')!==want)continue;
  found.push(key[0]==='a'?{kind:'armor',part:+m[1],id:+m[2]}:{kind:'weapon',cls:+m[1],id:+m[2],level:1});
 }
 // (the list's type, as the upgrade list's: 7..21 a weapon class + 7, 1..5 an armor part; kept only if it leaves any)
 const t=selection.type,narrow=found.filter(w=>t>=7&&t<=21?w.kind==='weapon'&&w.cls===t-7:t>=1&&t<=5?w.kind==='armor'&&w.part===t:false);
 const list=narrow.length?narrow:found;
 return list.length?{kind:'craft',found:list.slice(0,4),items:r.items}:null;
}
function shopWish(selection,ix){
 if(selection&&selection.kind==='craft')return shopCraft(selection,ix);
 if(!selection||selection.kind!=='weapon'||!Number.isInteger(selection.cls)||!Number.isInteger(selection.id)||!Number.isInteger(selection.level))return null;
 const w=ix.weapons[selection.cls+':'+selection.id],r=selection.recipe;
 if(!w||selection.level<1||selection.level>32||!r||!Array.isArray(r.items)||!r.items.length||r.items.length>4)return null;
 if(!Number.isInteger(r.group)||r.group<0||r.group>65535||!Number.isInteger(r.points)||r.points<0||r.points>255)return null;
 const items=[];for(const pair of r.items){if(!Array.isArray(pair)||pair.length!==2||!Number.isInteger(pair[0])||!Number.isInteger(pair[1])||!ix.items[pair[0]]||pair[0]<=0||pair[1]<1||pair[1]>255)return null;items.push([pair[0],pair[1]]);}
 return {kind:'weapon',cls:selection.cls,id:selection.id,level:selection.level,shopRecipe:{items,group:r.group,points:r.points}};
}
function shopMaterialPlan(w,ix,inv){
 const done=(inv?.gear||[]).some(g=>g.type===w.cls+7&&g.id===w.id&&g.level>=w.level);
 if(done)return {materials:[],steps:[],points:[],warnings:[]};
 const r=w.shopRecipe,totals={};for(const [id,n] of r.items)totals[id]=(totals[id]||0)+n;
 return {materials:Object.entries(totals).map(([id,need])=>({id:+id,need,owned:inv?.items?.[id]||0,missing:Math.max(0,need-(inv?.items?.[id]||0))})),steps:[],points:r.group&&r.points?[{group:r.group,points:r.points}]:[],warnings:[]};
}
if(typeof module!=='undefined')Object.assign(module.exports,{shopWish,shopMaterialPlan,shopCraft});
