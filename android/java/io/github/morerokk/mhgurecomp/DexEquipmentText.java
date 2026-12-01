package io.github.morerokk.mhgurecomp;
import org.json.*;
import java.util.*;
/** The game's equipment names live in ui/equipMsgData.arc, not loose GMD files. */
final class DexEquipmentText {
 static final int[] CLASSES={0,1,2,3,4,6,7,8,9,10,11,12,13,14};
 static String[] table(byte[] active,byte[] original,String name,Map<Integer,String> map)throws Exception {
  return DexText.names(DexText.member(active,"table\\"+name+"_jpn"),DexText.member(original,"table\\"+name+"_jpn"),map);
 }
 static void apply(JSONObject data,byte[] active,byte[] original,Map<Integer,String> map)throws Exception {
  String[] armor=table(active,original,"armorSeriesData",map),baseArmor=DexText.strings(DexText.member(original,"table\\armorSeriesData_jpn"));
  Map<Integer,String[]> weapons=new HashMap<>(),baseWeapons=new HashMap<>();
  for(int cls:CLASSES){String name=String.format(java.util.Locale.ROOT,"weapon%02dMsgData",cls);weapons.put(cls,table(active,original,name,map));baseWeapons.put(cls,DexText.strings(DexText.member(original,"table\\"+name+"_jpn")));}
  JSONArray rows=data.getJSONArray("armor");
  for(int i=0;i<rows.length();i++){JSONObject row=rows.getJSONObject(i);int at=10*row.getInt("id")+row.getInt("part")-1;row.put("name",armor[at]);if(!armor[at].equals(baseArmor[at]))row.put("originalName",baseArmor[at]);row.put("nameOrigin","게임 장비 메시지");}
  rows=data.getJSONArray("weapons");
  for(int i=0;i<rows.length();i++){JSONObject row=rows.getJSONObject(i);int cls=row.getInt("cls"),at=6*row.getInt("id");String[] names=weapons.get(cls),base=baseWeapons.get(cls);row.put("name",names[at]);row.put("final",names[Math.min(at+4,names.length-1)]);if(!names[at].equals(base[at]))row.put("originalName",base[at]);row.put("nameOrigin","게임 장비 메시지");}
 }
}
