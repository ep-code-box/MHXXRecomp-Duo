package io.github.morerokk.mhgurecomp;

import android.content.Context;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;

/** Native game HUD without a second Presentation or gamepad focus transfer. */
final class DexBattleView extends SurfaceView implements SurfaceHolder.Callback {
    private int finger = -1;
    private static native void nativeSurface(Surface surface);
    private static native void nativeTouch(boolean down, float x, float y);
    private static native void nativeCancel();
    private static native void nativeProwler(boolean prowler);
    private Boolean prowlerMode;
    void setProwler(boolean value){
        if(prowlerMode!=null&&prowlerMode==value)return;
        releaseTouch();
        try{nativeProwler(value);prowlerMode=value;}catch(UnsatisfiedLinkError ignored){}
    }
    DexBattleView(Context context) {
        super(context);
        setFocusable(false);
        setZOrderMediaOverlay(true);  // (over the game's own surface when both are in one window)
        getHolder().addCallback(this);
    }
    @Override public void surfaceCreated(SurfaceHolder holder) { attach(holder); }
    @Override public void surfaceChanged(SurfaceHolder holder, int format, int w, int h) { attach(holder); }
    private void attach(SurfaceHolder holder) {
        try { nativeSurface(getVisibility() == View.VISIBLE ? holder.getSurface() : null); }
        catch (UnsatisfiedLinkError ignored) { }
    }
    private void finishTouch() {
        finger = -1;
        try { nativeTouch(false, 0, 0); } catch (UnsatisfiedLinkError ignored) { }
    }
    void releaseTouch() {
        finishTouch();
        try { nativeCancel(); } catch (UnsatisfiedLinkError ignored) { }
    }
    @Override public void surfaceDestroyed(SurfaceHolder holder) {
        releaseTouch();
        try { nativeSurface(null); } catch (UnsatisfiedLinkError ignored) { }
    }
    @Override protected void onWindowVisibilityChanged(int visibility) {
        super.onWindowVisibilityChanged(visibility);
        if (visibility != View.VISIBLE) releaseTouch();
    }
    @Override public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) finger = event.getPointerId(0);
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL ||
            (action == MotionEvent.ACTION_POINTER_UP && event.getPointerId(event.getActionIndex()) == finger)) {
            if (action == MotionEvent.ACTION_CANCEL) releaseTouch(); else finishTouch();
            return true;
        }
        int index = event.findPointerIndex(finger);
        if (index >= 0 && getWidth() > 0 && getHeight() > 0) {
            try { nativeTouch(true, event.getX(index) / getWidth(), event.getY(index) / getHeight()); }
            catch (UnsatisfiedLinkError ignored) { }
        }
        return true;
    }
}
