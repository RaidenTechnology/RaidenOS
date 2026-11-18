package os.raiden.airblade;

import java.io.IOException;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public final class Sinama {

    interface Adim {
        void calis() throws Exception;
    }

    private static PrintWriter gunluk;
    private static long basla = System.currentTimeMillis();
    private static int basari, toplam;
    private static String seri;

    private static void yaz(String s) {
        gunluk.printf(java.util.Locale.ROOT, "%6.1f %s%n",(System.currentTimeMillis() - basla) / 1000.0, s);
        gunluk.flush();
    }

    private static void dene(String ad, Adim a) {
        toplam++;
        try {
            a.calis();
            basari++;
            yaz("tamam: " + ad);
        } catch (Throwable h) {
            yaz("HATA: " + ad + ": " + h);
        }
    }

    private static void sart(boolean iyi, String neden) {
        if (!iyi) throw new AssertionError(neden);
    }

    private static List<String> seriBekle(String desen, int adet, int saniye) throws Exception {
        Pattern p = Pattern.compile(desen);
        long bitis = System.currentTimeMillis() + saniye * 1000L;
        while (true) {
            String s;
            try {
                s = new String(Files.readAllBytes(Paths.get(seri)), StandardCharsets.UTF_8);
            } catch (IOException h) {
                s = "";
            }
            List<String> b = new ArrayList<>();
            Matcher m = p.matcher(s);
            while (m.find()) b.add(m.groupCount() > 0 ? m.group(1) : m.group());
            if (b.size() >= adet) return b;
            if (System.currentTimeMillis() > bitis) throw new IllegalStateException("seri satiri yok: " + desen);
            Thread.sleep(200);
        }
    }

    private static String son(List<String> l) {
        return l.get(l.size() - 1);
    }

    static final class SahteKanal implements Yoklayici.Kanal {
        final List<String> raporlar = new ArrayList<>();
        private final String[] cevaplar;
        IOException sonra;

        SahteKanal(String... cevaplar) {
            this.cevaplar = cevaplar;
        }

        @Override
        public Protokol.Komut yokla(String rapor) throws IOException {
            int i = raporlar.size();
            raporlar.add(rapor);
            if (i >= cevaplar.length) {
                if (sonra != null) throw sonra;
                throw new AssertionError("fazla istek");
            }
            if (cevaplar[i] == null) throw new IOException("ag koptu");
            return Protokol.komut(cevaplar[i]);
        }
    }

    static final class SahteCihaz implements Yoklayici.Cihaz {
        final char[] deger = {'0', '1', 'x'};
        final List<Integer> uygulanan = new ArrayList<>();
        String sonuc = Protokol.TAMAM;

        @Override
        public char[] durum() {
            return deger.clone();
        }

        @Override
        public String uygula(Protokol.Komut k) {
            uygulanan.add(k.sira);
            if (Protokol.TAMAM.equals(sonuc)) deger[Protokol.sira(k.ad)] = k.ac ? '1' : '0';
            return sonuc;
        }
    }

    static void birim() {
        char[] d = {'0', '1', 'x'};
        dene("u1 rapor", () -> sart(Protokol.rapor(d, 0, null).equals("fener=0&sessiz=1&rahatsiz=x"), "rapor"));
        dene("u2 onayli rapor", () -> sart(Protokol.rapor(d, 7, "reddetti").equals("fener=0&sessiz=1&rahatsiz=x&sira=7&sonuc=reddetti"), "onay"));
        dene("u3 rapor reddi", () -> {
            int ret = 0;
            for (Runnable r : new Runnable[] {() -> Protokol.rapor(new char[] {'0', '1'}, 0, null), () -> Protokol.rapor(new char[] {'0', '2', '1'}, 0, null),
                    () -> Protokol.rapor(d, 3, "evet"), () -> Protokol.rapor(d, 3, null)}) {
                try {
                    r.run();
                } catch (IllegalArgumentException h) {
                    ret++;
                }
            }
            sart(ret == 4, "reddedilmeyen rapor");
        });
        dene("u4 bos komut", () -> {
            Protokol.Komut k = Protokol.komut("{\"sira\":0}");
            sart(k != null && k.bos() && k.ad == null, "bos");
        });
        dene("u5 komut", () -> {
            Protokol.Komut k = Protokol.komut("{\"sira\":12,\"ad\":\"fener\",\"ac\":true}");
            sart(k != null && k.sira == 12 && "fener".equals(k.ad) && k.ac, "ac");
            k = Protokol.komut("{\"sira\":999999999,\"ad\":\"sessiz\",\"ac\":false}");
            sart(k != null && k.sira == 999999999 && !k.ac, "kapat");
        });
        dene("u6 komut reddi", () -> {
            for (String s : new String[] {"", "{}", "{\"sira\":1}", "{\"sira\":0,\"ad\":\"fener\",\"ac\":true}", "{\"sira\":01,\"ad\":\"fener\",\"ac\":true}",
                    "{\"sira\":1234567890,\"ad\":\"fener\",\"ac\":true}", "{\"sira\":1,\"ad\":\"Fener\",\"ac\":true}", "{\"sira\":1,\"ad\":\"fener\",\"ac\":1}",
                    " {\"sira\":0}", "{\"sira\":0} ", "{\"sira\":-1}", "{\"sira\":1,\"ac\":true,\"ad\":\"fener\"}"})
                sart(Protokol.komut(s) == null, "kabul edildi: " + s);
        });
        String h = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
        dene("u7 cerez", () -> {
            sart(h.equals(Protokol.cerez("__Host-ab=" + h + "; Path=/; Secure; HttpOnly; SameSite=Strict")), "cerez");
            sart(Protokol.cerez(null) == null && Protokol.cerez("__Host-ab=" + h.toUpperCase() + "; Path=/; Secure; HttpOnly; SameSite=Strict") == null, "buyuk harf");
            sart(Protokol.cerez("__Host-ab=" + h.substring(1) + "; Path=/; Secure; HttpOnly; SameSite=Strict") == null && Protokol.cerez("ab=" + h + "; Path=/; Secure; HttpOnly; SameSite=Strict") == null, "boy");
            sart(Protokol.cerez("__Host-ab=" + h + "; Path=/; HttpOnly; SameSite=Strict") == null, "Secure yok");
        });
        dene("u8 kod", () -> sart(Protokol.kodDogru("012345") && !Protokol.kodDogru("12345") && !Protokol.kodDogru("1234567") && !Protokol.kodDogru("12345a") && !Protokol.kodDogru(null) && !Protokol.kodDogru("١٢٣٤٥٦"), "kod"));
        dene("u9 makine", () -> {
            Protokol.Makine m = Protokol.makine(" 192.168.1.20 ");
            sart(m != null && m.ip.equals("192.168.1.20") && m.port == 8443 && m.baslik().equals("192.168.1.20:8443"), "varsayilan port");
            m = Protokol.makine("10.0.2.15:443");
            sart(m != null && m.port == 443 && m.baslik().equals("10.0.2.15"), "443");
            m = Protokol.makine("127.0.0.1:18095");
            sart(m != null && m.port == 18095, "port");
            for (String s : new String[] {"", "256.1.1.1", "1.2.3", "1.2.3.4:0", "1.2.3.4:65536", "1.2.3.4:080", "01.2.3.4", "a.b.c.d", "1.2.3.4:", "raiden.local", "1.2.3.4.5"})
                sart(Protokol.makine(s) == null, "kabul edildi: " + s);
        });
        dene("u10 form", () -> sart(Protokol.form("sistem", "Android 14", "saat", "Europe/Istanbul", "ad", "ğ&=").equals("sistem=Android%2014&saat=Europe%2FIstanbul&ad=%C4%9F%26%3D"), "form"));
        dene("u11 iz", () -> {
            String iz = Protokol.iz(new byte[0]);
            sart(iz.equals("E3:B0:C4:42:98:FC:1C:14:9A:FB:F4:C8:99:6F:B9:24:27:AE:41:E4:64:9B:93:4C:A4:95:99:1B:78:52:B8:55"), iz);
            sart(Protokol.kisaIz(iz).equals("E3:B0:C4:42 … 78:52:B8:55"), Protokol.kisaIz(iz));
        });
        dene("u12 ad sirasi", () -> sart(Protokol.sira("fener") == 0 && Protokol.sira("rahatsiz") == 2 && Protokol.sira("wifi") == -1, "sira"));
        dene("u13 temiz", () -> {
            sart(Protokol.temiz("  Android  15 (Beta)! ", " ._()-", "Android").equals("Android 15 (Beta)"), "bosluk");
            sart(Protokol.temiz("Türkçe", "", "x").equals("Trke") && Protokol.temiz("ğ", "", "Bilinmiyor").equals("Bilinmiyor") && Protokol.temiz(null, "", "UTC").equals("UTC"), "harf");
            sart(Protokol.temiz("America/Argentina/Buenos_Aires", "_/+-", "UTC").equals("America/Argentina/Buenos_Aires") && Protokol.temiz("a/b", "-", "UTC").equals("ab"), "saat");
            sart(Protokol.temiz("abcdefghijabcdefghijabcdefghijabcdefghijXYZ", "", "x").length() == 40 && Protokol.temiz("a ", " ", "yy").equals("yy"), "boy");
            sart(Protokol.sinirla(0, 1, 16384) == 1 && Protokol.sinirla(99999, 1, 16384) == 16384 && Protokol.sinirla(-5, 0, 100) == 0 && Protokol.sinirla(1L << 40, 128, 1048576) == 1048576, "sinir");
        });
        dene("u14 bos tur", () -> {
            SahteKanal k = new SahteKanal("{\"sira\":0}");
            SahteCihaz c = new SahteCihaz();
            Yoklayici y = new Yoklayici();
            sart(y.tur(k, c) == null && c.uygulanan.isEmpty() && !y.onayBekliyor(), "bos");
            sart(k.raporlar.equals(Arrays.asList("fener=0&sessiz=1&rahatsiz=x")), k.raporlar.toString());
        });
        dene("u15 komut ve onay", () -> {
            SahteKanal k = new SahteKanal("{\"sira\":5,\"ad\":\"fener\",\"ac\":true}", "{\"sira\":0}");
            SahteCihaz c = new SahteCihaz();
            Yoklayici y = new Yoklayici();
            Yoklayici.Tur t = y.tur(k, c);
            sart(t != null && t.komut.sira == 5 && Protokol.TAMAM.equals(t.sonuc) && t.onayHatasi == null && !y.onayBekliyor(), "tur");
            sart(c.uygulanan.equals(Arrays.asList(5)), "uygulanan " + c.uygulanan);
            sart(k.raporlar.get(1).equals("fener=1&sessiz=1&rahatsiz=x&sira=5&sonuc=tamam"), k.raporlar.get(1));
        });
        dene("u16 onay kaybi", () -> {
            SahteKanal k = new SahteKanal("{\"sira\":7,\"ad\":\"sessiz\",\"ac\":false}", null, "{\"sira\":0}");
            SahteCihaz c = new SahteCihaz();
            c.sonuc = Protokol.OLMADI;
            Yoklayici y = new Yoklayici();
            Yoklayici.Tur t = y.tur(k, c);
            sart(t != null && t.onayHatasi != null && y.onayBekliyor(), "onay hatasi");
            sart(y.tur(k, c) == null && !y.onayBekliyor(), "ikinci tur");
            sart(c.uygulanan.equals(Arrays.asList(7)), "iki kez uygulandi " + c.uygulanan);
            sart(k.raporlar.get(2).endsWith("&sira=7&sonuc=olmadi"), k.raporlar.get(2));
        });
        dene("u17 ilk istek hatasi", () -> {
            SahteKanal k = new SahteKanal((String) null);
            SahteCihaz c = new SahteCihaz();
            Yoklayici y = new Yoklayici();
            try {
                y.tur(k, c);
                throw new AssertionError("hata yutuldu");
            } catch (IOException e) {
                sart(c.uygulanan.isEmpty() && !y.onayBekliyor(), "durum");
            }
        });
        dene("u18 onay cevabinda yeni komut", () -> {
            SahteKanal k = new SahteKanal("{\"sira\":1,\"ad\":\"fener\",\"ac\":true}", "{\"sira\":2,\"ad\":\"fener\",\"ac\":false}", "{\"sira\":2,\"ad\":\"fener\",\"ac\":false}", "{\"sira\":0}");
            SahteCihaz c = new SahteCihaz();
            Yoklayici y = new Yoklayici();
            sart(y.tur(k, c).komut.sira == 1 && c.uygulanan.equals(Arrays.asList(1)), "ilk");
            sart(y.tur(k, c).komut.sira == 2 && c.uygulanan.equals(Arrays.asList(1, 2)), "ikinci " + c.uygulanan);
            sart(k.raporlar.get(2).equals("fener=1&sessiz=1&rahatsiz=x") && k.raporlar.get(3).endsWith("&sira=2&sonuc=tamam"), k.raporlar.toString());
        });
        dene("u19 eslemenin bitmesi", () -> {
            SahteKanal k = new SahteKanal("{\"sira\":3,\"ad\":\"rahatsiz\",\"ac\":true}");
            k.sonra = new Baglanti.EslemeHatasi(401);
            SahteCihaz c = new SahteCihaz();
            c.sonuc = Protokol.REDDETTI;
            Yoklayici.Tur t = new Yoklayici().tur(k, c);
            sart(t != null && t.onayHatasi instanceof Baglanti.EslemeHatasi && Protokol.REDDETTI.equals(t.sonuc), "esleme hatasi");
        });
    }

    static final String[][] PLAN = {{"fener", "true", "tamam", "1"}, {"sessiz", "false", "olmadi", "2"}, {"sessiz", "false", "reddetti", "4"}};

    static void uctanUca(int port) throws Exception {
        Protokol.Makine m = Protokol.makine("127.0.0.1:" + port);
        String iz = son(seriBekle("airblade: parmak izi ([0-9A-F:]{95})", 1, 90));
        seriBekle("airblade: 8443 dinleniyor", 1, 10);
        Baglanti b = new Baglanti(m, iz);
        char[] durum = {'0', '1', 'x'};
        int[] onay = {0};
        String[] sonuc = {null};
        dene("j1 parmak izi", () -> sart(iz.equals(new Baglanti(m, null).parmakIzi()), "iz farkli"));
        dene("j2 esleme", () -> {
            seriBekle("airblade: yardimci uygulama bagli degil", 1, 30);
            b.esle(son(seriBekle("airblade: esleme kodu (\\d{6})", 1, 15)));
            sart(b.cerez() != null, "cerez");
        });
        dene("j3 cihaz", () -> b.cihaz(Protokol.form("tur", "telefon", "sistem", "Android 14", "tarayici", "AirBlade 1", "dil", "tr-TR", "saat", "Europe/Istanbul",
                "en", "1080", "boy", "2400", "oran", "275", "dokunma", "5")));
        dene("j4 ilk rapor", () -> {
            sart(b.yokla(Protokol.rapor(durum, 0, null)).bos(), "ilk cevap dolu");
            seriBekle("airblade: ozellikler fener kapali, sessiz acik, rahatsiz yok", 1, 10);
        });
        for (int i = 0; i < PLAN.length; i++) {
            final int n = i;
            dene("j" + (5 + i) + " " + PLAN[i][0] + " " + PLAN[i][2], () -> {
                if (n == 2) seriBekle("airblade: bekleyen istegin yerine geciyor", 1, 40);
                long bitis = System.currentTimeMillis() + 40000;
                Protokol.Komut k;
                while ((k = b.yokla(Protokol.rapor(durum, 0, null))).bos()) {
                    sart(System.currentTimeMillis() < bitis, "komut gelmedi");
                    Thread.sleep(500);
                }
                boolean ac = Boolean.parseBoolean(PLAN[n][1]);
                sart(k.sira == Integer.parseInt(PLAN[n][3]) && PLAN[n][0].equals(k.ad) && k.ac == ac, "komut " + k.sira + " " + k.ad + " " + k.ac);
                if (PLAN[n][2].equals(Protokol.TAMAM)) durum[Protokol.sira(k.ad)] = ac ? '1' : '0';
                sart(b.yokla(Protokol.rapor(durum, k.sira, PLAN[n][2])).bos(), "onaydan sonra dolu");
                String olay = PLAN[n][2].equals("tamam") ? (ac ? " acildi" : " kapandi") : PLAN[n][2].equals("olmadi") ? (ac ? " acilamadi" : " kapatilamadi") : " istegi reddedildi";
                seriBekle("airblade: " + k.ad + olay, 1, 10);
            });
        }
        dene("j8 eski onay", () -> {
            sart(b.yokla(Protokol.rapor(durum, 1, Protokol.TAMAM)).bos(), "eski onay cevabi");
            seriBekle("airblade: ozellik eski onay", 1, 10);
        });
        dene("j9 bozuk rapor", () -> sart(b.istek("POST", "/ozellik", "fener=1").kod == 400, "bozuk kabul"));
        dene("j10 GET /ozellik", () -> sart(b.istek("GET", "/ozellik", null).kod == 405, "GET"));
        dene("j11 eslenmeden", () -> {
            try {
                new Baglanti(m, iz).yokla(Protokol.rapor(durum, 0, null));
                throw new AssertionError("eslenmeden kabul");
            } catch (Baglanti.EslemeHatasi h) {
                sart(h.kod == 401, "kod " + h.kod);
            }
        });
        dene("j12 yanlis parmak izi", () -> {
            String yanlis = (iz.charAt(0) == 'A' ? 'B' : 'A') + iz.substring(1);
            try {
                new Baglanti(m, yanlis).yokla(Protokol.rapor(durum, 0, null));
                throw new AssertionError("yanlis iz kabul");
            } catch (Baglanti.IzHatasi h) {
                sart(iz.equals(h.gelen), "gelen iz");
            }
            seriBekle("airblade: el sikisma reddedildi", 1, 15);
        });
        dene("j13 son durum", () -> seriBekle("airblade: ozellikler fener acik, sessiz acik, rahatsiz yok", 2, 60));
        seriBekle("airblade: bitti", 1, 60);
    }

    public static void main(String[] a) throws Exception {
        boolean yalnizBirim = a.length == 1 && a[0].equals("birim");
        gunluk = yalnizBirim ? new PrintWriter(System.out) : new PrintWriter(Files.newBufferedWriter(Paths.get(a[2]), StandardCharsets.UTF_8));
        birim();
        yaz("birim: " + basari + "/" + toplam + " tamam");
        if (yalnizBirim) {
            gunluk.flush();
            System.exit(basari == toplam ? 0 : 1);
        }
        int b0 = basari, t0 = toplam;
        seri = a[1];
        try {
            uctanUca(Integer.parseInt(a[0]));
        } catch (Exception h) {
            yaz("HATA: akis: " + h);
        }
        yaz("istemci: " + (basari - b0) + "/" + (toplam - t0) + " tamam");
        gunluk.close();
    }
}
