#pragma once
#include <stdint.h>
#include "cpu.hpp"
#include "yerel.hpp"

namespace tlb { void bekleyeni_isle(); }

namespace kilit {

bool cokme_suruyor();
void cokuyorsa_dur();
[[noreturn]] void ayni_cekirdek(const char* ad);

class Kilit {
public:
    explicit constexpr Kilit(const char* ad) : ad_(ad) {}
    Kilit(const Kilit&) = delete;
    Kilit& operator=(const Kilit&) = delete;
    bool al()
    {
        const uint32_t ben = yerel::bu().sira + 1;
        if (__atomic_load_n(&sahip_, __ATOMIC_RELAXED) == ben) {
            if (cokme_suruyor()) return false;
            ayni_cekirdek(ad_);
        }
        if (cokme_suruyor()) {
            for (uint32_t i = 0; i < 10000000 && tutuluyor(); i++) __asm__ volatile("pause");
            return false;
        }
        for (;;) {
            if (!__atomic_exchange_n(&tutulu_, 1, __ATOMIC_ACQUIRE)) break;
            while (__atomic_load_n(&tutulu_, __ATOMIC_RELAXED)) {
                tlb::bekleyeni_isle();
                cokuyorsa_dur();
                __asm__ volatile("pause");
            }
        }
        __atomic_store_n(&sahip_, ben, __ATOMIC_RELAXED);
        return true;
    }
    void birak()
    {
        __atomic_store_n(&sahip_, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&tutulu_, 0, __ATOMIC_RELEASE);
    }
    bool tutuluyor() const { return __atomic_load_n(&tutulu_, __ATOMIC_ACQUIRE); }
private:
    const char* ad_;
    uint32_t tutulu_ = 0;
    uint32_t sahip_ = 0;
};
class KilitliBolge {
public:
    explicit KilitliBolge(Kilit& k) : k_(k), alindi_(k.al()) {}
    ~KilitliBolge() { if (alindi_) k_.birak(); }
    KilitliBolge(const KilitliBolge&) = delete;
    KilitliBolge& operator=(const KilitliBolge&) = delete;
private:
    cpu::KesmesizBolge bolge_;
    Kilit& k_;
    bool alindi_;
};

}
