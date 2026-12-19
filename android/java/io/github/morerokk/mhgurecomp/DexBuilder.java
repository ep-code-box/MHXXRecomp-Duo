package io.github.morerokk.mhgurecomp;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.webkit.JavascriptInterface;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.File;

/** Offline-only builder. The JS bridge can read the app save and open a quest; it cannot write game data. */
final class DexBuilder extends WebView {
    interface QuestOpener { void open(int id); }
    interface TextFocus { void change(boolean editing); }
    private TextFocus textFocus;
    void textFocus(TextFocus listener){textFocus=listener;}
    void endTextInput(){
        evaluateJavascript("document.activeElement&&document.activeElement.blur()",null);
        if(textFocus!=null)textFocus.change(false);
    }
    @Override public boolean onTouchEvent(android.view.MotionEvent event){
        if(event.getActionMasked()==android.view.MotionEvent.ACTION_DOWN){
            HitTestResult hit=getHitTestResult();
            if(hit!=null&&hit.getType()==HitTestResult.EDIT_TEXT_TYPE&&textFocus!=null)textFocus.change(true);
        }
        return super.onTouchEvent(event);
    }
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final QuestOpener opener;
    private volatile boolean stopped;
    private String shopContext="null";
    void shopContext(String json){shopContext=json==null?"null":json;dispatchShopContext();}
    private void dispatchShopContext(){if(!stopped)evaluateJavascript("window.setShopContext&&window.setShopContext("+safe(shopContext)+");",null);}
    private int questContext;
    private boolean openField;
    void inventorySnapshot(JSONObject snapshot){if(!stopped)evaluateJavascript("window.setInventory&&window.setInventory("+safe(snapshot.toString())+");",null);}
    void fieldContext(int id,boolean open){questContext=id;if(open)openField=true;dispatchFieldContext();}
    private void dispatchFieldContext(){
        if(stopped)return;
        evaluateJavascript("typeof window.setFieldContext==='function'",new android.webkit.ValueCallback<String>(){public void onReceiveValue(String ready){
            if(stopped||!"true".equals(ready))return;
            evaluateJavascript("window.setFieldContext("+questContext+","+openField+");",null);openField=false;
        }});
    }

    DexBuilder(Context c,QuestOpener opener) {
        super(c);this.opener=opener;
        getSettings().setJavaScriptEnabled(true);getSettings().setDomStorageEnabled(true);
        getSettings().setAllowFileAccess(false);getSettings().setAllowContentAccess(false);getSettings().setBlockNetworkLoads(true);
        setBackgroundColor(DexWindow.SCREEN);addJavascriptInterface(new Bridge(),"MHXXBuilder");
        setWebViewClient(new WebViewClient(){@Override public void onPageFinished(WebView v,String url){evaluateJavascript("(function(){if(window.dexTextFocus)return;window.dexTextFocus=true;function sync(){var e=document.activeElement;MHXXBuilder.textEditing(!!e&&(e.tagName==='INPUT'||e.tagName==='TEXTAREA'||e.isContentEditable));}document.addEventListener('focusin',sync);document.addEventListener('focusout',function(){setTimeout(sync,0);});})()",null);new Bridge().refresh();dispatchFieldContext();dispatchShopContext();}});
        showNameStatus("게임의 패치 이름표를 불러오는 중이에요…",false);
        loadPatchedBuilder(0);
        ui.postDelayed(inbox,2000);
    }
    // The port's settings menu (its build simulator, runtime/simbuilder.cpp) reads the gear data, names as shown here,
    // from the app's files folder, and leaves the wishes it makes in dex_wish_inbox.json for this page to take.
    private void writePortData(String json){
        try{File dir=getContext().getExternalFilesDir(null);if(dir==null)return;File tmp=new File(dir,"dex_equipment.json.new");
            try(java.io.FileOutputStream out=new java.io.FileOutputStream(tmp)){out.write(json.getBytes("UTF-8"));}
            if(!tmp.renameTo(new File(dir,"dex_equipment.json")))tmp.delete();
        }catch(Exception e){android.util.Log.w("MHXXDex","gear data for the port menu not written",e);}
    }
    private final Runnable inbox=new Runnable(){public void run(){
        if(stopped)return;ui.postDelayed(this,2000);
        final File dir=getContext().getExternalFilesDir(null);final File f=dir==null?null:new File(dir,"dex_wish_inbox.json");
        if(f==null||!f.isFile())return;
        evaluateJavascript("typeof window.addPortWishes==='function'",new android.webkit.ValueCallback<String>(){public void onReceiveValue(String ready){
            if(stopped||!"true".equals(ready)||!f.isFile())return;
            try(InputStream in=new java.io.FileInputStream(f);ByteArrayOutputStream out=new ByteArrayOutputStream()){
                byte[] b=new byte[8192];int n;while((n=in.read(b))!=-1)out.write(b,0,n);f.delete();
                String text=out.toString("UTF-8");new org.json.JSONArray(text);  // (only a list of wishes goes into the page)
                evaluateJavascript("window.addPortWishes("+safe(text)+");",null);
            }catch(Exception e){android.util.Log.w("MHXXDex","wishes from the port menu not read",e);f.delete();}
        }});
    }};
    private boolean loadingNames;
    private void showNameStatus(String text,boolean retry){
        String html="<html><body style='background:#120c07;color:#f2e6c4;font:24px sans-serif;padding:24px'>"+text+
            (retry?"<p><button style='font-size:24px;padding:16px' onclick='MHXXBuilder.reloadNames()'>다시 불러오기</button></p>":"")+"</body></html>";
        loadDataWithBaseURL("https://mhxx-dex.local/",html,"text/html","UTF-8",null);
    }
    private void loadPatchedBuilder(final int attempt){
        if(stopped||loadingNames)return;loadingNames=true;
        new Thread(new Runnable(){public void run(){
            try {
                JSONObject equipment=DexNames.apply(new JSONObject(resource("dex_equipment")));
                writePortData(equipment.toString());
                final String html=resource("dex_builder").replace("/*EQUIPMENT*/null",safe(equipment.toString())).replace("/*QUESTS*/null",safe(resource("dex_quests"))).replace("/*FIELD*/null",safe(resource("dex_field"))).replace("/*MAPS*/null",optionalResource("dex_maps")).replace("/*FIELD_CORE*/",resource("dex_field_core")).replace("/*CORE*/",resource("dex_builder_core"));
                ui.post(new Runnable(){public void run(){loadingNames=false;if(!stopped)loadDataWithBaseURL("https://mhxx-dex.local/",html,"text/html","UTF-8",null);}});
            } catch(final Exception | UnsatisfiedLinkError unavailable){
                ui.post(new Runnable(){public void run(){
                    loadingNames=false;if(stopped)return;
                    if(attempt<20)ui.postDelayed(new Runnable(){public void run(){loadPatchedBuilder(attempt+1);}},500);
                    else {android.util.Log.w("MHXXDex","active patch names unavailable",unavailable);showNameStatus("게임의 패치 이름표를 읽지 못했어요. 게임 로딩이 끝난 뒤 다시 불러와 주세요.",true);}
                }});
            }
        }},"MHXXDex-patch-reader").start();
    }

