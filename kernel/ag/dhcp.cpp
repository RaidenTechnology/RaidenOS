#include "dhcp.hpp"
#include "ag.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../kripto/rastgele.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

namespace dhcp {

namespace {

constexpr uint8_t PROTO_UDP = 17;
constexpr uint16_t SUNUCU_PORT = 67, ISTEMCI_PORT = 68;
constexpr uint32_t UDP_BASLIK = 8, SABIT = 236, SECENEK = SABIT + 4, MESAJ = 300;
constexpr uint32_t CEREZ = 0x63825363;

constexpr uint8_t S_DOLGU = 0, S_MASKE = 1, S_GECIT = 3, S_DNS = 6, S_ISTENEN = 50, S_SURE = 51, S_TUR = 53, S_SUNUCU = 54, S_LISTE = 55, S_SON = 255;
constexpr uint8_t T_KESIF = 1, T_TEKLIF = 2, T_ISTEK = 3, T_ONAY = 5, T_RED = 6;

// Çok kısa kira ağı istekle boğar; bu altını kabul etmeyiz.
constexpr uint32_t ALT_SURE_S = 10;
constexpr uint32_t GERI_ILK_MS = 1000, GERI_AZAMI_MS = 32000, YENILEME_MS = 2000;

struct Cevap {
    uint8_t tur;
    uint32_t adres, sunucu, maske, gecit, dns, sure;
    bool maske_var;
};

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

// Mesajı çözer: kimlik, donanım adresi ve seçeneklerin sınırları denetlenir.
bool coz(const uint8_t* m, uint32_t n, const uint8_t* mac, uint32_t kimlik, Cevap& c)
{
    if (n < SECENEK || m[0] != 2 || m[1] != 1 || m[2] != 6 || al32(m + 4) != kimlik || al32(m + SABIT) != CEREZ) return false;
    for (uint32_t i = 0; i < 6; i++)
        if (m[28 + i] != mac[i]) return false;
    c = Cevap{};
    c.adres = al32(m + 16);
    bool bitti = false;
    for (uint32_t i = SECENEK; i < n && !bitti;) {
        const uint8_t s = m[i++];
        if (s == S_DOLGU) continue;
        if (s == S_SON) {
            bitti = true;
            continue;
        }
        if (i >= n) return false;
        const uint8_t boy = m[i++];
        if (boy > n - i) return false;
        const uint8_t* d = m + i;
        if (s == S_TUR && boy == 1) c.tur = d[0];
        else if (s == S_SUNUCU && boy == 4) c.sunucu = al32(d);
        else if (s == S_SURE && boy == 4) c.sure = al32(d);
        else if (s == S_MASKE && boy == 4) {
            c.maske = al32(d);
            c.maske_var = true;
        } else if (s == S_GECIT && boy >= 4 && boy % 4 == 0) c.gecit = al32(d);
        else if (s == S_DNS && boy >= 4 && boy % 4 == 0) c.dns = al32(d);
        i += boy;
    }
    return bitti;
}

bool tekil_mi(uint32_t ip)
{
    const uint32_t a = ip >> 24;
    return a && a != 127 && a < 224;
}

// En az /8, kesintisiz maske. /31 ve /32'de her adres ağ ya da yayın adresine denk gelir:
// onları kira_duzelt eler.
bool maske_gecerli(uint32_t m)
{
    if (m < 0xFF000000) return false;
    return !(~m & (~m + 1));
}

// Kira cevabı kullanılabilir mi. Geçit ve DNS'in saçması atılır, adres yine geçerli sayılır:
// yerel ağ onlarsız da çalışır.
bool kira_duzelt(Cevap& c)
{
    if (!c.maske_var) c.maske = 0xFFFFFF00;
    if (!c.sunucu || !c.sure || !tekil_mi(c.adres) || !maske_gecerli(c.maske)) return false;
    const uint32_t ag_kismi = c.adres & c.maske;
    if (c.adres == ag_kismi || c.adres == (ag_kismi | ~c.maske)) return false;
    if (!tekil_mi(c.gecit) || c.gecit == c.adres || (c.gecit & c.maske) != ag_kismi) c.gecit = 0;
    if (!tekil_mi(c.dns)) c.dns = 0;
    if (c.sure < ALT_SURE_S) c.sure = ALT_SURE_S;
    return true;
}

// Bir tek cevap beklenir; görev ayarlar, alım görevi doldurur.
struct Bekleyis {
    bool acik;
    uint8_t tur;                // T_TEKLIF ya da T_ONAY (T_RED de)
    uint32_t kimlik, sunucu;    // sunucu: 0 ise herhangi biri
    bool geldi;
    Cevap cevap;
};
Bekleyis bekleyis;

struct Kira {
    bool var;
    uint32_t sunucu;
    uint64_t bitis_ms;
};
Kira kira;

uint32_t hazirla(uint8_t* m, uint8_t tur, uint32_t kimlik, uint32_t kendi, uint32_t istenen, uint32_t sunucu)
{
    for (uint32_t i = 0; i < MESAJ; i++) m[i] = 0;
    m[0] = 1;
    m[1] = 1;
    m[2] = 6;
    koy32(m + 4, kimlik);
    koy16(m + 10, 0x8000);      // cevap yayınla gelsin: adresimiz yokken tekil çerçeve alamayabiliriz
    koy32(m + 12, kendi);
    const uint8_t* mac = ag::mac();
    for (uint32_t i = 0; i < 6; i++) m[28 + i] = mac[i];
    koy32(m + SABIT, CEREZ);
    uint32_t i = SECENEK;
    m[i++] = S_TUR;
    m[i++] = 1;
    m[i++] = tur;
    if (istenen) {
        m[i++] = S_ISTENEN;
        m[i++] = 4;
        koy32(m + i, istenen);
        i += 4;
    }
    if (sunucu) {
        m[i++] = S_SUNUCU;
        m[i++] = 4;
        koy32(m + i, sunucu);
        i += 4;
    }
    m[i++] = S_LISTE;
    m[i++] = 4;
    m[i++] = S_MASKE;
    m[i++] = S_GECIT;
    m[i++] = S_DNS;
    m[i++] = S_SURE;
    m[i++] = S_SON;
    return MESAJ;
}

void gonder(uint8_t tur, uint32_t kimlik, uint32_t kendi, uint32_t istenen, uint32_t sunucu)
{
    uint8_t k[UDP_BASLIK + MESAJ];
    const uint32_t n = hazirla(k + UDP_BASLIK, tur, kimlik, kendi, istenen, sunucu);
    koy16(k, ISTEMCI_PORT);
    koy16(k + 2, SUNUCU_PORT);
    koy16(k + 4, static_cast<uint16_t>(UDP_BASLIK + n));
    koy16(k + 6, 0);
    const uint16_t s = ag::saglama_sozde(ag::bizim_ip(), 0xFFFFFFFF, PROTO_UDP, k, UDP_BASLIK + n);
    koy16(k + 6, s ? s : 0xFFFF);
    ag::yayin_gonder(PROTO_UDP, k, UDP_BASLIK + n);
}

void bekleyis_ac(uint8_t tur, uint32_t kimlik, uint32_t sunucu)
{
    cpu::KesmesizBolge bolge;
    bekleyis.tur = tur;
    bekleyis.kimlik = kimlik;
    bekleyis.sunucu = sunucu;
    bekleyis.geldi = false;
    bekleyis.acik = true;
}

// Süre dolana dek bekler; cevap geldiyse true ve bekleyiş kapanır.
bool cevap_bekle(uint32_t ms, Cevap& c)
{
    const uint64_t bitis = zaman::ms() + ms;
    for (;;) {
        {
            cpu::KesmesizBolge bolge;
            if (bekleyis.geldi) {
                c = bekleyis.cevap;
                bekleyis.geldi = false;
                return true;
            }
        }
        if (zaman::ms() >= bitis) return false;
        zaman::bekle_ms(10);
    }
}

void kira_yaz(const Cevap& c, const char* nasil)
{
    seri::YazimKilidi kilit;
    seri::yaz("Ag        : ");
    ag::ip_yaz(c.adres);
    seri::yaz("/");
    seri::yaz_sayi(ag::onek_boyu(c.maske));
    seri::yaz(", gecit ");
    ag::ip_yaz(c.gecit);
    seri::yaz(", dns ");
    ag::ip_yaz(c.dns);
    seri::yaz(" (");
    seri::yaz(nasil);
    seri::yaz(", sunucu ");
    ag::ip_yaz(c.sunucu);
    seri::yaz(", ");
    seri::yaz_sayi(c.sure);
    seri::yaz(" s); ARP, ICMP, TCP ve UDP acik\n");
}

void kira_tut(const Cevap& c)
{
    {
        cpu::KesmesizBolge bolge;
        kira.var = true;
        kira.sunucu = c.sunucu;
        kira.bitis_ms = zaman::ms() + static_cast<uint64_t>(c.sure) * 1000;
    }
    ag::ayar_koy(ag::Ayar{c.adres, c.maske, c.gecit, c.dns});
}

void kira_birak(const char* neden)
{
    {
        cpu::KesmesizBolge bolge;
        kira.var = false;
    }
    ag::ayar_koy(ag::Ayar{0, 0, 0, 0});
    seri::YazimKilidi kilit;
    seri::yaz("Ag        : adres birakildi: ");
    seri::yaz(neden);
    seri::yaz('\n');
}

// Teklif arar, seçer, onay ister. Onay gelene dek döner.
void adres_al()
{
    uint32_t geri = GERI_ILK_MS;
    bool soylendi = false;
    for (;;) {
        const uint32_t kimlik = rastgele::u32();
        Cevap c;
        bekleyis_ac(T_TEKLIF, kimlik, 0);
        gonder(T_KESIF, kimlik, 0, 0, 0);
        if (!cevap_bekle(geri, c)) {
            if (geri < GERI_AZAMI_MS) geri *= 2;
            if (geri >= 4 * GERI_ILK_MS && !soylendi) {
                soylendi = true;
                seri::yaz("Ag        : DHCP cevabi yok, aranmaya devam\n");
            }
            continue;
        }
        const uint32_t adres = c.adres, sunucu = c.sunucu;
        bool sonuc = false;
        bekleyis_ac(T_ONAY, kimlik, sunucu);
        for (int i = 0; i < 4 && !sonuc; i++) {
            gonder(T_ISTEK, kimlik, 0, adres, sunucu);
            sonuc = cevap_bekle(GERI_ILK_MS, c);
        }
        {
            cpu::KesmesizBolge bolge;
            bekleyis.acik = false;
        }
        if (sonuc && c.tur == T_ONAY) {
            kira_tut(c);
            kira_yaz(c, "DHCP");
            return;
        }
        if (sonuc) seri::yaz("Ag        : DHCP istegi reddedildi, yeniden aranacak\n");
        // Hemen yeniden sormak reddeden sunucuyu sürekli meşgul eder.
        zaman::bekle_ms(GERI_ILK_MS);
    }
}

// Kira yarılanınca sunucuya sorar; cevap gelmezse süre dolana dek dener.
bool kirayi_surdur()
{
    const uint64_t basla = zaman::ms();
    uint64_t bitis, sure;
    {
        cpu::KesmesizBolge bolge;
        bitis = kira.bitis_ms;
    }
    sure = bitis > basla ? bitis - basla : 0;
    zaman::bekle_ms(static_cast<uint32_t>(sure / 2 < 0x7FFFFFFF ? sure / 2 : 0x7FFFFFFF));
    const uint32_t kimlik = rastgele::u32();
    bekleyis_ac(T_ONAY, kimlik, kira.sunucu);
    Cevap c;
    bool sonuc = false;
    while (!sonuc && zaman::ms() < bitis) {
        gonder(T_ISTEK, kimlik, ag::bizim_ip(), 0, 0);
        const uint64_t kalan = bitis - zaman::ms();
        sonuc = cevap_bekle(static_cast<uint32_t>(kalan < YENILEME_MS ? kalan : YENILEME_MS), c);
    }
    {
        cpu::KesmesizBolge bolge;
        bekleyis.acik = false;
    }
    if (!sonuc) {
        kira_birak("kira doldu");
        return false;
    }
    if (c.tur != T_ONAY) {
        kira_birak("sunucu reddetti");
        return false;
    }
    kira_tut(c);
    kira_yaz(c, "DHCP yenilendi");
    return true;
}

void gorev_giris(void*)
{
    for (;;) {
        adres_al();
        while (kirayi_surdur()) {}
    }
}

} // namespace

void kur()
{
    if (!gorev::olustur("dhcp", gorev_giris, nullptr)) cokme::panik("dhcp gorevi olusturulamadi");
}

void gelen(uint32_t kaynak, uint32_t hedef, const uint8_t* k, uint32_t n)
{
    if (n < UDP_BASLIK) return;
    const uint32_t uzunluk = al16(k + 4);
    if (uzunluk < UDP_BASLIK || uzunluk > n) return;
    if (al16(k + 6) && ag::saglama_sozde(kaynak, hedef, PROTO_UDP, k, uzunluk)) return;
    Cevap c;
    cpu::KesmesizBolge bolge;
    if (!bekleyis.acik || bekleyis.geldi) return;
    if (!coz(k + UDP_BASLIK, uzunluk - UDP_BASLIK, ag::mac(), bekleyis.kimlik, c)) return;
    if (bekleyis.sunucu && c.sunucu != bekleyis.sunucu) return;
    const bool red = c.tur == T_RED && bekleyis.tur == T_ONAY;
    if (!red && (c.tur != bekleyis.tur || !kira_duzelt(c))) return;
    bekleyis.cevap = c;
    bekleyis.geldi = true;
}

void durum_yaz()
{
    bool var;
    uint32_t sunucu;
    uint64_t bitis;
    {
        cpu::KesmesizBolge bolge;
        var = kira.var;
        sunucu = kira.sunucu;
        bitis = kira.bitis_ms;
    }
    seri::yaz("\n  dhcp    : ");
    if (!var) {
        seri::yaz("adres araniyor");
        return;
    }
    const uint64_t simdi = zaman::ms();
    seri::yaz("sunucu ");
    ag::ip_yaz(sunucu);
    seri::yaz(", kalan ");
    seri::yaz_sayi(bitis > simdi ? (bitis - simdi) / 1000 : 0);
    seri::yaz(" s");
}

void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    static constexpr uint8_t MAC[6] = {0x02, 0, 0, 0, 0, 0x01};
    static constexpr uint32_t KIMLIK = 0x11223344;
    static constexpr uint32_t A = ag::ip_adresi(192, 168, 1, 50), S = ag::ip_adresi(192, 168, 1, 1), M = ag::ip_adresi(255, 255, 255, 0);
    static uint8_t m[600];

