package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.ScrollView;
import org.json.JSONArray;
import org.json.JSONObject;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.Iterator;
import java.util.Map;

/** Left: six saved item shortcuts. Right: the game's three native art gauges. No map. */
final class DexBattlePanel extends LinearLayout {
    private static native String nativeItems();
    private static native boolean nativeSelect(int itemId);
    private static native void nativeAction(int action);
    private static native boolean nativeMix(int recipe);
    private static native boolean nativeGesture(int n);
    private String known;          // (the recipes the game's combination list shows: the runtime's hex, kept in prefs)
    private int lastMix;           // (the combination asked for: its outcome told once)
    private static native int[] nativeHorn();
    private DexHornView horn;
    private DexMovesView moves;  // (a Prowler: its support moves where a hunter has the Hunter Arts)
    // Favourite actions, stored as -n: the buttons the game's own tips give for them (MHXX JP 1.5.1, default controls)
    static final String[] ACTIONS={"","킥","웅크리기","카메라 뒤로","채팅"};
    private DexWeaknessView weakness;
    // the quest's whole hunting ground with its areas (①start ②roaming ③rest, as the quest page's map) over the map's
    // place, opened and closed by a small tab at its corner - a touch on the map itself still switches the game's map
    private android.widget.FrameLayout stageBox;
    private TextView stageTab;
    private int stageQuest=-1;
    private DexArtsView artsNow;  // (outside a quest: the Hunter Arts equipped now, where the quest's are)
    private String[] artNames;
    private int[] artIds = new int[0];
    private boolean loadingArts;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final SharedPreferences prefs;
    // the places: 0-2 the left's first column top to bottom, 3-4 the lower right, 5-6 and 10-11 a Prowler's where the
    // Hunter Arts are (2x2), 7-9 the left's second column (kept so: favourites saved before keep their places)
    private final int[] favorites = new int[12];
    private final DexItemButton[] buttons = new DexItemButton[12];
    private static boolean prowlerOnly(int slot){return slot==5||slot==6||slot==10||slot==11;}
    private static native void nativeColumns(float[] x);
    private final float[] columns = new float[5];
    private final TextView[] artLabels = new TextView[3];
    private boolean hunting,prowler;
    private int artMask;
    private final DexBattleView arts;
    private final TextView hint;
    private final Map<Integer,Integer> pouch = new HashMap<>();
    private final Map<Integer,Integer> savedPouch = new HashMap<>();
    private final Map<Integer,Integer> nowPouch = new HashMap<>();  // (outside a quest: the pouch read from the game now)
    private String[] names;
    private boolean live, maySelect, editing, attached, loadingNames, liveNames, stopped;
    private int selected, lastResult;
    private View picker;
    private FrameLayout leftBody;
    private LinearLayout canvas;
    private LinearLayout grid;
    private final Runnable tick = new Runnable(){public void run(){
        if(!attached)return;
        if(isShown())refresh();
        ui.postDelayed(this,250);
    }};
    private int dp(float value){return (int)(value*getResources().getDisplayMetrics().density+.5f);}
    private TextView label(String text,int size,int color){TextView t=new TextView(getContext());t.setText(text);t.setTextSize(size);t.setTextColor(color);t.setPadding(dp(6),dp(4),dp(6),dp(4));return t;}
    private GradientDrawable shape(boolean active){GradientDrawable d=new GradientDrawable();d.setColor(active?0xff303a3f:0xff1d2830);d.setCornerRadius(dp(6));d.setStroke(dp(1),active?0xfff0c668:0xff40505a);return d;}
    // the picker's buttons drawn as the game's own windows (its combination list's): dark brown, a gold line inside a
    // dark rim, white bold text; pressed a lighter brown
    private Button button(String text){Button b=new Button(getContext());b.setText(text);b.setAllCaps(false);b.setTextColor(0xffffffff);b.setTextSize(13);b.setTypeface(null,Typeface.BOLD);b.setFocusable(false);b.setMinimumHeight(0);b.setMinHeight(0);b.setPadding(dp(6),dp(2),dp(6),dp(2));
        b.setShadowLayer(0,0,0,0);b.setStateListAnimator(null);
        android.graphics.drawable.StateListDrawable st=new android.graphics.drawable.StateListDrawable();
        st.addState(new int[]{android.R.attr.state_pressed},gameWindow(0xff7a5a1c));st.addState(new int[]{},gameWindow(0xff3a2414));b.setBackground(st);return b;}
    private android.graphics.drawable.Drawable gameWindow(int fill){
        GradientDrawable rim=new GradientDrawable();rim.setColor(0xff1b120a);
        GradientDrawable body=new GradientDrawable();body.setColor(fill);body.setStroke(Math.max(1,dp(1.2f)),0xffc9a44a);
        android.graphics.drawable.Drawable[] parts=new android.graphics.drawable.Drawable[6];parts[0]=rim;parts[1]=body;
        for(int k=0;k<4;k++){GradientDrawable stud=new GradientDrawable();stud.setColor(0xffc9a44a);parts[2+k]=stud;}
        android.graphics.drawable.LayerDrawable l=new android.graphics.drawable.LayerDrawable(parts);
        int in=dp(2),sz=dp(5);l.setLayerInset(1,in,in,in,in);
        for(int k=0;k<4;k++){l.setLayerSize(2+k,sz,sz);l.setLayerGravity(2+k,(k%2==0?Gravity.LEFT:Gravity.RIGHT)|(k<2?Gravity.TOP:Gravity.BOTTOM));l.setLayerInset(2+k,dp(0.5f),dp(0.5f),dp(0.5f),dp(0.5f));}
        return l;}
    // a section's heading in the picker, as the game's: gold text on a dark red band
    private TextView heading(String text){TextView t=label(text,13,0xfff0c668);t.setTypeface(null,Typeface.BOLD);t.setPadding(dp(10),dp(5),dp(10),dp(5));
        GradientDrawable d=new GradientDrawable();d.setColor(0xff5a2418);d.setStroke(Math.max(1,dp(1)),0xffc9a44a);t.setBackground(d);return t;}
    // the 3DS touch screen's look: tabs teal with a light rim, panels on a wooden board
    private GradientDrawable tab(){GradientDrawable d=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{0xff4f9aa6,0xff21606b});d.setCornerRadius(dp(3));d.setStroke(dp(1),0xffbfe6ea);return d;}
    private GradientDrawable board(){GradientDrawable d=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{0xffc49a5e,0xffa77a42});d.setCornerRadius(dp(4));d.setStroke(dp(2),0xff6e4c26);return d;}
    // an empty Hunter Art plate as on the 3DS: parchment in a dark frame under a black band with an empty gauge
    private android.graphics.drawable.Drawable artPlate(){
        GradientDrawable body=new GradientDrawable();body.setColor(0xffece6cc);body.setCornerRadius(dp(2));body.setStroke(dp(2),0xff4a3a22);
        GradientDrawable band=new GradientDrawable();band.setColor(0xff151515);
        GradientDrawable gauge=new GradientDrawable();gauge.setColor(0xff6e6e6e);
        android.graphics.drawable.LayerDrawable l=new android.graphics.drawable.LayerDrawable(new android.graphics.drawable.Drawable[]{body,band,gauge});
        l.setLayerInset(1,dp(2),dp(2),dp(2),0);l.setLayerHeight(1,dp(10));l.setLayerInset(2,dp(10),dp(4),dp(10),0);l.setLayerHeight(2,dp(5));
        return l;
    }
    private TextView plate(String text){TextView t=label(text,11,0xffffffff);t.setTypeface(null,Typeface.BOLD);t.setGravity(Gravity.CENTER);t.setPadding(dp(8),dp(1),dp(8),dp(1));
        GradientDrawable d=new GradientDrawable();d.setColor(0xff151515);d.setCornerRadius(dp(2));d.setStroke(dp(1),0xffb79a5c);t.setBackground(d);return t;}
    // The lower screen as the 3DS one: the game's own HUD pieces drawn by the runtime over the whole panel (bottom_hud.c:
    // the map in the middle, the Hunter Arts down the right, the target camera and the item bar below), and on the left
    // column's two upper cells this panel's two favourite items, placed on the same grid (x 0..320, y 24..238 of 3DS).
    DexBattlePanel(Context context){
        super(context);setOrientation(HORIZONTAL);setBaselineAligned(false);
        prefs=context.getSharedPreferences("mhxx-battle-shortcuts",Context.MODE_PRIVATE);
        loadFavorites(prefs.getString(favKey(),"[]"));if(usable==null)loadUsable();
        leftBody=new FrameLayout(context){
            @Override protected void onLayout(boolean changed,int l,int t,int r,int b){
                int w=r-l,h=b-t;
                // the grid (3DS pixels, x 0..320 and y 24..238 over the panel): a favourite an icon wide (40), the left
                // two of them, the right two (the Hunter Arts over two rows, two favourites below), the middle the rest -
                // the map, the horn and the weakness all as wide; the runtime's panels (the map x1..x2, the Hunter Arts
                // x2..x4) told the same columns
                float ux=w/320f,uy=h/214f,sx=40f;
                float[] x={2f,2f+2*sx,319f-2*sx,319f-sx,319f};
                if(x[1]<x[2]&&!java.util.Arrays.equals(x,columns)){System.arraycopy(x,0,columns,0,5);try{nativeColumns(x);}catch(UnsatisfiedLinkError ignored){}}
                for(int i=0;i<getChildCount();i++){View c=getChildAt(i);
                    if(c==picker){c.layout(0,0,w,h);continue;}
                    if(c==arts){c.layout(0,0,w,h);continue;}
                    if(c==horn){place(c,x[1],26f,x[2],168f,ux,uy);continue;}  // (the horn's songs: over the map, the weakness still under it)
                    if(c==moves){place(c,x[2],26f,x[4],168f,ux,uy);continue;}  // (a Prowler's moves where the Hunter Arts are)
                    if(c==weakness){place(c,x[1],168f,x[2],237f,ux,uy);continue;}
                    if(c==artsNow){place(c,x[2],26f,x[4],168f,ux,uy);continue;}
                    if(c==stageBox){place(c,x[1],26f,x[2],168f,ux,uy);continue;}
                    if(c==stageTab){int tr=(int)(x[2]*ux)-dp(7),tt=(int)((168f-24f)*uy)+dp(7);c.layout(tr-c.getMeasuredWidth(),tt,tr,tt+c.getMeasuredHeight());continue;}  // (the weakness window's top right corner, just under the map: the horn's rows are not covered)
                    int slot=-1;for(int k=0;k<buttons.length;k++)if(c==buttons[k])slot=k;
                    if(slot<0)continue;
                    if(slot<3||slot>=7){int row=slot<3?slot:slot-7;float lx=slot<3?x[0]:x[0]+sx;place(c,lx,26f+71f*row,lx+sx,row==2?237f:97f+71f*row,ux,uy);}
                    else if(slot<5)place(c,x[slot-1],168f,x[slot],237f,ux,uy);
                    else{int k=slot<7?slot-5:slot-8;place(c,x[2+k%2],26f+71f*(k/2),x[3+k%2],97f+71f*(k/2),ux,uy);}  // (a Prowler: four more where the Hunter Arts are)
                }
            }
            @Override protected void onMeasure(int ws,int hs){
                int w=MeasureSpec.getSize(ws),h=MeasureSpec.getSize(hs);
                for(int i=0;i<getChildCount();i++){View c=getChildAt(i);if(c==stageTab){c.measure(MeasureSpec.makeMeasureSpec(w,MeasureSpec.AT_MOST),MeasureSpec.makeMeasureSpec(h,MeasureSpec.AT_MOST));continue;}
                    c.measure(MeasureSpec.makeMeasureSpec(w,MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(h,MeasureSpec.EXACTLY));}
                setMeasuredDimension(w,h);
            }
        };
        addView(leftBody,new LayoutParams(-1,-1));
        arts=new DexBattleView(context);leftBody.addView(arts);
        for(int i=0;i<buttons.length;i++){
            final int slot=i;DexItemButton b=new DexItemButton(context);buttons[slot]=b;leftBody.addView(b);
            b.setOnClickListener(new View.OnClickListener(){public void onClick(View v){if(favorites[slot]==0)choose(slot);else select(slot);}});
            b.setOnLongClickListener(new View.OnLongClickListener(){public boolean onLongClick(View v){choose(slot);return true;}});
        }
        weakness=new DexWeaknessView(context);leftBody.addView(weakness);
        artsNow=new DexArtsView(context);artsNow.setVisibility(GONE);leftBody.addView(artsNow);
        horn=new DexHornView(context);horn.setVisibility(GONE);leftBody.addView(horn);  // over the map while a horn is ours
        stageBox=new android.widget.FrameLayout(context);stageBox.setBackground(DexWindow.drawable(DexWindow.PANEL,getResources().getDisplayMetrics().density));
        stageBox.setPadding(dp(3),dp(3),dp(3),dp(3));stageBox.setVisibility(GONE);leftBody.addView(stageBox);
        stageBox.setOnClickListener(new View.OnClickListener(){public void onClick(View v){stageBox.setVisibility(GONE);paintTab();}});
        stageTab=label("①②③",10,0xfff0c668);stageTab.setTypeface(null,Typeface.BOLD);stageTab.setPadding(dp(6),dp(1),dp(6),dp(1));stageTab.setVisibility(GONE);leftBody.addView(stageTab);
        stageTab.setOnClickListener(new View.OnClickListener(){public void onClick(View v){stageBox.setVisibility(stageBox.getVisibility()==VISIBLE?GONE:VISIBLE);paintTab();}});
        moves=new DexMovesView(context,new DexMovesView.Pick(){public void pick(int move){
            if(!maySelect){hint.setText("동작이 끝난 뒤 선택해 줘");return;}
            if(selected==move){try{nativeAction(5);}catch(UnsatisfiedLinkError ignored){}return;}  // (in hand: used now; else the runtime uses it once turned to)
            try{if(nativeSelect(move))lastResult=1;}catch(UnsatisfiedLinkError ignored){}
        }});moves.setVisibility(GONE);leftBody.addView(moves);
        grid=new LinearLayout(context);canvas=new LinearLayout(context);
        hint=label("",10,0xff2b1e10);  // (not shown: the panels say what they can)
        paint();loadCachedNames();loadNames(0);
        DexProwlerMoves.load(context,new Runnable(){public void run(){ui.post(new Runnable(){public void run(){for(DexItemButton b:buttons)if(b!=null)b.item(0,"",-1,false,false);paint();}});}});
        DexMixRecipes.load(new Runnable(){public void run(){ui.post(new Runnable(){public void run(){for(DexItemButton b:buttons)if(b!=null)b.item(0,"",-1,false,false);paint();}});}});
    }
    // a child over the grid's x0..x1, y0..y1 (3DS pixels), a little in from its edges
    // (measured again at its own size first: what it holds - the ground map in its window - fits the cell, not the panel)
    private void place(View c,float x0,float y0,float x1,float y1,float ux,float uy){int l=(int)(x0*ux)+dp(2),t=(int)((y0-24f)*uy)+dp(2),r=(int)(x1*ux)-dp(2),b=(int)((y1-24f)*uy)-dp(2);
        c.measure(MeasureSpec.makeMeasureSpec(Math.max(0,r-l),MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(Math.max(0,b-t),MeasureSpec.EXACTLY));c.layout(l,t,r,b);}
    // The favourites, a hunter's and a Prowler's each their own (prefs "items" / "items_prowler"), and three presets
    // of each to save and load (favKey()+"_preset"+n).
    private static boolean[] usable;  // (table\itemData +12: the item can be used from the pouch)
    private static void loadUsable(){new Thread(new Runnable(){public void run(){
        try{byte[] d=DexText.member(DexText.read(MHGUActivity.nativeDexTextPath(18,false)),"table\\itemData");int n=DexText.u32(d,4);
            boolean[] u=new boolean[Math.max(0,n)];for(int i=0;i<n&&8+44L*(i+1)<=d.length;i++)u[i]=d[8+44*i+12]!=0;usable=u;}catch(Exception|UnsatisfiedLinkError ignored){}
    }},"MHXX-usable-items").start();}
    private String favKey(){return prowler?"items_prowler":"items";}
    private String favString(){JSONArray saved=new JSONArray();for(int favorite:favorites)saved.put(favorite);return saved.toString();}
    private void saveFavorites(){prefs.edit().putString(favKey(),favString()).apply();}
    private void loadFavorites(String json){
        try{JSONArray a=new JSONArray(json);for(int i=0;i<favorites.length;i++){int id=a.optInt(i);favorites[i]=(id>0&&id<=4095)||DexProwlerMoves.is(id)||DexMixRecipes.is(id)||DexGestures.is(id)||(id<0&&-id<ACTIONS.length)?id:0;}}catch(Exception ignored){}
    }
    // Hunter <-> Prowler: the tiles turn over one after another (a card flipped on its edge) to the other's, the
    // Prowler's four over the Hunter Arts rising in after them, the arts fading - rather than the one replacing the other.
    private void switchMode(final boolean pr){
        saveFavorites();
        final View[] tiles=buttons;
        for(int i=0;i<tiles.length;i++){final View b=tiles[i];if(b==null||b.getVisibility()!=VISIBLE)continue;b.animate().cancel();
            b.animate().scaleX(0f).alpha(.6f).setStartDelay(i*25L).setDuration(110).start();}
        if(arts!=null){arts.animate().cancel();arts.animate().alpha(0f).setDuration(140).start();}
        ui.postDelayed(new Runnable(){public void run(){
            prowler=pr;loadFavorites(prefs.getString(favKey(),"[]"));paint();requestLayout();
            for(int i=0;i<tiles.length;i++){View b=tiles[i];if(b==null)continue;b.animate().cancel();
                if(prowlerOnly(i)){b.setScaleX(.6f);b.setScaleY(.6f);b.setAlpha(0f);b.animate().scaleX(1f).scaleY(1f).alpha(1f).setStartDelay(60+(i<7?i-5:i-8)*45L).setDuration(180).setInterpolator(new android.view.animation.OvershootInterpolator(1.4f)).start();}
                else{b.setScaleX(0f);b.animate().scaleX(1f).alpha(1f).setStartDelay(i*25L).setDuration(130).start();}}
            if(arts!=null)arts.animate().alpha(1f).setDuration(200).start();
        }},110+25L*5);
    }
    void hunting(boolean value){hunting=value;if(!value&&stageBox!=null&&stageBox.getVisibility()==VISIBLE){stageBox.setVisibility(GONE);paintTab();}paint();}
    void weakness(String text){if(weakness!=null)weakness.set(text);}
    int stageQuest(){return stageQuest;}
    /** The quest's ground with its areas marked (null: none for this quest); the tab shows while there is one. */
    void stageMap(int quest,DexMapView map){
        stageQuest=quest;if(stageBox==null)return;stageBox.removeAllViews();
        if(map!=null)stageBox.addView(map,new android.widget.FrameLayout.LayoutParams(-1,-1));
        else stageBox.setVisibility(GONE);
        stageTab.setVisibility(map!=null?VISIBLE:GONE);paintTab();
    }
    private void paintTab(){if(stageTab!=null)stageTab.setBackground(DexWindow.button(stageBox.getVisibility()==VISIBLE,getResources().getDisplayMetrics().density));}
    void inventorySnapshot(JSONObject snapshot){
        savedPouch.clear();JSONObject items=snapshot.optJSONObject("pouchItems");if(items==null)return;
        for(Iterator<String> it=items.keys();it.hasNext();){String key=it.next();try{savedPouch.put(Integer.parseInt(key),items.optInt(key));}catch(NumberFormatException ignored){}}
    }
    private void dismissPicker(){if(picker!=null){leftBody.removeView(picker);picker=null;}}
    void releaseTouch(){arts.releaseTouch();dismissPicker();}
    @Override protected void onAttachedToWindow(){super.onAttachedToWindow();attached=true;stopped=false;ui.post(tick);}
    @Override protected void onDetachedFromWindow(){attached=false;stopped=true;ui.removeCallbacksAndMessages(null);releaseTouch();super.onDetachedFromWindow();}
    @Override protected void onVisibilityChanged(View changed,int visibility){super.onVisibilityChanged(changed,visibility);if(visibility!=VISIBLE&&arts!=null)releaseTouch();else if(visibility==VISIBLE&&arts!=null&&!liveNames)loadNames(0);}
    private String itemName(int id){if(DexProwlerMoves.is(id))return DexProwlerMoves.name(id);if(DexMixRecipes.is(id))return itemName(DexMixRecipes.result(id-DexMixRecipes.BASE));if(DexGestures.is(id))return DexGestures.name(id);if(id<0)return -id<ACTIONS.length?ACTIONS[-id]:"행동";int p=2*id;return names!=null&&p<names.length&&names[p]!=null&&!names[p].isEmpty()?names[p]:"아이템 #"+id;}
    private void loadCachedNames(){new Thread(new Runnable(){public void run(){
        try{
            java.io.File home=getContext().getExternalFilesDir(null);if(home==null)return;
            JSONObject data=new JSONObject(new String(DexText.read(new java.io.File(home,"dex_equipment.json").getPath()),"UTF-8"));
            JSONArray items=data.getJSONArray("items");final String[] cached=new String[8192];
            for(int i=0;i<items.length();i++){JSONObject item=items.getJSONObject(i);int id=item.getInt("id");if(id>0&&id<4096)cached[2*id]=item.optString("name");}
            ui.post(new Runnable(){public void run(){if(!liveNames&&!stopped){names=cached;paint();}}});
        }catch(Exception ignored){}
    }},"MHXX-shortcut-cache").start();}
    private void loadNames(final int attempt){
        if(loadingNames||liveNames||stopped)return;loadingNames=true;
        new Thread(new Runnable(){public void run(){
            try{
                Map<Integer,String> font=DexText.fontMap(DexText.read(MHGUActivity.nativeDexTextPath(18,false)));
                final String[] loaded=DexText.names(MHGUActivity.nativeDexTextPath(15,false),MHGUActivity.nativeDexTextPath(15,true),font);
                ui.post(new Runnable(){public void run(){loadingNames=false;if(!stopped){names=loaded;liveNames=true;paint();}}});
            }catch(final Exception|UnsatisfiedLinkError error){
                ui.post(new Runnable(){public void run(){loadingNames=false;if(!stopped&&attempt<60)ui.postDelayed(new Runnable(){public void run(){loadNames(attempt+1);}},1000);else if(!stopped)android.util.Log.w("MHXXDex","shortcut names: "+error.getMessage());}});
            }
        }},"MHXX-shortcut-names").start();
    }
    // The Hunter Arts' names (resident.arc's table\\hunterArtsData_jpn, the patch's as the game shows them: an art's
    // name the 4 * its number'th string)
    private void loadArtNames(){
        if(loadingArts)return;loadingArts=true;
        new Thread(new Runnable(){public void run(){
            String[] n=null;
            try{byte[] eff=DexText.read(MHGUActivity.nativeDexTextPath(18,false)),orig=DexText.read(MHGUActivity.nativeDexTextPath(18,true));
                n=DexText.names(DexText.member(eff,"table\\hunterArtsData_jpn"),DexText.member(orig,"table\\hunterArtsData_jpn"),DexText.fontMap(eff));
            }catch(Exception|UnsatisfiedLinkError e){android.util.Log.w("MHXXDex","art names: "+e.getMessage());}
            final String[] loaded=n;
            ui.post(new Runnable(){public void run(){if(loaded!=null)artNames=loaded;else ui.postDelayed(new Runnable(){public void run(){loadingArts=false;}},5000);showArts();}});
        }},"MHXX-art-names").start();
    }
    private void showArts(){
        if(artsNow==null)return;
        String[] n=new String[artNames==null?0:artIds.length];
        for(int i=0;i<n.length;i++)n[i]=4*artIds[i]<artNames.length?artNames[4*artIds[i]]:"";
        artsNow.set(n);int v=!live&&!prowler&&artsNow.any()?VISIBLE:GONE;if(artsNow.getVisibility()!=v)artsNow.setVisibility(v);
    }
    private void refresh(){
        try{JSONObject s=new JSONObject(nativeItems());live=s.optBoolean("live");maySelect=s.optBoolean("maySelect");artMask=s.optInt("arts");selected=s.optInt("selected");pouch.clear();
            JSONArray a=s.optJSONArray("items");ArrayList<Integer> order=new ArrayList<>();
            if(a!=null)for(int i=0;i<a.length();i++){JSONArray x=a.getJSONArray(i);int id=x.optInt(0);if(!pouch.containsKey(id))order.add(id);pouch.put(id,pouch.getOrDefault(id,0)+x.optInt(1));}
            JSONArray pn=s.optJSONArray("pouchNow");if(pn!=null){nowPouch.clear();for(int i=0;i<pn.length();i++){JSONArray x=pn.getJSONArray(i);nowPouch.put(x.optInt(0),nowPouch.getOrDefault(x.optInt(0),0)+x.optInt(1));}}
            {boolean p=live&&s.optBoolean("prowler");int[] m;
             if(p){m=new int[order.size()];for(int i=0;i<m.length;i++)m[i]=order.get(i);}
             else if(!live&&prowler){m=cachedMoves();}  // (outside a quest: the moves the Prowler had last)
             else m=new int[0];
             moves.update(m,p?selected:0);if(moves.getVisibility()!=GONE)moves.setVisibility(GONE);}  // (a Prowler: favourites where the Arts are)
            boolean pr=s.optBoolean("prowler");
            if(!live&&s.has("prowlerNow")){pr=s.optBoolean("prowlerNow");  // (outside a quest: the mode as the game has it now)
                if(pr!=prowler)switchMode(pr);
                JSONArray mv=s.optJSONArray("movesNow");if(pr&&mv!=null&&mv.length()>0&&!mv.toString().equals(prefs.getString("moves","")))prefs.edit().putString("moves",mv.toString()).apply();}
            if(live&&pr!=prowler)switchMode(pr);
            {JSONArray an=live||prowler?null:s.optJSONArray("artsNow");ArrayList<Integer> ids=new ArrayList<>();
             if(an!=null)for(int i=0;i<an.length();i++){int id=an.optInt(i);if(id>0)ids.add(id);}
             artIds=new int[ids.size()];for(int i=0;i<artIds.length;i++)artIds[i]=ids.get(i);
             if(artIds.length>0&&artNames==null)loadArtNames();
             showArts();}
            if(live&&prowler&&!pouch.isEmpty()){JSONArray m=new JSONArray();for(int id:pouch.keySet())m.put(id);String v=m.toString();if(!v.equals(prefs.getString("moves","")))prefs.edit().putString("moves",v).apply();}
            String k=s.optString("known",null);if(k!=null&&!k.isEmpty()){known=k;if(!k.equals(prefs.getString("mixKnown","")))prefs.edit().putString("mixKnown",k).apply();}
            int mix=s.optInt("mix");
            if(lastMix==1&&mix>=2){lastMix=0;String m=mix==2?itemName(s.optInt("mixItem"))+" "+s.optInt("mixCount")+"개 조합 성공":mix==3?"조합 실패":mix==4?"지금은 조합할 수 없어요":"재료가 모자라요";
                android.widget.Toast.makeText(getContext(),m,android.widget.Toast.LENGTH_SHORT).show();}
            int result=s.optInt("result");
            if(result!=lastResult){lastResult=result;if(result==3)hint.setText("지금은 선택할 수 없는 아이템이에요");else if(result==4)hint.setText("동작이 끝난 뒤 선택해 줘");}
            paint();
        }catch(Exception|UnsatisfiedLinkError ignored){live=false;paint();}
        try{int v=horn.update(nativeHorn())?VISIBLE:GONE;if(horn.getVisibility()!=v)horn.setVisibility(v);}catch(UnsatisfiedLinkError ignored){}
    }
    private void paint(){
        for(int i=0;i<artLabels.length;i++)if(artLabels[i]!=null){boolean visible=(artMask&(1<<i))!=0;
            // (no numbers, no "수기" boxes: only the game's own Hunter Arts, drawn by the runtime, while there are some)
            artLabels[i].setText("");artLabels[i].setBackground(null);
        }
        for(int i=0;i<buttons.length;i++)if(buttons[i]!=null){int v=prowler||!prowlerOnly(i)?VISIBLE:GONE;if(buttons[i].getVisibility()!=v)buttons[i].setVisibility(v);}
        for(int i=0;i<buttons.length;i++)if(buttons[i]!=null&&DexGestures.is(favorites[i])){buttons[i].item(favorites[i],itemName(favorites[i]),-1,false,true);}
        else if(buttons[i]!=null&&favorites[i]<0){buttons[i].item(favorites[i],itemName(favorites[i]),-1,false,true);}
        else if(buttons[i]!=null&&DexMixRecipes.is(favorites[i])){int n=favorites[i]-DexMixRecipes.BASE,count=mixable(n);
            buttons[i].item(favorites[i],itemName(favorites[i]),live?count:-1,false,live&&count>0);}
        else if(buttons[i]!=null){int id=favorites[i],count=pouch.getOrDefault(id,0);boolean active=live&&id!=0&&selected==id;
            buttons[i].item(id,id==0?"":itemName(id),live&&!DexProwlerMoves.is(id)?count:-1,active,live&&count>0);}
        if(hint!=null){if(editing)hint.setText("버튼을 눌러 변경·해제");else if(!live)hint.setText("퀘스트에서 아이템 선택 가능");else if(lastResult!=3&&lastResult!=4)hint.setText(maySelect?"터치로 선택 · 길게 눌러 변경":"지금은 아이템을 선택할 수 없어요");}
    }
    private void select(int slot){
        if(favorites[slot]<0){try{nativeAction(-favorites[slot]);}catch(UnsatisfiedLinkError ignored){}return;}
        if(DexGestures.is(favorites[slot])){boolean ok=false;try{ok=nativeGesture(favorites[slot]-DexGestures.BASE);}catch(UnsatisfiedLinkError ignored){}
            if(!ok)android.widget.Toast.makeText(getContext(),"지금은 액션을 할 수 없어요",android.widget.Toast.LENGTH_SHORT).show();return;}
        if(!live){hint.setText("퀘스트에서 아이템을 선택할 수 있어요");return;}
        if(DexMixRecipes.is(favorites[slot])){int n=favorites[slot]-DexMixRecipes.BASE;
            String m=mixable(n)<=0?"재료가 모자라요":!maySelect?"동작이 끝난 뒤 조합해 줘":null;
            if(m==null)try{if(nativeMix(n)){lastMix=1;return;}m="지금은 조합할 수 없어요";}catch(UnsatisfiedLinkError e){m="지금은 조합할 수 없어요";}
            android.widget.Toast.makeText(getContext(),m,android.widget.Toast.LENGTH_SHORT).show();return;}
        if(pouch.getOrDefault(favorites[slot],0)<=0){hint.setText(DexProwlerMoves.is(favorites[slot])?"장착하지 않은 서포트 행동이에요":"주머니에 없는 아이템이에요");return;}
        if(!maySelect){hint.setText("동작이 끝난 뒤 선택해 줘");return;}
        // (already in hand: used now; else selected, and the runtime presses Y itself once the bar has turned to it -
        // hle/itembar.c use_when_turned: Y while it turns is dropped by the game, one touch came to need two)
        if(selected==favorites[slot]){try{nativeAction(5);}catch(UnsatisfiedLinkError ignored){}return;}
        try{if(nativeSelect(favorites[slot])){lastResult=1;hint.setText("선택 중…");}else hint.setText("현재 주머니를 다시 확인하는 중이에요");}catch(UnsatisfiedLinkError ignored){}
    }
    private int[] cachedMoves(){try{JSONArray a=new JSONArray(prefs.getString("moves","[]"));int[] m=new int[a.length()];for(int i=0;i<m.length;i++)m[i]=a.optInt(i);return m;}catch(Exception e){return new int[0];}}
    // how many times the pouch has a recipe's materials (both of one item: two a time)
    private int mixable(int n){int x=DexMixRecipes.first(n),y=DexMixRecipes.second(n),a=pouch.getOrDefault(x,0),b=pouch.getOrDefault(y,0);return x==0?0:x==y?a/2:Math.min(a,b);}
    // the combination picker, as the game's own combination list
    private void chooseMix(final int slot,final Map<Integer,Integer> source){
        dismissPicker();
        String k=known!=null?known:prefs.getString("mixKnown","");
        DexMixListView v=new DexMixListView(getContext(),new DexMixListView.Host(){
            public String name(int item){return itemName(item);}
            public void pick(int recipe){favorites[slot]=DexMixRecipes.BASE+recipe;saveFavorites();dismissPicker();paint();}
            public void close(){dismissPicker();}
        },source,k,favorites[slot]);
        picker=v;leftBody.addView(picker,new FrameLayout.LayoutParams(-1,-1));
    }
    private void chooseGesture(final int slot){
        dismissPicker();
        DexGestureListView v=new DexGestureListView(getContext(),new DexGestureListView.Host(){
            public void pick(int gesture){favorites[slot]=gesture;saveFavorites();dismissPicker();paint();}
            public void close(){dismissPicker();}
        },favorites[slot]);
        picker=v;leftBody.addView(picker,new FrameLayout.LayoutParams(-1,-1));
    }
    // As the 3DS panel: a touch uses it - once the game has it in hand (the selection took: never another item used),
    // the use button (Y) pressed; given up after about half a second
    private void choose(final int slot){
        releaseTouch();if(usable==null)loadUsable();
        final Map<Integer,Integer> source=new HashMap<>(live?pouch:!nowPouch.isEmpty()?nowPouch:savedPouch);
        if(!live){int[] m=cachedMoves();for(int id:m)if(DexProwlerMoves.is(id))source.put(id,1);}
        // what the 3DS game lets go on its touch panel: a hunter's items that can be used (itemData +12), a Prowler's
        // support moves
        final ArrayList<Integer> ids=new ArrayList<>();
        for(int id:source.keySet())if(prowler?DexProwlerMoves.is(id):!DexProwlerMoves.is(id)&&(usable==null||(id>0&&id<usable.length&&usable[id])))ids.add(id);
        if(prowler){Collections.sort(ids,new Comparator<Integer>(){public int compare(Integer a,Integer b){return itemName(a).compareTo(itemName(b));}});
            // then every other support move the game has (the equipped ones, first, have their mark)
            if(DexProwlerMoves.ready()){ArrayList<Integer> rest=new ArrayList<>();for(int id=DexProwlerMoves.BASE+1;id<DexProwlerMoves.BASE+256;id++){String nm=DexProwlerMoves.name(id);if(!source.containsKey(id)&&!nm.startsWith("서포트 행동 ")&&!nm.isEmpty()&&!nm.startsWith("－"))rest.add(id);}
                Collections.sort(rest,new Comparator<Integer>(){public int compare(Integer a,Integer b){return itemName(a).compareTo(itemName(b));}});ids.addAll(rest);}}
        else{Collections.sort(ids);  // (a hunter: the pouch's usable items first, then every other usable item, in the game's order)
            if(usable!=null)for(int id=1;id<usable.length;id++)if(usable[id]&&!source.containsKey(id)&&!itemName(id).startsWith("아이템 #")&&!itemName(id).startsWith("－"))ids.add(id);}
        ScrollView list=new ScrollView(getContext());LinearLayout rows=new LinearLayout(getContext());rows.setOrientation(VERTICAL);list.addView(rows);
        TextView caption=heading(live||!nowPouch.isEmpty()?"주머니에서 등록":"최근 저장한 주머니에서 등록");rows.addView(caption);
        Button close=button("닫기");close.setOnClickListener(new View.OnClickListener(){public void onClick(View v){dismissPicker();}});rows.addView(close,new LayoutParams(-1,dp(38)));
        {TextView h=heading((prowler?"냥타":"헌터")+" 프리셋");LayoutParams hp=new LayoutParams(-1,-2);hp.topMargin=dp(8);rows.addView(h,hp);}
        // the presets of this mode (hunter / Prowler): the three favourites saved and loaded
        for(int n=1;n<=3;n++){final String key=favKey()+"_preset"+n;final int number=n;
            LinearLayout line=new LinearLayout(getContext());line.setOrientation(HORIZONTAL);
            Button load=button("프리셋 "+n+" 불러오기"+(prefs.contains(key)?"":" (비어 있음)"));
            load.setOnClickListener(new View.OnClickListener(){public void onClick(View v){if(!prefs.contains(key))return;loadFavorites(prefs.getString(key,"[]"));saveFavorites();dismissPicker();paint();android.widget.Toast.makeText(getContext(),"프리셋 "+number+" 불러옴",android.widget.Toast.LENGTH_SHORT).show();}});
            Button save=button("저장");
            save.setOnClickListener(new View.OnClickListener(){public void onClick(View v){prefs.edit().putString(key,favString()).apply();dismissPicker();android.widget.Toast.makeText(getContext(),"프리셋 "+number+" 저장함",android.widget.Toast.LENGTH_SHORT).show();}});
            LayoutParams lp=new LayoutParams(0,dp(40),3f),sp=new LayoutParams(0,dp(40),1f);sp.leftMargin=dp(4);
            line.addView(load,lp);line.addView(save,sp);
            LayoutParams row=new LayoutParams(-1,dp(40));row.topMargin=dp(4);rows.addView(line,row);
        }
        // the choices as the game's icons, a grid of tiles: the actions, then the items (a Prowler: its support moves)
        {LinearLayout lists=new LinearLayout(getContext());lists.setOrientation(HORIZONTAL);
            if(!prowler){Button mix=button("조합 목록에서 등록");mix.setOnClickListener(new View.OnClickListener(){public void onClick(View v){chooseMix(slot,source);}});lists.addView(mix,new LayoutParams(0,-1,1f));}
            Button act=button("액션 목록에서 등록");act.setOnClickListener(new View.OnClickListener(){public void onClick(View v){chooseGesture(slot);}});
            LayoutParams ap=new LayoutParams(0,-1,1f);if(!prowler)ap.leftMargin=dp(4);lists.addView(act,ap);
            LayoutParams lr=new LayoutParams(-1,dp(40));lr.topMargin=dp(4);rows.addView(lists,lr);}
        Button clear=button("등록 해제");clear.setOnClickListener(new View.OnClickListener(){public void onClick(View v){favorites[slot]=0;saveFavorites();dismissPicker();paint();}});
        LayoutParams clearRow=new LayoutParams(-1,dp(38));clearRow.topMargin=dp(4);rows.addView(clear,clearRow);
        {TextView h=heading(prowler?"행동 · 서포트 행동":"행동 · 아이템");LayoutParams hp=new LayoutParams(-1,-2);hp.topMargin=dp(8);rows.addView(h,hp);}
        ArrayList<Integer> tiles=new ArrayList<>();
        for(int k=1;k<ACTIONS.length;k++)tiles.add(-k);
        tiles.addAll(ids);
        final int cols=Math.max(4,getWidth()/dp(76));
        LinearLayout line=null;
        for(int i=0;i<tiles.size();i++){
            if(i%cols==0){line=new LinearLayout(getContext());line.setOrientation(HORIZONTAL);LayoutParams lp=new LayoutParams(-1,dp(78));lp.topMargin=dp(4);rows.addView(line,lp);}
            final int id=tiles.get(i);
            DexItemButton tile=new DexItemButton(getContext());
            tile.item(id,itemName(id),id>0&&!DexProwlerMoves.is(id)&&source.containsKey(id)?source.get(id):-1,favorites[slot]==id,!DexProwlerMoves.is(id)||source.containsKey(id));  // (a move not equipped: dimmed)
            tile.setOnClickListener(new View.OnClickListener(){public void onClick(View v){favorites[slot]=id;saveFavorites();dismissPicker();paint();}});
            LayoutParams tp=new LayoutParams(0,-1,1f);tp.leftMargin=dp(2);tp.rightMargin=dp(2);line.addView(tile,tp);
        }
        if(line!=null)for(int k=tiles.size()%cols;k>0&&k<cols;k++)line.addView(new View(getContext()),new LayoutParams(0,-1,1f));
        list.setBackgroundColor(0xf0120c07);list.setPadding(dp(4),dp(4),dp(4),dp(4));picker=list;leftBody.addView(picker,new FrameLayout.LayoutParams(-1,-1));
    }
}
