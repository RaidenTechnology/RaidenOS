package os.raiden.airblade;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import java.io.IOException;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

final class Merkez {

    interface Dinleyici {
        void degisti();
    }

    static final long ON_MS = 2000, ARKA_MS = 5000;
    private static final int GECMIS_AZAMI = 30;
    private static Merkez tek;

    final Ozellikler oz;
    private final Context baglam;
    private final SharedPreferences ayar;
    private final Handler ana = new Handler(Looper.getMainLooper());
    private final ExecutorService is = Executors.newSingleThreadExecutor();
    private final List<String> gecmis = new ArrayList<>();
    private final List<Dinleyici> dinleyiciler = new ArrayList<>();
    private Baglanti baglanti;
    private Yoklayici yoklayici;
    private Protokol.Makine makine;
    private String gorulenIz, not = "";
    private boolean notHata, onde, hizmette, yoklamada;

    private final Runnable zamanlayici = new Runnable() {
        @Override
        public void run() {
            yokla();
            zamanla();
        }
    };

    private Merkez(Context c) {
        baglam = c;
        oz = new Ozellikler(c);
        ayar = c.getSharedPreferences("ayar", Context.MODE_PRIVATE);
    }

    static Merkez al(Context c) {
        if (tek == null) tek = new Merkez(c.getApplicationContext());
        return tek;
    }

    void calistir(Runnable r) {
        is.execute(r);
    }

    void dinle(Dinleyici d) {
        dinleyiciler.add(d);
    }

    void birak(Dinleyici d) {
        dinleyiciler.remove(d);
    }

    private void bildir() {
        for (Dinleyici d : new ArrayList<>(dinleyiciler)) d.degisti();
    }

    boolean eslendi() {
        return baglanti != null;
    }

    Protokol.Makine makine() {
        return makine;
    }

    String gorulenIz() {
        return gorulenIz;
    }

    String not() {
        return not;
    }

    boolean notHata() {
        return notHata;
    }

    String gecmis() {
        return String.join("\n", gecmis);
    }

    String sonOlay() {
        return gecmis.isEmpty() ? "" : gecmis.get(0);
    }

    boolean arka() {
        return ayar.getBoolean("arka", false);
    }

    void arka(boolean v) {
        ayar.edit().putBoolean("arka", v).apply();
        olay(v ? "Uygulama kapalıyken de dinleyecek." : "Yalnızca uygulama açıkken dinleyecek.");
        hizmetiAyarla();
    }

    void not(String s, boolean hata) {
        if (s.equals(not) && hata == notHata) return;
        not = s;
        notHata = hata;
        bildir();
    }

    void olay(String s) {
        gecmis.add(0, new SimpleDateFormat("HH:mm:ss", Locale.ROOT).format(new Date()) + "  " + s);
        while (gecmis.size() > GECMIS_AZAMI) gecmis.remove(gecmis.size() - 1);
        bildir();
    }

    void sunucu(Protokol.Makine m, String iz) {
        makine = m;
        gorulenIz = iz;
        bildir();
    }

    void eslendi(Baglanti b) {
        baglanti = b;
        yoklayici = new Yoklayici();
        olay("Eşlendi: " + makine.baslik());
        not("Eşlendi: " + makine.baslik(), false);
        hizmetiAyarla();
        zamanla();
    }

    void kes(String neden) {
        gorulenIz = null;
        if (baglanti != null) {
            baglanti = null;
            yoklayici = null;
            ana.removeCallbacks(zamanlayici);
            olay(neden);
        }
        not(neden, true);
        hizmetiAyarla();
    }

    void onPlan(boolean v) {
        onde = v;
        if (v) yokla();
        zamanla();
    }

    void hizmet(boolean v) {
        hizmette = v;
        zamanla();
    }

    private void zamanla() {
        ana.removeCallbacks(zamanlayici);
        if (baglanti != null && (onde || hizmette)) ana.postDelayed(zamanlayici, onde ? ON_MS : ARKA_MS);
    }

    private void hizmetiAyarla() {
        Intent i = new Intent(baglam, Hizmet.class);
        if (baglanti != null && arka()) {
            if (hizmette) return;
            try {
                baglam.startForegroundService(i);
            } catch (RuntimeException h) {
                olay("Arka plan dinlemesi başlatılamadı: " + h.getClass().getSimpleName());
            }
        } else if (hizmette) {
            baglam.stopService(i);
        }
    }

    private void yokla() {
        final Baglanti b = baglanti;
        final Yoklayici y = yoklayici;
        if (b == null || yoklamada) return;
        yoklamada = true;
        is.execute(() -> {
            Yoklayici.Tur t = null;
            IOException h = null;
            try {
                t = y.tur(b::yokla, oz);
                if (t != null) h = t.onayHatasi;
            } catch (IOException e) {
                h = e;
            }
            final Yoklayici.Tur tur = t;
            final IOException hata = h;
            ana.post(() -> bitti(b, tur, hata));
        });
    }

    static String metin(Yoklayici.Tur t) {
        int i = Protokol.sira(t.komut.ad);
        String ad = i < 0 ? t.komut.ad : Ozellikler.GORUNEN[i];
        String s = Protokol.TAMAM.equals(t.sonuc) ? "uygulandı" : Protokol.OLMADI.equals(t.sonuc) ? "uygulanamadı" : "reddedildi";
        return ad + (t.komut.ac ? " açma" : " kapatma") + " isteği: " + s;
    }

    private void bitti(Baglanti b, Yoklayici.Tur t, IOException h) {
        yoklamada = false;
        if (t != null) olay(metin(t));
        if (baglanti != b) return;
        if (h instanceof Baglanti.EslemeHatasi) kes("Eşleme sona erdi: AirBlade kapandı ya da yeniden başladı.");
        else if (h instanceof Baglanti.IzHatasi) kes("Parmak izi değişti! Bağlantı kesildi.");
        else if (h != null) not("RaidenOS'a ulaşılamıyor, yeniden deneniyor…", true);
        else not("Eşlendi: " + makine.baslik(), false);
    }
}