    // Tam bir cevap; denemeler bunu bozar. Dönen: toplam boy.
    const auto kur_mesaj = [] {
        for (auto& b : m) b = 0;
        m[0] = 2;
        m[1] = 1;
        m[2] = 6;
        koy32(m + 4, KIMLIK);
        koy32(m + 16, A);
        for (uint32_t i = 0; i < 6; i++) m[28 + i] = MAC[i];
        koy32(m + SABIT, CEREZ);
        uint32_t i = SECENEK;
        m[i++] = S_DOLGU;
        m[i++] = S_TUR;
        m[i++] = 1;
        m[i++] = T_TEKLIF;
        m[i++] = S_SUNUCU;
        m[i++] = 4;
        koy32(m + i, S);
        i += 4;
        m[i++] = S_MASKE;
        m[i++] = 4;
        koy32(m + i, M);
        i += 4;
        m[i++] = S_GECIT;
        m[i++] = 8;
        koy32(m + i, S);
        koy32(m + i + 4, ag::ip_adresi(192, 168, 1, 2));
        i += 8;
        m[i++] = S_DNS;
        m[i++] = 4;
        koy32(m + i, ag::ip_adresi(8, 8, 8, 8));
        i += 4;
        m[i++] = S_SURE;
        m[i++] = 4;
        koy32(m + i, 3600);
        i += 4;
        m[i++] = S_SON;
        return i;
    };
    // Seçeneğin değer konumu; mesajda aranır, sabitlere bağlı kalmasın.
    const auto secenek = [](uint32_t n, uint8_t s) -> uint32_t {
        for (uint32_t i = SECENEK; i < n;) {
            if (m[i] == S_DOLGU) {
                i++;
                continue;
            }
            if (m[i] == s) return i;
            if (m[i] == S_SON) break;
            i += 2u + m[i + 1];
        }
        cokme::panik("dhcp: sinama secenegi bulunamadi");
    };
    Cevap c;
    const auto kabul = [&c](uint32_t n) { return coz(m, n, MAC, KIMLIK, c) && kira_duzelt(c); };

