package com.yooko.arenacoliseum;

import android.app.NativeActivity;
import android.os.Bundle;
import android.view.SurfaceHolder;
import android.view.View;

/** The game is native code; this hides the bars of the system and hands over the screen once it is sideways. */
public class Juego extends NativeActivity {
    private boolean given;  // the native side already has the surface

    private void hideBars() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }
    @Override protected void onCreate(Bundle state) { super.onCreate(state); hideBars(); }
    @Override public void onWindowFocusChanged(boolean focused) { super.onWindowFocusChanged(focused); if (focused) hideBars(); }

    // The game measures the screen only once. Opened with the phone upright, the
    // first surface is a tall one that lasts a moment: wait for the wide one.
    @Override public void surfaceCreated(SurfaceHolder holder) { given = false; }
    @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        if (!given && (width > height || isInMultiWindowMode())) { given = true; super.surfaceCreated(holder); }
        if (given) super.surfaceChanged(holder, format, width, height);
    }
    @Override public void surfaceRedrawNeeded(SurfaceHolder holder) { if (given) super.surfaceRedrawNeeded(holder); }
    @Override public void surfaceDestroyed(SurfaceHolder holder) { if (given) super.surfaceDestroyed(holder); given = false; }
}
