package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.text.TextPaint;
import android.text.TextUtils;
import android.view.MotionEvent;
import android.view.View;

/** The battle panel's weakness window (under the map): the quest's large monsters one at a time, each its game icon
 *  with its name small under it, then the two elements its parts take most (in their colours) and the part the
 *  weapon's damage type does most to. With several (a multi-monster quest) ◀ ▶ at the sides, the left half of the
 *  window the one before, the right the next. Its lines are DexFieldGuide.weakness's: "icon\tname  불 > 물  머리 90". */
final class DexWeaknessView extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint text = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private String[] lines = new String[0];
    private int shown;

    DexWeaknessView(Context context) {
        super(context); DexWindow.watch(this);
        DexGameIcons.loadMonsters(new Runnable() { public void run() { postInvalidate(); } });
    }
    private float dp(float n) { return n * getResources().getDisplayMetrics().density; }

    /** The lines (null or empty: nothing known for this quest, or no quest). */
    void set(String value) {
        String[] l = value == null || value.isEmpty() ? new String[0] : value.split("\n");
        if (java.util.Arrays.equals(l, lines)) return;
        lines = l; if (shown >= lines.length) shown = 0; invalidate();
    }

    private static int color(String element) {
        switch (element) {
            case "불": return 0xffff7a3c; case "물": return 0xff5ab4ff; case "번개": return 0xfff8e04a;
            case "얼음": return 0xffa8ecff; case "용": return 0xffc07aff; default: return 0xffffffff;
        }
    }
    private float draw(Canvas c, String s, float x, float y, float size, int col, Paint.Align a, float width) {
        text.setTextSize(size); text.setColor(col); text.setTextAlign(a); text.setFakeBoldText(true);
        String t = TextUtils.ellipsize(s, text, Math.max(0, width), TextUtils.TruncateAt.END).toString();
        c.drawText(t, x, y, text); return text.measureText(t);
    }

    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), in = dp(4);
        DexWindow.draw(c, paint, r, 0, 0, w, h, DexWindow.PANEL, getResources().getDisplayMetrics().density);
        if (lines.length == 0) {
            draw(c, "약점", w * .5f, h * .42f, Math.min(h * .2f, dp(14)), 0xfff0c668, Paint.Align.CENTER, w);
            draw(c, "퀘스트의 대형 몬스터", w * .5f, h * .7f, Math.min(h * .14f, dp(11)), 0xffb0a48a, Paint.Align.CENTER, w - 2 * in);
            return;
        }
        String line = lines[shown]; int tab = line.indexOf('\t'), icon = -1;
        if (tab > 0) { try { icon = Integer.parseInt(line.substring(0, tab)); } catch (NumberFormatException ignored) {} line = line.substring(tab + 1); }
        String[] p = line.split("  ");
        boolean many = lines.length > 1;
        float arrow = many ? Math.min(w * .07f, dp(14)) : 0, x0 = in + arrow, x1 = w - in - arrow;
        if (many) {
            float as = Math.min(h * .2f, dp(14));
            draw(c, "◀", in + arrow * .5f + dp(1), h * .5f + as * .36f, as, 0xfff8d058, Paint.Align.CENTER, arrow * 2);
            draw(c, "▶", w - in - arrow * .5f - dp(1), h * .5f + as * .36f, as, 0xfff8d058, Paint.Align.CENTER, arrow * 2);
        }
        // A two-line strip, the same height as one favourite row.
        float iconSize=Math.min(dp(32),h-2*in),ix=x0+dp(3),cy=h*.5f;
        Bitmap b=DexGameIcons.monster(icon);r.set(ix,cy-iconSize*.5f,ix+iconSize,cy+iconSize*.5f);
        if(b!=null){paint.setFilterBitmap(false);c.drawBitmap(b,null,r,paint);}
        float tx=ix+iconSize+dp(7),room=x1-tx,size=Math.min(dp(13),h*.23f);
        String title=p[0]+(many?"  "+(shown+1)+"/"+lines.length:"");
        draw(c,title,tx,h*.41f,size,0xffffffff,Paint.Align.LEFT,room);
        String elements=p.length>1?p[1].replace(" > "," › "):"";
        String detail=elements+(p.length>2?" · "+p[2]:"");
        draw(c,detail,tx,h*.72f,size*.9f,DexWindow.CREAM,Paint.Align.LEFT,room);
    }

    @Override public boolean onTouchEvent(MotionEvent e) {
        if (lines.length < 2) return e.getAction() == MotionEvent.ACTION_DOWN || e.getAction() == MotionEvent.ACTION_UP;
        if (e.getAction() == MotionEvent.ACTION_UP) {
            shown = (shown + (e.getX() < getWidth() * .5f ? lines.length - 1 : 1)) % lines.length;
            setAlpha(.4f); animate().alpha(1f).setDuration(160).start(); invalidate();
        }
        return true;
    }
}
