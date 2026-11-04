#include "ag.hpp"
#include "dhcp.hpp"
#include "tcp.hpp"
#include "udp.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"
#include "../surucu/virtio_ag.hpp"
#include "../zaman.hpp"

namespace ag {

namespace {

// Öz sınamalar kur()'dan önce bu adresle koşar; kur() siler, gerçek adres DHCP'den gelir.
constexpr uint32_t SINAMA_IP = ip_adresi(10, 0, 2, 15);
Ayar ag_ayari{SINAMA_IP, ip_adresi(255, 255, 255, 0), ip_adresi(10, 0, 2, 2), 0};

constexpr uint32_t ETH_BASLIK = 14, ARP_BOY = 28, IP_BASLIK = 20, CERCEVE_AZAMI = 1514;
constexpr uint32_t ICMP_BASLIK = 8, PING_YUK = 56;
constexpr uint16_t ETH_ARP = 0x0806, ETH_IP = 0x0800;
constexpr uint8_t PROTO_ICMP = 1, PROTO_TCP = 6, PROTO_UDP = 17;
constexpr uint8_t ICMP_CEVAP = 0, ICMP_ISTEK = 8;
constexpr uint16_t PING_KIMLIK = 0x5241;    // "RA"

constexpr uint8_t YAYIN[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

uint8_t bizim_mac[6];
bool kuruldu = false;

// Testte gerçek kart yerine yakalayıcı konur.
using Gonderici = bool (*)(const void*, uint32_t);
Gonderici gonderici = virtio_ag::gonder;

uint16_t al16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }

uint32_t al32(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3];
}

void koy16(uint8_t* p, uint16_t v)
{
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v);
}

void koy32(uint8_t* p, uint32_t v)
{
    koy16(p, static_cast<uint16_t>(v >> 16));
    koy16(p + 2, static_cast<uint16_t>(v));
}

void kopyala(void* h, const void* k, uint32_t n)
{
    auto* a = static_cast<uint8_t*>(h);
    const auto* b = static_cast<const uint8_t*>(k);
    for (uint32_t i = 0; i < n; i++) a[i] = b[i];
}

bool esit(const uint8_t* a, const uint8_t* b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        if (a[i] != b[i]) return false;
    return true;
}

// İnternet sağlama toplamı (RFC 1071). Doğru bir başlık üzerinde 0 verir.
uint16_t saglama_devam(uint32_t t, const uint8_t* p, uint32_t n)
{
    for (; n > 1; n -= 2, p += 2) t += al16(p);
    if (n) t += static_cast<uint32_t>(*p) << 8;
    while (t >> 16) t = (t & 0xFFFF) + (t >> 16);
    return static_cast<uint16_t>(~t);
}

uint16_t saglama(const uint8_t* p, uint32_t n) { return saglama_devam(0, p, n); }

// ---- ARP ------------------------------------------------------------------

struct ArpGirdisi {
    uint32_t ip;
    uint8_t mac[6];
    bool dolu;
};

constexpr uint32_t ARP_GIRDI = 16;
ArpGirdisi arp_tablosu[ARP_GIRDI];
uint32_t arp_sonraki = 0;
volatile uint32_t arp_bekleyen = 0;         // cevabı beklenen adres; 0 yok

void arp_ogren(uint32_t ip, const uint8_t* mac)
{
    cpu::KesmesizBolge bolge;
    for (auto& g : arp_tablosu)
        if (g.dolu && g.ip == ip) {
            kopyala(g.mac, mac, 6);
            return;
        }
    ArpGirdisi& g = arp_tablosu[arp_sonraki++ % ARP_GIRDI];
    g.ip = ip;
    kopyala(g.mac, mac, 6);
    g.dolu = true;
}

bool arp_bul(uint32_t ip, uint8_t* mac)
{
    cpu::KesmesizBolge bolge;
    for (const auto& g : arp_tablosu)
        if (g.dolu && g.ip == ip) {
            kopyala(mac, g.mac, 6);
            return true;
        }
    return false;
}

