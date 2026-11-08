#include "zaman.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/kesme.hpp"
#include "arch/x86_64/yerel.hpp"
#include "kripto/rastgele.hpp"
#include "cokme.hpp"
#include "gorev.hpp"
#include "surucu/pit.hpp"
#include "surucu/seri.hpp"

namespace zaman {

namespace {

constexpr uint32_t OLCUM_US = 50000;
volatile uint64_t tikler = 0;
uint64_t sayac_hz = 0;
uint64_t tsc_frekansi = 0;
uint64_t tsc_khz = 0;
uint64_t tsc_acilis = 0;
using cpu::kesmeler_acik;
using cpu::tsc;

#if defined(RAIDEN_TEST_KESMEPANIK)
volatile uint64_t panik_tiki = 0;
#endif

void zamanlayici_kesmesi(kesme::Cerceve&)
{
    yerel::Veri& v = yerel::bu();
    v.tik = v.tik + 1;
    if (v.sira == 0) {
        tikler = tikler + 1;
        rastgele::olay(tsc());
#if defined(RAIDEN_TEST_KESMEPANIK)
        if (panik_tiki && tikler == panik_tiki) cokme::panik("zamanlayici kesmesinde kasitli panik");
#endif
    }
    apic::eoi();
    gorev::tik();
}
void mhz_yaz(uint64_t hz)
{
    seri::yaz_sayi(hz / 1000000);
    seri::yaz(".");
    seri::yaz_sayi(hz / 100000 % 10);
    seri::yaz(" MHz");
}

}

void kur()
{
    pit::geri_say(OLCUM_US);
    apic::sayac_tek_atis(0xFFFFFFFF);
    const uint64_t tsc_bas = tsc();
    while (!pit::bitti()) __asm__ volatile("pause");
    const uint32_t kalan = apic::sayac_oku();
    const uint64_t tsc_son = tsc();
    if (kalan == 0) cokme::panik("zaman: APIC sayaci olcum bitmeden sifira indi");
    sayac_hz = (0xFFFFFFFFULL - kalan) * 1000000 / OLCUM_US;
    tsc_frekansi = (tsc_son - tsc_bas) * 1000000 / OLCUM_US;
    if (sayac_hz < HZ * 100) cokme::panik("zaman: APIC sayaci olculemedi");
    tsc_khz = tsc_frekansi / 1000;
    if (tsc_khz == 0) cokme::panik("zaman: TSC olculemedi");
    tsc_acilis = tsc_son;
    kesme::isleyici_kaydet(kesme::VEKTOR_ZAMANLAYICI, zamanlayici_kesmesi);
    apic::periyodik_baslat(kesme::VEKTOR_ZAMANLAYICI, static_cast<uint32_t>(sayac_hz / HZ));
    seri::yaz("Zamanlayici: APIC sayaci ");
    mhz_yaz(sayac_hz);
    seri::yaz(" (bolen 16), TSC ");
    mhz_yaz(tsc_frekansi);
    seri::yaz("; ");
    seri::yaz_sayi(HZ);
    seri::yaz(" Hz periyodik tik (PIT ile olculdu)\n");
}
void ap_kur() { apic::periyodik_baslat(kesme::VEKTOR_ZAMANLAYICI, static_cast<uint32_t>(sayac_hz / HZ)); }

#if defined(RAIDEN_TEST_KESMEPANIK)
void kesmede_panik_kur() { panik_tiki = tikler + 50; }
#endif

uint64_t tik() { return tikler; }
uint64_t tsc_hz() { return tsc_frekansi; }
uint64_t ms() { return (tsc() - tsc_acilis) / tsc_khz; }
void bekle_ms(uint64_t sure)
{
    if (!kesmeler_acik()) cokme::panik("zaman: bekle_ms kesmeler kapaliyken cagrildi");
    const uint64_t hedef = tsc() + sure * tsc_khz;
    while (tsc() < hedef)
        if (!gorev::uyu(hedef)) __asm__ volatile("hlt");
}
void oz_sinama()
{
    if (!kesmeler_acik()) cokme::panik("zaman oz sinama: kesmeler kapali");
    const uint64_t once = tikler;
    pit::geri_say(OLCUM_US);
    while (!pit::bitti()) __asm__ volatile("pause");
    const uint64_t gelen = tikler - once;
    const uint64_t beklenen = static_cast<uint64_t>(OLCUM_US) * HZ / 1000000;
    for (int tur = 0; tur < 10 && tikler == once; tur++) {
        pit::geri_say(OLCUM_US);
        while (!pit::bitti() && tikler == once) __asm__ volatile("pause");
    }
    if (tikler == once) cokme::panik("zaman oz sinama: 500 ms boyunca hic tik gelmedi");
    pit::geri_say(OLCUM_US);
    bekle_ms(20);
    const bool erken_bitti = pit::bitti();
    bekle_ms(40);
    const bool sonra_bitti = pit::bitti();
    seri::yaz("Zamanlayici sinamasi: PIT'in 50 ms'sinde ");
    seri::yaz_sayi(gelen);
    seri::yaz(" tik geldi (ideal ");
    seri::yaz_sayi(beklenen);
    seri::yaz("); bekle_ms PIT ile ");
    seri::yaz(!erken_bitti && sonra_bitti ? "tutarli" : "TUTARSIZ");
    seri::yaz("; acilistan beri ");
    seri::yaz_sayi(ms());
    seri::yaz(" ms\n");
    if (gelen < beklenen / 2)
        seri::yaz("  UYARI: tiklerin yarisindan azi geldi; ev sahibi yavas olabilir, sure TSC'den olculdugu icin dogruluk etkilenmez.\n");
    if (gelen > beklenen * 13 / 10)
        cokme::panik("zaman oz sinama: PIT'e gore fazla tik geldi (kalibrasyon hatali)");
    if (erken_bitti || !sonra_bitti)
        cokme::panik("zaman oz sinama: bekle_ms suresi PIT ile uyusmuyor");
}

}
