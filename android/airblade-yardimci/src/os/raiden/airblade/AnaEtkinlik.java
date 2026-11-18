package os.raiden.airblade;

import android.Manifest;
import android.app.Activity;
import android.app.ActivityManager;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.BatteryManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.text.InputFilter;
import android.text.InputType;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.TimeZone;

public final class AnaEtkinlik extends Activity implements Merkez.Dinleyici {

    private static final int ZEMIN = 0xFF0A0913, KART = 0xFF131122, CIZGI = 0xFF2F2950, YAZI = 0xFFE6EEFA, SOLUK = 0xFF8699BA, VURGU = 0xFFFF2D4B, CAMGOBEGI = 0xFF7FF5FF, UYARI = 0xFFFF8A9A;

    private final Handler ana = new Handler(Looper.getMainLooper());
    private Merkez m;
    private Ozellikler oz;
    private LinearLayout eslemeKart, kodBolumu, ozellikKart;
    private EditText adres, kod;
    private TextView durum, iz, gecmis;
    private final Switch[] anahtar = new Switch[Protokol.ADLAR.length];
    private final TextView[] aciklama = new TextView[Protokol.ADLAR.length];
    private Switch arka;
    private Button erisim;

    private int dp(float v) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics()));
    }

    private TextView yazi(CharSequence s, float boy, int renk) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, boy);
        t.setTextColor(renk);
        t.setPadding(0, dp(4), 0, dp(4));
        return t;
    }

    private Button dugme(String s, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        b.setTextColor(Color.WHITE);
        GradientDrawable z = new GradientDrawable();
        z.setColor(VURGU);
        z.setCornerRadius(dp(10));
        b.setBackground(z);
        b.setOnClickListener(l);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(48));
        p.topMargin = dp(8);
        b.setLayoutParams(p);
        return b;
    }

    private EditText alan(String ipucu, int tur) {
        EditText e = new EditText(this);
        e.setHint(ipucu);
        e.setHintTextColor(SOLUK);
        e.setTextColor(YAZI);
        e.setInputType(tur);
        e.setSingleLine(true);
        e.setTypeface(Typeface.MONOSPACE);
        GradientDrawable z = new GradientDrawable();
        z.setColor(ZEMIN);
        z.setStroke(dp(1), 0xFF57527E);
        z.setCornerRadius(dp(10));
        e.setBackground(z);
        e.setPadding(dp(12), dp(10), dp(12), dp(10));
        return e;
    }

    private LinearLayout kart() {
        LinearLayout k = new LinearLayout(this);
        k.setOrientation(LinearLayout.VERTICAL);
        k.setPadding(dp(20), dp(16), dp(20), dp(16));
        GradientDrawable z = new GradientDrawable();
        z.setColor(KART);
        z.setStroke(dp(1), CIZGI);
        z.setCornerRadius(dp(20));
        k.setBackground(z);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        p.topMargin = dp(16);
        k.setLayoutParams(p);
        return k;
    }

    @Override
    @SuppressWarnings("deprecation")
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        m = Merkez.al(this);
        oz = m.oz;
        ScrollView kaydir = new ScrollView(this);
        kaydir.setBackgroundColor(ZEMIN);
        kaydir.setFillViewport(true);
        LinearLayout kok = new LinearLayout(this);
        kok.setOrientation(LinearLayout.VERTICAL);
        kok.setPadding(dp(16), dp(24), dp(16), dp(24));
        kaydir.addView(kok);
        kaydir.setOnApplyWindowInsetsListener((v, i) -> {
            v.setPadding(i.getSystemWindowInsetLeft(), i.getSystemWindowInsetTop(), i.getSystemWindowInsetRight(), i.getSystemWindowInsetBottom());
            return i.consumeSystemWindowInsets();
        });
        TextView baslik = yazi("AirBlade", 28, YAZI);
        baslik.setTypeface(Typeface.DEFAULT_BOLD);
        baslik.setGravity(Gravity.CENTER_HORIZONTAL);
        kok.addView(baslik);
        TextView alt = yazi("RaidenOS yardımcı uygulaması", 14, SOLUK);
        alt.setGravity(Gravity.CENTER_HORIZONTAL);
        kok.addView(alt);
        durum = yazi("", 15, CAMGOBEGI);
        durum.setGravity(Gravity.CENTER_HORIZONTAL);
        kok.addView(durum);
        eslemeKart = kart();
        eslemeKart.addView(yazi("RaidenOS'ta AirBlade'i “calistir -o +dinle airblade” ile başlat. Aşağıya RaidenOS'un yerel adresini gir; QEMU'da çalışıyorsa bilgisayarın adresini (run.ps1 -AirBlade).", 14, SOLUK));
        adres = alan("192.168.1.20", InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        eslemeKart.addView(adres);
        eslemeKart.addView(dugme("Bağlan", v -> baglan()));
        iz = yazi("", 13, YAZI);
        iz.setTypeface(Typeface.MONOSPACE);
        eslemeKart.addView(iz);
        kodBolumu = new LinearLayout(this);
        kodBolumu.setOrientation(LinearLayout.VERTICAL);
        kod = alan("6 haneli kod", InputType.TYPE_CLASS_NUMBER);
        kod.setFilters(new InputFilter[] {new InputFilter.LengthFilter(6)});
        kod.setGravity(Gravity.CENTER_HORIZONTAL);
        kod.setTextSize(TypedValue.COMPLEX_UNIT_SP, 24);
        kodBolumu.addView(kod);
        kodBolumu.addView(dugme("Eşle", v -> esle()));
        eslemeKart.addView(kodBolumu);
        kok.addView(eslemeKart);
        ozellikKart = kart();
        ozellikKart.addView(yazi("RaidenOS şunları değiştirebilsin", 18, YAZI));
        for (int i = 0; i < anahtar.length; i++) {
            final int n = i;
            anahtar[i] = new Switch(this);
            anahtar[i].setText(Ozellikler.GORUNEN[i]);
            anahtar[i].setTextColor(YAZI);
            anahtar[i].setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
            anahtar[i].setPadding(0, dp(8), 0, 0);
            anahtar[i].setOnCheckedChangeListener((s, acik) -> {
                if (acik != oz.izinli(n)) {
                    oz.izin(n, acik);
                    m.olay(Ozellikler.GORUNEN[n] + (acik ? ": RaidenOS'a izin verildi" : ": izin geri alındı"));
                }
            });
            ozellikKart.addView(anahtar[i]);
            aciklama[i] = yazi("", 13, SOLUK);
            ozellikKart.addView(aciklama[i]);
        }
        erisim = dugme("Rahatsız Etmeyin erişimini aç", v -> startActivity(new Intent(Settings.ACTION_NOTIFICATION_POLICY_ACCESS_SETTINGS)));
        ozellikKart.addView(erisim);
        arka = new Switch(this);
        arka.setText("Uygulama kapalıyken de dinle");
        arka.setTextColor(YAZI);
        arka.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        arka.setPadding(0, dp(16), 0, 0);
        arka.setOnCheckedChangeListener((s, acik) -> {
            if (acik == m.arka()) return;
            if (acik && Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
                requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 1);
            m.arka(acik);
        });
        ozellikKart.addView(arka);
        ozellikKart.addView(yazi("Açıkken bildirim çubuğunda kalıcı bir bildirim durur ve telefon uyurken de RaidenOS " + Merkez.ARKA_MS / 1000 + " saniyede bir yoklanır; pil harcar.", 13, SOLUK));
        ozellikKart.addView(dugme("Bağlantıyı kes", v -> m.kes("Bağlantı kesildi.")));
        kok.addView(ozellikKart);
        LinearLayout gecmisKart = kart();
        gecmisKart.addView(yazi("Olaylar", 18, YAZI));
        gecmis = yazi("", 13, SOLUK);
        gecmis.setTypeface(Typeface.MONOSPACE);
        gecmisKart.addView(gecmis);
        kok.addView(gecmisKart);
        setContentView(kaydir);
    }

    @Override
    protected void onResume() {
        super.onResume();
        m.dinle(this);
        degisti();
        m.onPlan(true);
    }

    @Override
    protected void onPause() {
        m.onPlan(false);
        m.birak(this);
        super.onPause();
    }

    @Override
    public void degisti() {
        boolean eslendi = m.eslendi();
        String gorulenIz = m.gorulenIz();
        eslemeKart.setVisibility(eslendi ? View.GONE : View.VISIBLE);
        ozellikKart.setVisibility(eslendi ? View.VISIBLE : View.GONE);
        kodBolumu.setVisibility(gorulenIz != null && !eslendi ? View.VISIBLE : View.GONE);
        if (gorulenIz != null && !eslendi) {
            iz.setText("Sunucu parmak izi (SHA-256):\n" + gorulenIz.replaceAll("((?:[0-9A-F]{2}:){8})", "$1\n")
                    + "\n\nRaidenOS terminalindeki “airblade: parmak izi” satırıyla birebir aynıysa kodu gir. Farklıysa eşleme; ağda araya giren biri olabilir.");
        } else {
            iz.setText("");
        }
        durum.setText(m.not());
        durum.setTextColor(m.notHata() ? UYARI : CAMGOBEGI);
        arka.setChecked(m.arka());
        boolean erisimVar = oz.destek(Ozellikler.SESSIZ);
        erisim.setVisibility(erisimVar ? View.GONE : View.VISIBLE);
        for (int i = 0; i < anahtar.length; i++) {
            anahtar[i].setChecked(oz.izinli(i));
            anahtar[i].setEnabled(oz.destek(i));
            String n = oz.neden(i);
            aciklama[i].setText(n == null ? "RaidenOS açıp kapatabilir." : n);
            aciklama[i].setTextColor(n == null ? CAMGOBEGI : SOLUK);
        }
        gecmis.setText(m.gecmis());
    }

    private void baglan() {
        Protokol.Makine mk = Protokol.makine(adres.getText().toString());
        if (mk == null) {
            m.not("Adres geçersiz. Örnek: 192.168.1.20 ya da 192.168.1.20:8443", true);
            return;
        }
        m.not("Bağlanılıyor…", false);
        m.calistir(() -> {
            try {
                String g = new Baglanti(mk, null).parmakIzi();
                ana.post(() -> {
                    m.sunucu(mk, g);
                    m.not("Parmak izini karşılaştır, sonra kodu gir.", false);
                    kod.requestFocus();
                });
            } catch (IOException h) {
                ana.post(() -> m.not("Bağlanılamadı: " + h.getMessage(), true));
            }
        });
    }

    private void esle() {
        String k = kod.getText().toString();
        Protokol.Makine mk = m.makine();
        String g = m.gorulenIz();
        if (!Protokol.kodDogru(k) || mk == null || g == null) {
            m.not("Kod 6 haneli olmalı.", true);
            return;
        }
        String form = cihazFormu();
        m.not("Eşleniyor…", false);
        m.calistir(() -> {
            Baglanti b = new Baglanti(mk, g);
            try {
                b.esle(k);
                b.cihaz(form);
                ana.post(() -> {
                    kod.setText("");
                    m.eslendi(b);
                });
            } catch (Baglanti.EslemeHatasi h) {
                String s = h.kod == 403 ? "Kod yanlış. Üç yanlıştan sonra RaidenOS yeni kod gösterir." : h.kod == 423 ? "Eşleme kilitlendi. RaidenOS'ta AirBlade'i yeniden başlat."
                        : h.kod == 409 ? "Bu AirBlade başka bir cihazla eşlendi." : "Eşleme reddedildi (" + h.kod + ").";
                ana.post(() -> m.not(s, true));
            } catch (Baglanti.IzHatasi h) {
                ana.post(() -> m.kes("Parmak izi değişti! Eşleme durduruldu."));
            } catch (IOException h) {
                ana.post(() -> m.not("Eşlenemedi: " + h.getMessage(), true));
            }
        });
    }

    private String cihazFormu() {
        DisplayMetrics ekran = getResources().getDisplayMetrics();
        Configuration c = getResources().getConfiguration();
        PackageManager pm = getPackageManager();
        ActivityManager.MemoryInfo bellek = new ActivityManager.MemoryInfo();
        getSystemService(ActivityManager.class).getMemoryInfo(bellek);
        BatteryManager pil = getSystemService(BatteryManager.class);
        int dokunma = pm.hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN_MULTITOUCH_JAZZHAND) ? 5
                : pm.hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN_MULTITOUCH) ? 2 : pm.hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN) ? 1 : 0;
        List<String> f = new ArrayList<>();
        String[] sabit = {"tur", c.smallestScreenWidthDp >= 600 ? "tablet" : "telefon", "sistem", Protokol.temiz("Android " + Build.VERSION.RELEASE, " ._()-", "Android"),
            "tarayici", "AirBlade 1", "dil", Protokol.temiz(Locale.getDefault().toLanguageTag(), "-", "und"), "saat", Protokol.temiz(TimeZone.getDefault().getID(), "_/+-", "UTC"),
            "en", Integer.toString(Protokol.sinirla(ekran.widthPixels, 1, 16384)), "boy", Integer.toString(Protokol.sinirla(ekran.heightPixels, 1, 16384)),
            "oran", Integer.toString(Protokol.sinirla(Math.round(ekran.density * 100), 25, 1000)), "dokunma", Integer.toString(dokunma),
            "cekirdek", Integer.toString(Protokol.sinirla(Runtime.getRuntime().availableProcessors(), 1, 1024)), "bellek", Integer.toString(Protokol.sinirla(bellek.totalMem >> 20, 128, 1048576))};
        for (String s : sabit) f.add(s);
        int p = pil == null ? -1 : pil.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY);
        if (p >= 0 && p <= 100) {
            f.add("pil");
            f.add(Integer.toString(p));
            f.add("sarj");
            f.add(pil.isCharging() ? "1" : "0");
        }
        return Protokol.form(f.toArray(new String[0]));
    }
}
