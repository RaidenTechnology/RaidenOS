// std::cout ve gömülü dosyalar: sistem çağrısı ve build.ps1'in ürettiği tablo.
#include <fstream>
#include <iostream>

#include "../rt/raiden.hpp"

// build.ps1 üretir (bkz. gomulu_dosyalar.S); son girdi {0, 0, 0}.
struct GomuluDosya {
    const char* ad;
    const char* bas;
    const char* son;
};
extern "C" const GomuluDosya gomulu_dosya_tablosu[] __attribute__((weak));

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
    if (!gomulu_dosya_tablosu) return;
    for (const GomuluDosya* d = gomulu_dosya_tablosu; d->ad; d++) {
        if (yol.string() == d->ad) {
            t_.b = d->bas;
            t_.n = static_cast<size_t>(d->son - d->bas);
            var_ = true;
            return;
        }
    }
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
