#include "surec.hpp"
#include "elf.hpp"
#include "../../user/rt/abi.hpp"
#include "../ag/ag.hpp"
#include "../ag/dhcp.hpp"
#include "../ag/tcp.hpp"
#include "../kripto/rastgele.hpp"
#include "../ag/udp.hpp"
#include "../ag/yakala.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/gdt.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../denetim.hpp"
#include "../dosya/dosya.hpp"
#include "../gorev.hpp"
#include "../gosteri/pencere.hpp"
#include "../surucu/fare.hpp"
#include "../surucu/kart.hpp"
#include "../surucu/klavye.hpp"
#include "../surucu/rtc.hpp"
#include "../surucu/seri.hpp"
#include "../surucu/virtio_ag.hpp"
#include "../yetki.hpp"
#include "../zaman.hpp"

#define PROGRAMLAR(X)                                                                          \
    X(merhaba) X(sayac) X(dongu) X(ayni_adres) X(cagri_sinama)                                 \
    X(null_oku) X(cekirdek_oku) X(hhdm_yaz) X(cekirdek_calistir) X(kod_yaz) X(yigin_calistir)  \
    X(yigin_tasma) X(kotu_rsp) X(kanonik_olmayan_rsp)                                          \
    X(cli_dene) X(hlt_dene) X(port_dene) X(cr3_dene) X(sysret_dene) X(int_dene) X(int3_dene)   \
    X(fpu_sakla) X(fpu_temiz) X(sse_istisna) X(x87_istisna) X(gecersiz_komut) X(sifira_bol)   \
    X(gs_oku)
#define BILDIR(ad) extern "C" const char prog_##ad[], prog_##ad##_son[];
PROGRAMLAR(BILDIR)
#undef BILDIR
extern "C" [[noreturn]] void kullaniciya_gir(uint64_t rip, uint64_t rsp);
extern "C" char syscall_giris[];
extern "C" [[noreturn]] void gorev_bitti();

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
constexpr uint64_t YIGIN_SAYFA = 8;
constexpr int AZAMI_ARG = 17;
constexpr uint64_t RFLAGS_MASKE = 0x47700;
constexpr uint64_t hata(abi::Hata h) { return static_cast<uint64_t>(h); }
constexpr uint64_t HATA_ADRES = hata(abi::HATA_ADRES), HATA_DEGER = hata(abi::HATA_DEGER), HATA_CAGRI = hata(abi::HATA_CAGRI);
constexpr uint64_t HATA_IZIN = hata(abi::HATA_IZIN), HATA_TANITICI = hata(abi::HATA_TANITICI), HATA_BELLEK = hata(abi::HATA_BELLEK);
constexpr uint64_t YAZ_AZAMI = abi::GIRIS_CIKIS_AZAMI, UYU_AZAMI_MS = 3600000;
constexpr uint32_t AG_PARCA = 512;
constexpr uint32_t AG_KONTROL_MS = 50;
constexpr uint64_t OBEK_AZAMI = 256 * 1024 * 1024;
constexpr uint64_t OBEK_YEDEK_SAYFA = 32 * 1024 * 1024 / SAYFA;
constexpr uint64_t OLUM_YOK = 0xFFFF, OLUM_OLDURME = 0xFFFE;
enum class Durum : uint8_t { Bos, Calisiyor, Bitti };
struct AcikDosya {
    uint16_t dugum_art;
    uint8_t kip;
    uint64_t konum;
};
struct Surec {
    Durum durum;
    bool sessiz;
    bool gecici;
    bool kabuk;
    bool sinanan;
    bool toplanacak;
    bool beslenen;
    bool girdi_kapali;
    volatile bool oldur;
    const char* ad;
    uint64_t kimlik;
    uint64_t kok;
    uint64_t giris, ilk_rsp;
    uint32_t yetenek;
    uint32_t tcp_maske;
    uint32_t dinle_maske;
    uint32_t udp_maske;
    AcikDosya dosyalar[abi::DOSYA_TANITICI_AZAMI];
    uint64_t obek_son;
    uint64_t cikis_kodu;
    uint64_t olum, hata_kodu, adres, rip;
    uint32_t girdi_boy, girdi_konum;
    uint64_t cikti_toplam;
    uint64_t ust, okunan;
    uint32_t jeton;
    uint64_t jeton_ms;
    alignas(16) uint8_t fpu[512];
};
constexpr int TABLO = 18;
Surec tablo[TABLO];
constexpr uint64_t CIKTI_HALKA = 4096;
struct SinamaTamponu {
    char girdi[abi::GIRIS_CIKIS_AZAMI];
    char cikti[CIKTI_HALKA];
};
SinamaTamponu sinama_tampon[TABLO];
SinamaTamponu& tampon(const Surec& s) { return sinama_tampon[&s - tablo]; }

