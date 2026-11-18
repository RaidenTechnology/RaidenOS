package os.raiden.airblade;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.SecureRandom;
import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.TrustManager;
import javax.net.ssl.X509TrustManager;

public final class Baglanti {

    public static final int CEVAP_AZAMI = 65536;

    public static final class Cevap {
        public final int kod;
        public final List<String[]> alanlar;
        public final String govde;

        Cevap(int kod, List<String[]> alanlar, String govde) {
            this.kod = kod;
            this.alanlar = alanlar;
            this.govde = govde;
        }

        public String alan(String ad) {
            String bulunan = null;
            for (String[] a : alanlar) {
                if (!a[0].equals(ad)) continue;
                if (bulunan != null) return null;
                bulunan = a[1];
            }
            return bulunan;
        }
    }

    public static final class IzHatasi extends IOException {
        private static final long serialVersionUID = 1L;
        public final String gelen;

        IzHatasi(String gelen) {
            super("sertifika parmak izi farkli");
            this.gelen = gelen;
        }
    }

    public static final class EslemeHatasi extends IOException {
        private static final long serialVersionUID = 1L;
        public final int kod;

        EslemeHatasi(int kod) {
            super("esleme reddedildi: " + kod);
            this.kod = kod;
        }
    }

    private final Protokol.Makine makine;
    private final String beklenenIz;
    private volatile String sonIz;
    private String cerez;
    private int baglantiSuresi = 5000, okumaSuresi = 10000;

    public Baglanti(Protokol.Makine makine, String beklenenIz) {
        this.makine = makine;
        this.beklenenIz = beklenenIz;
    }

    public String sonIz() {
        return sonIz;
    }

    public String cerez() {
        return cerez;
    }

    public void cerez(String c) {
        cerez = c;
    }

    public void sureler(int baglanti, int okuma) {
        baglantiSuresi = baglanti;
        okumaSuresi = okuma;
    }

    private SSLSocket ac() throws IOException {
        final String[] gorulen = new String[1];
        X509TrustManager guven = new X509TrustManager() {
            @Override
            public void checkClientTrusted(X509Certificate[] zincir, String tur) throws CertificateException {
                throw new CertificateException("istemci sertifikasi yok");
            }

            @Override
            public void checkServerTrusted(X509Certificate[] zincir, String tur) throws CertificateException {
                if (zincir == null || zincir.length == 0) throw new CertificateException("sertifika yok");
                String iz = Protokol.iz(zincir[0].getEncoded());
                gorulen[0] = iz;
                sonIz = iz;
                if (beklenenIz != null && !beklenenIz.equals(iz)) throw new CertificateException("parmak izi farkli");
            }

            @Override
            public X509Certificate[] getAcceptedIssuers() {
                return new X509Certificate[0];
            }
        };
        SSLContext b;
        try {
            b = SSLContext.getInstance("TLSv1.3");
            b.init(null, new TrustManager[] {guven}, new SecureRandom());
        } catch (GeneralSecurityException h) {
            throw new IOException("TLS 1.3 yok", h);
        }
        Socket ham = new Socket();
        try {
            ham.connect(new InetSocketAddress(makine.ip, makine.port), baglantiSuresi);
            ham.setSoTimeout(okumaSuresi);
            SSLSocket s = (SSLSocket) b.getSocketFactory().createSocket(ham, makine.ip, makine.port, true);
            s.setEnabledProtocols(new String[] {"TLSv1.3"});
            s.setUseClientMode(true);
            try {
                s.startHandshake();
            } catch (IOException h) {
                s.close();
                if (beklenenIz != null && gorulen[0] != null && !beklenenIz.equals(gorulen[0])) throw new IzHatasi(gorulen[0]);
                throw h;
            }
            return s;
        } catch (IOException h) {
            ham.close();
            throw h;
        }
    }

