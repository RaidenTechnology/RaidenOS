#include "../user/rt/abi.hpp"
#include "kabuk.hpp"
#include "ag/ag.hpp"
#include "ag/tcp.hpp"
#include "surec/surec.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

namespace kabuk {

namespace {

constexpr int AZAMI_SOZCUK = 8;
constexpr uint32_t TARA_AZAMI_PORT = 1024;
constexpr uint32_t BAGLAN_AZAMI_BAYT = 4096, BAGLAN_BEKLE_MS = 2000;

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
    seri::yaz("  baglan <ip> <port> [metin]  TCP baglantisi; geleni yazar\n");
    seri::yaz("  tara <ip> [bas-son] yerel agda port tarar (en cok 1024 port)\n");
    seri::yaz("  programlar          gomulu kullanici programlari\n");
    seri::yaz("  calistir [+ag] [+tara] <program> [arg]  halka 3'te surec; izinler + ile verilir\n");
    seri::yaz("  bekle <ms>          betikte sira icin kabugu bekletir\n");
    seri::yaz("  ps                  surecler\n");
    seri::yaz("  oldur <kimlik|ad>   sureci sonlandirir\n");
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

// Karşıdan gelen bayt terminale ham yazılmaz: kaçış dizisi ekranı bozmasın.
void guvenli_yaz(const uint8_t* p, int32_t n)
{
    for (int32_t i = 0; i < n; i++) {
        const uint8_t k = p[i];
        if (k == '\r') continue;
        seri::yaz(k == '\n' || (k >= 0x20 && k < 0x7F) ? static_cast<char>(k) : '.');
    }
}

void sonuc_yaz(tcp::Sonuc s)
{
    switch (s) {
    case tcp::Sonuc::Reddedildi: seri::yaz("reddedildi (RST)\n"); break;
    case tcp::Sonuc::ZamanAsimi: seri::yaz("zaman asimi\n"); break;
    case tcp::Sonuc::AdresYok: seri::yaz("adres cozulemedi (ARP cevabi yok)\n"); break;
    case tcp::Sonuc::AgYok: seri::yaz("ag karti yok\n"); break;
    case tcp::Sonuc::Dolu: seri::yaz("baglanti tablosu dolu\n"); break;
    case tcp::Sonuc::Kapali: seri::yaz("baglanti kapandi\n"); break;
    case tcp::Sonuc::Iptal: seri::yaz("iptal edildi\n"); break;
    case tcp::Sonuc::Tamam: seri::yaz("tamam\n"); break;
    }
}

void baglan(int n, const char* const* s)
{
    uint32_t hedef, port;
    if (n < 3 || n > 4 || !ag::ip_coz(s[1], hedef) || !sayi_coz(s[2], port) || !port || port > 65535) {
        seri::yaz("kullanim: baglan <ip> <port> [metin]\n");
        return;
    }
    int t;
    const tcp::Sonuc b = tcp::bagla(hedef, static_cast<uint16_t>(port), t);
    if (b != tcp::Sonuc::Tamam) {
        seri::yaz("baglan: ");
        sonuc_yaz(b);
        return;
    }
    seri::yaz("baglandi: ");
    ag::ip_yaz(hedef);
    seri::yaz(':');
    seri::yaz_sayi(port);
    seri::yaz('\n');

    static uint8_t tampon[512];
    uint32_t toplam = 0;
    bool yollandi = n < 4;
    for (;;) {
        const int32_t k = tcp::oku(t, tampon, sizeof tampon, BAGLAN_BEKLE_MS);
        if (k > 0) {
            guvenli_yaz(tampon, k);
            toplam += static_cast<uint32_t>(k);
            if (toplam >= BAGLAN_AZAMI_BAYT) {
                seri::yaz("\n[sinira gelindi, kapatiliyor]\n");
                break;
            }
        }
        if (!k) {
            seri::yaz("[karsi taraf kapatti]\n");
            break;
        }
        if (k == tcp::OKU_KOPTU) {
            seri::yaz("[baglanti koptu]\n");
            break;
        }
        // Önce karşının selamını bekle (banner), sonra metni yolla.
        if (!yollandi) {
            static char giden[130];         // satır tamponu 128: sözcük + CRLF sığar
            uint32_t boy = 0;
            for (; s[3][boy]; boy++) giden[boy] = s[3][boy];
            giden[boy++] = '\r';
            giden[boy++] = '\n';
            yollandi = true;
            const tcp::Sonuc g = tcp::gonder(t, giden, boy);
            if (g != tcp::Sonuc::Tamam) {
                seri::yaz("gonderilemedi: ");
                sonuc_yaz(g);
                break;
            }
        } else if (k == tcp::OKU_ZAMAN_ASIMI) {
            seri::yaz("[cevap yok, kapatiliyor]\n");
            break;
        }
    }
    tcp::kapat(t);
    seri::yaz("baglan: ");
    seri::yaz_sayi(toplam);
    seri::yaz(" bayt alindi\n");
}

void port_bildir(void*, uint16_t port, tcp::PortDurumu d)
{
    if (d != tcp::PortDurumu::Acik) return;
    seri::yaz("  ");
    seri::yaz_sayi(port);
    seri::yaz(" acik\n");
}

// "80" ya da "1-1024".
bool aralik_coz(char* s, uint32_t& bas, uint32_t& son)
{
    char* ayrac = s;
    while (*ayrac && *ayrac != '-') ayrac++;
    if (!*ayrac) {
        if (!sayi_coz(s, bas)) return false;
        son = bas;
    } else {
        *ayrac = 0;
        const bool iyi = sayi_coz(s, bas) && sayi_coz(ayrac + 1, son);
        *ayrac = '-';
        if (!iyi) return false;
    }
    return bas >= 1 && son <= 65535 && bas <= son && son - bas < TARA_AZAMI_PORT;
}

void tara(int n, char* const* s)
{
    uint32_t hedef, bas = 1, son = TARA_AZAMI_PORT;
    if (n < 2 || n > 3 || !ag::ip_coz(s[1], hedef) || (n == 3 && !aralik_coz(s[2], bas, son))) {
        seri::yaz("kullanim: tara <ip> [bas-son] (en cok 1024 port)\n");
        return;
    }
    // Tarama izin ister: yalnızca kendi laboratuvar ağımız. Kullanıcı ağı QEMU
    // üzerinden internete de çıkar, oraya kazara SYN yağdırılmasın.
    if (!ag::yerel_mi(hedef)) {
        seri::yaz("tara: yalnizca yerel ag (10.0.2.0/24) taranir\n");
        return;
    }
    seri::yaz("TARA ");
    ag::ip_yaz(hedef);
    seri::yaz(" ");
    seri::yaz_sayi(bas);
    seri::yaz("-");
    seri::yaz_sayi(son);
    seri::yaz('\n');
    tcp::TaramaOzeti o;
    const uint64_t baslama = zaman::ms();
    const tcp::Sonuc r = tcp::tara(hedef, static_cast<uint16_t>(bas), static_cast<uint16_t>(son), port_bildir, nullptr, o);
    if (r != tcp::Sonuc::Tamam) {
        seri::yaz("tara: ");
        sonuc_yaz(r);
        return;
    }
    seri::yaz("--- ");
    seri::yaz_sayi(o.acik);
    seri::yaz(" acik, ");
    seri::yaz_sayi(o.kapali);
    seri::yaz(" kapali, ");
    seri::yaz_sayi(o.suzgecli);
    seri::yaz(" suzgecli; ");
    seri::yaz_sayi(zaman::ms() - baslama);
    seri::yaz(" ms\n");
}

void calistir_komutu(int n, char* const* s)
{
    // Program adından önceki +izinler: yetkiyi burada kullanıcı verir.
    int i = 1;
    uint32_t yetenek = 0;
    bool iyi = true;
    for (; i < n && s[i][0] == '+'; i++) {
        if (ayni(s[i], "+ag")) yetenek |= abi::YET_AG;
        else if (ayni(s[i], "+tara")) yetenek |= abi::YET_TARA;
        else iyi = false;
    }
    if (!iyi || i >= n) {
        seri::yaz("kullanim: calistir [+ag] [+tara] <program> [argumanlar]; liste icin: programlar\n");
        return;
    }
    const uint64_t k = surec::baslat(s[i], yetenek, n - i - 1, s + i + 1);
    if (!k) {
        seri::yaz("calistir: program yok ya da yer kalmadi\n");
        return;
    }
    seri::yaz("surec ");
    seri::yaz_sayi(k);
    seri::yaz(" basladi: ");
    seri::yaz(s[i]);
    seri::yaz('\n');
}

void bekle_komutu(int n, char* const* s)
{
    uint32_t ms;
    if (n != 2 || !sayi_coz(s[1], ms) || ms > 60000) {
        seri::yaz("kullanim: bekle <ms: en cok 60000>\n");
        return;
    }
    zaman::bekle_ms(ms);
}

void oldur_komutu(int n, char* const* s)
{
    uint32_t kimlik = 0;
    if (n != 2) {
        seri::yaz("kullanim: oldur <kimlik|ad>\n");
        return;
    }
    const uint64_t k = sayi_coz(s[1], kimlik) ? kimlik : surec::ada_gore_bul(s[1]);
    if (!k || !surec::oldur(k)) {
        seri::yaz("oldur: boyle calisan bir surec yok\n");
        return;
    }
    if (!surec::bitmesini_bekle(k, 1000)) seri::yaz("oldur: surec henuz bitmedi\n");
}

} // namespace

bool calistir(const uint32_t* satir, int uzunluk)
{
    // ASCII dışı harf içeren satır komut olamaz; boşluklardan bölünür.
    static char tampon[128];
    char* sozcuk[AZAMI_SOZCUK];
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
    else if (ayni(sozcuk[0], "baglan")) baglan(n, sozcuk);
    else if (ayni(sozcuk[0], "tara")) tara(n, sozcuk);
    else if (ayni(sozcuk[0], "programlar")) surec::programlari_yaz();
    else if (ayni(sozcuk[0], "calistir")) calistir_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "ps")) surec::listele();
    else if (ayni(sozcuk[0], "oldur")) oldur_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "bekle")) bekle_komutu(n, sozcuk);
    else return false;
    return true;
}

} // namespace kabuk
