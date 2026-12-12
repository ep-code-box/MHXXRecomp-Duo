package io.github.morerokk.mhgurecomp;

import android.graphics.*;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import java.lang.ref.WeakReference;
import java.util.ArrayList;

/** Shared chrome. Texture crops come from the player's active resident.arc, never bundled game data. */
final class DexWindow {
    static final int RIM=0xff1b120a, GOLD=0xffc9a44a;
    static final int SCREEN=0xff120c07, PANEL=0xff2a1a0e, BUTTON=0xff3a2414,
        LIT=0xff7a5a1c, BAND=0xff5a2418, TITLE=0xfff0c668, CREAM=0xffe6d8b0, DIM=0xff9a8d78;
    private static native int[] nativeWindowSheet(String arc);
    private static native int[] nativeDecorSheet(String arc,int slot);
    private static volatile Bitmap lobby,quest,landscape;
    private static final Rect[] FRAME={new Rect(224,264,234,274),new Rect(234,264,302,274),new Rect(302,264,312,274),
        new Rect(224,274,234,350),null,new Rect(302,274,312,350),new Rect(224,350,234,360),new Rect(234,350,302,360),new Rect(302,350,312,360)};
    private static volatile Bitmap sheet;
    private static volatile BitmapShader pattern,leather;
    private static final android.content.res.ColorStateList NAV_TEXT=new android.content.res.ColorStateList(
        new int[][]{new int[]{android.R.attr.state_pressed},new int[]{android.R.attr.state_selected},new int[]{}},
        new int[]{0xff8b211b,0xff8b211b,CREAM});
    static android.content.res.ColorStateList navigationText() { return NAV_TEXT; }
    private static final ColorFilter AMBER=new ColorMatrixColorFilter(new float[]{
        .72f,.12f,.10f,0,20, .55f,.09f,.07f,0,16, .24f,.04f,.035f,0,8, 0,0,0,1,0});
    private static final int[] NAV_SHAPES={36,62,44};
    private static final Rect[] SCROLL={new Rect(800,768,824,792),new Rect(824,768,992,792),new Rect(992,768,1016,792),
        new Rect(800,792,824,1000),null,new Rect(992,792,1016,1000),new Rect(800,1000,824,1024),new Rect(824,1000,992,1024),new Rect(992,1000,1016,1024)};
    private static boolean loading;
    private static long tried;
    private static final Handler ui=new Handler(Looper.getMainLooper());
    private static final ArrayList<WeakReference<View>> views=new ArrayList<>();
    private static final ArrayList<WeakReference<Drawable>> backgrounds=new ArrayList<>();
    private static <T> void prune(ArrayList<WeakReference<T>> refs) { for(int i=refs.size()-1;i>=0;i--)if(refs.get(i).get()==null)refs.remove(i); }
    static void watch(View v) { synchronized(views) { prune(views); views.add(new WeakReference<>(v)); } load(); }
    private static synchronized void load() {
        if(sheet!=null || loading || android.os.SystemClock.uptimeMillis()-tried<3000)return;
        loading=true; tried=android.os.SystemClock.uptimeMillis();
        new Thread(new Runnable() { public void run() {
            Bitmap b=null,wood=null,flags=null,scene=null; BitmapShader texture=null;
            try {
                int[] a=nativeWindowSheet(MHGUActivity.nativeDexTextPath(18,false));
                if(a!=null && a.length>=2 && a[0]>=312 && a[1]>=360 && (long)a[0]*a[1]+2==a.length) {
                    b=Bitmap.createBitmap(a,2,a[0],a[0],a[1],Bitmap.Config.ARGB_8888);
                    texture=new BitmapShader(Bitmap.createBitmap(b,72,188,64,56),Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
                }
            } catch(Throwable e) { android.util.Log.w("MHXXDex","window skin: "+e); }
            // Read each atlas once, without copying any game data into the app package.
            try { String arc=MHGUActivity.nativeDexTextPath(18,false);
                wood=decor(arc,0);flags=decor(arc,1);scene=decor(arc,2);
            } catch(Throwable e) { android.util.Log.w("MHXXDex","menu decorations: "+e); }
            final Bitmap ready=b,woodReady=wood,flagsReady=flags,sceneReady=scene; final BitmapShader tile=texture;
            ui.post(new Runnable() { public void run() {
                synchronized(DexWindow.class) { sheet=ready; pattern=tile;lobby=woodReady;quest=flagsReady;landscape=sceneReady;
                    if(woodReady!=null&&woodReady.getWidth()>=128&&woodReady.getHeight()>=160)
                        leather=new BitmapShader(Bitmap.createBitmap(woodReady,0,64,128,96),Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
                    loading=false; }
                synchronized(views) { prune(views); for(WeakReference<View> w:views) { View v=w.get(); if(v!=null)v.invalidate(); } }
                synchronized(backgrounds) { prune(backgrounds); for(WeakReference<Drawable> w:backgrounds) { Drawable d=w.get(); if(d!=null)d.invalidateSelf(); } }
            }});
        }},"MHXX-window-skin").start();
    }
    private static Bitmap decor(String arc,int slot) {
        try {
            int[] a=nativeDecorSheet(arc,slot);
            int minW=slot==0?424:slot==1?1016:580,minH=slot==0?338:slot==1?1024:556;
            if(a!=null&&a.length>=2&&a[0]>=minW&&a[1]>=minH&&(long)a[0]*a[1]+2==a.length)
                return Bitmap.createBitmap(a,2,a[0],a[0],a[1],Bitmap.Config.ARGB_8888);
        } catch(Throwable e) { android.util.Log.w("MHXXDex","menu decoration "+slot+": "+e); }
        return null;
    }
    private static void patch(Canvas c,Paint p,Bitmap b,int x,int y,int w,int h,RectF dst) {
        if(b==null||x+w>b.getWidth()||y+h>b.getHeight())return;
        p.setColor(0xffffffff);p.setFilterBitmap(true);c.drawBitmap(b,new Rect(x,y,x+w,y+h),dst,p);
    }
    /** Only decorative chrome changes: the existing view bounds continue to own all input. */
    private static Drawable chrome(final int kind,final boolean chosen,final int icon,final float d) {
        Drawable result=new Drawable() {
            final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);final RectF r=new RectF();
            public void draw(Canvas c) {
                Rect b=getBounds();float w=b.width(),h=b.height();if(w<=0||h<=0)return;
                int save=c.save();c.translate(b.left,b.top);p.setShader(null);p.setColorFilter(null);p.setAlpha(255);p.setStyle(Paint.Style.FILL);
                if(kind==0) {
                    c.drawColor(SCREEN);
                    // MHXX's own illustrated loading landscape; shaded so the small UI remains readable.
                    float sceneH=Math.max(h,w*556f/580f),sceneW=sceneH*580f/556f;
                    r.set((w-sceneW)*.5f,(h-sceneH)*.5f,(w+sceneW)*.5f,(h+sceneH)*.5f);patch(c,p,landscape,0,0,580,556,r);
                    r.set(0,0,w,h);
                    p.setColor(0xe6120c07);c.drawRect(r,p);
                } else if(kind==1) {
                    // Keep the carved point at native proportions with a three-slice wooden nameplate.
                    if(lobby!=null) {
                        float plate=Math.min(w,h*424f/66f),left=Math.min(plate/3,h*64f/66f),right=Math.min(plate/3,h*52f/66f);
                        r.set(0,0,left,h);patch(c,p,lobby,0,272,64,66,r);
                        r.set(left,0,plate-right,h);patch(c,p,lobby,64,272,308,66,r);
                        r.set(plate-right,0,plate,h);patch(c,p,lobby,372,272,52,66,r);
                    } else DexWindow.draw(c,p,r,0,0,w,h,0xffb5a580,d);
                } else {
                    if(chosen) {
                        r.set(2*d,2*d,w-2*d,h-2*d);
                        if(quest!=null) { p.setColorFilter(AMBER);patch(c,p,quest,632,352,256,72,r);p.setColorFilter(null); }
                        else { p.setColor(GOLD);c.drawRect(r,p); }
                    } else {
                        p.setColor(0x30282016);c.drawRect(0,0,w,h,p);
                        p.setColor(0x80746648);c.drawRect(8*d,h-d,w-8*d,h,p);
                    }
                    // The same pictograms as the in-game panels, rather than an unrelated icon set.
                    Bitmap glyph=DexGameIcons.shape(icon);
                    if(glyph!=null) {
                        float size=Math.min(20*d,h*.6f),x=Math.max(8*d,w*.5f-36*d);
                        r.set(x,(h-size)*.5f,x+size,(h+size)*.5f);p.setAlpha(chosen?255:170);p.setFilterBitmap(false);c.drawBitmap(glyph,null,r,p);
                    } else DexGameIcons.load(null);
                }
                c.restoreToCount(save);
            }
            public void setAlpha(int a) { }
            public void setColorFilter(ColorFilter f) { }
            public int getOpacity() { return PixelFormat.TRANSLUCENT; }
        };
        synchronized(backgrounds) { prune(backgrounds);backgrounds.add(new WeakReference<>(result)); }
        load();return result;
    }
    static Drawable backdrop(float d) { return chrome(0,false,0,d); }
    static Drawable title(float d) { return chrome(1,false,0,d); }
    static Drawable navigation(boolean chosen,int index,float d) {
        StateListDrawable states=new StateListDrawable();
        // Original atlas: quest receipt, battle equipment, heart (wishlist).
        states.addState(new int[]{android.R.attr.state_pressed},chrome(2,true,NAV_SHAPES[index],d));
        states.addState(new int[]{},chrome(2,chosen,NAV_SHAPES[index],d));return states;
    }
    static void draw(Canvas c,Paint p,RectF r,float x0,float y0,float x1,float y1,int fill,float density) {
        load();
        Paint.Style style=p.getStyle(); float width=p.getStrokeWidth(); int color=p.getColor(),alpha=p.getAlpha();
        Shader shader=p.getShader(); ColorFilter filter=p.getColorFilter(); boolean filtered=p.isFilterBitmap();
        p.setShader(null);p.setColorFilter(null);p.setStyle(Paint.Style.FILL);p.setColor(fill);
        r.set(x0,y0,x1,y1);c.drawRect(r,p);
        if(leather!=null||pattern!=null) { p.setShader(leather!=null?leather:pattern);p.setAlpha(leather!=null?90:46);c.drawRect(r,p);p.setShader(null);p.setAlpha(255); }
        frame(c,p,r,x0,y0,x1,y1,density);
        if(fill==LIT) {
            p.setAlpha(255);p.setColor(GOLD);p.setStyle(Paint.Style.FILL);
            c.drawRect(x0+3*density,y1-3*density,x1-3*density,y1-1.5f*density,p);
        }
        p.setShader(shader);p.setColorFilter(filter);p.setColor(color);p.setAlpha(alpha);p.setFilterBitmap(filtered);p.setStyle(style);p.setStrokeWidth(width);
    }
    /** The quest scroll's rolled rods and woven corners: preserve corners, stretch only edge strips. */
    static void frame(Canvas c,Paint p,RectF r,float x0,float y0,float x1,float y1,float density) {
        Bitmap atlas=quest!=null?quest:sheet;Rect[] pieces=quest!=null?SCROLL:FRAME;
        if(atlas!=null) {
            float shortSide=Math.min(x1-x0,y1-y0);
            float edge=Math.min((quest!=null?(shortSide<112*density?4:6):3)*density,shortSide*.2f);
            p.setColorFilter(null);p.setShader(null);p.setColor(0xffffffff);p.setAlpha(255);p.setStyle(Paint.Style.FILL);p.setFilterBitmap(true);
            for(int y=0;y<3;y++)for(int x=0;x<3;x++)if(x!=1||y!=1) {
                r.set(x==0?x0:x==1?x0+edge:x1-edge,y==0?y0:y==1?y0+edge:y1-edge,
                    x==0?x0+edge:x==1?x1-edge:x1,y==0?y0+edge:y==1?y1-edge:y1);
                c.drawBitmap(atlas,pieces[y*3+x],r,p);
            }
        } else {
            p.setColor(0xff8b6c32);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(Math.max(1,density));
            r.set(x0+density*.5f,y0+density*.5f,x1-density*.5f,y1-density*.5f);c.drawRect(r,p);
        }
    }
    static Drawable drawable(final int fill,final float density) {
        Drawable d=new Drawable() {
            final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);final RectF r=new RectF();
            public void draw(Canvas c) { Rect b=getBounds();DexWindow.draw(c,p,r,b.left,b.top,b.right,b.bottom,fill,density); }
            public void setAlpha(int alpha) { /* Skin colours are opaque. */ }
            public void setColorFilter(ColorFilter f) { }
            public int getOpacity() { return PixelFormat.OPAQUE; }
        };
        synchronized(backgrounds) { prune(backgrounds);backgrounds.add(new WeakReference<>(d)); }
        load();return d;
    }
    static Drawable button(boolean chosen,float density) {
        StateListDrawable s=new StateListDrawable();s.addState(new int[]{android.R.attr.state_pressed},drawable(LIT,density));
        s.addState(new int[]{},drawable(chosen?LIT:BUTTON,density));return s;
    }
    static Drawable band(float density) {
        return new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,new int[]{BAND,0xff24221e});
    }
}
