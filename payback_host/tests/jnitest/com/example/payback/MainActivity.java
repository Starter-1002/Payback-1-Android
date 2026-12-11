package com.example.payback;
import java.nio.ByteBuffer; import java.nio.ByteOrder;
/** Prueba del puente JNI en PC: misma clase y metodos nativos que la actividad de Android, sin dependencias de Android. */
public class MainActivity {
    native long nativeCreate(String appDir, String docsDir, boolean lifted);
    native int  nativeRunFrame(long h);
    native void nativeBlit(long h, ByteBuffer rgba);
    native void nativeTouch(long h, int slot, int down, int x, int y);
    native void nativeAccel(long h, double x, double y, double z);
    native int  nativeAudio(long h, short[] out, int frames);
    native void nativeDestroy(long h);
    public static void main(String[] a) {
        System.load(a[0]); MainActivity m = new MainActivity();
        long h = m.nativeCreate(a[1], a[2], true);
        if (h == 0) { System.out.println("nativeCreate fallo"); System.exit(1); }
        ByteBuffer pix = ByteBuffer.allocateDirect(480 * 320 * 4).order(ByteOrder.LITTLE_ENDIAN); short[] au = new short[2 * 1470];
        int[][] taps = {{100,240,212},{170,240,230},{240,240,102},{275,240,120},{310,240,220}}; long nonzeroAudio = 0; int frames = 0;
        long t0 = System.nanoTime();
        for (int f = 1; f <= 400; f++) {
            for (int[] t : taps) { if (f == t[0] + 1) m.nativeTouch(h, 0, 1, t[1], t[2]); if (f == t[0] + 7) m.nativeTouch(h, 0, 0, 0, 0); }
            if (f == 380) m.nativeAccel(h, 0.5, -0.25, -0.8);
            int r = m.nativeRunFrame(h); if (r <= 0) { System.out.println("fin/fallo en " + f + " r=" + r); break; }
            frames++; int n = m.nativeAudio(h, au, 1470); for (int i = 0; i < 2 * n; i++) if (au[i] != 0) nonzeroAudio++;
        }
        m.nativeBlit(h, pix); int nz = 0; for (int i = 0; i < 480 * 320; i++) { if ((pix.getInt(4 * i) & 0xFFFFFF) != 0) nz++; }
        System.out.printf("JNI: %d fotogramas en %.2f s | pixeles no negros en el ultimo: %d | muestras de audio no nulas: %d%n", frames, (System.nanoTime() - t0) / 1e9, nz, nonzeroAudio);
        m.nativeDestroy(h);
    }
}
