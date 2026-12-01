package io.github.morerokk.mhgurecomp;
import java.util.*;
public final class TestDexText {
 public static void main(String[] args)throws Exception {
  Map<Integer,String> map=DexText.fontMap(DexText.read(args[0]+"/nativeNX/arc/resident.arc"));
  if(map.size()!=2350)throw new AssertionError("glyph map");
  if(!DexText.decode("狩人の革篭手","狩人の革篭手",map).equals("狩人の革篭手"))throw new AssertionError("original collision");
  if(!DexText.decode("稼","changed",Collections.singletonMap((int)'稼',"가")).equals("가"))throw new AssertionError("custom glyph");
  String name=args[2]+"_jpn.gmd";
  String[] values=DexText.names(args[0]+"/nativeNX/table/"+name,args[1]+"/nativeNX/table/"+name,map);
  for(String value:values)System.out.println(Base64.getEncoder().encodeToString(value.getBytes("UTF-8")));
 }
}
