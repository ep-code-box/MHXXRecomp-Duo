package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.text.TextUtils;
import android.view.View;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.HashMap;
import java.util.Map;

/** Equal-size pictogram shortcuts, with a small quantity and accessible item name. */
final class DexItemButton extends View {
    private static JSONObject itemIcons;
    private static final Map<String,Bitmap> bitmaps=new HashMap<>();
    private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final android.text.TextPaint text=new android.text.TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF rect=new RectF();
    private int id=-1,count=-1,color=0xffffffff;
    private String name="";
    private boolean selected,available;
    private Bitmap icon;
    private boolean bindingReady;
    private boolean gameIcon;  // (the icon is the game's own, from its atlas)
    private float dp(float n){return n*getResources().getDisplayMetrics().density;}
    private float sp(float n){return n*getResources().getDisplayMetrics().scaledDensity;}
    DexItemButton(Context context){super(context);setFocusable(false);setClickable(true);setLongClickable(true);setBackgroundColor(0x00000000);DexWindow.watch(this);}
    void resetBinding(){id=-1;gameIcon=false;bindingReady=false;}
    void resetReveal(){animate().cancel();setScaleX(1f);setScaleY(1f);setAlpha(1f);}
    void reveal(){
        resetReveal();if(!isShown()||getWidth()<=0)return;
        setScaleX(.93f);setScaleY(.93f);setAlpha(.65f);
        animate().scaleX(1f).scaleY(1f).alpha(1f).setStartDelay(0).setDuration(160).start();
    }
    @Override protected void onDetachedFromWindow(){resetReveal();super.onDetachedFromWindow();}
    @Override protected void onVisibilityChanged(View changed,int visibility){super.onVisibilityChanged(changed,visibility);if(visibility!=VISIBLE)resetReveal();}
    private static synchronized JSONObject icons(Context c){
        if(itemIcons!=null)return itemIcons;
        try(InputStream in=c.getResources().openRawResource(c.getResources().getIdentifier("dex_item_icons","raw",c.getPackageName()));ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] b=new byte[8192];int n;while((n=in.read(b))!=-1)out.write(b,0,n);itemIcons=new JSONObject(out.toString("UTF-8")).getJSONObject("items");
        }catch(Exception e){itemIcons=new JSONObject();}
        return itemIcons;
    }
    void item(int newId,String newName,int newCount,boolean active,boolean ready){
        boolean changed=id!=newId,animateChange=bindingReady&&changed;
        boolean late=newId!=0&&newId>0&&!gameIcon&&DexGameIcons.ready();  // (the game's icons came after)
        if(id==newId&&name.equals(newName)&&count==newCount&&selected==active&&available==ready&&!late)return;
        if(id!=newId||late){
            id=newId;icon=null;gameIcon=false;color=0xffffffff;
            int look=DexMixRecipes.is(id)?DexMixRecipes.result(id-DexMixRecipes.BASE):id;  // (a combination: its result's icon)
            JSONArray info=DexProwlerMoves.is(id)?null:icons(getContext()).optJSONArray(""+look);
            if(DexProwlerMoves.is(id)){color=DexProwlerMoves.color(id);icon=DexGameIcons.shape(DexProwlerMoves.shape(id));gameIcon=icon!=null;  // (the game's own icon)
                if(icon==null){DexGameIcons.load(null);
                    if(DexProwlerMoves.icon(id)!=null){info=new JSONArray();info.put(DexProwlerMoves.icon(id));info.put(DexProwlerMoves.color(id)&0xffffffffL);}}}
            if(!DexProwlerMoves.is(id)&&look>0){Bitmap g=DexGameIcons.item(look);  // (the game's own icon, else the database's)
                if(g!=null){icon=g;gameIcon=true;color=DexGameIcons.itemColor(look);info=null;}else DexGameIcons.load(null);}
            if(info!=null){String resource=info.optString(0);color=(int)info.optLong(1,0xffffffffL);
                icon=bitmaps.get(resource);if(icon==null){int r=getResources().getIdentifier(resource,"drawable",getContext().getPackageName());if(r!=0){BitmapFactory.Options o=new BitmapFactory.Options();o.inScaled=false;icon=BitmapFactory.decodeResource(getResources(),r,o);if(icon!=null)bitmaps.put(resource,icon);}}}
        }
        name=newName;count=newCount;selected=active;available=ready;
        bindingReady=true;
        if(animateChange)reveal();
        setContentDescription(id==0?"아이템 등록":(DexMixRecipes.is(id)?"조합 ":"")+name+(count<0?"":" "+count+"개")+(selected?" 선택됨":""));invalidate();
    }
    // a support move whose shape no item has: a paw print (until the game's own icon sheet is mapped)
    private void drawPaw(Canvas c,RectF r){
        float x=r.left,y=r.top,s=r.width();paint.setColor(0xfff2e6c4);paint.setStyle(Paint.Style.FILL);
        c.drawOval(x+.28f*s,y+.46f*s,x+.72f*s,y+.86f*s,paint);
        float[][] toes={{.18f,.40f},{.36f,.20f},{.64f,.20f},{.82f,.40f}};
        for(float[] t:toes)c.drawCircle(x+t[0]*s,y+t[1]*s,.11f*s,paint);
    }
    // A favourite action's pictogram, in the icon's box: 1 kick (a boot), 2 crouch (a figure low, an arrow down),
    // 3 camera behind (a camera), 4 chat (a speech balloon)
    private void drawAction(Canvas c,int action,RectF r){
        android.graphics.Path p=new android.graphics.Path();float x=r.left,y=r.top,s=r.width();
        paint.setColor(0xfff2e6c4);paint.setStyle(Paint.Style.FILL);
        switch(action){
        case 1: p.moveTo(x+.30f*s,y+.08f*s);p.lineTo(x+.58f*s,y+.08f*s);p.lineTo(x+.58f*s,y+.58f*s);p.lineTo(x+.92f*s,y+.70f*s);
                p.lineTo(x+.92f*s,y+.90f*s);p.lineTo(x+.22f*s,y+.90f*s);p.lineTo(x+.22f*s,y+.70f*s);p.lineTo(x+.30f*s,y+.62f*s);p.close();c.drawPath(p,paint);break;
        case 2: c.drawCircle(x+.5f*s,y+.30f*s,.12f*s,paint);rect.set(x+.30f*s,y+.46f*s,x+.70f*s,y+.66f*s);c.drawRoundRect(rect,.06f*s,.06f*s,paint);
                p.moveTo(x+.28f*s,y+.74f*s);p.lineTo(x+.72f*s,y+.74f*s);p.lineTo(x+.5f*s,y+.94f*s);p.close();c.drawPath(p,paint);break;
        case 3: rect.set(x+.10f*s,y+.30f*s,x+.90f*s,y+.82f*s);c.drawRoundRect(rect,.08f*s,.08f*s,paint);rect.set(x+.30f*s,y+.18f*s,x+.52f*s,y+.32f*s);c.drawRect(rect,paint);
                paint.setColor(0xff1b120a);c.drawCircle(x+.5f*s,y+.56f*s,.17f*s,paint);paint.setColor(0xfff2e6c4);c.drawCircle(x+.5f*s,y+.56f*s,.09f*s,paint);break;
        default: rect.set(x+.08f*s,y+.14f*s,x+.92f*s,y+.66f*s);c.drawRoundRect(rect,.14f*s,.14f*s,paint);
                p.moveTo(x+.28f*s,y+.62f*s);p.lineTo(x+.48f*s,y+.62f*s);p.lineTo(x+.24f*s,y+.88f*s);p.close();c.drawPath(p,paint);
                paint.setColor(0xff1b120a);for(int i=0;i<3;i++)c.drawCircle(x+(.30f+.20f*i)*s,y+.40f*s,.05f*s,paint);break;
        }
    }
    // Drawn like the 3DS game's touch panels: a parchment panel in a gold frame, the icon on a brown tile, the
    // count in a black disc, the name on a black ribbon (a gold frame when it is the item in hand).
    @Override protected void onDraw(Canvas canvas){
        super.onDraw(canvas);float w=getWidth(),h=getHeight(),r=dp(2);
        paint.setStyle(Paint.Style.FILL);
        DexWindow.draw(canvas,paint,rect,0,0,w,h,selected?DexWindow.LIT:(available||id==0?DexWindow.BUTTON:DexWindow.PANEL),getResources().getDisplayMetrics().density);  // a window of the game's

        float k=Math.max(1f,Math.min(w/dp(52),h/dp(56))),ribbon=dp(13)*k,tile=Math.max(dp(18),Math.min(w-dp(14),h-ribbon-dp(12)));
        float tx=(w-tile)*.5f,ty=dp(5)+Math.max(0,(h-ribbon-dp(8)-tile)*.5f-dp(1));
        if(id==0){
            text.setColor(DexWindow.DIM);text.setTextSize(sp(16)*k);text.setTextAlign(Paint.Align.CENTER);
            Paint.FontMetrics plus=text.getFontMetrics();canvas.drawText("+",w*.5f,ty+tile*.5f-(plus.ascent+plus.descent)*.5f,text);
        }else{
            paint.setColor(0xff1b120a);rect.set(tx,ty,tx+tile,ty+tile);canvas.drawRoundRect(rect,dp(4),dp(4),paint);        // dark tile
            paint.setColor(0x405f4422);paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(dp(1));canvas.drawRoundRect(rect,dp(4),dp(4),paint);paint.setStyle(Paint.Style.FILL);
            float pad=tile*.14f;rect.set(tx+pad,ty+pad,tx+tile-pad,ty+tile-pad);
            if(icon!=null){paint.setColorFilter(new PorterDuffColorFilter(color,PorterDuff.Mode.MULTIPLY));paint.setAlpha(available?255:110);paint.setFilterBitmap(false);canvas.drawBitmap(icon,null,rect,paint);paint.setColorFilter(null);paint.setAlpha(255);}
            else if(id<0)drawAction(canvas,-id,rect);
            else if(DexGestures.is(id))DexGestureListView.figure(canvas,paint,rect.left,rect.top,rect.width(),0xfff2e6c4);
            else if(DexProwlerMoves.is(id))drawPaw(canvas,rect);
            else{text.setColor(0xffe6d8b0);text.setTextSize(sp(16));text.setTextAlign(Paint.Align.CENTER);canvas.drawText("?",w*.5f,ty+tile*.5f+sp(6),text);}
            if(DexMixRecipes.is(id)){  // a combination: the game's "+" of its list, gold, at the tile's upper left
                float br=dp(6.5f)*k,bx=tx+dp(1),by=ty+dp(1);
                paint.setColor(0xff151515);canvas.drawCircle(bx+br*.6f,by+br*.6f,br,paint);
                text.setColor(0xfff8d058);text.setTextSize(sp(11)*k);text.setTextAlign(Paint.Align.CENTER);text.setFakeBoldText(true);
                canvas.drawText("+",bx+br*.6f,by+br*.6f+sp(4)*k,text);text.setFakeBoldText(false);
            }
        }
        float ry=h-dp(4)-ribbon;  // the black ribbon with the name, its ends notched
        paint.setColor(0xdd2b170e);rect.set(dp(5),ry,w-dp(5),ry+ribbon);canvas.drawRect(rect,paint);
        text.setTextAlign(Paint.Align.CENTER);text.setTextSize(sp(8.5f)*k);text.setFakeBoldText(true);text.setColor(id==0?DexWindow.DIM:(available?DexWindow.CREAM:0xff9a9a9a));
        String caption=id==0?"등록":TextUtils.ellipsize(name,text,w-dp(16),TextUtils.TruncateAt.END).toString();
        Paint.FontMetrics label=text.getFontMetrics();canvas.drawText(caption,w*.5f,ry+ribbon*.5f-(label.ascent+label.descent)*.5f,text);text.setFakeBoldText(false);
        if(id!=0&&count>=0){  // the count: a black disc at the icon's lower right, over the ribbon's top edge never under it
            float cr=dp(7.5f)*k,cx=Math.min(w-dp(5)-cr,tx+tile),cy=Math.min(ty+tile-dp(2),ry-cr+dp(2));
            paint.setColor(0xff111111);canvas.drawCircle(cx,cy,cr,paint);
            paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(dp(1));paint.setColor(0xff70634d);canvas.drawCircle(cx,cy,cr,paint);paint.setStyle(Paint.Style.FILL);
            text.setColor(available?0xffffffff:0xff9a9a9a);text.setTextSize(sp(count>=100?7:9)*k);text.setTextAlign(Paint.Align.CENTER);text.setFakeBoldText(true);
            Paint.FontMetrics quantity=text.getFontMetrics();canvas.drawText(""+count,cx,cy-(quantity.ascent+quantity.descent)*.5f,text);text.setFakeBoldText(false);
        }
    }
}
