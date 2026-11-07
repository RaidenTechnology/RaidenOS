#include "yigin.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "fiziksel.hpp"
#include "sanal.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"

namespace yigin {

namespace {

// Bu yapının döndürmeli kilidi: çekirdekler arası (kilit.hpp). Sıra: obek/yigin → vmm → pmm.
kilit::Kilit kilidi{"yigin"};

constexpr uint64_t SAYFA = pmm::SAYFA;
static_assert(AZAMI / SAYFA < 256, "sayfa sayisi uint8_t'ye sigmali");

// Yuva başına eşli sayfa sayısı; 0 = boş yuva. Çökme dökümü konum()
// üzerinden yalnızca buna bakar.
uint8_t sayfalar[YUVA_SAYISI];
uint64_t verilen_sayisi = 0;
uint64_t son_verilen = YUVA_SAYISI - 1;     // en son verilen yuva; ilk arama 0'dan başlar

uint64_t yuva_ust(uint64_t i) { return TABAN + (i + 1) * YUVA; }

// Yeni yığın için boş bir yuva seç; hiç yoksa YUVA_SAYISI döndür.
//
// Döngüsel: arama en son verilen yuvanın ardından başlar, sona gelince başa
// sarar. Bırakılan bir yuva, bütün yuvalar dolaşılmadan yeniden verilmez;
// ölmüş bir iş parçacığının yığınını gösteren eski bir işaretçi bu arada
// boş yuvaya düşer ve sessizce yeni bir yığını ezmek yerine sayfa hatası
// verir ("bos yigin yuvasi"). Bedeli: yığınlar 256 MiB'a yayılır, ara
// sayfa tabloları en çok 128 sayfa (512 KiB) olur ve kalıcıdır.
uint64_t yuva_bul()
{
    for (uint64_t k = 1; k <= YUVA_SAYISI; k++) {
        const uint64_t i = (son_verilen + k) % YUVA_SAYISI;
        if (sayfalar[i] == 0) return i;
    }
    return YUVA_SAYISI;
}

void sayfalari_kaldir(uint64_t alt, uint64_t sayfa)
{
    for (uint64_t k = 0; k < sayfa; k++) {
        const uint64_t f = vmm::kaldir(alt + k * SAYFA);
        if (!f) cokme::panik("yigin: eslenmemis sayfa kaldirilmak istendi");
        pmm::birak(f);
    }
}

} // namespace

Yigin ayir(uint64_t boyut)
{
    if (boyut == 0 || boyut > AZAMI) cokme::panik("yigin: gecersiz boyut");
    kilit::KilitliBolge bolge(kilidi);
    const uint64_t sayfa = (boyut + SAYFA - 1) / SAYFA;

    const uint64_t i = yuva_bul();
    if (i >= YUVA_SAYISI) return {0, 0};
    if (sayfalar[i]) cokme::panik("yigin: yuva_bul dolu bir yuva secti");

    const uint64_t ust = yuva_ust(i);
    const uint64_t alt = ust - sayfa * SAYFA;
    for (uint64_t k = 0; k < sayfa; k++) {
        const uint64_t f = pmm::ayir();
        if (!f) {
            sayfalari_kaldir(alt, k);
            return {0, 0};
        }
        vmm::esle(alt + k * SAYFA, f, SAYFA, vmm::YAZILIR | vmm::CALISTIRILAMAZ);
    }
    sayfalar[i] = static_cast<uint8_t>(sayfa);
    son_verilen = i;
    verilen_sayisi++;
    return {alt, ust};
}

void birak(const Yigin& y)
{
    kilit::KilitliBolge bolge(kilidi);
    if (y.ust <= TABAN || y.ust > SON || (y.ust - TABAN) % YUVA)
        cokme::panik("yigin: bolge disi ya da yuva tepesi olmayan yigin birakildi");
    const uint64_t i = (y.ust - TABAN) / YUVA - 1;
    if (sayfalar[i] == 0) cokme::panik("yigin: cift birakma");
    if (y.ust - y.alt != sayfalar[i] * SAYFA) cokme::panik("yigin: boyu verilenle uyusmuyor");

    sayfalari_kaldir(y.alt, sayfalar[i]);
    sayfalar[i] = 0;
    verilen_sayisi--;
}

Konum konum(uint64_t adres, Yigin& y)
{
    if (adres < TABAN || adres >= SON) return Konum::DISARIDA;
    const uint64_t i = (adres - TABAN) / YUVA;
    if (sayfalar[i] == 0) return Konum::BOS_YUVA;
    y.ust = yuva_ust(i);
    y.alt = y.ust - sayfalar[i] * SAYFA;
    return adres >= y.alt ? Konum::YIGIN : Konum::KORUMA;
}

uint64_t verilen() { return verilen_sayisi; }

void oz_sinama()
{
    constexpr int ADET = 8;
    constexpr uint64_t BOYLAR[ADET] = {SAYFA, 2 * SAYFA, VARSAYILAN, 12 * 1024,
                                       VARSAYILAN, 32 * 1024, AZAMI, 100};
    const uint64_t bos_once = pmm::bos_sayfa();
    const uint64_t tablo_once = vmm::tablo_sayisi();
    const uint64_t verilen_once = verilen_sayisi;

    auto desen = [](uint64_t a) { return a * 0x9E3779B97F4A7C15ULL; };
    auto esli = [](uint64_t a) { uint64_t f, b; return vmm::cevir(a, f, b); };

    Yigin y[ADET];
    uint64_t toplam = 0;
    for (int i = 0; i < ADET; i++) {
        y[i] = ayir(BOYLAR[i]);
        const uint64_t beklenen = (BOYLAR[i] + SAYFA - 1) / SAYFA * SAYFA;
        if (!y[i].alt) cokme::panik("yigin oz sinama: bellek bitti");
        if (y[i].ust - y[i].alt != beklenen || (y[i].ust - TABAN) % YUVA)
            cokme::panik("yigin oz sinama: yigin sinirlari yanlis");

        // Yığının her baytı yazılabilir olmalı, hemen altı ve yuvanın tabanı değil.
        for (uint64_t a = y[i].alt; a < y[i].ust; a += 8) *reinterpret_cast<uint64_t*>(a) = desen(a);
        if (esli(y[i].alt - 1) || esli(y[i].ust - YUVA))
            cokme::panik("yigin oz sinama: koruma bolgesi esli");

        Yigin k;
        if (konum(y[i].alt, k) != Konum::YIGIN || konum(y[i].ust - 1, k) != Konum::YIGIN ||
            konum(y[i].alt - 1, k) != Konum::KORUMA || k.alt != y[i].alt || k.ust != y[i].ust)
            cokme::panik("yigin oz sinama: konum() yanlis");
        toplam += beklenen;
    }

    // İki yığın örtüşseydi sonra yazılan öncekinin desenini bozardı.
    for (int i = 0; i < ADET; i++)
        for (uint64_t a = y[i].alt; a < y[i].ust; a += 8)
            if (*reinterpret_cast<uint64_t*>(a) != desen(a)) cokme::panik("yigin oz sinama: yiginlar ortusuyor");

    for (int i = 0; i < ADET; i++) {
        birak(y[i]);
        Yigin k;
        if (esli(y[i].alt) || konum(y[i].alt, k) != Konum::BOS_YUVA)
            cokme::panik("yigin oz sinama: birakilan yigin hala esli");
    }

    // yuva_bul döngüsel: az önce bırakılan yuvalar hemen geri verilmemeli.
    const Yigin yeni = ayir();
    for (int i = 0; i < ADET; i++)
        if (yeni.ust == y[i].ust) cokme::panik("yigin oz sinama: birakilan yuva hemen yeniden verildi");
    birak(yeni);

    // Yeni ara tablolar (yığın bölgesi için) kalıcı; geri kalan her sayfa dönmeli.
    const uint64_t yeni_tablo = vmm::tablo_sayisi() - tablo_once;
    if (verilen_sayisi != verilen_once || pmm::bos_sayfa() + yeni_tablo != bos_once)
        cokme::panik("yigin oz sinama: pmm'e eksik sayfa dondu");

    seri::yaz("yigin oz sinama: ");
    seri::yaz_sayi(ADET);
    seri::yaz(" yigin (");
    seri::yaz_sayi(toplam / 1024);
    seri::yaz(" KB, 4-60 KB) ortusmeden yazildi; koruma bolgeleri esli degil, hepsi geri dondu, ");
    seri::yaz_sayi(yeni_tablo);
    seri::yaz(" yeni sayfa tablosu.\n");
}

} // namespace yigin
