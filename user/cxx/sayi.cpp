// Sayı ile metin arası: strtod, strto*, to_string, %g ve %f. Çift duyarlıklı değerler
// büyük tamsayıyla hesaplanır: tam ondalık açılım, kesin yuvarlama. Yavaş ama printf ve
// strtod'un standart sonucuyla bire bir: betik çıktısı platforma göre değişmesin.
#include <stdint.h>

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <ostream>
#include <stdexcept>
#include <string>

namespace {

// Taşma olmaz: en büyük kullanım 10^(350+800) * 2^1100 ~ 5000 bit ~ 160 kol.
class Buyuk {
public:
    static constexpr int KOL = 256;
    uint32_t k[KOL];
    int n = 0;

    explicit Buyuk(uint64_t d = 0)
    {
        while (d) {
            k[n++] = static_cast<uint32_t>(d);
            d >>= 32;
        }
    }
    bool sifir() const { return !n; }
    void carp(uint32_t m, uint32_t ekle = 0)
    {
        uint64_t elde = ekle;
        for (int i = 0; i < n; i++) {
            const uint64_t t = static_cast<uint64_t>(k[i]) * m + elde;
            k[i] = static_cast<uint32_t>(t);
            elde = t >> 32;
        }
        if (elde) k[n++] = static_cast<uint32_t>(elde);
    }
    void on_uzeri(int e)
    {
        for (; e >= 9; e -= 9) carp(1000000000);
        for (; e > 0; e--) carp(10);
    }
    void sola(int b)
    {
        if (!n || !b) return;
        const int kol = b / 32, bit = b % 32;
        uint32_t ust = 0;
        if (bit) {
            for (int i = 0; i < n; i++) {
                const uint32_t y = k[i] << bit | ust;
                ust = k[i] >> (32 - bit);
                k[i] = y;
            }
            if (ust) k[n++] = ust;
        }
        if (kol) {
            for (int i = n - 1; i >= 0; i--) k[i + kol] = k[i];
            for (int i = 0; i < kol; i++) k[i] = 0;
            n += kol;
        }
    }
    int bit_boyu() const { return n ? (n - 1) * 32 + (32 - __builtin_clz(k[n - 1])) : 0; }
    int karsilastir(const Buyuk& o) const
    {
        if (n != o.n) return n < o.n ? -1 : 1;
        for (int i = n - 1; i >= 0; i--)
            if (k[i] != o.k[i]) return k[i] < o.k[i] ? -1 : 1;
        return 0;
    }
    void cikar(const Buyuk& o)      // this >= o
    {
        int64_t odunc = 0;
        for (int i = 0; i < n; i++) {
            int64_t t = static_cast<int64_t>(k[i]) - (i < o.n ? o.k[i] : 0) + odunc;
            odunc = t < 0 ? -1 : 0;
            k[i] = static_cast<uint32_t>(t);
        }
        while (n && !k[n - 1]) n--;
    }
    // 10 milyara böl, kalanı döndür.
    uint32_t bol_milyar()
    {
        uint64_t kalan = 0;
        for (int i = n - 1; i >= 0; i--) {
            const uint64_t t = kalan << 32 | k[i];
            k[i] = static_cast<uint32_t>(t / 1000000000);
            kalan = t % 1000000000;
        }
        while (n && !k[n - 1]) n--;
        return static_cast<uint32_t>(kalan);
    }
};

double birlestir(bool negatif, uint64_t mantis, int us)   // mantis 53 bit, üs IEEE ham
{
    const uint64_t b = (negatif ? 1ull << 63 : 0) | static_cast<uint64_t>(us) << 52 | (mantis & ((1ull << 52) - 1));
    return __builtin_bit_cast(double, b);
}

// bolum * 2^us2'ye en yakın double (yarıda çifte). kalan: bölümün altında sıfır olmayan bit var.
double ikili_yuvarla(uint64_t bolum, int us2, bool kalan, bool negatif)
{
    if (!bolum) return negatif ? -0.0 : 0.0;
    const int b = 64 - __builtin_clzll(bolum);
    int us = us2 + (b - 1);     // değer = 1.xxx * 2^us

    // Normal: 53 bit; altnormal: daha az.
    int tutulan = 53;
    if (us < -1022) tutulan = 53 - (-1022 - us);
    if (tutulan < 0) return negatif ? -0.0 : 0.0;
    const int atilan = b - tutulan;
    uint64_t m;
    if (atilan > 0) {
        m = atilan >= 64 ? 0 : bolum >> atilan;
        const uint64_t yarim = 1ull << (atilan - 1);
        const uint64_t alt = atilan >= 64 ? bolum : bolum & ((1ull << atilan) - 1);
        if (alt > yarim || (alt == yarim && (kalan || (m & 1)))) m++;
    } else {
        m = bolum << -atilan;
    }
    if (us < -1022) {
        // Yuvarlanınca en küçük normale çıkabilir: bit 52 üs alanına doğal olarak geçer.
        const uint64_t bit = (negatif ? 1ull << 63 : 0) | m;
        return __builtin_bit_cast(double, bit);
    }
    if (m >> 53) {
        m >>= 1;
        us++;
    }
    if (us > 1023) return negatif ? -__builtin_inf() : __builtin_inf();
    return birlestir(negatif, m, us + 1023);
}

// D * 10^E'ye en yakın double (yarıda çifte). D en çok 800 hane; ötesi yapışkan bite.
double ondalik_coz(const char* basamak, int adet, int e10, bool yapiskan, bool negatif)
{
    if (!adet) return negatif ? -0.0 : 0.0;
    if (e10 + adet > 310) return negatif ? -__builtin_inf() : __builtin_inf();
    if (e10 + adet < -330) return negatif ? -0.0 : 0.0;

    // Hızlı yol: iki değer de tam temsil edilebiliyorsa tek işlem kesin yuvarlanır.
    if (adet <= 15 && e10 >= -22 && e10 <= 22 && !yapiskan) {
        uint64_t d = 0;
        for (int i = 0; i < adet; i++) d = d * 10 + static_cast<uint64_t>(basamak[i] - '0');
        double on = 1;
        for (int i = 0; i < (e10 < 0 ? -e10 : e10); i++) on *= 10;
        const double r = e10 < 0 ? static_cast<double>(d) / on : static_cast<double>(d) * on;
        return negatif ? -r : r;
    }

    Buyuk pay, payda(1);
    for (int i = 0; i < adet; i++) {
        if (pay.sifir()) pay = Buyuk(static_cast<uint64_t>(basamak[i] - '0'));
        else pay.carp(10, static_cast<uint32_t>(basamak[i] - '0'));
    }
    if (e10 > 0) pay.on_uzeri(e10);
    else payda.on_uzeri(-e10);

    // pay/payda'yı [2^53, 2^54) aralığına getir: bölümün 54. biti yuvarlama bitidir.
    const int kayma = 54 - (pay.bit_boyu() - payda.bit_boyu());
    const int us2 = -kayma;
    if (kayma > 0) pay.sola(kayma);
    else payda.sola(-kayma);
    // Uzun bölme, 56 bit bölüm yeter.
    uint64_t bolum = 0;
    {
        Buyuk bolen = payda;
        bolen.sola(55);
        for (int i = 0; i < 56; i++) {
            bolum <<= 1;
            if (pay.karsilastir(bolen) >= 0) {
                pay.cikar(bolen);
                bolum |= 1;
            }
            // Böleni sağa kaydırmak yerine kalanı sola: kol sayısı sabit kalır.
            pay.sola(1);
        }
    }
    // Bölüm pay/payda'nın tam kısmı: değer = bolum * 2^us2.
    return ikili_yuvarla(bolum, us2, !pay.sifir() || yapiskan, negatif);
}

// "0x" sonrası: h.hhh[p[+-]d]. p gösterir; hane yoksa nullptr (yalnızca "0" çözülür).
double onaltilik_coz(const char* p, bool negatif, const char** son)
{
    const auto hane = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    uint64_t m = 0;
    int us = 0;
    bool kalan = false, hane_var = false, nokta = false;
    for (;; p++) {
        if (*p == '.' && !nokta) {
            nokta = true;
            continue;
        }
        const int h = hane(*p);
        if (h < 0) break;
        hane_var = true;
        if (m >> 60) {
            // 64 bit doldu: geri kalan yalnızca yuvarlamayı etkiler.
            if (h) kalan = true;
            if (!nokta) us += 4;
        } else {
            m = m << 4 | static_cast<uint64_t>(h);
            if (nokta) us -= 4;
        }
    }
    if (!hane_var) {
        *son = nullptr;
        return 0;
    }
    if (*p == 'p' || *p == 'P') {
        const char* q = p + 1;
        bool us_neg = false;
        if (*q == '+' || *q == '-') us_neg = *q++ == '-';
        if (*q >= '0' && *q <= '9') {
            int e = 0;
            for (; *q >= '0' && *q <= '9'; q++)
                if (e < 100000) e = e * 10 + (*q - '0');
            us += us_neg ? -e : e;
            p = q;
        }
    }
    *son = p;
    return ikili_yuvarla(m, us, kalan, negatif);
}

// |d|'nin bütün ondalık hanesi: tam (çift değer sonlu ondalıktır). basamak[0] en anlamlı,
// nokta e10 hanesinden sonra: 0.001 -> "1", e10 = -2.
struct Acilim {
    char basamak[1100];
    int adet = 0;
    int e10 = 0;    // 0.basamak * 10^e10
};

void acilim_al(double d, Acilim& a)
{
    const auto bit = __builtin_bit_cast(uint64_t, d);
    const int ham_us = static_cast<int>(bit >> 52 & 0x7FF);
    uint64_t m = bit & ((1ull << 52) - 1);
    if (ham_us) m |= 1ull << 52;
    if (!m) {
        a.adet = 0;
        a.e10 = 1;
        return;
    }
    int us = (ham_us ? ham_us : 1) - 1075;
    const int sifirlar = __builtin_ctzll(m);
    m >>= sifirlar;
    us += sifirlar;

    // d = m * 2^us. Eksi üste m*5^-us / 10^-us: tam sayı olur.
    Buyuk b(m);
    int nokta_kaydir = 0;
    if (us >= 0) {
        b.sola(us);
    } else {
        int k = -us;
        for (; k >= 13; k -= 13) b.carp(1220703125);    // 5^13
        for (; k > 0; k--) b.carp(5);
        nokta_kaydir = -us;
    }
    // Sağdan sola dokuzar hane.
    char ters[1100];
    int n = 0;
    while (!b.sifir()) {
        uint32_t r = b.bol_milyar();
        for (int i = 0; i < 9; i++) {
            ters[n++] = static_cast<char>('0' + r % 10);
            r /= 10;
        }
    }
    while (n && ters[n - 1] == '0') n--;
    a.adet = n;
    for (int i = 0; i < n; i++) a.basamak[i] = ters[n - 1 - i];
    a.e10 = n - nokta_kaydir;
    while (a.adet && a.basamak[a.adet - 1] == '0') a.adet--;
}

// İlk k haneye yuvarla (yarıda çifte; açılım tam olduğu için kesin). k <= 0 da olabilir.
void yuvarla(Acilim& a, int k)
{
    if (k >= a.adet) return;
    if (k < 0) {
        a.adet = 0;
        return;
    }
    bool yukari;
    const char c = a.basamak[k];
    if (c != '5') {
        yukari = c > '5';
    } else {
        bool sonrasi = false;
        for (int i = k + 1; i < a.adet; i++)
            if (a.basamak[i] != '0') sonrasi = true;
        yukari = sonrasi || (k > 0 && ((a.basamak[k - 1] - '0') & 1));
    }
    a.adet = k;
    if (yukari) {
        int i = k - 1;
        while (i >= 0 && a.basamak[i] == '9') a.basamak[i--] = '0';
        if (i >= 0) {
            a.basamak[i]++;
        } else {
            // 9.99 -> 10.0: başa bir hane.
            for (int j = a.adet; j > 0; j--) a.basamak[j] = a.basamak[j - 1];
            a.basamak[0] = '1';
            a.adet++;
            a.e10++;
        }
    }
    while (a.adet && a.basamak[a.adet - 1] == '0') a.adet--;
}

std::string ozel(double d)
{
    if (__builtin_isnan(d)) return __builtin_signbit(d) ? "-nan" : "nan";
    return d < 0 ? "-inf" : "inf";
}

template <class U>
std::string yaz_u(U d, bool negatif)
{
    char b[24];
    int n = sizeof b;
    do {
        b[--n] = static_cast<char>('0' + d % 10);
        d /= 10;
    } while (d);
    if (negatif) b[--n] = '-';
    return std::string(b + n, sizeof b - static_cast<size_t>(n));
}

template <class S>
std::string yaz_s(S d)
{
    using U = unsigned long long;
    return d < 0 ? yaz_u(U(0) - static_cast<U>(d), true) : yaz_u(static_cast<U>(d), false);
}

// strto* çekirdeği. taban 0: önekten anla. tasti: sınır dışına çıktı.
unsigned long long cozum(const char* s, char** son, int taban, bool& negatif, bool& tasti)
{
    const char* p = s;
    while (std::isspace(static_cast<unsigned char>(*p))) p++;
    negatif = false;
    tasti = false;
    if (*p == '+' || *p == '-') negatif = *p++ == '-';
    if ((taban == 0 || taban == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && std::isxdigit(static_cast<unsigned char>(p[2]))) {
        p += 2;
        taban = 16;
    } else if (taban == 0) {
        taban = *p == '0' ? 8 : 10;
    }
    unsigned long long d = 0;
    const char* bas = p;
    for (;; p++) {
        int h;
        if (*p >= '0' && *p <= '9') h = *p - '0';
        else if (*p >= 'a' && *p <= 'z') h = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'Z') h = *p - 'A' + 10;
        else break;
        if (h >= taban) break;
        unsigned long long y;
        if (__builtin_mul_overflow(d, static_cast<unsigned long long>(taban), &y) || __builtin_add_overflow(y, static_cast<unsigned long long>(h), &d)) tasti = true;
    }
    if (son) *son = const_cast<char*>(p == bas ? s : p);
    return d;
}

} // namespace

