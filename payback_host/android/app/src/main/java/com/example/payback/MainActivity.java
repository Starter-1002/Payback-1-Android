package com.example.payback;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.net.Uri;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.Toast;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Port de Payback (iOS 2.1) a Android: ejecuta el binario original con el motor nativo (engine.h).
 */
public class MainActivity extends Activity implements SurfaceHolder.Callback, SensorEventListener {
    static { System.loadLibrary("payback_engine"); }
    native long nativeCreate(String appDir, String docsDir, boolean lifted);
    native int  nativeRunFrame(long h);
    native void nativeBlit(long h, ByteBuffer rgba);
    native void nativeTouch(long h, int slot, int down, int x, int y);
    native void nativeAccel(long h, double x, double y, double z);
    native int  nativeAudio(long h, short[] out, int frames);
    native int  nativeAudioRate(long h);
    native void nativeDestroy(long h);

    static final int GW = 480, GH = 320, REQ_IPA = 1;
    private SurfaceView view; private SurfaceHolder holder;
    private volatile boolean running; private Thread loop;
    private final ConcurrentLinkedQueue<int[]> events = new ConcurrentLinkedQueue<>();   // los toques se aplican en el hilo del juego
    private volatile double ax, ay, az;
    private SensorManager sm;
    private float scale = 1, offX = 0, offY = 0;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        view = new SurfaceView(this); setContentView(view); holder = view.getHolder(); holder.addCallback(this);
        sm = (SensorManager) getSystemService(SENSOR_SERVICE);
        File app = new File(getFilesDir(), "Payback.app");
        if (!new File(app, "Payback").exists()) {
            Toast.makeText(this, "Elige tu archivo Payback .ipa", Toast.LENGTH_LONG).show();
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT); i.addCategory(Intent.CATEGORY_OPENABLE); i.setType("*/*");
            startActivityForResult(i, REQ_IPA);
        }
    }

    @Override protected void onActivityResult(int req, int res, Intent data) {
        if (req != REQ_IPA || res != RESULT_OK || data == null) return;
        final Uri uri = data.getData();
        new Thread(() -> {
            try { importIpa(uri); runOnUiThread(this::startGame); }
            catch (Exception e) { runOnUiThread(() -> Toast.makeText(this, "Error al importar el IPA: " + e, Toast.LENGTH_LONG).show()); }
        }).start();
    }

    /** Extrae Payload/Payback.app/** del IPA a la memoria privada de la aplicacion. */
    private void importIpa(Uri uri) throws Exception {
        File root = new File(getFilesDir(), "Payback.app"); String rootPath = root.getCanonicalPath() + File.separator;
        try (InputStream in = getContentResolver().openInputStream(uri); ZipInputStream z = new ZipInputStream(in)) {
            final String PFX = "Payload/Payback.app/"; ZipEntry e; byte[] buf = new byte[1 << 16];
            while ((e = z.getNextEntry()) != null) {
                String n = e.getName(); if (!n.startsWith(PFX) || e.isDirectory()) continue;
                File out = new File(root, n.substring(PFX.length())); if (!out.getCanonicalPath().startsWith(rootPath)) continue;   // anti zip-slip
                out.getParentFile().mkdirs();
                try (FileOutputStream o = new FileOutputStream(out)) { int r; while ((r = z.read(buf)) > 0) o.write(buf, 0, r); }
            }
        }
    }

    private void startGame() {
        if (running || holder.getSurface() == null || !holder.getSurface().isValid()) return;
        File app = new File(getFilesDir(), "Payback.app"); if (!new File(app, "Payback").exists()) return;
        File docs = new File(getFilesDir(), "docs"); docs.mkdirs();
        running = true;
        loop = new Thread(() -> gameLoop(app.getAbsolutePath(), docs.getAbsolutePath()), "payback-game"); loop.start();
    }

    private void gameLoop(String appDir, String docsDir) {
        long h = nativeCreate(appDir, docsDir, true);
        if (h == 0) { runOnUiThread(() -> Toast.makeText(this, "No se pudo iniciar el motor", Toast.LENGTH_LONG).show()); running = false; return; }
        Bitmap bmp = Bitmap.createBitmap(GW, GH, Bitmap.Config.ARGB_8888);
        ByteBuffer pix = ByteBuffer.allocateDirect(GW * GH * 4).order(ByteOrder.LITTLE_ENDIAN);

        int rate = 44100;
        int nativeRate = nativeAudioRate(h);
        if (nativeRate > 0) rate = nativeRate;

        int minBuf = AudioTrack.getMinBufferSize(rate, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT);
        int bufSize = Math.max(minBuf, rate * 2 * 2 / 5); // 400ms buffer

        AudioTrack at = new AudioTrack.Builder()
            .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
            .setAudioFormat(new AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setBufferSizeInBytes(bufSize).setTransferMode(AudioTrack.MODE_STREAM).build();
        at.play();

        short[] audio = new short[2 * 1470];            // 44100 Hz / 30 fotogramas por segundo
        final long targetFramePeriodNs = 1_000_000_000L / 30; // 30 FPS (~33.3ms)

        while (running) {
            long frameStart = System.nanoTime();

            int[] ev; while ((ev = events.poll()) != null) nativeTouch(h, ev[0], ev[1], ev[2], ev[3]);
            nativeAccel(h, ax, ay, az);
            if (nativeRunFrame(h) <= 0) break;
            nativeBlit(h, pix); pix.rewind(); bmp.copyPixelsFromBuffer(pix);
            Canvas c = holder.lockCanvas();
            if (c != null) {
                try {
                    float s = Math.min(c.getWidth() / (float) GW, c.getHeight() / (float) GH);
                    int w = (int) (GW * s), hgt = (int) (GH * s), ox = (c.getWidth() - w) / 2, oy = (c.getHeight() - hgt) / 2;
                    scale = s; offX = ox; offY = oy;
                    c.drawColor(0xFF000000); c.drawBitmap(bmp, new Rect(0, 0, GW, GH), new Rect(ox, oy, ox + w, oy + hgt), null);
                } finally { holder.unlockCanvasAndPost(c); }
            }
            int n = nativeAudio(h, audio, 1470);
            if (n > 0) at.write(audio, 0, 2 * n, AudioTrack.WRITE_NON_BLOCKING);

            long frameDurationNs = System.nanoTime() - frameStart;
            long sleepNs = targetFramePeriodNs - frameDurationNs;
            if (sleepNs > 0) {
                try { Thread.sleep(sleepNs / 1_000_000L, (int) (sleepNs % 1_000_000L)); } catch (InterruptedException ie) { break; }
            }
        }
        try { at.stop(); at.release(); } catch (Exception ignored) {}
        nativeDestroy(h); running = false;
    }

    // ---- entrada ----
    @Override public boolean onTouchEvent(MotionEvent m) {
        int act = m.getActionMasked(), idx = m.getActionIndex();
        if (act == MotionEvent.ACTION_CANCEL) { for (int s = 0; s < 5; s++) events.add(new int[]{s, 0, 0, 0}); return true; }
        for (int i = 0; i < m.getPointerCount(); i++) {
            int slot = m.getPointerId(i) % 5; boolean up = (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_POINTER_UP) && i == idx;
            int gx = Math.round((m.getX(i) - offX) / scale), gy = Math.round((m.getY(i) - offY) / scale);
            events.add(new int[]{slot, up ? 0 : 1, gx, gy});
        }
        return true;
    }
    // Hipotesis por verificar: UIAcceleration de iOS usa g con signo opuesto al de Android (cara arriba: z = -1 en iOS, +9,8 m/s2 en Android).
    @Override public void onSensorChanged(SensorEvent e) { final double g = 9.80665; ax = -e.values[0] / g; ay = -e.values[1] / g; az = -e.values[2] / g; }
    @Override public void onAccuracyChanged(Sensor s, int a) {}
    @Override protected void onResume() { super.onResume(); Sensor s = sm.getDefaultSensor(Sensor.TYPE_ACCELEROMETER); if (s != null) sm.registerListener(this, s, SensorManager.SENSOR_DELAY_GAME); }
    @Override protected void onPause() { super.onPause(); sm.unregisterListener(this); }
    @Override protected void onDestroy() { running = false; super.onDestroy(); }
    @Override public void surfaceCreated(SurfaceHolder h) { startGame(); }
    @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) {}
    @Override public void surfaceDestroyed(SurfaceHolder h) { running = false; }
}