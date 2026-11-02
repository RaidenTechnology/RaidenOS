#include "pci.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/io.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "seri.hpp"

namespace pci {

namespace {

constexpr uint16_t ADRES = 0xCF8, VERI = 0xCFC;

// Yapılandırma alanı ofsetleri.
constexpr uint8_t OFS_KIMLIK = 0x00, OFS_KOMUT = 0x04, OFS_SINIF = 0x08, OFS_BASLIK = 0x0C, OFS_BAR = 0x10;

constexpr uint16_t KOMUT_GC = 1 << 0, KOMUT_BELLEK = 1 << 1;

constexpr uint32_t AZAMI = 64;
Aygit tablo[AZAMI];
uint32_t aygit_adedi = 0, fazla = 0;

// Adres ve veri iki ayrı port: arada önlenen bir görev adresi değiştirmesin.
uint32_t oku32(uint8_t vy, uint8_t ay, uint8_t is, uint8_t ofs)
{
    cpu::KesmesizBolge bolge;
    io::outl(ADRES, 0x80000000u | vy << 16 | ay << 11 | is << 8 | (ofs & 0xFC));
    return io::inl(VERI);
}

void yaz32(uint8_t vy, uint8_t ay, uint8_t is, uint8_t ofs, uint32_t deger)
{
    cpu::KesmesizBolge bolge;
    io::outl(ADRES, 0x80000000u | vy << 16 | ay << 11 | is << 8 | (ofs & 0xFC));
    io::outl(VERI, deger);
}

// Komut yazmacı için: 32 bit oku-değiştir-yaz yanındaki durum yazmacının
// "1 yazınca silinir" bitlerini de silerdi.
void yaz16(uint8_t vy, uint8_t ay, uint8_t is, uint8_t ofs, uint16_t deger)
{
    cpu::KesmesizBolge bolge;
    io::outl(ADRES, 0x80000000u | vy << 16 | ay << 11 | is << 8 | (ofs & 0xFC));
    io::outw(static_cast<uint16_t>(VERI + (ofs & 2)), deger);
}

bool ana_kopru(const Aygit& a) { return a.sinif == 0x06 && a.alt_sinif == 0x00; }

// Boyut ölçümü: BAR'a hep 1 yazılır, aygıtın sıfır bıraktığı bitler boyutu
// verir, eski değer geri konur. Bu arada aygıt yanlış adrese cevap vermesin
// diye adres çözümü kapalıdır. Ana köprüye dokunulmaz: kapatılırsa yapılandırma
// portlarının kendisi de susabilir (Linux da aynı nedenle atlar).
void bar_olc(Aygit& a)
{
    if (ana_kopru(a)) return;
    cpu::KesmesizBolge bolge;
    const uint8_t vy = a.veri_yolu, ay = a.aygit, is = a.islev;
    yaz16(vy, ay, is, OFS_KOMUT, a.komut & ~(KOMUT_GC | KOMUT_BELLEK));
    for (uint8_t i = 0; i < a.bar_adet; i++) {
        const uint8_t ofs = OFS_BAR + i * 4;
        const uint32_t eski = oku32(vy, ay, is, ofs);
        yaz32(vy, ay, is, ofs, 0xFFFFFFFF);
        const uint32_t olcum = oku32(vy, ay, is, ofs);
        yaz32(vy, ay, is, ofs, eski);
        if (!olcum) continue;           // bu yuva yok

        Bar& b = a.bar[i];
        if (eski & 1) {
            b.tur = BarTuru::GirisCikis;
            b.taban = eski & ~3u;
            b.boyut = ~(olcum & ~3u) + 1 & 0xFFFF;
        } else if ((eski >> 1 & 3) == 2 && i + 1 < a.bar_adet) {
            const uint32_t eski_ust = oku32(vy, ay, is, ofs + 4);
            yaz32(vy, ay, is, ofs + 4, 0xFFFFFFFF);
            const uint32_t olcum_ust = oku32(vy, ay, is, ofs + 4);
            yaz32(vy, ay, is, ofs + 4, eski_ust);
            b.tur = BarTuru::Bellek64;
            b.taban = static_cast<uint64_t>(eski_ust) << 32 | (eski & ~0xFu);
            b.boyut = ~(static_cast<uint64_t>(olcum_ust) << 32 | (olcum & ~0xFu)) + 1;
            b.onbellekli = eski & 8;
            i++;                        // üst yuva bu BAR'ın parçası
        } else {
            b.tur = BarTuru::Bellek32;
            b.taban = eski & ~0xFu;
            b.boyut = ~(olcum & ~0xFu) + 1u;
            b.onbellekli = eski & 8;
        }
    }
    yaz16(vy, ay, is, OFS_KOMUT, a.komut);
}

void kaydet(uint8_t vy, uint8_t ay, uint8_t is, uint32_t kimlik, uint8_t baslik_turu)
{
    if (aygit_adedi == AZAMI) {
        fazla++;
        return;
    }
    Aygit& a = tablo[aygit_adedi++];
    a = Aygit{};
    a.veri_yolu = vy;
    a.aygit = ay;
    a.islev = is;
    a.satici = static_cast<uint16_t>(kimlik);
    a.kimlik = static_cast<uint16_t>(kimlik >> 16);
    const uint32_t s = oku32(vy, ay, is, OFS_SINIF);
    a.sinif = static_cast<uint8_t>(s >> 24);
    a.alt_sinif = static_cast<uint8_t>(s >> 16);
    a.arayuz = static_cast<uint8_t>(s >> 8);
    a.komut = static_cast<uint16_t>(oku32(vy, ay, is, OFS_KOMUT));
    a.bar_adet = baslik_turu == 0 ? 6 : baslik_turu == 1 ? 2 : baslik_turu == 2 ? 1 : 0;
    bar_olc(a);
}

// ---- Çıktı ----------------------------------------------------------------

void onaltilik(uint32_t v, int hane)
{
    static constexpr char H[] = "0123456789ABCDEF";
    for (int i = (hane - 1) * 4; i >= 0; i -= 4) seri::yaz(H[v >> i & 0xF]);
}

void konum_yaz(const Aygit& a)
{
    onaltilik(a.veri_yolu, 2);
    seri::yaz(':');
    onaltilik(a.aygit, 2);
    seri::yaz('.');
    onaltilik(a.islev, 1);
}

const char* sinif_adi(const Aygit& a)
{
    static constexpr struct { uint8_t sinif, alt; const char* ad; } ADLAR[] = {
        {0x01, 0x01, "IDE"},       {0x01, 0x06, "SATA"},      {0x01, 0x08, "NVMe"},
        {0x02, 0x00, "Ethernet"},  {0x02, 0x80, "ag"},
        {0x03, 0x00, "VGA"},       {0x03, 0x80, "ekran"},     {0x04, 0x03, "ses"},
        {0x06, 0x00, "ana kopru"}, {0x06, 0x01, "ISA kopru"}, {0x06, 0x04, "PCI kopru"},
        {0x07, 0x00, "seri"},      {0x0C, 0x03, "USB"},       {0x0C, 0x05, "SMBus"},
    };
    for (const auto& s : ADLAR)
        if (s.sinif == a.sinif && s.alt == a.alt_sinif) return s.ad;
    return nullptr;
}

void boyut_yaz(uint64_t b)
{
    if (b >= 1ull << 30) { seri::yaz_sayi(b >> 30); seri::yaz(" GB"); }
    else if (b >= 1ull << 20) { seri::yaz_sayi(b >> 20); seri::yaz(" MB"); }
    else if (b >= 1ull << 10) { seri::yaz_sayi(b >> 10); seri::yaz(" KB"); }
    else { seri::yaz_sayi(b); seri::yaz(" B"); }
}

void listele(const Aygit& a)
{
    seri::yaz("  ");
    konum_yaz(a);
    seri::yaz(' ');
    onaltilik(a.satici, 4);
    seri::yaz(':');
    onaltilik(a.kimlik, 4);
    seri::yaz(' ');
    if (const char* ad = sinif_adi(a)) {
        seri::yaz(ad);
    } else {
        seri::yaz("sinif ");
        onaltilik(a.sinif, 2);
        seri::yaz(':');
        onaltilik(a.alt_sinif, 2);
    }
    seri::yaz('\n');
    for (uint8_t i = 0; i < a.bar_adet; i++) {
        const Bar& b = a.bar[i];
        if (b.tur == BarTuru::Yok) continue;
        seri::yaz("    BAR");
        seri::yaz_sayi(i);
        seri::yaz(b.tur == BarTuru::GirisCikis ? " G/C " : " bellek ");
        seri::yaz_hex(b.taban);
        seri::yaz(", ");
        boyut_yaz(b.boyut);
        if (b.tur == BarTuru::Bellek64) seri::yaz(", 64 bit");
        if (b.onbellekli) seri::yaz(", onbellekli");
        seri::yaz('\n');
    }
}

} // namespace

void kur()
{
    // Bütün veri yolları kaba kuvvetle: köprüleri izlemek gerekmez, birden çok
    // kök köprülü makineleri de kaçırmaz. 256 x 32 okuma ~1 ms.
    uint32_t yollar = 0;
    for (uint32_t vy = 0; vy < 256; vy++) {
        bool dolu = false;
        for (uint8_t ay = 0; ay < 32; ay++) {
            const uint8_t v = static_cast<uint8_t>(vy);
            const uint32_t ilk = oku32(v, ay, 0, OFS_KIMLIK);
            if (static_cast<uint16_t>(ilk) == 0xFFFF) continue;     // aygıt yok
            dolu = true;
            const uint8_t baslik = static_cast<uint8_t>(oku32(v, ay, 0, OFS_BASLIK) >> 16);
            kaydet(v, ay, 0, ilk, baslik & 0x7F);
            if (!(baslik & 0x80)) continue;                         // tek işlevli
            for (uint8_t is = 1; is < 8; is++) {
                const uint32_t k = oku32(v, ay, is, OFS_KIMLIK);
                if (static_cast<uint16_t>(k) == 0xFFFF) continue;
                kaydet(v, ay, is, k, static_cast<uint8_t>(oku32(v, ay, is, OFS_BASLIK) >> 16) & 0x7F);
            }
        }
        if (dolu) yollar++;
    }

    seri::yaz("PCI       : ");
    seri::yaz_sayi(aygit_adedi);
    seri::yaz(" aygit, ");
    seri::yaz_sayi(yollar);
    seri::yaz(" veri yolu\n");
    for (uint32_t i = 0; i < aygit_adedi; i++) listele(tablo[i]);
    if (fazla) {
        seri::yaz("  UYARI: tablo dolu, ");
        seri::yaz_sayi(fazla);
        seri::yaz(" aygit gormezden gelindi\n");
    }
}

void oz_sinama(const BootFramebuffer& ekran)
{
    if (!aygit_adedi) cokme::panik("pci: hic aygit yok (ana kopru bile)");

    const Aygit* fb_aygit = nullptr;
    uint8_t fb_bar = 0;
    for (uint32_t n = 0; n < aygit_adedi; n++) {
        const Aygit& a = tablo[n];
        const uint8_t vy = a.veri_yolu, ay = a.aygit, is = a.islev;
        const uint32_t k = oku32(vy, ay, is, OFS_KIMLIK);
        if (static_cast<uint16_t>(k) != a.satici || k >> 16 != a.kimlik) cokme::panik("pci: aygit kimligi degisti");
        if (static_cast<uint16_t>(oku32(vy, ay, is, OFS_KOMUT)) != a.komut) cokme::panik("pci: komut yazmaci geri konmadi");

        for (uint8_t i = 0; i < a.bar_adet; i++) {
            const Bar& b = a.bar[i];
            if (b.tur == BarTuru::Yok) continue;
            const uint32_t alt = oku32(vy, ay, is, OFS_BAR + i * 4);
            uint64_t okunan = alt & (b.tur == BarTuru::GirisCikis ? ~3u : ~0xFu);
            if (b.tur == BarTuru::Bellek64) okunan |= static_cast<uint64_t>(oku32(vy, ay, is, OFS_BAR + (i + 1) * 4)) << 32;
            if (okunan != b.taban) cokme::panik("pci: BAR geri konmadi");
            if (!b.boyut || b.boyut & (b.boyut - 1)) cokme::panik("pci: BAR boyutu 2'nin kuvveti degil");
            if (b.taban & (b.boyut - 1)) cokme::panik("pci: BAR boyutuna hizali degil");
            if (a.sinif == 0x03 && b.tur != BarTuru::GirisCikis && ekran.taban >= b.taban && ekran.taban - b.taban < b.boyut) {
                fb_aygit = &a;
                fb_bar = i;
            }
        }
    }

    seri::yaz("pci oz sinama: ");
    seri::yaz_sayi(aygit_adedi);
    seri::yaz(" aygit yeniden okundu, BAR'lar ve komutlar yerinde; ");
    if (fb_aygit) {
        seri::yaz("framebuffer ");
        konum_yaz(*fb_aygit);
        seri::yaz(" BAR");
        seri::yaz_sayi(fb_bar);
        seri::yaz(" icinde.\n");
    } else {
        // Gerçek donanımda olabilir (ör. köprünün arkasındaki eski kart); hata değil.
        seri::yaz("framebuffer hicbir ekran aygitinin BAR'inda degil (UYARI).\n");
    }
}

uint32_t adet() { return aygit_adedi; }
const Aygit& aygit(uint32_t i) { return tablo[i]; }

uint32_t oku32(const Aygit& a, uint8_t ofs) { return oku32(a.veri_yolu, a.aygit, a.islev, ofs); }
uint16_t oku16(const Aygit& a, uint8_t ofs) { return static_cast<uint16_t>(oku32(a, ofs) >> ((ofs & 2) * 8)); }
uint8_t oku8(const Aygit& a, uint8_t ofs) { return static_cast<uint8_t>(oku32(a, ofs) >> ((ofs & 3) * 8)); }
void yaz16(const Aygit& a, uint8_t ofs, uint16_t deger) { yaz16(a.veri_yolu, a.aygit, a.islev, ofs, deger); }

uint8_t yetenek_bul(const Aygit& a, uint8_t id, uint8_t onceki)
{
    constexpr uint16_t DURUM_YETENEK = 1 << 4;
    constexpr uint8_t OFS_DURUM = 0x06, OFS_YETENEK = 0x34;
    if (!onceki && !(oku16(a, OFS_DURUM) & DURUM_YETENEK)) return 0;
    uint8_t o = oku8(a, onceki ? onceki + 1 : OFS_YETENEK) & 0xFC;
    // 48: 256 baytlık alana sığan en çok girdi; bozuk aygıtta döngüye girmesin.
    for (int i = 0; o && i < 48; i++) {
        if (oku8(a, o) == id) return o;
        o = oku8(a, o + 1) & 0xFC;
    }
    return 0;
}

void efendi_ac(const Aygit& a)
{
    constexpr uint16_t KOMUT_EFENDI = 1 << 2;
    yaz16(a, OFS_KOMUT, oku16(a, OFS_KOMUT) | KOMUT_BELLEK | KOMUT_EFENDI);
}

volatile uint8_t* bar_esle(const Aygit& a, uint8_t i)
{
    if (i >= a.bar_adet) return nullptr;
    const Bar& b = a.bar[i];
    if (b.tur != BarTuru::Bellek32 && b.tur != BarTuru::Bellek64) return nullptr;
    const uint64_t alt = b.taban & ~0xFFFull, ust = (b.taban + b.boyut + 0xFFF) & ~0xFFFull;
    vmm::esle(vmm::HHDM_TABAN + alt, alt, ust - alt, vmm::YAZILIR | vmm::CALISTIRILAMAZ | vmm::ONBELLEKSIZ);
    return vmm::fiz<volatile uint8_t>(b.taban);
}

} // namespace pci