void arp_gonder(uint16_t islem, const uint8_t* hedef_mac, const uint8_t* eth_hedef, uint32_t hedef_ip)
{
    uint8_t c[ETH_BASLIK + ARP_BOY];
    kopyala(c, eth_hedef, 6);
    kopyala(c + 6, bizim_mac, 6);
    koy16(c + 12, ETH_ARP);
    uint8_t* a = c + ETH_BASLIK;
    koy16(a, 1);
    koy16(a + 2, ETH_IP);
    a[4] = 6;
    a[5] = 4;
    koy16(a + 6, islem);
    kopyala(a + 8, bizim_mac, 6);
    koy32(a + 14, ag_ayari.ip);
    kopyala(a + 18, hedef_mac, 6);
    koy32(a + 24, hedef_ip);
    gonderici(c, sizeof c);
}

void arp_al(const uint8_t* a, uint32_t n)
{
    if (n < ARP_BOY || al16(a) != 1 || al16(a + 2) != ETH_IP || a[4] != 6 || a[5] != 4) return;
    const uint8_t* gon_mac = a + 8;
    const uint32_t gon_ip = al32(a + 14), hedef_ip = al32(a + 24);
    if (gon_mac[0] & 1) return;             // kaynak yayın/çoklu yayın olamaz
    if (!ag_ayari.ip || hedef_ip != ag_ayari.ip || gon_ip == ag_ayari.ip) return;
    const uint16_t islem = al16(a + 6);
    if (islem == 1) {
        arp_ogren(gon_ip, gon_mac);
        arp_gonder(2, gon_mac, gon_mac, gon_ip);
    } else if (islem == 2 && gon_ip == arp_bekleyen) {
        arp_ogren(gon_ip, gon_mac);
    }
}

// Hedefe giden ilk sıçramanın MAC'i. Bulana dek görevi uyutur: alım görevi
// cevabı işleyebilsin (alım görevinin kendisinden çağrılmaz).
uint32_t sonraki_sicrama(uint32_t hedef) { return yerel_mi(hedef) ? hedef : ag_ayari.gecit; }

bool mac_coz(uint32_t hedef, uint8_t* mac)
{
    const uint32_t atlama = sonraki_sicrama(hedef);
    if (!ag_ayari.ip || !atlama) return false;
    if (arp_bul(atlama, mac)) return true;
    arp_bekleyen = atlama;
    bool bulundu = false;
    for (int deneme = 0; deneme < 3 && !bulundu; deneme++) {
        arp_gonder(1, YAYIN, YAYIN, atlama);
        for (int i = 0; i < 60 && !bulundu; i++) {
            zaman::bekle_ms(5);
            bulundu = arp_bul(atlama, mac);
        }
    }
    arp_bekleyen = 0;
    return bulundu;
}

// ---- IPv4 ve ICMP ---------------------------------------------------------

uint16_t ip_sayaci = 1;

// Başlığı yazar, yükten sonra çerçeve toplam boyunu döner. c yeterince büyük.
uint32_t ip_baslik_yaz(uint8_t* c, const uint8_t* hedef_mac, uint32_t hedef_ip, uint8_t proto, uint32_t yuk)
{
    kopyala(c, hedef_mac, 6);
    kopyala(c + 6, bizim_mac, 6);
    koy16(c + 12, ETH_IP);
    uint8_t* p = c + ETH_BASLIK;
    for (uint32_t i = 0; i < IP_BASLIK; i++) p[i] = 0;
    p[0] = 0x45;
    koy16(p + 2, static_cast<uint16_t>(IP_BASLIK + yuk));
    koy16(p + 4, ip_sayaci++);
    p[6] = 0x40;                            // parçalama yok
    p[8] = 64;
    p[9] = proto;
    koy32(p + 12, ag_ayari.ip);
    koy32(p + 16, hedef_ip);
    koy16(p + 10, saglama(p, IP_BASLIK));
    return ETH_BASLIK + IP_BASLIK + yuk;
}

