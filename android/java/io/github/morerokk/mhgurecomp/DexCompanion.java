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
 * Every build: the same panel, laid out as on the Duo's lower screen and scaled to the height, is a 4:3 window over
 * the game, shown and hidden with both sticks pressed (toggle(), MHGUActivity.dispatchKeyEvent). A build with
 * make SINGLE_SCREEN=1 uses no second display at all.
 */
final class DexCompanion implements DisplayManager.DisplayListener {
    private final Activity activity;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final DisplayManager displays;
    private Panel panel;     // (on the second screen)
    private Panel ovPanel;   // (over the game, L3+R3: its own panel, the second screen keeps its own)
    private android.widget.FrameLayout overlay;  // (one screen: what holds the panel over the game)
    private final boolean single;  // (a one-screen build: AndroidManifest's mhxx.singleScreen)
    private static final float DUO_W = 731, DUO_H = 549;  // (the Duo's lower screen in dp: 1280 x 960)
    private static boolean singleScreen(Activity a) {
        try {
            android.os.Bundle meta = a.getPackageManager().getApplicationInfo(a.getPackageName(),
                    android.content.pm.PackageManager.GET_META_DATA).metaData;
            return meta != null && meta.getBoolean("mhxx.singleScreen");
        } catch (android.content.pm.PackageManager.NameNotFoundException e) { return false; }
    }
    private boolean running;
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (!running) return;
            if (panel == null) attach();
            try {
                long quest=MHGUActivity.nativeDexQuest();int town=MHGUActivity.nativeDexTown();boolean ready=MHGUActivity.nativeDexReady();
                if (panel != null) { panel.quest(quest,town); panel.startup(ready); panel.shop(MHGUActivity.nativeDexShop()); }
                if (ovPanel != null) { ovPanel.quest(quest,town); ovPanel.startup(ready); ovPanel.shop(MHGUActivity.nativeDexShop()); }
            } catch (UnsatisfiedLinkError ignored) { /* SDL loads libmain after onCreate. */ }
            handler.postDelayed(this, 750);
        }
    };
    DexCompanion(Activity activity) {
        this.activity = activity;
        DexUiAssets.init(activity);
        single = singleScreen(activity);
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
        drop();
        if (overlay != null) { android.view.ViewParent v = overlay.getParent(); if (v != null) ((android.view.ViewGroup)v).removeView(overlay); overlay = null; }
        if (ovPanel != null) { ovPanel.release(); ovPanel = null; }
    }
    private void drop() {
        if (panel != null) panel.dismiss();
        panel = null;
    }
    private Display second() { return single ? null : secondDisplay(); }
    private Display secondDisplay() {
        int own = activity.getWindowManager().getDefaultDisplay().getDisplayId();
        Display chosen = null;
        for (Display d : displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION))
            if (d.isValid() && d.getDisplayId() != own) { chosen = d; break; }
        // Retroid's second built-in panel may not advertise CATEGORY_PRESENTATION.
        if (chosen == null) for (Display d : displays.getDisplays())
            if (d.isValid() && d.getDisplayId() != own && d.getDisplayId() != Display.DEFAULT_DISPLAY
                    && (d.getFlags() & Display.FLAG_PRIVATE) == 0) { chosen = d; break; }
        return chosen;
    }
    private void attach() {
        if (!running || activity.isFinishing()) return;
        Display chosen = second();
        if (chosen == null) return;
        if (panel != null && panel.getDisplay().getDisplayId() == chosen.getDisplayId()) return;
        drop();
        try {
            panel = new Panel(activity, chosen);
            panel.show();
        } catch (WindowManager.InvalidDisplayException e) { panel = null; }
    }
    @Override public void onDisplayAdded(int id) { attach(); }
    @Override public void onDisplayChanged(int id) { attach(); }
    @Override public void onDisplayRemoved(int id) {
        if (panel != null && panel.getDisplay().getDisplayId() == id) drop();
        attach();
    }
    /** One screen: the panel over the game, shown and hidden. The game keeps the controller. */
    void toggle() {
        // (every build: L3+R3 shows the panel over the game, also with a second screen)
        if (!running || activity.isFinishing()) return;
        if (overlay != null) {
            boolean show = overlay.getVisibility() != android.view.View.VISIBLE;
            if (!show) ovPanel.releaseTouch();
            overlay.setVisibility(show ? android.view.View.VISIBLE : android.view.View.GONE);
            return;
        }
        ovPanel = new Panel(activity, activity.getWindowManager().getDefaultDisplay());
        android.view.View view = ovPanel.embed();
        android.view.View screen = activity.findViewById(android.R.id.content);
        int w = screen.getWidth(), h = screen.getHeight();
        view.setClickable(true);  // (touches on it don't reach the game; beside it they do)
        overlay = new android.widget.FrameLayout(activity);
        overlay.setDescendantFocusability(android.view.ViewGroup.FOCUS_BLOCK_DESCENDANTS);
        // the Duo's layout whatever this screen's density: measured at its size, then scaled to fit
        float density = ovPanel.getContext().getResources().getDisplayMetrics().density;
        int dw = (int)(DUO_W * density), dh = (int)(DUO_H * density);
        float scale = Math.min((float)w / dw, (float)h / dh);
        overlay.addView(view, new android.widget.FrameLayout.LayoutParams(dw, dh, Gravity.CENTER));
        view.setScaleX(scale); view.setScaleY(scale);
        activity.addContentView(overlay, new android.view.ViewGroup.LayoutParams(-1, -1));
    }

    static final class Panel extends Presentation {
        // drawn as the battle panel and the game's own windows (DexWindow): dark brown, gold lines, red heading bands
        private final int bg = DexWindow.SCREEN, card = DexWindow.PANEL;
        private final int white = 0xfff2e6c4, gold = DexWindow.TITLE;
        private final HashMap<Integer,JSONObject> index = new HashMap<>();
        private final ArrayList<JSONObject> quests = new ArrayList<>();
        private final String[] categories = {"마을", "집회소", "마을 냥타", "집회소 냥타", "기타·이벤트"};
        private LinearLayout root, content, filters, left, right;
        private LinearLayout tabsBar,waiting;
        private TextView waitingTitle,waitingMessage;
        private Button waitingRetry;
        private final DexStartupState startupState=new DexStartupState();
        private final java.util.HashSet<Integer> openDone=new java.util.HashSet<>();
        private ScrollView scroll, rightScroll;
        private LinearLayout pane;
        private DexBuilder builder;
        private DexBattlePanel battle;
        private boolean battlePreferred;
        private DexFieldGuide fieldGuide;
        private final ArrayList<JSONObject> builds = new ArrayList<>();
        private int town = -1, pendingTown = -1, townSamples;
        private JSONObject progressRules = new JSONObject();
        private int section, progressGroup = 1, selectedBuild = -1, buildStage;
        private boolean keyOnly = true, mapTracked;
        private int mapQuest = -1;
        private Button follow, tab;
        private final ArrayList<Button> navigation = new ArrayList<>();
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
                    readingSave=false;if(!alive())return;saveSnapshot=snapshot;saveStamp=snapshot.optLong("saved");saveError=null;saveCleared.clear();
                    JSONArray bits=snapshot.optJSONArray("clearedIndices");if(bits!=null)for(int i=0;i<bits.length();i++)saveCleared.add(bits.optInt(i));
                    if(builder!=null)builder.inventorySnapshot(snapshot);if(battle!=null)battle.inventorySnapshot(snapshot);if(waiting.getVisibility()==android.view.View.VISIBLE||section==1 || (section==0&&!pinned))render();
                }});}catch(final Exception e){new Handler(Looper.getMainLooper()).post(new Runnable(){public void run(){readingSave=false;saveError="세이브를 읽지 못했어요: "+e.getMessage();if((startupState.waiting(saveSnapshot!=null)||section==1 || (section==0&&!pinned))&&alive())render();}});}
            }},"MHXXDex-progress-reader").start();
        }
        Panel(Context c, Display d) { super(c, d); }
        private boolean embedded, released;
        private boolean textEditing;
        private void textEditing(boolean editing){
            if(textEditing==editing)return;textEditing=editing;
            if(embedded&&root.getParent() instanceof android.view.ViewGroup)
                ((android.view.ViewGroup)root.getParent()).setDescendantFocusability(editing?android.view.ViewGroup.FOCUS_AFTER_DESCENDANTS:android.view.ViewGroup.FOCUS_BLOCK_DESCENDANTS);
            android.view.inputmethod.InputMethodManager ime=(android.view.inputmethod.InputMethodManager)getContext().getSystemService(Context.INPUT_METHOD_SERVICE);
            if(editing){
                if(!embedded)getWindow().clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE|WindowManager.LayoutParams.FLAG_ALT_FOCUSABLE_IM);
                if(builder!=null){builder.setFocusableInTouchMode(true);builder.requestFocus();
                    builder.postDelayed(new Runnable(){public void run(){if(textEditing&&builder!=null&&builder.isShown())ime.showSoftInput(builder,android.view.inputmethod.InputMethodManager.SHOW_IMPLICIT);}},100);
                }
            }else{
                if(builder!=null){ime.hideSoftInputFromWindow(builder.getWindowToken(),0);builder.clearFocus();}
                if(!embedded)getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE|WindowManager.LayoutParams.FLAG_ALT_FOCUSABLE_IM);
            }
        }
        @Override public void onBackPressed(){
            if(textEditing&&builder!=null){builder.endTextInput();return;}
            // A secondary-screen back press must not dismiss the persistent companion.
        }

        /** The panel's views without its own window, for the one-screen overlay. */
        android.view.View embed() { embedded = true; create(); ((android.view.ViewGroup)root.getParent()).removeView(root); return root; }
        private boolean alive() { return embedded ? !released : isShowing(); }
        void releaseTouch() { if (battle != null) battle.releaseTouch(); }
        void release() { released = true; textEditing(false); releaseTouch(); if (builder != null) { builder.destroy(); builder = null; } }
        private float density() { return getContext().getResources().getDisplayMetrics().density; }
        private int dp(float value) { return (int)(value * getContext().getResources().getDisplayMetrics().density + .5f); }
        private LinearLayout column() { LinearLayout l = new LinearLayout(getContext()); l.setOrientation(LinearLayout.VERTICAL); return l; }
        private LinearLayout row() { LinearLayout l = new LinearLayout(getContext()); l.setGravity(Gravity.CENTER_VERTICAL); return l; }
        private TextView text(String s, int size, int color) {
            TextView v = new TextView(getContext()); v.setText(s); v.setTextSize(size); v.setTextColor(color); v.setPadding(dp(10),dp(6),dp(10),dp(6)); return v;
        }
        private Button button(String s, Runnable action) {
            Button b = new Button(getContext()); b.setText(s); b.setTextSize(12); b.setAllCaps(false);
            b.setTextColor(white);b.setTypeface(null,Typeface.BOLD);b.setStateListAnimator(null);
            b.setBackground(DexWindow.button(false,density()));
            b.setIncludeFontPadding(false);b.setPadding(dp(12),dp(7),dp(12),dp(7));
            b.setMinHeight(0); b.setMinimumHeight(dp(36)); b.setFocusable(false); b.setOnClickListener(new android.view.View.OnClickListener() { @Override public void onClick(android.view.View v) { action.run(); } }); return b;
        }
        @Override protected void onCreate(Bundle state) {
            super.onCreate(state);
            // ALT_FOCUSABLE_IM with NOT_FOCUSABLE: the panel takes no focus but the keyboard is layered above it. The Duo
            // shows the keyboard on the lower screen (ime_show_on_second); without this the panel covered the keyboard the
            // game's text entries (item set names...) asked for, which then seemed never to appear.
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_ALT_FOCUSABLE_IM | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,WindowManager.LayoutParams.FLAG_FULLSCREEN);
            root = column(); root.setBackground(DexWindow.backdrop(density())); root.setPadding(dp(10),dp(8),dp(10),dp(8));
            LinearLayout header = row(); TextView title = text("MHXX  도감",21,gold); title.setTypeface(null,Typeface.BOLD);title.setBackground(DexWindow.title(density()));title.setTextColor(0xff30271b);title.setPadding(dp(48),dp(6),dp(10),dp(6));
            header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
            follow = button("자동 연동",new Runnable() { @Override public void run() {  pinned = !pinned; if (!pinned && live != 0) shown = live; render();  } }); header.addView(follow);
            root.addView(header);
            LinearLayout tabs = row();tabsBar=tabs;
            String[] labels={"현재", "전투", "찜"};
            final int[] destinations={0,5,4};
            for(int i=0;i<labels.length;i++){
                final int destination=destinations[i];
                Button nav=button(labels[i],new Runnable(){public void run(){shopAuto=false;section=destination;if(destination==0){pinned=false;browsing=false;shown=live;}render();}});
                navigation.add(nav);
                LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(0,dp(38),1);if(i>0)params.leftMargin=dp(6);
                tabs.addView(nav,params);
            }
            root.addView(tabs);
            filters=row(); root.addView(filters);
            // a gap between the filter buttons, so their gold corners don't touch
            android.graphics.drawable.GradientDrawable gap=new android.graphics.drawable.GradientDrawable();gap.setSize(dp(6),1);gap.setColor(0);
            filters.setDividerDrawable(gap);filters.setShowDividers(LinearLayout.SHOW_DIVIDER_MIDDLE);filters.setPadding(0,dp(4),0,dp(2));
            // two columns side by side, each scrolled on its own: the panel is wide; a page moves to the right one with right()
            pane=row();pane.setGravity(Gravity.TOP);left=column();right=column();
            scroll=new ScrollView(getContext());scroll.addView(left);rightScroll=new ScrollView(getContext());rightScroll.addView(right);
            pane.addView(scroll,new LinearLayout.LayoutParams(0,-1,1));LinearLayout.LayoutParams rp=new LinearLayout.LayoutParams(0,-1,1);rp.leftMargin=dp(10);pane.addView(rightScroll,rp);
            content=left; root.addView(pane,new LinearLayout.LayoutParams(-1,0,1));
            waiting=column();waiting.setGravity(Gravity.CENTER);waiting.setPadding(dp(24),dp(20),dp(24),dp(20));
            waitingTitle=text("게임 진입 대기",22,gold);waitingTitle.setTypeface(null,Typeface.BOLD);waitingTitle.setGravity(Gravity.CENTER);waiting.addView(waitingTitle);
            waitingMessage=text("상단에서 세이브를 불러오면\n하단 도감이 자동으로 표시됩니다.",14,white);waitingMessage.setGravity(Gravity.CENTER);waiting.addView(waitingMessage);
            waitingRetry=button("다시 확인",new Runnable(){public void run(){refreshSave(true);render();}});waitingRetry.setVisibility(android.view.View.GONE);waiting.addView(waitingRetry);
            root.addView(waiting,new LinearLayout.LayoutParams(-1,0,1));
            setContentView(root);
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
            try(InputStream in=getContext().getResources().openRawResource(getContext().getResources().getIdentifier("dex_progress","raw",getContext().getPackageName()))){
                ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] b=new byte[4096];int n;while((n=in.read(b))!=-1)out.write(b,0,n);progressRules=new JSONObject(out.toString("UTF-8"));
            }catch(Exception e){android.util.Log.e("MHXXDex","progress rules",e);}
            try{fieldGuide=DexFieldGuide.load(getContext());}catch(Exception e){android.util.Log.w("MHXXDex","field guide",e);}
            render();
        }
        void quest(long packed, int location) {
            // Debounce temporary counter hooks; unknown/loading values retain the last stable town.
            if(location!=pendingTown){pendingTown=location;townSamples=1;}else if(townSamples<2)townSamples++;
            boolean moved=location>=0&&townSamples>=2&&town!=location;
            if(moved)town=location;
            refreshSave(false);
            int ordered=(int)packed, active=(int)(packed>>>32); int q=ordered>0?ordered:(location==255?active:0);if(battle!=null)battle.hunting(location==255&&q>0);
            if(q==live&&!moved)return;
            live=q; if(builder!=null)builder.fieldContext(q,false); if(section==5){render();return;} if(!pinned && section==0){shown=q;render();}
        }
        /** The map alone, the column's width, in a window of the game's. */
        private void mapOnly(JSONObject q,java.util.List<DexMapView.Mark> marks){
            DexMapView map=DexMapView.create(getContext(),fieldGuide.questLocation(q),marks);if(map==null)return;
            android.widget.FrameLayout frame=new android.widget.FrameLayout(getContext());frame.setBackground(DexWindow.drawable(card,density()));frame.setPadding(dp(5),dp(5),dp(5),dp(5));
            frame.addView(map,new android.widget.FrameLayout.LayoutParams(-2,-2,Gravity.CENTER_HORIZONTAL));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(0,dp(3),0,dp(4));content.addView(frame,lp);
        }
        private void block(String label,String value) {
            if(value==null || value.isEmpty())return;
            LinearLayout l=column();l.setBackground(DexWindow.drawable(card,density()));l.setPadding(dp(6),dp(6),dp(6),dp(4));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(0,dp(6),0,dp(4));content.addView(l,lp);
            l.addView(heading(label));l.addView(text(value,16,white));
        }
        /** A heading as the game's: gold on a dark red band. */
        private TextView heading(String label){TextView h=text(label,13,gold);h.setTypeface(null,Typeface.BOLD);h.setBackground(DexWindow.band(density()));return h;}
        /** A section title between rows: the same band, the full width. */
        private void section(String label,int color){TextView h=heading(label);h.setTextColor(color);LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(0,dp(10),0,dp(4));content.addView(h,lp);}
        /** What follows goes to the right column. */
        private void right(){content=right;rightScroll.setVisibility(android.view.View.VISIBLE);}
        private String rank(JSONObject q) {
            int n=q.optInt("stars"); return n>=11&&n<=14?"G★"+(n-10):"★"+n;
        }
        private void open(int id) {shown=id;pinned=true;browsing=false;section=0;render();}
        private String badge(JSONObject q) {
            String kind=q.optString("kind");return kind.equals("normal")&&rule(q)!=null?"↳ 선행  ":kind.equals("key")?"◆ 키퀘  ":kind.equals("urgent")?"！ 긴급  ":"";
        }
        private int questColor(JSONObject q) {return q.optString("kind").equals("urgent")?Color.rgb(255,133,128):q.optString("kind").equals("key")?gold:white;}
        private void questLink(final JSONObject q) {
            Button b=button(badge(q)+q.optString("category")+" "+rank(q)+"  "+q.optString("title"),new Runnable(){public void run(){open(q.optInt("id"));}});
            b.setTextColor(questColor(q));b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);b.setPadding(dp(12),dp(8),dp(8),dp(8));
            if(!q.optString("kind").equals("normal"))b.setTypeface(null,Typeface.BOLD);
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(0,dp(2),0,dp(2));content.addView(b,lp);
        }
        private String groupLabel(int g) {
            if(g<=10)return "마을 ★"+g;
            if(g<=17)return "집회소 ★"+(g-10);
            if(g==18)return "집회소 G급 진입";
            return "집회소 G★"+(g-18);
        }
        private boolean checked(JSONObject q) {
            if(saveSnapshot==null)return false;
            if(saveCleared.contains(q.optInt("saveIndex",-1)))return true;
            int alt=q.optInt("alternative");if(alt>0)for(JSONObject other:quests)if(other.optInt("alternative")==alt&&saveCleared.contains(other.optInt("saveIndex",-1)))return true;
            return false;
        }
        private JSONObject rule(JSONObject q){JSONObject rules=progressRules.optJSONObject("requires");return rules==null?null:rules.optJSONObject(""+q.optInt("id"));}
        private void prerequisites(JSONObject q, java.util.LinkedHashMap<Integer,JSONObject> out, java.util.HashSet<Integer> visiting){
            if(!visiting.add(q.optInt("id")))return;JSONObject rule=rule(q);JSONArray needs=rule==null?null:rule.optJSONArray("needs");
            if(needs!=null)for(int i=0;i<needs.length();i++){
                JSONArray options=needs.optJSONArray(i);if(options==null)continue;JSONObject pick=null;
                for(int j=0;j<options.length();j++){JSONObject candidate=index.get(options.optInt(j));if(candidate!=null){if(pick==null)pick=candidate;if(checked(candidate)){pick=candidate;break;}}}
                if(pick!=null&&!checked(pick)){prerequisites(pick,out,visiting);out.put(pick.optInt("id"),pick);}
            }
        }
        private void prerequisiteRows(){
            java.util.LinkedHashMap<Integer,JSONObject> needed=new java.util.LinkedHashMap<>();
            for(JSONObject q:quests)if(q.optInt("group")==progressGroup || (progressGroup>=2&&progressGroup<=5&&q.optInt("group")==5)){
                if(!checked(q))prerequisites(q,needed,new java.util.HashSet<Integer>());
            }
            ArrayList<JSONObject> rows=new ArrayList<>();for(JSONObject q:needed.values())if(q.optInt("group")!=progressGroup&&q.optInt("stars")<=progressGroup)rows.add(q);
            if(rows.isEmpty())return;
            block("키퀘 해금에 필요한 선행 의뢰", "미완료 "+rows.size()+"개 · 위에서부터 진행하세요.\n촌장 의뢰는 마을 ★5 키퀘를 열기 위해 미리 진행하는 항목이에요.");
            for(JSONObject q:rows){keyRow(q);JSONObject r=rule(q);if(r!=null)content.addView(text(r.optString("note"),12,Color.LTGRAY));}
        }
        // a quest page's own prerequisites: those still needed shown in the order to do them, the done ones folded
        private void questPrerequisites(final JSONObject q){
            JSONObject unlock=rule(q);JSONArray needs=unlock==null?null:unlock.optJSONArray("needs");
            String note=unlock==null?"":unlock.optString("note");
            if(needs==null||needs.length()==0)return;
            java.util.LinkedHashMap<Integer,JSONObject> needed=new java.util.LinkedHashMap<>();
            if(!checked(q))prerequisites(q,needed,new java.util.HashSet<Integer>());
            ArrayList<String> finished=new ArrayList<>();
            for(int i=0;i<needs.length();i++){
                JSONArray options=needs.optJSONArray(i);if(options==null)continue;
                for(int j=0;j<options.length();j++){JSONObject other=index.get(options.optInt(j));if(other!=null&&checked(other)){finished.add(other.optString("title"));break;}}
            }
            section("선행 퀘스트",gold);
            final int key=-q.optInt("id");final boolean open=openDone.contains(key);
            TextView t=text((open?"▾ ":"▸ ")+"선행 퀘스트 "+(needed.size()+finished.size())+"개 · 미완료 "+needed.size()+"개",13,needed.isEmpty()?Color.LTGRAY:gold);
            t.setOnClickListener(foldToggle(key));
            content.addView(t);
            if(open){
                for(final JSONObject p:needed.values()){
                    Button b=button("○  필요: "+rank(p)+"  "+p.optString("title"),new Runnable(){public void run(){open(p.optInt("id"));}});
                    b.setTextColor(questColor(p));b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);b.setMaxLines(2);
                    LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(0,dp(2),0,dp(2));content.addView(b,lp);
                }
                for(String title:finished)content.addView(text("   ✓ "+title,12,Color.LTGRAY));
            }
            if(!note.isEmpty())content.addView(text(note,12,Color.LTGRAY));
        }
        private android.view.View.OnClickListener foldToggle(final int key){
            return new android.view.View.OnClickListener(){public void onClick(android.view.View v){if(!openDone.remove(key))openDone.add(key);final int y=scroll.getScrollY(),ry=rightScroll.getScrollY();render();scroll.post(new Runnable(){public void run(){scroll.scrollTo(0,y);rightScroll.scrollTo(0,ry);}});}};
        }
        private void dashboard(){
            if(saveSnapshot!=null)progressGroup=DexProgressStage.group(town,saveSnapshot.optInt("villageStars",1),saveSnapshot.optInt("hubStars",1));
            else progressGroup=DexProgressStage.hub(town)?11:1;
            // Nakarkos cleared at HR7: show G-entry without claiming a new saved rank.
            if(progressGroup==17&&index.get(10722)!=null&&checked(index.get(10722)))progressGroup=18;
            if(live!=0&&index.get(live)!=null){section("수주한 퀘스트",gold);questLink(index.get(live));}
            progress();
        }
        private void keyRow(final JSONObject q) {
            Button b=button((checked(q)?"✓  ":"○  ")+badge(q)+q.optString("title"),new Runnable(){public void run(){open(q.optInt("id"));}});
            b.setTextColor(checked(q)?Color.LTGRAY:questColor(q));b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);b.setMaxLines(2);
            LinearLayout.LayoutParams rowParams=new LinearLayout.LayoutParams(-1,-2);rowParams.setMargins(0,dp(2),0,dp(2));content.addView(b,rowParams);
            JSONObject unlock=rule(q);JSONArray needs=unlock==null?null:unlock.optJSONArray("needs");
            // all of a key quest's prerequisites fold into one line (needed and done alike)
            ArrayList<String> finished=new ArrayList<>(),todo=new ArrayList<>();
            if(!checked(q)&&needs!=null)for(int i=0;i<needs.length();i++){
                JSONArray options=needs.optJSONArray(i);if(options==null)continue;JSONObject first=null;boolean done=false;
                for(int j=0;j<options.length();j++){JSONObject other=index.get(options.optInt(j));if(other!=null){if(first==null)first=other;done|=checked(other);}}
                if(first==null)continue;
                if(done)finished.add(first.optString("title"));else todo.add(first.optString("title"));
            }
            if(!finished.isEmpty()||!todo.isEmpty()){
                final int id=q.optInt("id");final boolean open=openDone.contains(id);
                TextView t=text((open?"▾ ":"▸ ")+"선행 "+(todo.size()+finished.size())+"개 · 미완료 "+todo.size()+"개",12,todo.isEmpty()?Color.LTGRAY:gold);
                t.setOnClickListener(foldToggle(id));
                content.addView(t);
                if(open){
                    for(String title:todo)content.addView(text("   선행 필요: "+title,12,gold));
                    for(String title:finished)content.addView(text("   ✓ "+title,12,Color.LTGRAY));
                }
            }
            if(q.optInt("alternative")!=0)content.addView(text("선택 묶음 "+q.optInt("alternative")+" · 같은 묶음 중 하나 완료",11,Color.LTGRAY));
        }
        // the worn gear's free slots filled from the box (DexDecoAdvice), from the last save
        private boolean advice, adviceBusy;
        private int adviceFocus, adviceRowsFocus=-1;
        private java.util.List<String[]> adviceRows;
        private long adviceStamp;
        private void adviceView(){
            filters.addView(button("돌아가기",new Runnable(){public void run(){advice=false;render();}}));
            filters.addView(button("세이브 갱신",new Runnable(){public void run(){adviceRows=null;refreshSave(true);}}));
            filters.addView(button("방향: "+DexDecoAdvice.FOCUS[adviceFocus],new Runnable(){public void run(){adviceFocus=(adviceFocus+1)%DexDecoAdvice.FOCUS.length;render();}}));
            if(saveSnapshot==null){block("장비 스킬 추천","저장 기준 정보가 없어요. 게임에서 저장한 뒤 세이브 갱신을 눌러 주세요.");return;}
            if(adviceRows==null||adviceStamp!=saveStamp||adviceRowsFocus!=adviceFocus){
                block("장비 스킬 추천","계산하고 있어요…");
                if(!adviceBusy){
                    adviceBusy=true;final JSONObject snap=saveSnapshot;final long stamp=saveStamp;final int mode=adviceFocus;
                    new Thread(new Runnable(){public void run(){
                        java.util.List<String[]> rows;
                        try{rows=DexDecoAdvice.advise(getContext(),snap,mode);}catch(Exception e){rows=new ArrayList<>();rows.add(new String[]{"장비 스킬 추천","계산하지 못했어요: "+e.getMessage()});}
                        final java.util.List<String[]> done=rows;
                        new Handler(Looper.getMainLooper()).post(new Runnable(){public void run(){adviceBusy=false;if(!alive())return;adviceRows=done;adviceStamp=stamp;adviceRowsFocus=mode;if(advice)render();}});
                    }}).start();
                }
                return;
            }
            for(final String[] r:adviceRows){
                block(r[0],r[1]);
                // make it now: the charm (the game's own rules) and the decorations it needs, into the boxes of the game in play
                final String charm=r.length>3?r[3]:"",need=r.length>2?r[2]:"";
                if(!charm.isEmpty()||!need.isEmpty())content.addView(button(charm.isEmpty()?"장식주 바로 넣기":"호석"+(need.isEmpty()?"":"·장식주")+" 바로 넣기",new Runnable(){public void run(){
                    String m;try{m=DexDecoAdvice.make(charm,need);}catch(Throwable e){m="0"+e.getMessage();}
                    android.widget.Toast.makeText(getContext(),(m.startsWith("1")?"":"넣지 못했어요: ")+m.substring(1)+(m.startsWith("1")?"\n저장하면 세이브에 남아요.":""),android.widget.Toast.LENGTH_LONG).show();
                }}));
                if(r.length>2&&!r[2].isEmpty())content.addView(button("☆ 찜에 넣기",new Runnable(){public void run(){
                    try{java.util.LinkedHashMap<Integer,Integer> m=new java.util.LinkedHashMap<>();for(String kv:r[2].split(",")){String[] x=kv.split(":");m.put(Integer.parseInt(x[0]),Integer.parseInt(x[1]));}
                        DexDecoAdvice.wish(getContext(),m);android.widget.Toast.makeText(getContext(),"찜 목록에 보냈어요 (몇 초 뒤 반영)",android.widget.Toast.LENGTH_SHORT).show();
                    }catch(Exception e){android.widget.Toast.makeText(getContext(),"찜에 넣지 못했어요: "+e.getMessage(),android.widget.Toast.LENGTH_LONG).show();}
                }}));
            }
        }
        private void progress() {
            filters.addView(button("세이브 갱신",new Runnable(){public void run(){refreshSave(true);}}));
            if(section==0)filters.addView(button("장비 스킬 추천",new Runnable(){public void run(){advice=true;render();}}));
            if(section==0)filters.addView(button("퀘스트 찾기",new Runnable(){public void run(){shopAuto=false;section=2;browsing=true;page=0;render();}}));
            if(section!=0){
            filters.addView(button("미완료 단계",new Runnable(){public void run(){section=1;if(saveSnapshot!=null){int start=progressGroup<=10?1:11,end=progressGroup<=10?10:22;for(int g=start;g<=end;g++){java.util.HashSet<String> all=new java.util.HashSet<>(),done=new java.util.HashSet<>();for(JSONObject q:quests)if(q.optInt("group")==g){String key=q.optInt("alternative")>0?"alt"+q.optInt("alternative"):"id"+q.optInt("id");all.add(key);if(checked(q))done.add(key);}if(!all.isEmpty()&&done.size()<all.size()){progressGroup=g;break;}}render();}}}));
            filters.addView(button(progressGroup<=10?"마을":"집회소",new Runnable(){public void run(){section=1;progressGroup=progressGroup<=10?11:1;render();}}));
            filters.addView(button(groupLabel(progressGroup),new Runnable(){public void run(){section=1;progressGroup=progressGroup<=10?(progressGroup==10?1:progressGroup+1):(progressGroup==22?11:progressGroup+1);render();}}));
            }
            java.util.HashSet<String> total=new java.util.HashSet<>(),done=new java.util.HashSet<>();
            ArrayList<JSONObject> keys=new ArrayList<>();
            for(JSONObject q:quests)if(q.optInt("group")==progressGroup){keys.add(q);String k=q.optInt("alternative")>0?"alt"+q.optInt("alternative"):"id"+q.optInt("id");total.add(k);if(checked(q))done.add(k);}
            block(groupLabel(progressGroup)+" · 키퀘", saveSnapshot==null?saveError:"저장 기준 완료  "+done.size()+" / "+total.size()+"\n"+saveSnapshot.optString("name")+" · "+new java.text.SimpleDateFormat("MM/dd HH:mm:ss",java.util.Locale.KOREA).format(new java.util.Date(saveStamp))+" 저장");
            java.util.HashSet<String> displayed=new java.util.HashSet<>();
            for(JSONObject q:keys)if(!checked(q)){
                String signature=q.optInt("alternative")>0?"a"+q.optInt("alternative")+q.optString("title"):"id"+q.optInt("id");
                if(!displayed.add(signature))continue;
                keyRow(q);JSONObject r=rule(q);if(r!=null)content.addView(text(r.optString("note"),12,Color.LTGRAY));
            }
            if(!done.isEmpty())section("완료한 키퀘스트",Color.LTGRAY);
            for(JSONObject q:keys)if(checked(q)){
                String signature=q.optInt("alternative")>0?"a"+q.optInt("alternative")+q.optString("title"):"id"+q.optInt("id");
                if(displayed.add(signature))keyRow(q);
            }
            if(keys.isEmpty())block("진행 조건","이 구간의 키퀘스트 목록이 없어요. 관련 긴급퀘스트와 게임 내 NPC 대화를 확인하세요.");
            right();prerequisiteRows();
            if(progressGroup+24<=46){section("다음 진행 관련 긴급퀘스트",Color.rgb(255,133,128));for(JSONObject q:quests)if(q.optInt("group")==progressGroup+24)keyRow(q);}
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
        @Override protected void onStop(){textEditing(false);if(battle!=null)battle.releaseTouch();if(builder!=null){builder.destroy();builder=null;}super.onStop();}
        private String shopSelection;
        private boolean shopAuto;
        void shop(String json) {
            if(java.util.Objects.equals(shopSelection,json))return;
            boolean entering=shopSelection==null&&json!=null;
            shopSelection=json;
            if(entering&&section==0&&!pinned){section=4;shopAuto=true;render();}
            else if(json==null&&shopAuto&&section==4){shopAuto=false;section=0;render();}
            if(builder!=null)builder.shopContext(json);
        }
        void startup(boolean ready){if(startupState.sample(ready))render();}
        private boolean showStartup(){
            boolean pending=startupState.waiting(saveSnapshot!=null);
            waiting.setVisibility(pending?android.view.View.VISIBLE:android.view.View.GONE);
            tabsBar.setVisibility(pending?android.view.View.GONE:android.view.View.VISIBLE);follow.setVisibility(pending?android.view.View.GONE:android.view.View.VISIBLE);
            if(!pending)return false;
            pane.setVisibility(android.view.View.GONE);filters.setVisibility(android.view.View.GONE);
            if(battle!=null){battle.releaseTouch();battle.setVisibility(android.view.View.GONE);}if(builder!=null)builder.setVisibility(android.view.View.GONE);
            boolean failed=saveSnapshot==null&&!readingSave&&saveError!=null&&!saveError.equals("세이브를 불러오는 중이에요.");
            waitingTitle.setText(failed?"세이브 확인 필요":saveSnapshot==null?"세이브 정보 확인 중":"게임 진입 대기");
            waitingMessage.setText(failed?"세이브 정보를 읽지 못했어요.\n게임에서 불러온 뒤 다시 확인해 주세요.":startupState.entered()?"저장 정보를 정리하고 있어요.":"상단에서 세이브를 불러오면\n하단 도감이 자동으로 표시됩니다.");
            waitingRetry.setVisibility(failed?android.view.View.VISIBLE:android.view.View.GONE);return true;
        }
        private void render() {
            if(content==null)return;
            if(section!=4&&textEditing&&builder!=null)builder.endTextInput();
            if(showStartup())return;
            for(int i=0;i<navigation.size();i++){
                boolean selected=(i==0&&section!=4&&section!=5)||(i==1&&section==5)||(i==2&&section==4);
                Button nav=navigation.get(i);nav.setSelected(selected);nav.setTextColor(DexWindow.navigationText());
                nav.setBackground(DexWindow.navigation(selected,i,density()));
            }
            follow.setText(pinned?"고정 해제":"자동 연동");
            root.getChildAt(0).setVisibility(android.view.View.VISIBLE);
            boolean showBattle = section==5 || (section==0 && !pinned && town==255 && live!=0 && battlePreferred);
            if(battle!=null){if(!showBattle)battle.releaseTouch();battle.setVisibility(showBattle?android.view.View.VISIBLE:android.view.View.GONE);}
            if(showBattle){
                pane.setVisibility(android.view.View.GONE);filters.setVisibility(android.view.View.GONE);filters.removeAllViews();

                if(builder!=null)builder.setVisibility(android.view.View.GONE);
                if(battle==null){battle=new DexBattlePanel(getContext());if(saveSnapshot!=null)battle.inventorySnapshot(saveSnapshot);root.addView(battle,new LinearLayout.LayoutParams(-1,0,1));}
                battle.hunting(town==255&&live>0);
                try{String w=fieldGuide==null?null:fieldGuide.weakness(index.get(live),saveSnapshot);battle.weakness(w);}catch(Exception ignored){}
                // (the quest's ground with its areas, as the quest page's map, behind the map's ①②③ tab)
                if(battle.stageQuest()!=live){DexMapView stage=null;JSONObject sq=index.get(live);
                    if(fieldGuide!=null&&sq!=null&&live>0)try{java.util.ArrayList<DexMapView.Mark> marks=new java.util.ArrayList<>();
                        String tracked=getContext().getSharedPreferences("mhxx-dex-farm",Context.MODE_PRIVATE).getString("items","[]");
                        if(DexFieldGuide.isPoints(sq))fieldGuide.pointMarks(sq,marks);else if(DexFieldGuide.isDelivery(sq))fieldGuide.gatherMarks(sq,tracked,marks,true);else fieldGuide.monsterMarks(sq,marks);
                        if(!marks.isEmpty())stage=DexMapView.create(getContext(),fieldGuide.questLocation(sq),marks);
                    }catch(Exception e){android.util.Log.w("MHXXDex","battle stage map",e);}
                    battle.stageMap(live,stage);}battle.setVisibility(android.view.View.VISIBLE);return;
            }
            if(section==4){
                pane.setVisibility(android.view.View.GONE);filters.setVisibility(android.view.View.GONE);
                if(builder==null){builder=new DexBuilder(getContext().createDisplayContext(getDisplay()),new DexBuilder.QuestOpener(){public void open(int id){Panel.this.open(id);}});builder.textFocus(new DexBuilder.TextFocus(){public void change(boolean editing){Panel.this.textEditing(editing);}});root.addView(builder,new LinearLayout.LayoutParams(-1,0,1));}
                builder.setVisibility(android.view.View.VISIBLE);if(saveSnapshot!=null)builder.inventorySnapshot(saveSnapshot);builder.fieldContext(live,false);builder.shopContext(shopSelection);return;
            }
            pane.setVisibility(android.view.View.VISIBLE);filters.setVisibility(android.view.View.VISIBLE);
            if(builder!=null)builder.setVisibility(android.view.View.GONE);
            left.removeAllViews();right.removeAllViews();rightScroll.setVisibility(android.view.View.GONE);content=left;filters.removeAllViews();
            scroll.post(new Runnable(){public void run(){scroll.scrollTo(0,0);rightScroll.scrollTo(0,0);}});
            if(error!=null){block("도감",error);return;}
            if(advice){adviceView();return;}
            if(section==1){progress();return;}
            if(section==0&&!pinned&&((town>=0&&town<=7)||live==0)){dashboard();return;}
            if(section==3){buildList();return;}
            if(section==2) {
                filters.addView(button(categories[category],new Runnable() { @Override public void run() { category=(category+1)%categories.length;page=0;render(); } }));
                filters.addView(button(stars==0?"전체 단계":(stars>=11?"G★"+(stars-10):"★"+stars),new Runnable() { @Override public void run() { stars=(stars+1)%15;page=0;render(); } }));
                filters.addView(button(keyOnly?"키퀘·긴급만":"전체 퀘스트",new Runnable(){public void run(){keyOnly=!keyOnly;page=0;render();}}));
                ArrayList<JSONObject> list=new ArrayList<>();
                for(JSONObject q:quests)if(q.optString("category").equals(categories[category])&&(stars==0||q.optInt("stars")==stars)&&(!keyOnly||!q.optString("kind").equals("normal")))list.add(q);
                int start=page*24;if(start>=list.size()){page=0;start=0;}
                for(int i=start;i<Math.min(start+24,list.size());i++){if(i==start+12)right();questLink(list.get(i));}
                if(list.isEmpty())block("퀘스트 목록","이 단계에는 표시할 퀘스트가 없어요.");
                LinearLayout nav=row();nav.addView(button("이전",new Runnable() { @Override public void run() { if(page>0)page--;render(); } }));nav.addView(text((page+1)+" / "+Math.max(1,(list.size()+23)/24)+"   ·   "+list.size()+"개",12,white));nav.addView(button("다음",new Runnable() { @Override public void run() { if((page+1)*24<list.size())page++;render(); } }));content.addView(nav);return;
            }
            JSONObject q=index.get(shown);
            if(q==null){block("사냥 준비",shown==0?"퀘스트를 수주하면 이곳에 목표와 지역 정보가 표시돼요.\n아래 목록에서 퀘스트를 직접 골라 고정할 수도 있어요.":"이 퀘스트는 현재 도감에 없어요.\n퀘스트 번호: "+shown);return;}
            // the title and its line kept small and tight, so the whole map fits on the screen below them
            TextView title=text(badge(q)+q.optString("title"),18,questColor(q));title.setTypeface(null,Typeface.BOLD);title.setPadding(dp(6),dp(2),dp(6),0);content.addView(title);
            TextView info=text(q.optString("category")+"  "+rank(q)+"  ·  "+q.optString("stage")+"  ·  "+q.optInt("minutes")+"분",11,gold);info.setPadding(dp(6),0,dp(6),0);content.addView(info);
            // left: the map (what the lower screen is for during a hunt), then the checks before going;
            // right: the goals, the map's summary, the failure conditions, the story, then the links
            String summary=null,extraSummary=null;
            if(fieldGuide!=null&&q.optInt("id")!=mapQuest){mapQuest=q.optInt("id");mapTracked=false;}
            if(fieldGuide!=null)try{
                // one map for the quest's kind: delivery items, a small monster's spawns, or a large monster's areas
                boolean delivery=DexFieldGuide.isDelivery(q);String tracked=getContext().getSharedPreferences("mhxx-dex-farm",Context.MODE_PRIVATE).getString("items","[]");
                java.util.ArrayList<DexMapView.Mark> marks=new java.util.ArrayList<>();
                // the map always shows; a failure reading its marks leaves it bare
                try{summary=DexFieldGuide.isPoints(q)?fieldGuide.pointMarks(q,marks):delivery?fieldGuide.gatherMarks(q,tracked,marks,true):fieldGuide.monsterMarks(q,marks);}
                catch(Exception e){marks.clear();android.util.Log.w("MHXXDex","quest map marks",e);}
                mapOnly(q,marks);
                // tracked materials found here: one small button for their gathering areas
                java.util.ArrayList<DexMapView.Mark> extra=new java.util.ArrayList<>();String extraHead=fieldGuide.gatherMarks(q,tracked,extra,false);
                if(extraHead!=null&&!extra.isEmpty()){
                    content.addView(button(mapTracked?"★ 추적 소재 채집 구역 닫기":"★ 추적 소재 채집 구역 보기",new Runnable(){public void run(){mapTracked=!mapTracked;render();}}),new LinearLayout.LayoutParams(-1,-2));
                    if(mapTracked){mapOnly(q,extra);extraSummary=extraHead;}
                }
            }catch(Exception e){android.util.Log.w("MHXXDex","quest map",e);}
            if(fieldGuide!=null)try{block("사냥 전 확인",fieldGuide.briefing(q,saveSnapshot,getContext().getSharedPreferences("mhxx-dex-farm",Context.MODE_PRIVATE).getString("items","[]")));}catch(Exception e){android.util.Log.w("MHXXDex","quest briefing",e);}
            right();
            block("메인 목표",q.optString("goal"));
            String sub=q.optString("sub");if(!sub.equals("없음")&&!sub.equals("-"))block("서브 목표",sub);
            questPrerequisites(q);
            block("지도 요약",summary!=null?summary:fieldGuide==null?null:"이 퀘스트는 구역 자료가 없어 지도만 보여요.");block("추적 소재 채집 구역",extraSummary);
            block("실패 조건",q.optString("failure"));block("의뢰인 · "+q.optString("client"),q.optString("description"));
            if(q.optInt("saveIndex",-1)>0&&saveSnapshot!=null)block("세이브 완료 기록",checked(q)?"완료한 퀘스트":"최근 저장에서는 미완료 · 실제 출현 여부와는 별개예요.");
            content.addView(button("몬스터 출현·이동 / 지역 채집 보기",new Runnable(){public void run(){section=4;render();builder.fieldContext(q.optInt("id"),true);}}),new LinearLayout.LayoutParams(-1,-2));
            if(q.optString("kind").equals("key") || q.optString("kind").equals("urgent"))content.addView(button("이 단계의 키퀘 진행 보기",new Runnable(){public void run(){int g=q.optInt("group");progressGroup=g<=23?g:g-23;section=1;render();}}),new LinearLayout.LayoutParams(-1,-2));
        }
    }
}
