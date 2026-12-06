package io.github.morerokk.mhgurecomp;
public class DexProgressStageTest {
 static void check(int actual,int expected){if(actual!=expected)throw new AssertionError(actual+" != "+expected);}
 public static void main(String[] args){
  for(int village=1;village<=10;village++)for(int town=1;town<=6;town++)check(DexProgressStage.group(town,village,8),village);
  for(int town:new int[]{0,7}){
   for(int rank=1;rank<=7;rank++)check(DexProgressStage.group(town,10,rank),10+rank);
   for(int rank=8;rank<=11;rank++)check(DexProgressStage.group(town,1,rank),11+rank);
   check(DexProgressStage.group(town,1,13),22);
  }
  System.out.println("PASS: actual town selection, independent village/hub progression, G1-G4 rank mapping");
 }
}
