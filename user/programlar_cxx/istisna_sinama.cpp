// İstisna ve RTTI çalışma zamanının sınaması. Her beklenti C++ standardından gelir:
// aynı dosya gerçek bir çalışma zamanıyla (g++ -DYERLI_SINAMA) da geçmeli, yoksa
// yanlış olan beklentidir.
//   istisna_sinama               hepsi; çıkış kodu kalan adımın numarası
//   istisna_sinama yakalanmamis  yakalayıcısı yok: yıkıcı çalışmadan 134 ile biter
//   istisna_sinama noexcept      noexcept işlevden kaçan istisna: 134 ile biter
//   istisna_sinama yalanci       tabloda kaydı olmayan çağrıdan istisna: 134 ile biter
//   istisna_sinama yigin         yığın taşması: koruma sayfasında #PF ile ölür
#ifdef YERLI_SINAMA
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <new>
#include <stdexcept>
#include <typeinfo>
static uint64_t obek_canli() { return 0; }
static uint64_t obek_tepe() { return 0; }
using std::memmove;
static void yaz(const char* s) { std::fputs(s, stdout); }
static bool ayni_metin(const char* a, const char* b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}
#else
#include <exception>
#include <new>
#include <typeinfo>
#include "../cxx/obek.hpp"
#include "../rt/raiden.hpp"
using raiden::yaz;
extern "C" void* memmove(void*, const void*, size_t);
static bool ayni_metin(const char* a, const char* b) { return raiden::ayni(a, b); }
#endif

