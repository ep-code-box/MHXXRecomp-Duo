package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.InputStream;
import java.io.ByteArrayOutputStream;

/** Private atlases generated from the builder's game files; available before native startup. */
final class DexUiAssets {
    private static Context context;
    static void init(Context c) { context=c.getApplicationContext(); }
    static Bitmap bitmap(String name) {
        if(context==null)return null;
        try(InputStream in=context.getAssets().open("companion_ui/"+name+".png")) {
            BitmapFactory.Options options=new BitmapFactory.Options();options.inScaled=false;
            Bitmap b=BitmapFactory.decodeStream(in,null,options);
            if(b==null)throw new java.io.IOException("invalid PNG");
            return b;
        }catch(Exception e){android.util.Log.w("MHXXDex","packaged UI "+name+": "+e);return null;}
    }
    static byte[] items() throws java.io.IOException {
        if(context==null)throw new java.io.IOException("UI assets not initialized");
        try(InputStream in=context.getAssets().open("companion_ui/items.bin");ByteArrayOutputStream out=new ByteArrayOutputStream()) {
            byte[] buffer=new byte[8192];int n;while((n=in.read(buffer))!=-1)out.write(buffer,0,n);return out.toByteArray();
        }
    }
}
