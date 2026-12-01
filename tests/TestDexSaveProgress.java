package io.github.morerokk.mhgurecomp;
import java.nio.*;
import java.nio.file.*;
import java.util.*;
public final class TestDexSaveProgress {
 public static void main(String[] args)throws Exception {
  byte[] b=Files.readAllBytes(Paths.get(args[0]));ByteBuffer le=ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN);
  int slot=b[43]&255,base=36+le.getInt(52+slot*4);int[] clear=DexSaveProgress.cleared(b,base);
  if(DexSaveProgress.village(b,base)!=2||DexSaveProgress.hub(b,base)!=1)throw new AssertionError("known backup stars");
  Set<Integer> done=new HashSet<>();for(int i:clear)done.add(i);
  for(int i:new int[]{1,5,6,7,13})if(!done.contains(i))throw new AssertionError("known backup completed quest "+i);
  byte[] fake=new byte[0x40000];int test=128;fake[test+0x2c77+1/8]|=1<<(1%8);fake[test+0x2c77+1508/8]|=1<<(1508%8);
  if(!Arrays.equals(DexSaveProgress.cleared(fake,test),new int[]{1,1508}))throw new AssertionError("bitmap boundary/index mapping");
  try{DexSaveProgress.cleared(fake,-1);throw new AssertionError("invalid base accepted");}catch(IllegalArgumentException expected){}
  System.out.println("PASS: actual MHXX saved key/urgent completion and stars; index 1/1508 boundaries; invalid bounds");
 }
}
