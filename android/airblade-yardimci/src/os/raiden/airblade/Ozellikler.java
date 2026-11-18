package os.raiden.airblade;

import android.app.NotificationManager;
import android.content.Context;
import android.content.SharedPreferences;
import android.hardware.camera2.CameraAccessException;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraManager;
import android.media.AudioManager;
import android.os.Handler;
import android.os.Looper;

final class Ozellikler {

    static final int FENER = 0, SESSIZ = 1, RAHATSIZ = 2;
    static final String[] GORUNEN = {"El feneri", "Sessiz zil", "Rahatsız Etmeyin"};

    private final CameraManager kamera;
    private final AudioManager ses;
    private final NotificationManager bildirim;
    private final SharedPreferences ayar;
    private String fenerKimlik;
    private volatile boolean fenerAcik;

    Ozellikler(Context c) {
        kamera = c.getSystemService(CameraManager.class);
        ses = c.getSystemService(AudioManager.class);
        bildirim = c.getSystemService(NotificationManager.class);
        ayar = c.getSharedPreferences("izinler", Context.MODE_PRIVATE);
        try {
            for (String k : kamera.getCameraIdList()) {
                CameraCharacteristics o = kamera.getCameraCharacteristics(k);
                Integer yon = o.get(CameraCharacteristics.LENS_FACING);
                if (Boolean.TRUE.equals(o.get(CameraCharacteristics.FLASH_INFO_AVAILABLE)) && yon != null && yon == CameraCharacteristics.LENS_FACING_BACK) {
                    fenerKimlik = k;
                    break;
                }
            }
        } catch (CameraAccessException | RuntimeException h) {
            fenerKimlik = null;
        }
        if (fenerKimlik != null) kamera.registerTorchCallback(izleyici, new Handler(Looper.getMainLooper()));
    }

    private final CameraManager.TorchCallback izleyici = new CameraManager.TorchCallback() {
        @Override
        public void onTorchModeChanged(String k, boolean acik) {
            if (k.equals(fenerKimlik)) fenerAcik = acik;
        }
    };

    void kapat() {
        if (fenerKimlik != null) kamera.unregisterTorchCallback(izleyici);
    }

    boolean izinli(int i) {
        return ayar.getBoolean("izin_" + Protokol.ADLAR[i], false);
    }

    void izin(int i, boolean v) {
        ayar.edit().putBoolean("izin_" + Protokol.ADLAR[i], v).apply();
    }

    boolean destek(int i) {
        if (i == FENER) return fenerKimlik != null;
        return bildirim.isNotificationPolicyAccessGranted();
    }

    String neden(int i) {
        if (!destek(i)) return i == FENER ? "bu cihazda flaş yok" : "Rahatsız Etmeyin erişimi verilmedi";
        return izinli(i) ? null : "RaidenOS'a izin verilmedi";
    }

    private boolean acik(int i) {
        switch (i) {
        case FENER: return fenerAcik;
        case SESSIZ: return ses.getRingerMode() == AudioManager.RINGER_MODE_SILENT;
        default: return bildirim.getCurrentInterruptionFilter() != NotificationManager.INTERRUPTION_FILTER_ALL;
        }
    }

    char[] durum() {
        char[] d = new char[Protokol.ADLAR.length];
        for (int i = 0; i < d.length; i++) d[i] = izinli(i) && destek(i) ? (acik(i) ? Protokol.ACIK : Protokol.KAPALI) : Protokol.YOK;
        return d;
    }

    String uygula(Protokol.Komut k) {
        int i = Protokol.sira(k.ad);
        if (i < 0 || !izinli(i)) return Protokol.REDDETTI;
        if (!destek(i)) return Protokol.OLMADI;
        try {
            switch (i) {
            case FENER:
                kamera.setTorchMode(fenerKimlik, k.ac);
                fenerAcik = k.ac;
                break;
            case SESSIZ:
                ses.setRingerMode(k.ac ? AudioManager.RINGER_MODE_SILENT : AudioManager.RINGER_MODE_NORMAL);
                break;
            default:
                bildirim.setInterruptionFilter(k.ac ? NotificationManager.INTERRUPTION_FILTER_PRIORITY : NotificationManager.INTERRUPTION_FILTER_ALL);
                break;
            }
        } catch (CameraAccessException | RuntimeException h) {
            return Protokol.OLMADI;
        }
        return i != SESSIZ || acik(i) == k.ac ? Protokol.TAMAM : Protokol.OLMADI;
    }
}
