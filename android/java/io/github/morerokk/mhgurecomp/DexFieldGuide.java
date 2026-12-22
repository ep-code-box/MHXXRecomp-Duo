package io.github.morerokk.mhgurecomp;
import android.content.Context;
import org.json.*;
import java.io.*;
import java.util.*;
/** Read-only quest briefing derived from sourced field facts and tracked materials. */
final class DexFieldGuide {
 private final JSONObject data;
 private final Map<Integer,JSONObject> monsters=new HashMap<>(),locations=new HashMap<>();
 // A card for the battle panel (the middle's lower row): a line for each of the quest's large monsters (its icon's place,
 // a tab, then the rest), the two
 // elements its parts take most (their sum over the parts) and the part the equipped weapon's damage type does most
 // to. Null: nothing known.
 String weakness(JSONObject q,JSONObject save){
  if(q==null)return null;
  String[] keys={"fire","water","thunder","ice","dragon"},names={"불","물","번개","얼음","용"};
  int cls=save==null?7:save.optInt("cls",7);String hit=(cls==4||cls==6||cls==10)?"shot":(cls==2||cls==12)?"impact":"cut";
  StringBuilder out=new StringBuilder();Set<Integer> seen=new HashSet<>();
  // the quest's large monsters: only those its own text names (questMonsters). A monster's quest list (MHGU reference)
  // also has monsters that merely live on the ground, which showed weaknesses of monsters the quest doesn't have.
  List<Integer> all=targetIds(q);
  for(int id:all){if(seen.size()>=6)break;
   JSONObject m=monsters.get(id);if(m==null||m.optBoolean("small")||!seen.add(id))continue;
   JSONArray meat=m.optJSONArray("hitzones");if(meat==null||meat.length()==0){if(out.length()>0)out.append("\n");out.append(m.optInt("icon",-1)).append("\t").append(m.optString("name")).append("  정보 없음");continue;}
   double[] sum=new double[5];JSONObject best=null;
   for(int j=0;j<meat.length();j++){JSONObject z=meat.optJSONObject(j);if(z==null)continue;for(int e=0;e<5;e++)sum[e]+=z.optInt(keys[e]);if(best==null||z.optInt(hit)>best.optInt(hit))best=z;}
   int a=0;for(int e=1;e<5;e++)if(sum[e]>sum[a])a=e;int b=a==0?1:0;for(int e=0;e<5;e++)if(e!=a&&sum[e]>sum[b])b=e;
   if(out.length()>0)out.append("\n");
   out.append(m.optInt("icon",-1)).append("\t").append(m.optString("name")).append("  ").append(names[a]).append(" > ").append(names[b]);
   if(best!=null)out.append("  ").append(best.optString("part")).append(" ").append(best.optInt(hit));
  }
  return out.length()==0?null:out.toString();
 }
 /** Main-goal names only. Match longer variants first so e.g. a deviant is not its base species. */
 List<Integer> targetIds(JSONObject q){
  List<Integer> out=new ArrayList<>();if(q==null)return out;
  String goal=q.optString("goal").replaceAll("\\s+","");
  List<JSONObject> ordered=new ArrayList<>(monsters.values());
  Collections.sort(ordered,new Comparator<JSONObject>(){public int compare(JSONObject a,JSONObject b){return Integer.compare(b.optString("name").length(),a.optString("name").length());}});
  for(JSONObject m:ordered){String name=m.optString("name").replaceAll("\\s+","");if(name.isEmpty()||!goal.contains(name))continue;out.add(m.optInt("id"));goal=goal.replace(name," ");}
  return out;
 }
 static DexFieldGuide load(Context c)throws Exception {
  int id=c.getResources().getIdentifier("dex_field","raw",c.getPackageName());
  try(InputStream in=c.getResources().openRawResource(id);ByteArrayOutputStream out=new ByteArrayOutputStream()){
   byte[] b=new byte[32768];int n;while((n=in.read(b))!=-1)out.write(b,0,n);return new DexFieldGuide(new JSONObject(out.toString("UTF-8")));
  }
 }
 DexFieldGuide(JSONObject d)throws Exception {
  data=d;JSONArray rows=d.getJSONArray("monsters");for(int i=0;i<rows.length();i++){JSONObject m=rows.getJSONObject(i);monsters.put(m.getInt("id"),m);}
  rows=d.getJSONArray("locations");for(int i=0;i<rows.length();i++){JSONObject l=rows.getJSONObject(i);locations.put(l.getInt("id"),l);}
 }
 private static String areas(JSONArray a){if(a==null||a.length()==0)return "미확인";StringBuilder s=new StringBuilder();for(int i=0;i<a.length();i++){if(i>0)s.append(", ");s.append(a.optInt(i));}return s.toString();}
 static String rank(JSONObject q){int stars=q.optInt("stars");if(stars>=11)return "G";boolean hub=q.optString("category").contains("집회소")||(q.optInt("id")/10000)%10==1;return hub?(stars>=4?"HR":"LR"):(stars>=7?"HR":"LR");}

