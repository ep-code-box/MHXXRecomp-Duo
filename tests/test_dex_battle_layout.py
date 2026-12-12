#!/usr/bin/env python3
"""Run the production Java layout helper without Android: all favourites must fit and never overlap."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
java=Path('/Library/Java/JavaVirtualMachines/temurin-21.jdk/Contents/Home/bin')
with tempfile.TemporaryDirectory(prefix='mhxx-slot-test-') as tmp:
    target=Path(tmp)/'BattleLayoutCheck.java'
    target.write_text('''package io.github.morerokk.mhgurecomp;
public class BattleLayoutCheck {
 static void check(boolean ok,String message){if(!ok)throw new AssertionError(message);}
 static boolean overlaps(float[] a,float[] b){return a[0]<b[2]&&b[0]<a[2]&&a[1]<b[3]&&b[1]<a[3];}
 static void run(int w,int h,float d){
  DexBattleLayout g=new DexBattleLayout(w,h,d);float[][] b=new float[16][4];float[] m=new float[4],a=new float[4],q=new float[4];
  g.mapBounds(m);g.artBounds(a);g.weaknessBounds(q);
  check(m[2]-m[0]==m[3]-m[1],"map must be square");
  check(q[1]-m[3]==g.gap,"map/weakness gap");check(q[2]==m[2]&&q[0]==m[0],"centre edges align");
  for(int i=0;i<16;i++){
   g.slotBounds(i,b[i]);float[] box=b[i];check(box[0]>=0&&box[2]<=w&&box[1]>=0&&box[3]<=h,"offscreen slot "+i);
   check(box[2]>box[0]&&box[3]>box[1],"empty slot");check(!overlaps(box,m)&&!overlaps(box,q),"slot covers centre");
   for(int j=0;j<i;j++)check(!overlaps(box,b[j]),"overlap "+i+"/"+j);
   if(!DexBattleLayout.prowlerOnly(i))check(!overlaps(box,a),"hunter favourite covers arts");
  }
  check(b[7][0]-b[0][2]==g.gap,"left horizontal gap");check(m[0]-b[7][2]==g.gap,"left/map gap");check(b[5][0]-m[2]==g.gap,"map/right gap");
  check(b[6][0]-b[5][2]==g.gap,"right horizontal gap");
  int[] rows={0,1,2,12};for(int i=1;i<4;i++)check(b[rows[i]][1]-b[rows[i-1]][3]==g.gap,"row gap");
  check(q[1]==b[3][1]&&q[3]==b[3][3],"weakness matches bottom favourite height");
  check(a[1]==b[5][1]&&a[3]==b[10][3],"arts occupy upper two rows");
  check(b[14][1]==g.y[2]&&b[3][1]==g.y[3],"hunter has lower two favourite rows");
  check(b[10][1]==g.y[1]&&b[11][1]==g.y[1],"existing Prowler IDs stay in second row");
  int hunter=0;for(int i=0;i<16;i++)if(!DexBattleLayout.prowlerOnly(i))hunter++;check(hunter==12,"hunter 8 left + 4 right");
 }
 public static void main(String[] args){run(1280,780,1.75f);run(731,431,1);run(960,600,1.5f);run(480,720,1);System.out.println("PASS: 16 stable slots; square map; equal gaps; four rows; hunter 2-row arts/2-row favourites; aligned weakness; multiple sizes");}
}''')
    subprocess.run([str(java/'javac'),'-d',tmp,str(root/'android/java/io/github/morerokk/mhgurecomp/DexBattleLayout.java'),str(target)],check=True)
    subprocess.run([str(java/'java'),'-cp',tmp,'io.github.morerokk.mhgurecomp.BattleLayoutCheck'],check=True)
