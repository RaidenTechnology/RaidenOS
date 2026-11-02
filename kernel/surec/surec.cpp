#include "surec.hpp"
#include "elf.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/gdt.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

// programlar.S: her program konumdan bağımsız; ilk baytı giriş noktası.
#define PROGRAMLAR(X)                                                                          \
    X(merhaba) X(sayac) X(dongu) X(ayni_adres) X(cagri_sinama)                                 \
    X(null_oku) X(cekirdek_oku) X(hhdm_yaz) X(cekirdek_calistir) X(kod_yaz) X(yigin_calistir)  \
    X(yigin_tasma) X(kotu_rsp) X(kanonik_olmayan_rsp)                                          \
    X(cli_dene) X(hlt_dene) X(port_dene) X(cr3_dene) X(sysret_dene) X(int_dene) X(int3_dene)   \
    X(fpu_sakla) X(fpu_temiz) X(sse_istisna) X(x87_istisna) X(gecersiz_komut) X(sifira_bol)

#define BILDIR(ad) extern "C" const char prog_##ad[], prog_##ad##_son[];
PROGRAMLAR(BILDIR)
#undef BILDIR

extern "C" [[noreturn]] void kullaniciya_gir(uint64_t rip, uint64_t rsp);   // syscall.S
extern "C" char syscall_giris[];                                            // syscall.S
extern "C" [[noreturn]] void gorev_bitti();                                 // gorev.cpp

// build.ps1 üretir: user/programlar/*.cpp'den ELF'ler. Son girdi {0, 0, 0}.
struct GomuluElf {
    const char* ad;
    const uint8_t* bas;
    const uint8_t* son;
};
extern "C" const GomuluElf gomulu_elf_tablosu[];

