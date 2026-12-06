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
void mac_ek(Metin& m, const unsigned char* a)
{
    static constexpr char H[] = "0123456789ABCDEF";
    for (int i = 0; i < 6; i++) {
        const char h[] = {H[a[i] >> 4], H[a[i] & 15], 0};
        if (i) m.ek(":");
        m.ek(h);
    }
}
unsigned onek(unsigned maske)
{
    unsigned n = 0;
    for (; maske & 0x80000000u; maske <<= 1) n++;
    return n;
}

}

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: ag\n");
        return 2;
    }
    AgDurumu d{};
    const long r = ag_durum(&d);
    if (r == HATA_IZIN) {
        yaz("ag: izin yok; calistir +ag ag ile baslatin\n");
        return 3;
    }
    if (r < 0) {
        yaz("ag: okunamadi\n");
        return 1;
    }
    if (!d.kart) {
        yaz("Ag karti yok.\n");
        return 0;
    }
    Metin m;
    m.ek("  adres   : ");
    if (d.ip) {
        ip_ek(m, d.ip);
        m.ek("/").sayi(onek(d.maske));
    } else {
        m.ek("yok");
    }
    m.ek(", MAC ");
    mac_ek(m, d.mac);
    m.ek("\n  gecit   : ");
    ip_ek(m, d.gecit);
    m.ek("\n  dns     : ");
    ip_ek(m, d.dns);
    m.ek("\n  dhcp    : ");
    if (d.dhcp_var) {
        m.ek("sunucu ");
        ip_ek(m, d.dhcp_sunucu);
        m.ek(", kalan ").sayi(d.dhcp_kalan).ek(" s");
    } else {
        m.ek("adres araniyor");
    }
    m.ek("\n  ARP     :").ek(d.arp_adet ? "" : " bos").bas();
    for (unsigned i = 0; i < d.arp_adet && i < ARP_AZAMI; i++) {
        Metin a;
        a.ek("\n    ");
        ip_ek(a, d.arp_ip[i]);
        a.ek(" = ");
        mac_ek(a, d.arp_mac[i]);
        a.bas();
    }
    Metin s;
    s.ek("\n  gelen   : ").sayi(d.alinan).ek(" cerceve, ").sayi(d.alinan_bayt).ek(" bayt\n  giden   : ").sayi(d.gonderilen);
    s.ek(" cerceve, ").sayi(d.gonderilen_bayt).ek(" bayt, ").sayi(d.dusen).ek(" dustu\n").bas();
    return 0;
}
