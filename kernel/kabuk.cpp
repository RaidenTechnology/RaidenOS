#include "kabuk.hpp"
#include "ag/ag.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

namespace kabuk {

namespace {

constexpr int AZAMI_SOZCUK = 4;

bool ayni(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

bool sayi_coz(const char* s, uint32_t& v)
{
    if (!*s) return false;
    uint64_t t = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9') return false;
        t = t * 10 + static_cast<uint32_t>(*s - '0');
        if (t > 0xFFFFFFFF) return false;
    }
    v = static_cast<uint32_t>(t);
    return true;
}

void sure_yaz(uint64_t us)
{
    seri::yaz_sayi(us / 1000);
    seri::yaz('.');
    const uint64_t k = us % 1000;
    seri::yaz(static_cast<char>('0' + k / 100));
    seri::yaz(static_cast<char>('0' + k / 10 % 10));
    seri::yaz(static_cast<char>('0' + k % 10));
    seri::yaz(" ms");
}

void yardim()
{
    seri::yaz("Komutlar:\n");
    seri::yaz("  yardim              bu liste\n");
    seri::yaz("  ag                  adres, ARP tablosu, sayaclar\n");
    seri::yaz("  ping <ip> [adet]    yanki istegi (1-100, varsayilan 4)\n");
}

void ping(int n, const char* const* s)
{
    uint32_t hedef, adet = 4;
    if (n < 2 || n > 3 || !ag::ip_coz(s[1], hedef) || (n == 3 && (!sayi_coz(s[2], adet) || !adet || adet > 100))) {
        seri::yaz("kullanim: ping <ip> [adet: 1-100]\n");
        return;
    }
    if (!ag::hazir()) {
        seri::yaz("Ag karti yok.\n");
        return;
    }
    uint32_t gelen = 0;
    uint64_t en_az = ~0ull, en_cok = 0, toplam = 0;
    seri::yaz("PING ");
    ag::ip_yaz(hedef);
    seri::yaz(": 56 bayt yuk\n");
    for (uint32_t i = 1; i <= adet; i++) {
        const ag::Ping p = ag::ping(hedef, static_cast<uint16_t>(i), 1000);
        seri::yaz("  sira=");
        seri::yaz_sayi(i);
        if (p.sonuc == ag::PingSonucu::Cevap) {
            gelen++;
            toplam += p.sure_us;
            if (p.sure_us < en_az) en_az = p.sure_us;
            if (p.sure_us > en_cok) en_cok = p.sure_us;
            seri::yaz(" ttl=");
            seri::yaz_sayi(p.ttl);
            seri::yaz(" sure=");
            sure_yaz(p.sure_us);
            seri::yaz('\n');
        } else if (p.sonuc == ag::PingSonucu::AdresYok) {
            seri::yaz(" adres cozulemedi (ARP cevabi yok)\n");
        } else {
            seri::yaz(" zaman asimi\n");
        }
        if (i < adet) zaman::bekle_ms(1000);
    }
    seri::yaz("--- ");
    seri::yaz_sayi(adet);
    seri::yaz(" gitti, ");
    seri::yaz_sayi(gelen);
    seri::yaz(" geldi, %");
    seri::yaz_sayi((adet - gelen) * 100 / adet);
    seri::yaz(" kayip");
    if (gelen) {
        seri::yaz("; en az ");
        sure_yaz(en_az);
        seri::yaz(", ort ");
        sure_yaz(toplam / gelen);
        seri::yaz(", en cok ");
        sure_yaz(en_cok);
    }
    seri::yaz('\n');
}

} // namespace

bool calistir(const uint32_t* satir, int uzunluk)
{
    // ASCII dışı harf içeren satır komut olamaz; boşluklardan bölünür.
    static char tampon[128];
    const char* sozcuk[AZAMI_SOZCUK];
    int n = 0, t = 0;
    bool icinde = false;
    for (int i = 0; i < uzunluk; i++) {
        const uint32_t k = satir[i];
        if (k >= 0x7F || t + 2 >= static_cast<int>(sizeof tampon)) return false;
        if (k == ' ') {
            if (icinde) tampon[t++] = 0;
            icinde = false;
            continue;
        }
        if (!icinde) {
            if (n == AZAMI_SOZCUK) return false;
            sozcuk[n++] = tampon + t;
            icinde = true;
        }
        tampon[t++] = static_cast<char>(k);
    }
    if (!n) return false;
    tampon[t] = 0;

    if (ayni(sozcuk[0], "yardim")) yardim();
    else if (ayni(sozcuk[0], "ag")) ag::durum_yaz();
    else if (ayni(sozcuk[0], "ping")) ping(n, sozcuk);
    else return false;
    return true;
}

} // namespace kabuk
