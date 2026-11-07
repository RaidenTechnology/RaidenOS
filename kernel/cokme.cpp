#include "cokme.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/io.hpp"
#include "arch/x86_64/kilit.hpp"
#include "arch/x86_64/yerel.hpp"
#include "bellek/obek.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "gorev.hpp"
#include "smp.hpp"
#include "surucu/seri.hpp"

extern "C" char __cekirdek_basi[];
extern "C" char __cekirdek_sonu[];
extern "C" char yigin_koruma[];         // giris.S: yığının hemen altındaki eşlenmemiş sayfa
extern "C" char kesme_ortak_donus[];    // kesme.S: call kesme_isle'nin dönüş adresi

namespace cokme {

namespace {

const BootFramebuffer* ekran = nullptr;

} // namespace

// Döküm başladı: döken çekirdekte kilitler beklemesiz geçer (kilit.hpp).
volatile bool suruyor = false;
// Dökümü yazan çekirdeğin sırası; tek bir çekirdek döker. Aynı anda çöken
// ikincisi sessizce durur: iki döküm seri portta harf harf karışırdı.
uint32_t dokum_cekirdegi = 0xFFFFFFFF;

bool dokum_bende() { return __atomic_load_n(&dokum_cekirdegi, __ATOMIC_ACQUIRE) == yerel::bu().sira; }

namespace {

constexpr const char* ISTISNA_ADLARI[kesme::ISTISNA_SAYISI] = {
    "Bolme hatasi (#DE)",          "Hata ayiklama (#DB)",
    "NMI",                         "Kesme noktasi (#BP)",
    "Tasma (#OF)",                 "Sinir asimi (#BR)",
    "Gecersiz komut (#UD)",        "Aygit yok (#NM)",
    "Cift hata (#DF)",             "Yardimci islemci segment asimi",
    "Gecersiz TSS (#TS)",          "Segment yok (#NP)",
    "Yigin segment hatasi (#SS)",  "Genel koruma hatasi (#GP)",
    "Sayfa hatasi (#PF)",          "Ayrilmis (15)",
    "x87 kayan nokta (#MF)",       "Hizalama denetimi (#AC)",
    "Makine denetimi (#MC)",       "SIMD kayan nokta (#XM)",
    "Sanallastirma (#VE)",         "Denetim korumasi (#CP)",
    "Ayrilmis (22)", "Ayrilmis (23)", "Ayrilmis (24)", "Ayrilmis (25)",
    "Ayrilmis (26)", "Ayrilmis (27)",
    "Hipervizor enjeksiyonu (#HV)", "VMM iletisimi (#VC)",
    "Guvenlik (#SX)",              "Ayrilmis (31)",
};

constexpr int CIFT_HATA = 8;
constexpr int SAYFA_HATASI = 14;

void baslik()
{
    // Panik kesmeler açıkken de gelebilir; döküm yarıda zamanlayıcıyla bölünmesin.
    __asm__ volatile("cli" ::: "memory");
    // seri ve görev kodu gs:0'a dokunur: yanlışsa önce düzelt.
    const bool gs_onarildi = yerel::onar();
    uint32_t bos = 0xFFFFFFFF;
    const uint32_t ben = yerel::bu().sira;
    if (!__atomic_compare_exchange_n(&dokum_cekirdegi, &bos, ben, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE) && bos != ben)
        io::durdur();
    suruyor = true;
    // Öbür çekirdekler çalışmayı sürdürürse dökümün ortasına kendi çıktılarını
    // ya da (bu çekirdeği bekleyen bir TLB vuruşundan) ikinci bir panik
    // yazarlar. Kesmesi kapalı olanlara IPI gitmez: onlar kilit ve vuruş
    // beklerken kendileri durur (kilit::cokuyorsa_dur).
    if (smp::ayakta() > 1) apic::ipi_digerlerine(kesme::VEKTOR_DUR);
    // Ekran artık çökme ekranının: terminal aynası dökümü onun üstüne yazmasın
    // (çöken, terminalin kendisi de olabilir).
    seri::ayna_kur(nullptr);
    seri::yaz("\n!!! RaidenOS CEKIRDEK COKTU !!!\n");
    if (gs_onarildi) seri::yaz("Not      : GS bir cekirdek blogunu gostermiyordu, onarildi (swapgs eksik?)\n");
    if (const char* ad = gorev::simdiki_ad()) {
        seri::yaz("Gorev    : ");
        seri::yaz(ad);
        seri::yaz(" (kimlik ");
        seri::yaz_sayi(gorev::simdiki_kimlik());
        seri::yaz(")\n");
    }
}

void yazmac(const char* ad, uint64_t deger)
{
    seri::yaz(ad);
    seri::yaz("=");
    seri::yaz_hex(deger);
    seri::yaz("  ");
}

// Sayfa hatasının hata kodu, erişimin ne olduğunu bit bit anlatır.
void sayfa_hatasi_coz(uint64_t kod)
{
    seri::yaz("Adres    : ");
    yazmac("CR2", cpu::cr2());
    seri::yaz("[");
    seri::yaz(kod & 0x01 ? "koruma ihlali" : "sayfa yok");
    seri::yaz(kod & 0x02 ? ", yazma" : ", okuma");
    seri::yaz(kod & 0x04 ? ", kullanici" : ", cekirdek");
    if (kod & 0x08) seri::yaz(", ayrilmis bit");
    if (kod & 0x10) seri::yaz(", komut okuma");
    seri::yaz("]\n");
}

bool cekirdek_icinde(uint64_t adres)
{
    return adres >= reinterpret_cast<uint64_t>(__cekirdek_basi) &&
           adres < reinterpret_cast<uint64_t>(__cekirdek_sonu);
}

// [adres, adres+boyut) çökme anında okunabilir mi: ya çekirdek imajında
// (açılış yığını .bss'te) ya da tek bir iş parçacığı yığınının eşli kısmında.
// Döküm sırasında okunamayan bir adrese dokunmak #PF → #DF zinciri başlatır.
bool okunabilir(uint64_t adres, uint64_t boyut)
{
    if (cekirdek_icinde(adres) && cekirdek_icinde(adres + boyut - 1)) return true;
    yigin::Yigin y;
    return yigin::konum(adres, y) == yigin::Konum::YIGIN && adres + boyut <= y.ust;
}

// Çekirdek -fno-omit-frame-pointer ile derlenir: her çerçevede [rbp] bir
// öncekinin rbp'si, [rbp+8] dönüş adresi. giris.S rbp'yi 0'la başlattığı
// için zincir orada biter. Bozuk bir yığında sonsuza gitmemek için hem
// derinlik hem de adres sınırlı.
//
// Sözleşme (host'taki sembolleştirici buna güvenir): #0 her zaman hatanın
// TAM adresidir, #1+ dönüş adresidir. Tam adres yoksa (panik) rip = 0 ver,
// #0 hiç basılmaz.
void yigin_izi(uint64_t rip, uint64_t rbp)
{
    seri::yaz("Yigin izi:\n");
    if (rip) {
        seri::yaz("  iz #0 ");
        seri::yaz_hex(rip);
        seri::yaz("\n");
    }

    // Özyinelemeyle taşan yığında aynı dönüş adresi yüzlerce kez gelir ve
    // asıl çağıranı 16 satırın dışına iter. Ard arda tekrarlar tek satırda
    // sayılır; zincir yine sonuna kadar (en çok 1024 çerçeve) yürünür.
    uint64_t onceki = 0, tekrar = 0;
    auto tekrari_yaz = [&]() {
        if (!tekrar) return;
        seri::yaz("  ... ayni donus adresi ");
        seri::yaz_sayi(tekrar);
        seri::yaz(" kez daha (ozyineleme)\n");
        tekrar = 0;
    };

    int derinlik = 1;
    for (int adim = 0; adim < 1024 && derinlik < 16; adim++) {
        if (rbp == 0 || (rbp & 7) || !okunabilir(rbp, 16)) break;
        const auto* cerceve = reinterpret_cast<const uint64_t*>(rbp);
        uint64_t donus = cerceve[1];
        if (donus == 0) break;
        if (donus == onceki) {
            tekrar++;
            rbp = cerceve[0];
            continue;
        }
        tekrari_yaz();
        onceki = donus;
        seri::yaz("  iz #");
        seri::yaz_sayi(static_cast<uint64_t>(derinlik));
        seri::yaz(" ");
        // Dönüş adresi call'ın SONRASINI gösterir; satırı doğru bulmak için
        // sembolleştirici bir bayt geriye bakmalı. O işi host tarafı yapar.
        seri::yaz_hex(donus);
        seri::yaz("\n");

        // kesme_isle'nin çerçevesi: [rbp+8] dönüş adresi, hemen üstünde
        // kesme_ortak'ın yığına dizdiği Cerceve. Zincir rbp ile devam eder
        // ama kesilen işlevin kendisi (RIP) zincirde yoktur; onu buradan al.
        // Kaydedilen RIP sıradaki komutu gösterdiği için host'un 1 geri
        // bakması, kesilen komuta denk gelir.
        if (donus == reinterpret_cast<uint64_t>(kesme_ortak_donus) && derinlik < 15 &&
            okunabilir(rbp + 16, sizeof(kesme::Cerceve))) {
            const auto* k = reinterpret_cast<const kesme::Cerceve*>(rbp + 16);
            derinlik++;
            seri::yaz("  iz #");
            seri::yaz_sayi(static_cast<uint64_t>(derinlik));
            seri::yaz(" ");
            seri::yaz_hex(k->rip);
            seri::yaz("  (kesilen kod, vektor ");
            seri::yaz_sayi(k->vektor);
            seri::yaz(")\n");
        }
        rbp = cerceve[0];
        derinlik++;
    }
    tekrari_yaz();
}

void ekrani_kirmiziya_boya()
{
    if (!ekran) return;
    // fiz(): çökme sayfa tablosu değişiminden önce de sonra da olabilir.
    auto* fb = vmm::fiz<volatile uint32_t>(ekran->taban);
    auto renk = [](uint8_t r, uint8_t g, uint8_t b) -> uint32_t {
        if (ekran->bicim == PIKSEL_RGBX) return r | g << 8 | b << 16;
        return b | g << 8 | r << 16;
    };
    const uint32_t zemin = renk(48, 0, 8);
    const uint32_t serit = renk(255, 32, 0);
    for (uint32_t y = 0; y < ekran->yukseklik; y++)
        for (uint32_t x = 0; x < ekran->genislik; x++)
            fb[y * ekran->satir_piksel + x] = y < 6 ? serit : zemin;
}

[[noreturn]] void bitir()
{
    ekrani_kirmiziya_boya();
    seri::yaz("Sistem durduruldu.\n");
    io::durdur();
}

} // namespace

void ekran_ayarla(const BootFramebuffer& e)
{
    ekran = &e;
}

const char* istisna_adi(uint64_t vektor)
{
    return vektor < kesme::ISTISNA_SAYISI ? ISTISNA_ADLARI[vektor] : "Isleyicisi olmayan kesme";
}

void istisna(const kesme::Cerceve& c)
{
    baslik();
    seri::yaz("Istisna  : ");
    seri::yaz(istisna_adi(c.vektor));
    seri::yaz("  vektor ");
    seri::yaz_sayi(c.vektor);
    seri::yaz("  hata kodu ");
    seri::yaz_hex(c.hata_kodu);
    seri::yaz("\n");

    if (c.vektor == SAYFA_HATASI) sayfa_hatasi_coz(c.hata_kodu);

    // Taşan yığın koruma sayfasına çarpar; CPU hata çerçevesini de oraya
    // itemeyince #PF #DF'ye döner. CR2 iki durumda da koruma sayfasını gösterir.
    const uint64_t koruma = reinterpret_cast<uint64_t>(yigin_koruma);
    if ((c.vektor == SAYFA_HATASI || c.vektor == CIFT_HATA) &&
        cpu::cr2() >= koruma && cpu::cr2() < koruma + 4096) {
        seri::yaz("Neden    : cekirdek yigini tasti (koruma sayfasi ");
        seri::yaz_hex(koruma);
        seri::yaz(")\n");
    }
    if (c.vektor == SAYFA_HATASI && !(c.hata_kodu & 1) &&
        cpu::cr2() >= obek::TABAN && cpu::cr2() < obek::SON)
        seri::yaz("Neden    : obekte eslenmemis adres (tasma ya da birakilmis buyuk nesne)\n");

    // İş parçacığı yığınları: aynı #PF → #DF yolu, ama hangi yığın?
    yigin::Yigin y;
    const yigin::Konum k = yigin::konum(cpu::cr2(), y);
    if ((c.vektor == SAYFA_HATASI || c.vektor == CIFT_HATA) && k == yigin::Konum::KORUMA) {
        seri::yaz("Neden    : is parcacigi yigini tasti (yigin ");
        seri::yaz_hex(y.alt);
        seri::yaz(" - ");
        seri::yaz_hex(y.ust);
        seri::yaz(", ");
        seri::yaz_sayi((y.ust - y.alt) / 1024);
        seri::yaz(" KB)\n");
    }
    if (c.vektor == SAYFA_HATASI && k == yigin::Konum::BOS_YUVA)
        seri::yaz("Neden    : bos yigin yuvasi (birakilmis bir is parcaciginin yiginina erisim?)\n");

    seri::yaz("\n");
    yazmac("RIP", c.rip); yazmac("CS ", c.cs);  yazmac("RFL", c.rflags); seri::yaz("\n");
    yazmac("RSP", c.rsp); yazmac("SS ", c.ss);  yazmac("RBP", c.rbp);    seri::yaz("\n");
    yazmac("RAX", c.rax); yazmac("RBX", c.rbx); yazmac("RCX", c.rcx);    seri::yaz("\n");
    yazmac("RDX", c.rdx); yazmac("RSI", c.rsi); yazmac("RDI", c.rdi);    seri::yaz("\n");
    yazmac("R8 ", c.r8);  yazmac("R9 ", c.r9);  yazmac("R10", c.r10);    seri::yaz("\n");
    yazmac("R11", c.r11); yazmac("R12", c.r12); yazmac("R13", c.r13);    seri::yaz("\n");
    yazmac("R14", c.r14); yazmac("R15", c.r15);                          seri::yaz("\n");
    yazmac("CR0", cpu::cr0()); yazmac("CR3", cpu::cr3()); yazmac("CR4", cpu::cr4()); seri::yaz("\n\n");

    yigin_izi(c.rip, c.rbp);
    bitir();
}

void panik(const char* neden)
{
    baslik();
    seri::yaz("Panik    : ");
    seri::yaz(neden);
    seri::yaz("\n\n");
    // Panikte tam bir hata adresi yok: zinciri kendi çerçevemizden yürüt,
    // ilk satır (#1) panik'i çağıran yer olur.
    yigin_izi(0, reinterpret_cast<uint64_t>(__builtin_frame_address(0)));
    bitir();
}

} // namespace cokme

namespace kilit {

bool cokme_suruyor() { return cokme::suruyor && cokme::dokum_bende(); }

void cokuyorsa_dur()
{
    if (cokme::suruyor && !cokme::dokum_bende()) io::durdur();
}

void ayni_cekirdek(const char* ad)
{
    seri::yaz("kilit: ");
    seri::yaz(ad);
    seri::yaz(" ayni cekirdekte ikinci kez istendi\n");
    cokme::panik("kilit: ozyinelemeli alma (kendi kendini kilitleme)");
}

} // namespace kilit