struct YankiBekleyen {
    volatile bool bekliyor = false, geldi = false;
    uint16_t sira = 0;
    uint64_t gonderim = 0, tsc = 0;
    uint8_t ttl = 0;
    uint32_t kaynak = 0;
} yanki;

void icmp_al(const uint8_t* eth, const uint8_t* ip, const uint8_t* m, uint32_t n)
{
    if (n < ICMP_BASLIK || saglama(m, n)) return;
    if (m[0] == ICMP_ISTEK) {
        // Yayına değil, yalnızca bize gelen istek cevaplanır (ip_al denetler).
        uint8_t c[CERCEVE_AZAMI];
        if (ETH_BASLIK + IP_BASLIK + n > sizeof c) return;
        const uint32_t boy = ip_baslik_yaz(c, eth + 6, al32(ip + 12), PROTO_ICMP, n);
        uint8_t* cevap = c + ETH_BASLIK + IP_BASLIK;
        kopyala(cevap, m, n);
        cevap[0] = ICMP_CEVAP;
        koy16(cevap + 2, 0);
        koy16(cevap + 2, saglama(cevap, n));
        gonderici(c, boy);
    } else if (m[0] == ICMP_CEVAP && yanki.bekliyor && al16(m + 4) == PING_KIMLIK && al16(m + 6) == yanki.sira &&
               al32(ip + 12) == yanki.kaynak) {
        // Kesme anı; ama çerçeve kesmesiz fark edildiyse kesme gönderimden eskidir.
        yanki.tsc = virtio_ag::son_kesme_tsc();
        if (yanki.tsc < yanki.gonderim) yanki.tsc = cpu::tsc();
        yanki.ttl = ip[8];
        yanki.geldi = true;
    }
}

void ip_al(const uint8_t* eth, const uint8_t* p, uint32_t n)
{
    if (n < IP_BASLIK || p[0] >> 4 != 4) return;
    const uint32_t ihl = (p[0] & 0xF) * 4u;
    if (ihl < IP_BASLIK || ihl > n || saglama(p, ihl)) return;
    const uint32_t toplam = al16(p + 2);
    if (toplam < ihl || toplam > n) return;
    if (al16(p + 6) & 0x3FFF) return;       // parça (MF ya da ofset): şimdilik yok
    // DHCP cevabı adresimiz olmadan gelir ve yayınla gelebilir; kimliğini kendisi denetler.
    if (p[9] == PROTO_UDP && toplam - ihl >= 4 && al16(p + ihl) == 67 && al16(p + ihl + 2) == 68) {
        dhcp::gelen(al32(p + 12), al32(p + 16), p + ihl, toplam - ihl);
        return;
    }
    if (!ag_ayari.ip || al32(p + 16) != ag_ayari.ip) return;
    if (p[9] == PROTO_ICMP) icmp_al(eth, p, p + ihl, toplam - ihl);
    else if (p[9] == PROTO_TCP) tcp::al(al32(p + 12), p + ihl, toplam - ihl);
    else if (p[9] == PROTO_UDP) udp::gelen_kesim(al32(p + 12), p + ihl, toplam - ihl);
}

// Alım görevinden (ve öz sınamadan) çağrılır.
void cerceve_al(const uint8_t* c, uint32_t n)
{
    if (n < ETH_BASLIK || n > CERCEVE_AZAMI) return;
    if (!esit(c, bizim_mac, 6) && !esit(c, YAYIN, 6)) return;
    if (c[6] & 1) return;                   // kaynak MAC yayın olamaz
    const uint16_t tur = al16(c + 12);
    if (tur == ETH_ARP) arp_al(c + ETH_BASLIK, n - ETH_BASLIK);
    else if (tur == ETH_IP) ip_al(c, c + ETH_BASLIK, n - ETH_BASLIK);
}

