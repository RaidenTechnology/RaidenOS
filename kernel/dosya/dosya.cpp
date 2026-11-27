#include "dosya.hpp"
#include "fat32.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../sirali_kilit.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/obek.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../surucu/rtc.hpp"
#include "../surucu/seri.hpp"
#include "../surucu/virtio_disk.hpp"

struct GomuluDosya {
    const char* yol;
    const uint8_t* bas;
    const uint8_t* son;
};
extern "C" const GomuluDosya gomulu_dosya_tablosu[], gomulu_prog_tablosu[];

namespace dosya {

namespace {

constexpr int DUGUM_AZAMI = 256;
constexpr uint64_t SAYFA = 4096, YEDEK_SAYFA = 32 * 1024 * 1024 / SAYFA;
struct Dugum {
    bool dolu, dizin, salt_okunur, yaziliyor;
    uint16_t okuyan;
    int16_t ust;
    uint8_t ad_boy;
    char ad[abi::AD_AZAMI];
    uint8_t* veri;
    uint64_t boy, kapasite, zaman;
};
Dugum tablo[DUGUM_AZAMI];
uint64_t toplam_kapasite;
bool ad_gecerli(const char* ad, uint64_t n)
{
    if (!n || n >= abi::AD_AZAMI) return false;
    if (ad[0] == '.' && (n == 1 || (n == 2 && ad[1] == '.'))) return false;
    for (uint64_t i = 0; i < n; i++) {
        const uint8_t k = static_cast<uint8_t>(ad[i]);
        if (k < 0x20 || k == 0x7F) return false;
    }
    return true;
}
int ara(int ust, const char* ad, uint64_t n)
{
    for (int i = 1; i < DUGUM_AZAMI; i++) {
        const Dugum& d = tablo[i];
        if (!d.dolu || d.ust != ust || d.ad_boy != n) continue;
        uint64_t j = 0;
        while (j < n && d.ad[j] == ad[j]) j++;
        if (j == n) return i;
    }
    return -1;
}

struct Cozum {
    int ust, dugum;
    const char* ad;
    uint64_t ad_boy;
};
long coz(const char* yol, uint64_t boy, Cozum& c)
{
    if (!boy || boy > abi::YOL_AZAMI || yol[0] != '/') return abi::HATA_DEGER;
    if (boy > 1 && yol[boy - 1] == '/') boy--;
    c = Cozum{-1, 0, nullptr, 0};
    for (uint64_t i = 1; i < boy;) {
        uint64_t j = i;
        while (j < boy && yol[j] != '/') j++;
        if (!ad_gecerli(yol + i, j - i)) return abi::HATA_DEGER;
        if (c.dugum < 0) return abi::HATA_YOK;
        if (!tablo[c.dugum].dizin) return abi::HATA_DIZIN_DEGIL;
        c.ust = c.dugum;
        c.ad = yol + i;
        c.ad_boy = j - i;
        c.dugum = ara(c.ust, c.ad, c.ad_boy);
        i = j + 1;
    }
    return 0;
}
int yeni_dugum(const Cozum& c, bool dizin, bool salt_okunur)
{
    for (int i = 1; i < DUGUM_AZAMI; i++) {
        Dugum& d = tablo[i];
        if (d.dolu) continue;
        d = Dugum{};
        d.dolu = true;
        d.dizin = dizin;
        d.salt_okunur = salt_okunur;
        d.ust = static_cast<int16_t>(c.ust);
        d.zaman = rtc::simdi();
        d.ad_boy = static_cast<uint8_t>(c.ad_boy);
        for (uint64_t j = 0; j < c.ad_boy; j++) d.ad[j] = c.ad[j];
        return i;
    }
    return -1;
}
void veriyi_birak(Dugum& d)
{
    obek::birak(d.veri);
    toplam_kapasite -= d.kapasite;
    d.veri = nullptr;
    d.boy = d.kapasite = 0;
}
void girdi_doldur(const Dugum& d, abi::DizinGirdisi& g)
{
    g = abi::DizinGirdisi{};
    g.boy = d.boy;
    g.dizin = d.dizin;
    g.salt_okunur = d.salt_okunur;
    g.zaman = d.zaman;
    for (int j = 0; j < d.ad_boy; j++) g.ad[j] = d.ad[j];
}
void tohum_ekle(const GomuluDosya& g)
{
    uint64_t boy = 0;
    while (g.yol[boy]) boy++;
    for (uint64_t i = 1; i <= boy; i++) {
        if (i < boy && g.yol[i] != '/') continue;
        Cozum c;
        if (coz(g.yol, i, c) < 0) cokme::panik("dosya: gomulu dosya yolu gecersiz");
        if (i == boy && c.dugum >= 0) cokme::panik("dosya: gomulu dosya iki kez");
        if (c.dugum >= 0) continue;
        const int d = yeni_dugum(c, i < boy, true);
        if (d < 0) cokme::panik("dosya: gomulu dosyalar tabloya sigmadi");
        if (i == boy) {
            tablo[d].veri = const_cast<uint8_t*>(g.bas);
            tablo[d].boy = static_cast<uint64_t>(g.son - g.bas);
        }
    }
}

constexpr int FAT_TABAN = DUGUM_AZAMI, FAT_DUGUM_AZAMI = 32;
struct FatDugum {
    bool dolu, yaziliyor;
    uint16_t okuyan;
    fat32::Girdi g;
};
FatDugum fat_tablo[FAT_DUGUM_AZAMI];
alignas(8) uint8_t birim_alan[fat32::BIRIM_BOY];
fat32::Birim* birim;
fat32::Aygit birim_aygit;
bool kirli;
kilit::Sirali birim_sirasi{"fat32"};
bool disk_oku(void*, uint64_t lba, uint8_t* t) { return virtio_disk::oku(lba, 1, t); }
bool disk_yaz(void*, uint64_t lba, const uint8_t* k) { return virtio_disk::yaz(lba, 1, k); }
long bosalt_gerekirse()
{
    if (!kirli) return 0;
    kirli = false;
    return virtio_disk::bosalt() ? 0 : abi::HATA_GC;
}
bool disk_yolu(const char* yol, uint64_t boy, const char*& alt, uint64_t& alt_boy)
{
    if (!birim || boy < 5 || boy > abi::YOL_AZAMI) return false;
    const char kok[] = "/disk";
    for (int i = 0; i < 5; i++)
        if (yol[i] != kok[i]) return false;
    if (boy > 5 && yol[5] != '/') return false;
    alt = yol + 5;
    alt_boy = boy - 5;
    if (alt_boy > 1 && alt[alt_boy - 1] == '/') alt_boy--;
    return true;
}
bool ayni_girdi(const fat32::Girdi& a, const fat32::Girdi& b) { return a.lba == b.lba && a.ofs == b.ofs; }
fat32::Girdi korunan;
bool korunan_var;
int fat_acik_bul(const fat32::Girdi& g)
{
    for (int i = 0; i < FAT_DUGUM_AZAMI; i++)
        if (fat_tablo[i].dolu && ayni_girdi(fat_tablo[i].g, g)) return i;
    return -1;
}
int fat_bos_bul()
{
    for (int i = 0; i < FAT_DUGUM_AZAMI; i++)
        if (!fat_tablo[i].dolu) return i;
    return -1;
}
long disk_ac(const char* alt, uint64_t n, uint64_t kip)
{
    kilit::SiraliBolge sira(birim_sirasi);
    (void)bosalt_gerekirse();
    fat32::Girdi g;
    long r = fat32::fat32_bul(birim, alt, n, &g);
    if (kip == abi::KIP_OKU) {
        if (r < 0) return r;
        if (g.dizin) return abi::HATA_DIZIN;
        cpu::KesmesizBolge bolge;
        int i = fat_acik_bul(g);
        if (i >= 0) {
            if (fat_tablo[i].yaziliyor) return abi::HATA_MESGUL;
            fat_tablo[i].okuyan++;
            return FAT_TABAN + i;
        }
        i = fat_bos_bul();
        if (i < 0) return abi::HATA_YER;
        fat_tablo[i] = FatDugum{true, false, 1, g};
        return FAT_TABAN + i;
    }
    const bool yeni = r == abi::HATA_YOK;
    if (yeni) {
        r = fat32::fat32_olustur(birim, alt, n, false, &g);
        if (r < 0) return r;
        kirli = true;
    } else {
        if (r < 0) return r;
        if (g.dizin) return abi::HATA_DIZIN;
        if (g.salt || birim_aygit.salt) return abi::HATA_IZIN;
    }
    int i;
    {
        cpu::KesmesizBolge bolge;
        if (fat_acik_bul(g) >= 0) return abi::HATA_MESGUL;
        i = fat_bos_bul();
        if (i < 0) return abi::HATA_YER;
        fat_tablo[i] = FatDugum{true, true, 0, g};
    }
    if (kip == abi::KIP_YAZ && !yeni) {
        r = fat32::fat32_kirp(birim, &fat_tablo[i].g);
        if (r < 0) {
            cpu::KesmesizBolge bolge;
            fat_tablo[i].dolu = false;
            return r;
        }
        kirli = true;
    }
    return FAT_TABAN + i;
}
void disk_kapat(int i, uint64_t kip)
{
    {
        cpu::KesmesizBolge bolge;
        FatDugum& d = fat_tablo[i];
        if (kip == abi::KIP_OKU) {
            if (--d.okuyan) return;
        } else {
            d.yaziliyor = false;
        }
        d.dolu = false;
    }
    if (kip != abi::KIP_OKU && cpu::kesmeler_acik()) {
        kilit::SiraliBolge sira(birim_sirasi);
        (void)bosalt_gerekirse();
    }
}
long disk_oku_dugum(int i, uint64_t konum, uint8_t* hedef, uint64_t boy)
{
    kilit::SiraliBolge sira(birim_sirasi);
    return fat32::fat32_oku(birim, &fat_tablo[i].g, konum, hedef, boy);
}
long disk_yaz_dugum(int i, const uint8_t* kaynak, uint64_t boy)
{
    kilit::SiraliBolge sira(birim_sirasi);
    kirli = true;
    return fat32::fat32_ekle(birim, &fat_tablo[i].g, kaynak, boy);
}
long disk_sil(const char* alt, uint64_t n)
{
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi g;
    if (const long r = fat32::fat32_bul(birim, alt, n, &g)) return r;
    {
        cpu::KesmesizBolge bolge;
        if (fat_acik_bul(g) >= 0) return abi::HATA_MESGUL;
    }
    if (const long r = fat32::fat32_sil(birim, alt, n)) return r;
    kirli = true;
    return bosalt_gerekirse();
}
long disk_adlandir(const char* alt, uint64_t n, const char* ad, uint64_t ad_boy)
{
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi g;
    if (const long r = fat32::fat32_bul(birim, alt, n, &g)) return r;
    {
        cpu::KesmesizBolge bolge;
        if (fat_acik_bul(g) >= 0) return abi::HATA_MESGUL;
    }
    if (const long r = fat32::fat32_adlandir(birim, alt, n, ad, ad_boy)) return r;
    kirli = true;
    return bosalt_gerekirse();
}
long disk_tasi(const char* alt, uint64_t n, const char* hedef, uint64_t hedef_n)
{
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi g;
    if (const long r = fat32::fat32_bul(birim, alt, n, &g)) return r;
    {
        cpu::KesmesizBolge bolge;
        if (fat_acik_bul(g) >= 0) return abi::HATA_MESGUL;
    }
    if (const long r = fat32::fat32_tasi(birim, alt, n, hedef, hedef_n)) return r;
    kirli = true;
    return bosalt_gerekirse();
}
long disk_dizin_olustur(const char* alt, uint64_t n)
{
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi g;
    if (const long r = fat32::fat32_olustur(birim, alt, n, true, &g)) return r;
    kirli = true;
    return bosalt_gerekirse();
}
void fat_girdi_doldur(const fat32::Girdi& k, abi::DizinGirdisi& g)
{
    g = abi::DizinGirdisi{};
    g.boy = k.boy;
    g.dizin = k.dizin;
    g.salt_okunur = k.salt || birim_aygit.salt;
    g.zaman = rtc::fattan(k.zaman);
    for (uint64_t j = 0; j < abi::AD_AZAMI; j++) g.ad[j] = k.ad[j];
}
long disk_bilgi(const char* alt, uint64_t n, abi::DizinGirdisi& g)
{
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi k;
    if (const long r = fat32::fat32_bul(birim, alt, n, &k)) return r;
    fat_girdi_doldur(k, g);
    return 0;
}
long disk_dizin_oku(const char* alt, uint64_t n, uint64_t s, abi::DizinGirdisi& g)
{
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi k;
    const long r = fat32::fat32_dizin_oku(birim, alt, n, s, &k);
    if (r == 1) fat_girdi_doldur(k, g);
    return r;
}

}

long ac(const char* yol, uint64_t boy, uint64_t kip)
{
    const char* alt;
    uint64_t alt_boy;
    if (disk_yolu(yol, boy, alt, alt_boy) && alt_boy > 1) return disk_ac(alt, alt_boy, kip);
    cpu::KesmesizBolge bolge;
    Cozum c;
    if (const long r = coz(yol, boy, c)) return r;
    if (kip == abi::KIP_OKU) {
        if (c.dugum < 0) return abi::HATA_YOK;
        Dugum& d = tablo[c.dugum];
        if (d.dizin) return abi::HATA_DIZIN;
        if (d.yaziliyor) return abi::HATA_MESGUL;
        d.okuyan++;
        return c.dugum;
    }
    if (c.dugum < 0) {
        if (tablo[c.ust].salt_okunur) return abi::HATA_IZIN;
        c.dugum = yeni_dugum(c, false, false);
        if (c.dugum < 0) return abi::HATA_YER;
    } else {
        Dugum& d = tablo[c.dugum];
        if (d.dizin) return abi::HATA_DIZIN;
        if (d.salt_okunur) return abi::HATA_IZIN;
        if (d.okuyan || d.yaziliyor) return abi::HATA_MESGUL;
        if (kip == abi::KIP_YAZ) {
            veriyi_birak(d);
            d.zaman = rtc::simdi();
        }
    }
    tablo[c.dugum].yaziliyor = true;
    return c.dugum;
}
void kapat(int dugum, uint64_t kip)
{
    if (dugum >= FAT_TABAN) return disk_kapat(dugum - FAT_TABAN, kip);
    cpu::KesmesizBolge bolge;
    if (kip == abi::KIP_OKU) tablo[dugum].okuyan--;
    else tablo[dugum].yaziliyor = false;
}
long uzunluk(int dugum)
{
    if (dugum >= FAT_TABAN) return static_cast<long>(fat_tablo[dugum - FAT_TABAN].g.boy);
    return static_cast<long>(tablo[dugum].boy);
}
long oku(int dugum, uint64_t konum, uint8_t* hedef, uint64_t boy)
{
    if (dugum >= FAT_TABAN) return disk_oku_dugum(dugum - FAT_TABAN, konum, hedef, boy);
    const Dugum& d = tablo[dugum];
    if (konum >= d.boy) return 0;
    const uint64_t kac = d.boy - konum < boy ? d.boy - konum : boy;
    for (uint64_t i = 0; i < kac; i++) hedef[i] = d.veri[konum + i];
    return static_cast<long>(kac);
}
long yaz(int dugum, const uint8_t* kaynak, uint64_t boy)
{
    if (dugum >= FAT_TABAN) return disk_yaz_dugum(dugum - FAT_TABAN, kaynak, boy);
    Dugum& d = tablo[dugum];
    if (boy > DOSYA_AZAMI - d.boy) return abi::HATA_YER;
    const uint64_t gereken = d.boy + boy;
    if (gereken > d.kapasite) {
        uint64_t yeni = d.kapasite < 256 ? 256 : d.kapasite * 2;
        if (yeni < gereken) yeni = gereken;
        if (yeni > DOSYA_AZAMI) yeni = DOSYA_AZAMI;
        {
            cpu::KesmesizBolge bolge;
            const uint64_t artis = yeni - d.kapasite, bos = pmm::bos_sayfa();
            if (artis > TOPLAM_AZAMI - toplam_kapasite) return abi::HATA_YER;
            if (bos < YEDEK_SAYFA || bos - YEDEK_SAYFA < yeni / SAYFA + 1) return abi::HATA_YER;
            toplam_kapasite += artis;
        }
        auto* v = static_cast<uint8_t*>(obek::ayir(yeni));
        if (!v) {
            cpu::KesmesizBolge bolge;
            toplam_kapasite -= yeni - d.kapasite;
            return abi::HATA_YER;
        }
        for (uint64_t i = 0; i < d.boy; i++) v[i] = d.veri[i];
        obek::birak(d.veri);
        d.veri = v;
        d.kapasite = yeni;
    }
    for (uint64_t i = 0; i < boy; i++) d.veri[d.boy + i] = kaynak[i];
    d.boy = gereken;
    d.zaman = rtc::simdi();
    return static_cast<long>(boy);
}
long sil(const char* yol, uint64_t boy)
{
    const char* alt;
    uint64_t alt_boy;
    if (disk_yolu(yol, boy, alt, alt_boy) && alt_boy > 1) return disk_sil(alt, alt_boy);
    cpu::KesmesizBolge bolge;
    Cozum c;
    if (const long r = coz(yol, boy, c)) return r;
    if (c.dugum < 0) return abi::HATA_YOK;
    if (!c.dugum) return abi::HATA_IZIN;
    Dugum& d = tablo[c.dugum];
    if (d.salt_okunur) return abi::HATA_IZIN;
    if (d.okuyan || d.yaziliyor) return abi::HATA_MESGUL;
    if (d.dizin) {
        for (const Dugum& a : tablo)
            if (a.dolu && a.ust == c.dugum) return abi::HATA_DOLU;
    }
    veriyi_birak(d);
    d.dolu = false;
    return 0;
}
long adlandir(const char* yol, uint64_t boy, const char* ad, uint64_t ad_boy)
{
    if (!ad_gecerli(ad, ad_boy)) return abi::HATA_DEGER;
    for (uint64_t i = 0; i < ad_boy; i++)
        if (ad[i] == '/') return abi::HATA_DEGER;
    const char* alt;
    uint64_t alt_boy;
    if (disk_yolu(yol, boy, alt, alt_boy)) return alt_boy > 1 ? disk_adlandir(alt, alt_boy, ad, ad_boy) : abi::HATA_IZIN;
    cpu::KesmesizBolge bolge;
    Cozum c;
    if (const long r = coz(yol, boy, c)) return r;
    if (c.dugum < 0) return abi::HATA_YOK;
    if (c.ust <= 0) return abi::HATA_IZIN;
    Dugum& d = tablo[c.dugum];
    if (d.salt_okunur) return abi::HATA_IZIN;
    if (d.okuyan || d.yaziliyor) return abi::HATA_MESGUL;
    const int v = ara(c.ust, ad, ad_boy);
    if (v >= 0 && v != c.dugum) return abi::HATA_VAR;
    d.ad_boy = static_cast<uint8_t>(ad_boy);
    for (uint64_t i = 0; i < abi::AD_AZAMI; i++) d.ad[i] = i < ad_boy ? ad[i] : 0;
    return 0;
}
long tasi(const char* yol, uint64_t boy, const char* hedef, uint64_t hedef_boy)
{
    const char *alt, *h_alt;
    uint64_t alt_boy, h_boy;
    const bool disk = disk_yolu(yol, boy, alt, alt_boy), h_disk = disk_yolu(hedef, hedef_boy, h_alt, h_boy);
    if (disk && alt_boy <= 1) return abi::HATA_IZIN;
    if (disk != h_disk) return abi::HATA_AYGIT;
    if (disk) return h_boy > 1 ? disk_tasi(alt, alt_boy, h_alt, h_boy) : abi::HATA_VAR;
    cpu::KesmesizBolge bolge;
    Cozum c, h;
    if (const long r = coz(yol, boy, c)) return r;
    if (c.dugum < 0) return abi::HATA_YOK;
    if (c.ust <= 0) return abi::HATA_IZIN;
    if (const long r = coz(hedef, hedef_boy, h)) return r;
    if (h.ust < 0 || (h.dugum >= 0 && h.dugum != c.dugum)) return abi::HATA_VAR;
    if (!h.ust) return abi::HATA_IZIN;
    Dugum& d = tablo[c.dugum];
    if (d.salt_okunur || tablo[h.ust].salt_okunur) return abi::HATA_IZIN;
    if (d.okuyan || d.yaziliyor) return abi::HATA_MESGUL;
    for (int u = h.ust; u > 0; u = tablo[u].ust)
        if (u == c.dugum) return abi::HATA_DEGER;
    d.ust = static_cast<int16_t>(h.ust);
    d.ad_boy = static_cast<uint8_t>(h.ad_boy);
    for (uint64_t i = 0; i < abi::AD_AZAMI; i++) d.ad[i] = i < h.ad_boy ? h.ad[i] : 0;
    return 0;
}
long dizin_olustur(const char* yol, uint64_t boy)
{
    const char* alt;
    uint64_t alt_boy;
    if (disk_yolu(yol, boy, alt, alt_boy) && alt_boy > 1) return disk_dizin_olustur(alt, alt_boy);
    cpu::KesmesizBolge bolge;
    Cozum c;
    if (const long r = coz(yol, boy, c)) return r;
    if (c.dugum >= 0) return abi::HATA_VAR;
    if (tablo[c.ust].salt_okunur) return abi::HATA_IZIN;
    return yeni_dugum(c, true, false) < 0 ? abi::HATA_YER : 0;
}
long bilgi(const char* yol, uint64_t boy, abi::DizinGirdisi& g)
{
    const char* alt;
    uint64_t alt_boy;
    if (disk_yolu(yol, boy, alt, alt_boy) && alt_boy > 1) return disk_bilgi(alt, alt_boy, g);
    cpu::KesmesizBolge bolge;
    Cozum c;
    if (const long r = coz(yol, boy, c)) return r;
    if (c.dugum < 0) return abi::HATA_YOK;
    girdi_doldur(tablo[c.dugum], g);
    return 0;
}
long dizin_oku(const char* yol, uint64_t boy, uint64_t sira, abi::DizinGirdisi& g)
{
    const char* alt;
    uint64_t alt_boy;
    if (disk_yolu(yol, boy, alt, alt_boy)) return disk_dizin_oku(alt_boy ? alt : "/", alt_boy ? alt_boy : 1, sira, g);
    cpu::KesmesizBolge bolge;
    Cozum c;
    if (const long r = coz(yol, boy, c)) return r;
    if (c.dugum < 0) return abi::HATA_YOK;
    if (!tablo[c.dugum].dizin) return abi::HATA_DIZIN_DEGIL;
    for (int i = 1; i < DUGUM_AZAMI; i++) {
        if (!tablo[i].dolu || tablo[i].ust != c.dugum) continue;
        if (!sira--) {
            girdi_doldur(tablo[i], g);
            return 1;
        }
    }
    return 0;
}
void kur()
{
    tablo[0].dolu = true;
    tablo[0].dizin = true;
    tablo[0].ust = -1;
    for (const GomuluDosya* g = gomulu_dosya_tablosu; g->yol; g++) tohum_ekle(*g);
    for (const GomuluDosya* g = gomulu_prog_tablosu; g->yol; g++) tohum_ekle(*g);
    if (dizin_olustur("/veri", 5) < 0) cokme::panik("dosya: /veri olusturulamadi");
}
void disk_bagla()
{
    if (!virtio_disk::var_mi()) return;
    birim_aygit = fat32::Aygit{nullptr, disk_oku, disk_yaz, virtio_disk::sektor_sayisi(), virtio_disk::salt_okunur()};
    auto* b = reinterpret_cast<fat32::Birim*>(birim_alan);
    if (fat32::fat32_bagla(b, &birim_aygit) != 0) {
        seri::yaz("Disk      : FAT32 degil, /disk baglanmadi\n");
        return;
    }
    {
        cpu::KesmesizBolge bolge;
        Cozum c;
        if (coz("/disk", 5, c) < 0 || c.dugum >= 0) cokme::panik("dosya: /disk baglama noktasi kullanimda");
        if (yeni_dugum(c, true, true) < 0) cokme::panik("dosya: /disk icin dugum yok");
    }
    birim = b;
    seri::yaz(birim_aygit.salt ? "Disk      : FAT32, /disk baglandi (salt okunur)\n" : "Disk      : FAT32, /disk baglandi\n");
}
bool denetim_koru(const char* yol, uint64_t boy)
{
    const char* alt;
    uint64_t n;
    if (!disk_yolu(yol, boy, alt, n)) return false;
    kilit::SiraliBolge sira(birim_sirasi);
    if (fat32::fat32_bul(birim, alt, n, &korunan) != 0) return false;
    korunan_var = true;
    return true;
}
bool denetim_kaydi_mi(const char* yol, uint64_t boy)
{
    const char* alt;
    uint64_t n;
    if (!korunan_var || !disk_yolu(yol, boy, alt, n)) return false;
    kilit::SiraliBolge sira(birim_sirasi);
    fat32::Girdi g;
    return fat32::fat32_bul(birim, alt, n, &g) == 0 && ayni_girdi(g, korunan);
}
void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        if (!iyi) {
            seri::yaz("dosya oz sinama: ");
            seri::yaz(neden);
            seri::yaz('\n');
            cokme::panik("dosya oz sinama basarisiz");
        }
        durum++;
    };
    const auto metin = [](const char* m) {
        uint64_t n = 0;
        while (m[n]) n++;
        return n;
    };
    const auto ac_m = [&metin](const char* y, uint64_t k) { return ac(y, metin(y), k); };
    const auto sil_m = [&metin](const char* y) { return sil(y, metin(y)); };
    const auto dizin_m = [&metin](const char* y) { return dizin_olustur(y, metin(y)); };
    const uint64_t sayfa_bas = obek::eslenen_sayfa(), kapasite_bas = toplam_kapasite;
    const char* const bozuk[] = {"", "veri", "/veri/../veri", "/veri/.", "/veri//a", "/ve\x01ri", "/veri/\x7F"};
    for (const char* y : bozuk) sina(ac_m(y, abi::KIP_OKU) == abi::HATA_DEGER, "bozuk yol kabul edildi");
    char uzun[abi::AD_AZAMI + 8];
    uzun[0] = '/';
    for (uint64_t i = 1; i < sizeof uzun; i++) uzun[i] = 'a';
    sina(ac(uzun, sizeof uzun, abi::KIP_YAZ) == abi::HATA_DEGER, "uzun ad kabul edildi");
    sina(ac("/\0a", 3, abi::KIP_OKU) == abi::HATA_DEGER, "NUL iceren yol kabul edildi");
    sina(ac_m("/yok", abi::KIP_OKU) == abi::HATA_YOK, "olmayan dosya acildi");
    sina(ac_m("/yok/a", abi::KIP_YAZ) == abi::HATA_YOK, "ustu olmayan dosya olustu");
    sina(ac_m("/veri", abi::KIP_OKU) == abi::HATA_DIZIN, "dizin dosya gibi acildi");
    sina(ac_m("/", abi::KIP_YAZ) == abi::HATA_DIZIN, "kok yazilmak icin acildi");
    sina(sil_m("/") == abi::HATA_IZIN, "kok silindi");
    const long d = ac_m("/veri/oz", abi::KIP_YAZ);
    sina(d > 0, "dosya olusmadi");
    sina(ac_m("/veri/oz/a", abi::KIP_YAZ) == abi::HATA_DIZIN_DEGIL, "dosya dizin gibi kullanildi");
    sina(ac_m("/veri/oz", abi::KIP_OKU) == abi::HATA_MESGUL, "yazilan dosya okundu");
    sina(ac_m("/veri/oz", abi::KIP_YAZ) == abi::HATA_MESGUL, "iki yazan");
    sina(sil_m("/veri/oz") == abi::HATA_MESGUL, "acik dosya silindi");
    static uint8_t veri[70000], geri[70000];
    for (uint64_t i = 0; i < sizeof veri; i++) veri[i] = static_cast<uint8_t>(i * 7 + (i >> 8));
    for (uint64_t i = 0; i < sizeof veri; i += 5000) sina(yaz(static_cast<int>(d), veri + i, 5000) == 5000, "yazilamadi");
    kapat(static_cast<int>(d), abi::KIP_YAZ);
    const long o = ac_m("/veri/oz", abi::KIP_OKU);
    sina(o == d && uzunluk(static_cast<int>(o)) == sizeof veri, "boy yanlis");
    const long o2 = ac_m("/veri/oz", abi::KIP_OKU);
    sina(o2 == d, "ikinci okuyan alinmadi");
    sina(ac_m("/veri/oz", abi::KIP_EKLE) == abi::HATA_MESGUL, "okunan dosya yazildi");
    sina(oku(static_cast<int>(o), 0, geri, sizeof geri) == sizeof geri, "okunamadi");
    bool ayni = true;
    for (uint64_t i = 0; i < sizeof veri; i++) ayni = ayni && veri[i] == geri[i];
    sina(ayni, "okunan yazilanla ayni degil");
    sina(oku(static_cast<int>(o), sizeof veri, geri, 1) == 0, "sondan sonra veri dondu");
    kapat(static_cast<int>(o), abi::KIP_OKU);
    kapat(static_cast<int>(o2), abi::KIP_OKU);
    const long e = ac_m("/veri/oz", abi::KIP_EKLE);
    sina(e == d && yaz(static_cast<int>(e), veri, 1) == 1 && uzunluk(static_cast<int>(e)) == sizeof veri + 1, "ekleme yanlis");
    kapat(static_cast<int>(e), abi::KIP_YAZ);
    const long k = ac_m("/veri/oz", abi::KIP_YAZ);
    sina(k == d && uzunluk(static_cast<int>(k)) == 0, "kirpma yanlis");
    sina(yaz(static_cast<int>(k), veri, 1000) == 1000, "yazilamadi");
    kapat(static_cast<int>(k), abi::KIP_YAZ);
    sina(dizin_m("/veri/d") == 0, "dizin olusmadi");
    sina(dizin_m("/veri/d") == abi::HATA_VAR, "ayni dizin iki kez");
    sina(dizin_m("/veri/oz/d") == abi::HATA_DIZIN_DEGIL, "dosya altinda dizin");
    const long a = ac_m("/veri/d/a", abi::KIP_YAZ);
    sina(a > 0, "dizinde dosya olusmadi");
    kapat(static_cast<int>(a), abi::KIP_YAZ);
    sina(sil_m("/veri/d") == abi::HATA_DOLU, "dolu dizin silindi");
    abi::DizinGirdisi g;
    sina(dizin_oku("/veri/d/", metin("/veri/d/"), 0, g) == 1 && g.ad[0] == 'a' && !g.ad[1], "liste yanlis");
    sina(dizin_oku("/veri/d", metin("/veri/d"), 1, g) == 0, "liste bitmedi");
    sina(dizin_oku("/veri/oz", metin("/veri/oz"), 0, g) == abi::HATA_DIZIN_DEGIL, "dosya listelendi");
    const auto adlandir_m = [&metin](const char* y, const char* ad) { return adlandir(y, metin(y), ad, metin(ad)); };
    sina(adlandir_m("/veri/d/a", "") == abi::HATA_DEGER && adlandir_m("/veri/d/a", "..") == abi::HATA_DEGER && adlandir_m("/veri/d/a", "x/y") == abi::HATA_DEGER, "bozuk ad kabul edildi");
    sina(adlandir_m("/veri/d/yok", "b") == abi::HATA_YOK && adlandir_m("/veri", "v") == abi::HATA_IZIN && adlandir_m("/", "v") == abi::HATA_IZIN, "adlandirma siniri yanlis");
    sina(adlandir_m("/veri/d/a", "oz") == 0 && adlandir_m("/veri/d", "oz") == abi::HATA_VAR, "adlandirma yanlis");
    sina(ac_m("/veri/d/a", abi::KIP_OKU) == abi::HATA_YOK && dizin_oku("/veri/d", metin("/veri/d"), 0, g) == 1 && g.ad[0] == 'o' && g.ad[1] == 'z' && !g.ad[2], "eski ad kaldi");
    const long ad_o = ac_m("/veri/d/oz", abi::KIP_OKU);
    sina(ad_o > 0 && adlandir_m("/veri/d/oz", "b") == abi::HATA_MESGUL, "acik dosya adlandirildi");
    kapat(static_cast<int>(ad_o), abi::KIP_OKU);
    sina(adlandir_m("/veri/d/oz", "oz") == 0 && adlandir_m("/veri/d/oz", "a") == 0 && adlandir_m("/betik/sayilar.rai", "s") == abi::HATA_IZIN, "adlandirma yanlis");
    const auto tasi_m = [&metin](const char* y, const char* h) { return tasi(y, metin(y), h, metin(h)); };
    sina(tasi_m("/veri/d/a", "/veri/a") == 0 && ac_m("/veri/d/a", abi::KIP_OKU) == abi::HATA_YOK && dizin_oku("/veri/d", metin("/veri/d"), 0, g) == 0, "tasima yanlis");
    sina(tasi_m("/veri/a", "/veri/oz") == abi::HATA_VAR && tasi_m("/veri/a", "/") == abi::HATA_VAR && tasi_m("/veri/a", "/a") == abi::HATA_IZIN && tasi_m("/veri", "/veri/d/v") == abi::HATA_IZIN && tasi_m("/yok/a", "/veri/b") == abi::HATA_YOK, "tasima siniri yanlis");
    sina(tasi_m("/veri/a", "/yok/a") == abi::HATA_YOK && tasi_m("/veri/a", "/veri/oz/a") == abi::HATA_DIZIN_DEGIL && tasi_m("/veri/a", "/betik/a") == abi::HATA_IZIN && tasi_m("/betik/sayilar.rai", "/veri/s") == abi::HATA_IZIN && tasi_m("/veri/a", "/veri/x/../a") == abi::HATA_DEGER, "tasima hedefi yanlis");
    sina(dizin_m("/veri/d/e") == 0 && tasi_m("/veri/d", "/veri/d/e/d") == abi::HATA_DEGER && tasi_m("/veri/d", "/veri/d/d") == abi::HATA_DEGER, "dizin kendi altina tasindi");
    const long t_o = ac_m("/veri/oz", abi::KIP_OKU);
    sina(t_o > 0 && tasi_m("/veri/oz", "/veri/d/e/oz") == abi::HATA_MESGUL, "acik dosya tasindi");
    kapat(static_cast<int>(t_o), abi::KIP_OKU);
    sina(tasi_m("/veri/oz", "/veri/d/e/oz") == 0 && tasi_m("/veri/d", "/veri/a2") == 0 && tasi_m("/veri/a2", "/veri/a2") == 0, "dizin tasinamadi");
    const long t_b = ac_m("/veri/a2/e/oz", abi::KIP_OKU);
    sina(t_b == t_o && uzunluk(static_cast<int>(t_b)) == 1000, "tasinan dizindeki dosya kayboldu");
    kapat(static_cast<int>(t_b), abi::KIP_OKU);
    sina(tasi_m("/veri/a2/e/oz", "/veri/oz") == 0 && tasi_m("/veri/a2", "/veri/d") == 0 && tasi_m("/veri/a", "/veri/d/a") == 0 && sil_m("/veri/d/e") == 0, "geri tasinamadi");
    sina(sil_m("/veri/d/a") == 0 && sil_m("/veri/d") == 0 && sil_m("/veri/oz") == 0, "silinemedi");
    sina(sil_m("/veri/oz") == abi::HATA_YOK, "iki kez silindi");
    int gomulu = 0;
    const GomuluDosya* const tablolar[] = {gomulu_dosya_tablosu, gomulu_prog_tablosu};
    for (const GomuluDosya* tablo_bas : tablolar) {
        for (const GomuluDosya* t = tablo_bas; t->yol; t++, gomulu++) {
            sina(ac_m(t->yol, abi::KIP_YAZ) == abi::HATA_IZIN, "gomulu dosya yazilmak icin acildi");
            sina(sil_m(t->yol) == abi::HATA_IZIN, "gomulu dosya silindi");
            const long b = ac_m(t->yol, abi::KIP_OKU);
            sina(b > 0 && uzunluk(static_cast<int>(b)) == t->son - t->bas, "gomulu dosya boyu yanlis");
            kapat(static_cast<int>(b), abi::KIP_OKU);
        }
    }
    sina(ac_m("/betik/yeni", abi::KIP_YAZ) == abi::HATA_IZIN && dizin_m("/betik/yeni") == abi::HATA_IZIN, "salt okunur dizine yazildi");
    if (obek::eslenen_sayfa() != sayfa_bas || toplam_kapasite != kapasite_bas) cokme::panik("dosya oz sinama: bellek geri donmedi");
    seri::yaz("dosya oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" durum dogru; ");
    seri::yaz_sayi(static_cast<uint64_t>(gomulu));
    seri::yaz(" gomulu dosya salt okunur; bellek geri dondu.\n");
}

}