extern "C" {

unsigned long long strtoull(const char* s, char** son, int taban)
{
    bool neg, tas;
    const unsigned long long d = cozum(s, son, taban, neg, tas);
    if (tas) return ~0ull;
    return neg ? 0ull - d : d;
}

unsigned long strtoul(const char* s, char** son, int taban) { return strtoull(s, son, taban); }

long long strtoll(const char* s, char** son, int taban)
{
    constexpr auto ENCOK = static_cast<unsigned long long>(__LONG_LONG_MAX__);
    bool neg, tas;
    const unsigned long long d = cozum(s, son, taban, neg, tas);
    if (tas || d > ENCOK + (neg ? 1 : 0)) return neg ? -__LONG_LONG_MAX__ - 1 : __LONG_LONG_MAX__;
    return neg ? static_cast<long long>(0ull - d) : static_cast<long long>(d);
}

long strtol(const char* s, char** son, int taban) { return strtoll(s, son, taban); }

int atoi(const char* s) { return static_cast<int>(strtoll(s, nullptr, 10)); }

// Ortam değişkeni yok, tek istisna: çekirdek kaçış dizilerini süzüyor, renkli çıktı
// ekranda nokta olurdu. NO_COLOR sözleşmesi: tanımlıysa renk kapalı.
char* getenv(const char* ad)
{
    static char bir[] = "1";
    return std::string_view(ad) == "NO_COLOR" ? bir : nullptr;
}

double strtod(const char* s, char** son)
{
    const char* p = s;
    while (std::isspace(static_cast<unsigned char>(*p))) p++;
    bool negatif = false;
    if (*p == '+' || *p == '-') negatif = *p++ == '-';

    const auto kucuk_ayni = [](const char* a, const char* b) {
        for (; *b; a++, b++)
            if (std::tolower(static_cast<unsigned char>(*a)) != *b) return false;
        return true;
    };
    if (kucuk_ayni(p, "inf")) {
        p += kucuk_ayni(p, "infinity") ? 8 : 3;
        if (son) *son = const_cast<char*>(p);
        return negatif ? -__builtin_inf() : __builtin_inf();
    }
    if (kucuk_ayni(p, "nan")) {
        if (son) *son = const_cast<char*>(p + 3);
        return negatif ? -__builtin_nan("") : __builtin_nan("");
    }

    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        const char* bitis;
        const double d = onaltilik_coz(p + 2, negatif, &bitis);
        if (bitis) {
            if (son) *son = const_cast<char*>(bitis);
            return d;
        }
    }

    constexpr int AZAMI_HANE = 800;
    static char basamak[AZAMI_HANE];
    int adet = 0, e10 = 0;
    bool hane_var = false, yapiskan = false;
    for (; *p >= '0' && *p <= '9'; p++) {
        hane_var = true;
        if (!adet && *p == '0') continue;
        if (adet < AZAMI_HANE) basamak[adet++] = *p;
        else {
            e10++;
            if (*p != '0') yapiskan = true;
        }
    }
    if (*p == '.') {
        p++;
        for (; *p >= '0' && *p <= '9'; p++) {
            hane_var = true;
            if (!adet && *p == '0') {
                e10--;
                continue;
            }
            if (adet < AZAMI_HANE) {
                basamak[adet++] = *p;
                e10--;
            } else if (*p != '0') {
                yapiskan = true;
            }
        }
    }
    if (!hane_var) {
        if (son) *son = const_cast<char*>(s);
        return 0;
    }
    if (*p == 'e' || *p == 'E') {
        const char* q = p + 1;
        bool us_neg = false;
        if (*q == '+' || *q == '-') us_neg = *q++ == '-';
        if (*q >= '0' && *q <= '9') {
            int us = 0;
            for (; *q >= '0' && *q <= '9'; q++)
                if (us < 100000) us = us * 10 + (*q - '0');
            e10 += us_neg ? -us : us;
            p = q;
        }
    }
    if (son) *son = const_cast<char*>(p);
    while (adet && basamak[adet - 1] == '0') {
        adet--;
        e10++;
    }
    return ondalik_coz(basamak, adet, e10, yapiskan, negatif);
}

} // extern "C"

