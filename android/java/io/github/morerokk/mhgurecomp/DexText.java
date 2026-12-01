package io.github.morerokk.mhgurecomp;
import java.io.*;
import java.nio.charset.*;
import java.util.*;
import java.util.zip.*;

/** Pure reader for the game's GMD/ARC/GFD text and active patch glyph map. */
final class DexText {
 static int u16(byte[] b,int p){return (b[p]&255)|((b[p+1]&255)<<8);}
 static int u32(byte[] b,int p){return u16(b,p)|(u16(b,p+2)<<16);}
 static byte[] read(String path)throws IOException {
  if(path==null)throw new IOException("text path unavailable");File f=new File(path);
  if(f.length()<4||f.length()>32*1024*1024)throw new IOException("text file size");
  try(InputStream in=new FileInputStream(f);ByteArrayOutputStream out=new ByteArrayOutputStream()){
   byte[] b=new byte[32768];int n;while((n=in.read(b))!=-1)out.write(b,0,n);return out.toByteArray();
  }
 }
 static String[] strings(byte[] b)throws IOException {
  if(b.length<36||b[0]!='G'||b[1]!='M'||b[2]!='D'||b[3]!=0)throw new IOException("GMD header");
  int count=u32(b,24),size=u32(b,32),p=b.length-size;
  if(count<0||count>100000||size<0||p<36)throw new IOException("GMD bounds");
  String[] result=new String[count];
  for(int i=0;i<count;i++){int start=p;while(p<b.length&&b[p]!=0)p++;if(p==b.length)throw new IOException("GMD terminator");result[i]=new String(b,start,p-start,StandardCharsets.UTF_8);p++;}
  return result;
 }
 static byte[] member(byte[] arc,String wanted)throws IOException {
  if(arc.length<12||arc[0]!='A'||arc[1]!='R'||arc[2]!='C'||arc[3]!=0)throw new IOException("ARC header");
  int count=u16(arc,6);if(12L+80L*count>arc.length)throw new IOException("ARC directory");
  for(int i=0;i<count;i++){
   int p=12+i*80,end=p;while(end<p+64&&arc[end]!=0)end++;
   String name=new String(arc,p,end-p,StandardCharsets.UTF_8);if(!name.equals(wanted))continue;
   int size=u32(arc,p+68),expected=u32(arc,p+72)&0x1fffffff,off=u32(arc,p+76);
   if(size<0||off<0||(long)off+size>arc.length||expected<4||expected>16*1024*1024)throw new IOException("ARC member bounds");
   if(size==expected&&arc[off]!=0x78)return Arrays.copyOfRange(arc,off,off+size);
   try(InputStream in=new InflaterInputStream(new ByteArrayInputStream(arc,off,size));ByteArrayOutputStream out=new ByteArrayOutputStream()){
    byte[] block=new byte[8192];int n;while((n=in.read(block))!=-1){if(out.size()+n>expected)throw new IOException("ARC inflate bounds");out.write(block,0,n);}
    if(out.size()!=expected)throw new IOException("ARC inflate size");return out.toByteArray();
   }
  }
  throw new IOException("ARC member unavailable: "+wanted);
 }
 static Map<Integer,String> fontMap(byte[] arc)throws IOException {
  byte[] f=member(arc,"GUI\\02_common\\font\\font_festa");
  if(f.length<32)throw new IOException("font header");
  int n=u32(f,28);if(n<2350||20L*n>f.length-32)throw new IOException("font glyph count");
  int base=f.length-20*n,start=-1;for(int j=0;j<n;j++)if(u32(f,base+20*j)==0x7a00){start=j;break;}
  if(start<0||start+2350>n)throw new IOException("Hangul glyph map unavailable");
  Map<Integer,String> map=new HashMap<>();Charset kr=Charset.forName("EUC-KR");
  for(int j=0;j<2350;j++)map.put(u32(f,base+20*(start+j)),new String(new byte[]{(byte)(176+j/94),(byte)(161+j%94)},kr));
  return map;
 }
 static String decode(String value,String original,Map<Integer,String> map){
  StringBuilder s=new StringBuilder();boolean patched=!value.equals(original);
  for(int p=0;p<value.length();){int c=value.codePointAt(p);p+=Character.charCount(c);String hangul=patched?map.get(c):null;if(hangul!=null)s.append(hangul);else s.appendCodePoint(c);}
  String cleaned=s.toString().replaceAll("<[^>]*>","").replace("\r\n","\n");
  int begin=0,end=cleaned.length();
  while(begin<end&&(Character.isWhitespace(cleaned.charAt(begin))||Character.isSpaceChar(cleaned.charAt(begin))))begin++;
  while(end>begin&&(Character.isWhitespace(cleaned.charAt(end-1))||Character.isSpaceChar(cleaned.charAt(end-1))))end--;
  return cleaned.substring(begin,end);
 }
 static String[] names(String effective,String original,Map<Integer,String> map)throws IOException {
  return names(read(effective),read(original),map);
 }
 static String[] names(byte[] effective,byte[] original,Map<Integer,String> map)throws IOException {
  String[] current=strings(effective),base=strings(original);
  if(current.length!=base.length)throw new IOException("name table revision mismatch");
  for(int i=0;i<current.length;i++)current[i]=decode(current[i],base[i],map);
  return current;
 }
}
