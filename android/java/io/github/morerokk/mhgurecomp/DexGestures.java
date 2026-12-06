package io.github.morerokk.mhgurecomp;

/** The gestures (액션) of the game's own list, in its order (table\StartMenuMsg 443..458, as the Korean patch names
 *  them); the game starts the n-th (from 1) when its number is put at our player's +0x2544 (itembar.c). A gesture is
 *  30000 + n in the battle panel's favourites. */
final class DexGestures {
    static final int BASE = 30000;
    static final String[] NAMES = {"손 인사","정식 인사","끄덕이기","고개 젓기","손 흔들기","박수","구호","손가락질",
        "낙담","분노","쉬기","섀도복싱","예―이","장비 자랑","스텝","댄스"};
    static boolean is(int favourite) { return favourite > BASE && favourite <= BASE + NAMES.length; }
    static String name(int favourite) { return is(favourite) ? NAMES[favourite - BASE - 1] : "액션"; }
}
