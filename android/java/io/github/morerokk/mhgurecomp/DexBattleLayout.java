package io.github.morerokk.mhgurecomp;

/** Pixel-exact four-row grid. Existing favourite IDs are preserved; new cells append IDs 12..15. */
final class DexBattleLayout {
    static final int SLOTS=16;
    private static final int[] COL={0,0,0,2,3,2,3,1,1,1,2,3,0,1,2,3};
    private static final int[] ROW={0,1,2,3,3,0,0,0,1,2,1,1,3,3,2,2};
    final int width,height,gap,top,bottom,mapLeft,mapRight,rightStart;
    final int[] y=new int[4],end=new int[4],left=new int[4],right=new int[4];
    DexBattleLayout(int w,int h,float density) {
        width=w;height=h;gap=Math.max(2,Math.round(4*density));
        int gridH=Math.min(h,Math.round(w*.78f));top=(h-gridH)/2;bottom=top+gridH;
        float row=(gridH-3*gap)/4f;
        for(int n=0;n<4;n++){y[n]=top+Math.round(n*(row+gap));end[n]=n==3?bottom:top+Math.round((n+1)*(row+gap))-gap;}
        int size=y[3]-gap-top;mapLeft=(w-size)/2;mapRight=mapLeft+size;rightStart=mapRight+gap;
        left[0]=0;right[0]=(mapLeft-2*gap)/2;left[1]=right[0]+gap;right[1]=mapLeft-gap;
        left[2]=rightStart;right[2]=rightStart+(w-rightStart-gap)/2;left[3]=right[2]+gap;right[3]=w;
    }
    static boolean prowlerOnly(int slot){return slot==5||slot==6||slot==10||slot==11;}
    void slotBounds(int slot,float[] out){if(slot<0||slot>=SLOTS)throw new IllegalArgumentException("slot");int c=COL[slot],r=ROW[slot];set(out,left[c],y[r],right[c],end[r]);}
    void mapBounds(float[] out){set(out,mapLeft,top,mapRight,y[3]-gap);}
    void artBounds(float[] out){set(out,rightStart,top,width,end[1]);}
    void weaknessBounds(float[] out){set(out,mapLeft,y[3],mapRight,bottom);}
    private static void set(float[] a,float l,float t,float r,float b){a[0]=l;a[1]=t;a[2]=r;a[3]=b;}
}