struct SinamaGirdisi {
    uint64_t kok, adres;
    uint32_t boy;
    uint64_t ust;
    bool beslenen;
};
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
bool verilebilir(const Surec& s) { return s.durum == Durum::Bitti && !s.toplanacak; }
Surec* yuva_al(bool gecici, bool kabuk)
{
    Surec& ayrik = tablo[TABLO - 1];
    Surec& kabuk_yuvasi = tablo[TABLO - 2];
    if (gecici) return ayrik.durum == Durum::Bos || verilebilir(ayrik) ? &ayrik : nullptr;
    if (kabuk) return kabuk_yuvasi.durum != Durum::Calisiyor ? &kabuk_yuvasi : nullptr;
    Surec* secilen = nullptr;
    for (auto& s : tablo) {
        if (&s == &ayrik || &s == &kabuk_yuvasi) continue;
        if (s.durum == Durum::Bos) return &s;
        if (verilebilir(s) && (!secilen || s.kimlik < secilen->kimlik)) secilen = &s;
    }
    return secilen;
}
[[noreturn]] void bitir(Surec& s)
{
    __asm__ volatile("cli" ::: "memory");
    for (int t = 0; t < 32; t++)
        if (s.tcp_maske >> t & 1) tcp::birak(t);
    s.tcp_maske = 0;
    for (int d = 0; d < tcp::DINLEYICI_AZAMI; d++)
        if (s.dinle_maske >> d & 1) tcp::dinlemeyi_kapat(d);
    s.dinle_maske = 0;
    for (int t = 0; t < udp::YUVA_AZAMI; t++) {
        if (s.udp_maske >> t & 1) udp::kapat(t);
    }
    s.udp_maske = 0;
    for (auto& d : s.dosyalar) {
        if (d.dugum_art) dosya::kapat(d.dugum_art - 1, d.kip);
        d.dugum_art = 0;
    }
    for (auto& t : tablo) {
        if (t.durum == Durum::Bos || t.ust != s.kimlik) continue;
        t.toplanacak = false;
        if (t.durum == Durum::Calisiyor) {
            t.oldur = true;
            gorev::durt(t.kimlik);
        }
    }
    yakala::kapat(s.kimlik);
    kart::kapat(s.kimlik);
    pencere::sahibinkileri_kapat(s.kimlik);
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
void kullanicidan_al(uint64_t kok, uint64_t adres, uint8_t* hedef, uint64_t boy);
uint64_t baslat_ic(const char* program, bool sessiz, uint32_t yetenek = 0, int arg_adet = 0, const char* const* arg = nullptr, const SinamaGirdisi* sg = nullptr, bool gecici = false, uint64_t* kimlik_yaz = nullptr, bool kabuk = false)
{
    const Program* p = program_bul(program);
    const GomuluElf* e = p ? nullptr : elf_bul(program);
    if (!p && !e) return 0;
    const uint64_t kok = vmm::alan_olustur();
    if (!kok) return 0;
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
    cpu::KesmesizBolge bolge;
    Surec* s = yuva_al(gecici, kabuk);
    if (!s) {
        vmm::alan_yok_et(kok);
        return 0;
    }
    *s = Surec{};
    s->sessiz = sessiz;
    s->gecici = gecici;
    s->kabuk = kabuk;
    s->ad = p ? p->ad : e->ad;
    s->kok = kok;
    s->giris = giris;
    s->ilk_rsp = rsp;
    s->yetenek = yetenek;
    s->obek_son = abi::OBEK_TABAN;
    s->olum = OLUM_YOK;
    s->jeton = abi::DENETIM_JETON_AZAMI;
    s->jeton_ms = zaman::ms();
    if (sg) {
        s->sinanan = s->toplanacak = true;
        s->beslenen = sg->beslenen;
        s->girdi_boy = sg->boy;
        s->ust = sg->ust;
        kullanicidan_al(sg->kok, sg->adres, reinterpret_cast<uint8_t*>(tampon(*s).girdi), sg->boy);
    }
    for (unsigned i = 0; i < sizeof s->fpu; i++) s->fpu[i] = fpu_ilk[i];
    s->durum = Durum::Calisiyor;
    s->kimlik = gorev::olustur(s->ad, surec_gorevi, s);
    if (!s->kimlik) {
        s->durum = Durum::Bos;
        vmm::alan_yok_et(kok);
        return 0;
    }
    if (kimlik_yaz) *kimlik_yaz = s->kimlik;
    return s->kimlik;
}
bool kullanici_erisir(uint64_t kok, uint64_t adres, uint64_t boy, uint64_t gereken)
{
    if (adres >= vmm::KULLANICI_UST || boy > vmm::KULLANICI_UST - adres) return false;
    if (!boy) return true;
    const uint64_t son = (adres + boy - 1) & ~(SAYFA - 1);
    for (uint64_t s = adres & ~(SAYFA - 1);; s += SAYFA) {
        uint64_t f, b;
        if (!vmm::alan_cevir(kok, s, f, b) || (b & gereken) != gereken) return false;
        if (s == son) return true;
    }
}
bool kullanici_okunur(uint64_t kok, uint64_t adres, uint64_t boy) { return kullanici_erisir(kok, adres, boy, vmm::KULLANICI); }
bool kullanici_yazilir(uint64_t kok, uint64_t adres, uint64_t boy) { return kullanici_erisir(kok, adres, boy, vmm::KULLANICI | vmm::YAZILIR); }
uint64_t sayfa_parcasi(uint64_t adres, uint64_t kalan)
{
    const uint64_t n = SAYFA - adres % SAYFA;
    return n < kalan ? n : kalan;
}
void kullanicidan_al(uint64_t kok, uint64_t adres, uint8_t* hedef, uint64_t boy)
{
    for (uint64_t i = 0, n; i < boy; i += n) {
        n = sayfa_parcasi(adres + i, boy - i);
        uint64_t f, b;
        if (vmm::alan_cevir(kok, adres + i, f, b)) __builtin_memcpy(hedef + i, vmm::fiz<const uint8_t>(f), n);
        else __builtin_memset(hedef + i, 0, n);
    }
}
void kullaniciya_ver(uint64_t kok, uint64_t adres, const uint8_t* kaynak, uint64_t boy)
{
    for (uint64_t i = 0, n; i < boy; i += n) {
        n = sayfa_parcasi(adres + i, boy - i);
        uint64_t f, b;
        if (vmm::alan_cevir(kok, adres + i, f, b)) __builtin_memcpy(vmm::fiz<uint8_t>(f), kaynak + i, n);
    }
}
int utf8_boyu(const uint8_t* d, uint64_t kalan)
{
    const uint8_t k = d[0];
    int boy;
    uint8_t alt = 0x80, ust = 0xBF;
    if (k >= 0xC2 && k <= 0xDF) {
        boy = 2;
        if (k == 0xC2) alt = 0xA0;
    } else if (k >= 0xE0 && k <= 0xEF) {
        boy = 3;
        if (k == 0xE0) alt = 0xA0;
        if (k == 0xED) ust = 0x9F;
    } else if (k >= 0xF0 && k <= 0xF4) {
        boy = 4;
        if (k == 0xF0) alt = 0x90;
        if (k == 0xF4) ust = 0x8F;
    } else {
        return 0;
    }
    if (kalan < static_cast<uint64_t>(boy) || d[1] < alt || d[1] > ust) return 0;
    for (int i = 2; i < boy; i++)
        if (d[i] < 0x80 || d[i] > 0xBF) return 0;
    return boy;
}
uint64_t denetim_ekle_cagrisi(Surec& s, uint64_t adres, uint64_t boy)
{
    if (!boy || boy > abi::DENETIM_METIN_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    char m[abi::DENETIM_METIN_AZAMI];
    kullanicidan_al(s.kok, adres, reinterpret_cast<uint8_t*>(m), boy);
    for (uint64_t i = 0; i < boy; i++)
        if (static_cast<uint8_t>(m[i]) < 0x20 || m[i] == 0x7F) return HATA_DEGER;
    const uint64_t simdi = zaman::ms();
    const uint64_t dolan = (simdi - s.jeton_ms) / abi::DENETIM_JETON_MS;
    if (s.jeton + dolan >= abi::DENETIM_JETON_AZAMI) {
        s.jeton = abi::DENETIM_JETON_AZAMI;
        s.jeton_ms = simdi;
    } else {
        s.jeton += static_cast<uint32_t>(dolan);
        s.jeton_ms += dolan * abi::DENETIM_JETON_MS;
    }
    if (!s.jeton) {
        denetim::kaydet(denetim::Olay::UygulamaSiniri, s.kimlik, s.ad);
        return hata(abi::HATA_MESGUL);
    }
    s.jeton--;
    denetim::kaydet(denetim::Olay::Uygulama, s.kimlik, s.ad, 0, 0, m, static_cast<uint32_t>(boy));
    return 0;
}
uint64_t yaz_cagrisi(Surec& s, uint64_t adres, uint64_t boy)
{
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    if (s.sinanan) {
        SinamaTamponu& t = tampon(s);
        for (uint64_t i = 0; i < boy; i += AG_PARCA) {
            uint8_t parca[AG_PARCA];
            const uint64_t kac = boy - i < AG_PARCA ? boy - i : AG_PARCA;
            kullanicidan_al(s.kok, adres + i, parca, kac);
            for (uint64_t j = 0; j < kac; j++) {
                while (s.ust && s.cikti_toplam - __atomic_load_n(&s.okunan, __ATOMIC_ACQUIRE) >= CIKTI_HALKA) {
                    if (s.oldur) return hata(abi::HATA_KESILDI);
                    zaman::bekle_ms(1);
                }
                t.cikti[s.cikti_toplam % CIKTI_HALKA] = static_cast<char>(parca[j]);
                __atomic_store_n(&s.cikti_toplam, s.cikti_toplam + 1, __ATOMIC_RELEASE);
            }
        }
        return boy;
    }
    if (s.sessiz) return boy;
    seri::YazimKilidi kilit;
    uint8_t parca[AG_PARCA];
    uint64_t i = 0;
    while (i < boy) {
        const uint64_t kac = boy - i < AG_PARCA ? boy - i : AG_PARCA;
        kullanicidan_al(s.kok, adres + i, parca, kac);
        const uint64_t sinir = i + kac == boy ? kac : kac - 3;
        uint64_t j = 0;
        while (j < sinir) {
            const uint8_t k = parca[j];
            if (k == '\r') {
                j++;
            } else if (k == '\n' || k == '\t' || (k >= 0x20 && k < 0x7F)) {
                seri::yaz(static_cast<char>(k));
                j++;
            } else if (const int n = utf8_boyu(parca + j, kac - j)) {
                for (int m = 0; m < n; m++) seri::yaz(static_cast<char>(parca[j + m]));
                j += static_cast<uint64_t>(n);
            } else {
                seri::yaz('.');
                j++;
            }
        }
        i += j;
    }
    return boy;
}

constexpr uint32_t GIRDI_BOY = abi::GIRIS_CIKIS_AZAMI;
constexpr uint64_t GIRDI_KONTROL_MS = 10;
uint64_t on_plan;
char girdi[GIRDI_BOY];
uint32_t girdi_bas, girdi_adet;
volatile bool girdi_bitti;
bool girdi_gizli, gizli_asti;
const char* girdi_kaynak = "";
uint64_t satir_oku_cagrisi(Surec& s, uint64_t adres, uint64_t boy, uint64_t ms)
{
    if (!boy || boy > YAZ_AZAMI || ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy)) return HATA_ADRES;
    const uint64_t bitis = ms ? cpu::tsc() + ms * (zaman::tsc_hz() / 1000) : 0;
    if (s.sinanan) {
        const SinamaTamponu& t = tampon(s);
        constexpr uint32_t G = abi::GIRIS_CIKIS_AZAMI;
        for (;;) {
            const bool kapali = !s.beslenen || __atomic_load_n(&s.girdi_kapali, __ATOMIC_ACQUIRE);
            const uint32_t var = __atomic_load_n(&s.girdi_boy, __ATOMIC_ACQUIRE) - s.girdi_konum;
            uint32_t n = 0;
            bool tam = false;
            while (n < var && n < boy && !tam) tam = t.girdi[(s.girdi_konum + n++) % G] == '\n';
            if (tam || n == boy || kapali) {
                const uint32_t i = s.girdi_konum % G, ilk = n < G - i ? n : G - i;
                kullaniciya_ver(s.kok, adres, reinterpret_cast<const uint8_t*>(t.girdi + i), ilk);
                kullaniciya_ver(s.kok, adres + ilk, reinterpret_cast<const uint8_t*>(t.girdi), n - ilk);
                __atomic_store_n(&s.girdi_konum, s.girdi_konum + n, __ATOMIC_RELEASE);
                return n;
            }
            if (s.oldur) return hata(abi::HATA_KESILDI);
            const uint64_t simdi = cpu::tsc();
            if (bitis && simdi >= bitis) return hata(abi::HATA_ZAMAN_ASIMI);
            const uint64_t uyan = simdi + GIRDI_KONTROL_MS * (zaman::tsc_hz() / 1000);
            gorev::uyu(bitis && bitis < uyan ? bitis : uyan);
        }
    }
    if (s.kimlik != on_plan) return HATA_IZIN;
    for (;;) {
        uint8_t parca[AG_PARCA];
        uint32_t n = 0;
        {
            cpu::KesmesizBolge bolge;
            uint32_t satir = 0;
            bool tam = false;
            while (satir < girdi_adet && !tam) tam = girdi[(girdi_bas + satir++) % GIRDI_BOY] == '\n';
            if (tam) {
                const uint64_t sinir = boy < AG_PARCA ? boy : AG_PARCA;
                n = satir < sinir ? satir : static_cast<uint32_t>(sinir);
                for (uint32_t i = 0; i < n; i++) parca[i] = static_cast<uint8_t>(girdi[(girdi_bas + i) % GIRDI_BOY]);
                if (girdi_gizli)
                    for (uint32_t i = 0; i < n; i++) girdi[(girdi_bas + i) % GIRDI_BOY] = 0;
                girdi_bas = (girdi_bas + n) % GIRDI_BOY;
                girdi_adet -= n;
            }
        }
        if (n) {
            kullaniciya_ver(s.kok, adres, parca, n);
            yetki::sil(parca, n);
            return n;
        }
        if (girdi_bitti) return 0;
        if (s.oldur) return hata(abi::HATA_KESILDI);
        const uint64_t simdi = cpu::tsc();
        if (bitis && simdi >= bitis) return hata(abi::HATA_ZAMAN_ASIMI);
        const uint64_t uyan = simdi + GIRDI_KONTROL_MS * (zaman::tsc_hz() / 1000);
        gorev::uyu(bitis && bitis < uyan ? bitis : uyan);
    }
}
uint64_t uyu_cagrisi(Surec& s, uint64_t ms)
{
    if (ms > UYU_AZAMI_MS) return HATA_DEGER;
    const uint64_t hedef = cpu::tsc() + ms * (zaman::tsc_hz() / 1000);
    while (cpu::tsc() < hedef && !s.oldur) gorev::uyu(hedef);
    return 0;
}
uint64_t tcp_hatasi(tcp::Sonuc r)
{
    switch (r) {
    case tcp::Sonuc::Tamam: return 0;
    case tcp::Sonuc::Reddedildi: return hata(abi::HATA_REDDEDILDI);
    case tcp::Sonuc::ZamanAsimi: return hata(abi::HATA_ZAMAN_ASIMI);
    case tcp::Sonuc::AdresYok: return hata(abi::HATA_ADRES_YOK);
    case tcp::Sonuc::AgYok: return hata(abi::HATA_AG_YOK);
    case tcp::Sonuc::Dolu: return hata(abi::HATA_MESGUL);
    case tcp::Sonuc::Kapali: return hata(abi::HATA_KAPALI);
    case tcp::Sonuc::Iptal: return hata(abi::HATA_KESILDI);
    }
    return HATA_DEGER;
}
bool tcp_sahibi(const Surec& s, uint64_t t) { return t < 32 && (s.tcp_maske >> t & 1); }
uint64_t tcp_bagla_cagrisi(Surec& s, uint64_t ip, uint64_t port)
{
    if (ip > 0xFFFFFFFF || !port || port > 65535) return HATA_DEGER;
    int t;
    const tcp::Sonuc r = tcp::bagla(static_cast<uint32_t>(ip), static_cast<uint16_t>(port), t);
    if (r != tcp::Sonuc::Tamam) return tcp_hatasi(r);
    s.tcp_maske |= 1u << t;
    return static_cast<uint64_t>(t);
}
uint64_t tcp_gonder_cagrisi(Surec& s, uint64_t t, uint64_t adres, uint64_t boy)
{
    if (!tcp_sahibi(s, t)) return HATA_TANITICI;
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t parca[AG_PARCA];
    for (uint64_t yollanan = 0; yollanan < boy;) {
        if (s.oldur) return hata(abi::HATA_KESILDI);
        const uint32_t kac = static_cast<uint32_t>(boy - yollanan < AG_PARCA ? boy - yollanan : AG_PARCA);
        kullanicidan_al(s.kok, adres + yollanan, parca, kac);
        const tcp::Sonuc r = tcp::gonder(static_cast<int>(t), parca, kac);
        if (r != tcp::Sonuc::Tamam) return tcp_hatasi(r);
        yollanan += kac;
    }
    return boy;
}
uint64_t tcp_oku_cagrisi(Surec& s, uint64_t t, uint64_t adres, uint64_t boy, uint64_t ms)
{
    if (!tcp_sahibi(s, t)) return HATA_TANITICI;
    if (boy > YAZ_AZAMI || ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy)) return HATA_ADRES;
    if (!boy) return 0;
    uint8_t parca[AG_PARCA];
    const uint32_t kac = static_cast<uint32_t>(boy < AG_PARCA ? boy : AG_PARCA);
    const uint64_t bitis = zaman::ms() + ms;
    for (;;) {
        const uint64_t simdi = zaman::ms();
        const uint64_t kalan = bitis > simdi ? bitis - simdi : 0;
        const int32_t n = tcp::oku(static_cast<int>(t), parca, kac, static_cast<uint32_t>(kalan < AG_KONTROL_MS ? kalan : AG_KONTROL_MS));
        if (n >= 0) {
            kullaniciya_ver(s.kok, adres, parca, static_cast<uint64_t>(n));
            return static_cast<uint64_t>(n);
        }
        if (n == tcp::OKU_KOPTU) return hata(abi::HATA_KOPTU);
        if (s.oldur) return hata(abi::HATA_KESILDI);
        if (!kalan) return hata(abi::HATA_ZAMAN_ASIMI);
    }
}
bool udp_sahibi(const Surec& s, uint64_t t) { return t < udp::YUVA_AZAMI && (s.udp_maske >> t & 1); }
uint64_t udp_ac_cagrisi(Surec& s, uint64_t ip, uint64_t port)
{
    if (ip > 0xFFFFFFFF || !port || port > 65535) return HATA_DEGER;
    const int t = udp::ac(static_cast<uint32_t>(ip), static_cast<uint16_t>(port));
    if (t < 0) return hata(abi::HATA_MESGUL);
    s.udp_maske |= 1u << t;
    return static_cast<uint64_t>(t);
}
uint64_t udp_gonder_cagrisi(Surec& s, uint64_t t, uint64_t adres, uint64_t boy)
{
    if (!udp_sahibi(s, t)) return HATA_TANITICI;
    if (boy > udp::VERI_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t veri[udp::VERI_AZAMI];
    kullanicidan_al(s.kok, adres, veri, boy);
    switch (udp::gonder(static_cast<int>(t), veri, static_cast<uint32_t>(boy))) {
    case udp::Sonuc::Tamam: return boy;
    case udp::Sonuc::AgYok: return hata(abi::HATA_AG_YOK);
    case udp::Sonuc::AdresYok: return hata(abi::HATA_ADRES_YOK);
    case udp::Sonuc::Gecersiz: break;
    }
    return HATA_TANITICI;
}
uint64_t udp_oku_cagrisi(Surec& s, uint64_t t, uint64_t adres, uint64_t boy, uint64_t ms)
{
    if (!udp_sahibi(s, t)) return HATA_TANITICI;
    if (boy > YAZ_AZAMI || ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t veri[udp::VERI_AZAMI];
    uint32_t gelen;
    const uint64_t bitis = zaman::ms() + ms;
    while (!udp::al(static_cast<int>(t), veri, sizeof veri, gelen)) {
        if (s.oldur) return hata(abi::HATA_KESILDI);
        if (zaman::ms() >= bitis) return hata(abi::HATA_ZAMAN_ASIMI);
        gorev::uyu(cpu::tsc() + 10 * (zaman::tsc_hz() / 1000));
    }
    kullaniciya_ver(s.kok, adres, veri, boy < gelen ? boy : gelen);
    return gelen;
}
uint64_t pencere_ac_cagrisi(Surec& s, uint64_t adres, uint64_t boy, uint64_t g, uint64_t v)
{
    const bool boyutlanir = boy & abi::PENCERE_BOYUTLANIR;
    boy &= ~abi::PENCERE_BOYUTLANIR;
    if (!boy || boy > abi::YOL_AZAMI || g > abi::PENCERE_KENAR_AZAMI || v > abi::PENCERE_KENAR_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    char baslik[pencere::BASLIK_AZAMI] = {};
    const uint64_t n = boy < pencere::BASLIK_AZAMI - 1 ? boy : pencere::BASLIK_AZAMI - 1;
    kullanicidan_al(s.kok, adres, reinterpret_cast<uint8_t*>(baslik), n);
    for (uint64_t i = 0; i < n; i++)
        if (baslik[i] < 0x20 || baslik[i] > 0x7E) baslik[i] = '?';
    if (pencere::sahip_sayisi(s.kimlik) >= abi::PENCERE_SUREC_AZAMI) return hata(abi::HATA_DOLU);
    const int64_t no = pencere::surec_ac(baslik, static_cast<uint32_t>(g), static_cast<uint32_t>(v), s.kimlik, boyutlanir);
    return static_cast<uint64_t>(no);
}
uint64_t pencere_ciz_cagrisi(Surec& s, uint64_t no, uint64_t konum, uint64_t boyut, uint64_t kaynak)
{
    const uint64_t x = konum & 0xFFFFFFFF, y = konum >> 32, g = boyut & 0xFFFFFFFF, v = boyut >> 32;
    if (no > 0xFFFFFFFF || !pencere::sahibi_mi(static_cast<uint32_t>(no), s.kimlik)) return HATA_TANITICI;
    if (x >= abi::PENCERE_KENAR_AZAMI || y >= abi::PENCERE_KENAR_AZAMI || g > abi::PENCERE_KENAR_AZAMI || v > abi::PENCERE_KENAR_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, kaynak, g * v * sizeof(uint32_t))) return HATA_ADRES;
    uint32_t parca[256];
    for (uint64_t r = 0; r < v; r++)
        for (uint64_t k = 0; k < g;) {
            const uint64_t kac = g - k < 256 ? g - k : 256;
            kullanicidan_al(s.kok, kaynak + (r * g + k) * sizeof(uint32_t), reinterpret_cast<uint8_t*>(parca), kac * sizeof(uint32_t));
            if (!pencere::ciz(static_cast<uint32_t>(no), s.kimlik, static_cast<uint32_t>(x + k), static_cast<uint32_t>(y + r), parca, static_cast<uint32_t>(kac))) return HATA_TANITICI;
            k += kac;
        }
    return pencere::tazele(static_cast<uint32_t>(no), s.kimlik, static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(g), static_cast<uint32_t>(v)) ? 0 : HATA_TANITICI;
}
uint64_t pencere_kapat_cagrisi(Surec& s, uint64_t no)
{
    return no <= 0xFFFFFFFF && pencere::sahip_kapat(static_cast<uint32_t>(no), s.kimlik) ? 0 : HATA_TANITICI;
}
static_assert(abi::PENCERE_LISTE_AZAMI == pencere::AZAMI && abi::PENCERE_BASLIK_AZAMI == pencere::BASLIK_AZAMI);
uint64_t pencere_liste_cagrisi(const Surec& s, uint64_t cikti, uint64_t azami)
{
    if (!azami || azami > abi::PENCERE_LISTE_AZAMI) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, cikti, azami * sizeof(abi::PencereBilgisi))) return HATA_ADRES;
    if (!pencere::etkin()) return hata(abi::HATA_AYGIT);
    pencere::Bilgi liste[pencere::AZAMI];
    const uint32_t adet = pencere::listele(liste, static_cast<uint32_t>(azami));
    for (uint32_t i = 0; i < adet; i++) {
        const pencere::Bilgi& p = liste[i];
        abi::PencereBilgisi b{p.no, p.sahip, p.x, p.y, p.g, p.v, 0, {}};
        b.durum = (p.odakta ? abi::PD_ODAK : 0) | (p.kalici ? abi::PD_KALICI : 0) | (p.gizli ? abi::PD_GIZLI : 0) | (p.buyuk ? abi::PD_BUYUK : 0) | (p.boyutlanir ? abi::PD_BOYUTLANIR : 0);
        for (uint32_t j = 0; j + 1 < abi::PENCERE_BASLIK_AZAMI && p.baslik[j]; j++) b.baslik[j] = p.baslik[j];
        kullaniciya_ver(s.kok, cikti + i * sizeof b, reinterpret_cast<const uint8_t*>(&b), sizeof b);
    }
    return adet;
}
bool konum_gecerli(uint64_t k)
{
    const int64_t v = static_cast<int64_t>(k);
    return v >= -static_cast<int64_t>(abi::PENCERE_KONUM_AZAMI) && v <= static_cast<int64_t>(abi::PENCERE_KONUM_AZAMI);
}
uint64_t pencere_yonet_cagrisi(uint64_t islem, uint64_t no, uint64_t x, uint64_t y)
{
    if (islem > abi::YONET_BUYUT || no > 0xFFFFFFFF) return HATA_DEGER;
    if (islem == abi::YONET_TASI && (!konum_gecerli(x) || !konum_gecerli(y))) return HATA_DEGER;
    if (!pencere::etkin()) return hata(abi::HATA_AYGIT);
    const uint32_t n = static_cast<uint32_t>(no);
    bool var = false;
    switch (islem) {
    case abi::YONET_AC: {
        const uint32_t yeni = pencere::sistem_ac();
        return yeni ? yeni : hata(abi::HATA_DOLU);
    }
    case abi::YONET_KAPAT: var = pencere::kapat(n); break;
    case abi::YONET_TASI: var = pencere::tasi(n, static_cast<int32_t>(x), static_cast<int32_t>(y)); break;
    case abi::YONET_ONE: var = pencere::one_al(n); break;
    case abi::YONET_KUCULT: var = pencere::kucult(n); break;
    case abi::YONET_BUYUT: var = pencere::buyut(n); break;
    }
    return var ? 0 : hata(abi::HATA_YOK);
}
uint64_t root_birak_cagrisi(const Surec& s)
{
    if (!yetki::root_mu()) return hata(abi::HATA_YOK);
    yetki::root_birak();
    denetim::kaydet(denetim::Olay::RootCikis, s.kimlik, s.ad);
    return 0;
}
uint64_t root_gir_cagrisi(Surec& s, uint64_t adres, uint64_t boy)
{
    if (s.kimlik != on_plan || !girdi_gizli || !(s.yetenek & abi::YET_OTURUM)) return HATA_IZIN;
    if (boy > abi::PAROLA_AZAMI) return HATA_DEGER;
    if (boy && !kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    if (yetki::root_mu()) return hata(abi::HATA_VAR);
    static uint8_t parola[abi::PAROLA_AZAMI];
    if (boy) kullanicidan_al(s.kok, adres, parola, boy);
    bool asti;
    const char* kaynak;
    {
        cpu::KesmesizBolge bolge;
        asti = gizli_asti;
        gizli_asti = false;
        kaynak = girdi_kaynak;
    }
    const bool dogru = yetki::parola_sina(parola, static_cast<uint32_t>(boy), !asti);
    yetki::sil(parola, sizeof parola);
    uint32_t kb = 0;
    while (kaynak[kb]) kb++;
    denetim::kaydet(dogru ? denetim::Olay::RootGiris : denetim::Olay::RootYanlis, s.kimlik, s.ad, asti ? 1 : 0, 0, kaynak, kb);
    if (dogru) return 0;
    uyu_cagrisi(s, yetki::ceza_ms());
    return 1;
}
uint64_t root_durumu()
{
    if (!yetki::root_mu()) return 0;
    return abi::ROOT_ACIK | (yetki::varsayilan_parola() ? abi::ROOT_VARSAYILAN : 0);
}
enum Kanal : uint8_t { KANAL_BOS, KANAL_DOLU, KANAL_ISLENIYOR };
uint8_t kanal;
uint64_t kabuk_kimlik;
abi::KabukSatiri kabuk_satiri;
uint64_t kabuk_satir_cagrisi(Surec& s, uint64_t adres)
{
    if (!s.kabuk || !(s.yetenek & abi::YET_KABUK)) return HATA_IZIN;
    if (!kullanici_yazilir(s.kok, adres, sizeof(abi::KabukSatiri))) return HATA_ADRES;
    if (__atomic_load_n(&kanal, __ATOMIC_ACQUIRE) == KANAL_ISLENIYOR) __atomic_store_n(&kanal, KANAL_BOS, __ATOMIC_RELEASE);
    for (;;) {
        if (__atomic_load_n(&kanal, __ATOMIC_ACQUIRE) == KANAL_DOLU) {
            kullaniciya_ver(s.kok, adres, reinterpret_cast<const uint8_t*>(&kabuk_satiri), sizeof kabuk_satiri);
            __atomic_store_n(&kanal, KANAL_ISLENIYOR, __ATOMIC_RELEASE);
            return 0;
        }
        if (s.oldur) return hata(abi::HATA_KESILDI);
        gorev::uyu(cpu::tsc() + GIRDI_KONTROL_MS * (zaman::tsc_hz() / 1000));
    }
}
struct KabukKurali {
    const char* ad;
    uint32_t yetenek;
    bool root = false;
    bool betik = false;
};
constexpr KabukKurali KABUK_KURALLARI[] = {{"ag", abi::YET_AG}, {"airblade", abi::YET_DINLE | abi::YET_EKRAN | abi::YET_YAZ, true}, {"cik", abi::YET_OTURUM}, {"denetim", abi::YET_DENETIM, true},
                                           {"fare", abi::YET_EKRAN}, {"imlec", abi::YET_EKRAN}, {"klavye", abi::YET_EKRAN}, {"oldur", abi::YET_OLDUR}, {"pencere", abi::YET_EKRAN},
                                           {"ping", abi::YET_AG}, {"root", abi::YET_OTURUM}, {"midas", 0, true, true}, {"scarletquartz", 0, true, true}};
constexpr uint32_t YETENEK_TUMU = abi::YET_AG | abi::YET_TARA | abi::YET_YAZ | abi::YET_YAKALA | abi::YET_SINA | abi::YET_DENETIM | abi::YET_EKRAN | abi::YET_DINLE | abi::YET_KART | abi::YET_OLDUR | abi::YET_OTURUM;
static_assert(!(YETENEK_TUMU & abi::YET_KABUK), "kabuk izni verilemez");
bool bayrak_gecerli(uint32_t b, const char* program)
{
    const bool on = b & abi::BASLAT_ON_PLAN, gecici = b & abi::BASLAT_GECICI, tekil = b & abi::BASLAT_TEKIL;
    if ((b & ~0x1Fu) || on + gecici + tekil > 1) return false;
    return !(b & abi::BASLAT_GIZLI) || (on && ayni(program, "root"));
}
bool betik_yolu(const char* yol, const char* ad)
{
    constexpr char ON[] = "/bin/";
    for (const char* p = ON; *p; p++, yol++)
        if (*yol != *p) return false;
    for (; *ad; ad++, yol++)
        if (*yol != *ad) return false;
    return ayni(yol, ".rai");
}
const KabukKurali* kural_bul(const char* program, int adet, const char* const* arg)
{
    for (const KabukKurali& k : KABUK_KURALLARI)
        if (k.betik ? ayni(program, "rs") && adet && betik_yolu(arg[0], k.ad) : ayni(program, k.ad)) return &k;
    return nullptr;
}
void yetki_reddi(const Surec& s, uint32_t yetenek, const char* metin)
{
    char ek[64];
    uint32_t b = 0;
    if (metin) {
        for (; metin[b] && b < sizeof ek; b++) ek[b] = metin[b];
    } else {
        for (const abi::IzinAdi& z : abi::IZIN_ADLARI)
            if (yetenek & z.bit)
                for (const char* p = z.ad; *p && b < sizeof ek; p++) ek[b++] = *p;
    }
    denetim::kaydet(denetim::Olay::YetkiReddi, s.kimlik, s.ad, metin ? 0 : yetenek, 0, ek, b);
}
uint64_t baslat_cagrisi(Surec& s, uint64_t adres)
{
    abi::BaslatIstegi i;
    if (!kullanici_okunur(s.kok, adres, sizeof i)) return HATA_ADRES;
    kullanicidan_al(s.kok, adres, reinterpret_cast<uint8_t*>(&i), sizeof i);
    if (!i.program_boy || i.program_boy >= abi::SUREC_AD_AZAMI || i.arg_boy > abi::BASLAT_ARG_AZAMI || (i.yetenek & ~YETENEK_TUMU)) return HATA_DEGER;
    const auto program_adres = reinterpret_cast<uint64_t>(i.program), arg_adres = reinterpret_cast<uint64_t>(i.arg);
    if (!kullanici_okunur(s.kok, program_adres, i.program_boy) || !kullanici_okunur(s.kok, arg_adres, i.arg_boy)) return HATA_ADRES;
    char program[abi::SUREC_AD_AZAMI];
    kullanicidan_al(s.kok, program_adres, reinterpret_cast<uint8_t*>(program), i.program_boy);
    program[i.program_boy] = 0;
    static char arg_tampon[abi::BASLAT_ARG_AZAMI];
    kullanicidan_al(s.kok, arg_adres, reinterpret_cast<uint8_t*>(arg_tampon), i.arg_boy);
    if (i.arg_boy && arg_tampon[i.arg_boy - 1]) return HATA_DEGER;
    const char* arg[abi::BASLAT_ARG_ADET];
    int adet = 0;
    for (uint64_t j = 0; j < i.arg_boy; j++) {
        if (adet == static_cast<int>(abi::BASLAT_ARG_ADET)) return HATA_DEGER;
        arg[adet++] = arg_tampon + j;
        while (arg_tampon[j]) j++;
    }
    if (!bayrak_gecerli(i.bayrak, program)) return HATA_DEGER;
    const bool on = i.bayrak & abi::BASLAT_ON_PLAN, gecici = i.bayrak & abi::BASLAT_GECICI, gizli = i.bayrak & abi::BASLAT_GIZLI, tekil = i.bayrak & abi::BASLAT_TEKIL;
    const bool root = yetki::root_mu();
    const KabukKurali* k = i.bayrak & abi::BASLAT_KOMUT ? kural_bul(program, adet, arg) : nullptr;
    if (k && k->root && !root) {
        yetki_reddi(s, 0, k->ad);
        return hata(abi::HATA_ROOT);
    }
    if (const uint32_t fazla = root ? 0 : i.yetenek & ~(k ? k->yetenek : 0)) {
        yetki_reddi(s, fazla, nullptr);
        return hata(abi::HATA_REDDEDILDI);
    }
    if (on) {
        if (on_plan) return hata(abi::HATA_MESGUL);
        const uint64_t r = baslat_on_plan(program, i.yetenek, adet, arg, gizli);
        return r ? r : hata(abi::HATA_YOK);
    }
    if (tekil)
        if (const uint64_t var = ada_gore_bul(program)) return pencere::sahibinkini_one_al(var) ? hata(abi::HATA_VAR) : hata(abi::HATA_MESGUL);
    if (!gecici) {
        const uint64_t r = baslat(program, i.yetenek, adet, arg);
        return r ? r : hata(abi::HATA_YOK);
    }
    const uint64_t r = baslat_gecici(program, i.yetenek, adet, arg);
    if (!r) return hata(abi::HATA_YOK);
    const uint64_t bitis = zaman::ms() + (i.sure_ms < UYU_AZAMI_MS ? i.sure_ms : UYU_AZAMI_MS);
    for (;;) {
        {
            cpu::KesmesizBolge bolge;
            const Surec* c = kimlikle_bul(r);
            if (!c || c->durum == Durum::Bitti) return r;
        }
        if (s.oldur || zaman::ms() >= bitis) break;
        zaman::bekle_ms(1);
    }
    oldur(r);
    bitmesini_bekle(r, 1000);
    return hata(abi::HATA_ZAMAN_ASIMI);
}
uint64_t pencere_olay_cagrisi(Surec& s, uint64_t no, uint64_t adres, uint64_t ms)
{
    if (no > 0xFFFFFFFF || !pencere::sahibi_mi(static_cast<uint32_t>(no), s.kimlik)) return HATA_TANITICI;
    if (ms > abi::PENCERE_BEKLE_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, sizeof(abi::PencereOlayi))) return HATA_ADRES;
    const uint64_t bitis = cpu::tsc() + ms * (zaman::tsc_hz() / 1000);
    for (;;) {
        abi::PencereOlayi o;
        const int32_t r = pencere::olay_al(static_cast<uint32_t>(no), s.kimlik, o);
        if (r < 0) return HATA_TANITICI;
        if (r) {
            kullaniciya_ver(s.kok, adres, reinterpret_cast<const uint8_t*>(&o), sizeof o);
            return 1;
        }
        if (s.oldur) return hata(abi::HATA_KESILDI);
        const uint64_t simdi = cpu::tsc();
        if (simdi >= bitis) return 0;
        const uint64_t uyan = simdi + GIRDI_KONTROL_MS * (zaman::tsc_hz() / 1000);
        gorev::uyu(bitis < uyan ? bitis : uyan);
    }
}
uint64_t rastgele_cagrisi(Surec& s, uint64_t adres, uint64_t boy)
{
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t parca[256];
    for (uint64_t k = 0; k < boy;) {
        const uint64_t n = boy - k < sizeof parca ? boy - k : sizeof parca;
        rastgele::doldur(parca, n);
        kullaniciya_ver(s.kok, adres + k, parca, n);
        k += n;
    }
    return boy;
}
uint64_t udp_kapat_cagrisi(Surec& s, uint64_t t)
{
    if (!udp_sahibi(s, t)) return HATA_TANITICI;
    s.udp_maske &= ~(1u << t);
    udp::kapat(static_cast<int>(t));
    return 0;
}
uint64_t ag_bilgi_cagrisi(Surec& s, uint64_t adres)
{
    if (!kullanici_yazilir(s.kok, adres, sizeof(abi::AgBilgi))) return HATA_ADRES;
    const ag::Ayar a = ag::ayar();
    const abi::AgBilgi b{a.ip, a.maske, a.gecit, a.dns};
    kullaniciya_ver(s.kok, adres, reinterpret_cast<const uint8_t*>(&b), sizeof b);
    return 0;
}
static_assert(abi::ARP_AZAMI == ag::ARP_GIRDI);
uint64_t ag_durum_cagrisi(const Surec& s, uint64_t cikti)
{
    if (!kullanici_yazilir(s.kok, cikti, sizeof(abi::AgDurumu))) return HATA_ADRES;
    abi::AgDurumu d{};
    d.kart = ag::hazir();
    if (d.kart) {
        const ag::Ayar a = ag::ayar();
        d.ip = a.ip;
        d.maske = a.maske;
        d.gecit = a.gecit;
        d.dns = a.dns;
        for (int i = 0; i < 6; i++) d.mac[i] = ag::mac()[i];
        const dhcp::KiraDurumu k = dhcp::kira_durumu();
        d.dhcp_var = k.var;
        d.dhcp_sunucu = k.sunucu;
        d.dhcp_kalan = k.kalan_s;
        ag::ArpKaydi arp[ag::ARP_GIRDI];
        d.arp_adet = ag::arp_listele(arp, ag::ARP_GIRDI);
        for (uint32_t i = 0; i < d.arp_adet; i++) {
            d.arp_ip[i] = arp[i].ip;
            for (int j = 0; j < 6; j++) d.arp_mac[i][j] = arp[i].mac[j];
        }
        const virtio_ag::Sayac c = virtio_ag::sayac();
        d.alinan = c.alinan;
        d.alinan_bayt = c.alinan_bayt;
        d.gonderilen = c.gonderilen;
        d.gonderilen_bayt = c.gonderilen_bayt;
        d.dusen = c.dusen;
    }
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&d), sizeof d);
    return 0;
}
uint64_t ping_cagrisi(Surec& s, uint64_t hedef, uint64_t sira, uint64_t ms, uint64_t cikti)
{
    if (hedef > 0xFFFFFFFF || sira > 0xFFFF || !ms || ms > abi::PING_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, cikti, sizeof(abi::PingCevabi))) return HATA_ADRES;
    const ag::Ping p = ag::ping(static_cast<uint32_t>(hedef), static_cast<uint16_t>(sira), static_cast<uint32_t>(ms), &s.oldur);
    switch (p.sonuc) {
    case ag::PingSonucu::Cevap: break;
    case ag::PingSonucu::ZamanAsimi: return hata(abi::HATA_ZAMAN_ASIMI);
    case ag::PingSonucu::AdresYok: return hata(abi::HATA_ADRES_YOK);
    case ag::PingSonucu::AgYok: return hata(abi::HATA_AG_YOK);
    case ag::PingSonucu::Mesgul: return hata(abi::HATA_MESGUL);
    case ag::PingSonucu::Iptal: return hata(abi::HATA_KESILDI);
    }
    const abi::PingCevabi c{p.sure_us, p.ttl};
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&c), sizeof c);
    return 0;
}
uint64_t yakala_oku_cagrisi(Surec& s, uint64_t baslik, uint64_t adres, uint64_t boy, uint64_t ms)
{
    if (!yakala::sahip_mi(s.kimlik)) return HATA_TANITICI;
    if (boy > YAZ_AZAMI || ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, baslik, sizeof(abi::PaketBaslik)) || !kullanici_yazilir(s.kok, adres, boy)) return HATA_ADRES;
    static_assert(sizeof(yakala::Cerceve) < 2048, "cekirdek yiginina sigmali");
    yakala::Cerceve c;
    uint32_t kayip, sondaki = 0;
    const uint64_t bitis = zaman::ms() + ms;
    while (!yakala::al(s.kimlik, c, kayip)) {
        sondaki += kayip;
        if (s.oldur) return hata(abi::HATA_KESILDI);
        if (zaman::ms() >= bitis) {
            const abi::PaketBaslik b{zaman::ms(), sondaki, false};
            kullaniciya_ver(s.kok, baslik, reinterpret_cast<const uint8_t*>(&b), sizeof b);
            return 0;
        }
        gorev::uyu(cpu::tsc() + 10 * (zaman::tsc_hz() / 1000));
    }
    const abi::PaketBaslik b{c.zaman_ms, sondaki + kayip, c.giden};
    kullaniciya_ver(s.kok, baslik, reinterpret_cast<const uint8_t*>(&b), sizeof b);
    kullaniciya_ver(s.kok, adres, c.veri, boy < c.boy ? boy : c.boy);
    return c.boy;
}
uint64_t kart_yaz_cagrisi(Surec& s, uint64_t adres, uint64_t boy, uint64_t ms)
{
    if (!kart::sahip_mi(s.kimlik)) return HATA_TANITICI;
    if (!boy || boy > YAZ_AZAMI || ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t parca[AG_PARCA];
    const uint64_t bitis = cpu::tsc() + (ms ? ms : 1) * (zaman::tsc_hz() / 1000);
    uint64_t n = 0;
    while (n < boy) {
        const uint32_t p = static_cast<uint32_t>(boy - n < AG_PARCA ? boy - n : AG_PARCA);
        kullanicidan_al(s.kok, adres + n, parca, p);
        const uint32_t g = kart::gonder(parca, p, bitis);
        n += g;
        if (g < p) break;
        if (s.oldur) return hata(abi::HATA_KESILDI);
    }
    return n ? n : hata(abi::HATA_ZAMAN_ASIMI);
}
uint64_t kart_oku_cagrisi(Surec& s, uint64_t adres, uint64_t boy, uint64_t ms, uint64_t tasan_adres)
{
    if (!kart::sahip_mi(s.kimlik)) return HATA_TANITICI;
    if (!boy || boy > YAZ_AZAMI || ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy) || (tasan_adres && !kullanici_yazilir(s.kok, tasan_adres, sizeof(uint64_t)))) return HATA_ADRES;
    const uint64_t bitis = cpu::tsc() + ms * (zaman::tsc_hz() / 1000);
    uint8_t parca[AG_PARCA];
    uint64_t tasan = 0;
    uint32_t n = 0;
    for (;;) {
        uint64_t t = 0;
        n = kart::al(parca, static_cast<uint32_t>(boy < AG_PARCA ? boy : AG_PARCA), t);
        tasan += t;
        if (n) break;
        if (s.oldur) return hata(abi::HATA_KESILDI);
        const uint64_t simdi = cpu::tsc();
        if (simdi >= bitis) break;
        const uint64_t uyan = simdi + GIRDI_KONTROL_MS * (zaman::tsc_hz() / 1000);
        gorev::uyu(bitis < uyan ? bitis : uyan);
    }
    if (n) kullaniciya_ver(s.kok, adres, parca, n);
    if (tasan_adres) kullaniciya_ver(s.kok, tasan_adres, reinterpret_cast<const uint8_t*>(&tasan), sizeof tasan);
    return n;
}
uint64_t tcp_kapat_cagrisi(Surec& s, uint64_t t)
{
    if (!tcp_sahibi(s, t)) return HATA_TANITICI;
    s.tcp_maske &= ~(1u << t);
    tcp::kapat(static_cast<int>(t));
    return 0;
}
bool dinle_sahibi(const Surec& s, uint64_t d) { return d < tcp::DINLEYICI_AZAMI && (s.dinle_maske >> d & 1); }
uint64_t tcp_dinle_cagrisi(Surec& s, uint64_t port)
{
    if (!port || port > 65535) return HATA_DEGER;
    if (!ag::hazir()) return hata(abi::HATA_AG_YOK);
    int d;
    const tcp::Sonuc r = tcp::dinle(static_cast<uint16_t>(port), d);
    if (r != tcp::Sonuc::Tamam) return tcp_hatasi(r);
    s.dinle_maske |= 1u << d;
    return static_cast<uint64_t>(d);
}
uint64_t tcp_kabul_cagrisi(Surec& s, uint64_t d, uint64_t ms, uint64_t uc)
{
    if (!dinle_sahibi(s, d)) return HATA_TANITICI;
    if (ms > UYU_AZAMI_MS) return HATA_DEGER;
    if (uc && !kullanici_yazilir(s.kok, uc, 8)) return HATA_ADRES;
    const uint64_t bitis = zaman::ms() + ms;
    for (;;) {
        const uint64_t simdi = zaman::ms();
        const uint64_t kalan = bitis > simdi ? bitis - simdi : 0;
        int t;
        tcp::Uc u;
        const tcp::Sonuc r = tcp::kabul(static_cast<int>(d), t, static_cast<uint32_t>(kalan < AG_KONTROL_MS ? kalan : AG_KONTROL_MS), &u);
        if (r == tcp::Sonuc::Tamam) {
            s.tcp_maske |= 1u << t;
            const uint64_t v = static_cast<uint64_t>(u.ip) << 16 | u.port;
            if (uc) kullaniciya_ver(s.kok, uc, reinterpret_cast<const uint8_t*>(&v), sizeof v);
            return static_cast<uint64_t>(t);
        }
        if (r != tcp::Sonuc::ZamanAsimi) return tcp_hatasi(r);
        if (s.oldur) return hata(abi::HATA_KESILDI);
        if (!kalan) return hata(abi::HATA_ZAMAN_ASIMI);
    }
}
uint64_t tcp_dinle_kapat_cagrisi(Surec& s, uint64_t d)
{
    if (!dinle_sahibi(s, d)) return HATA_TANITICI;
    s.dinle_maske &= ~(1u << d);
    tcp::dinlemeyi_kapat(static_cast<int>(d));
    return 0;
}

