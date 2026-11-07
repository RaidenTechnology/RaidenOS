#include "yerel.hpp"
#include "cpu.hpp"

namespace yerel {

namespace {

constexpr uint32_t MSR_GS_TABANI          = 0xC0000101;
constexpr uint32_t MSR_CEKIRDEK_GS_TABANI = 0xC0000102;    // swapgs'in öteki yuvası

Veri veriler[AZAMI];

} // namespace

void kur(uint32_t sira)
{
    Veri& v = veriler[sira];
    v.oz = &v;
    v.sira = sira;
    cpu::msr_yaz(MSR_GS_TABANI, reinterpret_cast<uint64_t>(&v));
    cpu::msr_yaz(MSR_CEKIRDEK_GS_TABANI, 0);
}

Veri& al(uint32_t sira) { return veriler[sira]; }

uint64_t gs_tabani() { return cpu::msr_oku(MSR_GS_TABANI); }

namespace {

bool blok_mu(uint64_t adres)
{
    for (int i = 0; i < AZAMI; i++)
        if (adres == reinterpret_cast<uint64_t>(&veriler[i])) return veriler[i].oz == &veriler[i];
    return false;
}

} // namespace

bool onar()
{
    if (blok_mu(cpu::msr_oku(MSR_GS_TABANI))) return false;
    if (blok_mu(cpu::msr_oku(MSR_CEKIRDEK_GS_TABANI))) {
        __asm__ volatile("swapgs" ::: "memory");
        return true;
    }
    kur(0);
    return true;
}

} // namespace yerel
