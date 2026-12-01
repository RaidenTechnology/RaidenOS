#include "fiziksel.hpp"
#include "sanal.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"
#include <stddef.h>

extern "C" void* memset(void*, int, size_t);

namespace pmm {

namespace {

kilit::Kilit kilidi{"pmm"};
constexpr uint64_t DORT_GB = 0x100000000;
constexpr uint64_t ILK_MB  = 0x100000;
enum : uint32_t {
    EFI_LOADER_CODE         = 1,
    EFI_LOADER_DATA         = 2,
    EFI_BOOT_SERVICES_CODE  = 3,
    EFI_BOOT_SERVICES_DATA  = 4,
    EFI_CONVENTIONAL        = 7,
    EFI_ACPI_RECLAIM        = 9,
};
constexpr uint8_t RAM = 0x80, BOS_BAS = 0x40, VERILDI = 0x20, DERECE = 0x0F;
constexpr uint64_t YOK = ~0ULL;
constexpr int BOLGE = 2;
struct Dugum {
    uint64_t sonraki, onceki;
};
uint64_t durum_fiz = 0;
uint64_t durum_bas = 0, durum_son = 0;
uint64_t sayfa_sayisi = 0;
uint64_t bos = 0;
uint64_t yonetilen = 0;
uint64_t liste_bas[BOLGE][AZAMI_DERECE + 1];
uint64_t adet[BOLGE][AZAMI_DERECE + 1];
uint8_t* durum() { return vmm::fiz<uint8_t>(durum_fiz); }
Dugum* dugum(uint64_t s) { return vmm::fiz<Dugum>(s * SAYFA); }
int bolge(uint64_t s) { return s >= DORT_GB / SAYFA; }
void liste_ekle(uint64_t s, unsigned k)
{
    const int b = bolge(s);
    Dugum* d = dugum(s);
    d->onceki = YOK;
    d->sonraki = liste_bas[b][k];
    if (liste_bas[b][k] != YOK) dugum(liste_bas[b][k])->onceki = s;
    liste_bas[b][k] = s;
    adet[b][k]++;
    durum()[s] = static_cast<uint8_t>(RAM | BOS_BAS | k);
}
void liste_cikar(uint64_t s, unsigned k)
{
    const int b = bolge(s);
    Dugum* d = dugum(s);
    if (d->onceki != YOK) dugum(d->onceki)->sonraki = d->sonraki;
    else liste_bas[b][k] = d->sonraki;
    if (d->sonraki != YOK) dugum(d->sonraki)->onceki = d->onceki;
    adet[b][k]--;
    durum()[s] = RAM;
}
void blok_birak(uint64_t s, unsigned k)
{
    while (k < AZAMI_DERECE) {
        const uint64_t es = s ^ (1ULL << k);
        if (es >= sayfa_sayisi || durum()[es] != (RAM | BOS_BAS | k)) break;
        liste_cikar(es, k);
        s &= ~(1ULL << k);
        k++;
    }
    liste_ekle(s, k);
}
uint64_t parca_ekle(uint64_t s, uint64_t e)
{
    if (s >= e) return 0;
    for (uint64_t x = s; x < e; x++) durum()[x] = RAM;
    const uint64_t n = e - s;
    while (e > s) {
        unsigned k = 0;
        while (k < AZAMI_DERECE && !(e & ((2ULL << k) - 1)) && e - s >= (2ULL << k)) k++;
        e -= 1ULL << k;
        blok_birak(e, k);
    }
    return n;
}
template <typename F>
void kayitlari_gez(const BootInfo& bi, F islev)
{
    const auto* bayt = vmm::fiz<const uint8_t>(bi.bellek_haritasi);
    for (uint64_t ofs = 0; ofs < bi.harita_boyutu; ofs += bi.kayit_boyutu)
        islev(*reinterpret_cast<const BootBellekKaydi*>(bayt + ofs));
}
template <typename F>
void kayitlari_ters_gez(const BootInfo& bi, F islev)
{
    const auto* bayt = vmm::fiz<const uint8_t>(bi.bellek_haritasi);
    for (uint64_t ofs = bi.harita_boyutu / bi.kayit_boyutu * bi.kayit_boyutu; ofs;) {
        ofs -= bi.kayit_boyutu;
        islev(*reinterpret_cast<const BootBellekKaydi*>(bayt + ofs));
    }
}
bool kirp(const BootBellekKaydi& k, uint64_t alt, uint64_t ust, uint64_t& bas, uint64_t& son)
{
    if (alt < ILK_MB) alt = ILK_MB;
    bas = k.fiziksel < alt ? alt : k.fiziksel;
    const uint64_t gercek_son = k.fiziksel + k.sayfa_sayisi * SAYFA;
    son = gercek_son > ust ? ust : gercek_son;
    return bas < son;
}
uint64_t pencereyi_ac(const BootInfo& bi, uint64_t alt, uint64_t ust)
{
    uint64_t eklenen = 0;
    kayitlari_ters_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t b, s;
        if (!kullanilabilir_mi(k.tip) || !kirp(k, alt, ust, b, s)) return;
        const uint64_t ps = b / SAYFA, pe = s / SAYFA;
        eklenen += parca_ekle(ps > durum_son ? ps : durum_son, pe);
        eklenen += parca_ekle(ps, pe < durum_bas ? pe : durum_bas);
    });
    bos += eklenen;
    yonetilen += eklenen;
    return eklenen;
}
void mb_yaz(uint64_t sayfa)
{
    seri::yaz_sayi(sayfa * SAYFA / (1024 * 1024));
    seri::yaz(" MB");
}
uint64_t listeleri_say()
{
    uint64_t toplam = 0;
    for (int b = 0; b < BOLGE; b++)
        for (unsigned k = 0; k <= AZAMI_DERECE; k++) {
            uint64_t n = 0;
            for (uint64_t s = liste_bas[b][k]; s != YOK; s = dugum(s)->sonraki) {
                if (durum()[s] != (RAM | BOS_BAS | k) || bolge(s) != b || (s & ((1ULL << k) - 1)))
                    cokme::panik("pmm: buddy listesinde bozuk dugum");
                n++;
            }
            if (n != adet[b][k]) cokme::panik("pmm: buddy liste sayaci uyusmuyor");
            toplam += n << k;
        }
    return toplam;
}

