#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

char parola[PAROLA_AZAMI + 1];

void temizle()
{
    auto* b = static_cast<volatile char*>(parola);
    for (uint64_t i = 0; i < sizeof parola; i++) b[i] = 0;
}

}

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: root\n");
        return 2;
    }
    if (root_durum() & ROOT_ACIK) {
        yaz("root: oturum zaten acik\n");
        return 1;
    }
    yaz("Parola: ");
    uint64_t boy = 0;
    for (;;) {
        const long r = satir_oku(parola + boy, sizeof parola - boy);
        if (r <= 0) {
            temizle();
            return 1;
        }
        boy += static_cast<uint64_t>(r);
        if (parola[boy - 1] == '\n') {
            boy--;
            break;
        }
        if (boy == sizeof parola) break;
    }
    const long r = root_gir(parola, boy);
    temizle();
    if (r < 0) {
        yaz("root: parola sinanamadi\n");
        return 1;
    }
    if (r) {
        yaz("root: parola yanlis\n");
        return 1;
    }
    yaz("root oturumu acildi; izinler + ile verilir, cik ile donulur\n");
    if (root_durum() & ROOT_VARSAYILAN) yaz("uyari: varsayilan parola kullaniliyor; RAIDEN_ROOT_PAROLA ile derleyip degistirin\n");
    return 0;
}
