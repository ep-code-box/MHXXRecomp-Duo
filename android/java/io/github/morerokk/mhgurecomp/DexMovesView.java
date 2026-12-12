package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

/** The Prowler's equipped support moves, in the right column where a hunter has the Hunter Arts: each with the game's
 *  icon (DexGameIcons, its shape and colour from spt_act_base) and name; a touch selects it on the support bar (as
 *  the favourites do), the one selected lit. */
final class DexMovesView extends View {
    interface Pick { void pick(int move); }
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), text = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private int[] moves = new int[0];
    private int selected;
    private boolean hadIcons;
    private final Pick pick;

    DexMovesView(Context c, Pick pick) {
        super(c);
        this.pick = pick;
        text.setTypeface(Typeface.DEFAULT_BOLD);
        DexGameIcons.load(new Runnable() { public void run() { postInvalidate(); } });
    }
    void update(int[] value, int now) {
        boolean icons = DexGameIcons.ready();
        if (java.util.Arrays.equals(value, moves) && now == selected && icons == hadIcons) return;
        hadIcons = icons;
        moves = value; selected = now; invalidate();
    }
    private int rows() { return Math.max(1, (moves.length + 1) / 2); }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (e.getActionMasked() == MotionEvent.ACTION_UP && moves.length > 0) {
            int col = e.getX() < getWidth() / 2f ? 0 : 1, row = (int) (e.getY() / (getHeight() / (float) rows()));
            int i = row * 2 + col;
            if (i >= 0 && i < moves.length) pick.pick(moves[i]);
        }
        return true;
    }
    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), pad = w * .03f;
        DexWindow.draw(c, fill, r, 0, 0, w, h, DexWindow.PANEL, getResources().getDisplayMetrics().density);
        if (moves.length == 0) {
            text.setColor(0xffe6d8b0); text.setTextSize(w * .09f); text.setTextAlign(Paint.Align.CENTER);
            c.drawText("서포트 행동", w / 2, h / 2, text); return;
        }
        int rows = rows();
        float cw = (w - pad * 2) / 2, ch = (h - pad * 2) / rows;
        for (int i = 0; i < moves.length; i++) {
            float x0 = pad + (i % 2) * cw, y0 = pad + (i / 2) * ch;
            r.set(x0 + 2, y0 + 2, x0 + cw - 2, y0 + ch - 2);
            boolean on = moves[i] == selected;
            fill.setStyle(Paint.Style.FILL); fill.setColor(on ? 0xffb08a1e : DexWindow.BUTTON); c.drawRoundRect(r, pad, pad, fill);
            fill.setStyle(Paint.Style.STROKE); fill.setStrokeWidth(1f); fill.setColor(on ? 0xfff8d058 : 0x80c9a44a); c.drawRoundRect(r, pad, pad, fill); fill.setStyle(Paint.Style.FILL);
            float icon = Math.min(cw * .62f, ch * .62f), ix = x0 + (cw - icon) / 2, iy = y0 + ch * .06f;
            Bitmap b = DexGameIcons.shape(DexProwlerMoves.shape(moves[i]));
            if (b != null) {
                fill.setColorFilter(new PorterDuffColorFilter(DexProwlerMoves.color(moves[i]), PorterDuff.Mode.MULTIPLY));
                r.set(ix, iy, ix + icon, iy + icon); c.drawBitmap(b, null, r, fill); fill.setColorFilter(null);
            }
            String name = DexProwlerMoves.name(moves[i]);
            float ts = Math.min(ch * .2f, cw * .17f);
            text.setTextSize(ts); text.setColor(0xffffffff); text.setTextAlign(Paint.Align.CENTER);
            while (name.length() > 1 && text.measureText(name) > cw - 8) name = name.substring(0, name.length() - 1);
            c.drawText(name, x0 + cw / 2, y0 + ch - ch * .1f, text);
        }
    }
}