constexpr int AZAMI_TABLO = 1024;
constexpr uint64_t VAR = 0x1, BUYUK = 0x80, ADRES = 0x000FFFFFFFFFF000;
int tablolari_topla(uint64_t* cikti)
{
    int n = 0;
    auto ekle = [&](uint64_t adres) {
        if (n == AZAMI_TABLO) cokme::panik("pmm: sayfa tablosu agaci beklenenden buyuk");
        cikti[n++] = adres;
    };
    auto alt = [](uint64_t girdi) { return vmm::fiz<const uint64_t>(girdi & ADRES); };
    const uint64_t kok = cpu::cr3() & ADRES;
    ekle(kok);
    const uint64_t* pml4 = vmm::fiz<const uint64_t>(kok);
    for (int i = 0; i < 512; i++) {
        if (!(pml4[i] & VAR)) continue;
        ekle(pml4[i] & ADRES);
        const uint64_t* pdpt = alt(pml4[i]);
        for (int j = 0; j < 512; j++) {
            if (!(pdpt[j] & VAR) || (pdpt[j] & BUYUK)) continue;
            ekle(pdpt[j] & ADRES);
            const uint64_t* pd = alt(pdpt[j]);
            for (int k = 0; k < 512; k++)
                if ((pd[k] & VAR) && !(pd[k] & BUYUK)) ekle(pd[k] & ADRES);
        }
    }
    return n;
}

}