    uint32_t n = kur_mesaj();
    sina(kabul(n), "dhcp: gecerli teklif reddedildi");
    sina(c.tur == T_TEKLIF && c.adres == A && c.sunucu == S && c.maske == M && c.sure == 3600, "dhcp: alanlar yanlis");
    sina(c.gecit == S && c.dns == ag::ip_adresi(8, 8, 8, 8), "dhcp: gecit ya da dns yanlis");

    // Bize ait olmayan ya da bozuk mesaj.
    n = kur_mesaj();
    sina(!coz(m, n, MAC, KIMLIK + 1, c), "dhcp: yanlis kimlik kabul edildi");
    m[33] ^= 1;
    sina(!coz(m, n, MAC, KIMLIK, c), "dhcp: yanlis donanim adresi kabul edildi");
    n = kur_mesaj();
    m[SABIT] ^= 1;
    sina(!coz(m, n, MAC, KIMLIK, c), "dhcp: yanlis cerez kabul edildi");
    n = kur_mesaj();
    m[0] = 1;
    sina(!coz(m, n, MAC, KIMLIK, c), "dhcp: istek cevap sayildi");
    n = kur_mesaj();
    sina(!coz(m, SECENEK - 1, MAC, KIMLIK, c), "dhcp: kisa mesaj kabul edildi");
    sina(!coz(m, n - 1, MAC, KIMLIK, c), "dhcp: bitisi olmayan mesaj kabul edildi");
    sina(!coz(m, secenek(n, S_SUNUCU) + 1, MAC, KIMLIK, c), "dhcp: boyu olmayan secenek kabul edildi");
    m[secenek(n, S_SURE) + 1] = 200;
    sina(!coz(m, n, MAC, KIMLIK, c), "dhcp: tasan secenek kabul edildi");
    // Sınırın dışı okunmaz: mesaj reddedilse de değer oradan alınmış olmamalı.
    n = kur_mesaj();
    sina(!coz(m, secenek(n, S_SURE) + 4, MAC, KIMLIK, c) && !c.sure, "dhcp: secenek degeri sinir disindan okundu");
    sina(!coz(m, secenek(n, S_SURE) + 1, MAC, KIMLIK, c) && !c.sure, "dhcp: secenek boyu sinir disindan okundu");

