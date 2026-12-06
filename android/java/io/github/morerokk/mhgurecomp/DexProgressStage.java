package io.github.morerokk.mhgurecomp;
/** Town type from sGameControl +0x4c. Saved stars are read only. */
final class DexProgressStage {
 static boolean hub(int town){return town==0||town==7;}
 static int group(int town,int village,int hub){
  if(!hub(town))return Math.max(1,Math.min(10,village));
  int n=Math.max(1,hub);return n<=7?10+n:Math.min(22,11+n);
 }
}
