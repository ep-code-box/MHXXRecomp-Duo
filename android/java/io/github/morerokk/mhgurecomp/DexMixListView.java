package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.text.TextPaint;
import android.text.TextUtils;
import android.view.MotionEvent;
import android.view.View;
import java.util.Map;

/** The battle panel's combination picker, drawn as the game's own combination list (조합 목록): on the right the list
 *  by number, eight a page with the page turned by the arrows (◀ 6 / 23 ▶), a recipe the game doesn't show yet as
 *  "????????" and one whose materials are not in the pouch greyed; on the left (조합 소재) the chosen recipe's two
 *  materials and its result, with the number of each in the pouch, and the button that puts it on the panel. */
final class DexMixListView extends View {
    interface Host { String name(int item); void pick(int recipe); void close(); }
    private static final int ROWS = 8;
    private final Host host;
    private final Map<Integer, Integer> pouch;
    private final String known;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint text = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private int page, chosen = -1;
    // the places touched: the rows, the arrows, the register and close buttons (laid out by onDraw)
    private final RectF[] rows = new RectF[ROWS];
    private final RectF prev = new RectF(), next = new RectF(), put = new RectF(), close = new RectF();

    DexMixListView(Context context, Host host, Map<Integer, Integer> pouch, String known, int current) {
        super(context); this.host = host; this.pouch = pouch; this.known = known;
        for (int i = 0; i < ROWS; i++) rows[i] = new RectF();
        if (DexMixRecipes.is(current)) { chosen = current - DexMixRecipes.BASE; page = chosen / ROWS; }
        DexMixRecipes.load(new Runnable() { public void run() { postInvalidate(); } });
        DexGameIcons.load(new Runnable() { public void run() { postInvalidate(); } });
    }
    private float dp(float n) { return n * getResources().getDisplayMetrics().density; }
    private int pages() { return Math.max(1, (DexMixRecipes.count() + ROWS - 1) / ROWS); }
    private int have(int item) { Integer n = pouch.get(item); return n == null ? 0 : n; }
    private boolean makeable(int n) {
        int x = DexMixRecipes.first(n), y = DexMixRecipes.second(n);
        return x == y ? have(x) >= 2 : have(x) > 0 && have(y) > 0;
    }

