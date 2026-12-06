package io.github.morerokk.mhgurecomp;

import android.content.Context;
import java.util.HashMap;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

/** The Prowler's support moves, as the game's own tables give them: names (otomo\support\spt_act_base_jpn, Korean
 *  through the patch's font) and icons (spt_act_base: +18 the icon's shape, +19 its colour, as an item's in
 *  table\itemData: the item icons of the same shape are reused, tinted with the same palette). A move is 10000 + its
 *  id in the battle panel's favourites. Loaded once, off the UI thread. */
final class DexProwlerMoves {
    static final int BASE = 10000;
    // the item icons' palette (tools/build_dex_item_icons.py: the pinned MHGen database's item_colors)
    private static final int[] PALETTE = {0xffffffff,0xfff85858,0xff70c888,0xff90b0f8,0xfff8d058,0xffb890c0,0xff98d8f0,0xfff89858,
        0xffe890a0,0xffc6f29f,0xffa0a0a0,0xffe2a626,0xff5cccff,0xff639929,0xffaa3c3c,0xff4066bb,0xff803a8e};
    private static String[] names;
    private static String[] icons;   // the drawable of each move's shape
    private static int[] colors, shapes;   // (the icon shape: a cell of the game's atlas, DexGameIcons)
    private static boolean loading;

    static boolean is(int favourite) { return favourite > BASE && favourite < BASE + 256; }
    static synchronized String name(int favourite) {
        int id = favourite - BASE;
        return names != null && id >= 0 && id < names.length && names[id] != null ? names[id] : "서포트 행동 " + id;
    }
    static synchronized String icon(int favourite) { int id = favourite - BASE; return icons != null && id >= 0 && id < icons.length ? icons[id] : null; }
    static synchronized int color(int favourite) { int id = favourite - BASE; return colors != null && id >= 0 && id < colors.length ? colors[id] : 0xffffffff; }
    static synchronized int shape(int favourite) { int id = favourite - BASE; return shapes != null && id >= 0 && id < shapes.length ? shapes[id] : -1; }
    static synchronized boolean ready() { return names != null; }

    /** Loads the tables (once); then runs done on the thread that loaded them. */
    static void load(final Context context, final Runnable done) {
        synchronized (DexProwlerMoves.class) { if (names != null) { if (done != null) done.run(); return; } if (loading) return; loading = true; }
        new Thread(new Runnable() { public void run() {
            try {
                byte[] arc = DexText.read(MHGUActivity.nativeDexTextPath(18, false)), original = DexText.read(MHGUActivity.nativeDexTextPath(18, true));
                Map<Integer, String> font = DexText.fontMap(arc);
                String[] text = DexText.names(DexText.member(arc, "otomo\\support\\spt_act_base_jpn"), DexText.member(original, "otomo\\support\\spt_act_base_jpn"), font);
                byte[] base = DexText.member(arc, "otomo\\support\\spt_act_base");
                int n = DexText.u32(base, 4);
                if (n <= 0 || n > 255 || 8 + 24L * n > base.length) throw new java.io.IOException("spt_act_base");
                // an item icon for each shape: the first item of that shape that has one
                JSONObject items = itemIcons(context);
                byte[] itemData = DexText.member(arc, "table\\itemData");
                int count = DexText.u32(itemData, 4);
                Map<Integer, String> byShape = new HashMap<>();
                for (int i = 1; i < count && 8 + 44L * (i + 1) <= itemData.length; i++) {
                    int shape = itemData[8 + 44 * i + 16] & 255;
                    JSONArray info = items.optJSONArray("" + i);
                    if (info != null && !byShape.containsKey(shape)) byShape.put(shape, info.optString(0));
                }
                String[] nm = new String[256], ic = new String[256];
                int[] col = new int[256], sh = new int[256];
                for (int i = 0; i < n; i++) {
                    int p = 8 + 24 * i, id = DexText.u32(base, p);
                    if (id < 0 || id > 255) continue;
                    nm[id] = 2 * id < text.length ? text[2 * id] : null;
                    ic[id] = byShape.get(base[p + 18] & 255);
                    sh[id] = base[p + 18] & 255;
                    int c = base[p + 19] & 255;
                    col[id] = c < PALETTE.length ? PALETTE[c] : 0xffffffff;
                }
                synchronized (DexProwlerMoves.class) { names = nm; icons = ic; colors = col; DexProwlerMoves.shapes = sh; }
                if (done != null) done.run();
            } catch (Exception ignored) {
            } finally { synchronized (DexProwlerMoves.class) { loading = false; } }
        }}, "MHXX-prowler-moves").start();
    }
    private static JSONObject itemIcons(Context c) {
        try (java.io.InputStream in = c.getResources().openRawResource(c.getResources().getIdentifier("dex_item_icons", "raw", c.getPackageName()));
             java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream()) {
            byte[] b = new byte[8192]; int k; while ((k = in.read(b)) != -1) out.write(b, 0, k);
            return new JSONObject(out.toString("UTF-8")).getJSONObject("items");
        } catch (Exception e) { return new JSONObject(); }
    }
}
