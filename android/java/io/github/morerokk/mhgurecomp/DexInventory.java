package io.github.morerokk.mhgurecomp;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;

/** Read-only MHXX save snapshot; inventory changes appear after the next game save. */
final class DexInventory {
    static int u16(byte[] b,int p){return (b[p]&255)|((b[p+1]&255)<<8);}
    static int u32(byte[] b,int p){return u16(b,p)|(u16(b,p+2)<<16);}
    static int packed(byte[] b,int start,int slot){
        int bit=slot*19,p=start+bit/8,shift=bit%8;long v=0;
        for(int j=0;j<4;j++)v|=(long)(b[p+j]&255)<<(j*8);
        return (int)((v>>>shift)&0x7ffff);
    }
    static JSONObject read(File file) throws Exception {
        if(!file.isFile())throw new IOException("저장된 system 파일이 없어요.");
        long stamp=file.lastModified();
        if(file.length()!=0x481dac)throw new IOException("MHXX 세이브 크기를 확인할 수 없어요.");
        byte[] b=new byte[0x481dac];
        try(FileInputStream in=new FileInputStream(file)){int n,p=0;while(p<b.length&&(n=in.read(b,p,b.length-p))>0)p+=n;if(p!=b.length)throw new IOException("세이브를 끝까지 읽지 못했어요.");}
        if(file.lastModified()!=stamp)throw new IOException("게임이 저장 중이에요. 잠시 후 다시 불러오세요.");
        int slot=b[43]&255;if(slot>2||b[40+slot]==0)slot=0;
        int base=36+u32(b,52+4*slot);
        if(base<64||base+0x2c500>=b.length)throw new IOException("캐릭터 위치가 올바르지 않아요.");
        JSONObject out=new JSONObject(),items=new JSONObject(),loose=new JSONObject(),pouch=new JSONObject();
        JSONArray cleared=new JSONArray();for(int i:DexSaveProgress.cleared(b,base))cleared.put(i);
        out.put("clearedIndices",cleared);out.put("villageStars",DexSaveProgress.village(b,base));out.put("hubStars",DexSaveProgress.hub(b,base));
        for(int i=0;i<2300;i++){int v=packed(b,base+0x278,i),id=v&4095,count=v>>>12;if(id>0&&count>0){String k=""+id;items.put(k,items.optInt(k)+count);loose.put(k,loose.optInt(k)+count);}}
        // The pouch can contain materials too; include it once, separately from box stacks.
        for(int i=0;i<32;i++){int v=packed(b,base+0x27bf,i),id=v&4095,count=v>>>12;if(id>0&&count>0){String k=""+id;items.put(k,items.optInt(k)+count);pouch.put(k,pouch.optInt(k)+count);}}
        out.put("pouchItems",pouch);
        JSONArray gear=new JSONArray(),equipped=new JSONArray();
        for(int i=0;i<7;i++)equipped.put(u16(b,base+0x23b39+i*2));
        for(int i=0;i<2000;i++){
            int p=base+0x62ee+i*36,w=u16(b,p),type=w&31;if(type==0)continue;
            JSONObject g=new JSONObject();g.put("box",i);g.put("type",type);g.put("id",u16(b,p+2));g.put("level",((w>>>5)&31)+1);
            JSONArray decos=new JSONArray();for(int j=0;j<3;j++){int d=u16(b,p+6+2*j);if(d>0){decos.put(d);String k=""+d;loose.put(k,loose.optInt(k)+1);}}
            g.put("decos",decos);
            if(type==6){JSONArray points=new JSONArray();for(int j=0;j<2;j++){int t=b[p+12+j]&255,v=b[p+14+j];if(t>0)points.put(new JSONArray().put(t).put(v));}g.put("skills",points);g.put("slots",b[p+16]&255);}
            gear.put(g);
        }
        int end=base;while(end<base+32&&b[end]!=0)end++;
        out.put("name",new String(b,base,end-base,"UTF-8"));out.put("slot",slot+1);out.put("saved",stamp);out.put("items",items);out.put("decoAvailable",loose);out.put("gear",gear);out.put("equipped",equipped);out.put("cls",b[base+0x23b47]&255);out.put("style",b[base+0x23b4c]&255);out.put("gender",b[base+0x23b4b]&255);
        return out;
    }
}
