package io.github.morerokk.mhgurecomp;

import android.app.Activity;
import android.app.Presentation;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Display;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.HashMap;

/** Android only: a touch companion on a secondary display, owned by the SDL activity.
 * A non-focusable Presentation keeps gamepad/keyboard focus on the game. No save writes.
 */
final class DexCompanion implements DisplayManager.DisplayListener {
    private final Activity activity;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final DisplayManager displays;
    private Panel panel;
    private boolean running;
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (!running) return;
            if (panel == null) attach();
            if (panel != null) {
                try { panel.quest(MHGUActivity.nativeDexQuest()); }
                catch (UnsatisfiedLinkError ignored) { /* SDL loads libmain after onCreate. */ }
            }
            handler.postDelayed(this, 750);
        }
    };
    DexCompanion(Activity activity) {
        this.activity = activity;
        displays = (DisplayManager)activity.getSystemService(Context.DISPLAY_SERVICE);
    }
    void start() {
        if (running) return;
        running = true;
        displays.registerDisplayListener(this, handler);
        attach(); handler.post(tick);
    }
    void stop() {
        running = false; handler.removeCallbacks(tick);
        displays.unregisterDisplayListener(this);
        if (panel != null) { panel.dismiss(); panel = null; }
    }
    private void attach() {
        if (!running || activity.isFinishing()) return;
        int own = activity.getWindowManager().getDefaultDisplay().getDisplayId();
        Display chosen = null;
        for (Display d : displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION))
            if (d.isValid() && d.getDisplayId() != own) { chosen = d; break; }
        // Retroid's second built-in panel may not advertise CATEGORY_PRESENTATION.
        if (chosen == null) for (Display d : displays.getDisplays())
            if (d.isValid() && d.getDisplayId() != own && d.getDisplayId() != Display.DEFAULT_DISPLAY
                    && (d.getFlags() & Display.FLAG_PRIVATE) == 0) { chosen = d; break; }
        if (chosen == null) return;
        if (panel != null && panel.getDisplay().getDisplayId() == chosen.getDisplayId()) return;
        if (panel != null) panel.dismiss();
        try {
            panel = new Panel(activity, chosen);
            panel.show();
        } catch (WindowManager.InvalidDisplayException e) { panel = null; }
    }
    @Override public void onDisplayAdded(int id) { attach(); }
    @Override public void onDisplayChanged(int id) { attach(); }
    @Override public void onDisplayRemoved(int id) {
        if (panel != null && panel.getDisplay().getDisplayId() == id) { panel.dismiss(); panel = null; }
        attach();
    }

    static final class Panel extends Presentation {
        private final int bg = Color.rgb(16, 23, 29), card = Color.rgb(29, 40, 48);
        private final int white = Color.rgb(235, 240, 239), gold = Color.rgb(240, 198, 104);
        private final HashMap<Integer,JSONObject> index = new HashMap<>();
        private final ArrayList<JSONObject> quests = new ArrayList<>();
        private final String[] categories = {"마을", "집회소", "마을 냥타", "집회소 냥타", "기타·이벤트"};
        private LinearLayout root, content, filters;
        private TextView status;
        private ScrollView scroll;
        private DexBuilder builder;
        private DexFieldGuide fieldGuide;
        private final ArrayList<JSONObject> builds = new ArrayList<>();
        private int section, progressGroup = 1, selectedBuild = -1, buildStage;
        private boolean keyOnly = true, mapTracked;
        private int mapQuest = -1;
        private Button follow, tab;
        private int live, shown, category, stars = 1, page;
        private boolean pinned, browsing;
        private String error;
        private JSONObject saveSnapshot;
        private final java.util.HashSet<Integer> saveCleared=new java.util.HashSet<>();
        private long saveStamp=-1,lastSaveCheck;
        private boolean readingSave;
        private String saveError="세이브를 불러오는 중이에요.";
        private void refreshSave(final boolean force){
            if(readingSave||(!force&&android.os.SystemClock.uptimeMillis()-lastSaveCheck<2000))return;
            lastSaveCheck=android.os.SystemClock.uptimeMillis();
            final java.io.File file=new java.io.File(getContext().getExternalFilesDir(null),"save/save_0/system");
            if(!force&&saveSnapshot!=null&&file.lastModified()==saveStamp)return;
            readingSave=true;
            new Thread(new Runnable(){public void run(){
                try{final JSONObject snapshot=DexInventory.read(file);new Handler(Looper.getMainLooper()).post(new Runnable(){public void run(){
                    readingSave=false;if(!isShowing())return;saveSnapshot=snapshot;saveStamp=snapshot.optLong("saved");saveError=null;saveCleared.clear();
                    JSONArray bits=snapshot.optJSONArray("clearedIndices");if(bits!=null)for(int i=0;i<bits.length();i++)saveCleared.add(bits.optInt(i));
                    if(builder!=null)builder.inventorySnapshot(snapshot);if(section==1)render();
                }});}catch(final Exception e){new Handler(Looper.getMainLooper()).post(new Runnable(){public void run(){readingSave=false;saveError="세이브를 읽지 못했어요: "+e.getMessage();if(section==1&&isShowing())render();}});}
            }},"MHXXDex-progress-reader").start();
        }
        Panel(Context c, Display d) { super(c, d); }
        private int dp(float value) { return (int)(value * getContext().getResources().getDisplayMetrics().density + .5f); }
        private LinearLayout column() { LinearLayout l = new LinearLayout(getContext()); l.setOrientation(LinearLayout.VERTICAL); return l; }
        private LinearLayout row() { LinearLayout l = new LinearLayout(getContext()); l.setGravity(Gravity.CENTER_VERTICAL); return l; }
        private TextView text(String s, int size, int color) {
            TextView v = new TextView(getContext()); v.setText(s); v.setTextSize(size); v.setTextColor(color); v.setPadding(dp(10),dp(6),dp(10),dp(6)); return v;
        }
        private Button button(String s, Runnable action) {
            Button b = new Button(getContext()); b.setText(s); b.setTextSize(12); b.setAllCaps(false);
            b.setTextColor(white); b.setBackgroundTintList(android.content.res.ColorStateList.valueOf(card));
            b.setMinHeight(0); b.setMinimumHeight(dp(38)); b.setFocusable(false); b.setOnClickListener(new android.view.View.OnClickListener() { @Override public void onClick(android.view.View v) { action.run(); } }); return b;
        }
        @Override protected void onCreate(Bundle state) {
            super.onCreate(state);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,WindowManager.LayoutParams.FLAG_FULLSCREEN);
            root = column(); root.setBackgroundColor(bg); root.setPadding(dp(10),dp(8),dp(10),dp(8));
            LinearLayout header = row(); TextView title = text("MHXX  도감",21,gold); title.setTypeface(null,Typeface.BOLD);
            header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
            follow = button("자동 연동",new Runnable() { @Override public void run() {  pinned = !pinned; if (!pinned && live != 0) shown = live; render();  } }); header.addView(follow);
            root.addView(header); status = text("수주한 퀘스트를 기다리는 중",12,Color.LTGRAY); root.addView(status);
            LinearLayout tabs = row();
            tabs.addView(button("현재", new Runnable(){public void run(){section=0;browsing=false;if(!pinned&&live!=0)shown=live;render();}}),new LinearLayout.LayoutParams(0,-2,1));
            tabs.addView(button("키퀘 진행", new Runnable(){public void run(){section=1;JSONObject q=index.get(live);if(q!=null){int g=q.optInt("group");if(g>=1&&g<=23)progressGroup=g;else if(g>=25&&g<=46)progressGroup=g-23;}render();}}),new LinearLayout.LayoutParams(0,-2,1));
            tabs.addView(button("퀘스트", new Runnable(){public void run(){section=2;browsing=true;page=0;render();}}),new LinearLayout.LayoutParams(0,-2,1));
            tabs.addView(button("무기·빌드", new Runnable(){public void run(){section=3;selectedBuild=-1;render();}}),new LinearLayout.LayoutParams(0,-2,1));
            tabs.addView(button("내 빌드",new Runnable(){public void run(){section=4;render();}}),new LinearLayout.LayoutParams(0,-2,1));
            root.addView(tabs);
            filters=row(); root.addView(filters);
            scroll = new ScrollView(getContext()); content=column(); scroll.addView(content); root.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
            root.addView(text("터치로 도감 보기 · 게임패드는 위 게임에서 계속 사용",10,Color.GRAY)); setContentView(root);
            try {
                int id=getContext().getResources().getIdentifier("dex_quests","raw",getContext().getPackageName());
                if (id==0) throw new IllegalStateException("도감 데이터가 없는 빌드입니다.");
                ByteArrayOutputStream out = new ByteArrayOutputStream();
                try(InputStream in=getContext().getResources().openRawResource(id)){byte[] b=new byte[16384];int n;while((n=in.read(b))!=-1)out.write(b,0,n);}
                JSONArray a=new JSONObject(new String(out.toByteArray(),"UTF-8")).getJSONArray("quests");
                for(int i=0;i<a.length();i++){JSONObject q=a.getJSONObject(i); index.put(q.getInt("id"),q); quests.add(q);}
            } catch(Exception e) {error="도감 데이터를 읽지 못했어요.\n"+e.getMessage();}
            try {
                int rid=getContext().getResources().getIdentifier("dex_builds","raw",getContext().getPackageName());
                ByteArrayOutputStream bytes=new ByteArrayOutputStream();
                try(InputStream in=getContext().getResources().openRawResource(rid)){byte[] b=new byte[8192];int n;while((n=in.read(b))!=-1)bytes.write(b,0,n);}
                JSONArray a=new JSONObject(new String(bytes.toByteArray(),"UTF-8")).getJSONArray("builds");
                for(int i=0;i<a.length();i++)builds.add(a.getJSONObject(i));
            } catch(Exception e) { android.util.Log.e("MHXXDex","build guide data",e); }
            try{fieldGuide=DexFieldGuide.load(getContext());}catch(Exception e){android.util.Log.w("MHXXDex","field guide",e);}
            render();
        }
        void quest(long packed) {
            refreshSave(false);
            int ordered=(int)packed, active=(int)(packed>>>32); int q=ordered>0?ordered:active;
            if(q==live)return;
            live=q; if(builder!=null)builder.fieldContext(q,false); if(!pinned && section==0){shown=q;render();}else status.setText(live==0?"수주한 퀘스트를 기다리는 중":"게임에서 읽은 퀘스트 #"+live+(pinned?" · 도감 고정 중":" · 자동 연동"));
        }
        private void addMap(JSONObject q,String head,java.util.List<DexMapView.Mark> marks){
            DexMapView map=DexMapView.create(getContext(),fieldGuide.questLocation(q),marks);
            if(map==null){if(head!=null)content.addView(text(head,14,white));return;}
            // map on the left, its explanation on the right
            LinearLayout pair=new LinearLayout(getContext());pair.setOrientation(LinearLayout.HORIZONTAL);pair.setGravity(Gravity.TOP);
            pair.addView(map,new LinearLayout.LayoutParams(-2,-2));
            if(head!=null){TextView t=text(head,15,white);t.setPadding(dp(12),dp(2),0,0);pair.addView(t,new LinearLayout.LayoutParams(0,-2,1f));}
            LinearLayout.LayoutParams pp=new LinearLayout.LayoutParams(-1,-2);pp.setMargins(0,dp(6),0,dp(6));content.addView(pair,pp);
        }
        private void block(String label,String value) {
            if(value==null || value.isEmpty())return;
            LinearLayout l=column();l.setBackgroundColor(card);LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(0,dp(6),0,dp(4));content.addView(l,lp);
            TextView h=text(label,12,gold);h.setTypeface(null,Typeface.BOLD);l.addView(h);l.addView(text(value,16,white));
        }
        private String rank(JSONObject q) {
            int n=q.optInt("stars"); return n>=11&&n<=14?"G★"+(n-10):"★"+n;
        }
        private void open(int id) {shown=id;pinned=true;browsing=false;section=0;render();}
        private String badge(JSONObject q) {
            String kind=q.optString("kind");return kind.equals("key")?"◆ 키퀘  ":kind.equals("urgent")?"！ 긴급  ":"";
        }
        private int questColor(JSONObject q) {return q.optString("kind").equals("urgent")?Color.rgb(255,133,128):q.optString("kind").equals("key")?gold:white;}
        private void questLink(final JSONObject q) {
            Button b=button(badge(q)+q.optString("category")+" "+rank(q)+"  "+q.optString("title"),new Runnable(){public void run(){open(q.optInt("id"));}});
            b.setTextColor(questColor(q));b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);b.setPadding(dp(12),dp(8),dp(8),dp(8));
            if(!q.optString("kind").equals("normal"))b.setTypeface(null,Typeface.BOLD);
            content.addView(b,new LinearLayout.LayoutParams(-1,-2));
        }
        private String groupLabel(int g) {
            if(g<=10)return "마을 ★"+g;
            if(g<=17)return "집회소 ★"+(g-10);
            if(g==18)return "집회소 G급 진입";
            return "집회소 G★"+(g-18);
        }
        private boolean checked(JSONObject q) {return saveSnapshot!=null&&saveCleared.contains(q.optInt("saveIndex",-1));}
        private void keyRow(final JSONObject q) {
            LinearLayout line=row();android.widget.CheckBox c=new android.widget.CheckBox(getContext());c.setFocusable(false);c.setButtonTintList(android.content.res.ColorStateList.valueOf(gold));c.setChecked(checked(q));
            c.setEnabled(false);c.setAlpha(1f);
            line.addView(c,new LinearLayout.LayoutParams(dp(42),dp(52)));
            Button b=button(badge(q)+q.optString("title"),new Runnable(){public void run(){open(q.optInt("id"));}});b.setTextColor(questColor(q));b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);line.addView(b,new LinearLayout.LayoutParams(0,-2,1));content.addView(line);
            if(q.optInt("alternative")!=0)content.addView(text("선택 묶음 "+q.optInt("alternative")+" · 같은 묶음 중 하나 완료",11,Color.LTGRAY));
        }
        private void progress() {
            filters.addView(button("세이브 갱신",new Runnable(){public void run(){refreshSave(true);}}));
            filters.addView(button("미완료 단계",new Runnable(){public void run(){if(saveSnapshot!=null){int start=progressGroup<=10?1:11,end=progressGroup<=10?10:22;for(int g=start;g<=end;g++){java.util.HashSet<String> all=new java.util.HashSet<>(),done=new java.util.HashSet<>();for(JSONObject q:quests)if(q.optInt("group")==g){String key=q.optInt("alternative")>0?"alt"+q.optInt("alternative"):"id"+q.optInt("id");all.add(key);if(checked(q))done.add(key);}if(!all.isEmpty()&&done.size()<all.size()){progressGroup=g;break;}}render();}}}));
            filters.addView(button(progressGroup<=10?"마을":"집회소",new Runnable(){public void run(){progressGroup=progressGroup<=10?11:1;render();}}));
            filters.addView(button(groupLabel(progressGroup),new Runnable(){public void run(){progressGroup=progressGroup<=10?(progressGroup==10?1:progressGroup+1):(progressGroup==22?11:progressGroup+1);render();}}));
            java.util.HashSet<String> total=new java.util.HashSet<>(),done=new java.util.HashSet<>();
            ArrayList<JSONObject> keys=new ArrayList<>();
            for(JSONObject q:quests)if(q.optInt("group")==progressGroup){keys.add(q);String k=q.optInt("alternative")>0?"alt"+q.optInt("alternative"):"id"+q.optInt("id");total.add(k);if(checked(q))done.add(k);}
            block(groupLabel(progressGroup)+" · 키퀘", saveSnapshot==null?saveError:"저장 기준 완료  "+done.size()+" / "+total.size()+"\n"+saveSnapshot.optString("name")+" · "+new java.text.SimpleDateFormat("MM/dd HH:mm:ss",java.util.Locale.KOREA).format(new java.util.Date(saveStamp))+" 저장\n저장 파일 변경 시 자동 갱신 · 게임 세이브는 수정하지 않아요.");
            for(JSONObject q:keys)keyRow(q);
            if(keys.isEmpty())block("진행 조건","이 구간의 키퀘스트 목록이 없어요. 관련 긴급퀘스트와 게임 내 NPC 대화를 확인하세요.");
            if(progressGroup+24<=46){content.addView(text("다음 진행 관련 긴급퀘스트",17,Color.rgb(255,133,128)));for(JSONObject q:quests)if(q.optInt("group")==progressGroup+24)questLink(q);}
            content.addView(text("긴급퀘스트는 목록상 다음 단계에 표시될 수 있어요. 추가 의뢰·NPC 대화 조건도 확인하세요.",12,Color.LTGRAY));
        }
        private void buildList() {
            if(selectedBuild<0){block("무기별 세팅 가이드","무기를 선택하고 하위·상위·G급 세팅 방향을 비교하세요. 호석과 장식주 조건도 함께 확인하세요.");
                for(int i=0;i<builds.size();i++){final int n=i;JSONObject b=builds.get(i);content.addView(button(b.optString("name")+"  ·  "+b.optString("styles"),new Runnable(){public void run(){selectedBuild=n;buildStage=0;render();}}),new LinearLayout.LayoutParams(-1,-2));}
                if(builds.isEmpty())block("무기 가이드","이 빌드에는 무기 가이드가 포함되지 않았어요.");return;}
            final JSONObject b=builds.get(selectedBuild);
            filters.addView(button("무기 목록",new Runnable(){public void run(){selectedBuild=-1;render();}}));
            String[] stages={"하위","상위","G급·종결 방향"};
            filters.addView(button(stages[buildStage],new Runnable(){public void run(){buildStage=(buildStage+1)%3;render();}}));
            TextView h=text(b.optString("name"),25,gold);h.setTypeface(null,Typeface.BOLD);content.addView(h);
            block("추천 스타일",b.optString("styles"));
            block(stages[buildStage]+" · 방어구 후보",b.optString(buildStage==0?"low":buildStage==1?"high":"grank"));
            if(buildStage==0)block("초반 공통 혼합 후보",b.optString("starter"));
            if(buildStage==2)block("종결 무기 후보",b.optString("weapon"));
            block("핵심 스킬",b.optString("skills"));block("운용 요점",b.optString("play"));block("세팅 조건",b.optString("conditions"));
            content.addView(text("참고: "+b.optString("author")+"\n"+b.optString("source"),10,Color.GRAY));
        }
        @Override protected void onStop(){if(builder!=null){builder.destroy();builder=null;}super.onStop();}
        private void render() {
            if(content==null)return;
            follow.setText(pinned?"고정 해제":"자동 연동");
            status.setText(live==0?"수주한 퀘스트를 기다리는 중 · 목록은 언제든 볼 수 있어요":"게임에서 읽은 퀘스트 #"+live+(pinned?"  ·  도감 고정 중":"  ·  자동 연동"));
            root.getChildAt(0).setVisibility(section==4?android.view.View.GONE:android.view.View.VISIBLE);
            status.setVisibility(section==4?android.view.View.GONE:android.view.View.VISIBLE);
            if(section==4){
                scroll.setVisibility(android.view.View.GONE);filters.setVisibility(android.view.View.GONE);
                if(builder==null){builder=new DexBuilder(getContext(),new DexBuilder.QuestOpener(){public void open(int id){Panel.this.open(id);}});root.addView(builder,root.getChildCount()-1,new LinearLayout.LayoutParams(-1,0,1));}
                builder.setVisibility(android.view.View.VISIBLE);if(saveSnapshot!=null)builder.inventorySnapshot(saveSnapshot);builder.fieldContext(live,false);return;
            }
            scroll.setVisibility(android.view.View.VISIBLE);filters.setVisibility(android.view.View.VISIBLE);
            if(builder!=null)builder.setVisibility(android.view.View.GONE);
            content.removeAllViews();filters.removeAllViews();
            scroll.post(new Runnable(){public void run(){scroll.scrollTo(0,0);}});
            if(error!=null){block("도감",error);return;}
            if(section==1){progress();return;}
            if(section==3){buildList();return;}
            if(section==2) {
                filters.addView(button(categories[category],new Runnable() { @Override public void run() { category=(category+1)%categories.length;page=0;render(); } }));
                filters.addView(button(stars==0?"전체 단계":(stars>=11?"G★"+(stars-10):"★"+stars),new Runnable() { @Override public void run() { stars=(stars+1)%15;page=0;render(); } }));
                filters.addView(button(keyOnly?"키퀘·긴급만":"전체 퀘스트",new Runnable(){public void run(){keyOnly=!keyOnly;page=0;render();}}));
                ArrayList<JSONObject> list=new ArrayList<>();
                for(JSONObject q:quests)if(q.optString("category").equals(categories[category])&&(stars==0||q.optInt("stars")==stars)&&(!keyOnly||!q.optString("kind").equals("normal")))list.add(q);
                int start=page*24;if(start>=list.size()){page=0;start=0;}
                for(int i=start;i<Math.min(start+24,list.size());i++)questLink(list.get(i));
                if(list.isEmpty())block("퀘스트 목록","이 단계에는 표시할 퀘스트가 없어요.");
                LinearLayout nav=row();nav.addView(button("이전",new Runnable() { @Override public void run() { if(page>0)page--;render(); } }));nav.addView(text((page+1)+" / "+Math.max(1,(list.size()+23)/24)+"   ·   "+list.size()+"개",12,white));nav.addView(button("다음",new Runnable() { @Override public void run() { if((page+1)*24<list.size())page++;render(); } }));content.addView(nav);return;
            }
            JSONObject q=index.get(shown);
            if(q==null){block("사냥 준비",shown==0?"퀘스트를 수주하면 이곳에 목표와 지역 정보가 표시돼요.\n아래 목록에서 퀘스트를 직접 골라 고정할 수도 있어요.":"이 퀘스트는 현재 도감에 없어요.\n퀘스트 번호: "+shown);return;}
            TextView title=text(badge(q)+q.optString("title"),23,questColor(q));title.setTypeface(null,Typeface.BOLD);content.addView(title);
            content.addView(text(q.optString("category")+"  "+rank(q)+"  ·  "+q.optString("stage")+"  ·  "+q.optInt("minutes")+"분",13,gold));
            // the map first: it is what the lower screen is for during a hunt; the details follow
            if(fieldGuide!=null&&q.optInt("id")!=mapQuest){mapQuest=q.optInt("id");mapTracked=false;}
            if(fieldGuide!=null)try{
                // one map for the quest's kind: delivery items, a small monster's spawns, or a large monster's areas
                boolean delivery=DexFieldGuide.isDelivery(q);String tracked=getContext().getSharedPreferences("mhxx-dex-farm",Context.MODE_PRIVATE).getString("items","[]");
                java.util.ArrayList<DexMapView.Mark> marks=new java.util.ArrayList<>();
                String head=DexFieldGuide.isPoints(q)?fieldGuide.pointMarks(q,marks):delivery?fieldGuide.gatherMarks(q,tracked,marks,true):fieldGuide.monsterMarks(q,marks);
                addMap(q,head,marks);
                // tracked materials found here: one small button for their gathering areas
                java.util.ArrayList<DexMapView.Mark> extra=new java.util.ArrayList<>();String extraHead=fieldGuide.gatherMarks(q,tracked,extra,false);
                if(extraHead!=null&&!extra.isEmpty()){
                    content.addView(button(mapTracked?"★ 추적 소재 채집 구역 닫기":"★ 추적 소재 채집 구역 보기",new Runnable(){public void run(){mapTracked=!mapTracked;render();}}),new LinearLayout.LayoutParams(-1,-2));
                    if(mapTracked)addMap(q,extraHead,extra);
                }
            }catch(Exception e){android.util.Log.w("MHXXDex","quest map",e);}
            block("메인 목표",q.optString("goal"));
            if(fieldGuide!=null)try{block("사냥 전 확인",fieldGuide.briefing(q,saveSnapshot,getContext().getSharedPreferences("mhxx-dex-farm",Context.MODE_PRIVATE).getString("items","[]")));}catch(Exception e){android.util.Log.w("MHXXDex","quest briefing",e);}
            if(q.optInt("saveIndex",-1)>0&&saveSnapshot!=null)block("세이브 완료 기록",checked(q)?"완료한 퀘스트":"최근 저장에서는 미완료 · 실제 출현 여부와는 별개예요.");
            content.addView(button("몬스터 출현·이동 / 지역 채집 보기",new Runnable(){public void run(){section=4;render();builder.fieldContext(q.optInt("id"),true);}}),new LinearLayout.LayoutParams(-1,-2));
            String sub=q.optString("sub");if(!sub.equals("없음")&&!sub.equals("-"))block("서브 목표",sub);
            if(q.optString("kind").equals("key") || q.optString("kind").equals("urgent"))content.addView(button("이 단계의 키퀘 진행 보기",new Runnable(){public void run(){int g=q.optInt("group");progressGroup=g<=23?g:g-23;section=1;render();}}),new LinearLayout.LayoutParams(-1,-2));
            block("실패 조건",q.optString("failure"));block("의뢰인 · "+q.optString("client"),q.optString("description"));
        }
    }
}