    // Kullanılamayacak kira.
    const auto adres_red = [&](uint32_t a, const char* neden) {
        n = kur_mesaj();
        koy32(m + 16, a);
        sina(!kabul(n), neden);
    };
    adres_red(0, "dhcp: 0.0.0.0 kabul edildi");
    adres_red(ag::ip_adresi(0, 1, 2, 3), "dhcp: 0/8 adresi kabul edildi");
    adres_red(ag::ip_adresi(127, 0, 0, 1), "dhcp: geri donus adresi kabul edildi");
    adres_red(ag::ip_adresi(224, 0, 0, 1), "dhcp: coklu yayin adresi kabul edildi");
    adres_red(ag::ip_adresi(255, 255, 255, 255), "dhcp: yayin adresi kabul edildi");
    adres_red(ag::ip_adresi(192, 168, 1, 0), "dhcp: ag adresi kabul edildi");
    adres_red(ag::ip_adresi(192, 168, 1, 255), "dhcp: alt ag yayini kabul edildi");
    const auto maske_red = [&](uint32_t d, const char* neden) {
        n = kur_mesaj();
        koy32(m + secenek(n, S_MASKE) + 2, d);
        sina(!kabul(n), neden);
    };
    maske_red(0, "dhcp: /0 maske kabul edildi");
    maske_red(ag::ip_adresi(128, 0, 0, 0), "dhcp: /1 maske kabul edildi");
    maske_red(ag::ip_adresi(254, 0, 0, 0), "dhcp: /7 maske kabul edildi");
    maske_red(ag::ip_adresi(255, 255, 255, 254), "dhcp: /31 maske kabul edildi");
    maske_red(ag::ip_adresi(255, 255, 255, 255), "dhcp: /32 maske kabul edildi");
    maske_red(ag::ip_adresi(255, 0, 255, 0), "dhcp: kesintili maske kabul edildi");
    n = kur_mesaj();
    koy32(m + secenek(n, S_MASKE) + 2, ag::ip_adresi(255, 0, 0, 0));
    sina(kabul(n) && c.maske == 0xFF000000, "dhcp: /8 maske reddedildi");
    n = kur_mesaj();
    koy32(m + secenek(n, S_MASKE) + 2, ag::ip_adresi(255, 255, 255, 252));
    koy32(m + 16, ag::ip_adresi(192, 168, 1, 49));
    koy32(m + secenek(n, S_GECIT) + 2, ag::ip_adresi(192, 168, 1, 50));
    sina(kabul(n) && c.maske == 0xFFFFFFFC && c.gecit == ag::ip_adresi(192, 168, 1, 50), "dhcp: /30 maske reddedildi");
    n = kur_mesaj();
    m[secenek(n, S_SUNUCU)] = 99;
    sina(!kabul(n), "dhcp: sunucu kimligi olmayan kira kabul edildi");
    n = kur_mesaj();
    m[secenek(n, S_SURE)] = 99;
    sina(!kabul(n), "dhcp: suresi olmayan kira kabul edildi");

