package com.yooko.arenacoliseum;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.util.Log;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * New versions of the game from its public releases. Android only accepts them with the
 * signature of the installed one, and asks the person the first time. An app for a store
 * leaves the "actualizador" mark out of the manifest, and then nothing here runs.
 */
class Actualizador {
    static final int BUSCANDO = 0, AL_DIA = 1, HAY_NUEVA = 2, SIN_RED = 3, BAJANDO = 4, ESPERANDO = 5, FALLO = 6, APAGADO = 7;
    private static final String AVISO = "com.yooko.arenacoliseum.INSTALACION";
    volatile int estado = BUSCANDO, avance;
    volatile String nueva = "";
    private volatile String enlace = "";
    private volatile boolean pidiendoPermiso;
    private final Activity juego;
    private final String fuente;
    private BroadcastReceiver oido;

    Actualizador(Activity juego) {
        this.juego = juego; String direccion = null;
        try {
            Bundle datos = juego.getPackageManager().getApplicationInfo(juego.getPackageName(), PackageManager.GET_META_DATA).metaData;
            direccion = datos == null ? null : datos.getString("actualizador");
        } catch (Exception e) { Log.w("ArenaColiseum", "sin actualizador", e); }
        fuente = direccion; if (fuente == null) estado = APAGADO;
    }

    private static HttpURLConnection abrir(String direccion) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(direccion).openConnection();
        c.setConnectTimeout(10000); c.setReadTimeout(30000); c.setRequestProperty("User-Agent", "ArenaColiseum");
        if (c.getResponseCode() != 200) throw new Exception("respuesta " + c.getResponseCode());
        return c;
    }
    private static boolean mayor(String a, String b) {  // 4.10.0 > 4.9.2
        String[] x = a.split("\\."), y = b.split("\\.");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            int p = i < x.length ? Integer.parseInt(x[i].trim()) : 0, q = i < y.length ? Integer.parseInt(y[i].trim()) : 0;
            if (p != q) return p > q;
        }
        return false;
    }

    void buscar() {
        if (fuente == null || estado == BAJANDO || estado == ESPERANDO) return;
        estado = BUSCANDO;
        new Thread(new Runnable() { public void run() {
            try {
                HttpURLConnection c = abrir(fuente); ByteArrayOutputStream todo = new ByteArrayOutputStream(); InputStream in = c.getInputStream(); byte[] trozo = new byte[8192];
                for (int n; (n = in.read(trozo)) > 0 && todo.size() < 2000000;) todo.write(trozo, 0, n);
                c.disconnect();
                JSONObject version = new JSONObject(todo.toString("UTF-8")); String numero = version.getString("tag_name").replaceFirst("^v", ""), app = "";
                JSONArray archivos = version.getJSONArray("assets");
                for (int i = 0; i < archivos.length(); i++) if (archivos.getJSONObject(i).getString("name").endsWith(".apk")) app = archivos.getJSONObject(i).getString("browser_download_url");
                String mia = juego.getPackageManager().getPackageInfo(juego.getPackageName(), 0).versionName;
                nueva = numero; enlace = app; estado = mayor(numero, mia) && !app.isEmpty() ? HAY_NUEVA : AL_DIA;
                Log.i("ArenaColiseum", "version " + mia + ", publicada " + numero + ", estado " + estado);
            } catch (Exception e) { Log.w("ArenaColiseum", "no se pudo buscar la version", e); estado = SIN_RED; }
        } }).start();
    }

    void instalar() {
        if (enlace.isEmpty() || estado == BAJANDO) return;
        if (Build.VERSION.SDK_INT >= 26 && !juego.getPackageManager().canRequestPackageInstalls()) {
            pidiendoPermiso = true; estado = ESPERANDO;
            try { juego.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + juego.getPackageName()))); }
            catch (Exception e) { pidiendoPermiso = false; estado = FALLO; }
            return;
        }
        estado = BAJANDO; avance = 0;
        new Thread(new Runnable() { public void run() {
            PackageInstaller.Session sesion = null;
            try {
                escuchar();
                PackageInstaller instalador = juego.getPackageManager().getPackageInstaller();
                PackageInstaller.SessionParams datos = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                datos.setAppPackageName(juego.getPackageName());
                if (Build.VERSION.SDK_INT >= 31) datos.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
                int numero = instalador.createSession(datos); sesion = instalador.openSession(numero);
                HttpURLConnection c = abrir(enlace); long total = c.getContentLength(), van = 0;
                InputStream in = c.getInputStream(); OutputStream out = sesion.openWrite("juego", 0, total > 0 ? total : -1); byte[] trozo = new byte[65536];
                for (int n; (n = in.read(trozo)) > 0;) { out.write(trozo, 0, n); van += n; if (total > 0) avance = (int) (van * 100 / total); }
                if (total > 0 && van != total) throw new Exception("descarga incompleta");
                sesion.fsync(out); out.close(); c.disconnect(); avance = 100; estado = ESPERANDO;
                Intent aviso = new Intent(AVISO).setPackage(juego.getPackageName());
                PendingIntent respuesta = PendingIntent.getBroadcast(juego, numero, aviso, PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0));
                sesion.commit(respuesta.getIntentSender()); sesion.close();
            } catch (Exception e) {
                Log.w("ArenaColiseum", "no se pudo actualizar", e); estado = FALLO;
                if (sesion != null) try { sesion.abandon(); } catch (Exception otra) { }
            }
        } }).start();
    }

    private synchronized void escuchar() {
        if (oido != null) return;
        oido = new BroadcastReceiver() { @Override public void onReceive(Context c, Intent aviso) {
            int como = aviso.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            Log.i("ArenaColiseum", "instalacion: " + como + " " + aviso.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
            if (como == PackageInstaller.STATUS_PENDING_USER_ACTION) { Intent pregunta = aviso.getParcelableExtra(Intent.EXTRA_INTENT); if (pregunta != null) juego.startActivity(pregunta); }
            else if (como != PackageInstaller.STATUS_SUCCESS) estado = FALLO;  // on success Android closes the game
        } };
        IntentFilter filtro = new IntentFilter(AVISO);
        if (Build.VERSION.SDK_INT >= 33) juego.registerReceiver(oido, filtro, Context.RECEIVER_NOT_EXPORTED); else juego.registerReceiver(oido, filtro);
    }

    void alVolver() {  // from the settings, with or without the permission
        if (!pidiendoPermiso) return;
        pidiendoPermiso = false; estado = HAY_NUEVA;
        if (Build.VERSION.SDK_INT < 26 || juego.getPackageManager().canRequestPackageInstalls()) instalar();
    }
    void cerrar() { if (oido != null) { juego.unregisterReceiver(oido); oido = null; } }
}
