package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

/** The hunting horn's songs in the lower screen's middle 2x2 cells, in place of the map while a horn is ours: the
 *  songs its three notes can play (the game's table\fueMusicScData), each effect's name (fueMusicInfData_jpn, Korean
 *  through the patch's font) and, for the effects on now, the seconds left. The idea, the effect -> slot
 *  table and the player fields come from the "Hunting Horn Melodies HUD" mod by Alixknd (MHGU,
 *  https://gamebanana.com/mods/739370); this view is a reimplementation, the mod itself is not included. */
final class DexHornView extends View {
    // the notes' colours as the game shows them: 1 white, 2 purple, 3 red, 4 blue, 5 green, 6 yellow, 7 light blue, 8 orange
    private static final int[] NOTE = {0, 0xfff4f4f4, 0xffb05ad8, 0xffe8413c, 0xff3c74e8, 0xff3fbf4a, 0xfff2d23a, 0xff5fd7ef, 0xfff29230};
    // effect -> {the buff slot (-1: instant), its value when first played, its value when played again} (the mod's table)
    private static final int[][] SLOT = {{0,1,2},{1,1,2},{1,5,6},{2,1,2},{2,5,6},{3,30,30},{3,40,40},{3,50,50},{4,1,2},{4,3,4},
        {4,5,6},{5,1,2},{5,5,6},{6,1,2},{-1,0,0},{-1,0,0},{-1,0,0},{-1,0,0},{-1,0,0},{-1,0,0},{7,1,2},{7,5,6},{8,1,2},{9,1,2},
        {10,1,2},{11,1,2},{11,5,6},{12,1,2},{13,1,2},{14,1,2},{15,1,2},{16,1,2},{16,5,6},{17,1,2},{17,5,6},{18,1,2},{18,5,6},
        {19,1,2},{19,5,6},{20,1,2},{20,5,6},{-1,0,0},{26,1,2},{21,1,2},{1,1,2},{22,1,2},{23,1,2},{27,1,2},{24,1,2},{25,1,2},
        {11,1,2},{28,1,2}};
    private static int[][] songs;      // {note1..note4 (0 = none), effect}
    private static String[] effects;   // the effects' names
    private static String[] info1, info2;  // what each does at its first level, and what playing it again adds
    private static boolean loading;
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), text = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private final Path stem = new Path();
    private int[] state;               // nativeHorn(): notes[3], slot values[29], seconds[29]
    private final List<int[]> playable = new ArrayList<>();
    private int[][] builtFrom;
    private boolean hadIcons;

    DexHornView(Context c) {
        super(c);
        text.setTypeface(Typeface.DEFAULT_BOLD);
        load();
        DexGameIcons.load(null);
    }
    private static synchronized void load() {
        if (songs != null || loading) return;
        loading = true;
        new Thread(new Runnable() { public void run() {
            try {
                byte[] arc = DexText.read(MHGUActivity.nativeDexTextPath(18, false));
                byte[] sc = DexText.member(arc, "table\\fueMusicScData");
                int n = DexText.u32(sc, 4);
                if (n <= 0 || n > 200 || 8 + 5L * n > sc.length) throw new java.io.IOException("fueMusicScData");
                int[][] s = new int[n][5];
                for (int i = 0; i < n; i++) for (int k = 0; k < 5; k++) s[i][k] = sc[8 + 5 * i + k] & 255;
                // (the table keeps a song's notes last first - as the game compares them with the notes played, latest
                // first): turned round here into the order they are played
                for (int[] song : s) { int len = 0; while (len < 4 && song[len] != 0) len++;
                    for (int a = 0, b = len - 1; a < b; a++, b--) { int t = song[a]; song[a] = song[b]; song[b] = t; } }
                String[] names = null;
                try {
                    Map<Integer, String> font = DexText.fontMap(arc);
                    names = DexText.names(MHGUActivity.nativeDexTextPath(20, false), MHGUActivity.nativeDexTextPath(20, true), font);
                } catch (Exception ignored) {}
                String[] e = new String[SLOT.length], d1 = new String[SLOT.length], d2 = new String[SLOT.length];
                for (int i = 0; i < e.length; i++) {
                    e[i] = names != null && 3 * i < names.length ? names[3 * i] : "효과 " + i;
                    d1[i] = names != null && 3 * i + 1 < names.length ? clean(names[3 * i + 1]) : "";
                    d2[i] = names != null && 3 * i + 2 < names.length ? clean(names[3 * i + 2]) : "";
                }
                synchronized (DexHornView.class) { effects = e; info1 = d1; info2 = d2; songs = s; }
            } catch (Exception ignored) {
            } finally { synchronized (DexHornView.class) { loading = false; } }
        }}, "MHXX-horn-songs").start();
    }
    private static String clean(String t) { return t == null ? "" : t.replace('\n', ' ').replace("\r", "").trim(); }
    /** The latest nativeHorn() (null: no horn). Returns whether there is one. */
    boolean update(int[] value) {
        if (songs == null) load();
        boolean changed = value == null ? state != null : state == null || !java.util.Arrays.equals(value, state);
        state = value;
        int[][] s; synchronized (DexHornView.class) { s = songs; }
        if (s != builtFrom) changed = true;  // (the tables came after the last look)
        boolean icons = DexGameIcons.ready();
        if (icons != hadIcons) { hadIcons = icons; changed = true; }  // (the game's note came: drawn with it)
        if (changed) { builtFrom = s; rebuild(); invalidate(); }
        return value != null;
    }
    private void rebuild() {
        playable.clear();
        int[][] s; synchronized (DexHornView.class) { s = songs; }
        if (state == null || s == null) return;
        for (int[] song : s) {
            boolean ok = song[0] != 0 && song[4] < SLOT.length;
            for (int k = 0; k < 4 && ok; k++) ok = song[k] == 0 || song[k] == state[0] || song[k] == state[1] || song[k] == state[2];
            if (ok) playable.add(song);
        }
    }
    // nativeHorn()'s parts: notes[3], levels[29], seconds[29], played[4] (the latest first), full[29], frames[29]
    // the most songs a horn's three notes play (table\fueMusicScData, MHXX 1.5.1): the rows' height is set for these
    private static final int MAX_SONGS = 8;
    private static final int LEVEL = 3, SECONDS = 32, PLAYED = 61, FULL = 65, FRAMES = 94;
    // the effect's level on now: 0 off, 1 first, 2 played again (encore)
    private int level(int effect) {
        if (state == null || effect >= SLOT.length || state.length < FRAMES + 29) return 0;
        int[] e = SLOT[effect];
        if (e[0] < 0) return 0;
        int v = state[LEVEL + e[0]];
        if (v == 0 || state[SECONDS + e[0]] <= 0 || (v != e[1] && v != e[2])) return 0;
        return v == e[2] && e[2] != e[1] ? 2 : 1;
    }
    private boolean twoLevels(int effect) { return effect < SLOT.length && SLOT[effect][0] >= 0 && SLOT[effect][1] != SLOT[effect][2]; }
    // how much of the effect's time is left, 0..1
    private float part(int effect) {
        int slot = SLOT[effect][0], left = state[FRAMES + slot], full = state[FULL + slot];
        if (full <= 0) return 1f;
        float f = left <= full * 1.01f ? (float) left / full : left / 60f / full;  // (frames, or seconds)
        return Math.max(0f, Math.min(1f, f));
    }
    // how many of the song's notes the last ones played match, from its start (as the game's own check does)
    private int played(int[] song) {
        if (state == null || state.length < FRAMES) return 0;
        int n = 0; while (n < 4 && song[n] != 0) n++;
        for (int k = n; k > 0; k--) {
            boolean ok = true;
            for (int u = 0; u < k && ok; u++) ok = state[PLAYED + k - 1 - u] == song[u];
            if (ok) return k;
        }
        return 0;
    }
    @Override public boolean onTouchEvent(MotionEvent e) { return true; }  // (over the map: nothing under it is pressed)
    private final android.graphics.Rect src = new android.graphics.Rect();
    private final android.graphics.PorterDuffColorFilter[] tint = new android.graphics.PorterDuffColorFilter[NOTE.length];
    // a note: the game's own note icon tinted with its colour (as the game shows it), else a drawn one
    private final android.graphics.ColorFilter glow = new android.graphics.PorterDuffColorFilter(0xc0ffd84a, android.graphics.PorterDuff.Mode.SRC_IN);
    private void note(Canvas c, float x, float y, float size, int n) { note(c, x, y, size, n, false); }
    // lit: a note of the song already played - a thin yellow edge round the note's own shape
    private void note(Canvas c, float x, float y, float size, int n, boolean lit) {
        android.graphics.Bitmap b = DexGameIcons.note();
        if (b != null && n > 0 && n < NOTE.length) {
            if (tint[n] == null) tint[n] = new android.graphics.PorterDuffColorFilter(NOTE[n], android.graphics.PorterDuff.Mode.MULTIPLY);
            float hh = size * 1.05f, ww = hh * b.getWidth() / b.getHeight();
            fill.setStyle(Paint.Style.FILL); fill.setFilterBitmap(true);
            if (lit) {
                float e = Math.max(1.5f, size * .06f); fill.setColorFilter(glow);
                for (int k = 0; k < 8; k++) {
                    float dx = (float) Math.cos(k * Math.PI / 4) * e, dy = (float) Math.sin(k * Math.PI / 4) * e;
                    r.set(x - ww * .5f + dx, y - hh * .5f + dy, x + ww * .5f + dx, y + hh * .5f + dy); c.drawBitmap(b, null, r, fill);
                }
            }
            r.set(x - ww * .5f, y - hh * .5f, x + ww * .5f, y + hh * .5f);
            fill.setColorFilter(tint[n]);
            c.drawBitmap(b, null, r, fill);
            fill.setColorFilter(null);
            return;
        }
        float rad = size * .32f;
        fill.setStyle(Paint.Style.FILL); fill.setColor(NOTE[n]);
        c.drawOval(x - rad * 1.15f, y + size * .18f - rad, x + rad * .85f, y + size * .18f + rad * .8f, fill);
        fill.setStrokeWidth(Math.max(1f, size * .1f));
        c.drawRect(x + rad * .55f, y - size * .45f, x + rad * .85f, y + size * .2f, fill);
        stem.reset(); stem.moveTo(x + rad * .85f, y - size * .45f); stem.lineTo(x + rad * 1.9f, y - size * .15f); stem.lineTo(x + rad * .85f, y - size * .1f); stem.close();
        c.drawPath(stem, fill);
        fill.setStyle(Paint.Style.STROKE); fill.setColor(0xff2b1e10); fill.setStrokeWidth(Math.max(1f, size * .05f));
        c.drawOval(x - rad * 1.15f, y + size * .18f - rad, x + rad * .85f, y + size * .18f + rad * .8f, fill);
    }
    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), pad = w * .025f;
        // the panel: a window of the game's (its combination list's): dark brown, a gold line inside a dark rim
        DexWindow.draw(c, fill, r, 0, 0, w, h, DexWindow.PANEL, getResources().getDisplayMetrics().density);
        if (state == null) return;
        float head = pad * .5f;  // (no title band: the rows take the whole window; the songs light the notes played)
        int n = playable.size();
        if (n == 0) { text.setTextAlign(Paint.Align.LEFT); text.setColor(0xffe6d8b0); text.setTextSize(h * .07f); c.drawText(songs == null ? "선율 표를 읽는 중" : "선율 없음", pad * 2, head + h * .12f, text); return; }
        // rows: one each; an effect on now is its own row filled from the left as far as its time left goes (a
        // see-through gauge), its time at the right
        float unit = 1f, need = playable.size();
        float top = head + pad * .4f, room = h - top - pad * .4f;
        int cols = 1;
        if (cols == 2) { need = 0; float colNeed = 0; for (int i = 0; i < n; i++) { colNeed += level(playable.get(i)[4]) > 0 ? 2.25f : 1f; if (i == (n + 1) / 2 - 1) { need = colNeed; colNeed = 0; } } need = Math.max(need, colNeed); }
        float rowH = room / Math.max(MAX_SONGS, need), colW = (w - pad * 2) / cols;
        float y = top, x0 = pad; int perCol = cols == 2 ? (n + 1) / 2 : n;
        for (int i = 0; i < n; i++) {
            if (cols == 2 && i == perCol) { y = top; x0 = pad + colW; }
            int[] s = playable.get(i);
            int lv = level(s[4]), got = played(s), len = 0; while (len < 4 && s[len] != 0) len++;
            float hh = rowH;
            r.set(x0 + 1, y + 1, x0 + colW - 2, y + hh - 1);
            if (lv > 0) {  // the time left: the row filled from the left, see-through, over a darker whole
                fill.setStyle(Paint.Style.FILL); fill.setColor(0x40000000); c.drawRoundRect(r, rowH * .2f, rowH * .2f, fill);
                float right = r.left + (r.right - r.left) * Math.max(0f, Math.min(1f, part(s[4])));
                c.save(); c.clipRect(r.left, r.top, right, r.bottom);
                fill.setColor(lv == 2 ? 0x70e8a020 : 0x60f2d23a); c.drawRoundRect(r, rowH * .2f, rowH * .2f, fill); c.restore();
            }
            if (got == len) { fill.setStyle(Paint.Style.STROKE); fill.setStrokeWidth(Math.max(2f, rowH * .08f)); fill.setColor(0xfff8d058); c.drawRoundRect(r, rowH * .2f, rowH * .2f, fill); }
            float cy = y + rowH * .5f, nsz = rowH * .7f, x = x0 + nsz * .55f;
            for (int k = 0; k < len; k++) {
                note(c, x, cy, nsz, s[k], k < got); x += nsz * .74f;
            }
            float dens = getResources().getDisplayMetrics().density;
            float tx = x0 + nsz * .55f + 4 * nsz * .74f, tsz = Math.min(Math.min(rowH * .46f, 14f * dens), colW * .1f);  // (the menus' size)
            // the level dots: one per level the effect has, filled while on (playing it again: both)
            float dot = tsz * .22f, dx = x0 + colW - 6 - dot;
            if (twoLevels(s[4]) || SLOT[s[4]][0] >= 0) {
                int dots = twoLevels(s[4]) ? 2 : 1;
                for (int d = dots - 1; d >= 0; d--) {
                    fill.setStyle(d < lv ? Paint.Style.FILL : Paint.Style.STROKE); fill.setStrokeWidth(Math.max(1f, dot * .35f)); fill.setColor(0xfff8d058);
                    c.drawCircle(dx, cy, dot, fill); dx -= dot * 2.8f;
                }
            }
            String name = effects != null && s[4] < effects.length ? effects[s[4]] : "";
            text.setTextSize(tsz); text.setColor(0xffffffff); text.setTextAlign(Paint.Align.LEFT);
            boolean under = info1 != null && s[4] < info1.length && info1[s[4]].length() > 0;
            float keep = lv > 0 ? Math.max(9f * dens, tsz * .85f) * 2.6f : 0;  // (room for its time)
            c.drawText(fit(name, dx - tx - 4 - keep), tx, under ? y + rowH * .42f : cy + tsz * .36f, text);
            // what it does, small, under its name
            if (under) {
                float isz = Math.min(rowH * .33f, 11f * dens); text.setTextSize(isz); text.setColor(0xffb8a57c);
                c.drawText(fit(info1[s[4]], dx - tx - 4 - keep), tx, y + rowH * .84f, text);
            }
            if (lv > 0) {  // its time, at the right before the level dots
                int sec = state[SECONDS + SLOT[s[4]][0]];
                String time = (sec / 60) + ":" + String.format(java.util.Locale.ROOT, "%02d", sec % 60);
                text.setTextSize(Math.max(9f * dens, tsz * .85f)); text.setTextAlign(Paint.Align.RIGHT); text.setColor(0xfffff0b0);
                c.drawText(time, dx - dot - 4, cy + tsz * .32f, text); text.setTextAlign(Paint.Align.LEFT);
            }
            y += hh;
        }
    }
    private String fit(String t, float room) {
        if (room <= 0 || text.measureText(t) <= room) return t;
        String shown = t;
        while (shown.length() > 1 && text.measureText(shown + "…") > room) shown = shown.substring(0, shown.length() - 1);
        return shown + "…";
    }
}