struct TaramaHedefi {
    uint64_t kok, adres;
    uint16_t bas;
    uint64_t adet;
};
void tarama_bildir(void* baglam, uint16_t port, tcp::PortDurumu d)
{
    auto* h = static_cast<TaramaHedefi*>(baglam);
    const uint8_t deger = d == tcp::PortDurumu::Acik ? abi::PORT_ACIK : d == tcp::PortDurumu::Kapali ? abi::PORT_KAPALI : abi::PORT_SUZGECLI;
    kullaniciya_ver(h->kok, h->adres + (port - h->bas), &deger, 1);
    h->adet++;
}
uint64_t tara_cagrisi(Surec& s, uint64_t ip, uint64_t bas, uint64_t son, uint64_t adres)
{
    if (ip > 0xFFFFFFFF) return HATA_DEGER;
    if (!ag::tarama_izinli(static_cast<uint32_t>(ip))) return HATA_IZIN;
    if (!bas || son > 65535 || bas > son || son - bas >= abi::TARA_AZAMI_PORT) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, son - bas + 1)) return HATA_ADRES;
    TaramaHedefi h{s.kok, adres, static_cast<uint16_t>(bas), 0};
    tcp::TaramaOzeti o;
    const tcp::Sonuc r = tcp::tara(static_cast<uint32_t>(ip), static_cast<uint16_t>(bas), static_cast<uint16_t>(son), tarama_bildir, &h, o, &s.oldur);
    return r == tcp::Sonuc::Tamam ? h.adet : tcp_hatasi(r);
}
uint64_t yol_al(const Surec& s, uint64_t adres, uint64_t boy, char* hedef)
{
    if (!boy || boy > abi::YOL_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    kullanicidan_al(s.kok, adres, reinterpret_cast<uint8_t*>(hedef), boy);
    return 0;
}
AcikDosya* dosya_tanitici(Surec& s, uint64_t t)
{
    return t < abi::DOSYA_TANITICI_AZAMI && s.dosyalar[t].dugum_art ? &s.dosyalar[t] : nullptr;
}
uint64_t dosya_ac_cagrisi(Surec& s, uint64_t adres, uint64_t boy, uint64_t kip)
{
    if (kip > abi::KIP_EKLE) return HATA_DEGER;
    char yol[abi::YOL_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    if (dosya::denetim_kaydi_mi(yol, boy) && (kip != abi::KIP_OKU || !(s.yetenek & abi::YET_DENETIM))) {
        denetim::kaydet(denetim::Olay::DosyaReddi, s.kimlik, s.ad, abi::SYS_DOSYA_AC, 0, yol, static_cast<uint32_t>(boy));
        return HATA_IZIN;
    }
    uint64_t t = 0;
    while (t < abi::DOSYA_TANITICI_AZAMI && s.dosyalar[t].dugum_art) t++;
    if (t == abi::DOSYA_TANITICI_AZAMI) return hata(abi::HATA_MESGUL);
    const long d = dosya::ac(yol, boy, kip);
    if (d < 0) return static_cast<uint64_t>(d);
    s.dosyalar[t] = AcikDosya{static_cast<uint16_t>(d + 1), static_cast<uint8_t>(kip), 0};
    return t;
}
uint64_t dosya_oku_cagrisi(Surec& s, uint64_t t, uint64_t adres, uint64_t boy)
{
    AcikDosya* a = dosya_tanitici(s, t);
    if (!a) return HATA_TANITICI;
    if (a->kip != abi::KIP_OKU) return HATA_IZIN;
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t parca[AG_PARCA];
    uint64_t okunan = 0;
    while (okunan < boy) {
        const uint64_t kac = boy - okunan < AG_PARCA ? boy - okunan : AG_PARCA;
        const long n = dosya::oku(a->dugum_art - 1, a->konum, parca, kac);
        if (n < 0) return okunan ? okunan : static_cast<uint64_t>(n);
        if (!n) break;
        kullaniciya_ver(s.kok, adres + okunan, parca, static_cast<uint64_t>(n));
        a->konum += static_cast<uint64_t>(n);
        okunan += static_cast<uint64_t>(n);
    }
    return okunan;
}
uint64_t dosya_yaz_cagrisi(Surec& s, uint64_t t, uint64_t adres, uint64_t boy)
{
    AcikDosya* a = dosya_tanitici(s, t);
    if (!a) return HATA_TANITICI;
    if (a->kip == abi::KIP_OKU) return HATA_IZIN;
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    uint8_t parca[AG_PARCA];
    uint64_t yazilan = 0;
    while (yazilan < boy) {
        const uint64_t kac = boy - yazilan < AG_PARCA ? boy - yazilan : AG_PARCA;
        kullanicidan_al(s.kok, adres + yazilan, parca, kac);
        const long r = dosya::yaz(a->dugum_art - 1, parca, kac);
        if (r < 0) return yazilan ? yazilan : static_cast<uint64_t>(r);
        yazilan += static_cast<uint64_t>(r);
        if (static_cast<uint64_t>(r) < kac) break;
    }
    return yazilan;
}
uint64_t dosya_konum_cagrisi(Surec& s, uint64_t t, uint64_t konum)
{
    AcikDosya* a = dosya_tanitici(s, t);
    if (!a) return HATA_TANITICI;
    if (a->kip != abi::KIP_OKU) return HATA_IZIN;
    a->konum = konum;
    return 0;
}
uint64_t dosya_kapat_cagrisi(Surec& s, uint64_t t)
{
    AcikDosya* a = dosya_tanitici(s, t);
    if (!a) return HATA_TANITICI;
    dosya::kapat(a->dugum_art - 1, a->kip);
    a->dugum_art = 0;
    return 0;
}
uint64_t dosya_sil_cagrisi(const Surec& s, uint64_t adres, uint64_t boy)
{
    char yol[abi::YOL_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    if (dosya::denetim_kaydi_mi(yol, boy)) {
        denetim::kaydet(denetim::Olay::DosyaReddi, s.kimlik, s.ad, abi::SYS_DOSYA_SIL, 0, yol, static_cast<uint32_t>(boy));
        return HATA_IZIN;
    }
    return static_cast<uint64_t>(dosya::sil(yol, boy));
}
uint64_t dosya_adlandir_cagrisi(const Surec& s, uint64_t adres, uint64_t boy, uint64_t ad_adres, uint64_t ad_boy)
{
    char yol[abi::YOL_AZAMI], ad[abi::AD_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    if (!ad_boy || ad_boy >= abi::AD_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, ad_adres, ad_boy)) return HATA_ADRES;
    kullanicidan_al(s.kok, ad_adres, reinterpret_cast<uint8_t*>(ad), ad_boy);
    if (dosya::denetim_kaydi_mi(yol, boy)) {
        denetim::kaydet(denetim::Olay::DosyaReddi, s.kimlik, s.ad, abi::SYS_DOSYA_ADLANDIR, 0, yol, static_cast<uint32_t>(boy));
        return HATA_IZIN;
    }
    return static_cast<uint64_t>(dosya::adlandir(yol, boy, ad, ad_boy));
}
uint64_t dosya_tasi_cagrisi(const Surec& s, uint64_t adres, uint64_t boy, uint64_t h_adres, uint64_t h_boy)
{
    char yol[abi::YOL_AZAMI], hedef[abi::YOL_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    if (const uint64_t h = yol_al(s, h_adres, h_boy, hedef)) return h;
    const bool kaynak_korunan = dosya::denetim_kaydi_mi(yol, boy);
    if (kaynak_korunan || dosya::denetim_kaydi_mi(hedef, h_boy)) {
        const char* const y = kaynak_korunan ? yol : hedef;
        denetim::kaydet(denetim::Olay::DosyaReddi, s.kimlik, s.ad, abi::SYS_DOSYA_TASI, 0, y, static_cast<uint32_t>(kaynak_korunan ? boy : h_boy));
        return HATA_IZIN;
    }
    return static_cast<uint64_t>(dosya::tasi(yol, boy, hedef, h_boy));
}
uint64_t dizin_olustur_cagrisi(const Surec& s, uint64_t adres, uint64_t boy)
{
    char yol[abi::YOL_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    return static_cast<uint64_t>(dosya::dizin_olustur(yol, boy));
}
uint64_t girdi_ver(const Surec& s, uint64_t cikti, const abi::DizinGirdisi& g)
{
    if (!kullanici_yazilir(s.kok, cikti, sizeof g)) return HATA_ADRES;
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&g), sizeof g);
    return 0;
}
uint64_t dizin_oku_cagrisi(const Surec& s, uint64_t adres, uint64_t boy, uint64_t sira, uint64_t cikti)
{
    char yol[abi::YOL_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    abi::DizinGirdisi g;
    const long r = dosya::dizin_oku(yol, boy, sira, g);
    if (r <= 0) return static_cast<uint64_t>(r);
    if (const uint64_t h = girdi_ver(s, cikti, g)) return h;
    return 1;
}
uint64_t surec_oku_cagrisi(const Surec& s, uint64_t sira, uint64_t cikti)
{
    if (!kullanici_yazilir(s.kok, cikti, sizeof(abi::SurecBilgisi))) return HATA_ADRES;
    abi::SurecBilgisi b{};
    {
        cpu::KesmesizBolge bolge;
        const Surec* t = nullptr;
        for (const auto& u : tablo) {
            if (u.durum == Durum::Bos || u.gecici || u.kabuk) continue;
            if (!sira--) {
                t = &u;
                break;
            }
        }
        if (!t) return 0;
        b.kimlik = t->kimlik;
        b.cikis_kodu = t->cikis_kodu;
        b.yetenek = t->yetenek;
        b.sinanan = t->sinanan;
        b.toplanacak = t->toplanacak;
        b.oluyor = t->oldur;
        b.durum = t->durum == Durum::Calisiyor ? abi::SUREC_CALISIYOR : t->olum == OLUM_YOK ? abi::SUREC_BITTI : t->olum == OLUM_OLDURME ? abi::SUREC_OLDURULDU : abi::SUREC_COKTU;
        for (uint64_t i = 0; t->ad[i] && i + 1 < sizeof b.ad; i++) b.ad[i] = t->ad[i];
        if (b.durum == abi::SUREC_COKTU) {
            const char* o = cokme::istisna_adi(t->olum);
            for (uint64_t i = 0; o[i] && i + 1 < sizeof b.olum; i++) b.olum[i] = o[i];
        }
    }
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&b), sizeof b);
    return 1;
}
uint64_t dosya_bilgi_cagrisi(const Surec& s, uint64_t adres, uint64_t boy, uint64_t cikti)
{
    char yol[abi::YOL_AZAMI];
    if (const uint64_t h = yol_al(s, adres, boy, yol)) return h;
    abi::DizinGirdisi g;
    const long r = dosya::bilgi(yol, boy, g);
    if (r < 0) return static_cast<uint64_t>(r);
    return girdi_ver(s, cikti, g);
}
uint64_t obek_buyut_cagrisi(Surec& s, uint64_t bayt)
{
    const uint64_t eski = s.obek_son;
    if (!bayt) return eski;
    if (bayt & (SAYFA - 1) || bayt > abi::OBEK_PARCA_AZAMI) return HATA_DEGER;
    if (eski - abi::OBEK_TABAN + bayt > OBEK_AZAMI) return HATA_BELLEK;
    const uint64_t sayfa = bayt / SAYFA, bos = pmm::bos_sayfa();
    if (bos < OBEK_YEDEK_SAYFA || bos - OBEK_YEDEK_SAYFA < sayfa) return HATA_BELLEK;
    for (uint64_t i = 0; i < sayfa; i++) {
        if (s.oldur) return hata(abi::HATA_KESILDI);
        uint64_t f;
        if (!vmm::alan_sayfa_ekle(s.kok, s.obek_son, vmm::YAZILIR | vmm::CALISTIRILAMAZ, f)) return HATA_BELLEK;
        s.obek_son += SAYFA;
    }
    return eski;
}
void izin_reddini_kaydet(const Surec& s, uint64_t no, uint64_t a1, uint64_t a2)
{
    if (no == abi::SYS_DOSYA_AC || no == abi::SYS_DOSYA_SIL || no == abi::SYS_DIZIN_OLUSTUR || no == abi::SYS_DOSYA_ADLANDIR || no == abi::SYS_DOSYA_TASI) {
        char yol[abi::YOL_AZAMI];
        const bool okundu = yol_al(s, a1, a2, yol) == 0;
        denetim::kaydet(denetim::Olay::DosyaReddi, s.kimlik, s.ad, no, 0, okundu ? yol : nullptr, okundu ? static_cast<uint32_t>(a2) : 0);
        return;
    }
    denetim::kaydet(denetim::Olay::CagriReddi, s.kimlik, s.ad, no);
}
uint64_t prog_oneki(const char* yol)
{
    constexpr char ON[] = "/prog/";
    uint64_t i = 0;
    while (ON[i] && yol[i] == ON[i]) i++;
    return ON[i] ? 0 : i;
}
const char* elf_adi(const char* ad)
{
    const GomuluElf* e = elf_bul(ad);
    return e ? e->ad : nullptr;
}
struct Dil {
    const char* ad;
    const char* uzantilar;
    const char* calistirici;
    const char* durum;
};
constexpr Dil DILLER[] = {
    {"RaidenScript", ".rai", "rs", "istemde dogrudan yazilir, /bin araclari bu dilde"},
    {"C++", ".cpp .hpp .cc .c .h .inc", nullptr, "/prog programlari host'ta derlenip imaja gomulur"},
    {"Rust", ".rs", nullptr, "cekirdekteki FAT32 surucusu; host'ta derlenir"},
    {"Java", ".java", nullptr, "AirBlade Android yardimcisi; host'ta derlenir"},
    {"Python", ".py", nullptr, "host araclari"},
    {"kabuk betigi", ".ps1 .sh", nullptr, "host araclari"},
    {"JavaScript", ".js", nullptr, ""},
    {"TypeScript", ".ts", nullptr, ""},
    {"Assembly", ".s .asm", nullptr, ""},
};
const Dil& VARSAYILAN_DIL = DILLER[0];
char kucult(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool uzanti_listede(const char* yol, uint64_t boy, const char* liste)
{
    uint64_t n = boy;
    while (n && yol[n - 1] != '.' && yol[n - 1] != '/') n--;
    if (n < 2 || yol[n - 1] != '.' || yol[n - 2] == '/') return false;
    n--;
    for (const char* p = liste; *p;) {
        const char* q = p;
        while (*q && *q != ' ') q++;
        uint64_t i = 0;
        while (p + i < q && n + i < boy && kucult(yol[n + i]) == p[i]) i++;
        if (p + i == q && n + i == boy) return true;
        p = *q ? q + 1 : q;
    }
    return false;
}
const Dil* dil_bul(const char* yol, uint64_t boy)
{
    for (const Dil& d : DILLER)
        if (uzanti_listede(yol, boy, d.uzantilar)) return &d;
    return nullptr;
}
constexpr bool sigar(const char* m, uint64_t boy)
{
    uint64_t n = 0;
    while (m && m[n]) n++;
    return n < boy;
}
constexpr bool diller_sigar()
{
    constexpr abi::KatalogGirdisi g{};
    for (const Dil& d : DILLER)
        if (!sigar(d.ad, sizeof g.ad) || !sigar(d.uzantilar, sizeof g.uzantilar) || !sigar(d.calistirici, sizeof g.calistirici) || !sigar(d.durum, sizeof g.durum)) return false;
    return true;
}
static_assert(diller_sigar(), "dil bilgisi katalog girdisine sigmali");
void katalog_kopya(char* h, uint64_t boy, const char* k)
{
    for (uint64_t i = 0; k && k[i] && i + 1 < boy; i++) h[i] = k[i];
}
uint64_t katalog_cagrisi(const Surec& s, uint64_t tur, uint64_t sira, uint64_t cikti)
{
    if (tur > abi::KATALOG_DIL) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, cikti, sizeof(abi::KatalogGirdisi))) return HATA_ADRES;
    abi::KatalogGirdisi g{};
    if (tur == abi::KATALOG_SINAMA) {
        if (sira >= sizeof PROGRAM_TABLOSU / sizeof PROGRAM_TABLOSU[0]) return 0;
        katalog_kopya(g.ad, sizeof g.ad, PROGRAM_TABLOSU[sira].ad);
    } else if (tur == abi::KATALOG_ELF) {
        const GomuluElf* e = gomulu_elf_tablosu;
        for (; e->ad && sira; e++) sira--;
        if (!e->ad) return 0;
        katalog_kopya(g.ad, sizeof g.ad, e->ad);
    } else {
        if (sira >= sizeof DILLER / sizeof DILLER[0]) return 0;
        const Dil& d = DILLER[sira];
        katalog_kopya(g.ad, sizeof g.ad, d.ad);
        katalog_kopya(g.uzantilar, sizeof g.uzantilar, d.uzantilar);
        katalog_kopya(g.calistirici, sizeof g.calistirici, d.calistirici);
        katalog_kopya(g.durum, sizeof g.durum, d.durum);
        g.varsayilan = &d == &VARSAYILAN_DIL;
    }
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&g), sizeof g);
    return 1;
}
uint64_t aygit_cagrisi(const Surec& s, uint64_t tur, uint64_t cikti)
{
    if (tur > abi::AYGIT_IMLEC) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, cikti, sizeof(abi::AygitDurumu))) return HATA_ADRES;
    abi::AygitDurumu d{};
    if (tur == abi::AYGIT_FARE) {
        d.var = fare::var();
        fare::Olay o;
        while (d.var && fare::oku(o)) {
            d.adet++;
            d.x += o.dx;
            d.y += o.dy;
            d.tekerlek += o.tekerlek;
            d.dugmeler |= o.dugmeler;
        }
        d.kayip = fare::kayip();
    } else if (tur == abi::AYGIT_KLAVYE) {
        const klavye::Kilitler k = klavye::kilitler();
        d.var = k.var;
        d.num = k.num;
        d.caps = k.caps;
        d.kaydirma = k.kaydirma;
        d.led_onay = k.led_onay;
        d.led_maske = k.led_maske;
        d.olu = k.olu;
        d.kayip = klavye::kayip();
    } else {
        int32_t x = 0, y = 0;
        d.var = pencere::imlec(x, y);
        d.x = x;
        d.y = y;
    }
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&d), sizeof d);
    return 0;
}
uint64_t kart_durum_cagrisi(const Surec& s, uint64_t cikti)
{
    if (!kullanici_yazilir(s.kok, cikti, sizeof(abi::KartDurumu))) return HATA_ADRES;
    const kart::Durum k = kart::durum();
    abi::KartDurumu d{};
    d.var = k.var;
    d.acik = k.acik;
    d.alinan = k.alinan;
    d.gonderilen = k.gonderilen;
    d.halkada = k.halkada;
    d.tasan = k.tasan;
    d.donanim = k.donanim;
    kullaniciya_ver(s.kok, cikti, reinterpret_cast<const uint8_t*>(&d), sizeof d);
    return 0;
}
kilit::Kilit denetim_kilidi{"denetim liste"};
uint64_t denetim_oku_cagrisi(const Surec& s, uint64_t adres, uint64_t boy)
{
    static char tampon[abi::DENETIM_AZAMI];
    if (boy < abi::DENETIM_AZAMI) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, abi::DENETIM_AZAMI)) return HATA_ADRES;
    kilit::KilitliBolge k(denetim_kilidi);
    const uint64_t n = denetim::liste(tampon, sizeof tampon);
    kullaniciya_ver(s.kok, adres, reinterpret_cast<const uint8_t*>(tampon), n);
    return n;
}
const char* hedef_program(const char* yol, uint64_t boy)
{
    if (const uint64_t i = prog_oneki(yol)) return elf_adi(yol + i);
    const Dil* d = dil_bul(yol, boy);
    return d ? d->calistirici : nullptr;
}
const char* belge_programi(const char* yol, uint64_t boy)
{
    static constexpr const char* KOD[] = {".rai", ".cpp", ".hpp", ".cc", ".c", ".h", ".inc", ".py", ".rs", ".js", ".ts", ".java", ".ps1", ".sh", ".s", ".asm",
                                          ".txt", ".md", ".log", ".json", ".csv", ".ini", ".cfg", ".conf", ".xml", ".html", ".css", ".yml", ".yaml", ".toml"};
    uint64_t n = boy;
    while (n && yol[n - 1] != '.') n--;
    if (n < 2 || yol[n - 1] != '.' || yol[n - 2] == '/') return nullptr;
    n--;
    for (const char* k : KOD) {
        uint64_t i = 0;
        for (; k[i] && n + i < boy; i++) {
            const char c = yol[n + i];
            if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c) != k[i]) break;
        }
        if (!k[i] && n + i == boy) return "raidenide";
    }
    return nullptr;
}
uint64_t belge_ac_cagrisi(Surec& s, uint64_t adres, uint64_t boy)
{
    char yol[abi::YOL_AZAMI + 1];
    if (const uint64_t r = yol_al(s, adres, boy, yol)) return r;
    yol[boy] = 0;
    abi::DizinGirdisi g;
    if (const long r = dosya::bilgi(yol, boy, g); r < 0) return static_cast<uint64_t>(r);
    if (g.dizin) return hata(abi::HATA_DIZIN);
    const uint64_t on = prog_oneki(yol);
    const char* elf = on ? elf_adi(yol + on) : nullptr;
    const char* program = elf ? elf : belge_programi(yol, boy);
    if (!program) return HATA_DEGER;
    const char* arg[] = {yol};
    const uint64_t k = baslat_ic(program, false, s.yetenek & (abi::YET_EKRAN | abi::YET_YAZ), elf ? 0 : 1, arg);
    return k ? k : hata(abi::HATA_MESGUL);
}
bool rai_mi(const char* yol, uint64_t boy)
{
    return boy && yol[0] == '/' && dil_bul(yol, boy) == &VARSAYILAN_DIL;
}
uint64_t calistir_cagrisi(Surec& s, uint64_t adres, uint64_t boy, uint64_t bayrak)
{
    if (bayrak & ~abi::CALISTIR_HATA_AYIKLA) return HATA_DEGER;
    char yol[abi::YOL_AZAMI + 1];
    if (const uint64_t r = yol_al(s, adres, boy, yol)) return r;
    yol[boy] = 0;
    abi::DizinGirdisi g;
    if (const long r = dosya::bilgi(yol, boy, g); r < 0) return static_cast<uint64_t>(r);
    if (g.dizin) return hata(abi::HATA_DIZIN);
    if (!rai_mi(yol, boy)) return HATA_DEGER;
    {
        cpu::KesmesizBolge bolge;
        for (const auto& t : tablo)
            if (t.durum != Durum::Bos && t.ust == s.kimlik && (t.durum == Durum::Calisiyor || t.toplanacak)) return hata(abi::HATA_MESGUL);
    }
    const bool ayikla = bayrak & abi::CALISTIR_HATA_AYIKLA;
    const char* arg[] = {"-h", yol};
    const SinamaGirdisi sg{s.kok, 0, 0, s.kimlik, ayikla};
    const uint64_t k = ayikla ? baslat_ic("rs", true, 0, 2, arg, &sg) : baslat_ic("rs", true, 0, 1, arg + 1, &sg);
    return k ? k : hata(abi::HATA_MESGUL);
}
uint64_t calistir_yaz_cagrisi(Surec& s, uint64_t k, uint64_t adres, uint64_t boy)
{
    if (boy > abi::GIRIS_CIKIS_AZAMI) return HATA_DEGER;
    if (!kullanici_okunur(s.kok, adres, boy)) return HATA_ADRES;
    Surec* c = kimlikle_bul(k);
    if (!c || c->ust != s.kimlik || !c->toplanacak || !c->beslenen) return hata(abi::HATA_YOK);
    if (c->durum != Durum::Calisiyor || c->girdi_kapali) return hata(abi::HATA_KAPALI);
    if (!boy) {
        __atomic_store_n(&c->girdi_kapali, true, __ATOMIC_RELEASE);
        return 0;
    }
    constexpr uint32_t G = abi::GIRIS_CIKIS_AZAMI;
    SinamaTamponu& t = tampon(*c);
    const uint32_t yazilan = c->girdi_boy;
    const uint32_t bos = G - (yazilan - __atomic_load_n(&c->girdi_konum, __ATOMIC_ACQUIRE));
    if (!bos) return hata(abi::HATA_DOLU);
    const uint32_t n = boy < bos ? static_cast<uint32_t>(boy) : bos;
    for (uint32_t i = 0; i < n; i += AG_PARCA) {
        uint8_t parca[AG_PARCA];
        const uint32_t kac = n - i < AG_PARCA ? n - i : AG_PARCA;
        kullanicidan_al(s.kok, adres + i, parca, kac);
        for (uint32_t j = 0; j < kac; j++) t.girdi[(yazilan + i + j) % G] = static_cast<char>(parca[j]);
    }
    __atomic_store_n(&c->girdi_boy, yazilan + n, __ATOMIC_RELEASE);
    return n;
}
uint64_t calistir_oku_cagrisi(Surec& s, uint64_t k, uint64_t adres, uint64_t boy, uint64_t sonuc_adres)
{
    if (boy > YAZ_AZAMI) return HATA_DEGER;
    if (!kullanici_yazilir(s.kok, adres, boy) || !kullanici_yazilir(s.kok, sonuc_adres, sizeof(abi::CalismaSonucu))) return HATA_ADRES;
    Surec* c = kimlikle_bul(k);
    if (!c || c->ust != s.kimlik || !c->toplanacak) return hata(abi::HATA_YOK);
    const bool bitti = c->durum == Durum::Bitti;
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    const uint64_t toplam = __atomic_load_n(&c->cikti_toplam, __ATOMIC_ACQUIRE);
    const SinamaTamponu& t = tampon(*c);
    const uint64_t n = toplam - c->okunan < boy ? toplam - c->okunan : boy;
    for (uint64_t i = 0; i < n; i += AG_PARCA) {
        uint8_t parca[AG_PARCA];
        const uint64_t kac = n - i < AG_PARCA ? n - i : AG_PARCA;
        for (uint64_t j = 0; j < kac; j++) parca[j] = static_cast<uint8_t>(t.cikti[(c->okunan + i + j) % CIKTI_HALKA]);
        kullaniciya_ver(s.kok, adres + i, parca, kac);
    }
    __atomic_store_n(&c->okunan, c->okunan + n, __ATOMIC_RELEASE);
    abi::CalismaSonucu r{abi::CALISMA_SURUYOR, 0};
    if (bitti && c->okunan == toplam) {
        if (c->olum == OLUM_YOK) r = {abi::CALISMA_BITTI, c->cikis_kodu};
        else if (c->olum == OLUM_OLDURME) r = {abi::CALISMA_DURDURULDU, 0};
        else r = {abi::CALISMA_COKTU, c->olum};
        c->toplanacak = false;
    }
    kullaniciya_ver(s.kok, sonuc_adres, reinterpret_cast<const uint8_t*>(&r), sizeof r);
    return n;
}
uint64_t calistir_durdur_cagrisi(const Surec& s, uint64_t k)
{
    const Surec* c = kimlikle_bul(k);
    if (!c || c->ust != s.kimlik || !c->toplanacak) return hata(abi::HATA_YOK);
    oldur(k);
    return 0;
}
uint64_t oldur_cagrisi(const Surec& s, uint64_t k)
{
    if (k == s.kimlik) return HATA_DEGER;
    {
        cpu::KesmesizBolge bolge;
        const Surec* h = kimlikle_bul(k);
        if (!h || h->gecici || h->kabuk) return hata(abi::HATA_YOK);
    }
    return oldur(k) ? 0 : hata(abi::HATA_YOK);
}
uint64_t sina_cagrisi(Surec& s, uint64_t istek_adres, uint64_t sonuc_adres)
{
    abi::SinamaIstegi istek;
    if (!kullanici_okunur(s.kok, istek_adres, sizeof istek) || !kullanici_yazilir(s.kok, sonuc_adres, sizeof(abi::SinamaSonucu))) return HATA_ADRES;
    kullanicidan_al(s.kok, istek_adres, reinterpret_cast<uint8_t*>(&istek), sizeof istek);
    if (!istek.sure_ms || istek.sure_ms > abi::SINAMA_SURE_AZAMI || istek.girdi_boy > abi::GIRIS_CIKIS_AZAMI || istek.arg_boy > abi::SINAMA_ARG_AZAMI) return HATA_DEGER;
    const auto girdi = reinterpret_cast<uint64_t>(istek.girdi), arg_adres = reinterpret_cast<uint64_t>(istek.arg);
    if (!kullanici_okunur(s.kok, girdi, istek.girdi_boy) || !kullanici_okunur(s.kok, arg_adres, istek.arg_boy)) return HATA_ADRES;
    char yol[abi::YOL_AZAMI + 1];
    if (const uint64_t r = yol_al(s, reinterpret_cast<uint64_t>(istek.yol), istek.yol_boy, yol)) return r;
    yol[istek.yol_boy] = 0;
    abi::DizinGirdisi g;
    if (const long r = dosya::bilgi(yol, istek.yol_boy, g); r < 0) return static_cast<uint64_t>(r);
    if (g.dizin) return hata(abi::HATA_DIZIN);
    const char* program = hedef_program(yol, istek.yol_boy);
    if (!program) return HATA_DEGER;
    char arg_tampon[abi::SINAMA_ARG_AZAMI];
    kullanicidan_al(s.kok, arg_adres, reinterpret_cast<uint8_t*>(arg_tampon), istek.arg_boy);
    if (istek.arg_boy && arg_tampon[istek.arg_boy - 1]) return HATA_DEGER;
    const char* arg[AZAMI_ARG];
    int adet = 0;
    if (ayni(program, "rs")) arg[adet++] = yol;
    const int ilk = adet;
    for (uint64_t i = 0; i < istek.arg_boy; i++) {
        if (adet - ilk == static_cast<int>(abi::SINAMA_ARG_ADET)) return HATA_DEGER;
        arg[adet++] = arg_tampon + i;
        while (arg_tampon[i]) i++;
    }
    const SinamaGirdisi sg{s.kok, girdi, static_cast<uint32_t>(istek.girdi_boy), 0, false};
    const uint64_t k = baslat_ic(program, true, 0, adet, arg, &sg);
    if (!k) return hata(abi::HATA_MESGUL);
    const uint64_t bas = zaman::ms();
    denetim::kaydet(denetim::Olay::Sinama, s.kimlik, s.ad, 0, 0, yol, static_cast<uint32_t>(istek.yol_boy));
    bool asim = false, kesildi = false;
    for (;;) {
        {
            cpu::KesmesizBolge bolge;
            if (kimlikle_bul(k)->durum == Durum::Bitti) break;
        }
        if (s.oldur && !kesildi) {
            kesildi = true;
            oldur(k);
        }
        if (!asim && !kesildi && zaman::ms() - bas >= istek.sure_ms) {
            asim = true;
            oldur(k);
        }
        zaman::bekle_ms(1);
    }
    static abi::SinamaSonucu r[TABLO];
    abi::SinamaSonucu& c = r[&s - tablo];
    c = abi::SinamaSonucu{};
    {
        cpu::KesmesizBolge bolge;
        Surec& h = *kimlikle_bul(k);
        if (h.olum == OLUM_YOK) {
            c.durum = abi::SINAMA_BITTI;
            c.cikis_kodu = h.cikis_kodu;
        } else if (h.olum == OLUM_OLDURME) {
            c.durum = asim ? abi::SINAMA_ZAMAN_ASIMI : abi::SINAMA_OLDURULDU;
        } else {
            c.durum = abi::SINAMA_COKTU;
            c.istisna = h.olum;
            c.hata_kodu = h.hata_kodu;
            c.rip = h.rip;
            c.adres = h.adres;
        }
        c.cikti_toplam = h.cikti_toplam;
        c.cikti_boy = h.cikti_toplam < abi::SINAMA_CIKTI ? h.cikti_toplam : abi::SINAMA_CIKTI;
        const uint64_t ilk_bayt = h.cikti_toplam - c.cikti_boy;
        for (uint64_t i = 0; i < c.cikti_boy; i++) c.cikti[i] = tampon(h).cikti[(ilk_bayt + i) % CIKTI_HALKA];
        h.toplanacak = false;
    }
    c.sure_ms = zaman::ms() - bas;
    kullaniciya_ver(s.kok, sonuc_adres, reinterpret_cast<const uint8_t*>(&c), sizeof c);
    return 0;
}

}

