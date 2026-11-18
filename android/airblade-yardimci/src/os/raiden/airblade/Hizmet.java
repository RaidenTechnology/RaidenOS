package os.raiden.airblade;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.graphics.drawable.Icon;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

public final class Hizmet extends Service implements Merkez.Dinleyici {

    static final String KES = "os.raiden.airblade.KES";
    private static final String KANAL = "baglanti";
    private static final int KIMLIK = 1;

    private Merkez m;
    private PowerManager.WakeLock uyanik;

    @Override
    public void onCreate() {
        super.onCreate();
        m = Merkez.al(this);
        NotificationChannel k = new NotificationChannel(KANAL, "RaidenOS bağlantısı", NotificationManager.IMPORTANCE_LOW);
        k.setShowBadge(false);
        getSystemService(NotificationManager.class).createNotificationChannel(k);
        uyanik = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "airblade:yoklama");
        uyanik.setReferenceCounted(false);
        uyanik.acquire();
        m.dinle(this);
        m.hizmet(true);
    }

    @Override
    public int onStartCommand(Intent i, int bayrak, int kimlik) {
        startForeground(KIMLIK, bildirim(), ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        if (i != null && KES.equals(i.getAction())) m.kes("Bağlantı bildirimden kesildi.");
        if (!m.eslendi() || !m.arka()) stopSelf();
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        m.birak(this);
        m.hizmet(false);
        uyanik.release();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent i) {
        return null;
    }

    @Override
    public void degisti() {
        if (m.eslendi()) getSystemService(NotificationManager.class).notify(KIMLIK, bildirim());
    }

    private Notification bildirim() {
        Intent baslat = getPackageManager().getLaunchIntentForPackage(getPackageName());
        PendingIntent ac = PendingIntent.getActivity(this, 0, baslat, PendingIntent.FLAG_IMMUTABLE);
        PendingIntent kes = PendingIntent.getService(this, 1, new Intent(this, Hizmet.class).setAction(KES), PendingIntent.FLAG_IMMUTABLE);
        Protokol.Makine mk = m.makine();
        String alt = m.notHata() ? m.not() : m.sonOlay();
        Notification.Builder b = new Notification.Builder(this, KANAL)
                .setSmallIcon(R.drawable.simge)
                .setContentTitle(mk == null ? "AirBlade" : "RaidenOS'a bağlı: " + mk.baslik())
                .setContentText(alt.isEmpty() ? "RaidenOS'tan istek bekleniyor." : alt)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .setShowWhen(false)
                .setContentIntent(ac)
                .addAction(new Notification.Action.Builder(Icon.createWithResource(this, R.drawable.simge), "Bağlantıyı kes", kes).build());
        if (Build.VERSION.SDK_INT >= 31) b.setForegroundServiceBehavior(Notification.FOREGROUND_SERVICE_IMMEDIATE);
        return b.build();
    }
}
