#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

void ip_ek(Metin& m, unsigned ip)
{
    for (int i = 24; i >= 0; i -= 8) {
        m.sayi(ip >> i & 0xFF);
        if (i) m.ek(".");
    }
}
void sure_ek(Metin& m, unsigned long us)
{
    const unsigned long k = us % 1000;
    const char h[] = {static_cast<char>('0' + k / 100), static_cast<char>('0' + k / 10 % 10), static_cast<char>('0' + k % 10), 0};
    m.sayi(us / 1000).ek(".").ek(h).ek(" ms");
}

}

extern "C" long ana(long n, char** s)
{
    uint32_t hedef, adet = 4;
    if (n < 2 || n > 3 || !ip_coz(s[1], hedef) || (n == 3 && (!sayi_coz(s[2], adet) || !adet || adet > 100))) {
        yaz("kullanim: ping <ip> [adet: 1-100]\n");
        return 2;
    }
    AgDurumu d{};
    const long r = ag_durum(&d);
    if (r == HATA_IZIN) {
        yaz("ping: izin yok; calistir +ag ping ile baslatin\n");
        return 3;
    }
    if (r < 0) {
        yaz("ping: okunamadi\n");
        return 1;
    }
    if (!d.kart) {
        yaz("Ag karti yok.\n");
        return 1;
    }
    if (!d.ip) {
        yaz("Adres yok: DHCP cevabi bekleniyor.\n");
        return 1;
    }
    Metin b;
    b.ek("PING ");
    ip_ek(b, hedef);
    b.ek(": 56 bayt yuk\n").bas();
    uint32_t gelen = 0;
    unsigned long en_az = ~0ul, en_cok = 0, toplam = 0;
    for (uint32_t i = 1; i <= adet; i++) {
        PingCevabi c{};
        const long p = ping(hedef, i, 1000, &c);
        Metin m;
        m.ek("  sira=").sayi(i);
        if (p == 0) {
            gelen++;
            toplam += c.sure_us;
            if (c.sure_us < en_az) en_az = c.sure_us;
            if (c.sure_us > en_cok) en_cok = c.sure_us;
            m.ek(" ttl=").sayi(c.ttl).ek(" sure=");
            sure_ek(m, c.sure_us);
        } else if (p == HATA_ADRES_YOK) {
            m.ek(" adres cozulemedi (ARP cevabi yok)");
        } else if (p == HATA_MESGUL) {
            m.ek(" mesgul: baska bir ping suruyor");
        } else {
            m.ek(" zaman asimi");
        }
        m.ek("\n").bas();
        if (i < adet) uyu(1000);
    }
    Metin o;
    o.ek("--- ").sayi(adet).ek(" gitti, ").sayi(gelen).ek(" geldi, %").sayi((adet - gelen) * 100 / adet).ek(" kayip");
    if (gelen) {
        o.ek("; en az ");
        sure_ek(o, en_az);
        o.ek(", ort ");
        sure_ek(o, toplam / gelen);
        o.ek(", en cok ");
        sure_ek(o, en_cok);
    }
    o.ek("\n").bas();
    return 0;
}
