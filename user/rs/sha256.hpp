// Betikler için SHA-256: özet on altılık metin olarak döner.
#pragma once

#include <string>

#include "../rt/sha256_ham.hpp"

class Sha256 : public Sha256Ham {
public:
    // Nesne bundan sonra kullanılmaz.
    std::string onaltilik()
    {
        unsigned char ozet[32];
        bitir(ozet);
        std::string s;
        for (const unsigned char b : ozet) {
            s += "0123456789abcdef"[b >> 4];
            s += "0123456789abcdef"[b & 15];
        }
        return s;
    }
};