void mac_yaz(const uint8_t* m)
{
    static constexpr char H[] = "0123456789ABCDEF";
    for (int i = 0; i < 6; i++) {
        if (i) seri::yaz(':');
        seri::yaz(H[m[i] >> 4]);
        seri::yaz(H[m[i] & 15]);
    }
}

} // namespace

void kur()
{
    if (!virtio_ag::var_mi()) return;
    kopyala(bizim_mac, virtio_ag::mac(), 6);
    kuruldu = true;
    ag_ayari = Ayar{0, 0, 0, 0};
    virtio_ag::alici_kur(cerceve_al);
    seri::yaz("Ag        : kart hazir, DHCP ile adres isteniyor\n");
    dhcp::kur();
}

bool hazir() { return kuruldu; }

void ayar_koy(const Ayar& a)
{
    cpu::KesmesizBolge bolge;
    if (a.ip != ag_ayari.ip)
        for (auto& g : arp_tablosu) g.dolu = false;
    ag_ayari = a;
}

Ayar ayar()
{
    cpu::KesmesizBolge bolge;
    return ag_ayari;
}

uint32_t bizim_ip() { return ag_ayari.ip; }

const uint8_t* mac() { return bizim_mac; }

uint32_t onek_boyu(uint32_t maske)
{
    uint32_t n = 0;
    while (maske & 0x80000000) {
        n++;
        maske <<= 1;
    }
    return n;
}

bool yerel_mi(uint32_t ip)
{
    const Ayar a = ayar();
    return a.ip && (ip & a.maske) == (a.ip & a.maske);
}

bool tarama_izinli(uint32_t ip)
{
    constexpr uint32_t EN_GENIS = 0xFFFF0000;
    const Ayar a = ayar();
    return yerel_mi(ip) && (ip & EN_GENIS) == (a.ip & EN_GENIS);
}

bool adres_coz(uint32_t hedef)
{
    uint8_t mac[6];
    return kuruldu && mac_coz(hedef, mac);
}

bool ip_gonder(uint32_t hedef, uint8_t proto, const void* yuk, uint32_t boy)
{
    uint8_t c[CERCEVE_AZAMI];
    uint8_t mac[6];
    if (boy > sizeof c - ETH_BASLIK - IP_BASLIK || !arp_bul(sonraki_sicrama(hedef), mac)) return false;
    const uint32_t toplam = ip_baslik_yaz(c, mac, hedef, proto, boy);
    kopyala(c + ETH_BASLIK + IP_BASLIK, yuk, boy);
    return gonderici(c, toplam);
}

bool yayin_gonder(uint8_t proto, const void* yuk, uint32_t boy)
{
    uint8_t c[CERCEVE_AZAMI];
    if (boy > sizeof c - ETH_BASLIK - IP_BASLIK) return false;
    const uint32_t toplam = ip_baslik_yaz(c, YAYIN, 0xFFFFFFFF, proto, boy);
    kopyala(c + ETH_BASLIK + IP_BASLIK, yuk, boy);
    return gonderici(c, toplam);
}

uint16_t saglama_sozde(uint32_t kaynak, uint32_t hedef, uint8_t proto, const uint8_t* p, uint32_t n)
{
    const uint32_t t = (kaynak >> 16) + (kaynak & 0xFFFF) + (hedef >> 16) + (hedef & 0xFFFF) + proto + n;
    return saglama_devam(t, p, n);
}

