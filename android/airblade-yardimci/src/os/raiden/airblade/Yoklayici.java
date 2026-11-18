package os.raiden.airblade;

import java.io.IOException;

public final class Yoklayici {

    public interface Kanal {
        Protokol.Komut yokla(String rapor) throws IOException;
    }

    public interface Cihaz {
        char[] durum();

        String uygula(Protokol.Komut k);
    }

    public static final class Tur {
        public final Protokol.Komut komut;
        public final String sonuc;
        public final IOException onayHatasi;

        Tur(Protokol.Komut komut, String sonuc, IOException onayHatasi) {
            this.komut = komut;
            this.sonuc = sonuc;
            this.onayHatasi = onayHatasi;
        }
    }

    private int onaySira;
    private String onaySonuc;

    public boolean onayBekliyor() {
        return onaySira != 0;
    }

    private Protokol.Komut gonder(Kanal k, Cihaz c) throws IOException {
        Protokol.Komut cevap = k.yokla(Protokol.rapor(c.durum(), onaySira, onaySonuc));
        onaySira = 0;
        onaySonuc = null;
        return cevap;
    }

    public Tur tur(Kanal k, Cihaz c) throws IOException {
        Protokol.Komut komut = gonder(k, c);
        if (komut.bos()) return null;
        String sonuc = c.uygula(komut);
        onaySira = komut.sira;
        onaySonuc = sonuc;
        try {
            gonder(k, c);
        } catch (IOException h) {
            return new Tur(komut, sonuc, h);
        }
        return new Tur(komut, sonuc, null);
    }
}
