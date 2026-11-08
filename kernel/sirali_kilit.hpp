#pragma once
#include <stdint.h>
#include "arch/x86_64/kilit.hpp"

namespace kilit {

class Sirali {
public:
    explicit constexpr Sirali(const char* ad) : kilit_(ad) {}
    Sirali(const Sirali&) = delete;
    Sirali& operator=(const Sirali&) = delete;
    void al();
    void birak();
    uint32_t bekleyen();
private:
    struct Dugum {
        uint64_t kimlik;
        Dugum* sonraki;
        bool verildi;
    };
    Kilit kilit_;
    bool tutuluyor_ = false;
    Dugum* bas_ = nullptr;
    Dugum* son_ = nullptr;
    uint32_t bekleyen_ = 0;
};
class SiraliBolge {
public:
    explicit SiraliBolge(Sirali& k) : k_(k) { k_.al(); }
    ~SiraliBolge() { k_.birak(); }
    SiraliBolge(const SiraliBolge&) = delete;
    SiraliBolge& operator=(const SiraliBolge&) = delete;
private:
    Sirali& k_;
};
void sirali_oz_sinama();

}
