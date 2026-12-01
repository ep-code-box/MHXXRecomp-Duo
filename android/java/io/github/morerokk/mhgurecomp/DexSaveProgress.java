package io.github.morerokk.mhgurecomp;
/** Read-only MHXX quest completion bitmap, indexed by the game's quest_group list. */
final class DexSaveProgress {
 static int u16(byte[] b,int p){return (b[p]&255)|((b[p+1]&255)<<8);}
 static int[] cleared(byte[] b,int base){
  if(base<64||base+0x2c4de>b.length)throw new IllegalArgumentException("progress bounds");
  int count=0;for(int i=1;i<1509;i++)if((b[base+0x2c77+(i>>3)]&(1<<(i&7)))!=0)count++;
  int[] result=new int[count];for(int i=1,j=0;i<1509;i++)if((b[base+0x2c77+(i>>3)]&(1<<(i&7)))!=0)result[j++]=i;
  return result;
 }
 static int village(byte[] b,int base){int n=u16(b,base+0x2c4da);if(n<1||n>10)throw new IllegalArgumentException("village progress");return n;}
 static int hub(byte[] b,int base){int n=u16(b,base+0x2c4dc);if(n<1||n>13)throw new IllegalArgumentException("hub progress");return n;}
}