namespace std {

string to_string(int d) { return yaz_s(d); }
string to_string(unsigned d) { return yaz_u(d, false); }
string to_string(long d) { return yaz_s(d); }
string to_string(unsigned long d) { return yaz_u(d, false); }
string to_string(long long d) { return yaz_s(d); }
string to_string(unsigned long long d) { return yaz_u(d, false); }
string to_string(double d) { return __bicim_f(d, 6); }

long long stoll(const string& s, size_t* konum, int taban)
{
    char* son;
    bool neg, tas;
    const unsigned long long d = cozum(s.c_str(), &son, taban, neg, tas);
    if (son == s.c_str()) throw invalid_argument("stoll");
    if (tas || d > static_cast<unsigned long long>(__LONG_LONG_MAX__) + (neg ? 1 : 0)) throw out_of_range("stoll");
    if (konum) *konum = static_cast<size_t>(son - s.c_str());
    return neg ? static_cast<long long>(0ull - d) : static_cast<long long>(d);
}

int stoi(const string& s, size_t* konum, int taban)
{
    const long long d = stoll(s, konum, taban);
    if (d > __INT_MAX__ || d < -__INT_MAX__ - 1) throw out_of_range("stoi");
    return static_cast<int>(d);
}

double stod(const string& s, size_t* konum)
{
    char* son;
    const double d = strtod(s.c_str(), &son);
    if (son == s.c_str()) throw invalid_argument("stod");
    // Standart: sonuç double'a sığmıyorsa out_of_range (strtod ERANGE).
    if (__builtin_isinf(d)) {
        const char* p = s.c_str();
        while (*p == ' ' || *p == '+' || *p == '-') p++;
        if (*p != 'i' && *p != 'I') throw out_of_range("stod");
    }
    if (konum) *konum = static_cast<size_t>(son - s.c_str());
    return d;
}

string __bicim_f(double d, int duyarlik)
{
    if (__builtin_isnan(d) || __builtin_isinf(d)) return ozel(d);
    static Acilim a;
    acilim_al(d, a);
    yuvarla(a, a.e10 + duyarlik);
    string s;
    if (__builtin_signbit(d)) s += '-';
    if (a.e10 <= 0 || !a.adet) {
        s += '0';
    } else {
        for (int i = 0; i < a.e10; i++) s += i < a.adet ? a.basamak[i] : '0';
    }
    if (duyarlik > 0) {
        s += '.';
        for (int i = 0; i < duyarlik; i++) {
            const int h = a.adet ? a.e10 + i : -1;
            s += h >= 0 && h < a.adet ? a.basamak[h] : '0';
        }
    }
    return s;
}

string __bicim_g(double d, int duyarlik)
{
    if (__builtin_isnan(d) || __builtin_isinf(d)) return ozel(d);
    if (duyarlik <= 0) duyarlik = 1;
    static Acilim a;
    acilim_al(d, a);
    yuvarla(a, duyarlik);
    string s;
    if (__builtin_signbit(d)) s += '-';
    if (!a.adet) return s += '0';

    const int x = a.e10 - 1;    // bilimsel üs
    if (x < -4 || x >= duyarlik) {
        s += a.basamak[0];
        if (a.adet > 1) {
            s += '.';
            s.append(a.basamak + 1, static_cast<size_t>(a.adet - 1));
        }
        s += 'e';
        s += x < 0 ? '-' : '+';
        const int m = x < 0 ? -x : x;
        if (m < 10) s += '0';
        s += to_string(m);
        return s;
    }
    if (a.e10 <= 0) {
        s += "0.";
        for (int i = 0; i < -a.e10; i++) s += '0';
        s.append(a.basamak, static_cast<size_t>(a.adet));
        return s;
    }
    for (int i = 0; i < a.e10; i++) s += i < a.adet ? a.basamak[i] : '0';
    if (a.adet > a.e10) {
        s += '.';
        s.append(a.basamak + a.e10, static_cast<size_t>(a.adet - a.e10));
    }
    return s;
}

ostream& ostream::operator<<(double d)
{
    return *this << (bayrak_ & fixed ? __bicim_f(d, duyarlik_) : __bicim_g(d, duyarlik_));
}

} // namespace std
