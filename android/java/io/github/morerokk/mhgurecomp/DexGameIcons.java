package io.github.morerokk.mhgurecomp;

import android.graphics.Bitmap;
import java.util.HashMap;
import java.util.Map;

/** The game's own icon atlas (resident.arc GUI\99_texture\HD_cmn_icon_GSM_NOMIP, from the player's files): grey
 *  icons the game tints with an item's colour. The item shapes are 48 px cells from y 416, ten a row (shape s at
 *  column s % 10, row s / 10); the horn's note is in the narrow column at the right. Loaded once, off the UI thread. */
final class DexGameIcons {
    static native int[] nativeAtlas(String arc);
    private static Bitmap atlas;
    private static boolean loading;
    private static long tried;  // (a failed load: the game's files may not be there yet, at the app's start; tried again later)
    private static final Map<Integer, Bitmap> cells = new HashMap<>();
    // each item's icon shape and colour (table\itemData +16, +17: a cell of the atlas, tinted from this palette)
    private static int[] itemShape, itemColor;
    private static final int[] PALETTE = {0xffffffff,0xfff85858,0xff70c888,0xff90b0f8,0xfff8d058,0xffb890c0,0xff98d8f0,0xfff89858,
        0xffe890a0,0xffc6f29f,0xffa0a0a0,0xffe2a626,0xff5cccff,0xff639929,0xffaa3c3c,0xff4066bb,0xff803a8e};

    /** Starts the load (once); done runs on the loading thread when the atlas is there. */
    static void load(final Runnable done) {
        synchronized (DexGameIcons.class) {
            if (atlas != null) { if (done != null) done.run(); return; }
            if (loading || System.currentTimeMillis() - tried < 3000) return;
            loading = true; tried = System.currentTimeMillis();
        }
        new Thread(new Runnable() { public void run() {
            Bitmap b = null;
            try {
                byte[] d = DexText.member(DexText.read(MHGUActivity.nativeDexTextPath(18, false)), "table\\itemData");
                int n = DexText.u32(d, 4);
                int[] sh = new int[Math.max(0, n)], co = new int[Math.max(0, n)];
                for (int i = 0; i < n && 8 + 44L * (i + 1) <= d.length; i++) {
                    sh[i] = d[8 + 44 * i + 16] & 255; int c = d[8 + 44 * i + 17] & 255;
                    co[i] = c < PALETTE.length ? PALETTE[c] : 0xffffffff;
                }
                synchronized (DexGameIcons.class) { itemShape = sh; itemColor = co; }
            } catch (Throwable error) { android.util.Log.w("MHXXDex", "item icons: " + error); }
            try {
                int[] a = nativeAtlas(MHGUActivity.nativeDexTextPath(18, false));
                if (a != null && a.length >= 2 && a[0] > 0 && a[1] > 0 && a.length == 2 + a[0] * a[1])
                    b = Bitmap.createBitmap(a, 2, a[0], a[0], a[1], Bitmap.Config.ARGB_8888);
            } catch (Throwable error) { android.util.Log.w("MHXXDex", "game icons: " + error); }
            synchronized (DexGameIcons.class) { atlas = b; loading = false; }
            if (b != null && done != null) done.run();
        }}, "MHXX-game-icons").start();
    }
    private static synchronized Bitmap crop(int key, int x, int y, int w, int h) {
        Bitmap c = cells.get(key);
        if (c == null && atlas != null && x >= 0 && y >= 0 && x + w <= atlas.getWidth() && y + h <= atlas.getHeight()) {
            c = Bitmap.createBitmap(atlas, x, y, w, h);
            cells.put(key, c);
        }
        return c;
    }
    static synchronized boolean ready() { return atlas != null; }

