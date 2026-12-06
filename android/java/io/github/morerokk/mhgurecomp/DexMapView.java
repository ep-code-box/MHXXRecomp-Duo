package io.github.morerokk.mhgurecomp;
import android.content.Context;
import android.graphics.*;
import android.util.Base64;
import android.view.View;
import org.json.*;
import java.io.*;
import java.util.*;
/**
 * A hunting ground's overview map (dex_maps.json, made from the player's game files): the areas to look at are
 * drawn as filled circles over their numbers, with a short tag under each.
 */
final class DexMapView extends View {
 static final int START=0xfff0c668,REST=0xff6fc3ff,MOVE=0xffc8f096,GOAL=0xffff8cc8;
 static final class Mark{final String area;final int color;final String tag;Mark(String area,int color,String tag){this.area=area;this.color=color;this.tag=tag;}}
 private static JSONObject maps;private static boolean loaded;
 /** The maps, or null when this build has none (the file is optional). */
 static synchronized JSONObject maps(Context c){
  if(loaded)return maps;loaded=true;
  int id=c.getResources().getIdentifier("dex_maps","raw",c.getPackageName());if(id==0)return null;
  try(InputStream in=c.getResources().openRawResource(id);ByteArrayOutputStream out=new ByteArrayOutputStream()){
   byte[] b=new byte[32768];int n;while((n=in.read(b))!=-1)out.write(b,0,n);maps=new JSONObject(out.toString("UTF-8")).getJSONObject("maps");
  }catch(Exception e){android.util.Log.w("MHXXDex","hunting maps unavailable",e);}
  return maps;
 }
 private final Bitmap map;private final JSONObject areas;private final List<Mark> marks;
 private final Paint pixels=new Paint(),dim=new Paint(),fill=new Paint(Paint.ANTI_ALIAS_FLAG),edge=new Paint(Paint.ANTI_ALIAS_FLAG),number=new Paint(Paint.ANTI_ALIAS_FLAG),tagText=new Paint(Paint.ANTI_ALIAS_FLAG);
 private DexMapView(Context c,Bitmap map,JSONObject areas,List<Mark> marks){
  super(c);this.map=map;this.areas=areas;this.marks=marks;
  pixels.setFilterBitmap(false);dim.setColor(0x78000000);edge.setStyle(Paint.Style.STROKE);edge.setColor(0xff000000);
  number.setColor(0xff10171d);number.setTypeface(Typeface.DEFAULT_BOLD);number.setTextAlign(Paint.Align.CENTER);tagText.setTypeface(Typeface.DEFAULT_BOLD);
 }
 /** location: a dex location id (night 101-104 = the day map); null when there is no map for it or nothing to mark. */
 static DexMapView create(Context c,int location,List<Mark> marks){
  JSONObject all=maps(c);if(all==null)return null;  // no marks: the bare map still shows the ground
  JSONObject m=all.optJSONObject(""+(location>=101&&location<=104?location-100:location));if(m==null)return null;
  byte[] png=Base64.decode(m.optString("png"),Base64.DEFAULT);Bitmap b=BitmapFactory.decodeByteArray(png,0,png.length);
  return b==null?null:new DexMapView(c,b,m.optJSONObject("areas"),marks);
 }
 // the lower screen is wide and short: the square map takes at most half of its height, with the text beside it
 @Override protected void onMeasure(int w,int h){int width=MeasureSpec.getSize(w),screen=getResources().getDisplayMetrics().heightPixels;
  if(MeasureSpec.getMode(w)==MeasureSpec.EXACTLY&&MeasureSpec.getMode(h)==MeasureSpec.EXACTLY){setMeasuredDimension(width,MeasureSpec.getSize(h));return;}  // (a box given: drawn fitted in it)
  int side=Math.min(width,(int)(screen*0.5f));setMeasuredDimension(side,side*map.getHeight()/map.getWidth());}
 @Override protected void onDraw(Canvas c){
  // (fitted, centred: the battle panel gives it a box of its own shape)
  float s=Math.min(getWidth()/(float)map.getWidth(),getHeight()/(float)map.getHeight());
  float ox=(getWidth()-map.getWidth()*s)/2,oy=(getHeight()-map.getHeight()*s)/2;c.save();c.translate(ox,oy);
  float W=map.getWidth()*s,H=map.getHeight()*s;
  c.drawBitmap(map,null,new RectF(0,0,W,H),pixels);c.drawRect(0,0,W,H,dim);
  for(Mark k:marks){
   JSONArray box=areas==null?null:areas.optJSONArray(k.area);if(box==null)continue;
   float x=(float)box.optDouble(0),y=(float)box.optDouble(1),w=(float)box.optDouble(2),h=(float)box.optDouble(3);
   float cx=(x+w/2)*s,cy=(y+h/2)*s,r=(Math.max(w,h)/2+5)*s;
   fill.setColor(k.color);c.drawCircle(cx,cy,r,fill);edge.setStrokeWidth(Math.max(1.5f,Math.min(3,3*s)));c.drawCircle(cx,cy,r,edge);
   number.setTextSize(r*1.1f);c.drawText(k.area,cx,cy-(number.descent()+number.ascent())/2,number);
   if(k.tag!=null&&!k.tag.isEmpty()){
    float u=Math.min(1f,W/500f);  // (small in the battle panel's cell: the tags and lines with it)
    tagText.setTextSize(Math.max(r*0.55f,22*u));float tw=tagText.measureText(k.tag),pad=8*u,th=tagText.getTextSize()+8*u;
    float lx=Math.min(Math.max(cx-tw/2-pad,0),W-tw-2*pad),ly=Math.min(cy+r+3,H-th);
    RectF pill=new RectF(lx,ly,lx+tw+2*pad,ly+th);fill.setColor(0xf010171d);c.drawRoundRect(pill,10*u,10*u,fill);
    edge.setColor(k.color);edge.setStrokeWidth(Math.max(1,3*u));c.drawRoundRect(pill,10*u,10*u,edge);edge.setColor(0xff000000);
    tagText.setColor(k.color);c.drawText(k.tag,lx+pad,ly+th-8*u-tagText.descent()/2,tagText);
   }
  }
  c.restore();
 }
}