namespace {

int kurulan, yikilan;

struct Say {
    Say() { kurulan++; }
    Say(const Say&) { kurulan++; }
    ~Say() { yikilan++; }
};

// Global kurucu: _start .init_array'i yürütmeli.
// Değer çalışma anında hesaplanmalı: sabit olsa derleyici .data'ya yazar, kurucu kalmaz.
volatile int kurucu_tohum = 40;

struct Kurucu {
    int deger;
    Kurucu() : deger(kurucu_tohum + 2) {}
} kurucu;

struct Taban {
    int t = 1;
    virtual ~Taban() = default;
    virtual int kim() const { return 1; }
};

struct Turemis : Taban {
    int d = 2;
    int kim() const override { return 2; }
};

struct Ikinci {
    int i = 7;
    virtual ~Ikinci() = default;
};

// İki taban: Ikinci alt nesnesi başta değil, işaretçi kaydırılmalı.
struct Coklu : Taban, Ikinci {
    int c = 3;
};

struct Gizli : private Taban {
    virtual ~Gizli() = default;
};

// Elmas: Ortak iki yoldan gelir, dolaylı taban olarak belirsiz.
struct Ortak {
    int o = 9;
    virtual ~Ortak() = default;
};
struct Sol : Ortak {};
struct Sag : Ortak {};
struct Elmas : Sol, Sag {};

// Sanal elmas: Ortak tek.
struct VSol : virtual Ortak {};
struct VSag : virtual Ortak {};
struct VElmas : VSol, VSag {};

[[gnu::noinline]] void at_int(int d) { throw d; }

[[gnu::noinline]] void derin(int n, int d)
{
    Say s;
    if (!n) {
        at_int(d);
        return;
    }
    derin(n - 1, d);
    __asm__ volatile("");   // son çağrı kalsın, kareler dursun
}

[[gnu::noinline]] int icinde_yakala()
{
    try {
        at_int(5);
    } catch (int d) {
        return d;
    }
    return 0;
}

// Yıkıcı içinde istisna atılıp yakalanır: çözüm sırasında ikinci bir çözüm.
struct YikicidaAtar {
    ~YikicidaAtar() {
        try {
            at_int(11);
        } catch (int d) {
            yikilan += d;
        }
    }
};

[[gnu::noinline]] void yeniden_at()
{
    try {
        at_int(21);
    } catch (...) {
        throw;
    }
}

[[gnu::noinline]] void yardimci_yeniden() { throw; }

// Korunan yazmaçları çöpe çevirip atar: işlevin girişi onları yığına yazar, çözücü
// oradan geri almazsa yakalayan çerçevedeki değerler bozulur.
[[gnu::noinline]] void yazmac_bozup_at()
{
    __asm__ volatile("movq $-1, %%rbx\n\tmovq $-1, %%r12\n\tmovq $-1, %%r13\n\tmovq $-1, %%r14\n\tmovq $-1, %%r15"
                     : : : "rbx", "r12", "r13", "r14", "r15");
    at_int(1);
}

[[gnu::noinline]] long yazmac_koru(long a)
{
    // Çağrıdan sağ çıkması gereken değerler: derleyici bunları korunan yazmaçlara koyar.
    long b = a * 3, c = a + 5, d = a ^ 0x55, e = a * a, f = a - 9;
    try {
        yazmac_bozup_at();
    } catch (int) {
        return a + b * 2 + c * 3 + d * 5 + e * 7 + f * 11;
    }
    return 0;
}

[[gnu::noinline]] int yigin_tas(int n)
{
    volatile char tampon[4096];
    tampon[0] = static_cast<char>(n);
    if (n < 0) return 0;    // taşmadan dönülmez; derleyiciye sonsuz görünmesin
    return yigin_tas(n + 1) + tampon[0];
}

long sina()
{
    long adim = 0;
#define ADIM(kosul)        \
    do {                   \
        adim++;            \
        if (!(kosul)) return adim; \
    } while (0)

    ADIM(kurucu.deger == 42);                                       // 1

    // Temel: tür eşleşmesi, sıra, catch-all.
    { int s = 0; try { at_int(3); } catch (int d) { s = d; } ADIM(s == 3); }
    { int s = 0; try { at_int(3); } catch (long) { s = 1; } catch (int) { s = 2; } catch (...) { s = 3; } ADIM(s == 2); }
    { int s = 0; try { at_int(3); } catch (long) { s = 1; } catch (...) { s = 3; } ADIM(s == 3); }
    { int s = 0; try { throw 1.5; } catch (int) { s = 1; } catch (double d) { s = d == 1.5 ? 2 : 3; } ADIM(s == 2); }

    // Yığın çözülürken yıkıcılar, içten dışa, kurulan kadar.
    {
        kurulan = yikilan = 0;
        int s = 0;
        try { derin(20, 8); } catch (int d) { s = d; }
        ADIM(s == 8 && kurulan == 21 && yikilan == 21);
    }

    // Yakalanmamış katman yakalayanı atlamaz; iç yakalayıcı dıştakini etkilemez.
    ADIM(icinde_yakala() == 5);
    {
        int s = 0;
        try {
            try { at_int(1); } catch (long) { s = 100; }
            s += 1;
        } catch (int) {
            s += 10;
        }
        ADIM(s == 10);
    }

    // Sınıf: taban başvurusuyla yakalama, sanal çağrı gerçek türe gider.
    {
        int s = 0;
        try { throw Turemis{}; } catch (const Taban& b) { s = b.kim(); }
        ADIM(s == 2);
    }
    // Değerle yakalama dilimler ve kopyalar: taban sanal çağrısı.
    {
        int s = 0;
        try { throw Turemis{}; } catch (Taban b) { s = b.kim(); }
        ADIM(s == 1);
    }
    // İkinci tabana yakalama işaretçiyi kaydırmalı.
    {
        int s = 0;
        try { throw Coklu{}; } catch (const Ikinci& b) { s = b.i; }
        ADIM(s == 7);
    }
    // Özel taban yakalanmaz.
    {
        int s = 0;
        try { throw Gizli{}; } catch (const Taban&) { s = 1; } catch (...) { s = 2; }
        ADIM(s == 2);
    }
    // Belirsiz taban yakalanmaz.
    {
        int s = 0;
        try {
            try { throw Elmas{}; } catch (const Ortak&) { s = 1; }
        } catch (const Sol& b) {
            s = b.o;
        }
        ADIM(s == 9);
    }
    // Sanal taban: tek, yakalanır, sanal tablodan yerini bulur.
    {
        int s = 0;
        try { throw VElmas{}; } catch (const Ortak& b) { s = b.o; }
        ADIM(s == 9);
    }

    // İşaretçiler: nitelik eklenebilir, çıkarılamaz; taban ve void*.
    static int sayi = 4;
    { int s = 0; try { throw &sayi; } catch (const int* p) { s = *p; } ADIM(s == 4); }
    {
        int s = 0;
        try { throw static_cast<const int*>(&sayi); } catch (int*) { s = 1; } catch (const int* p) { s = *p; }
        ADIM(s == 4);
    }
    {
        static Coklu nesne;
        int s = 0;
        try { throw &nesne; } catch (Ikinci* p) { s = p->i; }
        ADIM(s == 7);
    }
    { int s = 0; try { throw &sayi; } catch (void* p) { s = *static_cast<int*>(p); } ADIM(s == 4); }

    // Yeniden fırlatma: aynı nesne; yardımcı işlevden de olur.
    { int s = 0; try { yeniden_at(); } catch (int d) { s = d; } ADIM(s == 21); }
    {
        int s = 0;
        try {
            try { at_int(31); } catch (...) { yardimci_yeniden(); }
        } catch (int d) {
            s = d;
        }
        ADIM(s == 31);
    }

    // Yakalama içinde yeni istisna: eskisi biter, yenisi dışarı çıkar.
    {
        int s = 0;
        try {
            try { at_int(1); } catch (int) { throw 2.5; }
        } catch (double d) {
            s = d == 2.5 ? 1 : 2;
        }
        ADIM(s == 1);
    }

    // Yakalama içinde başka bir tam tur: dıştaki hâlâ geçerli kalmalı.
    {
        int s = 0;
        try {
            at_int(40);
        } catch (int d) {
            int t = 0;
            try { at_int(2); } catch (int e) { t = e; }
            s = d + t;
            try { throw; } catch (int e) { s += e; }
        }
        ADIM(s == 82);
    }

    // Çözüm sırasında yıkıcı kendi istisnasını atıp yakalıyor.
    {
        yikilan = 0;
        int s = 0;
        try {
            YikicidaAtar y;
            (void)y;
            at_int(13);
        } catch (int d) {
            s = d;
        }
        ADIM(s == 13 && yikilan == 11);
    }

    // Korunan yazmaçlar yakalayıcıya sağlam gelmeli.
    {
        const long a = 12;
        ADIM(yazmac_koru(a) == a + a * 3 * 2 + (a + 5) * 3 + (a ^ 0x55) * 5 + a * a * 7 + (a - 9) * 11);
    }

    // memmove: örtüşen iki yönde de doğru.
    {
        char b[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        memmove(b + 2, b, 6);
        ADIM(b[0] == 1 && b[1] == 2 && b[2] == 1 && b[3] == 2 && b[7] == 6);
        char c[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        memmove(c, c + 2, 6);
        ADIM(c[0] == 3 && c[5] == 8 && c[6] == 7 && c[7] == 8);
    }

    // uncaught_exceptions: yakalanınca düşer.
    {
        struct Bak {
            int* sonuc;
            ~Bak() { *sonuc = std::uncaught_exceptions(); }
        };
        int cozumde = -1, sonra = -1;
        try {
            Bak b{&cozumde};
            at_int(1);
        } catch (int) {
            sonra = std::uncaught_exceptions();
        }
        ADIM(cozumde == 1 && sonra == 0);
    }

    // std::exception: what() ve türeme.
    {
        const char* m = nullptr;
        try { throw std::bad_cast(); } catch (const std::exception& e) { m = e.what(); }
        ADIM(m != nullptr);
    }

    // dynamic_cast: aşağı, çapraz, başarısız, başvuru, void*.
    {
        Turemis tn;
        Taban* b = &tn;
        ADIM(dynamic_cast<Turemis*>(b) == &tn);
        Taban tb;
        ADIM(dynamic_cast<Turemis*>(&tb) == nullptr);

        Coklu c;
        Taban* cb = &c;
        Ikinci* ci = dynamic_cast<Ikinci*>(cb);                 // çapraz
        ADIM(ci == static_cast<Ikinci*>(&c) && ci->i == 7);
        ADIM(dynamic_cast<Coklu*>(ci) == &c);                   // kaydırılmış tabandan aşağı
        ADIM(dynamic_cast<void*>(ci) == static_cast<void*>(&c));

        int s = 0;
        try {
            (void)dynamic_cast<Turemis&>(tb);
        } catch (const std::bad_cast&) {
            s = 1;
        }
        ADIM(s == 1);

        Elmas e;
        Sol* sol = &e;
        Ortak* o = sol;
        ADIM(dynamic_cast<Sag*>(o) != nullptr);                 // Sag tek: çapraz olur
        ADIM(dynamic_cast<Elmas*>(o) == &e);

        VElmas v;
        Ortak* vo = &v;
        ADIM(dynamic_cast<VElmas*>(vo) == &v);
        ADIM(dynamic_cast<VSag*>(vo) == static_cast<VSag*>(&v));

        Gizli g;
        (void)g;
    }

    // typeid: statik ve çok biçimli.
    {
        Turemis t;
        Taban& b = t;
        ADIM(typeid(b) == typeid(Turemis));
        ADIM(!(typeid(b) == typeid(Taban)));
        ADIM(typeid(int) == typeid(int));
    }

    // Kaçak: her istisna nesnesi yakalayan bitince dönmeli; öbek büyümemeli.
    {
        const uint64_t canli = obek_canli();
        for (int i = 0; i < 2000; i++) {
            try {
                derin(3, i);
            } catch (int) {
            }
        }
        const uint64_t tepe = obek_tepe();
        for (int i = 0; i < 2000; i++) {
            try {
                yeniden_at();
            } catch (int) {
            }
        }
        ADIM(obek_canli() == canli && obek_tepe() == tepe);
    }

    // Bağımsız kopya: atılan nesne yakalayıcıda kopyalanır, hepsi yıkılır.
    {
        kurulan = yikilan = 0;
        try { throw Say{}; } catch (Say) {}
        ADIM(kurulan == yikilan && kurulan >= 2);
    }

    yaz("istisna_sinama: tamam\n");
    return 0;
#undef ADIM
}

void kacir() noexcept { at_int(1); }

} // namespace

// Derleyici yalnızca atmaz diye BİLDİRİLEN işleve yapılan çağrıyı tabloya yazmaz: dolaylı
// çağrı ya da satır içine alınan gövde yine kayıt alır. Bu yüzden atan işlev ikinci adla
// bildirilir; ilişkiyi derleyici görmez, yalnızca çevirici. Çağrı işlevin başında: LLVM
// son try aralığından işlev sonuna (_Unwind_Resume) "iniş pisti yok" kaydı yazar, sonraki
// çağrılar onun içinde kalır. İlk aralıktan öncesi kayıtsızdır, kişilik sonlandırmalı.
#ifndef YERLI_SINAMA
extern "C" [[gnu::used, gnu::noinline]] void yalan_atan() { at_int(1); }
extern "C" void yalan_atmaz() noexcept;
__asm__(".set yalan_atmaz, yalan_atan");

[[gnu::noinline]] static int yalanci()
{
    yalan_atmaz();
    Say s;
    try {
        at_int(1);
    } catch (int) {
    }
    return kurulan;
}
#endif

extern "C" long ana(long argc, char** argv)
{
    if (argc == 2 && ayni_metin(argv[1], "yakalanmamis")) {
        Say s;
        at_int(1);
        return 1;
    }
#ifndef YERLI_SINAMA
    if (argc == 2 && ayni_metin(argv[1], "yigin")) return yigin_tas(0);
    if (argc == 2 && ayni_metin(argv[1], "yalanci")) {
        // Yukarıdaki yakalayıcıya ulaşmamalı: yoksa 134 yalnızca "yakalayan yok" olurdu.
        try {
            return yalanci();
        } catch (int) {
            return 1;
        }
    }
#endif
    if (argc == 2 && ayni_metin(argv[1], "noexcept")) {
        kacir();
        return 1;
    }
    return sina();
}

#ifdef YERLI_SINAMA
int main(int argc, char** argv)
{
    const long k = ana(argc, argv);
    std::printf("cikis %ld\n", k);
    return static_cast<int>(k);
}
#endif
