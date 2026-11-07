// BİLEREK AÇIKLI: ScarletQuartz katman 2'nin sınır davranışlarını sınayan hedef. Dört ayrı
// tetik, dört ayrı çökme/kilit bölgesi; her biri fuzzer'ın bir iç kararını gözlemlenebilir kılar:
//   - İlk okuma boş (hiç girdi yok) ise sonsuz döngü  -> katman 2 önce boş girdiyi dener (deneme 1).
//   - İlk baytı görünmez (0x20 altı ya da 0x7F üstü) satır -> çökme A; önizleme o baytı '?' yapar.
//   - 32 bayttan uzun İŞARET sözcüğü -> çökme B; sözlük yalnız boy sınırı kalkınca bu sözcüğü alır.
//   - Okunan toplam > 1300 bayt -> çökme C; girdi yalnız 1300 kesimi kalkınca bu boya ulaşır.
// Başka işe yaramaz; yalnız `+sina scarletquartz --sina /prog/sina_kenar` ile koşturulur. Sistem
// hiçbir yerde bunu çalıştırmaz. Çökmeler ayrı satırlarda: imzaları (RIP) ayrı, hepsi raporlanır.
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

char satir[2048];

// 37 bayt, salt ASCII: sözlük boy sınırı (32) bunu eler; sınır kalkınca sözlük sözcüğü olur.
const char* const volatile ISARET = "UZUNISARETSOZCUGU_0123456789_abcdefgh";

[[gnu::noinline]] void cok_A() { *reinterpret_cast<volatile char*>(0x11) = 0; }  // m24 görünmez bayt
[[gnu::noinline]] void cok_B() { *reinterpret_cast<volatile char*>(0x19) = 0; }  // m15 uzun sözcük
[[gnu::noinline]] void cok_C() { *reinterpret_cast<volatile char*>(0x21) = 0; }  // m17 girdi boyu

bool esit(const char* a, long n, const char* b)
{
    long i = 0;
    for (; b[i]; i++)
        if (i >= n || a[i] != b[i]) return false;
    return i == n;
}

} // namespace

extern "C" long ana(long, char**)
{
    long toplam = 0;
    long sayi = 0;   // okunan satır sayısı = çıkış kodu: satır sayısı değişen girdi ayrı imza alır,
                     // havuza girer ve buyut ile büyür; yoksa hepsi "bitti 0" olup tek girdi kalırdı.
    bool ilk = true;
    for (;;) {
        const long n = satir_oku(satir, sizeof satir);
        if (n <= 0) {
            // Hiç girdi gelmeden okuma biterse: katman 2'nin ilk denediği boş girdi. Kilitlen.
            if (ilk) for (volatile long d = 0;; d = d + 1) {}
            return sayi;
        }
        ilk = false;
        sayi = sayi + 1;
        const long boy = satir[n - 1] == '\n' ? n - 1 : n;
        toplam += n;
        // Toplam önce denetlenir: ilk baytı ne olursa olsun uzun girdi cok_C'ye düşsün, yoksa
        // uzun satırların çoğu görünmez baytla cok_A'ya takılır ve 1300 kesimi hiç sınanmaz.
        if (toplam > 1300) cok_C();
        const unsigned char c0 = boy > 0 ? static_cast<unsigned char>(satir[0]) : 0x20;
        if (c0 < 0x20 || c0 >= 0x7F) cok_A();
        if (esit(satir, boy, ISARET)) cok_B();
    }
}
