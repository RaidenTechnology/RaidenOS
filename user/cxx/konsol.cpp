// std::cout, std::cin ve std::ifstream: sistem çağrılarının üstü.
#include <fstream>
#include <iostream>

#include "../rt/raiden.hpp"

namespace std {

__konsol_cikisi cout;
__konsol_cikisi cerr;
istream cin;

// baslangic.S ana() dönünce çağırır: satır sonu beklemeyen son çıktı kaybolmasın.
extern "C" void __raiden_cikis_kancasi()
{
    cout.flush();
    cerr.flush();
}

void __konsol_cikisi::__yaz(const char* s, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        // Çok baytlı harfin başı son boşluğa düşmesin: çekirdek çağrı başına tam dizi ister.
        if (n_ + 4 >= sizeof t_ && (static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) flush();
        t_[n_++] = s[i];
        if (s[i] == '\n') flush();
    }
}

void __konsol_cikisi::flush()
{
    if (n_) raiden::yaz(t_, n_);
    n_ = 0;
}

ifstream::ifstream(const filesystem::path& yol, ios_base::openmode)
{
    string tam = yol.string();
    if (tam.empty() || tam[0] != '/') tam = "/betik/" + tam;
    const long t = raiden::dosya_ac(tam.data(), tam.size(), raiden::KIP_OKU);
    if (t < 0) return;
    char parca[4096];
    long n;
    while ((n = raiden::dosya_oku(t, parca, sizeof parca)) > 0) v_.append(parca, static_cast<size_t>(n));
    raiden::dosya_kapat(t);
    if (n < 0) return;
    t_.b = v_.data();
    t_.n = v_.size();
    var_ = true;
}

// Çekirdek satır satır verir. Uzun satır parçalar halinde gelir, sonu '\n' olana dek eklenir.
istream& getline(istream& g, string& s)
{
    cout.flush();   // istem görünmeden okumaya geçme
    s.clear();
    char t[512];
    for (;;) {
        const long n = raiden::satir_oku(t, sizeof t);
        if (n <= 0) {
            if (s.empty()) g.__bitir();
            return g;
        }
        if (t[n - 1] == '\n') {
            s.append(t, static_cast<size_t>(n - 1));
            return g;
        }
        s.append(t, static_cast<size_t>(n));
    }
}

ostream& ostream::operator<<(__okuma_tamponu* t)
{
    __yaz(t->b, t->n);
    return *this;
}

} // namespace std