bool kullanilabilir_mi(uint32_t efi_tipi)
{
    switch (efi_tipi) {
    case EFI_CONVENTIONAL:
    case EFI_BOOT_SERVICES_CODE:
    case EFI_BOOT_SERVICES_DATA:
        return true;
    default:
        return false;
    }
}
void kur(const BootInfo& bi)
{
    uint64_t en_yuksek = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t b, s;
        if (kullanilabilir_mi(k.tip) && kirp(k, 0, ~0ULL, b, s) && s > en_yuksek) en_yuksek = s;
    });
    if (en_yuksek == 0) cokme::panik("pmm: kullanilabilir bellek yok");
    sayfa_sayisi = en_yuksek / SAYFA;
    const uint64_t gereken_sayfa = (sayfa_sayisi + SAYFA - 1) / SAYFA;
    uint64_t yer = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t b, s;
        if (yer || !kullanilabilir_mi(k.tip) || !kirp(k, 0, DORT_GB, b, s)) return;
        if ((s - b) / SAYFA >= gereken_sayfa) yer = b;
    });
    if (!yer) cokme::panik("pmm: durum dizisi icin yer yok");
    durum_fiz = yer;
    durum_bas = yer / SAYFA;
    durum_son = durum_bas + gereken_sayfa;
    memset(durum(), 0, sayfa_sayisi);
    for (int b = 0; b < BOLGE; b++)
        for (unsigned k = 0; k <= AZAMI_DERECE; k++) {
            liste_bas[b][k] = YOK;
            adet[b][k] = 0;
        }
    pencereyi_ac(bi, 0, DORT_GB);
    seri::yaz("Fiziksel bellek: ");
    mb_yaz(bos);
    seri::yaz(" bos (buddy 0-");
    seri::yaz_sayi(AZAMI_DERECE);
    seri::yaz(" derece, durum dizisi ");
    seri::yaz_sayi(gereken_sayfa * SAYFA / 1024);
    seri::yaz(" KB @ ");
    seri::yaz_hex(yer);
    seri::yaz(")\n");
}
void ust_bellegi_ekle(const BootInfo& bi)
{
    if (!vmm::kayma) cokme::panik("pmm: 4 GiB ustu HHDM kurulmadan eklenemez");
    const uint64_t eklenen = pencereyi_ac(bi, DORT_GB, ~0ULL);
    if (!eklenen) return;
    seri::yaz("Fiziksel bellek: 4 GiB ustunden ");
    mb_yaz(eklenen);
    seri::yaz(" eklendi, toplam ");
    mb_yaz(bos);
    seri::yaz(" bos\n");
}
uint64_t ayir(unsigned derece)
{
    if (derece > AZAMI_DERECE) return 0;
    kilit::KilitliBolge bolge_(kilidi);
    for (int b = 0; b < BOLGE; b++) {
        unsigned j = derece;
        while (j <= AZAMI_DERECE && liste_bas[b][j] == YOK) j++;
        if (j > AZAMI_DERECE) continue;
        const uint64_t s = liste_bas[b][j];
        liste_cikar(s, j);
        while (j > derece) {
            j--;
            liste_ekle(s + (1ULL << j), j);
        }
        durum()[s] = static_cast<uint8_t>(RAM | VERILDI | derece);
        bos -= 1ULL << derece;
        return s * SAYFA;
    }
    return 0;
}
void birak(uint64_t fiziksel)
{
    kilit::KilitliBolge bolge_(kilidi);
    if (fiziksel % SAYFA) cokme::panik("pmm: hizasiz adres birakildi");
    const uint64_t s = fiziksel / SAYFA;
    if (s >= sayfa_sayisi || !(durum()[s] & RAM)) cokme::panik("pmm: RAM olmayan sayfa birakildi");
    const uint8_t d = durum()[s];
    if (!(d & VERILDI)) cokme::panik("pmm: cift birakma ya da blok ortasi birakildi");
    const unsigned k = d & DERECE;
    durum()[s] = RAM;
    bos += 1ULL << k;
    blok_birak(s, k);
}
void acpi_geri_kazan(const BootInfo& bi)
{
    kilit::KilitliBolge bolge_(kilidi);
    uint64_t eklenen = 0, atlanan = 0, bolgeler = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t b, son;
        if (k.tip != EFI_ACPI_RECLAIM || !kirp(k, 0, ~0ULL, b, son)) return;
        bolgeler++;
        for (uint64_t a = b; a < son; a += SAYFA) {
            const uint64_t s = a / SAYFA;
            if (s >= sayfa_sayisi || (durum()[s] & RAM) || (s >= durum_bas && s < durum_son)) {
                atlanan++;
                continue;
            }
            durum()[s] = RAM;
            blok_birak(s, 0);
            eklenen++;
        }
    });
    bos += eklenen;
    yonetilen += eklenen;
    if (listeleri_say() != bos) cokme::panik("pmm: ACPI geri kazanimindan sonra sayac buddy listeleriyle uyusmuyor");
    seri::yaz("Fiziksel bellek: ACPI tablolari okundu, ");
    seri::yaz_sayi(bolgeler);
    seri::yaz(" bolgeden ");
    seri::yaz_sayi(eklenen * SAYFA / 1024);
    seri::yaz(" KB geri kazanildi");
    if (atlanan) {
        seri::yaz(" (");
        seri::yaz_sayi(atlanan);
        seri::yaz(" sayfa yonetim disi)");
    }
    seri::yaz("; sayac ve buddy listeleri tutarli, ");
    mb_yaz(bos);
    seri::yaz(" bos\n");
}
uint64_t bos_sayfa() { return bos; }
uint64_t yonetilen_sayfa() { return yonetilen; }
void oz_sinama(const BootInfo& bi)
{
    struct Bolge { uint64_t bas, son; const char* ad; };
    const Bolge korunan[] = {
        {bi.cekirdek_fiziksel, bi.cekirdek_fiziksel + bi.cekirdek_boyut, "cekirdek imaji"},
        {bi.bellek_haritasi, bi.bellek_haritasi + bi.harita_boyutu, "bellek haritasi"},
        {bi.ekran.taban, bi.ekran.taban + bi.ekran.boyut, "framebuffer"},
        {durum_bas * SAYFA, durum_son * SAYFA, "buddy durum dizisi"},
    };
    uint64_t tablolar[AZAMI_TABLO];
    const int tablo_sayisi = tablolari_topla(tablolar);
    if (static_cast<uint64_t>(tablo_sayisi) != vmm::tablo_sayisi())
        cokme::panik("pmm oz sinama: sayfa tablosu agaci vmm'nin kurduguyla uyusmuyor");
    constexpr int AZAMI_ACPI = 16;
    Bolge acpi[AZAMI_ACPI];
    int acpi_sayisi = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        if (k.tip != EFI_ACPI_RECLAIM) return;
        if (acpi_sayisi == AZAMI_ACPI) cokme::panik("pmm oz sinama: beklenenden cok ACPI bolgesi");
        acpi[acpi_sayisi++] = {k.fiziksel, k.fiziksel + k.sayfa_sayisi * SAYFA, "ACPI tablolari"};
    });
    const uint64_t rsdp_sayfasi = bi.acpi_rsdp & ~(SAYFA - 1);
    auto korunan_mi = [&](uint64_t a) -> const char* {
        for (const Bolge& b : korunan)
            if (a >= b.bas && a < b.son) return b.ad;
        for (int i = 0; i < acpi_sayisi; i++)
            if (a >= acpi[i].bas && a < acpi[i].son) return acpi[i].ad;
        if (bi.acpi_rsdp && a == rsdp_sayfasi) return "ACPI RSDP";
        for (int i = 0; i < tablo_sayisi; i++)
            if (a == tablolar[i]) return "sayfa tablosu";
        return nullptr;
    };
    uint64_t once[BOLGE][AZAMI_DERECE + 1];
    for (int b = 0; b < BOLGE; b++)
        for (unsigned k = 0; k <= AZAMI_DERECE; k++) once[b][k] = adet[b][k];
    const uint64_t baslangic = bos;
    uint64_t blok[AZAMI_DERECE + 1];
    for (unsigned k = 0; k <= AZAMI_DERECE; k++) {
        blok[k] = ayir(k);
        const uint64_t boy = SAYFA << k;
        if (!blok[k] || blok[k] % boy) cokme::panik("pmm oz sinama: buddy blogu hizasiz ya da verilmedi");
        if (blok[k] >= DORT_GB) cokme::panik("pmm oz sinama: 4 GiB alti bolge once kullanilmadi");
        for (unsigned j = 0; j < k; j++)
            if (blok[j] < blok[k] + boy && blok[k] < blok[j] + (SAYFA << j)) cokme::panik("pmm oz sinama: buddy bloklari ortusuyor");
        *vmm::fiz<uint64_t>(blok[k]) = k;
        *vmm::fiz<uint64_t>(blok[k] + boy - 8) = ~static_cast<uint64_t>(k);
    }
    if (bos + (2ULL << AZAMI_DERECE) - 1 != baslangic) cokme::panik("pmm oz sinama: buddy sayaci uyusmuyor");
    for (unsigned k = 0; k <= AZAMI_DERECE; k++)
        if (*vmm::fiz<uint64_t>(blok[k]) != k || *vmm::fiz<uint64_t>(blok[k] + (SAYFA << k) - 8) != ~static_cast<uint64_t>(k))
            cokme::panik("pmm oz sinama: buddy blogu ezildi");
    for (unsigned k = 1; k <= AZAMI_DERECE; k += 2) birak(blok[k]);
    for (unsigned k = 0; k <= AZAMI_DERECE; k += 2) birak(blok[k]);
    for (int b = 0; b < BOLGE; b++)
        for (unsigned k = 0; k <= AZAMI_DERECE; k++)
            if (adet[b][k] != once[b][k]) cokme::panik("pmm oz sinama: buddy birlesmesi eksik");
    uint64_t liste = 0, say = 0;
    for (uint64_t a = ayir(); a; a = ayir()) {
        if (const char* ad = korunan_mi(a)) {
            seri::yaz("pmm: ");
            seri::yaz_hex(a);
            seri::yaz(" -> ");
            seri::yaz(ad);
            seri::yaz("\n");
            cokme::panik("pmm oz sinama: korunan bolge dagitildi (kullanilabilir_mi yanlis)");
        }
        *vmm::fiz<uint64_t>(a) = liste;
        liste = a;
        say++;
    }
    if (say != baslangic || bos != 0 || listeleri_say() != 0) cokme::panik("pmm oz sinama: sayac uyusmuyor");
    while (liste) {
        uint64_t sonraki = *vmm::fiz<uint64_t>(liste);
        birak(liste);
        liste = sonraki;
    }
    if (bos != baslangic || listeleri_say() != bos) cokme::panik("pmm oz sinama: geri birakma eksik");
    for (int b = 0; b < BOLGE; b++)
        for (unsigned k = 0; k <= AZAMI_DERECE; k++)
            if (adet[b][k] != once[b][k]) cokme::panik("pmm oz sinama: tek tek birakilan sayfalar birlesmedi");
    seri::yaz("pmm oz sinama: buddy 0-");
    seri::yaz_sayi(AZAMI_DERECE);
    seri::yaz(" derece bloklar hizali ve ortusmesiz; ");
    seri::yaz_sayi(say);
    seri::yaz(" sayfa ayrildi ve geri birakildi, bloklar ilk haline birlesti; ");
    seri::yaz_sayi(static_cast<uint64_t>(tablo_sayisi));
    seri::yaz(" sayfa tablosu dahil korunan bolgeler saglam.\n");
}

}
