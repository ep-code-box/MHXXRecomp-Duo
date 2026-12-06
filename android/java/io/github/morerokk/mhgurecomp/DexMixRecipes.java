package io.github.morerokk.mhgurecomp;

/** The combinations, as the game's table\itemPreData gives them (MHXX 1.5.1: 183 records of 24 bytes after an 8-byte
 *  header: u16 its number, u32 a material, u32 the other, u32 the result, u8 the success rate). The game's combination
 *  list numbers them from 001 in this order. A combination is 20000 + its number in the battle panel's favourites.
 *  Which of them the game shows (its list's "????????" otherwise) is the item manager's bits (itembar.c), passed as
 *  hex in the panel's snapshot. Loaded once, off the UI thread. */
final class DexMixRecipes {
    static final int BASE = 20000;
    private static int[] a, b, result, rate;
    private static boolean loading;

    static boolean is(int favourite) { return favourite >= BASE && favourite < BASE + 256; }
    static synchronized int count() { return result == null ? 0 : result.length; }
    static synchronized boolean ready() { return result != null; }
    private static int at(int[] t, int n) { return t != null && n >= 0 && n < t.length ? t[n] : 0; }
    static synchronized int first(int n) { return at(a, n); }
    static synchronized int second(int n) { return at(b, n); }
    static synchronized int result(int n) { return at(result, n); }
    static synchronized int rate(int n) { return at(rate, n); }
    /** The game shows it in its list (the bit of its number in the hex the runtime gives). */
    static boolean known(String hex, int n) {
        if (hex == null || n < 0 || 2 * (n >> 3) + 2 > hex.length()) return false;
        return (Integer.parseInt(hex.substring(2 * (n >> 3), 2 * (n >> 3) + 2), 16) >> (n & 7) & 1) != 0;
    }

    static void load(final Runnable done) {
        synchronized (DexMixRecipes.class) { if (result != null) { if (done != null) done.run(); return; } if (loading) return; loading = true; }
        new Thread(new Runnable() { public void run() {
            try {
                byte[] arc = DexText.read(MHGUActivity.nativeDexTextPath(18, false));
                byte[] t = DexText.member(arc, "table\\itemPreData");
                int n = DexText.u32(t, 4);
                if (n <= 0 || n > 255 || 8 + 24L * n > t.length) throw new java.io.IOException("itemPreData");
                int[] x = new int[n], y = new int[n], r = new int[n], p = new int[n];
                for (int i = 0; i < n; i++) {
                    int o = 8 + 24 * i;
                    x[i] = DexText.u32(t, o + 2); y[i] = DexText.u32(t, o + 6); r[i] = DexText.u32(t, o + 10); p[i] = t[o + 14] & 255;
                }
                synchronized (DexMixRecipes.class) { a = x; b = y; result = r; rate = p; }
                if (done != null) done.run();
            } catch (Exception ignored) {
            } finally { synchronized (DexMixRecipes.class) { loading = false; } }
        }}, "MHXX-mix-recipes").start();
    }
}
