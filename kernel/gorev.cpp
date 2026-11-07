#include "gorev.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/gdt.hpp"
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
    yigin::Yigin yigin{0, 0};       // "ana"da boş: açılış yığınını kullanır
    uint64_t kimlik = 0;
    const char* ad = "";
    Durum durum = Durum::HAZIR;
    Gorev* sonraki = nullptr;       // halkada sıradaki; bitince ölüler listesinde
    uint64_t dilim_basi = 0;        // şu anki diliminin başladığı TSC
    uint64_t uyanma = 0;            // UYUYOR iken: bu TSC'ye gelince HAZIR olur
    uint64_t kok = 0;               // adres alanı (PML4); çekirdek görevlerinde ortak olan
    void* fpu = nullptr;            // FPU kullanıyorsa kayıt alanı (fpu_kur)
};

Gorev ana;
// Bu çekirdekte çalışan görev (yerel::Veri). kur()'a kadar nullptr: vazgec/tik
// bir şey yapmaz.
Gorev*& simdiki_() { return reinterpret_cast<Gorev*&>(yerel::bu().simdiki); }
Gorev* olular = nullptr;            // bitmiş ama yığını henüz geri verilmemiş görevler
uint64_t son_kimlik = 0;
uint64_t gecisler = 0;
uint64_t dilim_tsc = 0;
bool bosta = false;                 // gec() kimse hazır değilken hlt'te bekliyor
uint64_t bosta_sayisi = 0;          // açılıştan beri kaç kez hlt'te beklendi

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
// başkalarının dilimini bölemesin. Bedeli, meşgul bir sistemde uykunun bir
// dilim (10 ms) kadar uzayabilmesi; asıl çare uyananı boştaki başka bir
// çekirdekte çalıştırmak (SMP, README'deki yol haritası).
bool onle_mi(const Gorev& g, uint64_t simdi)
{
    return simdi - g.dilim_basi >= dilim_tsc;
}

// Vakti gelen uyuyanları HAZIR yap.
void uyandir(uint64_t simdi)
{
    Gorev* g = simdiki_();
    do {
        if (g->durum == Durum::UYUYOR && simdi >= g->uyanma) g->durum = Durum::HAZIR;
        g = g->sonraki;
    } while (g != simdiki_());
}

// Yeni görev çalışanın hemen arkasına girer: ilk sıra ona gelir.
void halkaya_ekle(Gorev* g)
{
    g->sonraki = simdiki_()->sonraki;
    simdiki_()->sonraki = g;
}

void halkadan_cikar(Gorev* g)
{
    Gorev* o = g;
    while (o->sonraki != g) o = o->sonraki;
    o->sonraki = g->sonraki;
}

// Bitmiş görevlerin yığınlarını geri ver. Bir görev kendi yığınını
// bırakamaz (üstünde duruyor); onu bir sonraki geçişte başkası gömer.
void olulari_gom()
{
    while (olular) {
        Gorev* o = olular;
        olular = o->sonraki;
        yigin::birak(o->yigin);
        delete o;
    }
}

Gorev* siradaki_hazir(Gorev* eski)
{
    for (Gorev* g = eski->sonraki; g != eski; g = g->sonraki)
        if (g->durum == Durum::HAZIR) return g;
    return nullptr;
}

// Sıradaki hazır göreve geç. Kesmeler kapalı çağrılır. Geçildiyse true;
// çağıran görev buraya ancak sırası yeniden geldiğinde döner.
//
// Çağıran uyuyorsa ya da bittiyse ve kimse hazır değilse, biri uyanana dek
// burada, çağıranın yığınında hlt ile beklenir (ayrı bir boşta görevi yok).
bool gec()
{
    Gorev* eski = simdiki_();
    Gorev* yeni = siradaki_hazir(eski);
    while (!yeni) {
        if (eski->durum == Durum::CALISIYOR || eski->durum == Durum::HAZIR) {
            // Yalnız ya da kendi uykusundan uyandı: devam, yeni bir dilimle.
            eski->durum = Durum::CALISIYOR;
            eski->dilim_basi = cpu::tsc();
            return false;
        }
        if (eski->durum == Durum::BITTI && eski->sonraki == eski)
            cokme::panik("gorev: calisacak gorev kalmadi");
        // sti'nin gölgesi: kesme ancak hlt başladıktan sonra gelebilir, uyandırma
        // kaçmaz. bosta iken tik() yalnızca uyandırır, gec()'e yeniden girmez.
        bosta = true;
        bosta_sayisi++;
        __asm__ volatile("sti; hlt; cli" ::: "memory");
        bosta = false;
        yeni = siradaki_hazir(eski);
    }

    if (eski->durum == Durum::BITTI) {
        halkadan_cikar(eski);
        eski->sonraki = olular;
        olular = eski;
    } else if (eski->durum == Durum::CALISIYOR) {
        eski->durum = Durum::HAZIR;
    }
    yeni->durum = Durum::CALISIYOR;
    yeni->dilim_basi = cpu::tsc();
    simdiki_() = yeni;
    gecisler++;

    // Ana görev halka 3'e hiç inmez; açılış yığınının üstü burada lazım değil.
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
    olulari_gom();
    return true;
}

} // namespace

