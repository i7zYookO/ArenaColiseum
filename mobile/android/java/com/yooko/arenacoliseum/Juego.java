package com.yooko.arenacoliseum;

import android.app.Dialog;
import android.app.NativeActivity;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.os.Bundle;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.SurfaceHolder;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.TextView;

/** The game is native code; this hides the bars of the system and hands over the screen once it is sideways. */
public class Juego extends NativeActivity {
    private boolean given;  // the native side already has the surface

    // The text field: a strip over the keyboard of the phone. The game reads it every frame.
    private volatile String texto = "";
    private volatile int estado;  // 0 closed, 1 writing, 2 finished with the button of the keyboard
    private Dialog tira;
    private EditText campo;

    public String leerTexto() { return texto; }
    public int estadoTeclado() { return estado; }
    public void cerrarTeclado() { runOnUiThread(new Runnable() { public void run() { quitar(0); } }); }
    // Only if the field is still as the game read it: otherwise a letter typed meanwhile would be lost.
    public void cambiarTexto(final String leido, final String nuevo) {
        runOnUiThread(new Runnable() { public void run() {
            if (campo == null || !campo.getText().toString().equals(leido)) return;
            campo.setText(nuevo); campo.setSelection(campo.length());
        } });
    }
    public void escribir(final String inicial, final boolean codigo, final int largo, final String pista) {
        texto = inicial; estado = 1;
        runOnUiThread(new Runnable() { public void run() { abrir(inicial, codigo, largo, pista); } });
    }

    private void quitar(int como) {
        if (tira == null) { estado = como; return; }
        Dialog vieja = tira; tira = null; campo = null; estado = como;
        vieja.dismiss();
        hideBars();
    }

    private void abrir(String inicial, boolean codigo, int largo, String pista) {
        if (tira != null) { Dialog vieja = tira; tira = null; vieja.dismiss(); }
        final float dp = getResources().getDisplayMetrics().density;
        campo = new EditText(this) {
            @Override public boolean onKeyPreIme(int tecla, KeyEvent evento) {  // back closes everything at once
                if (tecla == KeyEvent.KEYCODE_BACK) { if (evento.getAction() == KeyEvent.ACTION_UP) quitar(0); return true; }
                return super.onKeyPreIme(tecla, evento);
            }
        };
        campo.setSingleLine(true);
        campo.setInputType(InputType.TYPE_CLASS_TEXT | (codigo ? InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD : InputType.TYPE_TEXT_FLAG_CAP_SENTENCES));
        campo.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN);
        campo.setFilters(new InputFilter[] {new InputFilter.LengthFilter(largo)});
        campo.setHint(pista); campo.setHintTextColor(0xFF9A92C0); campo.setTextColor(Color.WHITE); campo.setTextSize(codigo ? 26 : 20);
        if (codigo) { campo.setTypeface(android.graphics.Typeface.MONOSPACE, android.graphics.Typeface.BOLD); campo.setGravity(Gravity.CENTER); }
        campo.setBackgroundColor(0xFF221D3E); campo.setPadding((int) (20 * dp), (int) (8 * dp), (int) (20 * dp), (int) (8 * dp));
        campo.setText(inicial); campo.setSelection(campo.length());
        campo.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {}
            public void afterTextChanged(Editable s) { texto = s.toString(); }
        });
        campo.setOnEditorActionListener(new TextView.OnEditorActionListener() {
            public boolean onEditorAction(TextView v, int accion, KeyEvent evento) { if (campo != null) texto = campo.getText().toString(); quitar(2); return true; }
        });
        final Dialog nueva = new Dialog(this); tira = nueva;
        nueva.requestWindowFeature(Window.FEATURE_NO_TITLE);
        nueva.setContentView(campo);
        nueva.setCanceledOnTouchOutside(true);
        nueva.setOnCancelListener(new android.content.DialogInterface.OnCancelListener() { public void onCancel(android.content.DialogInterface d) { if (tira == d) quitar(0); } });
        Window ventana = nueva.getWindow();
        ventana.setBackgroundDrawable(new ColorDrawable(0xFF221D3E));
        ventana.setGravity(Gravity.BOTTOM);
        ventana.setLayout(WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.WRAP_CONTENT);
        ventana.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        ventana.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE | WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        nueva.show();
        campo.requestFocus();
        campo.postDelayed(new Runnable() { public void run() {  // some phones ignore the first request
            if (campo == null) return;
            ((InputMethodManager) getSystemService(INPUT_METHOD_SERVICE)).showSoftInput(campo, InputMethodManager.SHOW_IMPLICIT);
        } }, 150);
    }
    @Override protected void onPause() { quitar(0); super.onPause(); }

    private void hideBars() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }
    @Override protected void onCreate(Bundle state) { version = new Actualizador(this); super.onCreate(state); hideBars(); }
    @Override protected void onResume() { super.onResume(); version.alVolver(); }
    @Override protected void onDestroy() { version.cerrar(); super.onDestroy(); }

    // Updates: the game asks and draws, Actualizador does the work.
    private Actualizador version;
    public void buscarVersion() { version.buscar(); }
    public void instalarVersion() { runOnUiThread(new Runnable() { public void run() { version.instalar(); } }); }
    public int estadoVersion() { return version.estado; }
    public int avanceVersion() { return version.avance; }
    public String versionNueva() { return version.nueva; }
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
