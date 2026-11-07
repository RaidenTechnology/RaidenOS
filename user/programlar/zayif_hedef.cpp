// BİLEREK AÇIKLI: ScarletQuartz katman 2'nin sınama hedefi. Girdi satırlarını okur; "uzun:"
// ile başlayan satırın kalanını boy denetimsiz 32 baytlık yığın tamponuna kopyalar (taşma
// dönüş adresini bozar, süreç çöker), "bekle" satırında sonsuza dek döner. Başka bir işe
// yaramaz; yalnız `+sina scarletquartz --sina /prog/zayif_hedef` ile koşturulur ve bulunan
// açığın yerini sınar. Sistem hiçbir yerde bunu çalıştırmaz.
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

bool basliyor(const char* s, long n, const char* on)
{
    long i = 0;
    for (; on[i]; i++)
        if (i >= n || s[i] != on[i]) return false;
    return true;
}

// Taşma bilerek: kopya kaynağın boyuna bakar, hedefin boyuna bakmaz.
[[gnu::noinline]] long isle(const char* kaynak, long n)
{
    volatile char tampon[32];
    for (long i = 0; i < n; i++) tampon[i] = kaynak[i];
    return tampon[0] == 'x' ? 4 : 3;
}

char satir[1024];

// Komut sözcükleri veride kalsın (derleyici karşılaştırmaya gömmesin): sınayıcı sözlüğünü
// programın dizgelerinden kurar.
const char* const volatile UZUN = "uzun:";
const char* const volatile BEKLE = "bekle";
const char* const volatile MERHABA = "merhaba";

} // namespace

extern "C" long ana(long, char**)
{
    long kod = 0;
    for (;;) {
        const long n = satir_oku(satir, sizeof satir);
        if (n <= 0) return kod;
        const long boy = satir[n - 1] == '\n' ? n - 1 : n;
        if (basliyor(satir, boy, UZUN)) kod = isle(satir + 5, boy - 5);
        else if (basliyor(satir, boy, BEKLE)) for (volatile long d = 0;; d = d + 1) {}
        else if (basliyor(satir, boy, MERHABA)) kod = 5;
    }
}
