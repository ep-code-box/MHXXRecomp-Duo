package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.text.TextPaint;
import android.text.TextUtils;
import android.view.View;

/** Outside a quest, where the battle panel's Hunter Arts are: the arts equipped now (read from the game), each a Hunter
 *  Art's bar as the quest's HUD draws it (the game's own frame and plate) with its name, in the rows the quest's own
 *  Hunter Arts take - packed to the bottom as the game's HUD has them. */
final class DexArtsView extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint text = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private final ColorFilter black = new PorterDuffColorFilter(0xff000000, PorterDuff.Mode.SRC_IN);
    private String[] shown = new String[0];

    DexArtsView(Context context) {
        super(context);DexWindow.watch(this);
        DexGameIcons.loadArtBar(new Runnable() { public void run() { postInvalidate(); } });
    }

    /** The names of the arts equipped, in the game's order (empty: none, or not known). */
    void set(String[] names) {
        String[] n = names == null ? new String[0] : names;
        if (java.util.Arrays.equals(n, shown)) return;
        shown = n; invalidate();
    }
    boolean any() { return shown.length > 0; }

    // (the bar in the HUD's own units: the frame 234 x 24, the gauge in it at 21..213 x 9..15, the plate 208 x 23 under
    // it from 13, 17 - as the quest's HUD puts them, seen 2026-12-06 beside the game's own; the name as big as the game's)
    @Override protected void onDraw(Canvas c) {
        Bitmap frame = DexGameIcons.artFrame(), plate = DexGameIcons.artPlate();
        float w = getWidth(), h = getHeight(), gap=4*getResources().getDisplayMetrics().density, row = (h-2*gap) / 3f;
        for (int i = 0; i < 3; i++) {
            float y0 = (row+gap) * i, bw = w * .92f, bh = row * .9f;
            DexWindow.draw(c,paint,r,0,y0,w,y0+row,DexWindow.PANEL,getResources().getDisplayMetrics().density);
            int index=i-(3-Math.min(shown.length,3));
            if(index<0)continue; // Keep the empty card frame without a name, gauge or action.
            float k = Math.min(bw / 234f, bh / 40f), left = (w - 234f * k) * .5f, top = y0 + (row - 40f * k) * .5f;
            paint.setFilterBitmap(false); paint.setStyle(Paint.Style.FILL);
            if (frame != null && plate != null) {
                paint.setColorFilter(black); paint.setAlpha(255);
                r.set(left, top, left + 234f * k, top + 24f * k); c.drawBitmap(frame, null, r, paint);
                paint.setColorFilter(null); paint.setColor(0xff5a5a5a);
                r.set(left + 21f * k, top + 9f * k, left + 213f * k, top + 15f * k); c.drawRect(r, paint);
                paint.setAlpha(215);
                r.set(left + 13f * k, top + 17f * k, left + 221f * k, top + 40f * k); c.drawBitmap(plate, null, r, paint);
                paint.setAlpha(255);
            } else {
                paint.setColor(0xe0100c08); r.set(left + 13f * k, top + 17f * k, left + 221f * k, top + 40f * k); c.drawRect(r, paint);
            }
            float size = 20f * k, cx = left + 117f * k, cy = top + 28.5f * k + size * .36f;
            text.setTextSize(size); text.setFakeBoldText(true); text.setTextAlign(Paint.Align.CENTER);
            String s = TextUtils.ellipsize(shown[index], text, 190f * k, TextUtils.TruncateAt.END).toString();
            text.setColor(0xff000000); c.drawText(s, cx + k, cy + k, text);
            text.setColor(0xffffffff); c.drawText(s, cx, cy, text);
        }
    }
}