Ping ping(uint32_t hedef, uint16_t sira, uint32_t zaman_asimi_ms)
{
    Ping s{PingSonucu::AgYok, 0, 0};
    if (!kuruldu) return s;
    uint8_t mac[6];
    if (!mac_coz(hedef, mac)) {
        s.sonuc = PingSonucu::AdresYok;
        return s;
    }

    uint8_t c[ETH_BASLIK + IP_BASLIK + ICMP_BASLIK + PING_YUK];
    const uint32_t boy = ip_baslik_yaz(c, mac, hedef, PROTO_ICMP, ICMP_BASLIK + PING_YUK);
    uint8_t* m = c + ETH_BASLIK + IP_BASLIK;
    m[0] = ICMP_ISTEK;
    m[1] = 0;
    koy16(m + 2, 0);
    koy16(m + 4, PING_KIMLIK);
    koy16(m + 6, sira);
    for (uint32_t i = 0; i < PING_YUK; i++) m[ICMP_BASLIK + i] = static_cast<uint8_t>(i);
    koy16(m + 2, saglama(m, ICMP_BASLIK + PING_YUK));

    yanki.geldi = false;
    yanki.sira = sira;
    yanki.kaynak = hedef;
    yanki.bekliyor = true;
    const uint64_t basla = yanki.gonderim = cpu::tsc();
    const uint64_t bitis_ms = zaman::ms() + zaman_asimi_ms;
    s.sonuc = PingSonucu::ZamanAsimi;
    if (gonderici(c, boy))
        while (!yanki.geldi && zaman::ms() < bitis_ms) zaman::bekle_ms(1);
    yanki.bekliyor = false;
    if (yanki.geldi) {
        s.sonuc = PingSonucu::Cevap;
        s.sure_us = (yanki.tsc - basla) * 1000000 / zaman::tsc_hz();
        s.ttl = yanki.ttl;
    }
    return s;
}

bool ip_coz(const char* s, uint32_t& ip)
{
    uint32_t sonuc = 0;
    for (int i = 0; i < 4; i++) {
        if (*s < '0' || *s > '9') return false;
        uint32_t v = 0;
        int hane = 0;
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + static_cast<uint32_t>(*s++ - '0');
            if (++hane > 3 || v > 255) return false;
        }
        sonuc = sonuc << 8 | v;
        if (i < 3 && *s++ != '.') return false;
    }
    if (*s) return false;
    ip = sonuc;
    return true;
}

void ip_yaz(uint32_t ip)
{
    for (int i = 24; i >= 0; i -= 8) {
        seri::yaz_sayi(ip >> i & 0xFF);
        if (i) seri::yaz('.');
    }
}

void durum_yaz()
{
    if (!kuruldu) {
        seri::yaz("Ag karti yok.\n");
        return;
    }
    const Ayar ay = ayar();
    seri::yaz("  adres   : ");
    if (ay.ip) {
        ip_yaz(ay.ip);
        seri::yaz("/");
        seri::yaz_sayi(onek_boyu(ay.maske));
    } else {
        seri::yaz("yok");
    }
    seri::yaz(", MAC ");
    mac_yaz(bizim_mac);
    seri::yaz("\n  gecit   : ");
    ip_yaz(ay.gecit);
    seri::yaz("\n  dns     : ");
    ip_yaz(ay.dns);
    dhcp::durum_yaz();
    seri::yaz("\n  ARP     :");
    bool bos = true;
    for (const auto& g : arp_tablosu) {
        if (!g.dolu) continue;
        bos = false;
        seri::yaz("\n    ");
        ip_yaz(g.ip);
        seri::yaz(" = ");
        mac_yaz(g.mac);
    }
    if (bos) seri::yaz(" bos");
    const virtio_ag::Sayac s = virtio_ag::sayac();
    seri::yaz("\n  gelen   : ");
    seri::yaz_sayi(s.alinan);
    seri::yaz(" cerceve, ");
    seri::yaz_sayi(s.alinan_bayt);
    seri::yaz(" bayt\n  giden   : ");
    seri::yaz_sayi(s.gonderilen);
    seri::yaz(" cerceve, ");
    seri::yaz_sayi(s.gonderilen_bayt);
    seri::yaz(" bayt, ");
    seri::yaz_sayi(s.dusen);
    seri::yaz(" dustu\n");
}

