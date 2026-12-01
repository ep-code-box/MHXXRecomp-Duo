package io.github.morerokk.mhgurecomp;
import org.json.*;
import java.io.*;
import java.nio.file.*;
public final class TestDexCompanionData {
 static JSONObject json(String path)throws Exception{return new JSONObject(Files.readString(Paths.get(path)));}
 public static void main(String[] args)throws Exception {
  JSONObject inventory=DexInventory.read(new File(args[0]));
  if(inventory.getInt("villageStars")!=2||inventory.getInt("hubStars")!=1)throw new AssertionError("progress");
  if(inventory.getJSONArray("clearedIndices").length()!=9||inventory.getJSONArray("gear").length()<5)throw new AssertionError("save snapshot");
  inventory.getJSONObject("pouchItems");
  JSONObject equipment=json(args[1]);
  JSONObject head=null,arm=null;
  for(Object value:equipment.getJSONArray("armor")){JSONObject a=(JSONObject)value;if(a.getInt("id")==2&&a.getInt("part")==1)head=a;if(a.getInt("id")==19&&a.getInt("part")==3)arm=a;}
  if(head==null||!head.getString("name").equals("체인 헤드"))throw new AssertionError("head label");
  if(arm==null||!arm.getString("name").equals("도구룡의 가죽토시"))throw new AssertionError("arm label");
  JSONObject field=json(args[2]),quests=json(args[3]);DexFieldGuide guide=new DexFieldGuide(field);JSONObject quest=null,small=null;
  for(Object value:quests.getJSONArray("quests")){JSONObject q=(JSONObject)value;if(q.getInt("id")==206)quest=q;if(q.getInt("id")==107)small=q;}
  if(quest==null||small==null)throw new AssertionError("quest fixture");
  String summary=guide.briefing(quest,inventory,"[]");
  if(!summary.startsWith("도스맛카오")||!summary.contains("시작 5 / 휴식 8")||!summary.contains("머리 63")||!summary.contains("저장 파우치"))throw new AssertionError(summary);
  if(!guide.briefing(small,inventory,"[]").startsWith("쟈기"))throw new AssertionError("target priority");
  if(!DexFieldGuide.rank(new JSONObject().put("id",1011401).put("stars",14).put("category","기타·이벤트")).equals("G"))throw new AssertionError("event rank");
  if(args.length>4)Files.writeString(Paths.get(args[4]),inventory.toString());
  System.out.println("PASS: Java save snapshot, pouch and quest progress; patch equipment names; actual quest briefing/hitzones/tools; small target priority; G event rank");
 }
}
