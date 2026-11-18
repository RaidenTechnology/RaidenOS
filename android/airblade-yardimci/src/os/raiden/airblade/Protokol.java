package os.raiden.airblade;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public final class Protokol {

    public static final String[] ADLAR = {"fener", "sessiz", "rahatsiz"};
    public static final char KAPALI = '0', ACIK = '1', YOK = 'x';
    public static final String TAMAM = "tamam", OLMADI = "olmadi", REDDETTI = "reddetti";

    private static final Pattern KOMUT = Pattern.compile("\\{\"sira\":(0|[1-9][0-9]{0,8})(?:,\"ad\":\"([a-z]{1,16})\",\"ac\":(true|false))?\\}");
    private static final Pattern CEREZ = Pattern.compile("__Host-ab=([0-9a-f]{64}); Path=/; Secure; HttpOnly; SameSite=Strict");
    private static final Pattern KOD = Pattern.compile("[0-9]{6}");
    private static final Pattern MAKINE = Pattern.compile("([0-9]{1,3}(?:\\.[0-9]{1,3}){3})(?::([0-9]{1,5}))?");

    private Protokol() {
    }

    public static final class Komut {
        public final int sira;
        public final String ad;
        public final boolean ac;

        Komut(int sira, String ad, boolean ac) {
            this.sira = sira;
            this.ad = ad;
            this.ac = ac;
        }

        public boolean bos() {
            return sira == 0;
        }
    }

    public static final class Makine {
        public final String ip;
        public final int port;

        Makine(String ip, int port) {
            this.ip = ip;
            this.port = port;
        }

        public String baslik() {
            return port == 443 ? ip : ip + ":" + port;
        }
    }

    public static int sira(String ad) {
        for (int i = 0; i < ADLAR.length; i++)
            if (ADLAR[i].equals(ad)) return i;
        return -1;
    }

    public static String rapor(char[] durum, int onaySira, String sonuc) {
        if (durum.length != ADLAR.length) throw new IllegalArgumentException("durum");
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < ADLAR.length; i++) {
            char d = durum[i];
            if (d != KAPALI && d != ACIK && d != YOK) throw new IllegalArgumentException("deger");
            if (i > 0) b.append('&');
            b.append(ADLAR[i]).append('=').append(d);
        }
        if (onaySira > 0) {
            if (!TAMAM.equals(sonuc) && !OLMADI.equals(sonuc) && !REDDETTI.equals(sonuc)) throw new IllegalArgumentException("sonuc");
            b.append("&sira=").append(onaySira).append("&sonuc=").append(sonuc);
        }
        return b.toString();
    }

    public static Komut komut(String json) {
        Matcher m = KOMUT.matcher(json);
        if (!m.matches()) return null;
        int sira = Integer.parseInt(m.group(1));
        if ((sira == 0) != (m.group(2) == null)) return null;
        return sira == 0 ? new Komut(0, null, false) : new Komut(sira, m.group(2), "true".equals(m.group(3)));
    }

    public static String cerez(String setCookie) {
        if (setCookie == null) return null;
        Matcher m = CEREZ.matcher(setCookie);
        return m.matches() ? m.group(1) : null;
    }

    public static boolean kodDogru(String kod) {
        return kod != null && KOD.matcher(kod).matches();
    }

    public static Makine makine(String s) {
        if (s == null) return null;
        Matcher m = MAKINE.matcher(s.trim());
        if (!m.matches()) return null;
        for (String p : m.group(1).split("\\.")) {
            if (p.length() > 1 && p.charAt(0) == '0') return null;
            if (Integer.parseInt(p) > 255) return null;
        }
        int port = 8443;
        if (m.group(2) != null) {
            String p = m.group(2);
            if (p.charAt(0) == '0') return null;
            port = Integer.parseInt(p);
            if (port > 65535) return null;
        }
        return new Makine(m.group(1), port);
    }

    public static String iz(byte[] der) {
        try {
            byte[] oz = MessageDigest.getInstance("SHA-256").digest(der);
            StringBuilder b = new StringBuilder(oz.length * 3);
            for (int i = 0; i < oz.length; i++) {
                if (i > 0) b.append(':');
                b.append(Character.toUpperCase(Character.forDigit(oz[i] >> 4 & 15, 16)));
                b.append(Character.toUpperCase(Character.forDigit(oz[i] & 15, 16)));
            }
            return b.toString();
        } catch (NoSuchAlgorithmException h) {
            throw new IllegalStateException(h);
        }
    }

    public static String kisaIz(String iz) {
        return iz.length() >= 11 ? iz.substring(0, 11) + " … " + iz.substring(iz.length() - 11) : iz;
    }

    public static String temiz(String s, String ek, String yedek) {
        StringBuilder b = new StringBuilder();
        if (s != null) {
            for (int i = 0; i < s.length() && b.length() < 40; i++) {
                char c = s.charAt(i);
                boolean iyi = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || ek.indexOf(c) >= 0;
                if (!iyi || c == ' ' && (b.length() == 0 || b.charAt(b.length() - 1) == ' ')) continue;
                b.append(c);
            }
        }
        while (b.length() > 0 && b.charAt(b.length() - 1) == ' ') b.setLength(b.length() - 1);
        return b.length() >= 2 ? b.toString() : yedek;
    }

    public static int sinirla(long v, int enaz, int enfazla) {
        return (int) Math.max(enaz, Math.min(enfazla, v));
    }

    public static String form(String... cift) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i + 1 < cift.length; i += 2) {
            if (b.length() > 0) b.append('&');
            b.append(cift[i]).append('=');
            for (byte c : cift[i + 1].getBytes(StandardCharsets.UTF_8)) {
                int k = c & 0xFF;
                boolean duz = (k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || k == '-' || k == '.' || k == '_';
                if (duz) b.append((char) k);
                else b.append('%').append(Character.toUpperCase(Character.forDigit(k >> 4, 16))).append(Character.toUpperCase(Character.forDigit(k & 15, 16)));
            }
        }
        return b.toString();
    }
}
