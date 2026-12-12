package io.github.morerokk.mhgurecomp;
import android.content.Context;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * "What would add skills to the gear I wear now", from the last save (DexInventory: the worn set, the decorations in it,
 * the box's decorations and charms) and the gear data (dex_equipment.json: slots, skill points, tiers, recipes):
 *   1. the decorations in the box that fit the free slots,
 *   2. a charm in the box worn instead (with the box's decorations for its slots),
 *   3. decorations not in the box but makeable by the player's progress, to put on the wish list.
 * Nothing is taken out of the gear. The points are counted as the build simulator does (runtime/simbuilder.cpp
 * calculate): the torso-up armor doubles the body, the charm counts after 神秘 / 護石強化.
 */
final class DexDecoAdvice {
    private static final int TORSO_UP = 203, SECRET = 204, CHARM_UP = 205, TREES = 256;
    private static final String[] PART = {"무기", "머리", "가슴", "팔", "허리", "다리", "호석"};
    private static JSONObject data;

    static synchronized JSONObject data(Context c) throws Exception {
        if (data == null) {
            int id = c.getResources().getIdentifier("dex_equipment", "raw", c.getPackageName());
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            try (InputStream in = c.getResources().openRawResource(id)) { byte[] b = new byte[65536]; int n; while ((n = in.read(b)) > 0) o.write(b, 0, n); }
            data = new JSONObject(new String(o.toByteArray(), "UTF-8"));
        }
        return data;
    }

    /** A decoration wish for the lower screen's wish list: the page takes dex_wish_inbox.json (as the port menu's does). */
    static void wish(Context c, Map<Integer, Integer> decos) throws Exception {
        File dir = c.getExternalFilesDir(null);
        if (dir == null) throw new java.io.IOException("폴더를 열 수 없어요.");
        File f = new File(dir, "dex_wish_inbox.json");
        JSONArray list = new JSONArray();
        if (f.isFile()) try (InputStream in = new java.io.FileInputStream(f)) {
            ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] b = new byte[8192]; int n; while ((n = in.read(b)) > 0) o.write(b, 0, n);
            list = new JSONArray(o.toString("UTF-8"));
        } catch (Exception ignored) { list = new JSONArray(); }
        for (Map.Entry<Integer, Integer> e : decos.entrySet()) list.put(new JSONObject().put("kind", "deco").put("id", e.getKey()).put("count", e.getValue()));
        File tmp = new File(dir, "dex_wish_inbox.json.new");
        try (java.io.FileOutputStream out = new java.io.FileOutputStream(tmp)) { out.write(list.toString().getBytes("UTF-8")); }
        if (!tmp.renameTo(f)) { tmp.delete(); throw new java.io.IOException("찜 목록에 보내지 못했어요."); }
    }

    /** What the screen shows: {label, text} or {label, text, wish: "id:count,id:count"}. */
    static List<String[]> advise(Context c, JSONObject snap) throws Exception {
        JSONObject d = data(c);
        Map<Integer, JSONObject> skills = new HashMap<>(), decos = new HashMap<>();
        JSONArray sk = d.getJSONArray("skills"); for (int i = 0; i < sk.length(); i++) skills.put(sk.getJSONObject(i).getInt("id"), sk.getJSONObject(i));
        JSONArray dc = d.getJSONArray("decos"); for (int i = 0; i < dc.length(); i++) decos.put(dc.getJSONObject(i).getInt("id"), dc.getJSONObject(i));
        Map<String, JSONObject> armor = new HashMap<>(), weapons = new HashMap<>();
        JSONArray ar = d.getJSONArray("armor");
        for (int i = 0; i < ar.length(); i++) { JSONObject a = ar.getJSONObject(i); armor.put(a.getInt("part") + ":" + a.getInt("id"), a); }
        JSONArray wp = d.getJSONArray("weapons");
        for (int i = 0; i < wp.length(); i++) { JSONObject w = wp.getJSONObject(i); weapons.put(w.getInt("cls") + ":" + w.getInt("id"), w); }
        Map<Integer, JSONObject> gear = new HashMap<>();
        JSONArray g = snap.getJSONArray("gear"); for (int i = 0; i < g.length(); i++) gear.put(g.getJSONObject(i).getInt("box"), g.getJSONObject(i));
        JSONArray worn = snap.getJSONArray("equipped");

        Setup s = new Setup();
        String[] label = new String[7];
        boolean[] has = new boolean[7];
        for (int p = 0; p < 7; p++) {
            JSONObject piece = gear.get(worn.optInt(p));
            if (piece == null) continue;
            int type = piece.getInt("type");
            int cap = 0;
            if (p == 0) {
                if (type < 7) continue;
                JSONObject w = weapons.get((type - 7) + ":" + piece.getInt("id"));
                if (w == null) continue;
                cap = w.getJSONObject("slots").optInt("" + piece.getInt("level"), 0);
                label[0] = w.optString("name");
            } else if (p <= 5) {
                JSONObject a = armor.get(p + ":" + piece.getInt("id"));
                if (a == null) continue;
                cap = a.getInt("slots"); label[p] = a.optString("name");
                addPoints(s.pts[p], a.getJSONArray("skills"), true, s);
            } else {
                if (type != 6) continue;
                cap = piece.optInt("slots"); label[6] = charmName(piece, skills).substring(3).trim();
                JSONArray cs = piece.optJSONArray("skills"); if (cs != null) addPoints(s.pts[6], cs, false, s);
            }
            has[p] = true; s.free[p] = cap;
            JSONArray in = piece.getJSONArray("decos");
            for (int j = 0; j < in.length(); j++) {
                JSONObject x = decos.get(in.getInt(j));
                if (x == null) continue;
                s.free[p] -= x.getInt("slots");
                addPoints(s.pts[p], x.getJSONArray("skills"), false, s);
            }
            if (s.free[p] < 0) s.free[p] = 0;
        }
        List<String[]> out = new ArrayList<>();
        int[] base = totals(s.pts, s.torso);
        StringBuilder now = new StringBuilder();
        for (int p = 0; p < 7; p++) if (has[p]) now.append(PART[p]).append(" ").append(label[p] == null ? "" : label[p]).append(s.free[p] > 0 ? "  (빈 슬롯 " + s.free[p] + ")" : "").append("\n");
        if (now.length() == 0) { out.add(new String[]{"장비 스킬 추천", "세이브에서 착용 중인 장비를 찾지 못했어요. 게임에서 저장한 뒤 세이브 갱신을 눌러 주세요."}); return out; }
        out.add(new String[]{"지금 착용한 장비", now.toString().trim()});
        out.add(new String[]{"지금 켜진 스킬", active(base, skills)});

        // decorations in the box (not the ones worn, not the pouch)
        JSONObject items = snap.optJSONObject("items"), pouch = snap.optJSONObject("pouchItems");
        Map<Integer, Integer> have = new HashMap<>();
        for (Integer id : decos.keySet()) {
            int n = items == null ? 0 : items.optInt("" + id) - (pouch == null ? 0 : pouch.optInt("" + id));
            if (n > 0) have.put(id, n);
        }
        double baseScore = score(base, skills, false);
        int freeAll = 0; for (int f : s.free) freeAll += f;

        // 1. the box's decorations in the free slots
        List<Cand> boxRecs = freeAll == 0 || have.isEmpty() ? new ArrayList<Cand>() : search(s, have, decos, skills, 3, baseScore);
        double bestNow = baseScore; if (!boxRecs.isEmpty()) bestNow = boxRecs.get(0).score;
        if (freeAll == 0) out.add(new String[]{"상자의 장식주로", "빈 슬롯이 없어요. 슬롯이 남은 장비로 바꾸면 다시 계산해요."});
        else if (boxRecs.isEmpty()) out.add(new String[]{"상자의 장식주로", "빈 슬롯에 상자의 장식주를 넣어도 새로 켜지는 스킬은 없어요."});
        int rank = 0;
        for (Cand cd : boxRecs) { rank++; out.add(new String[]{"상자 장식주 추천 " + rank, describe(base, cd, s.torso, decos, skills, null)}); }

        // 2. a charm of the box worn instead
        List<String[]> charms = new ArrayList<>();
        int wornBox = worn.optInt(6);
        List<Cand> swap = new ArrayList<>(); List<JSONObject> swapCharm = new ArrayList<>();
        for (int i = 0; i < g.length(); i++) {
            JSONObject ch = g.getJSONObject(i);
            if (ch.getInt("type") != 6 || ch.getInt("box") == wornBox || ch.optJSONArray("skills") == null) continue;
            Setup t = s.copy();
            t.pts[6] = new int[TREES]; addPoints(t.pts[6], ch.getJSONArray("skills"), false, t); t.free[6] = ch.optInt("slots");
            Map<Integer, Integer> have2 = new HashMap<>(have);  // (the decorations of the charm being taken off come back to the box)
            JSONArray old = gear.containsKey(wornBox) && gear.get(wornBox).optJSONArray("decos") != null ? gear.get(wornBox).getJSONArray("decos") : new JSONArray();
            for (int j = 0; j < old.length(); j++) have2.put(old.getInt(j), have2.containsKey(old.getInt(j)) ? have2.get(old.getInt(j)) + 1 : 1);
            int[] tt = totals(t.pts, t.torso);
            double sc = score(tt, skills, false);
            List<Cand> r = search(t, have2, decos, skills, 1, -1e9);
            Cand best = new Cand(); best.pts = t.pts; best.free = t.free; best.score = sc;
            if (!r.isEmpty() && r.get(0).score > sc) best = r.get(0);
            if (best.score > bestNow + 0.5) { swap.add(best); swapCharm.add(ch); }
        }
        // the best swaps first
        Integer[] order = new Integer[swap.size()]; for (int i = 0; i < order.length; i++) order[i] = i;
        final List<Cand> sw = swap;
        java.util.Arrays.sort(order, new Comparator<Integer>() { public int compare(Integer a, Integer b) { return Double.compare(sw.get(b).score, sw.get(a).score); } });
        int shown = 0;
        for (Integer i : order) {
            if (shown++ >= 2) break;
            JSONObject ch = swapCharm.get(i);
            Cand cd = swap.get(i);
            String head = "호석을 " + charmName(ch, skills) + "로 바꾸면";
            out.add(new String[]{"호석 교체 추천 " + shown, head + "\n" + describe(base, cd, s.torso, decos, skills, null)});
        }
        if (shown == 0) out.add(new String[]{"호석 교체", "상자의 호석 중에 지금 것보다 스킬이 더 켜지는 것은 없어요."});

        // 3. decorations to make: all that the progress lets the player make, as many as fit
        Map<Integer, Integer> makeable = new HashMap<>();
        int village = snap.optInt("villageStars", 1), hub = snap.optInt("hubStars", 1);
        for (Integer id : decos.keySet()) if (canMake(d, id, village, hub)) makeable.put(id, 4);
        for (Map.Entry<Integer, Integer> e : have.entrySet()) makeable.put(e.getKey(), Math.max(4, e.getValue()));
        List<Cand> make = freeAll == 0 ? new ArrayList<Cand>() : search(s, makeable, decos, skills, 8, baseScore);
        int shown2 = 0;
        for (Cand cd : make) {
            if (shown2 >= 3) break;
            Map<Integer, Integer> lack = new LinkedHashMap<>();
            Map<Integer, Integer> used = new HashMap<>(); for (int[] a : cd.added) used.put(a[0], used.containsKey(a[0]) ? used.get(a[0]) + 1 : 1);
            for (Map.Entry<Integer, Integer> e : used.entrySet()) { int n = e.getValue() - (have.containsKey(e.getKey()) ? have.get(e.getKey()) : 0); if (n > 0) lack.put(e.getKey(), n); }
            if (lack.isEmpty()) continue;  // (already in the box: shown above)
            shown2++;
            StringBuilder sb = new StringBuilder(describe(base, cd, s.torso, decos, skills, lack));
            StringBuilder w = new StringBuilder(); for (Map.Entry<Integer, Integer> e : lack.entrySet()) w.append(w.length() > 0 ? "," : "").append(e.getKey()).append(":").append(e.getValue());
            out.add(new String[]{"만들 장식주 추천 " + shown2, sb.toString(), w.toString()});
        }
        if (shown2 == 0) out.add(new String[]{"만들 장식주", freeAll == 0 ? "빈 슬롯이 없어요." : "지금 진행도로 만들 수 있는 장식주로 더 켜지는 스킬은 없어요."});
        // the skills that stay just short: what the free slots could add at most, from the decorations that can be had
        if (freeAll > 0) {
            Map<Integer, Integer> can = new HashMap<>(makeable);
            List<Object[]> near = new ArrayList<>();
            for (Map.Entry<Integer, JSONObject> e : skills.entrySet()) {
                int t = e.getKey(); if (t <= 0 || t >= TREES) continue;
                int add = 0;
                for (int p = 0; p < 7; p++) if (s.free[p] > 0) add += bestFill(decos, can.keySet(), t, s.free[p]) * (p == 2 ? 1 + s.torso : 1);
                if (add <= 0) continue;
                JSONArray tiers = e.getValue().optJSONArray("tiers"); int next = 0; String nextName = ""; JSONObject cur = tier(e.getValue(), base[t]); String curName = cur == null ? "" : cur.optString("name");
                if (tiers != null) for (int i = 0; i < tiers.length(); i++) { int at = tiers.optJSONObject(i).optInt("at"); if (at > 0 && base[t] + add < at && !tiers.optJSONObject(i).optString("name").equals(curName) && (next == 0 || at < next)) { next = at; nextName = tiers.optJSONObject(i).optString("name"); } }
                if (next == 0 || base[t] <= 0) continue;
                near.add(new Object[]{next - (base[t] + add), e.getValue().optString("name") + " " + base[t] + "pt → 빈 슬롯으로 최대 " + (base[t] + add) + "pt, " + nextName + "까지 " + (next - (base[t] + add)) + "pt 모자람"});
            }
            Collections.sort(near, new Comparator<Object[]>() { public int compare(Object[] a, Object[] b) { return Integer.compare((Integer) a[0], (Integer) b[0]); } });
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < near.size() && i < 5; i++) sb.append(i > 0 ? "\n" : "").append((String) near.get(i)[1]);
            if (sb.length() > 0) out.add(new String[]{"아쉽게 못 켜는 스킬", sb + "\n(방어구·호석이나 다른 장식주 조합으로 더 올려야 해요)"});
        }
        out.add(new String[]{"참고", "저장한 시점의 장비와 상자 기준이에요. 이미 낀 장식주는 빼지 않고 빈 슬롯에만 계산해요. 만들 수 있는 장식주는 마을·집회소 진행도로 정했어요."});
        return out;
    }

    private static final class Setup {
        int[][] pts = new int[7][TREES]; int[] free = new int[7]; int torso;
        Setup copy() { Setup t = new Setup(); for (int i = 0; i < 7; i++) t.pts[i] = pts[i].clone(); t.free = free.clone(); t.torso = torso; return t; }
    }
    private static void addPoints(int[] to, JSONArray list, boolean armorTorso, Setup s) throws Exception {
        for (int j = 0; j < list.length(); j++) {
            JSONArray x = list.getJSONArray(j); int t = x.getInt(0), v = x.getInt(1);
            if (t == TORSO_UP) { if (armorTorso) s.torso++; }
            else if (t >= 0 && t < TREES) to[t] += v;
        }
    }
    private static String charmName(JSONObject ch, Map<Integer, JSONObject> skills) {
        StringBuilder sb = new StringBuilder("호석");
        JSONArray cs = ch.optJSONArray("skills");
        if (cs != null) for (int i = 0; i < cs.length(); i++) { JSONArray x = cs.optJSONArray(i); JSONObject sk = x == null ? null : skills.get(x.optInt(0)); if (sk != null) sb.append(i == 0 ? " " : ", ").append(sk.optString("name")).append(" ").append(x.optInt(1) > 0 ? "+" : "").append(x.optInt(1)); }
        sb.append(" [슬롯 ").append(ch.optInt("slots")).append("]");
        return sb.toString();
    }
    /** The most points of tree t that decorations can add to a piece with `free` slots (any number of each). */
    private static int bestFill(Map<Integer, JSONObject> decos, java.util.Set<Integer> ids, int t, int free) throws Exception {
        int[] best = new int[free + 1];
        for (int f = 1; f <= free; f++) {
            best[f] = best[f - 1];
            for (Integer id : ids) {
                JSONObject dc = decos.get(id); int size = dc.getInt("slots"); if (size > f) continue;
                JSONArray sp = dc.getJSONArray("skills"); int v = 0;
                for (int k = 0; k < sp.length(); k++) if (sp.getJSONArray(k).getInt(0) == t) v = sp.getJSONArray(k).getInt(1);
                if (v > 0) best[f] = Math.max(best[f], best[f - size] + v);
            }
        }
        return best[free];
    }
    private static boolean canMake(JSONObject d, int id, int village, int hub) throws Exception {
        JSONObject recipes = d.getJSONObject("recipes"), reach = d.getJSONObject("reach");
        JSONArray options = recipes.optJSONArray("d:" + id);
        if (options == null) return false;
        for (int i = 0; i < options.length(); i++) {
            JSONArray its = options.getJSONObject(i).getJSONArray("items"); boolean ok = true;
            for (int j = 0; j < its.length() && ok; j++) {
                JSONArray r = reach.optJSONArray("" + its.getJSONArray(j).getInt(0));
                if (r != null && r.getInt(0) > village && r.getInt(1) > hub) ok = false;
            }
            if (ok) return true;
        }
        return false;
    }

    private static String describe(int[] base, Cand cd, int torso, Map<Integer, JSONObject> decos, Map<Integer, JSONObject> skills, Map<Integer, Integer> lack) {
        StringBuilder sb = new StringBuilder();
        String ch = changes(base, totals(cd.pts, torso), skills);
        sb.append(ch.isEmpty() ? "(스킬 단계는 그대로)" : ch);
        sb.append("\n넣을 장식주:");
        for (int p = 0; p < 7; p++) {
            Map<Integer, Integer> cnt = new LinkedHashMap<>();
            for (int[] a : cd.added) if (a[1] == p) cnt.put(a[0], cnt.containsKey(a[0]) ? cnt.get(a[0]) + 1 : 1);
            if (cnt.isEmpty()) continue;
            sb.append("\n  ").append(PART[p]).append(": ");
            boolean first = true;
            for (Map.Entry<Integer, Integer> e : cnt.entrySet()) { if (!first) sb.append(", "); first = false; sb.append(decos.get(e.getKey()).optString("name")).append(e.getValue() > 1 ? " ×" + e.getValue() : ""); }
        }
        if (lack != null) {
            sb.append("\n상자에 없는 것(만들어야 해요):");
            for (Map.Entry<Integer, Integer> e : lack.entrySet()) sb.append("\n  ").append(decos.get(e.getKey()).optString("name")).append(" ×").append(e.getValue());
        }
        return sb.toString();
    }

    private static final class Cand {
        int[][] pts; int[] free; List<int[]> added = new ArrayList<>(); Map<Integer, Integer> used = new HashMap<>(); double score, guide;
        Cand copy() { Cand c = new Cand(); c.pts = new int[7][]; for (int i = 0; i < 7; i++) c.pts[i] = pts[i].clone(); c.free = free.clone(); c.added = new ArrayList<>(added); c.used = new HashMap<>(used); return c; }
    }

    /** Fills free slots from `have` (id -> count): a beam over one decoration at a time; the best `top` sets that beat `floor`. */
    private static List<Cand> search(Setup s, Map<Integer, Integer> have, Map<Integer, JSONObject> decos, Map<Integer, JSONObject> skills, int top, double floor) throws Exception {
        Cand start = new Cand(); start.pts = s.pts; start.free = s.free;
        List<Cand> beam = new ArrayList<>(); beam.add(start);
        List<Cand> pool = new ArrayList<>();
        int depth = 0; for (int f : s.free) depth += f;
        // only decorations that give a good point to some skill, and no more than the slots could hold
        List<Integer> ids = new ArrayList<>();
        for (Integer id : have.keySet()) { JSONArray sp = decos.get(id).getJSONArray("skills"); for (int k = 0; k < sp.length(); k++) if (sp.getJSONArray(k).getInt(1) > 0) { ids.add(id); break; } }
        for (int step = 0; step < Math.min(depth, 12); step++) {
            List<Cand> next = new ArrayList<>();
            for (Cand c : beam) {
                for (Integer id : ids) {
                    Integer u = c.used.get(id);
                    if (u != null && u >= have.get(id)) continue;
                    JSONObject dc = decos.get(id); int size = dc.getInt("slots");
                    int piece = -1;  // the piece with the least free slots that still fits
                    for (int p = 0; p < 7; p++) if (c.free[p] >= size && (piece < 0 || c.free[p] < c.free[piece])) piece = p;
                    if (piece < 0) continue;
                    Cand n = c.copy();
                    JSONArray sp = dc.getJSONArray("skills");
                    for (int k = 0; k < sp.length(); k++) { int t = sp.getJSONArray(k).getInt(0); if (t >= 0 && t < TREES) n.pts[piece][t] += sp.getJSONArray(k).getInt(1); }
                    n.free[piece] -= size; n.added.add(new int[]{id, piece}); n.used.put(id, u == null ? 1 : u + 1);
                    int[] tot = totals(n.pts, s.torso);
                    n.score = score(tot, skills, false);
                    n.guide = n.score + score(tot, skills, true) * 0.35;
                    next.add(n);
                    if (n.score > floor + 0.5) pool.add(n);
                }
            }
            Collections.sort(next, new Comparator<Cand>() { public int compare(Cand a, Cand b) { return Double.compare(b.guide, a.guide); } });
            beam = new ArrayList<>(); HashSet<String> seen = new HashSet<>();
            for (Cand n : next) { if (beam.size() >= 24) break; if (seen.add(key(n))) beam.add(n); }
            if (beam.isEmpty()) break;
        }
        Collections.sort(pool, new Comparator<Cand>() { public int compare(Cand a, Cand b) { int c = Double.compare(b.score, a.score); return c != 0 ? c : Integer.compare(a.added.size(), b.added.size()); } });
        List<Cand> out = new ArrayList<>(); HashSet<String> sig = new HashSet<>();
        for (Cand c : pool) {
            if (!sig.add(effect(totals(c.pts, s.torso), skills))) continue;
            out.add(c); if (out.size() >= top) break;
        }
        return out;
    }
    private static String key(Cand n) { List<Integer> k = new ArrayList<>(); for (int[] a : n.added) k.add(a[0] * 8 + a[1]); Collections.sort(k); return k.toString(); }
    private static String effect(int[] tot, Map<Integer, JSONObject> skills) { StringBuilder sb = new StringBuilder(); for (int t = 1; t < TREES; t++) { JSONObject s = skills.get(t); if (s != null) { JSONObject x = tier(s, tot[t]); if (x != null) sb.append(t).append(':').append(x.optString("name")).append(','); } } return sb.toString(); }

    /** The points per skill tree: the rules of calculate() in runtime/simbuilder.cpp. */
    static int[] totals(int[][] part, int torso) {
        int[] t = new int[TREES];
        for (int p = 0; p < 6; p++) for (int i = 0; i < TREES; i++) t[i] += part[p][i] * (p == 2 ? 1 + torso : 1);
        int secretRaw = t[SECRET] + part[6][SECRET], boostRaw = t[CHARM_UP] + part[6][CHARM_UP];
        boolean secret = secretRaw >= 10, boost = boostRaw + (secret && boostRaw != 0 ? 2 : 0) >= 10;
        for (int i = 0; i < TREES; i++) t[i] += part[6][i] * (boost ? 2 : 1);
        if (secret) for (int i = 0; i < TREES; i++) if (t[i] != 0 && i != TORSO_UP) t[i] += 2;
        return t;
    }
    private static JSONObject tier(JSONObject skill, int p) {
        JSONArray tiers = skill.optJSONArray("tiers"); JSONObject best = null; int bestAt = 0;
        if (tiers == null) return null;
        for (int i = 0; i < tiers.length(); i++) { JSONObject x = tiers.optJSONObject(i); int at = x.optInt("at"); boolean ok = at > 0 ? p >= at : at < 0 && p <= at; if (ok && Math.abs(at) >= Math.abs(bestAt)) { best = x; bestAt = at; } }
        return best;
    }
    /** A number to compare builds by: each good tier reached counts, each bad one costs. With partial: the way to the next tier. */
    private static double score(int[] tot, Map<Integer, JSONObject> skills, boolean partial) {
        double s = 0;
        for (Map.Entry<Integer, JSONObject> e : skills.entrySet()) {
            int t = e.getKey(); if (t <= 0 || t >= TREES) continue;
            JSONArray tiers = e.getValue().optJSONArray("tiers"); if (tiers == null) continue;
            if (!partial) {
                int up = 0, down = 0;
                for (int i = 0; i < tiers.length(); i++) { int at = tiers.optJSONObject(i).optInt("at"); if (at > 0 && tot[t] >= at) up++; else if (at < 0 && tot[t] <= at) down++; }
                s += 10 * up - 8 * down;
            } else {
                int next = 0;
                for (int i = 0; i < tiers.length(); i++) { int at = tiers.optJSONObject(i).optInt("at"); if (at > 0 && tot[t] < at && (next == 0 || at < next)) next = at; }
                if (next > 0 && tot[t] > 0) s += 8.0 * tot[t] / next;
            }
        }
        return s;
    }
    private static String active(int[] tot, Map<Integer, JSONObject> skills) {
        List<String> on = new ArrayList<>();
        for (Map.Entry<Integer, JSONObject> e : skills.entrySet()) {
            int t = e.getKey(); if (t <= 0 || t >= TREES || tot[t] == 0) continue;
            JSONObject x = tier(e.getValue(), tot[t]);
            if (x != null) on.add(e.getValue().optString("name") + " " + tot[t] + "pt → " + x.optString("name"));
        }
        Collections.sort(on);
        if (on.isEmpty()) return "켜진 스킬이 없어요.";
        StringBuilder sb = new StringBuilder(); for (String s : on) sb.append(sb.length() > 0 ? "\n" : "").append(s); return sb.toString();
    }
    private static String changes(int[] before, int[] after, Map<Integer, JSONObject> skills) {
        StringBuilder sb = new StringBuilder();
        for (Map.Entry<Integer, JSONObject> e : skills.entrySet()) {
            int t = e.getKey(); if (t <= 0 || t >= TREES || before[t] == after[t]) continue;
            JSONObject a = tier(e.getValue(), before[t]), b = tier(e.getValue(), after[t]);
            String an = a == null ? "" : a.optString("name"), bn = b == null ? "" : b.optString("name");
            if (an.equals(bn)) continue;
            sb.append(sb.length() > 0 ? "\n" : "").append(e.getValue().optString("name")).append(" ").append(before[t]).append("→").append(after[t]).append("pt  ")
              .append(an.isEmpty() ? "없음" : an).append(" → ").append(bn.isEmpty() ? "없음" : bn);
        }
        return sb.toString();
    }
}
