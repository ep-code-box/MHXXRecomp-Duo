package io.github.morerokk.mhgurecomp;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.Gravity;

/** A window as the game draws its own (its combination list's): a dark rim, the fill, a gold line inside, gold studs at
 *  the corners. The battle panel's pieces and pickers, the quest pages and the wish list all use it. */
final class DexWindow {
    static final int RIM = 0xff1b120a, GOLD = 0xffc9a44a;
    /** The colours around it: the screen behind the windows, a window, a button, a pressed or chosen one, the heading
     *  band, and the texts (gold headings, cream body). */
    static final int SCREEN = 0xff120c07, PANEL = 0xff2a1a0e, BUTTON = 0xff3a2414, LIT = 0xff7a5a1c, BAND = 0xff5a2418,
            TITLE = 0xfff0c668, CREAM = 0xffe6d8b0, DIM = 0xff9a8d78;
    static void draw(Canvas c, Paint p, RectF r, float x0, float y0, float x1, float y1, int fill, float density) {
        Paint.Style style = p.getStyle(); float stroke = p.getStrokeWidth();
        float in = 2 * density, s = 2.5f * density;
        p.setStyle(Paint.Style.FILL); p.setColor(RIM); r.set(x0, y0, x1, y1); c.drawRect(r, p);
        p.setColor(fill); r.set(x0 + in, y0 + in, x1 - in, y1 - in); c.drawRect(r, p);
        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(1.2f * density); p.setColor(GOLD); c.drawRect(r, p);
        p.setStyle(Paint.Style.FILL);
        float[][] at = {{x0 + in, y0 + in}, {x1 - in, y0 + in}, {x0 + in, y1 - in}, {x1 - in, y1 - in}};
        for (float[] a : at) { r.set(a[0] - s, a[1] - s, a[0] + s, a[1] + s); c.drawRect(r, p); }
        p.setStyle(style); p.setStrokeWidth(stroke);
    }
    private static int dp(float v, float density) { return (int)(v * density + .5f); }
    /** The same window as a view's background. */
    static Drawable drawable(int fill, float density) {
        GradientDrawable rim = new GradientDrawable(); rim.setColor(RIM);
        GradientDrawable body = new GradientDrawable(); body.setColor(fill); body.setStroke(Math.max(1, dp(1.2f, density)), GOLD);
        Drawable[] parts = new Drawable[6]; parts[0] = rim; parts[1] = body;
        for (int k = 0; k < 4; k++) { GradientDrawable stud = new GradientDrawable(); stud.setColor(GOLD); parts[2 + k] = stud; }
        LayerDrawable l = new LayerDrawable(parts);
        int in = dp(2, density), sz = dp(5, density); l.setLayerInset(1, in, in, in, in);
        for (int k = 0; k < 4; k++) {
            l.setLayerSize(2 + k, sz, sz);
            l.setLayerGravity(2 + k, (k % 2 == 0 ? Gravity.LEFT : Gravity.RIGHT) | (k < 2 ? Gravity.TOP : Gravity.BOTTOM));
            l.setLayerInset(2 + k, dp(.5f, density), dp(.5f, density), dp(.5f, density), dp(.5f, density));
        }
        return l;
    }
    /** A button: brown, lighter while pressed or when it is the chosen one. */
    static Drawable button(boolean chosen, float density) {
        StateListDrawable st = new StateListDrawable();
        st.addState(new int[]{android.R.attr.state_pressed}, drawable(LIT, density));
        st.addState(new int[]{}, drawable(chosen ? LIT : BUTTON, density));
        return st;
    }
    /** A heading as the game's: gold text on a dark red band with a gold edge. */
    static Drawable band(float density) {
        GradientDrawable d = new GradientDrawable(); d.setColor(BAND); d.setStroke(Math.max(1, dp(1, density)), GOLD); return d;
    }
}
