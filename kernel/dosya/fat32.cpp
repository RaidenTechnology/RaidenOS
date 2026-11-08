#include "fat32.hpp"
#include "../bellek/obek.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

extern "C" [[noreturn]] void fat32_panik(const char*, size_t)
{
    cokme::panik("fat32: rust panigi (ayristirici hatasi)");
}

namespace fat32 {

void boylari_denetle()
{
    if (fat32_birim_boy() > BIRIM_BOY || fat32_girdi_boy() != sizeof(Girdi)) cokme::panik("fat32: C++/Rust yapi boylari uyusmuyor");
}

namespace {

constexpr uint64_t SAYFA = 4096, SEKTOR_SAYFA = SAYFA / SEKTOR;
constexpr uint64_t DISK_SEKTOR = 34 * 1024 * 1024 / SEKTOR;     // FAT32 için en küçük boylardan
constexpr uint64_t SAYFA_ADET = DISK_SEKTOR / SEKTOR_SAYFA;
constexpr int KATMAN_AZAMI = 128;

// Ana görüntü seyrek RAM'de; deneme başına yazılanlar katmanda kalır, görüntü bozulmaz.
struct Disk {
    uint8_t* sayfa[SAYFA_ADET];
    bool katman_acik;
    int katman_adet;
    uint32_t katman_lba[KATMAN_AZAMI];
    uint8_t katman[KATMAN_AZAMI][SEKTOR];
    int64_t yaz_kalan, oku_kalan;       // negatif: sınırsız; 0'a inince aygıt hata verir
    bool kesinti;                       // yaz_kalan bitince yazmalar sessizce kaybolur (güç kesildi)
    uint64_t sinir_disi;
};

Disk disk;

const uint8_t* katman_bul(uint64_t lba)
{
    for (int i = 0; i < disk.katman_adet; i++)
        if (disk.katman_lba[i] == lba) return disk.katman[i];
    return nullptr;
}

bool d_oku(void*, uint64_t lba, uint8_t* t)
{
    if (lba >= DISK_SEKTOR) {
        disk.sinir_disi++;
        return false;
    }
    if (disk.oku_kalan == 0) return false;
    if (disk.oku_kalan > 0) disk.oku_kalan--;
    const uint8_t* k = katman_bul(lba);
    uint8_t* s = disk.sayfa[lba / SEKTOR_SAYFA];
    if (!k && s) k = s + lba % SEKTOR_SAYFA * SEKTOR;
    for (uint64_t i = 0; i < SEKTOR; i++) t[i] = k ? k[i] : 0;
    return true;
}

// Katman açıkken ana görüntüye dokunmaz; katman dolarsa aygıt hatası.
bool ham_yaz(uint64_t lba, const uint8_t* k)
{
    if (disk.katman_acik) {
        uint8_t* h = const_cast<uint8_t*>(katman_bul(lba));
        if (!h) {
            if (disk.katman_adet == KATMAN_AZAMI) return false;
            disk.katman_lba[disk.katman_adet] = static_cast<uint32_t>(lba);
            h = disk.katman[disk.katman_adet++];
        }
        for (uint64_t i = 0; i < SEKTOR; i++) h[i] = k[i];
        return true;
    }
    uint8_t*& s = disk.sayfa[lba / SEKTOR_SAYFA];
    if (!s) {
        bool bos = true;
        for (uint64_t i = 0; i < SEKTOR && bos; i++) bos = !k[i];
        if (bos) return true;
        s = static_cast<uint8_t*>(obek::ayir(SAYFA));
        if (!s) cokme::panik("fat32 oz sinama: bellek yok");
        for (uint64_t i = 0; i < SAYFA; i++) s[i] = 0;
    }
    uint8_t* h = s + lba % SEKTOR_SAYFA * SEKTOR;
    for (uint64_t i = 0; i < SEKTOR; i++) h[i] = k[i];
    return true;
}

bool d_yaz(void*, uint64_t lba, const uint8_t* k)
{
    if (lba >= DISK_SEKTOR) {
        disk.sinir_disi++;
        return false;
    }
    if (disk.yaz_kalan == 0) return disk.kesinti;
    if (disk.yaz_kalan > 0) disk.yaz_kalan--;
    return ham_yaz(lba, k);
}

const Aygit aygit{nullptr, d_oku, d_yaz, DISK_SEKTOR, false};

alignas(8) uint8_t birim_alan[BIRIM_BOY];
Birim* const birim = reinterpret_cast<Birim*>(birim_alan);

void sina(bool iyi, const char* neden)
{
    if (iyi) return;
    seri::yaz("fat32 oz sinama: ");
    seri::yaz(neden);
    seri::yaz('\n');
    cokme::panik("fat32 oz sinama basarisiz");
}

uint64_t m(const char* s)
{
    uint64_t n = 0;
    while (s[n]) n++;
    return n;
}

int bagla()
{
    for (auto& b : birim_alan) b = 0;
    return fat32_bagla(birim, &aygit);
}

int bul(const char* y, Girdi& g) { return fat32_bul(birim, y, m(y), &g); }
int olustur(const char* y, bool d, Girdi& g) { return fat32_olustur(birim, y, m(y), d, &g); }
int sil(const char* y) { return fat32_sil(birim, y, m(y)); }

bool ayni_ad(const Girdi& g, const char* ad)
{
    uint64_t i = 0;
    for (; ad[i]; i++)
        if (g.ad[i] != ad[i]) return false;
    return !g.ad[i];
}

uint8_t desen(uint64_t i) { return static_cast<uint8_t>(i * 13 + (i >> 8) + 0x21); }

// Yazmaya hazır bir tampon: 70000 bayt, üç bölgenin (FAT, veri) kümelerini aşar.
uint8_t tampon[70000], geri[70000];

// FAT'ı doğrudan görüntüden sayar: sürücünün kendi sayacına güvenilmez.
struct FatDurum {
    uint32_t bos;
    bool kopyalar_ayni;
};

FatDurum fat_say()
{
    uint8_t bpb[SEKTOR], a[SEKTOR], b[SEKTOR];
    sina(d_oku(nullptr, 0, bpb), "bpb okunamadi");
    const uint32_t ayrilmis = bpb[14] | bpb[15] << 8;
    const uint32_t fat_boy = bpb[36] | bpb[37] << 8 | bpb[38] << 16 | static_cast<uint32_t>(bpb[39]) << 24;
    const uint32_t sek_kume = bpb[13];
    const uint64_t kumeler = (DISK_SEKTOR - ayrilmis - 2ull * fat_boy) / sek_kume;
    FatDurum d{0, true};
    for (uint32_t s = 0; s < fat_boy; s++) {
        sina(d_oku(nullptr, ayrilmis + s, a) && d_oku(nullptr, ayrilmis + fat_boy + s, b), "fat okunamadi");
        for (uint32_t i = 0; i < SEKTOR; i++) d.kopyalar_ayni = d.kopyalar_ayni && a[i] == b[i];
        for (uint32_t i = 0; i < SEKTOR; i += 4) {
            const uint64_t k = s * 128ull + i / 4;
            if (k < 2 || k >= kumeler + 2) continue;
            const uint32_t v = (a[i] | a[i + 1] << 8 | a[i + 2] << 16 | static_cast<uint32_t>(a[i + 3]) << 24) & 0x0FFFFFFF;
            if (!v) d.bos++;
        }
    }
    return d;
}

void temel_sinama()
{
    Girdi g, h;
    sina(fat32_bicimle(&aygit, 1) == 0, "bicimlenemedi");
    sina(bagla() == 0, "bicimlenen birim baglanmadi");
    sina(fat32_dizin_oku(birim, "/", 1, 0, &g) == 0, "bos kok listesi");
    const FatDurum bas = fat_say();
    sina(bas.kopyalar_ayni, "fat kopyalari farkli");

    // Yollar.
    sina(bul("/yok", g) == abi::HATA_YOK, "olmayan dosya bulundu");
    sina(bul("/a/../b", g) == abi::HATA_DEGER && bul("/a//b", g) == abi::HATA_DEGER && bul("/.", g) == abi::HATA_DEGER, "bozuk yol kabul edildi");
    sina(olustur("/yok/a", false, g) == abi::HATA_YOK, "ustu olmayan dosya");
    char uzun[abi::AD_AZAMI + 2];
    uzun[0] = '/';
    for (uint64_t i = 1; i <= abi::AD_AZAMI; i++) uzun[i] = 'a';
    uzun[abi::AD_AZAMI + 1] = 0;
    sina(olustur(uzun, false, g) == abi::HATA_DEGER, "uzun ad kabul edildi");
    sina(bul("/", g) == 0 && g.dizin, "kok bulunamadi");

    // Küme sınırlarını aşan yazma, parça parça.
    for (uint64_t i = 0; i < sizeof tampon; i++) tampon[i] = desen(i);
    sina(olustur("/oz.dat", false, g) == 0 && g.boy == 0, "dosya olusmadi");
    sina(olustur("/oz.dat", false, h) == abi::HATA_VAR, "ayni dosya iki kez");
    for (uint64_t i = 0, p = 1; i < sizeof tampon; p = p % 1777 + 311) {
        const uint64_t n = sizeof tampon - i < p ? sizeof tampon - i : p;
        sina(fat32_ekle(birim, &g, tampon + i, n) == static_cast<int64_t>(n), "yazilamadi");
        i += n;
    }

    // Yeniden bağlanınca: hiçbir şey bellekte kalmamış olmalı.
    sina(bagla() == 0, "ikinci baglama");
    sina(bul("/oz.dat", g) == 0 && g.boy == sizeof tampon && !g.dizin, "boy kalici degil");
    sina(bul("/OZ.DAT", h) == 0 && h.lba == g.lba, "buyuk/kucuk harf duyarsiz degil");
    sina(fat32_oku(birim, &g, 0, geri, sizeof geri) == sizeof geri, "okunamadi");
    bool ayni = true;
    for (uint64_t i = 0; i < sizeof tampon; i++) ayni = ayni && geri[i] == tampon[i];
    sina(ayni, "okunan yazilanla ayni degil");
    // Rastgele konumdan okuma, imleç geri sarılmalı.
    uint8_t kucuk[3];
    sina(fat32_oku(birim, &g, 60000, kucuk, 3) == 3 && kucuk[0] == desen(60000) && kucuk[2] == desen(60002), "ileri konum");
    sina(fat32_oku(birim, &g, 511, kucuk, 3) == 3 && kucuk[0] == desen(511) && kucuk[1] == desen(512), "geri konum");
    sina(fat32_oku(birim, &g, sizeof tampon - 1, kucuk, 3) == 1, "sondan tasti");
    sina(fat32_oku(birim, &g, sizeof tampon, kucuk, 3) == 0, "sondan sonra veri");

    // Uzun, Türkçe ad; listede aynen geri gelmeli.
    const char* const tr = "/Çok Uzun İsimli Dosya ğüşöç.metin";
    sina(olustur(tr, false, g) == 0, "turkce ad olusmadi");
    sina(fat32_ekle(birim, &g, tampon, 10) == 10, "turkce dosyaya yazilamadi");
    sina(bagla() == 0 && bul(tr, g) == 0 && g.boy == 10 && ayni_ad(g, tr + 1), "turkce ad geri gelmedi");

    // Dizinler.
    sina(olustur("/d", true, g) == 0 && g.dizin, "dizin olusmadi");
    sina(olustur("/d/e", true, g) == 0, "alt dizin olusmadi");
    sina(olustur("/d/e/f", false, g) == 0, "alt dizinde dosya olusmadi");
    sina(fat32_ekle(birim, &g, tampon, 600) == 600, "alt dizine yazilamadi");
    sina(olustur("/oz.dat/x", false, h) == abi::HATA_DIZIN_DEGIL, "dosya dizin gibi kullanildi");
    sina(sil("/d/e") == abi::HATA_DOLU && sil("/d") == abi::HATA_DOLU, "dolu dizin silindi");
    sina(fat32_dizin_oku(birim, "/d/e", 4, 0, &h) == 1 && ayni_ad(h, "f") && h.boy == 600, "alt dizin listesi");
    sina(fat32_dizin_oku(birim, "/d/e", 4, 1, &h) == 0, "liste bitmedi");
    sina(fat32_dizin_oku(birim, "/oz.dat", 7, 0, &h) == abi::HATA_DIZIN_DEGIL, "dosya listelendi");
    sina(sil("/yok") == abi::HATA_YOK && sil("/") == abi::HATA_IZIN, "yanlis silme");

    // Kırpma ve silme: alan tam geri dönmeli.
    sina(bul("/oz.dat", g) == 0 && fat32_kirp(birim, &g) == 0, "kirpilamadi");
    sina(bagla() == 0 && bul("/oz.dat", g) == 0 && g.boy == 0 && g.ilk_kume == 0, "kirpma kalici degil");
    sina(fat32_ekle(birim, &g, tampon, 2000) == 2000, "kirpilana yazilamadi");
    sina(sil("/oz.dat") == 0 && sil("/oz.dat") == abi::HATA_YOK, "silinemedi");
    sina(sil("/d/e/f") == 0 && sil("/d/e") == 0 && sil("/d") == 0 && sil(tr) == 0, "agac silinemedi");
    const FatDurum son = fat_say();
    sina(son.kopyalar_ayni && son.bos == bas.bos, "silince alan geri donmedi");

    // Tek kümeyi aşan, yeniden kullanılan dizin: 16 girdi/küme, uzun adlar 3 girdi.
    sina(olustur("/cok", true, g) == 0, "dizin olusmadi");
    char ad[40] = "/cok/dosya-adi-000.txt";
    const auto ad_kur = [&ad](int i) {
        ad[15] = static_cast<char>('0' + i / 100);
        ad[16] = static_cast<char>('0' + i / 10 % 10);
        ad[17] = static_cast<char>('0' + i % 10);
    };
    for (int i = 0; i < 200; i++) {
        ad_kur(i);
        sina(olustur(ad, false, g) == 0, "cok dosya olusmadi");
    }
    for (int i = 0; i < 200; i += 2) {
        ad_kur(i);
        sina(sil(ad) == 0, "cok dosya silinemedi");
    }
    for (int i = 0; i < 200; i += 2) {
        ad_kur(i);
        sina(bul(ad, g) == abi::HATA_YOK, "silinen bulundu");
        ad_kur(i + 1);
        sina(bul(ad, g) == 0, "komsu kayboldu");
    }
    int adet = 0;
    while (fat32_dizin_oku(birim, "/cok", 4, static_cast<uint64_t>(adet), &g) == 1) adet++;
    sina(adet == 100, "cok dosya listesi yanlis");
    for (int i = 1; i < 200; i += 2) {
        ad_kur(i);
        sina(sil(ad) == 0, "ikinci yari silinemedi");
    }
    sina(sil("/cok") == 0, "bosalan dizin silinemedi");
    const FatDurum son2 = fat_say();
    sina(son2.bos == bas.bos, "dizin kumeleri geri donmedi");

    // Disk dolunca: yazılabilen kadarı kaydolur, sonra YER; silince geri gelir.
    uint8_t s[SEKTOR];
    uint8_t bpb[SEKTOR];
    sina(d_oku(nullptr, 0, bpb), "bpb okunamadi");
    const uint32_t fat_boy = bpb[36] | bpb[37] << 8 | bpb[38] << 16;
    for (uint32_t f = 1; f < fat_boy; f++) {
        for (uint32_t i = 0; i < SEKTOR; i += 4) { s[i] = 0xF7; s[i + 1] = 0xFF; s[i + 2] = 0xFF; s[i + 3] = 0x0F; }     // kötü küme
        ham_yaz(32 + f, s);
        ham_yaz(32 + fat_boy + f, s);
    }
    sina(d_oku(nullptr, 32, s), "fat okunamadi");
    for (uint32_t i = 4 * 20; i < SEKTOR; i += 4) { s[i] = 0xF7; s[i + 1] = 0xFF; s[i + 2] = 0xFF; s[i + 3] = 0x0F; }
    ham_yaz(32, s);
    ham_yaz(32 + fat_boy, s);
    sina(bagla() == 0 && olustur("/dolu", false, g) == 0, "dolu sinamasi kurulamadi");
    const int64_t r = fat32_ekle(birim, &g, tampon, 40 * SEKTOR);
    sina(r > 0 && r < static_cast<int64_t>(40 * SEKTOR) && r % SEKTOR == 0, "kisa yazma yanlis");
    sina(fat32_ekle(birim, &g, tampon, 1) == abi::HATA_YER, "disk doluyken yazildi");
    sina(bagla() == 0 && bul("/dolu", g) == 0 && g.boy == r, "kisa yazmanin boyu kalici degil");
    sina(fat32_oku(birim, &g, r - SEKTOR, geri, SEKTOR) == SEKTOR && geri[0] == tampon[r - SEKTOR], "kisa yazma verisi");
    sina(sil("/dolu") == 0 && olustur("/dolu2", false, g) == 0 && fat32_ekle(birim, &g, tampon, 2 * SEKTOR) == 2 * SEKTOR, "alan geri gelmedi");
}

uint32_t goruntu_fat_boy;

void goruntu_kur()
{
    Girdi g;
    sina(fat32_bicimle(&aygit, 1) == 0, "bicimlenemedi");
    sina(bagla() == 0, "goruntu baglanmadi");
    uint8_t bpb[SEKTOR];
    sina(d_oku(nullptr, 0, bpb), "bpb okunamadi");
    goruntu_fat_boy = bpb[36] | bpb[37] << 8 | bpb[38] << 16;
    sina(olustur("/kalici.dat", false, g) == 0, "goruntu dosyasi");
    sina(fat32_ekle(birim, &g, tampon, 3000) == 3000, "goruntu verisi");
    sina(olustur("/dizin", true, g) == 0 && olustur("/dizin/alt", true, g) == 0, "goruntu dizini");
    sina(olustur("/dizin/alt/Uzun Adlı Dosya.bin", false, g) == 0, "goruntu uzun ad");
    sina(fat32_ekle(birim, &g, tampon, 1500) == 1500, "goruntu uzun ad verisi");
    for (int i = 0; i < 24; i++) {
        char ad[] = "/dizin/dosya-00";
        ad[13] = static_cast<char>('0' + i / 10);
        ad[14] = static_cast<char>('0' + i % 10);
        sina(olustur(ad, false, g) == 0 && fat32_ekle(birim, &g, tampon, 600) == 600, "goruntu dizin dosyasi");
    }
}

void katman_ac(bool acik)
{
    disk.katman_acik = acik;
    disk.katman_adet = 0;
    disk.yaz_kalan = disk.oku_kalan = -1;
    disk.kesinti = false;
}

// Biten işlem mi, hiç olmamış işlem mi: yazmaları n'den sonra kesip her n için bakar.
// Eski dosya hiçbir kesintide bozulmamalı; yeni dosya ya yok ya da okunabilir olmalı.
int kesinti_sinama()
{
    int denenen = 0;
    for (int n = 0;; n++) {
        katman_ac(true);
        disk.yaz_kalan = n;
        disk.kesinti = true;
        Girdi g;
        sina(bagla() == 0, "kesinti: baglanmadi");
        bool bitti = false;
        if (olustur("/yeni uzun adli dosya.txt", false, g) == 0
            && fat32_ekle(birim, &g, tampon, 1200) == 1200
            && olustur("/dizin/yeni", true, g) == 0
            && sil("/dizin/dosya-05") == 0
            && bul("/dizin/dosya-09", g) == 0
            && fat32_kirp(birim, &g) == 0
            && sil("/kalici.dat") == 0)
            bitti = disk.yaz_kalan != 0;

        disk.yaz_kalan = -1;
        disk.kesinti = false;
        sina(bagla() == 0, "kesinti: sonra baglanmadi");
        Girdi h;
        // Silinmemiş ya da hiç silinmemiş: yarım olamaz.
        const int k = bul("/kalici.dat", h);
        sina(k == 0 || k == abi::HATA_YOK, "kesinti: eski dosya bozuldu");
        if (k == 0) {
            sina(h.boy == 3000, "kesinti: eski dosyanin boyu");
            const int64_t r = fat32_oku(birim, &h, 0, geri, 3000);
            sina(r == 3000, "kesinti: eski dosya okunamadi");
            for (int i = 0; i < 3000; i++) sina(geri[i] == tampon[i], "kesinti: eski dosya verisi");
        }
        const int y = bul("/yeni uzun adli dosya.txt", h);
        sina(y == 0 || y == abi::HATA_YOK, "kesinti: yeni dosya bozuldu");
        if (y == 0 && h.boy) {
            sina(fat32_oku(birim, &h, 0, geri, h.boy) == h.boy, "kesinti: yeni dosya okunamadi");
            for (uint32_t i = 0; i < h.boy; i++) sina(geri[i] == tampon[i], "kesinti: yeni dosya verisi");
        }
        // Kırpılan: ya hiç kırpılmamış ya da boş; yarım zincir görünmemeli.
        const int kk = bul("/dizin/dosya-09", h);
        sina(kk == 0 || kk == abi::HATA_YOK, "kesinti: kirpilan bozuldu");
        if (kk == 0) {
            sina(h.boy == 600 || h.boy == 0, "kesinti: kirpilanin boyu");
            if (h.boy) sina(fat32_oku(birim, &h, 0, geri, h.boy) == h.boy, "kesinti: kirpilan okunamadi");
        }
        // Dokunulmayan dosyalar her durumda yerinde.
        sina(bul("/dizin/alt/Uzun Adlı Dosya.bin", h) == 0 && h.boy == 1500, "kesinti: komsu dosya kayboldu");
        // Kesintiden sonra dizinlere yazılabilmeli: yarım kalan girdi yolu kapatmamalı.
        sina(olustur("/sonra", false, h) == 0, "kesinti: sonradan olusturulamadi");
        denenen++;
        if (bitti) break;
        if (n > 400) sina(false, "kesinti: islem bitmedi");
    }
    return denenen;
}

uint64_t tohum = 0x5A17C3E9D2B48F01ull;

uint64_t rastgele()
{
    tohum ^= tohum << 13;
    tohum ^= tohum >> 7;
    tohum ^= tohum << 17;
    return tohum;
}

// Düşman disk: bozuk metaveri + aygıt hatası. Beklenen tek şey dönmek: panik, takılma,
// aygıt dışına erişim yok. Sayılar sınırlı olduğundan bir deneme kısa sürer.
void tarama_denemesi()
{
    katman_ac(true);
    uint8_t s[SEKTOR];
    const uint32_t bozulma = 1 + rastgele() % 6;
    const uint32_t veri_bas = 32 + 2 * goruntu_fat_boy;
    for (uint32_t i = 0; i < bozulma; i++) {
        uint64_t lba;
        switch (rastgele() % 5) {
        case 0: lba = rastgele() % 2 ? 0 : 6; break;                        // BPB
        case 1: lba = 32 + rastgele() % 4; break;                           // FAT'ın dolu başı
        case 2: lba = veri_bas + rastgele() % 40; break;                    // kök ve alt dizinler
        case 3: lba = veri_bas + rastgele() % 400; break;
        default: lba = rastgele() % DISK_SEKTOR; break;
        }
        d_oku(nullptr, lba, s);
        const uint32_t kac = 1 + rastgele() % 24;
        for (uint32_t b = 0; b < kac; b++) {
            const uint32_t o = rastgele() % SEKTOR;
            static const uint8_t ilginc[] = {0, 1, 2, 0x7F, 0x80, 0xE5, 0xFF, 0x0F, 0x10, 0x20, '/', '.', 0x41};
            s[o] = rastgele() % 2 ? ilginc[rastgele() % sizeof ilginc] : static_cast<uint8_t>(rastgele());
        }
        // Küme numaraları: hedefli tek değerler (döngü, sınır, kötü).
        if (rastgele() % 2) {
            const uint32_t o = (rastgele() % (SEKTOR / 4)) * 4;
            static const uint32_t degerler[] = {0, 1, 2, 3, 4, 0x0FFFFFF7, 0x0FFFFFF8, 0x0FFFFFFF, 0xFFFFFFFF, 68000, 69999, 0x7FFFFFFF};
            const uint32_t v = degerler[rastgele() % (sizeof degerler / sizeof degerler[0])];
            for (int k = 0; k < 4; k++) s[o + k] = static_cast<uint8_t>(v >> (8 * k));
        }
        ham_yaz(lba, s);
    }
    if (rastgele() % 3 == 0) disk.oku_kalan = static_cast<int64_t>(rastgele() % 200);
    if (rastgele() % 3 == 0) disk.yaz_kalan = static_cast<int64_t>(rastgele() % 40);

    if (bagla() != 0) return;
    Girdi g, h;
    uint8_t t[1024];
    static const char* const yollar[] = {"/", "/dizin", "/dizin/alt", "/kalici.dat", "/dizin/dosya-03", "/dizin/alt/Uzun Adlı Dosya.bin", "/yok"};
    for (const char* y : yollar) {
        for (uint64_t i = 0; i < 40; i++) {
            const int r = fat32_dizin_oku(birim, y, m(y), i, &g);
            sina(r <= 1, "tarama: liste donusu");
            if (r <= 0) break;
            sina(g.ad[0] != 0, "tarama: bos ad listelendi");
        }
        if (bul(y, g) == 0 && !g.dizin) {
            // Bozuk boy 4 GiB olabilir: tamponla sınırlı, küme zinciri bitince hata.
            for (uint64_t k = 0; k < 6; k++) {
                const int64_t r = fat32_oku(birim, &g, k * 700, t, sizeof t);
                sina(r <= static_cast<int64_t>(sizeof t), "tarama: fazla okudu");
                if (r <= 0) break;
            }
            (void)fat32_oku(birim, &g, 0xFFFFFFF0ull, t, sizeof t);
            (void)fat32_ekle(birim, &g, tampon, 900);
        }
    }
    (void)olustur("/dizin/yeni-bir-dosya.txt", false, h);
    (void)fat32_ekle(birim, &h, tampon, 1500);
    (void)olustur("/dizin/alt/yd", true, h);
    (void)sil("/dizin/dosya-07");
    (void)sil("/dizin/alt/yd");
    if (bul("/dizin/dosya-09", g) == 0) (void)fat32_kirp(birim, &g);
    (void)sil("/dizin");
}

void bozuk_bpb_sinama()
{
    // Küçültülen boyutlar: bağlanmamalı. Alan ofsetleri fat32.rs bpb_oku'yla aynı.
    struct Bozma { uint32_t o; uint8_t v; const char* neden; };
    static const Bozma liste[] = {
        {510, 0, "imzasiz disk"}, {511, 0, "imzasiz disk"}, {11, 1, "sektor boyu 513"}, {12, 4, "sektor boyu 1024"},
        {13, 0, "kume boyu 0"}, {13, 3, "kume boyu 3"}, {14, 0, "ayrilmis 0 (dusuk)"}, {16, 0, "fat sayisi 0"}, {16, 3, "fat sayisi 3"},
        {17, 1, "kok girdisi var"}, {19, 1, "16 bit toplam var"}, {22, 1, "16 bit fat var"}, {35, 0xFF, "toplam diski asiyor"},
        {44, 1, "kok kumesi 1"}, {47, 0x7F, "kok kumesi sinir disi"},
    };
    uint8_t s[SEKTOR];
    for (const Bozma& b : liste) {
        katman_ac(true);
        sina(d_oku(nullptr, 0, s), "bpb okunamadi");
        s[b.o] = b.v;
        // Ayrılmış alanın iki baytı birden sıfırlanmalı.
        if (b.o == 14) s[15] = 0;
        ham_yaz(0, s);
        if (bagla() != abi::HATA_GC) {
            seri::yaz("fat32 oz sinama: kabul edildi: ");
            seri::yaz(b.neden);
            seri::yaz('\n');
            cokme::panik("fat32 oz sinama: bozuk BPB baglandi");
        }
    }
    // FAT kümelerden kısa olamaz.
    katman_ac(true);
    sina(d_oku(nullptr, 0, s), "bpb okunamadi");
    s[36] = 1;
    s[37] = 0;
    ham_yaz(0, s);
    sina(bagla() == abi::HATA_GC, "fat kumelerden kisa kabul edildi");
    katman_ac(false);
}

// Bilinen düşman yapılar: taramanın rastgele bulamayacağı tam isabetler.
void hedefli_sinama()
{
    Girdi g, h;
    uint8_t s[SEKTOR];
    const auto fat_koy = [](uint32_t k, uint32_t v) {
        uint8_t b[SEKTOR];
        const uint64_t lba = 32 + k / 128;
        sina(d_oku(nullptr, lba, b), "fat okunamadi");
        for (int i = 0; i < 4; i++) b[k % 128 * 4 + i] = static_cast<uint8_t>(v >> (8 * i));
        ham_yaz(lba, b);
    };

    katman_ac(true);
    sina(bagla() == 0 && bul("/dizin", g) == 0, "f8 kurulum");
    uint32_t son = g.ilk_kume;
    for (;;) {
        sina(d_oku(nullptr, 32 + son / 128, s), "fat okunamadi");
        const uint32_t o = son % 128 * 4;
        const uint32_t v = (s[o] | s[o + 1] << 8 | s[o + 2] << 16 | static_cast<uint32_t>(s[o + 3]) << 24) & 0x0FFFFFFF;
        if (v >= 0x0FFFFFF8) break;
        son = v;
    }
    fat_koy(son, 0x0FFFFFF8);
    const uint64_t son_lba = 32 + 2ull * goruntu_fat_boy + son - 2;
    sina(d_oku(nullptr, son_lba, s), "dizin okunamadi");
    for (uint32_t i = 0; i < SEKTOR; i += 32)
        if (!s[i]) s[i] = 0xE5;
    ham_yaz(son_lba, s);
    sina(bagla() == 0 && bul("/dizin/yok", h) == abi::HATA_YOK, "f8 zincir sonu taninmadi");

    // Dosya zincirinde döngü: boyu büyükse okuma kapasiteyi değil zinciri sonlandırmalı.
    katman_ac(true);
    sina(bagla() == 0 && bul("/kalici.dat", g) == 0, "hedefli kurulum");
    const uint32_t k0 = g.ilk_kume;
    fat_koy(k0, k0);                // kendine dönen küme: boy 3000 olduğundan sonsuz okuma tehlikesi yok
    fat_koy(k0 + 1, 0x0FFFFFF7);
    sina(bagla() == 0 && bul("/kalici.dat", g) == 0, "dongulu baglama");
    sina(fat32_oku(birim, &g, 0, geri, 3000) == abi::HATA_GC, "dongulu zincir hata vermedi");
    (void)sil("/kalici.dat");       // sınırlı bırakma: dönmeli

    // Dizin zincirinde döngü: liste bitmeli, sonsuza kadar dönmemeli.
    katman_ac(true);
    sina(bagla() == 0 && bul("/dizin", g) == 0 && g.dizin, "hedefli dizin");
    fat_koy(g.ilk_kume, g.ilk_kume);
    sina(bagla() == 0, "dongulu dizin baglama");
    sina(fat32_dizin_oku(birim, "/dizin", 6, 1000000, &h) == abi::HATA_GC, "dongulu dizin bitmedi");
    (void)olustur("/dizin/x", false, h);

    // Sınır dışı başlangıç kümesi: okuma hata, yazma hata.
    katman_ac(true);
    sina(bagla() == 0 && bul("/kalici.dat", g) == 0, "hedefli sinir");
    g.ilk_kume = 0x0FFFFFF0;
    g.imlec_kume = 0;
    sina(fat32_oku(birim, &g, 0, geri, 10) == abi::HATA_GC, "sinir disi kume okundu");

    // Silinmiş kısa girdiyle sağlaması tutmayan uzun ad: kısa ada düşmeli, adı uydurmamalı.
    katman_ac(true);
    sina(bagla() == 0 && bul("/dizin/alt/Uzun Adlı Dosya.bin", g) == 0, "hedefli uzun ad");
    sina(d_oku(nullptr, g.lba, s), "dizin sektoru");
    s[g.ofs + 0] ^= 1;      // kısa ad değişti, sağlama artık tutmaz
    ham_yaz(g.lba, s);
    sina(bagla() == 0 && bul("/dizin/alt/Uzun Adlı Dosya.bin", h) == abi::HATA_YOK, "saglamasi tutmayan uzun ad kabul edildi");

    // Sistem yolu içeren disk adı: görünmemeli (kaçış yok).
    katman_ac(true);
    sina(bagla() == 0 && bul("/kalici.dat", g) == 0, "hedefli ad");
    sina(d_oku(nullptr, g.lba, s), "dizin sektoru");
    s[g.ofs] = 0x01;        // denetim karakteri
    ham_yaz(g.lba, s);
    sina(bagla() == 0, "hedefli ad baglama");
    int listelenen = 0;
    while (fat32_dizin_oku(birim, "/", 1, static_cast<uint64_t>(listelenen), &h) == 1) {
        for (int j = 0; h.ad[j]; j++) sina(static_cast<uint8_t>(h.ad[j]) >= 0x20 && h.ad[j] != '/', "denetim karakterli ad gosterildi");
        listelenen++;
    }

    // Aygıt hatası başarı sayılmamalı.
    katman_ac(true);
    sina(bagla() == 0, "aygit hatasi");
    disk.oku_kalan = 0;
    sina(bul("/dizin", g) == abi::HATA_GC, "okuma hatasi gizlendi");
    katman_ac(true);
    sina(bagla() == 0 && bul("/kalici.dat", g) == 0, "aygit hatasi 2");
    disk.yaz_kalan = 0;
    sina(fat32_ekle(birim, &g, tampon, 2000) < 0, "yazma hatasi gizlendi");
    katman_ac(false);
}

void sayfalari_birak()
{
    for (uint8_t*& s : disk.sayfa) {
        if (s) obek::birak(s);
        s = nullptr;
    }
}

} // namespace

void oz_sinama()
{
    const uint64_t bas_sayfa = obek::eslenen_sayfa();
    const uint64_t bas_ms = zaman::ms();
    katman_ac(false);

    temel_sinama();
    sayfalari_birak();

    goruntu_kur();
    bozuk_bpb_sinama();
    hedefli_sinama();
    const int kesinti = kesinti_sinama();
    constexpr int TARAMA = 400;
    for (int i = 0; i < TARAMA; i++) tarama_denemesi();
    katman_ac(false);
    sina(disk.sinir_disi == 0, "aygit disina erisim istendi");
    sayfalari_birak();
    if (obek::eslenen_sayfa() != bas_sayfa) cokme::panik("fat32 oz sinama: bellek geri donmedi");

    seri::yaz("fat32 oz sinama: agac, uzun ad, dolu disk, ");
    seri::yaz_sayi(static_cast<uint64_t>(kesinti));
    seri::yaz(" kesinti noktasi, ");
    seri::yaz_sayi(TARAMA);
    seri::yaz(" bozuk disk dogru (");
    seri::yaz_sayi(zaman::ms() - bas_ms);
    seri::yaz(" ms).\n");
}

} // namespace fat32
