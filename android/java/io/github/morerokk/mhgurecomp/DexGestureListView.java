package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.text.TextPaint;
import android.view.MotionEvent;
import android.view.View;

/** The gesture picker, drawn as the game's own list (액션): eight a page, the page turned by the arrows, a gesture
 *  registered by a tap; 닫기 below. */
final class DexGestureListView extends View {
    interface Host { void pick(int gesture); void close(); }
    private static final int ROWS = 8;
    private final Host host;
    private final int current;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint text = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF(), prev = new RectF(), next = new RectF(), close = new RectF();
    private final RectF[] rows = new RectF[ROWS];
    private int page;

    DexGestureListView(Context context, Host host, int current) {
        super(context); DexWindow.watch(this); this.host = host; this.current = current;
        for (int i = 0; i < ROWS; i++) rows[i] = new RectF();
        if (DexGestures.is(current)) page = (current - DexGestures.BASE - 1) / ROWS;
    }
    private float dp(float n) { return n * getResources().getDisplayMetrics().density; }
    private int pages() { return (DexGestures.NAMES.length + ROWS - 1) / ROWS; }
    private void line(Canvas c, String s, float x, float y, float size, int color, Paint.Align a) {
        text.setTextSize(size); text.setColor(color); text.setTextAlign(a); text.setFakeBoldText(true); c.drawText(s, x, y, text); text.setFakeBoldText(false);
    }
    // the game's gesture mark: a figure, its arms up
    static void figure(Canvas c, Paint p, float x, float y, float s, int color) {
        p.setColor(color); p.setStyle(Paint.Style.FILL);
        c.drawCircle(x + s * .5f, y + s * .18f, s * .13f, p);
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(s * .11f); p.setStrokeCap(Paint.Cap.ROUND);
        c.drawLine(x + s * .5f, y + s * .34f, x + s * .5f, y + s * .66f, p);
        c.drawLine(x + s * .5f, y + s * .40f, x + s * .22f, y + s * .22f, p); c.drawLine(x + s * .5f, y + s * .40f, x + s * .78f, y + s * .22f, p);
        c.drawLine(x + s * .5f, y + s * .66f, x + s * .30f, y + s * .92f, p); c.drawLine(x + s * .5f, y + s * .66f, x + s * .70f, y + s * .92f, p);
        p.setStyle(Paint.Style.FILL); p.setStrokeCap(Paint.Cap.BUTT);
    }
    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), m = dp(4), d = getResources().getDisplayMetrics().density;
        paint.setStyle(Paint.Style.FILL); paint.setColor(0xf0120c07); c.drawRect(0, 0, w, h, paint);
        float bh = Math.min(h * .12f, dp(38)), x0 = w * .2f, x1 = w * .8f, y1 = h - m - bh - m;
        DexWindow.draw(c, paint, r, x0, m, x1, y1, DexWindow.PANEL, d);
        float head = Math.min(h * .11f, dp(34)), hs = Math.min(head * .5f, dp(15));
        paint.setColor(0xff5a2418); r.set(x0 + dp(3), m + dp(3), x1 - dp(3), m + head); c.drawRect(r, paint);
        line(c, "액션", x0 + dp(10), m + head * .5f + hs * .4f, hs, 0xffffffff, Paint.Align.LEFT);
        String pg = (page + 1) + " / " + pages();
        next.set(x1 - dp(8) - head, m, x1 - dp(8), m + head);
        text.setTextSize(hs); float pw = text.measureText(pg) + dp(16);
        prev.set(next.left - pw - head, m, next.left - pw, m + head);
        line(c, "◀", prev.centerX(), prev.centerY() + hs * .4f, hs, 0xfff8d058, Paint.Align.CENTER);
        line(c, pg, next.left - pw * .5f, m + head * .5f + hs * .4f, hs, 0xffffffff, Paint.Align.CENTER);
        line(c, "▶", next.centerX(), next.centerY() + hs * .4f, hs, 0xfff8d058, Paint.Align.CENTER);
        float top = m + head + dp(2), rh = (y1 - dp(4) - top) / ROWS, fs = Math.min(rh * .5f, dp(15));
        for (int i = 0; i < ROWS; i++) {
            int n = page * ROWS + i + 1; float yy = top + i * rh; rows[i].set(x0 + dp(3), yy, x1 - dp(3), yy + rh);
            if (n > DexGestures.NAMES.length) continue;
            boolean on = DexGestures.BASE + n == current;
            if (on) { paint.setColor(0xffb08a1e); c.drawRect(rows[i], paint); }
            paint.setColor(0x40c9a44a); c.drawRect(rows[i].left, yy + rh - dp(1), rows[i].right, yy + rh, paint);
            float is = rh * .78f; figure(c, paint, rows[i].left + dp(8), yy + (rh - is) * .5f, is, 0xffffffff);
            line(c, DexGestures.NAMES[n - 1], rows[i].left + dp(14) + is, yy + rh * .5f + fs * .38f, fs, 0xffffffff, Paint.Align.LEFT);
        }
        close.set(x0, h - m - bh, x1, h - m);
        DexWindow.draw(c, paint, r, close.left, close.top, close.right, close.bottom, DexWindow.BUTTON, d);
        line(c, "닫기", close.centerX(), close.centerY() + bh * .15f, Math.min(bh * .4f, dp(13)), 0xffffffff, Paint.Align.CENTER);
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (e.getAction() != MotionEvent.ACTION_UP) return true;
        float x = e.getX(), y = e.getY();
        if (close.contains(x, y)) { host.close(); return true; }
        if (prev.contains(x, y)) { page = (page + pages() - 1) % pages(); invalidate(); return true; }
        if (next.contains(x, y)) { page = (page + 1) % pages(); invalidate(); return true; }
        for (int i = 0; i < ROWS; i++) if (rows[i].contains(x, y)) {
            int n = page * ROWS + i + 1;
            if (n <= DexGestures.NAMES.length) host.pick(DexGestures.BASE + n);
            return true;
        }
        return true;
    }
}