namespace surec {

namespace {

struct Program {
    const char* ad;
    const char* bas;
    const char* son;
};

#define GIRDI(ad) {#ad, prog_##ad, prog_##ad##_son},
const Program PROGRAM_TABLOSU[] = {PROGRAMLAR(GIRDI)};
#undef GIRDI

constexpr uint64_t SAYFA = pmm::SAYFA;
constexpr uint64_t KOD_TABAN = 0x400000;
constexpr uint64_t YIGIN_UST = 0x00007FFFFFF00000;
constexpr uint64_t YIGIN_SAYFA = 8;         // altı eşlenmemiş: taşan #PF ile ölür
constexpr int AZAMI_ARG = 8;

constexpr uint64_t RFLAGS_MASKE = 0x47700;  // syscall'da temizlenen: IF, DF, TF, AC, NT, IOPL

// Sistem çağrıları ve hata kodları (Linux'la aynı sayılar, tanıdık olsun diye).
enum : uint64_t { SYS_CIKIS, SYS_YAZ, SYS_UYU, SYS_SAAT, SYS_KIMLIK };
constexpr uint64_t HATA_ADRES = static_cast<uint64_t>(-14), HATA_DEGER = static_cast<uint64_t>(-22), HATA_CAGRI = static_cast<uint64_t>(-38);
constexpr uint64_t YAZ_AZAMI = 4096, UYU_AZAMI_MS = 3600000;

// Ölüm sebebi: istisna vektörü ya da bunlardan biri.
constexpr uint64_t OLUM_YOK = 0xFFFF, OLUM_OLDURME = 0xFFFE;

enum class Durum : uint8_t { Bos, Calisiyor, Bitti };

struct Surec {
    Durum durum;
    bool sessiz;                // öz sınama: yazısı ve ölüm satırı seriye gitmez
    volatile bool oldur;
    const char* ad;
    uint64_t kimlik;            // görev kimliği
    uint64_t kok;               // PML4
    uint64_t giris, ilk_rsp;
    uint64_t cikis_kodu;
    uint64_t olum, hata_kodu, adres, rip;
    alignas(16) uint8_t fpu[512];
};

constexpr int TABLO = 16;
Surec tablo[TABLO];

// Yeni sürecin FPU durumu: varsayılan denetim yazmaçları, sıfır yazmaçlar. Firmware'in
// ya da önceki sürecin izi kalmasın.
alignas(16) uint8_t fpu_ilk[512];

bool ayni(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

const Program* program_bul(const char* ad)
{
    for (const auto& p : PROGRAM_TABLOSU)
        if (ayni(p.ad, ad)) return &p;
    return nullptr;
}

const GomuluElf* elf_bul(const char* ad)
{
    for (const GomuluElf* e = gomulu_elf_tablosu; e->ad; e++)
        if (ayni(e->ad, ad)) return e;
    return nullptr;
}

Surec* kimlikle_bul(uint64_t kimlik)
{
    for (auto& s : tablo)
        if (s.durum != Durum::Bos && s.kimlik == kimlik) return &s;
    return nullptr;
}

Surec& simdiki()
{
    Surec* s = kimlikle_bul(gorev::simdiki_kimlik());
    if (!s || s->durum != Durum::Calisiyor) cokme::panik("surec: surec olmayan gorevden sistem cagrisi");
    return *s;
}

// Boş yuva ya da en eski bitmiş süreç. Kesmeler kapalı çağrılır.
Surec* yuva_al()
{
    Surec* secilen = nullptr;
    for (auto& s : tablo) {
        if (s.durum == Durum::Bos) return &s;
        if (s.durum == Durum::Bitti && (!secilen || s.kimlik < secilen->kimlik)) secilen = &s;
    }
    return secilen;
}

[[noreturn]] void bitir(Surec& s)
{
    __asm__ volatile("cli" ::: "memory");
    // Kendi tablolarını yıkmadan önce onlardan in; çekirdek yığını üst yarıda, durur.
    gorev::fpu_kur(nullptr);
    gorev::alan_kur(vmm::cekirdek_koku());
    vmm::alan_yok_et(s.kok);
    s.kok = 0;
    s.durum = Durum::Bitti;
    gorev_bitti();
}

void surec_gorevi(void* arg)
{
    auto* s = static_cast<Surec*>(arg);
    if (s->oldur) {
        s->olum = OLUM_OLDURME;
        bitir(*s);
    }
    gorev::alan_kur(s->kok);
    gorev::fpu_kur(s->fpu);
    kullaniciya_gir(s->giris, s->ilk_rsp);
}

bool yigin_esle(uint64_t kok)
{
    for (uint64_t i = 1; i <= YIGIN_SAYFA; i++) {
        uint64_t f;
        if (!vmm::alan_sayfa_ekle(kok, YIGIN_UST - i * SAYFA, vmm::YAZILIR | vmm::CALISTIRILAMAZ, f)) return false;
    }
    return true;
}

// Yığının üstüne, _start'ın beklediği düzende: argc, argv[], NULL, metinler.
// Sürecin kendi sayfası: HHDM'den yazılır, hepsi tek sayfaya sığmalı.
bool argumanlari_diz(uint64_t kok, const char* ad, int adet, const char* const* arg, uint64_t& rsp)
{
    uint64_t f, b;
    if (adet < 0 || adet + 1 > AZAMI_ARG || !vmm::alan_cevir(kok, YIGIN_UST - SAYFA, f, b)) return false;
    auto* sayfa = vmm::fiz<uint8_t>(f);
    uint64_t ust = SAYFA;
    uint64_t adres[AZAMI_ARG];

    const auto metin_koy = [&](const char* m) {
        uint64_t n = 0;
        while (m[n]) n++;
        if (n + 1 + (AZAMI_ARG + 3) * 8 + 16 > ust) return false;
        ust -= n + 1;
        for (uint64_t i = 0; i <= n; i++) sayfa[ust + i] = static_cast<uint8_t>(m[i]);
        return true;
    };
    if (!metin_koy(ad)) return false;
    adres[0] = YIGIN_UST - SAYFA + ust;
    for (int i = 0; i < adet; i++) {
        if (!metin_koy(arg[i])) return false;
        adres[i + 1] = YIGIN_UST - SAYFA + ust;
    }

    const uint64_t argc = static_cast<uint64_t>(adet) + 1;
    ust &= ~15ull;
    ust -= (argc + 2) * 8;
    ust &= ~15ull;
    auto* d = reinterpret_cast<uint64_t*>(sayfa + ust);
    d[0] = argc;
    for (uint64_t i = 0; i < argc; i++) d[1 + i] = adres[i];
    d[1 + argc] = 0;
    rsp = YIGIN_UST - SAYFA + ust;
    return true;
}

// Adres alanını kurar: kod salt okunur + çalıştırılır, yığın yazılır + NX.
bool alan_doldur(uint64_t kok, const Program& p)
{
    const uint64_t boy = static_cast<uint64_t>(p.son - p.bas);
    for (uint64_t ofs = 0; ofs < boy; ofs += SAYFA) {
        uint64_t f;
        if (!vmm::alan_sayfa_ekle(kok, KOD_TABAN + ofs, 0, f)) return false;
        auto* h = vmm::fiz<uint8_t>(f);
        for (uint64_t i = 0; i < SAYFA && ofs + i < boy; i++) h[i] = static_cast<uint8_t>(p.bas[ofs + i]);
    }
    return yigin_esle(kok);
}

uint64_t baslat_ic(const char* program, bool sessiz, int arg_adet = 0, const char* const* arg = nullptr)
{
    const Program* p = program_bul(program);
    const GomuluElf* e = p ? nullptr : elf_bul(program);
    if (!p && !e) return 0;
    const uint64_t kok = vmm::alan_olustur();
    if (!kok) return 0;

    // Ham programlar argüman almaz; yığın sınamaları rsp'nin tepede başlamasına güvenir.
    uint64_t giris = KOD_TABAN, rsp = YIGIN_UST;
    bool oldu;
    if (p) {
        oldu = alan_doldur(kok, *p);
    } else {
        const char* neden = nullptr;
        oldu = elf::yukle(e->bas, static_cast<uint64_t>(e->son - e->bas), kok, giris, neden) && yigin_esle(kok) &&
               argumanlari_diz(kok, e->ad, arg_adet, arg, rsp);
        if (neden && !sessiz) {
            seri::yaz("surec: ");
            seri::yaz(e->ad);
            seri::yaz(": ");
            seri::yaz(neden);
            seri::yaz('\n');
        }
    }
    if (!oldu) {
        vmm::alan_yok_et(kok);
        return 0;
    }

    // Yuva doldurulmadan görev çalışmaya başlamasın.
    cpu::KesmesizBolge bolge;
    Surec* s = yuva_al();
    if (!s) {
        vmm::alan_yok_et(kok);
        return 0;
    }
    *s = Surec{};
    s->sessiz = sessiz;
    s->ad = p ? p->ad : e->ad;
    s->kok = kok;
    s->giris = giris;
    s->ilk_rsp = rsp;
    s->olum = OLUM_YOK;
    for (unsigned i = 0; i < sizeof s->fpu; i++) s->fpu[i] = fpu_ilk[i];
    s->durum = Durum::Calisiyor;
    s->kimlik = gorev::olustur(s->ad, surec_gorevi, s);
    if (!s->kimlik) {
        s->durum = Durum::Bos;
        vmm::alan_yok_et(kok);
        return 0;
    }
    return s->kimlik;
}

// [adres, adres+boy) sürecin okuyabileceği eşli sayfalar mı?
bool kullanici_okunur(uint64_t kok, uint64_t adres, uint64_t boy)
{
    if (adres >= vmm::KULLANICI_UST || boy > vmm::KULLANICI_UST - adres) return false;
    if (!boy) return true;
    const uint64_t son = (adres + boy - 1) & ~(SAYFA - 1);
    for (uint64_t s = adres & ~(SAYFA - 1);; s += SAYFA) {
        uint64_t f, b;
        if (!vmm::alan_cevir(kok, s, f, b) || !(b & vmm::KULLANICI)) return false;
        if (s == son) return true;
    }
}

uint64_t yaz_cagrisi(Surec& s, uint64_t adres, uint64_t boy)
{
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    for (uint64_t i = 0; i < boy; i++) {
        uint64_t f, b;
        if (!vmm::alan_cevir(s.kok, adres + i, f, b)) return HATA_ADRES;
        const uint8_t k = *vmm::fiz<const uint8_t>(f);
        if (s.sessiz || k == '\r') continue;
        // Süreç de kaçış dizisiyle terminali bozamasın.
        seri::yaz(k == '\n' || (k >= 0x20 && k < 0x7F) ? static_cast<char>(k) : '.');
    }
    return boy;
}

uint64_t uyu_cagrisi(Surec& s, uint64_t ms)
{
    if (ms > UYU_AZAMI_MS) return HATA_DEGER;
    const uint64_t hedef = cpu::tsc() + ms * (zaman::tsc_hz() / 1000);
    while (cpu::tsc() < hedef && !s.oldur) gorev::uyu(hedef);
    return 0;
}

} // namespace

// syscall.S buraya kesmeler açık, sürecin çekirdek yığınında gelir.
extern "C" uint64_t syscall_isle(uint64_t no, uint64_t a1, uint64_t a2)
{
    Surec& s = simdiki();
    uint64_t sonuc = HATA_CAGRI;
    switch (no) {
    case SYS_CIKIS:
        s.cikis_kodu = a1;
        bitir(s);
    case SYS_YAZ: sonuc = yaz_cagrisi(s, a1, a2); break;
    case SYS_UYU: sonuc = uyu_cagrisi(s, a1); break;
    case SYS_SAAT: sonuc = zaman::ms(); break;
    case SYS_KIMLIK: sonuc = s.kimlik; break;
    default: break;
    }
    donus_denetimi();
    return sonuc;
}

void kur()
{
    using namespace cpu;
    msr_yaz(MSR_EFER, msr_oku(MSR_EFER) | EFER_SCE);
    // sysret'te CS = taban+16, SS = taban+8: gdt.hpp'deki sıra bunun için.
    msr_yaz(MSR_STAR, static_cast<uint64_t>(gdt::CEKIRDEK_VERI) << 48 | static_cast<uint64_t>(gdt::CEKIRDEK_KOD) << 32);
    msr_yaz(MSR_LSTAR, reinterpret_cast<uint64_t>(syscall_giris));
    msr_yaz(MSR_FMASK, RFLAGS_MASKE);

    // Çekirdek FPU kullanmıyor (-mgeneral-regs-only). Süreç için temiz bir durum
    // hazırla; çekirdek görevlerinde TS açık kalır, kazara kullanım panik olur.
    uint64_t cr4_yeni = cr4() | CR4_OSFXSR | CR4_OSXMMEXCPT;
    cr4_yaz(cr4_yeni);
    cr0_yaz((cr0() | CR0_MP | CR0_NE) & ~(CR0_EM | CR0_TS));
    __asm__ volatile("fninit");
    fxsave(fpu_ilk);
    for (unsigned i = 32; i < 416; i++) fpu_ilk[i] = 0;     // ST0-7 ve XMM0-15
    *reinterpret_cast<uint32_t*>(fpu_ilk + 24) = 0x1F80;    // MXCSR: hepsi maskeli
    cr0_yaz(cr0() | CR0_TS);

    bool smep = false, smap = false, umip = false;
    if (cpuid(0).eax >= 7) {
        const CpuidSonucu y = cpuid(7);
        smep = y.ebx & (1u << 7);
        smap = y.ebx & (1u << 20);
        umip = y.ecx & (1u << 2);
    }
    if (smep) cr4_yeni |= CR4_SMEP;
    if (smap) cr4_yeni |= CR4_SMAP;         // çekirdek süreç belleğine HHDM'den erişir
    if (umip) cr4_yeni |= CR4_UMIP;
    cr4_yaz(cr4_yeni);

    seri::yaz("Surecler  : syscall acik, FPU/SSE surec basina; SMEP ");
    seri::yaz(smep ? "acik" : "yok");
    seri::yaz(", SMAP ");
    seri::yaz(smap ? "acik" : "yok");
    seri::yaz(", UMIP ");
    seri::yaz(umip ? "acik" : "yok");
    seri::yaz('\n');
}

uint64_t baslat(const char* program, int arg_adet, const char* const* arg) { return baslat_ic(program, false, arg_adet, arg); }

bool oldur(uint64_t kimlik)
{
    cpu::KesmesizBolge bolge;
    Surec* s = kimlikle_bul(kimlik);
    if (!s || s->durum != Durum::Calisiyor) return false;
    s->oldur = true;
    gorev::durt(kimlik);
    return true;
}

uint64_t ada_gore_bul(const char* ad)
{
    cpu::KesmesizBolge bolge;
    for (const auto& s : tablo) {
        if (s.durum != Durum::Calisiyor) continue;
        if (ayni(s.ad, ad)) return s.kimlik;
    }
    return 0;
}

bool bitmesini_bekle(uint64_t kimlik, uint32_t zaman_asimi_ms)
{
    const uint64_t bitis = zaman::ms() + zaman_asimi_ms;
    for (;;) {
        Surec* s = kimlikle_bul(kimlik);
        if (!s || s->durum == Durum::Bitti) return true;
        if (zaman::ms() >= bitis) return false;
        zaman::bekle_ms(1);
    }
}

void programlari_yaz()
{
    int sutun = 0;
    seri::yaz("  C++:");
    for (const GomuluElf* e = gomulu_elf_tablosu; e->ad; e++) {
        seri::yaz(sutun++ % 4 ? "  " : "\n  ");
        seri::yaz(e->ad);
    }
    seri::yaz("\n  sinama:");
    sutun = 0;
    for (const auto& p : PROGRAM_TABLOSU) {
        seri::yaz(sutun++ % 4 ? "  " : "\n  ");
        seri::yaz(p.ad);
    }
    seri::yaz('\n');
}

void listele()
{
    seri::yaz("  KIMLIK  DURUM\n");
    for (const auto& s : tablo) {
        if (s.durum == Durum::Bos) continue;
        seri::yaz("  ");
        seri::yaz_sayi(s.kimlik);
        seri::yaz("  ");
        seri::yaz(s.ad);
        if (s.durum == Durum::Calisiyor) {
            seri::yaz(s.oldur ? ": oluyor\n" : ": calisiyor\n");
        } else if (s.olum == OLUM_YOK) {
            seri::yaz(": bitti, cikis ");
            seri::yaz_sayi(s.cikis_kodu);
            seri::yaz('\n');
        } else if (s.olum == OLUM_OLDURME) {
            seri::yaz(": olduruldu\n");
        } else {
            seri::yaz(": coktu, ");
            seri::yaz(cokme::istisna_adi(s.olum));
            seri::yaz('\n');
        }
    }
}

void istisna(const KesmeBilgisi& b)
{
    Surec& s = simdiki();
    s.olum = b.vektor;
    s.hata_kodu = b.hata_kodu;
    s.adres = cpu::cr2();
    s.rip = b.rip;
    if (!s.sessiz) {
        seri::yaz("surec ");
        seri::yaz_sayi(s.kimlik);
        seri::yaz(" (");
        seri::yaz(s.ad);
        seri::yaz("): ");
        seri::yaz(cokme::istisna_adi(b.vektor));
        seri::yaz(", RIP ");
        seri::yaz_hex(b.rip);
        if (b.vektor == 14) {
            seri::yaz(", adres ");
            seri::yaz_hex(s.adres);
        }
        seri::yaz("; sonlandirildi, sistem calisiyor\n");
    }
    bitir(s);
}

void donus_denetimi()
{
    Surec* s = kimlikle_bul(gorev::simdiki_kimlik());
    if (s && s->durum == Durum::Calisiyor && s->oldur) {
        s->olum = OLUM_OLDURME;
        if (!s->sessiz) {
            seri::yaz("surec ");
            seri::yaz_sayi(s->kimlik);
            seri::yaz(" (");
            seri::yaz(s->ad);
            seri::yaz("): sonlandirildi\n");
        }
        bitir(*s);
    }
}

// ---- Öz sınama ------------------------------------------------------------

namespace {

constexpr uint64_t HERHANGI = ~0ull;
// Sayfa hatası kodu: P=1 (izin), W=2, U=4, I=16 (komut okuma).
constexpr uint64_t PF_U = 4, PF_P = 1, PF_W = 2, PF_I = 16;

struct Beklenti {
    const char* program;
    uint64_t olum;      // OLUM_YOK: normal çıkış, kod 0
    uint64_t hata;
};

constexpr Beklenti BEKLENTILER[] = {
    {"merhaba", OLUM_YOK, 0},
    {"cagri_sinama", OLUM_YOK, 0},
    // Bellek: çekirdek görünmez, kod yazılmaz, yığın çalışmaz, taşan yığın ölür.
    {"null_oku", 14, PF_U},
    {"cekirdek_oku", 14, PF_U | PF_P},
    {"hhdm_yaz", 14, PF_U | PF_P | PF_W},
    {"cekirdek_calistir", 14, PF_U | PF_P | PF_I},
    {"kod_yaz", 14, PF_U | PF_P | PF_W},
    {"yigin_calistir", 14, PF_U | PF_P | PF_I},
    {"yigin_tasma", 14, PF_U | PF_W},
    // Kötü rsp ile syscall: çekirdek kendi yığınına geçer, süreç dönünce ölür.
    {"kotu_rsp", 14, PF_U | PF_P | PF_W},
    // Ayrıcalıklı komutlar ve çekirdek kapıları.
    {"cli_dene", 13, HERHANGI},
    {"hlt_dene", 13, HERHANGI},
    {"port_dene", 13, HERHANGI},
    {"cr3_dene", 13, HERHANGI},
    {"sysret_dene", 13, HERHANGI},
    {"int_dene", 13, HERHANGI},
    {"int3_dene", 13, HERHANGI},
    {"x87_istisna", 16, HERHANGI},
    {"gecersiz_komut", 6, HERHANGI},
    {"sifira_bol", 0, HERHANGI},
    // ELF: argümansız C++ programı, segment izinleri sayfaya geçmiş olmalı.
    {"cpp_sinama", OLUM_YOK, 0},
    {"rodata_yaz", 14, PF_U | PF_P | PF_W},
};

void yanlis(const char* program, const char* neden)
{
    seri::yaz("surec oz sinama: ");
    seri::yaz(program);
    seri::yaz(": ");
    seri::yaz(neden);
    seri::yaz('\n');
    cokme::panik("surec oz sinama basarisiz");
}

Surec& bitene_dek(const char* program, uint64_t kimlik)
{
    if (!kimlik) yanlis(program, "baslatilamadi");
    if (!bitmesini_bekle(kimlik, 5000)) yanlis(program, "bitmedi");
    Surec* s = kimlikle_bul(kimlik);
    if (!s) yanlis(program, "tablodan silindi");
    return *s;
}

} // namespace

void oz_sinama()
{
    const uint64_t alan_once = vmm::alan_sayfa_sayisi();
    uint32_t adet = 0;

    for (const auto& b : BEKLENTILER) {
        Surec& s = bitene_dek(b.program, baslat_ic(b.program, true));
        if (s.olum != b.olum) {
            seri::yaz("surec oz sinama: olum ");
            seri::yaz_hex(s.olum);
            seri::yaz(", cikis ");
            seri::yaz_sayi(s.cikis_kodu);
            seri::yaz('\n');
            yanlis(b.program, "beklenen sebeple bitmedi");
        }
        if (b.olum == OLUM_YOK && s.cikis_kodu) yanlis(b.program, "cikis kodu sifir degil");
        if (b.olum != OLUM_YOK && b.hata != HERHANGI && s.hata_kodu != b.hata) yanlis(b.program, "hata kodu beklenen degil");
        adet++;
    }

    // Kanonik olmayan rsp: işlemciye göre #SS ya da #GP; ikisi de sürecin ölümü.
    {
        Surec& s = bitene_dek("kanonik_olmayan_rsp", baslat_ic("kanonik_olmayan_rsp", true));
        if (s.olum != 12 && s.olum != 13) yanlis("kanonik_olmayan_rsp", "beklenen sebeple bitmedi");
        adet++;
    }

    // Argümanlar: yığından doğru okunmalı; fazlası ve dev metin reddedilmeli.
    {
        const char* const iki[] = {"bir", "iki"};
        const Surec& s = bitene_dek("cpp_sinama", baslat_ic("cpp_sinama", true, 2, iki));
        if (s.olum != OLUM_YOK || s.cikis_kodu) yanlis("cpp_sinama", "argumanlar yanlis");
        adet++;

        const char* const cok[AZAMI_ARG] = {"1", "2", "3", "4", "5", "6", "7", "8"};
        if (baslat_ic("cpp_sinama", true, AZAMI_ARG, cok)) yanlis("cpp_sinama", "fazla arguman kabul edildi");
        static char dev[SAYFA + 1];
        for (uint64_t i = 0; i < SAYFA; i++) dev[i] = 'a';
        const char* const buyuk[] = {dev};
        if (baslat_ic("cpp_sinama", true, 1, buyuk)) yanlis("cpp_sinama", "dev arguman kabul edildi");
    }

    // Maskesiz SSE hatası gerçek işlemcide #XM ile öldürür; QEMU'nun yazılım
    // emülasyonu (TCG) #XM üretmez, program sürer. İkisinde de çekirdek ayakta kalmalı.
    {
        Surec& s = bitene_dek("sse_istisna", baslat_ic("sse_istisna", true));
        if (s.olum != 19 && !(s.olum == OLUM_YOK && s.cikis_kodu == 99)) yanlis("sse_istisna", "beklenen sebeple bitmedi");
        adet++;
    }

    // Aynı anda: iki süreç aynı sanal adreste farklı değer tutar, biri çökerken
    // öteki etkilenmez, sonsuz döngü işlemciyi alamaz.
    const uint64_t a = baslat_ic("ayni_adres", true), b = baslat_ic("ayni_adres", true);
    const uint64_t coken = baslat_ic("null_oku", true), inatci = baslat_ic("dongu", true);
    const uint64_t f1 = baslat_ic("fpu_sakla", true), f2 = baslat_ic("fpu_sakla", true);
    if (!a || !b || !coken || !inatci || !f1 || !f2) yanlis("eszamanli", "baslatilamadi");
    {
        uint64_t fa, fb, bayrak;
        Surec* sa = kimlikle_bul(a);
        Surec* sb = kimlikle_bul(b);
        cpu::KesmesizBolge bolge;
        if (sa->kok && sb->kok) {
            if (sa->kok == sb->kok) yanlis("ayni_adres", "adres alanlari ayni");
            if (!vmm::alan_cevir(sa->kok, KOD_TABAN, fa, bayrak) || !vmm::alan_cevir(sb->kok, KOD_TABAN, fb, bayrak) || fa == fb)
                yanlis("ayni_adres", "kod sayfalari paylasiliyor");
            if (vmm::alan_cevir(sa->kok, reinterpret_cast<uint64_t>(&kur), fa, bayrak) && (bayrak & vmm::KULLANICI))
                yanlis("ayni_adres", "cekirdek surece acik");
        }
    }
    if (bitene_dek("ayni_adres", a).cikis_kodu || kimlikle_bul(a)->olum != OLUM_YOK) yanlis("ayni_adres", "deger bozuldu");
    if (bitene_dek("ayni_adres", b).cikis_kodu || kimlikle_bul(b)->olum != OLUM_YOK) yanlis("ayni_adres", "deger bozuldu");
    if (bitene_dek("null_oku", coken).olum != 14) yanlis("null_oku", "cokmedi");
    {
        const Surec& s1 = bitene_dek("fpu_sakla", f1);
        if (s1.olum != OLUM_YOK || s1.cikis_kodu) yanlis("fpu_sakla", "yazmaclar karisti");
        const Surec& s2 = bitene_dek("fpu_sakla", f2);
        if (s2.olum != OLUM_YOK || s2.cikis_kodu) yanlis("fpu_sakla", "yazmaclar karisti");
    }
    adet += 5;

    // Öteki süreçlerin değerleri yazmaçlardayken başlayan süreç sıfır görmeli.
    {
        const Surec& t = bitene_dek("fpu_temiz", baslat_ic("fpu_temiz", true));
        if (t.olum != OLUM_YOK || t.cikis_kodu) yanlis("fpu_temiz", "onceki surecin izi kaldi");
        adet++;
    }

    zaman::bekle_ms(20);                    // buraya dönebildik: döngü önlendi
    if (!oldur(inatci)) yanlis("dongu", "kendiliginden bitti");
    if (bitene_dek("dongu", inatci).olum != OLUM_OLDURME) yanlis("dongu", "oldurulemedi");
    adet++;

    if (vmm::alan_sayfa_sayisi() != alan_once) yanlis("bellek", "surec sayfalari geri donmedi");

    // Öz sınama izi kalmasın: `ps` boş başlasın.
    {
        cpu::KesmesizBolge bolge;
        for (auto& s : tablo) s = Surec{};
    }

    seri::yaz("surec oz sinama: ");
    seri::yaz_sayi(adet);
    seri::yaz(" program dogru bitti (cekirdek okuma, ayricalikli komut, W^X, kotu isaretci, kotu yigin, FPU ayrimi); bellek geri dondu.\n");
}

} // namespace surec
