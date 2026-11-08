#include "sirali_kilit.hpp"
#include "arch/x86_64/cpu.hpp"
#include "cokme.hpp"
#include "gorev.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

namespace kilit {

void Sirali::al()
{
    Dugum d{gorev::simdiki_kimlik(), nullptr, false};
    {
        KilitliBolge bolge(kilit_);
        if (!tutuluyor_) {
            tutuluyor_ = true;
            return;
        }
        if (son_) son_->sonraki = &d;
        else bas_ = &d;
        son_ = &d;
        bekleyen_++;
    }
    for (;;) {
        cpu::KesmesizBolge bolge;
        if (__atomic_load_n(&d.verildi, __ATOMIC_ACQUIRE)) return;
        gorev::uyu(cpu::tsc() + zaman::tsc_hz() / 100);
    }
}
void Sirali::birak()
{
    uint64_t kimlik;
    {
        KilitliBolge bolge(kilit_);
        Dugum* const d = bas_;
        if (!d) {
            tutuluyor_ = false;
            return;
        }
        bas_ = d->sonraki;
        if (!bas_) son_ = nullptr;
        bekleyen_--;
        kimlik = d->kimlik;
        __atomic_store_n(&d->verildi, true, __ATOMIC_RELEASE);
    }
    gorev::durt_oncelikli(kimlik);
}
uint32_t Sirali::bekleyen()
{
    KilitliBolge bolge(kilit_);
    return bekleyen_;
}

namespace {

constexpr uint32_t ISCI = 3;
constexpr uint64_t SINIR_MS = 5000;
Sirali sinama{"sirali sinama"};
volatile uint32_t geldi[ISCI];
volatile uint32_t gelen;
void isci(void* arg)
{
    SiraliBolge bolge(sinama);
    geldi[gelen] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(arg));
    gelen = gelen + 1;
}
template <typename F>
void bekle(F kosul, const char* neden)
{
    const uint64_t son = zaman::ms() + SINIR_MS;
    while (!kosul()) {
        if (zaman::ms() >= son) cokme::panik(neden);
        gorev::vazgec();
    }
}

}

void sirali_oz_sinama()
{
    for (uint32_t tur = 0; tur < 2; tur++) {
        uint64_t kimlik[ISCI];
        gelen = 0;
        sinama.al();
        for (uint32_t i = 0; i < ISCI; i++) {
            kimlik[i] = gorev::olustur("sirali", isci, reinterpret_cast<void*>(static_cast<uintptr_t>(i + 1)));
            if (!kimlik[i]) cokme::panik("sirali kilit: gorev olusturulamadi");
            bekle([i] { return sinama.bekleyen() == i + 1; }, "sirali kilit: bekleyen kuyruga girmedi");
        }
        if (gelen) cokme::panik("sirali kilit: kilit tutulurken giren oldu");
        sinama.birak();
        bekle([] { return gelen == ISCI; }, "sirali kilit: devir tamamlanmadi");
        for (uint32_t i = 0; i < ISCI; i++)
            if (geldi[i] != i + 1) cokme::panik("sirali kilit: sira bozuldu");
        bekle([&kimlik] { return !gorev::yasiyor_mu(kimlik[0]) && !gorev::yasiyor_mu(kimlik[1]) && !gorev::yasiyor_mu(kimlik[2]); }, "sirali kilit: gorevler bitmedi");
    }
    sinama.al();
    if (sinama.bekleyen()) cokme::panik("sirali kilit: kuyruk bosalmadi");
    sinama.birak();
    seri::yaz("sirali kilit oz sinama: 2 turda 3 gorev geldigi sirayla girdi\n");
}

}