    private String resource(String name)throws Exception {
        int id=getResources().getIdentifier(name,"raw",getContext().getPackageName());ByteArrayOutputStream out=new ByteArrayOutputStream();
        try(InputStream in=getResources().openRawResource(id)){byte[] b=new byte[32768];int n;while((n=in.read(b))!=-1)out.write(b,0,n);}return new String(out.toByteArray(),"UTF-8");
    }
    /** Generated data that a build may leave out (the hunting maps): JSON null when absent. */
    private String optionalResource(String name)throws Exception {
        return getResources().getIdentifier(name,"raw",getContext().getPackageName())==0?"null":safe(resource(name));
    }
    private static String safe(String json){return json.replace("<","\\u003c").replace("\u2028","\\u2028").replace("\u2029","\\u2029");}
    final class Bridge {
        @JavascriptInterface public void textEditing(final boolean editing){ui.post(new Runnable(){public void run(){if(!stopped&&textFocus!=null)textFocus.change(editing);}});}
        @JavascriptInterface public void reloadNames(){ui.post(new Runnable(){public void run(){if(!stopped){showNameStatus("게임의 패치 이름표를 불러오는 중이에요…",false);loadPatchedBuilder(0);}}});}
        @JavascriptInterface public void refresh(){
            new Thread(new Runnable(){public void run(){
                String value;
                try{File home=getContext().getExternalFilesDir(null);value=DexInventory.read(new File(home,"save/save_0/system")).toString();}
                catch(Exception e){JSONObject error=new JSONObject();try{error.put("error",e.getMessage());}catch(Exception ignored){}value=error.toString();}
                final String script="window.setInventory("+safe(value)+");";
                ui.post(new Runnable(){public void run(){if(!stopped)evaluateJavascript(script,null);}});
            }},"MHXXDex-save-reader").start();
        }
        @JavascriptInterface public void setFarmGoals(String value){
            try{org.json.JSONArray input=new org.json.JSONArray(value),safeIds=new org.json.JSONArray();java.util.HashSet<Integer> unique=new java.util.HashSet<>();for(int i=0;i<input.length()&&safeIds.length()<30;i++){int id=input.optInt(i);if(id>0&&id<2991&&unique.add(id))safeIds.put(id);}getContext().getSharedPreferences("mhxx-dex-farm",Context.MODE_PRIVATE).edit().putString("items",safeIds.toString()).apply();}catch(Exception ignored){}
        }
        @JavascriptInterface public void openQuest(final int id){if(id<=0||id>=10000000)return;ui.post(new Runnable(){public void run(){if(!stopped)opener.open(id);}});}
    }
    @Override public void destroy(){stopped=true;removeJavascriptInterface("MHXXBuilder");super.destroy();}
}