    // a window of the game's: dark brown, a gold line inside a dark rim, gold corner studs
    private void frame(Canvas c, float x0, float y0, float x1, float y1, int fill) {
        paint.setStyle(Paint.Style.FILL); paint.setColor(0xff1b120a); r.set(x0, y0, x1, y1); c.drawRect(r, paint);
        paint.setColor(fill); r.set(x0 + dp(2), y0 + dp(2), x1 - dp(2), y1 - dp(2)); c.drawRect(r, paint);
        paint.setStyle(Paint.Style.STROKE); paint.setStrokeWidth(dp(1.2f)); paint.setColor(0xffc9a44a); c.drawRect(r, paint);
        paint.setStyle(Paint.Style.FILL); float s = dp(2.5f), in = dp(2);
        for (float[] p : new float[][]{{x0 + in, y0 + in}, {x1 - in, y0 + in}, {x0 + in, y1 - in}, {x1 - in, y1 - in}}) {
            r.set(p[0] - s, p[1] - s, p[0] + s, p[1] + s); c.drawRect(r, paint);
        }
    }
    private void icon(Canvas c, int item, float x, float y, float s, boolean lit) {
        Bitmap b = DexGameIcons.item(item);
        if (b == null) return;
        paint.setColorFilter(new PorterDuffColorFilter(DexGameIcons.itemColor(item), PorterDuff.Mode.MULTIPLY));
        paint.setAlpha(lit ? 255 : 120); paint.setFilterBitmap(true);
        r.set(x, y, x + s, y + s); c.drawBitmap(b, null, r, paint);
        paint.setColorFilter(null); paint.setAlpha(255);
    }
    private void line(Canvas c, String s, float x, float y, float width, float size, int color, Paint.Align align) {
        text.setTextSize(size); text.setColor(color); text.setTextAlign(align); text.setFakeBoldText(true);
        c.drawText(TextUtils.ellipsize(s, text, width, TextUtils.TruncateAt.END).toString(), x, y, text);
        text.setFakeBoldText(false);
    }
    // a material or result row of the left window: icon, name, the number in the pouch
    private void item(Canvas c, int item, float x0, float y0, float x1, float y1, boolean lit) {
        frame(c, x0, y0, x1, y1, 0xff3a2414);
        float h = y1 - y0, s = h * .7f, fs = Math.min(h * .42f, dp(15));
        if (item <= 0) { line(c, "－", x0 + h, y0 + h * .5f + fs * .35f, x1 - x0 - h, fs, 0xff8f7a5c, Paint.Align.LEFT); return; }
        icon(c, item, x0 + h * .2f, y0 + (h - s) * .5f, s, true);
        line(c, host.name(item), x0 + h * .2f + s + dp(4), y0 + h * .5f + fs * .35f, x1 - x0 - s - h, fs, lit ? 0xffffffff : 0xff9a8d78, Paint.Align.LEFT);
        line(c, "" + have(item), x1 - dp(8), y0 + h * .5f + fs * .35f, h * 2, fs, 0xffffffff, Paint.Align.RIGHT);
    }

    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), m = dp(4);
        paint.setStyle(Paint.Style.FILL); paint.setColor(0xf0120c07); c.drawRect(0, 0, w, h, paint);
        if (!DexMixRecipes.ready()) { line(c, "조합 목록을 읽는 중…", w * .5f, h * .5f, w, dp(14), 0xfff0c668, Paint.Align.CENTER); return; }
        float split = w * .42f;
        // ---- the left: the chosen recipe (조합 소재)
        float lx0 = m, lx1 = split - m, row = Math.min((h - 4 * m) / 6.2f, dp(40)), y = m;
        line(c, "조합 소재", lx0 + dp(6), y + row * .62f, lx1 - lx0, Math.min(row * .45f, dp(14)), 0xfff0c668, Paint.Align.LEFT); y += row * .85f;
        int x = chosen >= 0 ? DexMixRecipes.first(chosen) : 0, z = chosen >= 0 ? DexMixRecipes.second(chosen) : 0, res = chosen >= 0 ? DexMixRecipes.result(chosen) : 0;
        item(c, x, lx0, y, lx1, y + row, chosen >= 0 && have(x) > 0); y += row;
        line(c, "+", (lx0 + lx1) * .5f, y + row * .42f, row, row * .5f, 0xfff8d058, Paint.Align.CENTER); y += row * .55f;
        item(c, z, lx0, y, lx1, y + row, chosen >= 0 && have(z) > 0); y += row;
        line(c, "▼", (lx0 + lx1) * .5f, y + row * .42f, row, row * .42f, 0xfff8d058, Paint.Align.CENTER); y += row * .55f;
        item(c, res, lx0, y, lx1, y + row, true); y += row + m;
        float by = Math.max(y, h - m - 2 * row - m);
        put.set(lx0, by, lx1, by + row); close.set(lx0, by + row + m, lx1, by + 2 * row + m);
        frame(c, put.left, put.top, put.right, put.bottom, chosen >= 0 ? 0xff7a5a1c : 0xff3a2a1a);
        line(c, chosen >= 0 ? "패널에 등록" : "목록에서 조합을 고르세요", put.centerX(), put.centerY() + row * .15f, put.width() - dp(8), Math.min(row * .4f, dp(13)), chosen >= 0 ? 0xffffffff : 0xff9a8d78, Paint.Align.CENTER);
        frame(c, close.left, close.top, close.right, close.bottom, 0xff3a2414);
        line(c, "닫기", close.centerX(), close.centerY() + row * .15f, close.width(), Math.min(row * .4f, dp(13)), 0xffffffff, Paint.Align.CENTER);
        // ---- the right: the list (조합 목록), eight a page
        float rx0 = split + m, rx1 = w - m, head = Math.min(h * .11f, dp(34)), ry0 = m;
        frame(c, rx0, ry0, rx1, h - m, 0xff2a1a0e);
        paint.setColor(0xff5a2418); r.set(rx0 + dp(3), ry0 + dp(3), rx1 - dp(3), ry0 + head); c.drawRect(r, paint);
        float hs = Math.min(head * .5f, dp(15));
        line(c, "조합 목록", rx0 + dp(10), ry0 + head * .5f + hs * .45f, rx1 - rx0, hs, 0xffffffff, Paint.Align.LEFT);
        String pg = (page + 1) + " / " + pages();
        float px1 = rx1 - dp(8);
        next.set(px1 - head, ry0, px1, ry0 + head);
        text.setTextSize(hs); float pw = text.measureText(pg) + dp(16);
        prev.set(next.left - pw - head, ry0, next.left - pw, ry0 + head);
        line(c, "◀", prev.centerX(), prev.centerY() + hs * .4f, head, hs, 0xfff8d058, Paint.Align.CENTER);
        line(c, pg, next.left - pw * .5f, ry0 + head * .5f + hs * .4f, pw, hs, 0xffffffff, Paint.Align.CENTER);
        line(c, "▶", next.centerX(), next.centerY() + hs * .4f, head, hs, 0xfff8d058, Paint.Align.CENTER);
        float top = ry0 + head + dp(2), rh = (h - m - dp(4) - top) / ROWS, fs = Math.min(rh * .45f, dp(15));
        for (int i = 0; i < ROWS; i++) {
            int n = page * ROWS + i; float y0 = top + i * rh; rows[i].set(rx0 + dp(3), y0, rx1 - dp(3), y0 + rh);
            if (n >= DexMixRecipes.count()) continue;
            boolean shown = DexMixRecipes.known(known, n), lit = shown && makeable(n);
            if (n == chosen) { paint.setColor(0xffb08a1e); c.drawRect(rows[i], paint); }
            paint.setColor(0x40c9a44a); c.drawRect(rows[i].left, y0 + rh - dp(1), rows[i].right, y0 + rh, paint);
            int col = n == chosen ? 0xffffffff : lit ? 0xffffffff : 0xff8a7e6c;
            line(c, String.format(java.util.Locale.ROOT, "%03d", n + 1), rows[i].left + dp(8), y0 + rh * .5f + fs * .38f, rh * 3, fs, col, Paint.Align.LEFT);
            float ix = rows[i].left + dp(8) + fs * 2.6f, is = rh * .78f;
            if (!shown) { line(c, "? ? ? ? ? ? ? ?", ix + is + dp(6), y0 + rh * .5f + fs * .38f, rows[i].right - ix, fs, col, Paint.Align.LEFT); continue; }
            int item = DexMixRecipes.result(n);
            icon(c, item, ix, y0 + (rh - is) * .5f, is, lit || n == chosen);
            line(c, host.name(item), ix + is + dp(6), y0 + rh * .5f + fs * .38f, rows[i].right - ix - is - dp(10), fs, col, Paint.Align.LEFT);
        }
    }

    @Override public boolean onTouchEvent(MotionEvent e) {
        if (e.getAction() != MotionEvent.ACTION_UP) return true;
        float x = e.getX(), y = e.getY();
        if (close.contains(x, y)) { host.close(); return true; }
        if (put.contains(x, y)) { if (chosen >= 0) host.pick(chosen); return true; }
        if (prev.contains(x, y)) { page = (page + pages() - 1) % pages(); invalidate(); return true; }
        if (next.contains(x, y)) { page = (page + 1) % pages(); invalidate(); return true; }
        for (int i = 0; i < ROWS; i++) if (rows[i].contains(x, y)) {
            int n = page * ROWS + i;
            if (n < DexMixRecipes.count() && DexMixRecipes.known(known, n)) { chosen = n; invalidate(); }
            return true;
        }
        return true;
    }
}