// ---- Öz sınama ------------------------------------------------------------

namespace {

uint8_t yakalanan[CERCEVE_AZAMI];
uint32_t yakalanan_boy = 0;

bool yakala(const void* c, uint32_t n)
{
    kopyala(yakalanan, c, n);
    yakalanan_boy = n;
    return true;
}

constexpr uint8_t TEST_BIZ[6] = {0x02, 0, 0, 0, 0, 0x01}, TEST_O[6] = {0x02, 0, 0, 0, 0, 0x02};
constexpr uint32_t TEST_O_IP = ip_adresi(10, 0, 2, 77);

uint32_t test_arp(uint8_t* c, uint16_t islem, uint32_t hedef_ip)
{
    kopyala(c, YAYIN, 6);
    kopyala(c + 6, TEST_O, 6);
    koy16(c + 12, ETH_ARP);
    uint8_t* a = c + ETH_BASLIK;
    koy16(a, 1);
    koy16(a + 2, ETH_IP);
    a[4] = 6;
    a[5] = 4;
    koy16(a + 6, islem);
    kopyala(a + 8, TEST_O, 6);
    koy32(a + 14, TEST_O_IP);
    for (int i = 0; i < 6; i++) a[18 + i] = 0;
    koy32(a + 24, hedef_ip);
    return ETH_BASLIK + ARP_BOY;
}

// Bize gelen, sağlaması doğru yankı isteği; yük boyu tek de olabilir.
uint32_t test_yanki(uint8_t* c, uint32_t yuk)
{
    kopyala(c, TEST_BIZ, 6);
    kopyala(c + 6, TEST_O, 6);
    koy16(c + 12, ETH_IP);
    uint8_t* p = c + ETH_BASLIK;
    for (uint32_t i = 0; i < IP_BASLIK; i++) p[i] = 0;
    p[0] = 0x45;
    koy16(p + 2, static_cast<uint16_t>(IP_BASLIK + ICMP_BASLIK + yuk));
    p[8] = 64;
    p[9] = PROTO_ICMP;
    koy32(p + 12, TEST_O_IP);
    koy32(p + 16, SINAMA_IP);
    koy16(p + 10, saglama(p, IP_BASLIK));
    uint8_t* m = p + IP_BASLIK;
    m[0] = ICMP_ISTEK;
    m[1] = 0;
    koy16(m + 2, 0);
    koy16(m + 4, 0x1234);
    koy16(m + 6, 7);
    for (uint32_t i = 0; i < yuk; i++) m[ICMP_BASLIK + i] = static_cast<uint8_t>(0xA0 + i);
    koy16(m + 2, saglama(m, ICMP_BASLIK + yuk));
    return ETH_BASLIK + IP_BASLIK + ICMP_BASLIK + yuk;
}

void sina(bool kosul, const char* neden)
{
    if (!kosul) cokme::panik(neden);
}

} // namespace