extern "C" uint64_t syscall_isle(uint64_t no, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4)
{
    Surec& s = simdiki();
    uint64_t sonuc = HATA_CAGRI;
    const bool ag_izni = s.yetenek & abi::YET_AG, tara_izni = s.yetenek & abi::YET_TARA, yaz_izni = s.yetenek & abi::YET_YAZ, yakala_izni = s.yetenek & abi::YET_YAKALA;
    const bool sina_izni = s.yetenek & abi::YET_SINA, ekran_izni = s.yetenek & abi::YET_EKRAN, dinle_izni = s.yetenek & abi::YET_DINLE;
    const bool tcp_izni = ag_izni || dinle_izni, kart_izni = s.yetenek & abi::YET_KART, oldur_izni = s.yetenek & abi::YET_OLDUR;
    switch (no) {
    case abi::SYS_CIKIS:
        s.cikis_kodu = a1;
        bitir(s);
    case abi::SYS_YAZ: sonuc = yaz_cagrisi(s, a1, a2); break;
    case abi::SYS_UYU: sonuc = uyu_cagrisi(s, a1); break;
    case abi::SYS_SAAT: sonuc = zaman::ms(); break;
    case abi::SYS_TARIH: sonuc = rtc::simdi(); break;
    case abi::SYS_KART_AC: sonuc = !kart_izni ? HATA_IZIN : !kart::var() ? hata(abi::HATA_AYGIT) : kart::ac(s.kimlik) ? 0 : hata(abi::HATA_MESGUL); break;
    case abi::SYS_KART_YAZ: sonuc = kart_izni ? kart_yaz_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_KART_OKU: sonuc = kart_izni ? kart_oku_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_KART_KAPAT: sonuc = !kart_izni ? HATA_IZIN : !kart::sahip_mi(s.kimlik) ? HATA_TANITICI : (kart::kapat(s.kimlik), 0); break;
    case abi::SYS_KIMLIK: sonuc = s.kimlik; break;
    case abi::SYS_YETENEK: sonuc = s.yetenek; break;
    case abi::SYS_TCP_BAGLA: sonuc = ag_izni ? tcp_bagla_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_TCP_GONDER: sonuc = tcp_izni ? tcp_gonder_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_TCP_OKU: sonuc = tcp_izni ? tcp_oku_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_TCP_KAPAT: sonuc = tcp_izni ? tcp_kapat_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_TCP_DINLE: sonuc = dinle_izni ? tcp_dinle_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_TCP_KABUL: sonuc = dinle_izni ? tcp_kabul_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_TCP_DINLE_KAPAT: sonuc = dinle_izni ? tcp_dinle_kapat_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_DENETIM_EKLE: sonuc = dinle_izni ? denetim_ekle_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_UDP_AC: sonuc = ag_izni ? udp_ac_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_UDP_GONDER: sonuc = ag_izni ? udp_gonder_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_UDP_OKU: sonuc = ag_izni ? udp_oku_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_UDP_KAPAT: sonuc = ag_izni ? udp_kapat_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_AG_BILGI: sonuc = ag_izni ? ag_bilgi_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_RASTGELE: sonuc = rastgele_cagrisi(s, a1, a2); break;
    case abi::SYS_RASTGELE_KAYNAK: sonuc = static_cast<uint64_t>(rastgele::kaynak()); break;
    case abi::SYS_TARA: sonuc = tara_izni ? tara_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_OBEK_BUYUT: sonuc = obek_buyut_cagrisi(s, a1); break;
    case abi::SYS_SINA: sonuc = sina_izni ? sina_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_PENCERE_AC: sonuc = ekran_izni ? pencere_ac_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_PENCERE_CIZ: sonuc = ekran_izni ? pencere_ciz_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_PENCERE_KAPAT: sonuc = ekran_izni ? pencere_kapat_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_PENCERE_OLAY: sonuc = ekran_izni ? pencere_olay_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_PENCERE_LISTE: sonuc = ekran_izni ? pencere_liste_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_PENCERE_YONET: sonuc = ekran_izni ? pencere_yonet_cagrisi(a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_ROOT_BIRAK: sonuc = s.yetenek & abi::YET_OTURUM ? root_birak_cagrisi(s) : HATA_IZIN; break;
    case abi::SYS_ROOT_GIR: sonuc = root_gir_cagrisi(s, a1, a2); break;
    case abi::SYS_ROOT_DURUM: sonuc = root_durumu(); break;
    case abi::SYS_KABUK_SATIR: sonuc = kabuk_satir_cagrisi(s, a1); break;
    case abi::SYS_BASLAT: sonuc = s.yetenek & abi::YET_KABUK ? baslat_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_BELGE_AC: sonuc = ekran_izni ? belge_ac_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_CALISTIR: sonuc = ekran_izni ? calistir_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_CALISTIR_YAZ: sonuc = ekran_izni ? calistir_yaz_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_CALISTIR_OKU: sonuc = ekran_izni ? calistir_oku_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_CALISTIR_DURDUR: sonuc = ekran_izni ? calistir_durdur_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_SATIR_OKU: sonuc = satir_oku_cagrisi(s, a1, a2, a3); break;
    case abi::SYS_DOSYA_AC: sonuc = a3 == abi::KIP_OKU || yaz_izni ? dosya_ac_cagrisi(s, a1, a2, a3) : HATA_IZIN; break;
    case abi::SYS_DOSYA_OKU: sonuc = dosya_oku_cagrisi(s, a1, a2, a3); break;
    case abi::SYS_DOSYA_YAZ: sonuc = dosya_yaz_cagrisi(s, a1, a2, a3); break;
    case abi::SYS_DOSYA_KAPAT: sonuc = dosya_kapat_cagrisi(s, a1); break;
    case abi::SYS_DOSYA_KONUM: sonuc = dosya_konum_cagrisi(s, a1, a2); break;
    case abi::SYS_DOSYA_SIL: sonuc = yaz_izni ? dosya_sil_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_DOSYA_ADLANDIR: sonuc = yaz_izni ? dosya_adlandir_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_DOSYA_TASI: sonuc = yaz_izni ? dosya_tasi_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_DIZIN_OLUSTUR: sonuc = yaz_izni ? dizin_olustur_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_DIZIN_OKU: sonuc = dizin_oku_cagrisi(s, a1, a2, a3, a4); break;
    case abi::SYS_DOSYA_BILGI: sonuc = dosya_bilgi_cagrisi(s, a1, a2, a3); break;
    case abi::SYS_SUREC_OKU: sonuc = surec_oku_cagrisi(s, a1, a2); break;
    case abi::SYS_OLDUR: sonuc = oldur_izni ? oldur_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_KATALOG_OKU: sonuc = katalog_cagrisi(s, a1, a2, a3); break;
    case abi::SYS_AYGIT_OKU: sonuc = ekran_izni ? aygit_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_KART_DURUM: sonuc = kart_durum_cagrisi(s, a1); break;
    case abi::SYS_AG_DURUM: sonuc = ag_izni ? ag_durum_cagrisi(s, a1) : HATA_IZIN; break;
    case abi::SYS_PING: sonuc = ag_izni ? ping_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_DENETIM_OKU: sonuc = s.yetenek & abi::YET_DENETIM ? denetim_oku_cagrisi(s, a1, a2) : HATA_IZIN; break;
    case abi::SYS_YAKALA_AC: sonuc = !yakala_izni ? HATA_IZIN : yakala::ac(s.kimlik) ? 0 : hata(abi::HATA_MESGUL); break;
    case abi::SYS_YAKALA_OKU: sonuc = yakala_izni ? yakala_oku_cagrisi(s, a1, a2, a3, a4) : HATA_IZIN; break;
    case abi::SYS_YAKALA_KAPAT:
        if (!yakala_izni) sonuc = HATA_IZIN;
        else if (!yakala::sahip_mi(s.kimlik)) sonuc = HATA_TANITICI;
        else {
            yakala::kapat(s.kimlik);
            sonuc = 0;
        }
        break;
    default: break;
    }
    if (sonuc == HATA_IZIN && !s.sessiz) izin_reddini_kaydet(s, no, a1, a2);
    donus_denetimi();
    return sonuc;
}
void kur()
{
    using namespace cpu;
    msr_yaz(MSR_EFER, msr_oku(MSR_EFER) | EFER_SCE);
    msr_yaz(MSR_STAR, static_cast<uint64_t>(gdt::CEKIRDEK_VERI) << 48 | static_cast<uint64_t>(gdt::CEKIRDEK_KOD) << 32);
    msr_yaz(MSR_LSTAR, reinterpret_cast<uint64_t>(syscall_giris));
    msr_yaz(MSR_FMASK, RFLAGS_MASKE);
    uint64_t cr4_yeni = cr4() | CR4_OSFXSR | CR4_OSXMMEXCPT;
    cr4_yaz(cr4_yeni);
    cr0_yaz((cr0() | CR0_MP | CR0_NE) & ~(CR0_EM | CR0_TS));
    __asm__ volatile("fninit");
    fxsave(fpu_ilk);
    for (unsigned i = 32; i < 416; i++) fpu_ilk[i] = 0;
    *reinterpret_cast<uint32_t*>(fpu_ilk + 24) = 0x1F80;
    cr0_yaz(cr0() | CR0_TS);
    bool smep = false, smap = false, umip = false;
    if (cpuid(0).eax >= 7) {
        const CpuidSonucu y = cpuid(7);
        smep = y.ebx & (1u << 7);
        smap = y.ebx & (1u << 20);
        umip = y.ecx & (1u << 2);
    }
    if (smep) cr4_yeni |= CR4_SMEP;
    if (smap) cr4_yeni |= CR4_SMAP;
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
uint64_t baslat(const char* program, uint32_t yetenek, int arg_adet, const char* const* arg) { return baslat_ic(program, false, yetenek, arg_adet, arg); }
uint64_t baslat_on_plan(const char* program, uint32_t yetenek, int arg_adet, const char* const* arg, bool gizli)
{
    if (on_plan) return 0;
    {
        cpu::KesmesizBolge bolge;
        yetki::sil(girdi, sizeof girdi);
        girdi_bas = girdi_adet = 0;
        girdi_bitti = false;
        girdi_gizli = gizli;
        gizli_asti = false;
        girdi_kaynak = "";
    }
    baslat_ic(program, false, yetenek, arg_adet, arg, nullptr, false, &on_plan);
    return on_plan;
}
uint64_t baslat_gecici(const char* program, uint32_t yetenek, int arg_adet, const char* const* arg) { return baslat_ic(program, false, yetenek, arg_adet, arg, nullptr, true); }
uint64_t on_plan_kimlik() { return on_plan; }
bool kabuk_yasiyor()
{
    cpu::KesmesizBolge bolge;
    const Surec* s = kimlikle_bul(kabuk_kimlik);
    return s && s->kabuk && s->durum == Durum::Calisiyor;
}
int kabuk_ilet(const uint32_t* satir, int n, bool klavye)
{
    if (n < 0 || n > static_cast<int>(abi::KABUK_SATIR_AZAMI)) return -1;
    if (!kabuk_yasiyor()) {
        __atomic_store_n(&kanal, KANAL_BOS, __ATOMIC_RELEASE);
        if (!baslat_ic("kabuk", false, abi::YET_KABUK, 0, nullptr, nullptr, false, &kabuk_kimlik, true)) return -1;
    }
    kabuk_satiri.kaynak = klavye ? abi::KAYNAK_KLAVYE : abi::KAYNAK_SERI;
    kabuk_satiri.boy = static_cast<uint32_t>(n);
    for (int i = 0; i < n; i++) kabuk_satiri.satir[i] = satir[i];
    __atomic_store_n(&kanal, KANAL_DOLU, __ATOMIC_RELEASE);
    gorev::durt(kabuk_kimlik);
    for (;;) {
        if (__atomic_load_n(&kanal, __ATOMIC_ACQUIRE) == KANAL_BOS) return 1;
        if (!kabuk_yasiyor()) {
            __atomic_store_n(&kanal, KANAL_BOS, __ATOMIC_RELEASE);
            return 0;
        }
        zaman::bekle_ms(1);
    }
}
bool on_plan_yasiyor()
{
    cpu::KesmesizBolge bolge;
    const Surec* s = kimlikle_bul(on_plan);
    return s && s->durum == Durum::Calisiyor;
}
void on_plan_birak()
{
    cpu::KesmesizBolge bolge;
    if (girdi_gizli) {
        yetki::sil(girdi, sizeof girdi);
        girdi_bas = girdi_adet = 0;
        girdi_gizli = gizli_asti = false;
    }
    on_plan = 0;
}
bool on_plan_gizli() { return on_plan && girdi_gizli; }
bool on_plan_satir(const char* metin, uint32_t boy, const char* kaynak, bool asti)
{
    cpu::KesmesizBolge bolge;
    if (girdi_adet + boy + 1 > GIRDI_BOY) return false;
    girdi_kaynak = kaynak;
    gizli_asti |= asti;
    for (uint32_t i = 0; i < boy; i++) girdi[(girdi_bas + girdi_adet++) % GIRDI_BOY] = metin[i];
    girdi[(girdi_bas + girdi_adet++) % GIRDI_BOY] = '\n';
    return true;
}
void on_plan_girdi_bitti() { girdi_bitti = true; }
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
const char* program_adi(uint32_t sira)
{
    for (const GomuluElf* e = gomulu_elf_tablosu; e->ad; e++)
        if (!sira--) return e->ad;
    for (const auto& p : PROGRAM_TABLOSU)
        if (!sira--) return p.ad;
    return nullptr;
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
        denetim::kaydet(denetim::Olay::Cokme, s.kimlik, s.ad, b.vektor, b.rip);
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

namespace {

constexpr uint64_t HERHANGI = ~0ull;
constexpr uint64_t PF_U = 4, PF_P = 1, PF_W = 2, PF_I = 16;
struct Beklenti {
    const char* program;
    uint64_t olum;
    uint64_t hata;
};
constexpr Beklenti BEKLENTILER[] = {
    {"merhaba", OLUM_YOK, 0},
    {"cagri_sinama", OLUM_YOK, 0},
    {"null_oku", 14, PF_U},
    {"cekirdek_oku", 14, PF_U | PF_P},
    {"hhdm_yaz", 14, PF_U | PF_P | PF_W},
    {"cekirdek_calistir", 14, PF_U | PF_P | PF_I},
    {"kod_yaz", 14, PF_U | PF_P | PF_W},
    {"yigin_calistir", 14, PF_U | PF_P | PF_I},
    {"yigin_tasma", 14, PF_U | PF_W},
    {"kotu_rsp", 14, PF_U | PF_P | PF_W},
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
    {"cpp_sinama", OLUM_YOK, 0},
    {"rodata_yaz", 14, PF_U | PF_P | PF_W},
    {"obek_sinama", 14, PF_U | PF_P | PF_I},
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

}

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
    {
        Surec& s = bitene_dek("gs_oku", baslat_ic("gs_oku", true));
        if (s.olum != 14 || s.hata_kodu != PF_U) yanlis("gs_oku", "beklenen sebeple bitmedi");
        if (s.adres != 0x10) {
            seri::yaz("surec oz sinama: gs_oku hata adresi ");
            seri::yaz_hex(s.adres);
            seri::yaz('\n');
            yanlis("gs_oku", "surecin GS tabani 0 degil (cekirdek blogu sizdi?)");
        }
        adet++;
    }
    {
        Surec& s = bitene_dek("kanonik_olmayan_rsp", baslat_ic("kanonik_olmayan_rsp", true));
        if (s.olum != 12 && s.olum != 13) yanlis("kanonik_olmayan_rsp", "beklenen sebeple bitmedi");
        adet++;
    }
    {
        const char* const iki[] = {"bir", "iki"};
        const Surec& s = bitene_dek("cpp_sinama", baslat_ic("cpp_sinama", true, 0, 2, iki));
        if (s.olum != OLUM_YOK || s.cikis_kodu) yanlis("cpp_sinama", "argumanlar yanlis");
        adet++;
        const char* const ekran[] = {"ekran"};
        const Surec& e = bitene_dek("cpp_sinama", baslat_ic("cpp_sinama", true, abi::YET_EKRAN, 1, ekran));
        if (e.olum != OLUM_YOK || e.cikis_kodu) yanlis("cpp_sinama", "aygit cagrisi yanlis");
        adet++;
        const char* const denetim[] = {"denetim"};
        const Surec& dn = bitene_dek("cpp_sinama", baslat_ic("cpp_sinama", true, abi::YET_DENETIM, 1, denetim));
        if (dn.olum != OLUM_YOK || dn.cikis_kodu) yanlis("cpp_sinama", "denetim cagrisi yanlis");
        adet++;
        const char* const ag_arg[] = {"ag"};
        const Surec& ad = bitene_dek("cpp_sinama", baslat_ic("cpp_sinama", true, abi::YET_AG, 1, ag_arg));
        if (ad.olum != OLUM_YOK || ad.cikis_kodu) yanlis("cpp_sinama", "ag cagrisi yanlis");
        adet++;
        const char* const oturum[] = {"oturum"};
        const Surec& ot = bitene_dek("cpp_sinama", baslat_ic("cpp_sinama", true, abi::YET_OTURUM, 1, oturum));
        if (ot.olum != OLUM_YOK || ot.cikis_kodu) yanlis("cpp_sinama", "oturum cagrisi yanlis");
        adet++;
        const char* cok[AZAMI_ARG];
        for (auto& c : cok) c = "1";
        if (baslat_ic("cpp_sinama", true, 0, AZAMI_ARG, cok)) yanlis("cpp_sinama", "fazla arguman kabul edildi");
        static char dev[SAYFA + 1];
        for (uint64_t i = 0; i < SAYFA; i++) dev[i] = 'a';
        const char* const buyuk[] = {dev};
        if (baslat_ic("cpp_sinama", true, 0, 1, buyuk)) yanlis("cpp_sinama", "dev arguman kabul edildi");
    }
    {
        const Surec& s = bitene_dek("istisna_sinama", baslat_ic("istisna_sinama", true));
        if (s.olum != OLUM_YOK || s.cikis_kodu) {
            seri::yaz("surec oz sinama: istisna_sinama, adim ");
            seri::yaz_sayi(s.cikis_kodu);
            seri::yaz(", olum ");
            seri::yaz_hex(s.olum);
            seri::yaz(", RIP ");
            seri::yaz_hex(s.rip);
            seri::yaz(", adres ");
            seri::yaz_hex(s.adres);
            seri::yaz('\n');
            yanlis("istisna_sinama", "cozucu yanlis");
        }
        adet++;
        const char* const kipler[] = {"yakalanmamis", "noexcept", "yalanci"};
        for (int k = 0; k < 3; k++) {
            const char* const arg[] = {kipler[k]};
            const Surec& t = bitene_dek("istisna_sinama", baslat_ic("istisna_sinama", true, 0, 1, arg));
            if (t.olum != OLUM_YOK || t.cikis_kodu != 134) {
                seri::yaz("istisna_sinama ");
                seri::yaz(kipler[k]);
                seri::yaz(": olum ");
                seri::yaz_sayi(static_cast<uint64_t>(t.olum));
                seri::yaz(", cikis kodu ");
                seri::yaz_sayi(static_cast<uint64_t>(t.cikis_kodu));
                seri::yaz('\n');
                yanlis("istisna_sinama", "terminate calismadi");
            }
            adet++;
        }
        const char* const yigin_arg[] = {"yigin"};
        const Surec& y = bitene_dek("istisna_sinama", baslat_ic("istisna_sinama", true, 0, 1, yigin_arg));
        if (y.olum != 14 || y.hata_kodu != (PF_U | PF_W)) yanlis("istisna_sinama", "yigin korumasi calismadi");
        adet++;
    }
    {
        const struct {
            const char* kip;
            uint32_t yetenek;
        } izinler[] = {{"hic", 0}, {"ag", abi::YET_AG}, {"tara", abi::YET_TARA}, {"ikisi", abi::YET_AG | abi::YET_TARA}, {"yakala", abi::YET_YAKALA}};
        for (const auto& i : izinler) {
            const char* const arg[] = {i.kip};
            const Surec& s = bitene_dek("izin_sinama", baslat_ic("izin_sinama", true, i.yetenek, 1, arg));
            if (s.olum != OLUM_YOK || s.cikis_kodu) {
                seri::yaz("surec oz sinama: izin_sinama ");
                seri::yaz(i.kip);
                seri::yaz(", adim ");
                seri::yaz_sayi(s.cikis_kodu);
                seri::yaz('\n');
                yanlis("izin_sinama", "yetenek denetimi yanlis");
            }
            adet++;
        }
    }
    {
        Surec& s = bitene_dek("sse_istisna", baslat_ic("sse_istisna", true));
        if (s.olum != 19 && !(s.olum == OLUM_YOK && s.cikis_kodu == 99)) yanlis("sse_istisna", "beklenen sebeple bitmedi");
        adet++;
    }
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
    {
        const Surec& t = bitene_dek("fpu_temiz", baslat_ic("fpu_temiz", true));
        if (t.olum != OLUM_YOK || t.cikis_kodu) yanlis("fpu_temiz", "onceki surecin izi kaldi");
        adet++;
    }
    zaman::bekle_ms(20);
    if (!oldur(inatci)) yanlis("dongu", "kendiliginden bitti");
    if (bitene_dek("dongu", inatci).olum != OLUM_OLDURME) yanlis("dongu", "oldurulemedi");
    if (oldur_cagrisi(tablo[TABLO - 1], inatci) != hata(abi::HATA_YOK)) yanlis("oldur", "biten surec olduruldu sayildi");
    adet += 2;
    {
        const SinamaGirdisi sg{vmm::cekirdek_koku(), 0, 0, 0, false};
        Surec& s = bitene_dek("merhaba", baslat_ic("merhaba", true, 0, 0, nullptr, &sg));
        if (!s.sinanan || !s.toplanacak || verilebilir(s)) yanlis("sinama", "yuva sonuc okunmadan verilebilir");
        s.toplanacak = false;
        if (!verilebilir(s)) yanlis("sinama", "sonucu okunan yuva verilmiyor");
        adet++;
    }
    {
        if (tablo[TABLO - 1].durum != Durum::Bos) yanlis("gecici", "ayrik yuva siradan surece verildi");
        Surec& g = bitene_dek("merhaba", baslat_ic("merhaba", true, 0, 0, nullptr, nullptr, true));
        if (&g != &tablo[TABLO - 1] || !g.gecici || !verilebilir(g)) yanlis("gecici", "ayrik yuvaya konmadi");
        Surec& h = bitene_dek("merhaba", baslat_ic("merhaba", true, 0, 0, nullptr, nullptr, true));
        if (&h != &g) yanlis("gecici", "biten gecici yuva once verilmedi");
        const uint64_t gd = baslat_ic("dongu", true, 0, 0, nullptr, nullptr, true);
        Surec* gs = kimlikle_bul(gd);
        if (!gs || oldur_cagrisi(*gs, gd) != HATA_DEGER) yanlis("oldur", "kendini oldurmek reddedilmedi");
        if (!gs || oldur_cagrisi(tablo[0], gd) != hata(abi::HATA_YOK)) yanlis("oldur", "gecici surec olduruldu");
        oldur(gd);
        bitene_dek("dongu", gd);
        adet += 3;
    }
    {
        const char* bin[] = {"/bin/scarletquartz.rai"};
        const char* uzun[] = {"/bin/scarletquartz.raix"};
        const char* kisa[] = {"/bin/scarletquartz"};
        const char* dizin[] = {"/binx/midas.rai"};
        const KabukKurali* p = kural_bul("ping", 0, nullptr);
        const KabukKurali* d = kural_bul("denetim", 0, nullptr);
        const KabukKurali* b = kural_bul("rs", 1, bin);
        if (!p || p->yetenek != abi::YET_AG || p->root || !d || !d->root || !b || !b->root || !ayni(b->ad, "scarletquartz")) yanlis("kabuk", "kural bulunamadi");
        if (kural_bul("rs", 1, uzun) || kural_bul("rs", 1, kisa) || kural_bul("rs", 1, dizin) || kural_bul("rs", 0, nullptr) || kural_bul("scarletquartz", 0, nullptr) || kural_bul("calistir", 0, nullptr))
            yanlis("kabuk", "yanlis kural eslesti");
        constexpr uint32_t ON = abi::BASLAT_ON_PLAN, GIZ = abi::BASLAT_GIZLI;
        if (!bayrak_gecerli(ON | GIZ | abi::BASLAT_KOMUT, "root") || !bayrak_gecerli(0, "rs") || !bayrak_gecerli(abi::BASLAT_GECICI | abi::BASLAT_KOMUT, "ps") || bayrak_gecerli(GIZ, "root") ||
            bayrak_gecerli(ON | GIZ, "rs") || bayrak_gecerli(ON | abi::BASLAT_GECICI, "rs") || bayrak_gecerli(abi::BASLAT_TEKIL | abi::BASLAT_GECICI, "ps") || bayrak_gecerli(32, "rs"))
            yanlis("kabuk", "bayrak denetimi yanlis");
        adet += 2;
    }
    {
        const uint64_t kd = baslat_ic("dongu", true, 0, 0, nullptr, nullptr, false, nullptr, true);
        Surec* ks = kimlikle_bul(kd);
        if (!ks || ks != &tablo[TABLO - 2] || !ks->kabuk) yanlis("kabuk", "kabuk yuvasina konmadi");
        if (baslat_ic("dongu", true, 0, 0, nullptr, nullptr, false, nullptr, true)) yanlis("kabuk", "ikinci kabuk acildi");
        if (oldur_cagrisi(tablo[0], kd) != hata(abi::HATA_YOK)) yanlis("oldur", "kabuk olduruldu");
        oldur(kd);
        bitene_dek("dongu", kd);
        adet += 3;
    }
    if (vmm::alan_sayfa_sayisi() != alan_once) yanlis("bellek", "surec sayfalari geri donmedi");
    {
        cpu::KesmesizBolge bolge;
        for (auto& s : tablo) s = Surec{};
    }
    const auto belge = [](const char* y) {
        uint64_t n = 0;
        while (y[n]) n++;
        return belge_programi(y, n) != nullptr;
    };
    if (!belge("/a.rai") || !belge("/k/B.CPP") || !belge("/a.c") || belge("/a.cxx") || belge("/.rai") || belge("/a.cpp.bin") || belge("/d.rai/x") || belge("/a.raii") ||
        belge("/a.ra") || !belge("/n.TXT") || !belge("/a.cpp.md") || !belge("/k/ayar.json") || belge("/a.txtx") || belge("/.txt"))
        yanlis("belge", "uzantiya gore program secimi yanlis");
    if (!prog_oneki("/prog/gezgin") || prog_oneki("/progx/gezgin") || prog_oneki("/disk/prog/gezgin") || !elf_adi("gezgin") || elf_adi("gezgin2") || elf_adi(""))
        yanlis("belge", "/prog altindaki program cozulemedi");
    const auto rai = [](const char* y) {
        uint64_t n = 0;
        while (y[n]) n++;
        return rai_mi(y, n);
    };
    if (!rai("/a.rai") || !rai("/k/B.RAI") || rai("/.rai") || rai("/k/.rai") || rai("/a.rs") || rai("/a.raii") || rai("/d.rai/x") || rai("a.rai") ||
        rai("/a.ra") || rai("/arai") || !rai("/x.y.rai"))
        yanlis("calistir", "rai uzantisi denetimi yanlis");
    if (!ayni(VARSAYILAN_DIL.ad, "RaidenScript") || !ayni(VARSAYILAN_DIL.uzantilar, ".rai") || !VARSAYILAN_DIL.calistirici ||
        !ayni(VARSAYILAN_DIL.calistirici, "rs") || !elf_bul(VARSAYILAN_DIL.calistirici))
        yanlis("diller", "RaidenScript ilk dil ve on kurulu olmali");
    for (const Dil& d : DILLER) {
        if (d.calistirici && !elf_bul(d.calistirici)) yanlis("diller", "calistiricisi imajda olmayan dil");
        for (const char* p = d.uzantilar; *p;) {
            char y[16] = "/a";
            uint64_t n = 2;
            while (*p && *p != ' ' && n < sizeof y - 1) y[n++] = *p++;
            if (*p && *p != ' ') yanlis("diller", "uzanti cok uzun");
            if (*p) p++;
            y[n] = 0;
            if (dil_bul(y, n) != &d) yanlis("diller", "uzanti iki dile birden ait");
            if (!belge_programi(y, n)) yanlis("diller", "dilin uzantisi RaidenIDE'de acilmiyor");
            if (hedef_program(y, n) != d.calistirici) yanlis("diller", "calistirici uzantidan bulunamadi");
        }
    }
    {
        constexpr uint64_t TABAN = 0x40000000;
        const uint64_t alan = vmm::alan_olustur();
        uint64_t ust = 0, alt = 0;
        if (!alan || !vmm::alan_sayfa_ekle(alan, TABAN + SAYFA, vmm::YAZILIR, ust) || !vmm::alan_sayfa_ekle(alan, TABAN, vmm::YAZILIR, alt))
            yanlis("kopya", "sinama alani kurulamadi");
        if (alt + SAYFA == ust) yanlis("kopya", "sinama sayfalari fiziksel bitisik");
        uint8_t* a = vmm::fiz<uint8_t>(alt);
        uint8_t* u = vmm::fiz<uint8_t>(ust);
        for (uint64_t i = 0; i < SAYFA; i++) {
            a[i] = 0xA5;
            u[i] = 0x5A;
        }
        uint8_t al[8], bos[4];
        __builtin_memset(al, 0xEE, sizeof al);
        __builtin_memset(bos, 0xEE, sizeof bos);
        kullanicidan_al(alan, TABAN + SAYFA - 3, al, sizeof al);
        kullanicidan_al(alan, TABAN + 2 * SAYFA - 2, bos, sizeof bos);
        const uint8_t ver[4] = {1, 2, 3, 4};
        kullaniciya_ver(alan, TABAN + SAYFA - 2, ver, sizeof ver);
        const bool okuma = al[0] == 0xA5 && al[2] == 0xA5 && al[3] == 0x5A && al[7] == 0x5A;
        const bool sifir = bos[0] == 0x5A && bos[1] == 0x5A && bos[2] == 0 && bos[3] == 0;
        const bool yazma = a[SAYFA - 3] == 0xA5 && a[SAYFA - 2] == 1 && a[SAYFA - 1] == 2 && u[0] == 3 && u[1] == 4 && u[2] == 0x5A;
        vmm::alan_yok_et(alan);
        if (!okuma || !sifir || !yazma) yanlis("kopya", "sayfa sinirini asan kullanici kopyasi yanlis");
    }
    seri::yaz("surec oz sinama: ");
    seri::yaz_sayi(adet);
    seri::yaz(" program dogru bitti (cekirdek okuma, ayricalikli komut, W^X, kotu isaretci, kotu yigin, FPU ayrimi); bellek geri dondu.\n");
}

}
