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

extern "C" void baglam_degistir(uint64_t* eski_rsp, uint64_t yeni_rsp);
extern "C" char gorev_baslangic[];

namespace gorev {

namespace {

enum class Durum : uint8_t { HAZIR, CALISIYOR, UYUYOR, BITTI };
struct Gorev {
    uint64_t rsp = 0;
    yigin::Yigin yigin{0, 0};
    uint64_t kimlik = 0;
    const char* ad = "";
    Durum durum = Durum::HAZIR;
    uint32_t cekirdek = 0;
    Gorev* sonraki = nullptr;
    uint64_t dilim_basi = 0;
    uint64_t uyanma = 0;
    uint64_t kok = 0;
    void* fpu = nullptr;
};
struct Cizelge {
    kilit::Kilit kilit{"gorev halkasi"};
    Gorev kok;
    Gorev* olular = nullptr;
    bool kurulu = false;
    bool bosta = false;
    uint64_t bosta_sayisi = 0;
    uint64_t gecisler = 0;
};
Cizelge cizelgeler[yerel::AZAMI];
uint64_t son_kimlik = 0;
uint64_t dilim_tsc = 0;
Cizelge& cz() { return cizelgeler[yerel::bu().sira]; }
Gorev*& simdiki_() { return reinterpret_cast<Gorev*&>(yerel::bu().simdiki); }
Gorev* simdiki_bul(uint32_t sira) { return static_cast<Gorev*>(yerel::al(sira).simdiki); }
bool kurulu_mu(uint32_t sira)
{
    return sira < yerel::AZAMI && __atomic_load_n(&cizelgeler[sira].kurulu, __ATOMIC_ACQUIRE);
}
void durt_ipi(uint32_t sira)
{
    apic::ipi_gonder(static_cast<uint8_t>(yerel::al(sira).apic), kesme::VEKTOR_DURT);
}
void durt_kesmesi(kesme::Cerceve&) { apic::eoi(); }

constexpr uint64_t DILIM_MS = 10;
bool onle_mi(const Gorev& g, uint64_t simdi)
{
    return simdi - g.dilim_basi >= dilim_tsc;
}
void uyandir(uint64_t simdi)
{
    Gorev* g = simdiki_();
    do {
        if (g->durum == Durum::UYUYOR && simdi >= g->uyanma) g->durum = Durum::HAZIR;
        g = g->sonraki;
    } while (g != simdiki_());
}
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
bool gec(Cizelge& c)
{
    Gorev* eski = simdiki_();
    Gorev* yeni = siradaki_hazir(eski);
    while (!yeni) {
        if (eski->durum == Durum::CALISIYOR || eski->durum == Durum::HAZIR) {
            eski->durum = Durum::CALISIYOR;
            eski->dilim_basi = cpu::tsc();
            c.kilit.birak();
            return false;
        }
        if (eski->durum == Durum::BITTI && eski->sonraki == eski)
            cokme::panik("gorev: calisacak gorev kalmadi");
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
    if (yeni->yigin.ust) gdt::cekirdek_yigini_kur(yeni->yigin.ust);
    if (yeni->kok != eski->kok) cpu::cr3_yaz(yeni->kok);
    if (eski->fpu) cpu::fxsave(eski->fpu);
    if (yeni->fpu) {
        if (!eski->fpu) cpu::clts();
        cpu::fxrstor(yeni->fpu);
    } else if (eski->fpu) {
        cpu::cr0_yaz(cpu::cr0() | cpu::CR0_TS);
    }
    baglam_degistir(&eski->rsp, yeni->rsp);
    olulari_gom(c);
    return true;
}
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

}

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
    auto* y = reinterpret_cast<uint64_t*>(g->yigin.ust - 16) - 7;
    y[0] = 0;
    y[1] = 0;
    y[2] = reinterpret_cast<uint64_t>(islev);
    y[3] = reinterpret_cast<uint64_t>(arg);
    y[4] = 0;
    y[5] = 0;
    y[6] = reinterpret_cast<uint64_t>(gorev_baslangic);
    g->rsp = reinterpret_cast<uint64_t>(y);
    g->ad = ad;
    g->kok = vmm::cekirdek_koku();
    g->cekirdek = sira;
    g->kimlik = __atomic_add_fetch(&son_kimlik, 1, __ATOMIC_RELAXED);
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
                        durtulsun = c.bosta && i != ben;
                        Gorev* const calisan = simdiki_bul(i);
                        if (oncelikli && i == ben && g != calisan) {
                            halkadan_cikar(g);
                            halkaya_ekle(calisan, g);
                            calisan->dilim_basi = 0;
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

}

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
    uint64_t ms = UYKU_MS;
    volatile uint64_t uyanis = 0;
    volatile uint64_t en_gec_tsc = 0;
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

}

void oz_sinama()
{
    if (!cpu::kesmeler_acik()) cokme::panik("gorev oz sinama: kesmeler kapali");
    const uint64_t yigin_once = yigin::verilen();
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
    en_gec = en_gec * 1000000 / zaman::tsc_hz();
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
extern "C" [[noreturn]] void gorev_bitti()
{
    __asm__ volatile("cli" ::: "memory");
    Cizelge& c = cz();
    c.kilit.al();
    simdiki_()->durum = Durum::BITTI;
    gec(c);
    cokme::panik("gorev: biten bir goreve geri donuldu");
}

}