    // Maske yoksa /24; kısa süre alta çekilir.
    n = kur_mesaj();
    m[secenek(n, S_MASKE)] = 99;
    sina(kabul(n) && c.maske == M, "dhcp: maske yokken varsayilan yanlis");
    n = kur_mesaj();
    koy32(m + secenek(n, S_SURE) + 2, 1);
    sina(kabul(n) && c.sure == ALT_SURE_S, "dhcp: kisa sure kabul edildi");

    // Saçma geçit ve DNS atılır, adres kalır.
    const auto gecit_at = [&](uint32_t g, const char* neden) {
        n = kur_mesaj();
        koy32(m + secenek(n, S_GECIT) + 2, g);
        sina(kabul(n) && !c.gecit, neden);
    };
    gecit_at(ag::ip_adresi(10, 0, 0, 1), "dhcp: alt ag disi gecit kabul edildi");
    gecit_at(A, "dhcp: kendi adresi gecit sayildi");
    gecit_at(ag::ip_adresi(224, 0, 0, 1), "dhcp: coklu yayin gecit sayildi");
    n = kur_mesaj();
    koy32(m + secenek(n, S_DNS) + 2, ag::ip_adresi(127, 0, 0, 1));
    sina(kabul(n) && !c.dns, "dhcp: geri donus dns kabul edildi");

    seri::yaz("dhcp oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" durum dogru.\n");
}

} // namespace dhcp
