#include "paket.hpp"
#include "yakala.hpp"
#include "../cokme.hpp"
#include "../gosteri/gosteri.hpp"
#include "../surucu/seri.hpp"
#include "../surucu/virtio_ag.hpp"

namespace paket {

namespace {

constexpr uint32_t ETH_BASLIK = 14;
constexpr uint32_t ARP_BOY = 28, IP_EN_AZ = 20;

// Sınırlı metin yazıcı: taşarsa keser, hep 0 ile biter.
struct Metin {
    char* s;
    uint32_t boy, n = 0;

    void ek(char c)
    {
        if (n + 1 < boy) s[n++] = c;
        s[n] = 0;
    }
    void ek(const char* t)
    {
        while (*t) ek(*t++);
    }
    void sayi(uint32_t v)
    {
        char t[11];
        int i = 10;
        t[i] = 0;
        do {
            t[--i] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v);
        ek(t + i);
    }
    void hex(uint32_t v, int hane)
    {
        static constexpr char H[] = "0123456789ABCDEF";
        for (int i = (hane - 1) * 4; i >= 0; i -= 4) ek(H[v >> i & 0xF]);
    }
    void ip(const uint8_t* a)
    {
        for (int i = 0; i < 4; i++) {
            if (i) ek('.');
            sayi(a[i]);
        }
    }
    void mac(const uint8_t* a)
    {
        for (int i = 0; i < 6; i++) {
            if (i) ek(':');
            hex(a[i], 2);
        }
    }
    void boyut(uint32_t b)
    {
        sayi(b);
        ek('B');
    }
};

uint32_t oku16(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 8 | p[1]; }

void arp(const uint8_t* p, uint32_t n, Metin& m)
{
    // Yalnızca Ethernet üstünde IPv4 (6/4 baytlık adresler) çözülür.
    if (n < ARP_BOY || oku16(p) != 1 || oku16(p + 2) != 0x0800 || p[4] != 6 || p[5] != 4) {
        m.ek("ARP bozuk ");
        m.boyut(n);
        return;
    }
    const uint32_t islem = oku16(p + 6);
    m.ek("ARP ");
    if (islem == 1) {
        m.ip(p + 14);
        m.ek(" soruyor: ");
        m.ip(p + 24);
        m.ek('?');
    } else if (islem == 2) {
        m.ip(p + 14);
        m.ek(" = ");
        m.mac(p + 8);
    } else {
        m.ek("işlem ");
        m.sayi(islem);
    }
}

void uclar(const uint8_t* ip_baslik, Metin& m)
{
    m.ip(ip_baslik + 12);
    m.ek(" > ");
    m.ip(ip_baslik + 16);
}

void uclar_port(const uint8_t* ip_baslik, const uint8_t* l4, Metin& m)
{
    m.ip(ip_baslik + 12);
    m.ek(':');
    m.sayi(oku16(l4));
    m.ek(" > ");
    m.ip(ip_baslik + 16);
    m.ek(':');
    m.sayi(oku16(l4 + 2));
}

void ipv4(const uint8_t* p, uint32_t n, uint32_t cerceve, Metin& m)
{
    const uint32_t ihl = n ? (p[0] & 0xF) * 4u : 0;
    if (n < IP_EN_AZ || p[0] >> 4 != 4 || ihl < IP_EN_AZ || ihl > n) {
        m.ek("IPv4 bozuk ");
        m.boyut(cerceve);
        return;
    }
    // Toplam uzunluk çerçeveden büyük olamaz; küçükse dolgu vardır, ona güvenilmez.
    const uint32_t toplam = oku16(p + 2);
    if (toplam < ihl || toplam > n) {
        m.ek("IPv4 bozuk ");
        m.boyut(cerceve);
        return;
    }
    const uint8_t* l4 = p + ihl;
    const uint32_t l4_boy = toplam - ihl;
    const uint8_t proto = p[9];

    // İlk olmayan parçada taşıma başlığı yok.
    if (oku16(p + 6) & 0x1FFF) {
        m.ek("IP ");
        uclar(p, m);
        m.ek(" parça");
        return;
    }
    if (proto == 1 && l4_boy >= 8) {
        m.ek("ICMP ");
        uclar(p, m);
        if (l4[0] == 8) m.ek(" yankı isteği");
        else if (l4[0] == 0) m.ek(" yankı cevabı");
        else {
            m.ek(" tür ");
            m.sayi(l4[0]);
        }
    } else if (proto == 6 && l4_boy >= 20) {
        m.ek("TCP ");
        uclar_port(p, l4, m);
        m.ek(' ');
        const uint8_t b = l4[13];
        if (b & 0x02) m.ek('S');
        if (b & 0x01) m.ek('F');
        if (b & 0x04) m.ek('R');
        if (b & 0x08) m.ek('P');
        if (b & 0x10) m.ek('A');
        m.ek(' ');
        m.boyut(cerceve);
    } else if (proto == 17 && l4_boy >= 8) {
        m.ek("UDP ");
        uclar_port(p, l4, m);
        m.ek(' ');
        m.boyut(cerceve);
    } else {
        m.ek("IP ");
        uclar(p, m);
        m.ek(" proto ");
        m.sayi(proto);
    }
}

void izleyici(bool giden, const uint8_t* c, uint32_t n)
{
    yakala::ekle(giden, c, n);
    char s[64];
    ozetle(c, n, s, sizeof s);
    gosteri::paket_ekle(giden, s);
}

} // namespace

void ozetle(const uint8_t* c, uint32_t n, char* s, uint32_t boy)
{
    if (!boy) return;
    s[0] = 0;
    Metin m{s, boy};
    if (n < ETH_BASLIK) {
        m.ek("kısa çerçeve ");
        m.boyut(n);
        return;
    }
    const uint32_t tur = oku16(c + 12);
    const uint8_t* p = c + ETH_BASLIK;
    const uint32_t kalan = n - ETH_BASLIK;
    if (tur == 0x0806) arp(p, kalan, m);
    else if (tur == 0x0800) ipv4(p, kalan, n, m);
    else if (tur == 0x86DD) {
        m.ek("IPv6 ");
        m.boyut(n);
    } else {
        m.ek("tür 0x");
        m.hex(tur, 4);
        m.ek(' ');
        m.boyut(n);
    }
}

void izle() { virtio_ag::izleyici_kur(izleyici); }

void oz_sinama()
{
    // Çerçeve iskeleti: Ethernet başlığı boş, tür ve yük sonradan yazılır.
    static uint8_t c[128];
    auto tur = [](uint32_t t) {
        for (auto& b : c) b = 0;
        c[12] = static_cast<uint8_t>(t >> 8);
        c[13] = static_cast<uint8_t>(t);
    };
    // 10.0.2.15 > 10.0.2.2, ihl 5, verilen toplam uzunluk ve protokol.
    auto ip = [](uint8_t proto, uint32_t toplam) {
        uint8_t* p = c + ETH_BASLIK;
        p[0] = 0x45;
        p[2] = static_cast<uint8_t>(toplam >> 8);
        p[3] = static_cast<uint8_t>(toplam);
        p[9] = proto;
        p[12] = 10; p[14] = 2; p[15] = 15;
        p[16] = 10; p[18] = 2; p[19] = 2;
    };
    auto dene = [](uint32_t n, const char* beklenen) {
        char s[64];
        ozetle(c, n, s, sizeof s);
        for (uint32_t i = 0;; i++) {
            if (s[i] != beklenen[i]) {
                seri::yaz("paket: beklenen '");
                seri::yaz(beklenen);
                seri::yaz("', cikan '");
                seri::yaz(s);
                seri::yaz("'\n");
                cokme::panik("paket: ozet yanlis");
            }
            if (!s[i]) break;
        }
    };
    uint8_t* p = c + ETH_BASLIK;
    uint32_t sayi = 0;
    auto say = [&sayi](auto&&...) { sayi++; };

    tur(0x0806);    // ARP sorusu
    p[1] = 1; p[2] = 8; p[4] = 6; p[5] = 4; p[7] = 1;
    p[14] = 10; p[16] = 2; p[17] = 15;
    p[24] = 10; p[26] = 2; p[27] = 2;
    dene(42, "ARP 10.0.2.15 soruyor: 10.0.2.2?"); say();
    dene(30, "ARP bozuk 16B"); say();

    p[7] = 2;       // ARP cevabı
    p[8] = 0x52; p[9] = 0x55; p[10] = 10; p[12] = 2; p[13] = 2;
    dene(42, "ARP 10.0.2.15 = 52:55:0A:00:02:02"); say();

    tur(0x0800);    // ICMP yankı isteği
    ip(1, 28);
    p[20] = 8;
    dene(42, "ICMP 10.0.2.15 > 10.0.2.2 yankı isteği"); say();

    tur(0x0800);    // TCP SYN, 49152 > 80
    ip(6, 40);
    p[20] = 0xC0; p[23] = 80; p[33] = 0x02;
    dene(54, "TCP 10.0.2.15:49152 > 10.0.2.2:80 S 54B"); say();

    tur(0x0800);    // UDP, 53 > 1024
    ip(17, 28);
    p[21] = 53; p[22] = 4;
    dene(42, "UDP 10.0.2.15:53 > 10.0.2.2:1024 42B"); say();

    tur(0x0800);    // ilk olmayan parça: taşıma başlığı yok sayılır
    ip(6, 40);
    p[7] = 8;
    dene(54, "IP 10.0.2.15 > 10.0.2.2 parça"); say();

    // Bozuklar: hiçbiri çerçevenin dışını okumamalı.
    dene(5, "kısa çerçeve 5B"); say();
    tur(0x0800);
    dene(14, "IPv4 bozuk 14B"); say();              // IP başlığı hiç yok
    ip(6, 40);
    p[0] = 0x4F;                                    // ihl 60, çerçevede 20 bayt
    dene(34, "IPv4 bozuk 34B"); say();
    p[0] = 0x45;
    p[2] = 0xFF; p[3] = 0xFF;                       // toplam uzunluk çerçeveden büyük
    dene(54, "IPv4 bozuk 54B"); say();
    tur(0x0800);
    ip(6, 24);                                      // TCP başlığına yer yok
    dene(38, "IP 10.0.2.15 > 10.0.2.2 proto 6"); say();

    tur(0x86DD);
    dene(70, "IPv6 70B"); say();
    tur(0x88CC);
    dene(60, "tür 0x88CC 60B"); say();

    // Küçük tampon: kesilir ama taşmaz.
    tur(0x86DD);
    char kisa[4] = {1, 1, 1, 1};
    ozetle(c, 70, kisa, 3);
    if (kisa[2] != 0 || kisa[3] != 1) cokme::panik("paket: tampon tasti");

    seri::yaz("paket oz sinama: ");
    seri::yaz_sayi(sayi);
    seri::yaz(" cerceve dogru ozetlendi (bozuklar dahil); kisa tampon tasmadi.\n");
}

} // namespace paket
