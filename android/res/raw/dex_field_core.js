'use strict';
function fieldBaseLocation(id){return id>=101&&id<=104?id-100:id;}
function fieldIndex(data){return {monsters:Object.fromEntries(data.monsters.map(m=>[m.id,m])),locations:Object.fromEntries(data.locations.map(l=>[l.id,l]))};}
function questFieldRank(q){if(!q)return 'all';return q.stars>=11?'G':((Math.floor(q.id/10000)%10===1||q.category?.includes('집회소'))?(q.stars>=4?'HR':'LR'):(q.stars>=7?'HR':'LR'));}
function fieldRank(rank){return ({LR:'하위',HR:'상위',G:'G급'})[rank]||rank;}
function fieldRankAllowed(rank,limit){return limit==='all'||rank===limit;}
function fieldCondition(text){
 const exact={'Body Carve':'본체 갈무리','Tail Carve':'꼬리 갈무리','Capture':'포획','Shiny':'유실물','Shiny 1':'유실물 1','Shiny 2':'유실물 2','Shiny 3':'유실물 3','Body Gather':'몸통 채집','Mining':'등 채광','Meowster Hunter':'동반자 탐험','Neset Carve':'거대 구조물 갈무리','Neset Gather':'거대 구조물 채집','Insect Gather Back':'등에서 곤충 채집'};
 if(exact[text])return exact[text];
 const special={'Body Carve (Stuned)':'기절 중 본체 갈무리','Shiny (Honey)':'유실물 · 꿀','Shiny (Fish)':'유실물 · 물고기','Shiny (Cutting Weapon)':'유실물 · 절단 무기','Shiny (Eating)':'유실물 · 식사 중','Shiny (Drinking)':'유실물 · 물 마시는 중','Shiny (Surprise)':'유실물 · 놀람','Shiny (Surprise Rare)':'유실물 · 놀람 (희귀)','Break Shell (Conch)':'소라 껍질 파괴','Break Shell (Gravios)':'그라비모스 껍질 파괴','Break Shell (Glavenus)':'디노발드 껍질 파괴','Break Shell (Wyvern Skull)':'비룡 두개골 껍질 파괴'};
 if(special[text])return special[text];
 let numbered=text.match(/^Shiny (\d+)$/);if(numbered)return '유실물 '+numbered[1];
 numbered=text.match(/^Neset Shiny (\d+)$/);if(numbered)return '거대 구조물 유실물 '+numbered[1];
 numbered=text.match(/^Break Neset (\d+)$/);if(numbered)return '거대 구조물 부위 '+numbered[1]+' 파괴';
 const parts={'Head':'머리','Horns':'뿔','Horn':'뿔','Wings':'날개','Wing':'날개','Back':'등','Chest':'가슴','Tail':'꼬리','Tailfeather':'꼬리 깃털','Beak':'부리','Wingtalon':'날개 발톱','Ears':'귀','Ear':'귀','Shell':'껍질','Claw':'발톱','Claws':'발톱','Sponge':'해면질','Legs':'다리','Leg':'다리','Front Legs':'앞다리','Front Leg':'앞다리','Back Leg':'뒷다리','Gills':'아가미','Fin':'지느러미','Right Claw':'오른쪽 집게','Left Claw':'왼쪽 집게','Pounder':'점균 주머니','Jaw':'턱','Spike':'가시','Hide':'가죽','Feelers':'촉각','Wing Arms':'날개 팔','Leg Claws':'다리 발톱','Trunk':'코','Left Tentacle':'왼쪽 촉수','Right Tentacle':'오른쪽 촉수','Belly':'배','Unknown':'특수 부위','Body':'몸통','Left Shoulder':'왼쪽 어깨','Right Shoulder':'오른쪽 어깨','Eye':'눈'};
 const stage=text.match(/^(.*?)( (?:Lv\d|G\d).*)$/);if(stage)return fieldCondition(stage[1])+stage[2];
 if(text.startsWith('Break ')){const part=text.slice(6);if(parts[part])return parts[part]+' 파괴';}
 return text; // Preserve an unsupported condition verbatim, never invent one.
}
function fieldGatherRows(data,id,rank='all'){return (data.gathering[id]||[]).filter(x=>fieldRankAllowed(x.rank,rank)).slice().sort((a,b)=>(b.chance||0)-(a.chance||0)||a.location-b.location);}
function fieldDropRows(data,id,rank='all'){return (data.drops[id]||[]).filter(x=>fieldRankAllowed(x.rank,rank)).slice().sort((a,b)=>(b.chance||0)-(a.chance||0)||a.monster-b.monster);}
if(typeof module!=='undefined')module.exports={fieldIndex,fieldBaseLocation,questFieldRank,fieldRank,fieldRankAllowed,fieldCondition,fieldGatherRows,fieldDropRows};