    // the monsters' icons: two sheets of 72 px cells, seven a row, in the order of the game's monster names (sheet 0
    // the first 98); read once, off the UI thread, done run when they are there
    // A Hunter Art's bar as the quest's HUD has it (resident.arc's HD_custom_pnl2): its frame (white: draw it black) and
    // its name plate, read once
    static native int[] nativePanelSheet(String arc);
    private static Bitmap artFrame, artPlate;
    private static boolean artBarLoading;
    static void loadArtBar(final Runnable done) {
        synchronized (DexGameIcons.class) { if (artFrame != null) { if (done != null) done.run(); return; } if (artBarLoading) return; artBarLoading = true; }
        new Thread(new Runnable() { public void run() {
            Bitmap f = null, p = null;
            try {
                int[] a = nativePanelSheet(MHGUActivity.nativeDexTextPath(18, false));
                if (a != null && a.length >= 2 && a[0] >= 446 && a[1] >= 73 && a.length == 2 + a[0] * a[1]) {
                    Bitmap s = Bitmap.createBitmap(a, 2, a[0], a[0], a[1], Bitmap.Config.ARGB_8888);
                    f = Bitmap.createBitmap(s, 211, 12, 234, 24); p = Bitmap.createBitmap(s, 224, 49, 208, 23);
                }
            } catch (Throwable error) { android.util.Log.w("MHXXDex", "art bar: " + error); }
            synchronized (DexGameIcons.class) { artFrame = f; artPlate = p; artBarLoading = false; }
            if (f != null && done != null) done.run();
        }}, "MHXX-art-bar").start();
    }
    static synchronized Bitmap artFrame() { return artFrame; }
    static synchronized Bitmap artPlate() { return artPlate; }
    static native int[] nativeMonsterSheet(String arc, int sheet);
    private static Bitmap[] monsterSheets;
    private static boolean monstersLoading;
    private static final Map<Integer, Bitmap> monsterCells = new HashMap<>();
    static void loadMonsters(final Runnable done) {
        synchronized (DexGameIcons.class) { if (monsterSheets != null) { if (done != null) done.run(); return; } if (monstersLoading) return; monstersLoading = true; }
        new Thread(new Runnable() { public void run() {
            Bitmap[] b = new Bitmap[2];
            try {
                for (int k = 0; k < 2; k++) {
                    int[] a = nativeMonsterSheet(MHGUActivity.nativeDexTextPath(18, false), k);
                    if (a != null && a.length >= 2 && a[0] > 0 && a[1] > 0 && a.length == 2 + a[0] * a[1])
                        b[k] = Bitmap.createBitmap(a, 2, a[0], a[0], a[1], Bitmap.Config.ARGB_8888);
                }
            } catch (Throwable error) { android.util.Log.w("MHXXDex", "monster icons: " + error); }
            synchronized (DexGameIcons.class) { monsterSheets = b[0] != null ? b : null; monstersLoading = false; }
            if (b[0] != null && done != null) done.run();
        }}, "MHXX-monster-icons").start();
    }
    /** The icon of the monster at this place of the game's monster names, or null (not read yet). */
    static synchronized Bitmap monster(int index) {
        if (monsterSheets == null || index < 0) return null;
        Bitmap c = monsterCells.get(index); if (c != null) return c;
        int sheet = index < 98 ? 0 : 1, i = index < 98 ? index : index - 98;
        Bitmap s = monsterSheets[sheet]; int x = 72 * (i % 7), y = 72 * (i / 7);
        if (s == null || x + 72 > s.getWidth() || y + 72 > s.getHeight()) return null;
        c = Bitmap.createBitmap(s, x, y, 72, 72); monsterCells.put(index, c); return c;
    }
    /** An item's icon (grey: tint it with itemColor), null until loaded. */
    static Bitmap item(int id) { int[] s; synchronized (DexGameIcons.class) { s = itemShape; } return s != null && id > 0 && id < s.length ? shape(s[id]) : null; }
    static synchronized int itemColor(int id) { return itemColor != null && id > 0 && id < itemColor.length ? itemColor[id] : 0xffffffff; }
    /** An item shape's icon (grey, to be tinted), null until loaded. */
    static Bitmap shape(int s) { if (atlas == null) load(null); return s < 0 || s >= 110 ? null : crop(s, 48 * (s % 10), 416 + 48 * (s / 10), 48, 48); }
    /** The horn's note (white with a dark outline, to be tinted with the note's colour). */
    static Bitmap note() { if (atlas == null) load(null); return crop(-1, 481, 707, 28, 34); }
}