void oz_sinama()
{
    static uint8_t c[CERCEVE_AZAMI];
    kopyala(bizim_mac, TEST_BIZ, 6);
    gonderici = yakala;
    uint32_t durum = 0;
    uint8_t m[6];

    // ARP: bize soru cevaplanır ve soran öğrenilir.
    yakalanan_boy = 0;
    cerceve_al(c, test_arp(c, 1, SINAMA_IP));
    sina(yakalanan_boy == ETH_BASLIK + ARP_BOY, "ag: ARP sorusu cevaplanmadi");
    const uint8_t* a = yakalanan + ETH_BASLIK;
    sina(al16(a + 6) == 2 && esit(yakalanan, TEST_O, 6) && esit(a + 8, TEST_BIZ, 6) && al32(a + 14) == SINAMA_IP &&
             esit(a + 18, TEST_O, 6) && al32(a + 24) == TEST_O_IP,
         "ag: ARP cevabi yanlis");
    sina(arp_bul(TEST_O_IP, m) && esit(m, TEST_O, 6), "ag: soran ogrenilmedi");
    durum++;

    // Başkasına soru: cevap yok, öğrenme yok.
    for (auto& g : arp_tablosu) g.dolu = false;
    yakalanan_boy = 0;
    cerceve_al(c, test_arp(c, 1, ip_adresi(10, 0, 2, 99)));
    sina(!yakalanan_boy && !arp_bul(TEST_O_IP, m), "ag: baskasina ARP sorusu islendi");
    durum++;

    // İstenmemiş cevap tabloya girmez; sorduğumuzun cevabı girer.
    cerceve_al(c, test_arp(c, 2, SINAMA_IP));
    sina(!arp_bul(TEST_O_IP, m), "ag: istenmemis ARP cevabi ogrenildi");
    durum++;
    arp_bekleyen = TEST_O_IP;
    cerceve_al(c, test_arp(c, 2, SINAMA_IP));
    arp_bekleyen = 0;
    sina(arp_bul(TEST_O_IP, m) && esit(m, TEST_O, 6), "ag: beklenen ARP cevabi ogrenilmedi");
    durum++;

    // Yankı: çift ve tek yüklü, sağlamaları sıfır, adresler ters, yük aynı.
    for (uint32_t yuk = 56; yuk <= 57; yuk++) {
        yakalanan_boy = 0;
        cerceve_al(c, test_yanki(c, yuk));
        sina(yakalanan_boy == ETH_BASLIK + IP_BASLIK + ICMP_BASLIK + yuk, "ag: yanki cevaplanmadi");
        const uint8_t* p = yakalanan + ETH_BASLIK;
        const uint8_t* y = p + IP_BASLIK;
        sina(esit(yakalanan, TEST_O, 6) && esit(yakalanan + 6, TEST_BIZ, 6), "ag: yanki MAC yanlis");
        sina(al32(p + 12) == SINAMA_IP && al32(p + 16) == TEST_O_IP, "ag: yanki IP yanlis");
        sina(!saglama(p, IP_BASLIK) && !saglama(y, ICMP_BASLIK + yuk), "ag: yanki saglamasi yanlis");
        sina(y[0] == ICMP_CEVAP && al16(y + 4) == 0x1234 && al16(y + 6) == 7, "ag: yanki alanlari yanlis");
        for (uint32_t i = 0; i < yuk; i++)
            sina(y[ICMP_BASLIK + i] == static_cast<uint8_t>(0xA0 + i), "ag: yanki yuku bozuk");
        durum++;
    }

    // Reddedilmesi gerekenler: hiçbiri cevap üretmemeli.
    auto red = [&durum](uint32_t n, const char* neden) {
        yakalanan_boy = 0;
        cerceve_al(c, n);
        sina(!yakalanan_boy, neden);
        durum++;
    };
    uint32_t n = test_yanki(c, 56);
    c[ETH_BASLIK + 10] ^= 1;
    red(n, "ag: bozuk IP saglamasi kabul edildi");
    n = test_yanki(c, 56);
    c[ETH_BASLIK + IP_BASLIK + 2] ^= 1;
    red(n, "ag: bozuk ICMP saglamasi kabul edildi");
    n = test_yanki(c, 56);
    red(n - 10, "ag: kesik cerceve kabul edildi");
    n = test_yanki(c, 56);
    koy32(c + ETH_BASLIK + 16, TEST_O_IP);
    koy16(c + ETH_BASLIK + 10, 0);
    koy16(c + ETH_BASLIK + 10, saglama(c + ETH_BASLIK, IP_BASLIK));
    red(n, "ag: baskasinin IP'si cevaplandi");
    n = test_yanki(c, 56);
    koy16(c + ETH_BASLIK + 6, 0x2000);      // MF: parça
    koy16(c + ETH_BASLIK + 10, 0);
    koy16(c + ETH_BASLIK + 10, saglama(c + ETH_BASLIK, IP_BASLIK));
    red(n, "ag: parca kabul edildi");
    n = test_yanki(c, 56);
    c[0] = 0x02;
    c[5] = 0x99;
    red(n, "ag: baska MAC'e gelen cerceve islendi");
    n = test_yanki(c, 56);
    c[6] = 0x01;                            // kaynak çoklu yayın
    red(n, "ag: yayin kaynakli cerceve islendi");
    n = test_yanki(c, 56);
    c[ETH_BASLIK] = 0x44;                   // ihl 16 < 20
    red(n, "ag: kisa ihl kabul edildi");
    red(5, "ag: kisa cerceve islendi");

    // Tarama sınırı: geniş maske tarayıcıyı /16'nın dışına çıkarmaz, adres yokken yerel yok.
    const Ayar eski = ag_ayari;
    ag_ayari = Ayar{ip_adresi(10, 1, 2, 3), ip_adresi(255, 0, 0, 0), 0, 0};
    sina(yerel_mi(ip_adresi(10, 200, 0, 1)) && !yerel_mi(ip_adresi(11, 0, 0, 1)), "ag: /8 alt agi yanlis");
    sina(tarama_izinli(ip_adresi(10, 1, 200, 1)) && !tarama_izinli(ip_adresi(10, 200, 0, 1)), "ag: tarama /16'yi asti");
    ag_ayari = Ayar{ip_adresi(10, 1, 2, 3), ip_adresi(255, 255, 255, 0), 0, 0};
    sina(tarama_izinli(ip_adresi(10, 1, 2, 9)) && !tarama_izinli(ip_adresi(10, 1, 3, 9)), "ag: tarama alt agi asti");
    ag_ayari = Ayar{0, 0, 0, 0};
    sina(!yerel_mi(ip_adresi(1, 2, 3, 4)) && !tarama_izinli(ip_adresi(1, 2, 3, 4)), "ag: adres yokken yerel sayildi");
    sina(!mac_coz(ip_adresi(10, 0, 2, 2), m), "ag: adres yokken ARP soruldu");
    ag_ayari = eski;
    durum++;

    // Adres değişince eski ağın ARP kayıtları kalmaz; aynı adresle yenileme silmez.
    arp_ogren(TEST_O_IP, TEST_O);
    ayar_koy(eski);
    sina(arp_bul(TEST_O_IP, m), "ag: yenilemede ARP silindi");
    ayar_koy(Ayar{ip_adresi(10, 0, 2, 16), eski.maske, eski.gecit, 0});
    sina(!arp_bul(TEST_O_IP, m), "ag: adres degisti, ARP kaldi");
    ag_ayari = eski;
    durum++;

    // Yayın: kaynak bizim adres ya da 0.0.0.0, hedef herkes.
    static constexpr uint8_t Y[2] = {0xAB, 0xCD};
    ag_ayari = Ayar{0, 0, 0, 0};
    sina(yayin_gonder(PROTO_UDP, Y, 2) && esit(yakalanan, YAYIN, 6) && al32(yakalanan + ETH_BASLIK + 12) == 0 &&
             al32(yakalanan + ETH_BASLIK + 16) == 0xFFFFFFFF && !saglama(yakalanan + ETH_BASLIK, IP_BASLIK) &&
             yakalanan[ETH_BASLIK + IP_BASLIK] == 0xAB,
         "ag: yayin cercevesi yanlis");
    ag_ayari = eski;
    durum++;

    gonderici = virtio_ag::gonder;
    for (auto& g : arp_tablosu) g.dolu = false;
    arp_sonraki = 0;
    for (auto& b : bizim_mac) b = 0;

    seri::yaz("ag yigini oz sinama: ");
    seri::yaz_sayi(durum);
    seri::yaz(" durum dogru (ARP, yanki, bozuk ve yabanci cerceveler reddedildi).\n");
}

} // namespace ag