 /** The quest's hunting ground (a dex location id), or 0. */
 int questLocation(JSONObject q){String stage=q.optString("stage");int base=0;
  for(JSONObject l:locations.values()){String name=l.optString("name");if(name.equals(stage))return l.optInt("id");if(base==0&&name.split("・")[0].equals(stage.split("・")[0]))base=l.optInt("id");}
  return base;}
 private static int baseLocation(int id){return id>=101&&id<=104?id-100:id;}
 private static String areaKey(String area){if(area.equals("Base Camp"))return "camp";String n=area.replaceAll("[^0-9]","");return n.isEmpty()?area:n;}
 /** A point-delivery quest ("…pts입수": any settlement items worth the points). */
 static boolean isPoints(JSONObject q){return q.optString("goal").contains("pts");}
 /** Where this quest's ground gives its most valuable settlement items (value = sell price), best areas first. */
 String pointMarks(JSONObject q,List<DexMapView.Mark> marks)throws Exception {
  int loc=questLocation(q);JSONObject acc=data.optJSONObject("accountItems"),gathering=data.getJSONObject("gathering"),names=data.optJSONObject("itemNames");
  if(loc==0||acc==null)return null;
  final Map<String,int[]> best=new HashMap<>();final Map<String,String> what=new HashMap<>();  // area -> {price, chance}, item name
  for(Iterator<String> it=acc.keys();it.hasNext();){String id=it.next();int price=acc.optInt(id);JSONArray rows=gathering.optJSONArray(id);
   for(int j=0;rows!=null&&j<rows.length();j++){JSONObject r=rows.getJSONObject(j);if(baseLocation(r.optInt("location"))!=baseLocation(loc)||!rank(q).equals(r.optString("rank")))continue;
    String a=areaKey(r.optString("area"));if(!a.matches("\\d+"))continue;int[] b=best.get(a);
    if(b==null||price>b[0]||(price==b[0]&&r.optInt("chance")>b[1])){best.put(a,new int[]{price,r.optInt("chance")});what.put(a,names==null?"#"+id:names.optString(id,"#"+id));}}}
  if(best.isEmpty())return "이 지역·등급에서 채집으로 얻는 정산 아이템 자료가 없어요.";
  List<String> order=new ArrayList<>(best.keySet());
  Collections.sort(order,new Comparator<String>(){public int compare(String a,String b){return best.get(b)[0]-best.get(a)[0];}});
  StringBuilder head=new StringBuilder("가장 비싼 정산 아이템: ");
  for(int i=0;i<order.size();i++){String a=order.get(i);boolean top=i<3;
   marks.add(new DexMapView.Mark(a,top?DexMapView.START:DexMapView.GOAL,best.get(a)[0]+"pt"));
   if(top){if(i>0)head.append(" · ");head.append(a).append("번 ").append(what.get(a)).append(" ").append(best.get(a)[0]).append("pt");}}
  return head.append("\n금색 = 가장 비싼 3곳 · 포인트는 판매가 기준(게임에서 확인 필요) · 채집 확률: 게임 파일").toString();
 }
 /** A delivery quest (its goal names items to bring back), whose map opens on gathering. */
 static boolean isDelivery(JSONObject q){return q.optString("goal").contains("납품");}
 private List<String> itemNamesLongestFirst;
 /** The items a delivery quest's goal names (the longest item name found in each goal line). */
 List<Integer> goalItems(JSONObject q){
  JSONObject names=data.optJSONObject("itemNames");List<Integer> out=new ArrayList<>();if(names==null)return out;
  if(itemNamesLongestFirst==null){itemNamesLongestFirst=new ArrayList<>();for(Iterator<String> it=names.keys();it.hasNext();){String k=it.next(),v=names.optString(k);if(v.length()>=2&&!itemNamesLongestFirst.contains(v))itemNamesLongestFirst.add(v);}
   Collections.sort(itemNamesLongestFirst,new Comparator<String>(){public int compare(String a,String b){return b.length()-a.length();}});}
  for(String line:q.optString("goal").split("\n")){if(!line.contains("납품"))continue;
   for(String n:itemNamesLongestFirst)if(line.contains(n)){for(Iterator<String> it=names.keys();it.hasNext();){String k=it.next();if(names.optString(k).equals(n)){int id=Integer.parseInt(k);if(!out.contains(id))out.add(id);break;}}break;}}
  return out;
 }
 /** The small monster a "N마리" goal names, or 0. */
 int smallTarget(JSONObject q){
  for(String line:q.optString("goal").split("\n")){java.util.regex.Matcher m=java.util.regex.Pattern.compile("^(.+?)\\s*[０-９0-9]+\\s*마리").matcher(line.trim());if(!m.find())continue;
   for(JSONObject mon:monsters.values())if(mon.optBoolean("small")&&mon.optString("name").equals(m.group(1).trim()))return mon.optInt("id");}
  return 0;
 }
 /** Areas of this quest where a small monster spawns, with how many (the game's quest placement). */
 private Map<String,Integer> smallAreas(JSONObject q,int monster){
  Map<String,Integer> out=new TreeMap<>(new Comparator<String>(){public int compare(String a,String b){return Integer.parseInt(a)-Integer.parseInt(b);}});
  JSONObject all=data.optJSONObject("questSmall"),areas=all==null?null:all.optJSONObject(""+q.optInt("id"));if(areas==null)return out;
  for(Iterator<String> it=areas.keys();it.hasNext();){String a=it.next();JSONArray rows=areas.optJSONArray(a);for(int i=0;rows!=null&&i<rows.length();i++){JSONArray r=rows.optJSONArray(i);if(r!=null&&r.optInt(0)==monster)out.put(a,(out.containsKey(a)?out.get(a):0)+r.optInt(1));}}
  return out;
 }
 private static String secs(int t){return t>=60?(t/60)+"분"+(t%60>0?(t%60)+"초":""):t+"초";}
 /** The first target's areas on the quest's map: start, roaming (with the normal stay, when the data has it), rest. Returns the headline. */
 String monsterMarks(JSONObject q,List<DexMapView.Mark> marks)throws Exception {
  int loc=questLocation(q);if(loc==0)return null;
  int small=smallTarget(q);
  // several small species together ("A와 B / 합계 N마리"): every one the goal names, on one map
  if(small==0&&q.optString("goal").contains("마리")){List<Integer> all=targetIds(q);
   boolean large=false;for(int id:all)if(!monsters.get(id).optBoolean("small"))large=true;
   Map<String,Integer> at=new TreeMap<>(new Comparator<String>(){public int compare(String a,String b){return Integer.parseInt(a)-Integer.parseInt(b);}});StringBuilder who=new StringBuilder();
   for(int id:all){JSONObject mon=monsters.get(id);if(large||mon==null||!mon.optBoolean("small"))continue;
    Map<String,Integer> here=smallAreas(q,mon.optInt("id"));if(here.isEmpty())continue;if(who.length()>0)who.append("·");who.append(mon.optString("name"));
    for(Map.Entry<String,Integer> e:here.entrySet())at.put(e.getKey(),(at.containsKey(e.getKey())?at.get(e.getKey()):0)+e.getValue());}
   if(!at.isEmpty()){for(Map.Entry<String,Integer> e:at.entrySet())marks.add(new DexMapView.Mark(e.getKey(),DexMapView.MOVE,e.getValue()+"마리"));
    return who+": "+join(new LinkedHashSet<>(toInts(at.keySet())))+"번 구역에 나와요 · 숫자는 처음 배치된 마릿수 합계\n배치: 게임 퀘스트 데이터 · 잡은 뒤 다시 나오는 수는 달라요";}}
  if(small>0){Map<String,Integer> at=smallAreas(q,small);if(at.isEmpty())return monsters.get(small).optString("name")+": 이 퀘스트의 배치 자료가 없어요.";
   for(Map.Entry<String,Integer> e:at.entrySet())marks.add(new DexMapView.Mark(e.getKey(),DexMapView.MOVE,e.getValue()+"마리"));
   return monsters.get(small).optString("name")+": "+join(new LinkedHashSet<>(toInts(at.keySet())))+"번 구역에 나와요 · 숫자는 처음 배치된 마릿수\n배치: 게임 퀘스트 데이터 · 잡은 뒤 다시 나오는 수는 달라요";}
  // Only main targets: a missing habitat must never select an incidental monster.
  List<Integer> ids=new ArrayList<>();
  for(int id:targetIds(q)){JSONObject m=monsters.get(id);if(m!=null&&!m.optBoolean("small"))ids.add(id);}
  List<String> others=new ArrayList<>();for(int i=1;i<ids.size();i++)others.add(monsters.get(ids.get(i)).optString("name"));

  for(int id:ids){JSONObject m=monsters.get(id);JSONArray habitats=m.optJSONArray("habitats");
   for(int j=0;habitats!=null&&j<habitats.length();j++){JSONObject h=habitats.getJSONObject(j);if(baseLocation(h.optInt("location"))!=baseLocation(loc))continue;
    JSONArray start=h.optJSONArray("start"),move=h.optJSONArray("move"),rest=h.optJSONArray("rest"),special=h.optJSONArray("specificStart");JSONObject stay=h.optJSONObject("stay");
    Set<Integer> starts=new LinkedHashSet<>(),rests=new LinkedHashSet<>(),specials=new TreeSet<>();for(int k=0;start!=null&&k<start.length();k++)starts.add(start.optInt(k));for(int k=0;rest!=null&&k<rest.length();k++)rests.add(rest.optInt(k));
    for(int k=0;special!=null&&k<special.length();k++)if(!starts.contains(special.optInt(k)))specials.add(special.optInt(k));
    Set<Integer> all=new TreeSet<>();for(int k=0;move!=null&&k<move.length();k++)all.add(move.optInt(k));all.addAll(starts);all.addAll(rests);
    String longest=null;int most=0;Map<Integer,Integer> stays=new TreeMap<>();
    for(int a:all){JSONArray t=stay==null?null:stay.optJSONArray(""+a);String time=t==null?"":secs(t.optInt(0));
     int color=starts.contains(a)?DexMapView.START:rests.contains(a)?DexMapView.REST:DexMapView.MOVE;
     String role=starts.contains(a)?"①":rests.contains(a)?"③":"②";  // short: the headline says what ①②③ are
     marks.add(new DexMapView.Mark(""+a,color,time.isEmpty()?role:role+" "+time));
     if(t!=null)stays.put(a,t.optInt(0));}
    for(Map.Entry<Integer,Integer> e:stays.entrySet())if(e.getValue()>most){most=e.getValue();longest=""+e.getKey();}
    int top=0;for(int v:stays.values())if(v==most)top++;if(top>1)longest=null;  // a tie: no single longest
    StringBuilder head=new StringBuilder(m.optString("name")).append(": ");
    Set<Integer> roam=new TreeSet<>(all);roam.removeAll(starts);roam.removeAll(rests);
    if(!starts.isEmpty())head.append("① ").append(join(starts)).append("번 시작 → ");
    head.append("② ").append(join(roam)).append("번 이동");
    if(longest!=null)head.append(" (가장 오래 머묾 ").append(longest).append("번)");
    if(!rests.isEmpty())head.append(" → ③ 지치면 ").append(join(rests)).append("번 휴식");
    if(starts.isEmpty()&&rests.isEmpty())head.append(" (시작·휴식 구역 자료 없음)");
    if(!specials.isEmpty())head.append("\n일부 퀘스트는 ").append(join(specials)).append("번에서 시작해요");
    if(!others.isEmpty())head.append("\n지도는 ").append(m.optString("name")).append(" 기준 · 다른 대상: ").append(android.text.TextUtils.join(", ",others));
    if(stay!=null){JSONObject src=data.optJSONObject("staySource");head.append("\n구역 시간은 평상시 머무는 시간 · 분노하면 짧고 지치면 길어요").append(src==null?"":" · "+src.optString("name"));}
    head.append("\n출현·휴식 구역: ").append(h.has("source")?"일본 MHXX 공략":"MHGU 참고");
    return head.toString();}}
  return null;
 }
 private static List<Integer> toInts(Collection<String> s){List<Integer> o=new ArrayList<>();for(String x:s)o.add(Integer.parseInt(x));return o;}
 private static String join(Set<Integer> s){StringBuilder b=new StringBuilder();for(int a:s){if(b.length()>0)b.append("·");b.append(a);}return b.length()==0?"?":b.toString();}
 /** Tracked materials' gathering areas on the quest's map for its rank, with each area's best chance. Returns the headline. */
 /** delivery: the goal's items; otherwise the tracked materials not already in the goal. */
 String gatherMarks(JSONObject q,String tracked,List<DexMapView.Mark> marks,boolean delivery)throws Exception {
  int loc=questLocation(q);if(loc==0)return null;
  JSONArray goals=new JSONArray();List<Integer> goal=goalItems(q);
  if(delivery)for(int id:goal)goals.put(id);
  else{JSONArray more=new JSONArray(tracked);for(int i=0;i<more.length();i++)if(!goal.contains(more.optInt(i)))goals.put(more.optInt(i));}
  if(goals.length()==0)return null;
  JSONObject drops=data.getJSONObject("drops");
  JSONObject gathering=data.getJSONObject("gathering"),names=data.optJSONObject("itemNames");Map<String,Integer> best=new TreeMap<>(new Comparator<String>(){public int compare(String a,String b){return a.length()!=b.length()?a.length()-b.length():a.compareTo(b);}});
  StringBuilder found=new StringBuilder(),none=new StringBuilder();
  for(int i=0;i<goals.length();i++){JSONArray rows=gathering.optJSONArray(""+goals.optInt(i));String name=names==null?"#"+goals.optInt(i):names.optString(""+goals.optInt(i),"#"+goals.optInt(i));boolean any=false;
   for(int j=0;rows!=null&&j<rows.length();j++){JSONObject r=rows.getJSONObject(j);if(baseLocation(r.optInt("location"))!=baseLocation(loc)||!rank(q).equals(r.optString("rank")))continue;
    String a=areaKey(r.optString("area"));if(!a.matches("\\d+"))continue;best.put(a,Math.max(best.containsKey(a)?best.get(a):0,r.optInt("chance")));any=true;}
   if(!any){JSONArray dr=drops.optJSONArray(""+goals.optInt(i));  // carved from a small monster of this quest
    for(int j=0;dr!=null&&j<dr.length();j++){JSONObject r=dr.getJSONObject(j);JSONObject mon=monsters.get(r.optInt("monster"));if(mon==null||!mon.optBoolean("small"))continue;
     for(Map.Entry<String,Integer> e:smallAreas(q,mon.optInt("id")).entrySet()){if(!best.containsKey(e.getKey()))best.put(e.getKey(),-1);any=true;}
     if(any){name=name+" ("+mon.optString("name")+" 갈무리)";break;}}}
   StringBuilder to=any?found:none;if(to.length()>0)to.append(", ");to.append(name);}
  for(Map.Entry<String,Integer> e:best.entrySet())marks.add(new DexMapView.Mark(e.getKey(),DexMapView.GOAL,e.getValue()<0?"갈무리":e.getValue()+"%"));
  StringBuilder head=new StringBuilder();
  if(found.length()>0)head.append(delivery?"납품 ":"★ 추적 소재 ").append(found).append(": 분홍 구역 · %는 그 채집 포인트에서 나올 확률");
  if(none.length()>0){if(head.length()>0)head.append("\n");head.append(none).append(": 이 지역·등급에서는 채집으로 안 나와요");}
  if(!delivery&&found.length()==0)return null;  // nothing tracked comes from here: no button
  return head.append("\n채집 확률: 게임 파일").toString();
 }

