#include "tlb.hpp"
#include "apic.hpp"
#include "cpu.hpp"
#include "kesme.hpp"
#include "kilit.hpp"
#include "yerel.hpp"
#include "../../cokme.hpp"
#include "../../surucu/seri.hpp"
#include "../../zaman.hpp"

namespace tlb {

namespace {

bool kurulu = false;
uint64_t vuruslar = 0;
kilit::Kilit vurus_kilidi{"tlb"};      // aynı anda tek vuran: posta kutusu tek adreslik

void tlb_kesmesi(kesme::Cerceve&)
{
    bekleyeni_isle();
    apic::eoi();
}

} // namespace

void kur()
{
    kesme::isleyici_kaydet(kesme::VEKTOR_TLB, tlb_kesmesi);
    kurulu = true;
}

void bekleyeni_isle()
{
    yerel::Veri& v = yerel::bu();
    if (!__atomic_load_n(&v.tlb_var, __ATOMIC_ACQUIRE)) return;
    cpu::invlpg(v.tlb_adres);
    __atomic_store_n(&v.tlb_var, 0, __ATOMIC_RELEASE);
}

void vur(uint64_t sanal)
{
    if (!kurulu) return;
    const uint32_t ben = yerel::bu().sira;
    int hedef = 0;
    for (uint32_t i = 0; i < yerel::AZAMI; i++)
        if (i != ben && __atomic_load_n(&yerel::al(i).ayakta, __ATOMIC_ACQUIRE)) hedef++;
    if (!hedef) return;

    kilit::KilitliBolge bolge(vurus_kilidi);
    for (uint32_t i = 0; i < yerel::AZAMI; i++) {
        yerel::Veri& v = yerel::al(i);
        if (i == ben || !__atomic_load_n(&v.ayakta, __ATOMIC_ACQUIRE)) continue;
        v.tlb_adres = sanal;
        __atomic_store_n(&v.tlb_var, 1, __ATOMIC_RELEASE);
    }
    apic::ipi_digerlerine(kesme::VEKTOR_TLB);
    // Yanıt gelmezse sessizce donmak yerine kimin yanıtlamadığını söyle: kesmesi
    // kapalı, kilit beklemeyen bir döngüde takılmış bir çekirdek (ya da posta
    // kutusuna bakmayan bir kilit) böyle görünür.
    const uint64_t son = cpu::tsc() + zaman::tsc_hz();
    for (uint32_t i = 0; i < yerel::AZAMI; i++) {
        yerel::Veri& v = yerel::al(i);
        if (i == ben) continue;
        while (__atomic_load_n(&v.tlb_var, __ATOMIC_ACQUIRE)) {
            // Beklenen çekirdek çöktüyse hiç yanıtlamaz: dökümü ikinci bir
            // panikle bölme, dur (kesmeler kapalı: durdurma IPI'si gelmez).
            kilit::cokuyorsa_dur();
            if (cpu::tsc() > son) {
                seri::yaz("tlb: cekirdek ");
                seri::yaz_sayi(i);
                seri::yaz(" 1 s icinde vurusu yanitlamadi\n");
                cokme::panik("tlb: vurus yanitsiz kaldi");
            }
            __asm__ volatile("pause");
        }
    }
    vuruslar++;
}

uint64_t vurus_sayisi() { return vuruslar; }

} // namespace tlb