void kur()
{
    if (!zaman::tsc_hz()) cokme::panik("gorev: zaman::kur() once cagrilmali");
    dilim_tsc = zaman::tsc_hz() / 1000 * DILIM_MS;

    cpu::KesmesizBolge bolge;
    ana.kimlik = ++son_kimlik;
    ana.ad = "ana";
    ana.kok = vmm::cekirdek_koku();
    ana.durum = Durum::CALISIYOR;
    ana.sonraki = &ana;
    ana.dilim_basi = cpu::tsc();
    simdiki_() = &ana;

    seri::yaz("Gorevler: zamanlayici acik, ");
    seri::yaz_sayi(DILIM_MS);
    seri::yaz(" ms dilim, sira donusumlu (round-robin), yiginlar ");
    seri::yaz_sayi(yigin::VARSAYILAN / 1024);
    seri::yaz(" KB\n");
}

uint64_t olustur(const char* ad, Islev islev, void* arg)
{
    if (!simdiki_()) cokme::panik("gorev: kur()'dan once olustur() cagrildi");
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

    cpu::KesmesizBolge bolge;
    g->kimlik = ++son_kimlik;
    g->durum = Durum::HAZIR;
    halkaya_ekle(g);
    return g->kimlik;
}

bool vazgec()
{
    if (!simdiki_()) return false;
    cpu::KesmesizBolge bolge;
    return gec();
}

bool uyu(uint64_t uyanma_tsc)
{
    if (!simdiki_()) return false;
    cpu::KesmesizBolge bolge;
    simdiki_()->uyanma = uyanma_tsc;
    simdiki_()->durum = Durum::UYUYOR;
    gec();
    return true;
}

void durt(uint64_t kimlik)
{
    if (!simdiki_()) return;
    cpu::KesmesizBolge bolge;
    Gorev* g = simdiki_();
    do {
        if (g->kimlik == kimlik && g->durum == Durum::UYUYOR) g->durum = Durum::HAZIR;
        g = g->sonraki;
    } while (g != simdiki_());
}

void tik()
{
    if (!simdiki_()) return;
    const uint64_t simdi = cpu::tsc();
    uyandir(simdi);
    if (!bosta && onle_mi(*simdiki_(), simdi)) gec();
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
    cpu::KesmesizBolge bolge;
    Gorev* g = simdiki_();
    do {
        if (g->kimlik == kimlik && g->durum != Durum::BITTI) return true;
        g = g->sonraki;
    } while (g != simdiki_());
    return false;
}

const char* simdiki_ad() { return simdiki_() ? simdiki_()->ad : nullptr; }
uint64_t simdiki_kimlik() { return simdiki_() ? simdiki_()->kimlik : 0; }
uint64_t gecis_sayisi() { return gecisler; }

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
    uint64_t once = gecisler;
    for (int i = 0; i < ISBIRLIKCI; i++) {
        kimlik[i] = olustur("isbirlikci", isbirlikci, const_cast<uint64_t*>(&sayac[i]));
        if (!kimlik[i]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    }
    bitmelerini_bekle(kimlik, ISBIRLIKCI);
    for (int i = 0; i < ISBIRLIKCI; i++)
        if (sayac[i] != ISBIRLIKCI_TUR) cokme::panik("gorev oz sinama: isbirlikci gorev isini bitirmedi");
    const uint64_t isbirlikci_gecis = gecisler - once;

    // 2. İnatçı görevler hiç vazgeçmez. Ana görev 100 ms bekler; önleme
    //    çalışmıyorsa ana bir daha hiç çalışmaz ve açılış burada asılı kalır.
    volatile uint64_t inat[2] = {};
    inatci_dur = false;
    once = gecisler;
    for (int i = 0; i < 2; i++) {
        kimlik[i] = olustur("inatci", inatci, const_cast<uint64_t*>(&inat[i]));
        if (!kimlik[i]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    }
    zaman::bekle_ms(100);
    const uint64_t a = inat[0], b = inat[1];
    const uint64_t onleme_gecis = gecisler - once;
    inatci_dur = true;
    bitmelerini_bekle(kimlik, 2);
    if (!a || !b) cokme::panik("gorev oz sinama: inatci gorevlerden biri hic calismadi");

    // 3. Uyuyan görevler: ana da 5 ms'lik uykularla bekler, yani çoğu an
    //    herkes uyur ve işlemci hlt'te boşta kalmalı. Uyku yerine sürekli
    //    vazgeçilseydi bu 100 ms'de binlerce geçiş olurdu.
    Uykucu uyku[2];
    once = gecisler;
    const uint64_t bosta_once = bosta_sayisi;
    for (int i = 0; i < 2; i++) {
        kimlik[i] = olustur("uykucu", uykucu, &uyku[i]);
        if (!kimlik[i]) cokme::panik("gorev oz sinama: gorev olusturulamadi");
    }
    while (biri_yasiyor(kimlik, 2)) zaman::bekle_ms(5);
    const uint64_t uyku_gecis = gecisler - once;
    const uint64_t bosta_kez = bosta_sayisi - bosta_once;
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
    simdiki_()->durum = Durum::BITTI;
    gec();
    cokme::panik("gorev: biten bir goreve geri donuldu");
}

} // namespace gorev
