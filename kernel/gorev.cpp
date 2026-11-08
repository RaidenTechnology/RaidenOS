#include "gorev.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/gdt.hpp"
#include "arch/x86_64/kesme.hpp"
#include "arch/x86_64/kilit.hpp"
#include "arch/x86_64/yerel.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

extern "C" void baglam_degistir(uint64_t* eski_rsp, uint64_t yeni_rsp);   // baglam.S
extern "C" char gorev_baslangic[];                                        // baglam.S

namespace gorev {

namespace {

enum class Durum : uint8_t { HAZIR, CALISIYOR, UYUYOR, BITTI };

struct Gorev {
    uint64_t rsp = 0;               // görev çalışmıyorken kaydedilmiş yığın tepesi
    yigin::Yigin yigin{0, 0};       // kök görevlerde boş: çekirdeğin açılış yığınını kullanır
    uint64_t kimlik = 0;
    const char* ad = "";
    Durum durum = Durum::HAZIR;
    uint32_t cekirdek = 0;          // halkasının çekirdeği (yerel::Veri sırası); hiç değişmez
    Gorev* sonraki = nullptr;       // halkada sıradaki; bitince ölüler listesinde
    uint64_t dilim_basi = 0;        // şu anki diliminin başladığı TSC
    uint64_t uyanma = 0;            // UYUYOR iken: bu TSC'ye gelince HAZIR olur
    uint64_t kok = 0;               // adres alanı (PML4); çekirdek görevlerinde ortak olan
    void* fpu = nullptr;            // FPU kullanıyorsa kayıt alanı (fpu_kur)
};

// Çekirdek başına çizelge (SMP adım 5b). Her çekirdeğin kendi halkası var ve
// görevler göç etmez: bir halkanın görevlerini yalnızca o çekirdek çalıştırır.
// Öbür çekirdekler halkaya yalnızca görev ekler (olustur), uyuyanı HAZIR yapar
// (durt) ya da okur (yasiyor_mu); hepsi halkanın kilidiyle.
//
// Göç olmadığı için kilit bağlam değişiminin öbür yanına taşınmaz: gec() onu
// baglam_degistir'den önce bırakır. Kesmeler hâlâ kapalı ve eski görevi bu
// çekirdekten başka kimse başlatamaz; rsp'si kaydedilmeden ona dönülmez.
struct Cizelge {
    kilit::Kilit kilit{"gorev halkasi"};
    Gorev kok;                      // çekirdeğin açılış akışı: BSP'de "ana", AP'de "bosta"; hiç bitmez
    Gorev* olular = nullptr;        // bitmiş ama yığını henüz geri verilmemiş görevler
    bool kurulu = false;            // yayınla açılır: true görülünce halka hazır
    // Kilit altında yazılır ve okunur: halkaya görev koyan, çekirdek hlt'te
    // bekliyorsa onu IPI ile dürter (kayıp uyandırma yok, gec()'e bakın).
    bool bosta = false;
    uint64_t bosta_sayisi = 0;      // açılıştan beri kaç kez hlt'te beklendi
    uint64_t gecisler = 0;          // bu çekirdekteki bağlam değişimleri
};

Cizelge cizelgeler[yerel::AZAMI];
uint64_t son_kimlik = 0;            // atomik artırılır: kimlikler bütün çekirdeklerde tek
uint64_t dilim_tsc = 0;

Cizelge& cz() { return cizelgeler[yerel::bu().sira]; }

// Bu çekirdekte çalışan görev (yerel::Veri). Kurulana kadar nullptr: vazgec/tik
// bir şey yapmaz. Başka bir çekirdeğinki yalnızca onun kilidi tutulurken okunur:
// gec() onu kilit altında değiştirir.
Gorev*& simdiki_() { return reinterpret_cast<Gorev*&>(yerel::bu().simdiki); }
Gorev* simdiki_bul(uint32_t sira) { return static_cast<Gorev*>(yerel::al(sira).simdiki); }

bool kurulu_mu(uint32_t sira)
{
    return sira < yerel::AZAMI && __atomic_load_n(&cizelgeler[sira].kurulu, __ATOMIC_ACQUIRE);
}

// Hlt'te bekleyen çekirdeği uyandırır. Kilit dışında çağrılır; gereksiz bir
// dürtme zararsız (çekirdek bir tur tarar, yine uyur).
void durt_ipi(uint32_t sira)
{
    apic::ipi_gonder(static_cast<uint8_t>(yerel::al(sira).apic), kesme::VEKTOR_DURT);
}

// IPI'nin tek işi hlt'i bitirmek; uyanan çekirdek halkasını kendisi tarar.
void durt_kesmesi(kesme::Cerceve&) { apic::eoi(); }

// Neden 10 ms: QEMU tiklerin ~%65'ini teslim ediyor (~1,5 ms'de bir), 1 ms'lik
// dilim bu gürültüde kaybolurdu; 10 ms ~7 tik demek, tik kaybına dayanıklı.
// Geçiş başına maliyet ihmal edilebilir (iki çubuk göreviyle ~140 geçiş/s).
constexpr uint64_t DILIM_MS = 10;

// Zamanlayıcı kesmesinde: çalışan görev g kesilip sıra başkasına verilsin mi?
// simdi: TSC. Sıradaki hazır görev yoksa gec() zaten hiçbir şey yapmaz.
//
// Herkese aynı dilim; ana görev dahil, ayrıcalık yok: sonsuz döngüye giren
// bir görev (ana bile olsa) sistemi kilitleyememeli. Öncelik gerekince
// dilim görev başına olur, karar yine burada verilir.
//
// Uyanan görev çalışanı kesmez, sırasını bekler: sık uyanan bir görev
// başkalarının dilimini bölemesin. Bedeli, meşgul bir çekirdekte uykunun bir
// dilim (10 ms) kadar uzayabilmesi; gecikmeye duyarlı görev boştaki bir
// çekirdekte yaratılabilir (olustur_cekirdekte). İstisna durt_oncelikli: disk
// isteği başına dilim beklemek yazmayı yüzlerce kat yavaşlatırdı.
bool onle_mi(const Gorev& g, uint64_t simdi)
{
    return simdi - g.dilim_basi >= dilim_tsc;
}

// Vakti gelen uyuyanları HAZIR yap. Kendi halkasının kilidi tutulurken.
void uyandir(uint64_t simdi)
{
    Gorev* g = simdiki_();
    do {
        if (g->durum == Durum::UYUYOR && simdi >= g->uyanma) g->durum = Durum::HAZIR;
        g = g->sonraki;
    } while (g != simdiki_());
}

// Yeni görev o halkada çalışanın hemen arkasına girer: ilk sıra ona gelir.
void halkaya_ekle(Gorev* calisan, Gorev* g)
{
    g->sonraki = calisan->sonraki;
    calisan->sonraki = g;
}

void halkadan_cikar(Gorev* g)
{
    Gorev* o = g;
    while (o->sonraki != g) o = o->sonraki;
    o->sonraki = g->sonraki;
}

// Bitmiş görevlerin yığınlarını geri ver. Bir görev kendi yığınını
// bırakamaz (üstünde duruyor); onu bu çekirdekte bir sonraki geçişte başkası
// gömer. Liste kilit altında alınır, yığınlar kilit dışında bırakılır:
// yigin::birak → vmm::kaldir → TLB vuruşu öbür çekirdekleri bekler, onlardan
// biri bu halkanın kilidini bekliyor olabilir.
void olulari_gom(Cizelge& c)
{
    c.kilit.al();
    Gorev* o = c.olular;
    c.olular = nullptr;
    c.kilit.birak();
    while (o) {
        Gorev* sonraki = o->sonraki;
        yigin::birak(o->yigin);
        delete o;
        o = sonraki;
    }
}

Gorev* siradaki_hazir(Gorev* eski)
{
    for (Gorev* g = eski->sonraki; g != eski; g = g->sonraki)
        if (g->durum == Durum::HAZIR) return g;
    return nullptr;
}

// Sıradaki hazır göreve geç. Kesmeler kapalı ve c.kilit (kendi halkası)
// tutulurken çağrılır; kilidi her yoldan bırakır. Geçildiyse true; çağıran
// görev buraya ancak sırası yeniden geldiğinde döner.
//
// Çağıran uyuyorsa ya da bittiyse ve kimse hazır değilse, biri uyanana dek
// burada, çağıranın yığınında hlt ile beklenir (ayrı bir boşta görevi yok).
bool gec(Cizelge& c)
{
    Gorev* eski = simdiki_();
    Gorev* yeni = siradaki_hazir(eski);
    while (!yeni) {
        if (eski->durum == Durum::CALISIYOR || eski->durum == Durum::HAZIR) {
            // Yalnız ya da kendi uykusundan uyandı: devam, yeni bir dilimle.
            eski->durum = Durum::CALISIYOR;
            eski->dilim_basi = cpu::tsc();
            c.kilit.birak();
            return false;
        }
        if (eski->durum == Durum::BITTI && eski->sonraki == eski)
            cokme::panik("gorev: calisacak gorev kalmadi");
        // bosta kilit altında açılır: bundan sonra halkaya görev koyan bizi
        // bosta görür ve dürter; önce koyduysa yukarıdaki tarama görmüştü.
        // Dürtme kesmesi cli altında gelirse bekler, sti'nin gölgesi yüzünden
        // ancak hlt başladıktan sonra teslim edilir: uyandırma kaçmaz. bosta
        // iken tik() yalnızca uyandırır, gec()'e yeniden girmez.
        c.bosta = true;
        c.bosta_sayisi++;
        c.kilit.birak();
        __asm__ volatile("sti; hlt; cli" ::: "memory");
        c.kilit.al();
        c.bosta = false;
        yeni = siradaki_hazir(eski);
    }

    if (eski->durum == Durum::BITTI) {
        halkadan_cikar(eski);
        eski->sonraki = c.olular;
        c.olular = eski;
    } else if (eski->durum == Durum::CALISIYOR) {
        eski->durum = Durum::HAZIR;
    }
    yeni->durum = Durum::CALISIYOR;
    yeni->dilim_basi = cpu::tsc();
    simdiki_() = yeni;
    c.gecisler++;
    c.kilit.birak();

    // Kök görevler halka 3'e hiç inmez; açılış yığınının üstü burada lazım değil.
    if (yeni->yigin.ust) gdt::cekirdek_yigini_kur(yeni->yigin.ust);
    if (yeni->kok != eski->kok) cpu::cr3_yaz(yeni->kok);

    // Hevesli geçiş: tembel olan (TS + #NM) spekülatif olarak önceki sürecin
    // yazmaçlarını sızdırır (LazyFP, CVE-2018-3665).
    if (eski->fpu) cpu::fxsave(eski->fpu);
    if (yeni->fpu) {
        if (!eski->fpu) cpu::clts();
        cpu::fxrstor(yeni->fpu);
    } else if (eski->fpu) {
        cpu::cr0_yaz(cpu::cr0() | cpu::CR0_TS);
    }

    baglam_degistir(&eski->rsp, yeni->rsp);

    // Buradayız: eski görevin sırası yeniden geldi (biten görev hiç dönmez).
    // Göç yok: hâlâ aynı çekirdekteyiz, c hâlâ bizim çizelgemiz.
    olulari_gom(c);
    return true;
}

// Çekirdeğin açılış akışını halkanın tek görevi yapar.
void kok_kur(Cizelge& c, uint32_t sira, const char* ad)
{
    cpu::KesmesizBolge bolge;
    Gorev& k = c.kok;
    k.kimlik = __atomic_add_fetch(&son_kimlik, 1, __ATOMIC_RELAXED);
    k.ad = ad;
    k.kok = vmm::cekirdek_koku();
    k.durum = Durum::CALISIYOR;
    k.cekirdek = sira;
    k.sonraki = &k;
    k.dilim_basi = cpu::tsc();
    simdiki_() = &k;
    __atomic_store_n(&c.kurulu, true, __ATOMIC_RELEASE);
}

} // namespace

void kur()
{
    if (!zaman::tsc_hz()) cokme::panik("gorev: zaman::kur() once cagrilmali");
    dilim_tsc = zaman::tsc_hz() / 1000 * DILIM_MS;
    kesme::isleyici_kaydet(kesme::VEKTOR_DURT, durt_kesmesi);
    kok_kur(cz(), yerel::bu().sira, "ana");

    seri::yaz("Gorevler: zamanlayici acik, ");
    seri::yaz_sayi(DILIM_MS);
    seri::yaz(" ms dilim, sira donusumlu (round-robin), yiginlar ");
    seri::yaz_sayi(yigin::VARSAYILAN / 1024);
    seri::yaz(" KB\n");
}

void ap_kur()
{
    if (!dilim_tsc) cokme::panik("gorev: ap_kur() kur()'dan once cagrildi");
    kok_kur(cz(), yerel::bu().sira, "bosta");
}

uint64_t olustur(const char* ad, Islev islev, void* arg)
{
    return olustur_cekirdekte(ad, islev, arg, yerel::bu().sira);
}

uint64_t olustur_cekirdekte(const char* ad, Islev islev, void* arg, uint32_t sira)
{
    if (!simdiki_()) cokme::panik("gorev: kur()'dan once olustur() cagrildi");
    if (!kurulu_mu(sira)) return 0;
    Gorev* g = new Gorev;
    g->yigin = yigin::ayir();
    if (!g->yigin.alt) {
        delete g;
        return 0;
    }

    // Yığını baglam_degistir'in çekeceği düzende hazırla (düşük adresten):
    // r15 r14 r13 r12 rbx rbp, dönüş adresi. ret'ten sonra rsp = ust - 16:
    // gorev_baslangic'teki call'dan önce System V'nin istediği 16 bayt hiza.
    auto* y = reinterpret_cast<uint64_t*>(g->yigin.ust - 16) - 7;
    y[0] = 0;                                           // r15
    y[1] = 0;                                           // r14
    y[2] = reinterpret_cast<uint64_t>(islev);           // r13
    y[3] = reinterpret_cast<uint64_t>(arg);             // r12
    y[4] = 0;                                           // rbx
    y[5] = 0;                                           // rbp: yığın izi burada biter
    y[6] = reinterpret_cast<uint64_t>(gorev_baslangic); // ret buraya
    g->rsp = reinterpret_cast<uint64_t>(y);
    g->ad = ad;
    g->kok = vmm::cekirdek_koku();
    g->cekirdek = sira;
    g->kimlik = __atomic_add_fetch(&son_kimlik, 1, __ATOMIC_RELAXED);
    // Kimlik halkaya girmeden alınır: girdikten sonra görev başka bir
    // çekirdekte hemen çalışıp bitebilir, g gömülür ve okunamaz olur.
    const uint64_t kimlik = g->kimlik;

    Cizelge& c = cizelgeler[sira];
    bool durtulsun;
    {
        kilit::KilitliBolge bolge(c.kilit);
        g->durum = Durum::HAZIR;
        halkaya_ekle(simdiki_bul(sira), g);
        durtulsun = c.bosta && sira != yerel::bu().sira;
    }
    if (durtulsun) durt_ipi(sira);
    return kimlik;
}

bool vazgec()
{
    if (!simdiki_()) return false;
    cpu::KesmesizBolge bolge;
    Cizelge& c = cz();
    c.kilit.al();
    return gec(c);
}

bool uyu(uint64_t uyanma_tsc)
{
    if (!simdiki_()) return false;
    cpu::KesmesizBolge bolge;
    Cizelge& c = cz();
    c.kilit.al();
    simdiki_()->uyanma = uyanma_tsc;
    simdiki_()->durum = Durum::UYUYOR;
    gec(c);
    return true;
}

void bosta_bekle()
{
    if (!simdiki_()) {
        __asm__ volatile("hlt");
        return;
    }
    cpu::KesmesizBolge bolge;
    Cizelge& c = cz();
    c.kilit.al();
    if (siradaki_hazir(simdiki_())) {
        gec(c);
        return;
    }
    // gec()'teki bekleyişle aynı sözleşme: bosta kilit altında, dürtme kaçmaz.
    c.bosta = true;
    c.bosta_sayisi++;
    c.kilit.birak();
    __asm__ volatile("sti; hlt; cli" ::: "memory");
    c.kilit.al();
    c.bosta = false;
    c.kilit.birak();
}

namespace {

void durt_ic(uint64_t kimlik, bool oncelikli)
{
    if (!simdiki_()) return;
    const uint32_t ben = yerel::bu().sira;
    for (uint32_t i = 0; i < yerel::AZAMI; i++) {
        if (!kurulu_mu(i)) continue;
        Cizelge& c = cizelgeler[i];
        bool bulundu = false, durtulsun = false;
        {
            kilit::KilitliBolge bolge(c.kilit);
            Gorev* g = simdiki_bul(i);
            do {
                if (g->kimlik == kimlik) {
                    bulundu = true;
                    if (g->durum == Durum::UYUYOR) {
                        g->durum = Durum::HAZIR;
                        // Kendi çekirdeğimiz hlt'teyse zaten bu kesmeyle uyandı.
                        durtulsun = c.bosta && i != ben;
                        Gorev* const calisan = simdiki_bul(i);
                        if (oncelikli && i == ben && g != calisan) {
                            halkadan_cikar(g);
                            halkaya_ekle(calisan, g);
                            calisan->dilim_basi = 0;    // sonraki tik onu önler
                        }
                    }
                    break;
                }
                g = g->sonraki;
            } while (g != simdiki_bul(i));
        }
        if (durtulsun) durt_ipi(i);
        if (bulundu) return;
    }
}

} // namespace

void durt(uint64_t kimlik) { durt_ic(kimlik, false); }
void durt_oncelikli(uint64_t kimlik) { durt_ic(kimlik, true); }

void tik()
{
    if (!simdiki_()) return;
    Cizelge& c = cz();
    const uint64_t simdi = cpu::tsc();
    c.kilit.al();
    uyandir(simdi);
    if (!c.bosta && onle_mi(*simdiki_(), simdi)) {
        gec(c);
        return;
    }
    c.kilit.birak();
}

void alan_kur(uint64_t kok)
{
    cpu::KesmesizBolge bolge;
    simdiki_()->kok = kok;
    cpu::cr3_yaz(kok);
}

void fpu_kur(void* alan)
{
    cpu::KesmesizBolge bolge;
    simdiki_()->fpu = alan;
    if (alan) {
        cpu::clts();
        cpu::fxrstor(alan);
    } else {
        cpu::cr0_yaz(cpu::cr0() | cpu::CR0_TS);
    }
}

bool yasiyor_mu(uint64_t kimlik)
{
    if (!simdiki_()) return false;
    for (uint32_t i = 0; i < yerel::AZAMI; i++) {
        if (!kurulu_mu(i)) continue;
        kilit::KilitliBolge bolge(cizelgeler[i].kilit);
        Gorev* g = simdiki_bul(i);
        do {
            if (g->kimlik == kimlik) return g->durum != Durum::BITTI;
            g = g->sonraki;
        } while (g != simdiki_bul(i));
    }
    return false;
}

const char* simdiki_ad() { return simdiki_() ? simdiki_()->ad : nullptr; }
uint64_t simdiki_kimlik() { return simdiki_() ? simdiki_()->kimlik : 0; }

uint64_t gecis_sayisi()
{
    uint64_t n = 0;
    for (uint32_t i = 0; i < yerel::AZAMI; i++) n += __atomic_load_n(&cizelgeler[i].gecisler, __ATOMIC_RELAXED);
    return n;
}

namespace {

constexpr int ISBIRLIKCI_TUR = 1000;
volatile bool inatci_dur = false;

void isbirlikci(void* arg)
{
    auto* sayac = static_cast<volatile uint64_t*>(arg);
    for (int i = 0; i < ISBIRLIKCI_TUR; i++) {
        *sayac = *sayac + 1;
        vazgec();
    }
}

// Hiç vazgeçmez: diğer görevler ancak önleme varsa yeniden çalışabilir.
void inatci(void* arg)
{
    auto* sayac = static_cast<volatile uint64_t*>(arg);
    while (!inatci_dur) *sayac = *sayac + 1;
}

bool biri_yasiyor(const uint64_t* kimlik, int adet)
{
    for (int i = 0; i < adet; i++)
        if (yasiyor_mu(kimlik[i])) return true;
    return false;
}

void bitmelerini_bekle(const uint64_t* kimlik, int adet)
{
    while (biri_yasiyor(kimlik, adet)) vazgec();
}

constexpr int UYKU_TUR = 10;
constexpr uint64_t UYKU_MS = 10;

struct Uykucu {
    uint64_t ms = UYKU_MS;              // her uykunun süresi
    volatile uint64_t uyanis = 0;
    volatile uint64_t en_gec_tsc = 0;   // hedeften sonra en çok kaç TSC adımı geç uyandı
};

void uykucu(void* arg)
{
    auto* u = static_cast<Uykucu*>(arg);
    for (int i = 0; i < UYKU_TUR; i++) {
        const uint64_t hedef = cpu::tsc() + zaman::tsc_hz() / 1000 * u->ms;
        uyu(hedef);
        const uint64_t simdi = cpu::tsc();
        if (simdi < hedef) cokme::panik("gorev oz sinama: uyuyan gorev erken uyandi");
        if (simdi - hedef > u->en_gec_tsc) u->en_gec_tsc = simdi - hedef;
        u->uyanis = u->uyanis + 1;
    }
}

} // namespace

void oz_sinama()
{
    if (!cpu::kesmeler_acik()) cokme::panik("gorev oz sinama: kesmeler kapali");
    const uint64_t yigin_once = yigin::verilen();

    // 1. İşbirlikçi görevler: sıra herkese gelmeli, her biri işini bitirmeli.
    constexpr int ISBIRLIKCI = 3;
    volatile uint64_t sayac[ISBIRLIKCI] = {};
    uint64_t kimlik[ISBIRLIKCI];
    uint64_t once = cz().gecisler;
    for (int i = 0; i < ISBIRLIKCI; i++) {
        kimlik[i] = olustur("isbirlikci", isbirlikci, const_cast<uint64_t*>(&sayac[i]));
        if (!kimlik[i]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    }
    bitmelerini_bekle(kimlik, ISBIRLIKCI);
    for (int i = 0; i < ISBIRLIKCI; i++)
        if (sayac[i] != ISBIRLIKCI_TUR) cokme::panik("gorev oz sinama: isbirlikci gorev isini bitirmedi");
    const uint64_t isbirlikci_gecis = cz().gecisler - once;

    // 2. İnatçı görevler hiç vazgeçmez. Ana görev 100 ms bekler; önleme
    //    çalışmıyorsa ana bir daha hiç çalışmaz ve açılış burada asılı kalır.
    volatile uint64_t inat[2] = {};
    inatci_dur = false;
    once = cz().gecisler;
    for (int i = 0; i < 2; i++) {
        kimlik[i] = olustur("inatci", inatci, const_cast<uint64_t*>(&inat[i]));
        if (!kimlik[i]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    }
    zaman::bekle_ms(100);
    const uint64_t a = inat[0], b = inat[1];
    const uint64_t onleme_gecis = cz().gecisler - once;
    inatci_dur = true;
    bitmelerini_bekle(kimlik, 2);
    if (!a || !b) cokme::panik("gorev oz sinama: inatci gorevlerden biri hic calismadi");

    // 3. Uyuyan görevler: ana da 5 ms'lik uykularla bekler, yani çoğu an
    //    herkes uyur ve işlemci hlt'te boşta kalmalı. Uyku yerine sürekli
    //    vazgeçilseydi bu 100 ms'de binlerce geçiş olurdu.
    Uykucu uyku[2];
    once = cz().gecisler;
    const uint64_t bosta_once = cz().bosta_sayisi;
    for (int i = 0; i < 2; i++) {
        kimlik[i] = olustur("uykucu", uykucu, &uyku[i]);
        if (!kimlik[i]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    }
    while (biri_yasiyor(kimlik, 2)) zaman::bekle_ms(5);
    const uint64_t uyku_gecis = cz().gecisler - once;
    const uint64_t bosta_kez = cz().bosta_sayisi - bosta_once;
    for (int i = 0; i < 2; i++)
        if (uyku[i].uyanis != UYKU_TUR) cokme::panik("gorev oz sinama: uyuyan gorev isini bitirmedi");
    if (!bosta_kez) cokme::panik("gorev oz sinama: herkes uyurken islemci bosta beklemedi");
    uint64_t en_gec = uyku[0].en_gec_tsc > uyku[1].en_gec_tsc ? uyku[0].en_gec_tsc : uyku[1].en_gec_tsc;
    en_gec = en_gec * 1000000 / zaman::tsc_hz();     // mikrosaniye

    // 3b. Aynı uyku, yanında hiç vazgeçmeyen bir görevle: uyanan görev
    //     Uyanan çalışanı kesmediği için (onle_mi) en çok bir dilim kadar.
    //     3 ms: dilimin (10 ms) katı olursa uyanış dilim sonuna denk gelir ve
    //     gecikme görünmez. Ana da seyrek (20 ms) uyanır ki ölçüme karışmasın.
    Uykucu mesgul_uyku;
    mesgul_uyku.ms = 3;
    volatile uint64_t inat_uyku = 0;
    inatci_dur = false;
    kimlik[0] = olustur("uykucu", uykucu, &mesgul_uyku);
    kimlik[1] = olustur("inatci", inatci, const_cast<uint64_t*>(&inat_uyku));
    if (!kimlik[0] || !kimlik[1]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    while (yasiyor_mu(kimlik[0])) zaman::bekle_ms(20);
    inatci_dur = true;
    bitmelerini_bekle(kimlik, 2);
    if (mesgul_uyku.uyanis != UYKU_TUR) cokme::panik("gorev oz sinama: uyuyan gorev isini bitirmedi");
    const uint64_t mesgul_en_gec = mesgul_uyku.en_gec_tsc * 1000000 / zaman::tsc_hz();

    // 4. Biten her görevin yığını geri dönmüş olmalı.
    if (yigin::verilen() != yigin_once) cokme::panik("gorev oz sinama: biten gorevlerin yiginlari geri donmedi");

    seri::yaz("gorev oz sinama: ");
    seri::yaz_sayi(ISBIRLIKCI);
    seri::yaz(" isbirlikci gorev ");
    seri::yaz_sayi(ISBIRLIKCI * ISBIRLIKCI_TUR);
    seri::yaz(" kez vazgecti (");
    seri::yaz_sayi(isbirlikci_gecis);
    seri::yaz(" gecis); 2 inatci gorev 100 ms'de ");
    seri::yaz_sayi(a);
    seri::yaz(" ve ");
    seri::yaz_sayi(b);
    seri::yaz(" tur dondu (");
    seri::yaz_sayi(onleme_gecis);
    seri::yaz(" gecis, onleme calisiyor); 2 uykucu ");
    seri::yaz_sayi(UYKU_TUR);
    seri::yaz(" x ");
    seri::yaz_sayi(UYKU_MS);
    seri::yaz(" ms uyudu (");
    seri::yaz_sayi(uyku_gecis);
    seri::yaz(" gecis, ");
    seri::yaz_sayi(bosta_kez);
    seri::yaz(" kez bosta, en gec uyanis +");
    seri::yaz_sayi(en_gec);
    seri::yaz(" us; inatci yanindayken +");
    seri::yaz_sayi(mesgul_en_gec);
    seri::yaz(" us); yiginlar geri dondu.\n");
}

// Görev işlevi döndüğünde gorev_baslangic buraya gelir (baglam.S). C
// bağlantılı ama gorev ad alanında: halkaya ve simdiki_()'ye erişebilsin.
extern "C" [[noreturn]] void gorev_bitti()
{
    __asm__ volatile("cli" ::: "memory");
    Cizelge& c = cz();
    c.kilit.al();
    simdiki_()->durum = Durum::BITTI;
    gec(c);
    cokme::panik("gorev: biten bir goreve geri donuldu");
}

} // namespace gorev
