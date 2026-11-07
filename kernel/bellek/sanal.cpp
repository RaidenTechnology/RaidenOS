#include "sanal.hpp"
#include "fiziksel.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../arch/x86_64/tlb.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"

#include <stddef.h>

extern "C" void* memset(void*, int, size_t);

// Bağlayıcı betiğinden (linker.ld) ve giris.S'ten gelen sınırlar.
extern "C" char __cekirdek_basi[], __metin_sonu[], __salt_sonu[], __cekirdek_sonu[];
extern "C" char yigin_koruma[];

namespace vmm {

namespace {

// Bu yapının döndürmeli kilidi: çekirdekler arası (kilit.hpp). Sıra: obek/yigin → vmm → pmm.
kilit::Kilit kilidi{"vmm"};

constexpr uint64_t SAYFA     = pmm::SAYFA;
constexpr uint64_t IKI_MB    = 0x200000;
constexpr uint64_t ADRES_4K  = 0x000FFFFFFFFFF000;
constexpr uint64_t ADRES_2M  = 0x000FFFFFFFE00000;

uint64_t kok = 0;               // yeni PML4'ün fiziksel adresi
uint64_t tablolar = 0;
uint64_t alan_sayfalari = 0;
uint64_t sayfa_4k = 0, sayfa_2m = 0;

uint64_t* tablo(uint64_t fiziksel) { return fiz<uint64_t>(fiziksel); }

uint64_t yeni_tablo()
{
    const uint64_t t = pmm::ayir();
    if (!t) cokme::panik("vmm: sayfa tablosu icin bellek yok");
    memset(tablo(t), 0, SAYFA);
    tablolar++;
    return t;
}

// Bir seviye aşağı in, yoksa tabloyu oluştur. Ara girdiler gevşek (yazılır,
// çalıştırılabilir): x86 bütün seviyelerin izinlerini kesiştirir, asıl karar
// yaprakta verilir.
uint64_t* alt(uint64_t* t, unsigned i)
{
    if (!(t[i] & VAR)) t[i] = yeni_tablo() | VAR | YAZILIR;
    return tablo(t[i] & ADRES_4K);
}

// Süreç tarafında ara girdiler KULLANICI taşır; karar yine yaprakta verilir.
uint64_t* alan_alt(uint64_t* t, unsigned i)
{
    if (!(t[i] & VAR)) {
        const uint64_t yeni = pmm::ayir();
        if (!yeni) return nullptr;
        memset(tablo(yeni), 0, SAYFA);
        alan_sayfalari++;
        t[i] = yeni | VAR | YAZILIR | KULLANICI;
    }
    return tablo(t[i] & ADRES_4K);
}

[[noreturn]] void cakisma(uint64_t sanal)
{
    seri::yaz("vmm: ");
    seri::yaz_hex(sanal);
    seri::yaz(" farkli bir fiziksel adrese zaten esli\n");
    cokme::panik("vmm: cakisan esleme");
}

// sanal → fiziksel için bir sayfa eşler ve kaç bayt ilerlendiğini döndürür.
// Hizalar ve kalan uzunluk izin veriyorsa ve o 2 MiB'lık dilim boşsa 2 MiB'lık
// sayfa kullanır, değilse 4 KiB.
//
// Zaten eşli bir adrese AYNI fiziksel adres gelirse sessizce geçer: bellek
// haritasındaki bitişik iki kayıt aynı 2 MiB'lık dilimi paylaşabilir.
// Farklı bir fiziksel adres gelirse bu bir hatadır.
uint64_t sayfa_esle(uint64_t sanal, uint64_t fiziksel, uint64_t kalan, uint64_t bayrak)
{
    uint64_t* pdpt = alt(tablo(kok), (sanal >> 39) & 511);
    uint64_t* pd = alt(pdpt, (sanal >> 30) & 511);
    uint64_t& pde = pd[(sanal >> 21) & 511];

    if (!(pde & VAR) && !(sanal % IKI_MB) && !(fiziksel % IKI_MB) && kalan >= IKI_MB) {
        pde = fiziksel | bayrak | VAR | BUYUK;
        sayfa_2m++;
        return IKI_MB;
    }
    if ((pde & VAR) && (pde & BUYUK)) {
        if ((pde & ADRES_2M) + (sanal % IKI_MB) != fiziksel) cakisma(sanal);
        return SAYFA;
    }

    uint64_t& pte = alt(pd, (sanal >> 21) & 511)[(sanal >> 12) & 511];
    if (pte & VAR) {
        if ((pte & ADRES_4K) != fiziksel) cakisma(sanal);
        return SAYFA;
    }
    pte = fiziksel | bayrak | VAR;
    sayfa_4k++;
    return SAYFA;
}

void aralik_esle(uint64_t sanal, uint64_t fiziksel, uint64_t boyut, uint64_t bayrak)
{
    for (uint64_t ofs = 0; ofs < boyut;)
        ofs += sayfa_esle(sanal + ofs, fiziksel + ofs, boyut - ofs, bayrak);
}

// Doğrudan eşlemeye girecek bellek türleri: RAM olan her şey. MMIO (11, 12),
// rezerve (0), kullanılamaz (8) ve PAL kodu (13) dışarıda: oralara önbellekli
// (WB) bir eşleme koymak gerçek donanımda aygıt yazmaçlarını bozabilir.
bool ram_turu(uint32_t tip)
{
    return (tip >= 1 && tip <= 7) || tip == 9 || tip == 10 || tip == 14;
}

void hhdm_kur(const BootInfo& bi, uint64_t& en_yuksek)
{
    const auto* bayt = fiz<const uint8_t>(bi.bellek_haritasi);
    for (uint64_t ofs = 0; ofs < bi.harita_boyutu; ofs += bi.kayit_boyutu) {
        const auto& k = *reinterpret_cast<const BootBellekKaydi*>(bayt + ofs);
        if (!ram_turu(k.tip)) continue;
        const uint64_t boyut = k.sayfa_sayisi * SAYFA;
        aralik_esle(HHDM_TABAN + k.fiziksel, k.fiziksel, boyut, YAZILIR | CALISTIRILAMAZ);
        if (k.fiziksel + boyut > en_yuksek) en_yuksek = k.fiziksel + boyut;
    }

    // Framebuffer bellek haritasında genelde yok (MMIO). Write-combining:
    // piksel yazıları önbellekte bekletilmeden, toplu hâlde karta gider.
    const uint64_t fb = bi.ekran.taban & ~(SAYFA - 1);
    const uint64_t fb_boyut = (bi.ekran.taban + bi.ekran.boyut - fb + SAYFA - 1) & ~(SAYFA - 1);
    aralik_esle(HHDM_TABAN + fb, fb, fb_boyut, YAZILIR | CALISTIRILAMAZ | YAZ_BIRLESTIR);
}

void cekirdegi_esle(const BootInfo& bi)
{
    const auto adr = [](const char* s) { return reinterpret_cast<uint64_t>(s); };
    const uint64_t metin = adr(__cekirdek_basi), salt = adr(__metin_sonu);
    const uint64_t veri = adr(__salt_sonu), son = adr(__cekirdek_sonu);
    const uint64_t koruma = adr(yigin_koruma);
    const auto f = [&](uint64_t sanal) { return bi.cekirdek_fiziksel + (sanal - bi.cekirdek_sanal); };

    if (metin != bi.cekirdek_sanal) cokme::panik("vmm: cekirdek baslangici BootInfo ile uyusmuyor");

    aralik_esle(metin, f(metin), salt - metin, 0);                              // R-X
    aralik_esle(salt, f(salt), veri - salt, CALISTIRILAMAZ);                     // R--
    aralik_esle(veri, f(veri), koruma - veri, YAZILIR | CALISTIRILAMAZ);         // RW-
    // koruma sayfası bilerek boş: yığın taşınca #PF → #DF (IST1) olur.
    aralik_esle(koruma + SAYFA, f(koruma + SAYFA), son - koruma - SAYFA, YAZILIR | CALISTIRILAMAZ);
}

void islemciyi_hazirla()
{
    // NX biti desteklenmiyorsa bit 63 "ayrılmış bit" sayfa hatası verir.
    if (!(cpu::cpuid(0x80000001).edx & (1u << 20))) cokme::panik("vmm: islemci NX desteklemiyor");
    if (!(cpu::cpuid(1).edx & (1u << 16))) cokme::panik("vmm: islemci PAT desteklemiyor");

    cpu::msr_yaz(cpu::MSR_EFER, cpu::msr_oku(cpu::MSR_EFER) | cpu::EFER_NXE);
    cpu::cr0_yaz(cpu::cr0() | cpu::CR0_WP);

    // PAT girdisi 1 (yalnızca PWT=1 olan sayfalar) varsayılan WT yerine WC.
    // Henüz hiçbir eşleme PWT kullanmıyor; değişiklik CR3 yazımıyla geçerli olur.
    uint64_t pat = cpu::msr_oku(cpu::MSR_PAT);
    pat = (pat & ~(0xFFULL << 8)) | (0x01ULL << 8);
    cpu::msr_yaz(cpu::MSR_PAT, pat);
}

void sina(const char* ne, bool kosul)
{
    if (!kosul) {
        seri::yaz("vmm sinama: ");
        seri::yaz(ne);
        seri::yaz("\n");
        cokme::panik("vmm sinama basarisiz");
    }
}

// Yeni tabloların gerçekten istenen izinleri taşıdığını yazılımla doğrular.
// Donanımın bunları uyguladığını -Test yazkod|nx|yigin|null sınar.
void oz_sinama(const BootInfo& bi)
{
    uint64_t f, b;
    sina("0 adresi esli olmamali", !cevir(0, f, b));
    sina("4 GiB altinda kimlik eslemesi kalmamali", !cevir(bi.cekirdek_fiziksel, f, b));
    sina("koruma sayfasi esli olmamali", !cevir(reinterpret_cast<uint64_t>(yigin_koruma), f, b));

    sina(".text esli olmali", cevir(reinterpret_cast<uint64_t>(&kur), f, b));
    sina(".text yazilamaz ve calistirilabilir olmali", !(b & YAZILIR) && !(b & CALISTIRILAMAZ));
    sina(".text dogru fiziksel adrese gitmeli",
         f == bi.cekirdek_fiziksel + (reinterpret_cast<uint64_t>(&kur) - bi.cekirdek_sanal));

    sina(".rodata esli olmali", cevir(reinterpret_cast<uint64_t>(__metin_sonu), f, b));
    sina(".rodata salt okunur ve NX olmali", !(b & YAZILIR) && (b & CALISTIRILAMAZ));

    sina(".data esli olmali", cevir(reinterpret_cast<uint64_t>(&kok), f, b));
    sina(".data yazilir ve NX olmali", (b & YAZILIR) && (b & CALISTIRILAMAZ));

    sina("HHDM cekirdegi gostermeli", cevir(HHDM_TABAN + bi.cekirdek_fiziksel, f, b) && f == bi.cekirdek_fiziksel);
    sina("HHDM NX olmali", b & CALISTIRILAMAZ);
    sina("framebuffer HHDM'de olmali", cevir(HHDM_TABAN + bi.ekran.taban, f, b) && (b & YAZ_BIRLESTIR));
}

} // namespace

bool alan_cevir(uint64_t alan, uint64_t sanal, uint64_t& fiziksel, uint64_t& bayrak)
{
    const uint64_t* t = tablo(alan);
    for (int seviye = 3; seviye >= 0; seviye--) {
        const uint64_t g = t[(sanal >> (12 + 9 * seviye)) & 511];
        if (!(g & VAR)) return false;
        if (seviye == 0 || (seviye == 1 && (g & BUYUK))) {
            const uint64_t boy = seviye == 0 ? SAYFA : IKI_MB;
            fiziksel = (g & (seviye == 0 ? ADRES_4K : ADRES_2M)) + (sanal % boy);
            bayrak = g & ~(seviye == 0 ? ADRES_4K : ADRES_2M);
            return true;
        }
        if (seviye == 2 && (g & BUYUK)) cokme::panik("vmm: 1 GiB sayfa beklenmiyordu");
        t = tablo(g & ADRES_4K);
    }
    return false;
}

bool cevir(uint64_t sanal, uint64_t& fiziksel, uint64_t& bayrak)
{
    return alan_cevir(cpu::cr3() & ADRES_4K, sanal, fiziksel, bayrak);
}

uint64_t tablo_sayisi() { return tablolar; }

uint64_t cekirdek_koku() { return kok; }

uint64_t alan_olustur()
{
    kilit::KilitliBolge bolge(kilidi);
    const uint64_t yeni = pmm::ayir();
    if (!yeni) return 0;
    alan_sayfalari++;
    uint64_t* t = tablo(yeni);
    const uint64_t* c = tablo(kok);
    for (int i = 0; i < 256; i++) t[i] = 0;
    for (int i = 256; i < 512; i++) t[i] = c[i];
    return yeni;
}

bool alan_sayfa_ekle(uint64_t alan, uint64_t sanal, uint64_t bayrak, uint64_t& fiziksel)
{
    if (sanal >= KULLANICI_UST || sanal % SAYFA) return false;
    kilit::KilitliBolge bolge(kilidi);
    uint64_t* t = tablo(alan);
    for (int seviye = 3; seviye >= 1 && t; seviye--) t = alan_alt(t, (sanal >> (12 + 9 * seviye)) & 511);
    if (!t) return false;
    uint64_t& pte = t[(sanal >> 12) & 511];
    if (pte & VAR) return false;
    const uint64_t yeni = pmm::ayir();
    if (!yeni) return false;
    memset(fiz<void>(yeni), 0, SAYFA);
    alan_sayfalari++;
    pte = yeni | bayrak | VAR | KULLANICI;
    fiziksel = yeni;
    return true;
}

void alan_yok_et(uint64_t alan)
{
    kilit::KilitliBolge bolge(kilidi);
    if ((cpu::cr3() & ADRES_4K) == alan) cokme::panik("vmm: yuklu adres alani yikilamaz");
    if (alan == kok) cokme::panik("vmm: cekirdek alani yikilamaz");
    const auto birak = [](uint64_t f) {
        pmm::birak(f);
        alan_sayfalari--;
    };
    uint64_t* pml4 = tablo(alan);
    for (int a = 0; a < 256; a++) {
        if (!(pml4[a] & VAR)) continue;
        uint64_t* pdpt = tablo(pml4[a] & ADRES_4K);
        for (int b = 0; b < 512; b++) {
            if (!(pdpt[b] & VAR)) continue;
            uint64_t* pd = tablo(pdpt[b] & ADRES_4K);
            for (int c = 0; c < 512; c++) {
                if (!(pd[c] & VAR)) continue;
                uint64_t* pt = tablo(pd[c] & ADRES_4K);
                for (int d = 0; d < 512; d++)
                    if (pt[d] & VAR) birak(pt[d] & ADRES_4K);
                birak(pd[c] & ADRES_4K);
            }
            birak(pdpt[b] & ADRES_4K);
        }
        birak(pml4[a] & ADRES_4K);
    }
    birak(alan);
}

uint64_t alan_sayfa_sayisi() { return alan_sayfalari; }

void esle(uint64_t sanal, uint64_t fiziksel, uint64_t boyut, uint64_t bayrak)
{
    if (!kayma) cokme::panik("vmm: esle() kur()'dan once cagrildi");
    kilit::KilitliBolge bolge(kilidi);
    aralik_esle(sanal, fiziksel, boyut, bayrak);
}

namespace {

uint64_t kaldir_kilitli(uint64_t sanal)
{
    kilit::KilitliBolge bolge(kilidi);
    uint64_t* t = tablo(kok);
    for (int seviye = 3; seviye >= 1; seviye--) {
        const uint64_t g = t[(sanal >> (12 + 9 * seviye)) & 511];
        if (!(g & VAR)) return 0;
        if (g & BUYUK) cokme::panik("vmm: buyuk sayfa tek tek kaldirilamaz");
        t = tablo(g & ADRES_4K);
    }
    uint64_t& pte = t[(sanal >> 12) & 511];
    if (!(pte & VAR)) return 0;
    const uint64_t fiziksel = pte & ADRES_4K;
    pte = 0;
    cpu::invlpg(sanal);
    sayfa_4k--;
    return fiziksel;
}

} // namespace

// Vuruş vmm kilidi bırakıldıktan sonra: öbür çekirdek vmm'i bekliyorsa da
// posta kutusuna bakar (kilit.hpp) ama kilit zinciri kısa kalsın. Fiziksel
// sayfa çağırana ancak bütün çekirdekler sildikten sonra döner.
uint64_t kaldir(uint64_t sanal)
{
    const uint64_t fiziksel = kaldir_kilitli(sanal);
    if (fiziksel) tlb::vur(sanal);
    return fiziksel;
}

void kur(const BootInfo& bi)
{
    if (kayma) cokme::panik("vmm: iki kez kuruldu");
    islemciyi_hazirla();

    kok = yeni_tablo();
    uint64_t en_yuksek = 0;
    hhdm_kur(bi, en_yuksek);
    cekirdegi_esle(bi);
    for (unsigned i = 256; i < 512; i++) alt(tablo(kok), i);

    // Bu satırdan sonra 0–4 GiB kimlik eşlemesi yok. Çekirdek kodu, yığını ve
    // global verisi yeni ağaçta da aynı sanal adreste; geriye kalan her
    // fiziksel erişim fiz() üzerinden ve kayma hemen ardından güncelleniyor.
    cpu::cr3_yaz(kok);
    kayma = HHDM_TABAN;

    oz_sinama(bi);

    seri::yaz("Sayfa tablolari: ");
    seri::yaz_sayi(tablolar);
    seri::yaz(" tablo, ");
    seri::yaz_sayi(sayfa_2m);
    seri::yaz(" x 2 MiB + ");
    seri::yaz_sayi(sayfa_4k);
    seri::yaz(" x 4 KiB; HHDM ");
    seri::yaz_hex(HHDM_TABAN);
    seri::yaz(" (");
    seri::yaz_sayi(en_yuksek / (1024 * 1024));
    seri::yaz(" MB'a kadar)\n");
    seri::yaz("  W^X: .text R-X, .rodata R--, .data RW-; null ve yigin koruma sayfasi esli degil.\n");
}

} // namespace vmm
