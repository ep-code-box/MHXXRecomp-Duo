const assert=require('assert'),fs=require('fs');
const c=require('../android/res/raw/dex_builder_core.js'),data=JSON.parse(fs.readFileSync(__dirname+'/../android/res/raw/dex_equipment.json')),ix=c.makeIndex(data);
const empty=()=>({cls:7,style:5,weapon:null,charm:null,armor:[null,null,null,null,null],decos:Array.from({length:7},()=>[])});
// Every real part must match its game points, including negative points.
for(const a of data.armor){let b=empty();b.armor[a.part-1]=a.id;const r=c.calculate(b,ix);for(const [t,v]of a.skills)if(t!==203)assert.strictEqual(r.totals[t],v);}
// Torso Up copies body points and body decorations exactly once per copy piece.
const body=data.armor.find(a=>a.part===2&&a.slots>0&&a.skills.some(x=>x[1]>0)),up=data.armor.find(a=>a.part===5&&a.skills.some(x=>x[0]===203));
let b=empty();b.armor[1]=body.id;b.armor[4]=up.id;let r=c.calculate(b,ix);for(const[t,v]of body.skills)if(t!==203)assert.strictEqual(r.totals[t],v*2+(ix.armor['5:'+up.id].skills.find(x=>x[0]===t)?.[1]||0));
// Neset's 8 Talisman Boost points activate through Secret Arts +2; charm +4 -> 10.
b=empty();b.armor=[1066,1066,1066,1066,1066];b.charm={skills:[[18,4]],slots:0};r=c.calculate(b,ix);assert(r.secret&&r.boost);assert.strictEqual(r.totals[18],10);assert.strictEqual(r.totals[205],10);
// Slot limits are per item, never a pooled slot count.
b=empty();b.decos[0]=[data.decos.find(d=>d.slots>0).id];assert(c.calculate(b,ix).errors.length>0);
// Already owned armor incurs no forge bill. New armor includes its exact recipe.
const a=data.armor.find(a=>data.recipes['a:'+a.part+':'+a.id]);b=empty();b.armor[a.part-1]=a.id;let p=c.materialPlan(b,ix,{gear:[{type:a.part,id:a.id}],items:{}},{});assert.strictEqual(p.steps.length,0);
p=c.materialPlan(b,ix,{gear:[],items:{}},{});assert.strictEqual(p.steps[0].key,'a:'+a.part+':'+a.id);
for(const[id,n]of data.recipes[p.steps[0].key][0].items)assert.strictEqual(p.materials.find(m=>m.id===id).need,n);
// Installed decorations count as reusable inventory, not new crafting.
const d=data.decos.find(d=>data.recipes['d:'+d.id]);b=empty();b.decos[1]=[d.id,d.id];p=c.materialPlan(b,ix,{gear:[],items:{},decoAvailable:{[d.id]:2}},{});assert.strictEqual(p.steps.length,0);
// A saved weapon upgraded to a child uses the branch recipe, not a duplicate forge.
const child=data.weapons.find(w=>w.parent&&!data.recipes['w:'+w.cls+':'+w.id+':1']&&data.recipes['u:'+w.cls+':'+w.id+':1']);
b=empty();b.weapon={cls:child.cls,id:child.id,level:1};p=c.materialPlan(b,ix,{gear:[{type:child.cls+7,id:child.parent[0],level:child.parent[1]}],items:{}},{});assert(p.steps.length===1&&p.steps[0].key==='u:'+child.cls+':'+child.id+':1');
console.log('PASS: '+data.armor.length+' armor points; Torso Up; Neset; individual slots; owned gear; decoration reuse; branch recipes');
(async()=>{let b=empty();const a=data.armor.find(a=>a.part===1&&a.blade&&a.female&&a.rarity<=3&&a.skills.some(([t,v])=>v>=2));const target=a.skills.find(([t,v])=>v>=2)[0];const rr=await c.searchBuilds(b,ix,[{tree:target,at:10}],{ownedOnly:false,rarity:3,inventory:{gear:[],gender:1}});assert(rr.length>0);for(const x of rr)assert.strictEqual(x.missing,c.deficit(c.calculate(x.build,ix),[{tree:target,at:10}]));console.log('PASS: candidate search results recalculate exact deficits, no false fulfillment');})().catch(e=>{console.error(e);process.exit(1)});
