package io.github.morerokk.mhgurecomp;
import org.json.*;
import java.util.*;
/** Names follow the running game's resolved RomFS, including enabled mod order. */
final class DexNames {
 static JSONObject apply(JSONObject data)throws Exception {
  String font=MHGUActivity.nativeDexTextPath(18,false);
  Map<Integer,String> map=DexText.fontMap(DexText.read(font));
  String equipmentPath=MHGUActivity.nativeDexTextPath(19,false);
  DexEquipmentText.apply(data,DexText.read(equipmentPath),DexText.read(MHGUActivity.nativeDexTextPath(19,true)),map);
  Map<Integer,String[]> tables=new HashMap<>();
  for(int i=15;i<=17;i++)tables.put(i,DexText.names(MHGUActivity.nativeDexTextPath(i,false),MHGUActivity.nativeDexTextPath(i,true),map));
  String[] names;
  names=tables.get(15);JSONArray items=data.getJSONArray("items");
  for(int i=0;i<items.length();i++){JSONObject item=items.getJSONObject(i);int p=2*item.getInt("id");item.put("name",names[p]);item.put("description",names[p+1]);}
  JSONArray decos=data.getJSONArray("decos");for(int i=0;i<decos.length();i++){JSONObject d=decos.getJSONObject(i);d.put("name",names[2*d.getInt("id")]);}
  JSONArray skills=data.getJSONArray("skills");String[] tree=tables.get(16),effect=tables.get(17);
  for(int i=0;i<skills.length();i++){JSONObject s=skills.getJSONObject(i);s.put("name",tree[2*s.getInt("id")]);JSONArray tiers=s.getJSONArray("tiers");for(int j=0;j<tiers.length();j++){JSONObject t=tiers.getJSONObject(j);int p=2*t.getInt("id");t.put("name",effect[p]);t.put("description",effect[p+1]);}}
  android.util.Log.i("MHXXDex","active equipment archive: "+equipmentPath);
  data.put("nameSource","실행 중 게임의 장비 메시지 아카이브");return data;
 }
}
