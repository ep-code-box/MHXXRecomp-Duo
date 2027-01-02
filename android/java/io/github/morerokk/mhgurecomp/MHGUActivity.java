// The app's activity: SDL's own, which also keeps the status and navigation bars hidden. SDL asks for that with the
// system UI flags it set before Android 11, which newer Android versions (the app targets 15) don't always follow, so
// the bars stayed over the game on some devices. A swipe from the edge still shows them for a moment (and they hide
// again by themselves).
// It also asks to share the log after a crash (LogActivity), before the game starts and writes a new one.
package io.github.morerokk.mhgurecomp;

import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

import org.libsdl.app.SDLActivity;

public class MHGUActivity extends SDLActivity {
    public static native long nativeDexQuest();
    public static native int nativeDexTown();
    public static native boolean nativeDexReady();
    public static native boolean nativeDexKey();
    public static native String nativeDexShop();
    public static native String nativeDexTextPath(int table,boolean original);
    // Called only by the native update worker, never on the Android UI thread.
    public static String fetchRelease(String url) { return ReleaseHttp.get(url); }
    private android.widget.TextView modStatus;

    public void modProgress(int current, int total, int files) {
        runOnUiThread(new Runnable() {
            @Override public void run() { showModProgress(current, total, files); }
        });
    }

    private void showModProgress(int current, int total, int files) {
        if (isFinishing() || isDestroyed()) return;
        if (current == 0) {
            if (modStatus != null) {
                if (modStatus.getParent() instanceof android.view.ViewGroup)
                    ((android.view.ViewGroup) modStatus.getParent()).removeView(modStatus);
                modStatus = null;
            }
            return;
        }
        if (modStatus == null) {
            modStatus = new android.widget.TextView(this);
            modStatus.setTextSize(18);
            modStatus.setTextColor(0xffffffff);
            modStatus.setBackgroundColor(0xdd151820);
            int pad = Math.round(16 * getResources().getDisplayMetrics().density);
            modStatus.setPadding(pad, pad, pad, pad);
            int wrap = android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
            addContentView(modStatus, new android.widget.FrameLayout.LayoutParams(
                    wrap, wrap, android.view.Gravity.CENTER));
        }
        boolean ko = "ko".equals(java.util.Locale.getDefault().getLanguage());
        modStatus.setText((ko ? "모드 적용 중  " : "Applying mods  ") + current + "/" + total
                + (ko ? "  ·  파일 " : "  ·  Files ") + files);
    }

    private DexCompanion dex;

    // Both sticks pressed together: with one screen, the companion over the game (DexCompanion.toggle). The presses
    // still go to the game.
    private boolean leftStick, rightStick, toggled;
    private static boolean keyOn() { try { return nativeDexKey(); } catch (UnsatisfiedLinkError e) { return true; } }  // (the port menu: L3+R3 on/off)
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        if (key == KeyEvent.KEYCODE_BUTTON_THUMBL || key == KeyEvent.KEYCODE_BUTTON_THUMBR) {
            boolean down = event.getAction() == KeyEvent.ACTION_DOWN;
            if (key == KeyEvent.KEYCODE_BUTTON_THUMBL) leftStick = down; else rightStick = down;
            if (leftStick && rightStick && !toggled) { toggled = true; if (dex != null && keyOn()) dex.toggle(); }
            else if (!leftStick && !rightStick) toggled = false;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override protected void onStart() {
        super.onStart();
        if (dex == null) dex = new DexCompanion(this);
        dex.start();
    }

    @Override protected void onStop() {
        if (dex != null) dex.stop();
        super.onStop();
    }

    @Override
    protected void onCreate(Bundle saved) {
        if (saved == null) offerCrashLog();  // (before SDL starts the game, which starts log.txt over)
        super.onCreate(saved);
        hideBars();
        hideBarsSoon();
    }

    // The last run stopped on an error (runtime/platform/android.c left the marker): keep its log as crash-log.txt and
    // ask whether to share it. (A crash that comes back right away leaves a new marker for the next start.)
    private void offerCrashLog() {
        File dir = getExternalFilesDir(null);
        if (dir == null) return;
        File marker = new File(dir, "last-run-crashed");
        if (!marker.exists()) return;
        marker.delete();
        File log = new File(dir, LogProvider.LOG), kept = new File(dir, LogProvider.CRASH_LOG);
        if (!log.isFile()) return;
        try (InputStream in = new FileInputStream(log); OutputStream out = new FileOutputStream(kept)) {
            byte[] buf = new byte[65536];
            for (int n; (n = in.read(buf)) > 0;) out.write(buf, 0, n);
        } catch (IOException e) {
            return;
        }
        startActivity(new Intent(this, LogActivity.class).putExtra(LogActivity.CRASH, true));
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) { hideBars(); hideBarsSoon(); unbufferedSticks(); }  // (back from a picker, the notification shade, the keyboard...)
    }

    // Android holds a controller's stick, trigger and (on many pads) d-pad movement back until the screen's next frame
    // and hands it over then, batched: up to a refresh (16.7 ms at 60 Hz) of input lag that a PC doesn't have. Buttons
    // aren't held. Asked on the window's root view, which the window reads it from (0 first: asking for the same
    // source again isn't passed on, and the window may not have been there to hear the first time).
    private void unbufferedSticks() {
        if (Build.VERSION.SDK_INT < 30 || getWindow() == null) return;
        View v = getWindow().getDecorView();
        v.requestUnbufferedDispatch(InputDevice.SOURCE_CLASS_NONE);
        v.requestUnbufferedDispatch(InputDevice.SOURCE_CLASS_JOYSTICK);
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideBars();
    }

    // Some devices (handhelds with their own Android builds) show the bar again a moment after the window appears, after the
    // first hide: SDL sets its own flags when it creates the window. So hide once more shortly after the start and each time the
    // window comes back.
    private final Handler later = new Handler(Looper.getMainLooper());
    private final Runnable again = new Runnable() {
        @Override
        public void run() {
            hideBars();
        }
    };

    private void hideBarsSoon() {
        later.removeCallbacks(again);
        later.postDelayed(again, 300);
        later.postDelayed(again, 1000);
        later.postDelayed(again, 3000);
    }

    private void hideBars() {
        Window w = getWindow();
        if (w == null) return;
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            WindowInsetsController c = w.getInsetsController();
            if (c != null) {
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                c.hide(WindowInsets.Type.systemBars());
            }
            w.getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        }
    }
}
