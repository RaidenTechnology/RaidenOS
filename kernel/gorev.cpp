#include "gorev.hpp"
#include "arch/x86_64/cpu.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

extern "C" void baglam_degistir(uint64_t* eski_rsp, uint64_t yeni_rsp);   // baglam.S
extern "C" char gorev_baslangic[];                                        // baglam.S

namespace gorev {

namespace {

enum class Durum : uint8_t { HAZIR, CALISIYOR, BITTI };

struct Gorev {
    uint64_t rsp = 0;               // görev çalışmıyorken kaydedilmiş yığın tepesi
    yigin::Yigin yigin{0, 0};       // "ana"da boş: açılış yığınını kullanır
    uint64_t kimlik = 0;
    const char* ad = "";
    Durum durum = Durum::HAZIR;
    Gorev* sonraki = nullptr;       // halkada sıradaki; bitince ölüler listesinde
    uint64_t dilim_basi = 0;        // şu anki diliminin başladığı TSC
};

Gorev ana;
Gorev* simdiki = nullptr;           // kur()'a kadar nullptr: vazgec/tik bir şey yapmaz
Gorev* olular = nullptr;            // bitmiş ama yığını henüz geri verilmemiş görevler
uint64_t son_kimlik = 0;
uint64_t gecisler = 0;
uint64_t dilim_tsc = 0;

// Neden 10 ms: QEMU tiklerin ~%65'ini teslim ediyor (~1,5 ms'de bir), 1 ms'lik
// dilim bu gürültüde kaybolurdu; 10 ms ~7 tik demek, tik kaybına dayanıklı.
// Geçiş başına maliyet ihmal edilebilir (iki boyacıyla ~140 geçiş/s).
constexpr uint64_t DILIM_MS = 10;

// Zamanlayıcı kesmesinde: çalışan görev g kesilip sıra başkasına verilsin mi?
// simdi: TSC. Sıradaki hazır görev yoksa gec() zaten hiçbir şey yapmaz.
//
// Herkese aynı dilim; ana görev dahil, ayrıcalık yok: sonsuz döngüye giren
// bir görev (ana bile olsa) sistemi kilitleyememeli. Öncelik gerekince
// dilim görev başına olur, karar yine burada verilir.
bool onle_mi(const Gorev& g, uint64_t simdi)
{
    return simdi - g.dilim_basi >= dilim_tsc;
}

// Yeni görev çalışanın hemen arkasına girer: ilk sıra ona gelir.
void halkaya_ekle(Gorev* g)
{
    g->sonraki = simdiki->sonraki;
    simdiki->sonraki = g;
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

// Sıradaki hazır göreve geç. Kesmeler kapalı çağrılır. Geçildiyse true;
// çağıran görev buraya ancak sırası yeniden geldiğinde döner.
bool gec()
{
    Gorev* eski = simdiki;
    Gorev* yeni = nullptr;
    for (Gorev* g = eski->sonraki; g != eski; g = g->sonraki)
        if (g->durum == Durum::HAZIR) {
            yeni = g;
            break;
        }
    if (!yeni) {
        if (eski->durum == Durum::BITTI) cokme::panik("gorev: calisacak gorev kalmadi");
        eski->dilim_basi = cpu::tsc();      // yalnız: yeni bir dilim
        return false;
    }

    if (eski->durum == Durum::BITTI) {
        halkadan_cikar(eski);
        eski->sonraki = olular;
        olular = eski;
    } else {
        eski->durum = Durum::HAZIR;
    }
    yeni->durum = Durum::CALISIYOR;
    yeni->dilim_basi = cpu::tsc();
    simdiki = yeni;
    gecisler++;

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
    ana.durum = Durum::CALISIYOR;
    ana.sonraki = &ana;
    ana.dilim_basi = cpu::tsc();
    simdiki = &ana;

    seri::yaz("Gorevler: zamanlayici acik, ");
    seri::yaz_sayi(DILIM_MS);
    seri::yaz(" ms dilim, sira donusumlu (round-robin), yiginlar ");
    seri::yaz_sayi(yigin::VARSAYILAN / 1024);
    seri::yaz(" KB\n");
}

uint64_t olustur(const char* ad, Islev islev, void* arg)
{
    if (!simdiki) cokme::panik("gorev: kur()'dan once olustur() cagrildi");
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

    cpu::KesmesizBolge bolge;
    g->kimlik = ++son_kimlik;
    g->durum = Durum::HAZIR;
    halkaya_ekle(g);
    return g->kimlik;
}

bool vazgec()
{
    if (!simdiki) return false;
    cpu::KesmesizBolge bolge;
    return gec();
}

void tik()
{
    if (simdiki && onle_mi(*simdiki, cpu::tsc())) gec();
}

bool yasiyor_mu(uint64_t kimlik)
{
    if (!simdiki) return false;
    cpu::KesmesizBolge bolge;
    Gorev* g = simdiki;
    do {
        if (g->kimlik == kimlik && g->durum != Durum::BITTI) return true;
        g = g->sonraki;
    } while (g != simdiki);
    return false;
}

const char* simdiki_ad() { return simdiki ? simdiki->ad : nullptr; }
uint64_t simdiki_kimlik() { return simdiki ? simdiki->kimlik : 0; }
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

void bitmelerini_bekle(const uint64_t* kimlik, int adet)
{
    for (;;) {
        bool biri_yasiyor = false;
        for (int i = 0; i < adet; i++)
            if (yasiyor_mu(kimlik[i])) biri_yasiyor = true;
        if (!biri_yasiyor) return;
        vazgec();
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

    // 3. Biten her görevin yığını geri dönmüş olmalı.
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
    seri::yaz(" gecis, onleme calisiyor); yiginlar geri dondu.\n");
}

// Görev işlevi döndüğünde gorev_baslangic buraya gelir (baglam.S). C
// bağlantılı ama gorev ad alanında: halkaya ve simdiki'ye erişebilsin.
extern "C" [[noreturn]] void gorev_bitti()
{
    __asm__ volatile("cli" ::: "memory");
    simdiki->durum = Durum::BITTI;
    gec();
    cokme::panik("gorev: biten bir goreve geri donuldu");
}

} // namespace gorev