    public Cevap istek(String yontem, String yol, String govde) throws IOException {
        byte[] g = govde == null ? new byte[0] : govde.getBytes(StandardCharsets.UTF_8);
        StringBuilder b = new StringBuilder();
        String m = makine.baslik();
        b.append(yontem).append(' ').append(yol).append(" HTTP/1.1\r\nHost: ").append(m).append("\r\n");
        if ("POST".equals(yontem)) {
            b.append("Origin: https://").append(m).append("\r\n");
            b.append("Content-Type: application/x-www-form-urlencoded\r\nContent-Length: ").append(g.length).append("\r\n");
        }
        if (cerez != null) b.append("Cookie: __Host-ab=").append(cerez).append("\r\n");
        b.append("Connection: close\r\n\r\n");
        try (SSLSocket s = ac()) {
            OutputStream c = s.getOutputStream();
            c.write(b.toString().getBytes(StandardCharsets.US_ASCII));
            c.write(g);
            c.flush();
            return oku(s.getInputStream());
        }
    }

    private static Cevap oku(InputStream g) throws IOException {
        ByteArrayOutputStream t = new ByteArrayOutputStream();
        byte[] p = new byte[4096];
        try {
            for (int n; (n = g.read(p)) > 0;) {
                t.write(p, 0, n);
                if (t.size() > CEVAP_AZAMI) throw new IOException("cevap cok buyuk");
            }
        } catch (IOException h) {
            if (t.size() == 0 || h.getMessage() != null && h.getMessage().equals("cevap cok buyuk")) throw h;
        }
        byte[] v = t.toByteArray();
        int son = -1;
        for (int i = 0; i + 3 < v.length; i++) {
            if (v[i] == '\r' && v[i + 1] == '\n' && v[i + 2] == '\r' && v[i + 3] == '\n') {
                son = i;
                break;
            }
        }
        if (son < 0) throw new IOException("baslik eksik");
        String[] satirlar = new String(v, 0, son, StandardCharsets.ISO_8859_1).split("\r\n");
        String[] ilk = satirlar[0].split(" ", 3);
        if (ilk.length < 2 || !"HTTP/1.1".equals(ilk[0]) || !ilk[1].matches("[1-5][0-9][0-9]")) throw new IOException("durum satiri bozuk");
        List<String[]> alanlar = new ArrayList<>();
        for (int i = 1; i < satirlar.length; i++) {
            int k = satirlar[i].indexOf(':');
            if (k <= 0) throw new IOException("alan bozuk");
            alanlar.add(new String[] {satirlar[i].substring(0, k).trim().toLowerCase(Locale.ROOT), satirlar[i].substring(k + 1).trim()});
        }
        Cevap c = new Cevap(Integer.parseInt(ilk[1]), alanlar, new String(v, son + 4, v.length - son - 4, StandardCharsets.UTF_8));
        String uzunluk = c.alan("content-length");
        if (uzunluk == null || !uzunluk.equals(Integer.toString(v.length - son - 4))) throw new IOException("Content-Length tutmuyor");
        return c;
    }

    public String parmakIzi() throws IOException {
        try (SSLSocket s = ac()) {
            s.getOutputStream().write(("GET /durum HTTP/1.1\r\nHost: " + makine.baslik() + "\r\nConnection: close\r\n\r\n").getBytes(StandardCharsets.US_ASCII));
            oku(s.getInputStream());
        }
        return sonIz;
    }

    public void esle(String kod) throws IOException {
        if (!Protokol.kodDogru(kod)) throw new IllegalArgumentException("kod");
        cerez = null;
        Cevap c = istek("POST", "/esle", "kod=" + kod);
        if (c.kod != 303) throw new EslemeHatasi(c.kod);
        String k = Protokol.cerez(c.alan("set-cookie"));
        if (k == null) throw new IOException("cerez yok");
        cerez = k;
    }

    public void cihaz(String form) throws IOException {
        Cevap c = istek("POST", "/cihaz", form);
        if (c.kod != 200) throw new IOException("cihaz bilgisi reddedildi: " + c.kod);
    }

    public Protokol.Komut yokla(String rapor) throws IOException {
        Cevap c = istek("POST", "/ozellik", rapor);
        if (c.kod == 401) throw new EslemeHatasi(401);
        if (c.kod != 200 || !"application/json".equals(c.alan("content-type"))) throw new IOException("ozellik cevabi: " + c.kod);
        Protokol.Komut k = Protokol.komut(c.govde);
        if (k == null) throw new IOException("ozellik cevabi bozuk");
        return k;
    }
}
