#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];java=Path('/Library/Java/JavaVirtualMachines/temurin-21.jdk/Contents/Home/bin')
with tempfile.TemporaryDirectory(prefix='mhxx-startup-') as tmp:
 p=Path(tmp)/'StartupCheck.java';p.write_text('''package io.github.morerokk.mhgurecomp;
public class StartupCheck {
 static void check(boolean b){if(!b)throw new AssertionError();}
 public static void main(String[] args){
  DexStartupState s=new DexStartupState();check(s.waiting(false));check(s.waiting(true));
  check(!s.sample(true));check(s.waiting(true));s.sample(false);check(!s.sample(true));check(s.waiting(true));
  check(s.sample(true));check(!s.waiting(true));check(s.waiting(false));
  for(int i=0;i<20;i++)check(!s.sample(false));check(!s.waiting(true));
  DexStartupState fresh=new DexStartupState();check(fresh.waiting(true));
  System.out.println("PASS: title waits even with saved file; two stable player samples; save required; transient loading keeps active UI; fresh session waits again");
 }
}''')
 subprocess.run([str(java/'javac'),'-d',tmp,str(root/'android/java/io/github/morerokk/mhgurecomp/DexStartupState.java'),str(p)],check=True)
 subprocess.run([str(java/'java'),'-cp',tmp,'io.github.morerokk.mhgurecomp.StartupCheck'],check=True)