 String briefing(JSONObject q,JSONObject save,String tracked)throws Exception {
  List<Integer> targets=targetIds(q);JSONArray ids=new JSONArray();for(int id:targets)ids.put(id);
  if(ids.length()==0)return "메인 목표의 사냥 대상 정보가 없어요. 지역 채집은 상세 화면에서 볼 수 있어요.";
  int cls=save==null?7:save.optInt("cls",7);String hit=(cls==4||cls==6||cls==10)?"shot":(cls==2||cls==12)?"impact":"cut";
  String hitLabel=hit.equals("shot")?"탄":hit.equals("impact")?"타격":"절단";
  String place=q.optString("stage").split("・")[0];StringBuilder out=new StringBuilder();HashSet<Integer> present=new HashSet<>();
  for(int i=0;i<ids.length()&&i<5;i++){
   JSONObject m=monsters.get(ids.optInt(i));if(m==null)continue;present.add(m.optInt("id"));
   if(out.length()>0)out.append("\n\n");out.append(m.optString("name")).append(" · 출현 후보");
   JSONArray habitats=m.optJSONArray("habitats");boolean found=false;
   for(int j=0;habitats!=null&&j<habitats.length();j++){
    JSONObject h=habitats.getJSONObject(j),location=locations.get(h.optInt("location"));
    if(location==null||!location.optString("name").split("・")[0].equals(place))continue;
    out.append("\n시작 ").append(areas(h.optJSONArray("start"))).append(" / 휴식 ").append(areas(h.optJSONArray("rest")));
    out.append("\n이동 가능 ").append(areas(h.optJSONArray("move")));
    JSONArray specific=h.optJSONArray("specificStart");if(specific!=null&&specific.length()>0)out.append("\n특정 퀘스트 시작 ").append(areas(specific));
    out.append(h.has("source")?" (일본 MHXX)":" (MHGU 참고)");found=true;break;
   }
   if(!found&&m.optBoolean("small")){Map<String,Integer> at=smallAreas(q,m.optInt("id"));  // the quest's own placement
    if(!at.isEmpty()){StringBuilder w=new StringBuilder();for(Map.Entry<String,Integer> e:at.entrySet()){if(w.length()>0)w.append(" · ");w.append(e.getKey()).append("번 ").append(e.getValue()).append("마리");}out.append("\n이 퀘스트 배치: ").append(w);found=true;}}
   if(!found)out.append("\n구역 정보 미확인 · 퀘스트별 차이 가능");
   JSONArray meat=m.optJSONArray("hitzones");
   if(meat!=null&&meat.length()>0){ArrayList<JSONObject> list=new ArrayList<>();for(int j=0;j<meat.length();j++)list.add(meat.getJSONObject(j));
    Collections.sort(list,new Comparator<JSONObject>(){public int compare(JSONObject a,JSONObject b){return Integer.compare(b.optInt(hit),a.optInt(hit));}});
    out.append("\n노릴 부위 (").append(hitLabel).append("): ");for(int j=0;j<Math.min(2,list.size());j++){if(j>0)out.append(" / ");out.append(list.get(j).optString("part")).append(" ").append(list.get(j).optInt(hit));}
   }
   JSONArray tools=m.optJSONArray("tools");StringBuilder usable=new StringBuilder();
   for(int j=0;tools!=null&&j<tools.length();j++){JSONObject t=tools.getJSONObject(j);if(t.optString("effect").equals("〇")||t.optString("effect").equals("○")){if(usable.length()>0)usable.append(" · ");usable.append(t.optString("name"));}}
   if(usable.length()>0)out.append("\n유효 도구: ").append(usable);
   if(save!=null&&save.has("pouchItems")){
    JSONObject prep=data.optJSONObject("prepItemIds"),pouch=save.optJSONObject("pouchItems");StringBuilder carried=new StringBuilder();
    for(String tool:new String[]{"마비덫","구멍함정","섬광구슬","음폭탄"})if(usable.toString().contains(tool)&&prep!=null&&pouch!=null){if(carried.length()>0)carried.append(" · ");carried.append(tool).append(" ").append(pouch.optInt(""+prep.optInt(tool,-1)));}
    if(carried.length()>0)out.append("\n저장 파우치: ").append(carried);
   }
  }
  JSONArray goals=new JSONArray(tracked);JSONObject drops=data.getJSONObject("drops");
  for(int i=0;i<goals.length();i++){
   JSONArray rows=drops.optJSONArray(""+goals.optInt(i));ArrayList<JSONObject> eligible=new ArrayList<>();
   for(int j=0;rows!=null&&j<rows.length();j++){JSONObject r=rows.getJSONObject(j);if(present.contains(r.optInt("monster"))&&rank(q).equals(r.optString("rank"))&&!r.optString("condition").matches(".*(유실물|난입|동반자|Shiny|Invader|Meowster).*"))eligible.add(r);}  // (what the hunt surely gives, not luck)
   if(!eligible.isEmpty()){JSONObject best=eligible.get(0);for(JSONObject r:eligible)if(r.optInt("chance")*r.optInt("quantity")*r.optInt("times",1)>best.optInt("chance")*best.optInt("quantity")*best.optInt("times",1))best=r;
    out.append("\n\n추적 소재 ").append(data.optJSONObject("itemNames")==null?"#"+goals.optInt(i):data.optJSONObject("itemNames").optString(""+goals.optInt(i),"#"+goals.optInt(i))).append(": ").append(best.optString("condition")).append(" · ").append(best.optInt("quantity")).append("개 · 보상표 ").append(best.optInt("chance")).append("%");}
  }
  return out.append("\n\n구역은 고정 이동 순서가 아니에요. 확률은 보상표 1회 추첨 기준이며 전체 획득률이 아니에요.").toString();
 }
}
