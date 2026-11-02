// Kullanıcı std kütüphanesinin sınaması. Aynı dosya gerçek libstdc++ ile de derlenir
// (g++ -DYERLI_SINAMA): iki taraf aynı metni üretir, metnin FNV özeti BEKLENEN'le
// karşılaştırılır. Beklenen değeri bu kütüphane değil gerçek kütüphane üretti.
// Matematik işlevleri kesin yuvarlanmaz: onlar özete girmez, en çok 2 ULP sınanır
// (tablo Python'un libm'inden).
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#ifdef YERLI_SINAMA
#else
#include "../cxx/obek.hpp"
#endif

namespace {

constexpr uint64_t BEKLENEN = 11170893312430917491ull;

uint64_t ozet = 0xCBF29CE484222325;
int kalan_hata = 0;

void ozetle(std::string_view s)
{
    for (const char c : s) {
        ozet ^= static_cast<unsigned char>(c);
        ozet *= 0x100000001B3;
    }
    ozet ^= '\n';
    ozet *= 0x100000001B3;
}

#ifdef DOKUM
void kaydet(const std::string& s)
{
    std::cout << s << '\n';
    ozetle(s);
}
#else
void kaydet(const std::string& s) { ozetle(s); }
#endif

#define ADIM(kosul)                                                     \
    do {                                                                \
        if (!(kosul)) {                                                 \
            std::cout << "std_sinama: dustu, satir " << __LINE__ << '\n'; \
            kalan_hata++;                                               \
        }                                                               \
    } while (0)

uint64_t durum = 0x9E3779B97F4A7C15;
uint64_t rastgele()
{
    durum ^= durum << 13;
    durum ^= durum >> 7;
    durum ^= durum << 17;
    return durum;
}

double bitten(uint64_t b)
{
    double d;
    __builtin_memcpy(&d, &b, sizeof d);
    return d;
}

uint64_t bite(double d)
{
    uint64_t b;
    __builtin_memcpy(&b, &d, sizeof b);
    return b;
}

std::string g_bicim(double d, int p)
{
    std::ostringstream s;
    s.precision(p);
    s << d;
    return s.str();
}

std::string f_bicim(double d, int p)
{
    std::ostringstream s;
    s.setf(std::ios::fixed);
    s.precision(p);
    s << d;
    return s.str();
}

// Çift değer çeşitleri: tam ikili kesirler (yarıda kalanlar burada), altnormaller,
// sınırlar, rastgele bitler.
double uret()
{
    const uint64_t r = rastgele();
    switch (r % 7) {
    case 0: return bitten(rastgele());
    case 1: return static_cast<double>(static_cast<int64_t>(rastgele() >> 20)) / 1024.0;
    case 2: return static_cast<double>(static_cast<int>(rastgele() % 2001) - 1000) / 8.0;
    case 3: return bitten(rastgele() >> 12);    // altnormal
    case 4: return static_cast<double>(rastgele() % 1000000) / 1000.0;
    case 5: return static_cast<double>(rastgele());
    default: return bitten((rastgele() & 0x800FFFFFFFFFFFFF) | (static_cast<uint64_t>(1023 + rastgele() % 40) << 52));
    }
}

void sayi_bicimleri()
{
    const double sinirlar[] = {0.0, -0.0, 1.0, -1.0, 0.5, 1.5, 2.5, 0.1, 0.2, 0.3, 1e15, 1e16, 1e21, 1e22, 1e23, 1e100, 1e-5, 1e-4, 9.5, 99.5, 0.95, 0.095,
                               5e-324, 2.2250738585072009e-308, 2.2250738585072014e-308, 1.7976931348623157e308, 123456789012345678.0, 3.14159265358979, 2.718281828459045};
    for (const double d : sinirlar) {
        for (int p = 1; p <= 17; p++) kaydet(g_bicim(d, p));
        for (const int p : {0, 1, 2, 6, 20}) kaydet(f_bicim(d, p));
        kaydet(std::to_string(d));
    }
    kaydet(g_bicim(__builtin_inf(), 15));
    kaydet(g_bicim(-__builtin_inf(), 15));
    kaydet(f_bicim(__builtin_inf(), 2));
    for (int i = 0; i < 3000; i++) {
        const double d = uret();
        if (__builtin_isnan(d)) continue;
        kaydet(g_bicim(d, 15));
        kaydet(g_bicim(d, static_cast<int>(rastgele() % 17) + 1));
        if (__builtin_fabs(d) < 1e20) kaydet(f_bicim(d, static_cast<int>(rastgele() % 12)));
        if (i % 16 == 0) kaydet(std::to_string(d));
    }
}

void metinden_sayi()
{
    const char* const ozel[] = {"0", "-0", "0.1", "1e400", "-1e400", "1e-400", "2.2250738585072011e-308", "2.2250738585072012e-308",
                                "4.9406564584124654e-324", "2.4703282292062327e-324", "2.4703282292062328e-324",
                                "1.7976931348623157e308", "1.7976931348623158e308", "1.7976931348623159e308", "9007199254740993", "9007199254740992.5",
                                "0.000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001",
                                "179769313486231580793728971405303415079934132710037826936173778980444968292764750946649017977587207096330286416692887910946555547851940402630657488671505820681908902000708383676273854845817711531764475730270069855571366959622842914819860834936475292719074600444",
                                "1.", ".5", "1e", "1e+", "abc", "  12", "+7", "1.5x", "0x10", "1_000",
                                "0x1p4", "-0x1.8p1", "0x.8", "0xA.8p-1", "0x", "0xg", "0x1p", "0x1p+", "0X1P4", "0x1.fffffffffffffp1023", "0x1p1024", "0x1p-1074", "0x1p-1075", "0x3p-1075",
                                "0x1.00000000000008p0", "0x1.00000000000018p0", "0x1.000000000000081p0", "0x123456789ABCDEF0123456p0", "inf", "-Infinity", "INFx", "nan", "nanx"};
    for (const char* const s : ozel) {
        char* son;
        const double d = std::strtod(s, &son);
        kaydet(std::to_string(bite(d)) + " " + std::to_string(son - s));
    }
    for (int i = 0; i < 2000; i++) {
        // printf -> strtod gidiş dönüşü, sonra rastgele uzun ondalıklar.
        const double d = uret();
        if (__builtin_isnan(d)) continue;
        std::string m = g_bicim(d, 17);
        kaydet(std::to_string(bite(std::strtod(m.c_str(), nullptr))));
        m = g_bicim(d, 16);
        kaydet(std::to_string(bite(std::strtod(m.c_str(), nullptr))));

        std::string u;
        const int boy = static_cast<int>(rastgele() % 40) + 1;
        for (int k = 0; k < boy; k++) u += static_cast<char>('0' + rastgele() % 10);
        u.insert(rastgele() % u.size(), ".");
        u += "e";
        u += std::to_string(static_cast<int>(rastgele() % 660) - 330);
        kaydet(std::to_string(bite(std::strtod(u.c_str(), nullptr))));
    }

    const char* const tam[] = {"0", "-0", "42", "-42", " 7", "+7", "9223372036854775807", "9223372036854775808", "-9223372036854775808", "-9223372036854775809", "18446744073709551615", "18446744073709551616", "z", "12z", ""};
    for (const char* const s : tam) {
        char* son;
        const long long a = std::strtoll(s, &son, 10);
        kaydet(std::to_string(a) + " " + std::to_string(son - s));
        const unsigned long long b = std::strtoull(s, &son, 10);
        kaydet(std::to_string(b) + " " + std::to_string(son - s));
        // Taşanlar özete girmez: atoi'de tanımsız, MinGW'nin strtoull'u da standarda uymuyor.
        if (std::string_view(s).size() <= 9) {
            const unsigned long long c = std::strtoull(s, &son, 16);
            kaydet(std::to_string(c) + " " + std::to_string(son - s));
            kaydet(std::to_string(std::atoi(s)));
        }
    }
#ifndef YERLI_SINAMA
    ADIM(std::strtoull("18446744073709551616", nullptr, 10) == ~0ull);
    ADIM(std::strtoull("-18446744073709551616", nullptr, 10) == ~0ull);
    ADIM(std::strtoull("18446744073709551615", nullptr, 16) == ~0ull);
#endif
    kaydet(std::to_string(std::strtoull("0xFF", nullptr, 16)));
    kaydet(std::to_string(std::strtoull("0b11", nullptr, 2)));
    kaydet(std::to_string(std::strtoull("1011", nullptr, 2)));
    kaydet(std::to_string(std::strtoul("7f", nullptr, 16)));

    const auto istisna_adi = [](auto f) -> std::string {
        try {
            size_t k = 0;
            const auto d = f(k);
            return std::to_string(d) + " " + std::to_string(k);
        } catch (const std::invalid_argument&) {
            return "gecersiz";
        } catch (const std::out_of_range&) {
            return "tasma";
        }
    };
    for (const char* const s : {"12", " 12x", "x", "", "9223372036854775807", "9223372036854775808", "-9223372036854775808"}) {
        kaydet(istisna_adi([&](size_t& k) { return std::stoll(s, &k); }));
    }
    for (const char* const s : {"1.5", " 2.5x", "x", "", "1e400", "1e5", "inf"}) {
        kaydet(istisna_adi([&](size_t& k) { return std::stod(s, &k); }));
    }
    for (const long long d : {0ll, -1ll, 1234567890123ll, -9223372036854775807ll - 1, 9223372036854775807ll}) kaydet(std::to_string(d));
}

// Kaç kopya, kaç taşıma, kaç yıkım: kapların nesne ömrünü doğru yürüttüğünü özetler.
struct Sayac {
    static inline long kuruldu = 0, kopya = 0, tasima = 0, yikildi = 0;
    int d;
    explicit Sayac(int x = 0) : d(x) { kuruldu++; }
    Sayac(const Sayac& o) : d(o.d) { kopya++; }
    Sayac(Sayac&& o) noexcept : d(o.d) { tasima++; o.d = -1; }
    Sayac& operator=(const Sayac& o) { d = o.d; return *this; }
    Sayac& operator=(Sayac&& o) noexcept { d = o.d; o.d = -1; return *this; }
    ~Sayac() { yikildi++; }
    bool operator==(const Sayac& o) const { return d == o.d; }
};

void dizeler()
{
    std::string s;
    ADIM(s.empty() && s.size() == 0 && s.c_str()[0] == 0);
    for (int i = 0; i < 100; i++) {
        s += static_cast<char>('a' + i % 26);
        ADIM(s.c_str()[s.size()] == 0);
    }
    kaydet(s);
    std::string kopya = s;
    std::string tasinan = std::move(kopya);
    ADIM(tasinan == s);
    ADIM(kopya.empty());    // SSO'da da taşınan boşaldı varsayımı testte: iki kütüphanede de böyle
    s += s;     // kendine ekleme: büyürken kendi eski belleğini okuyor
    ADIM(s.size() == 200 && s.substr(100, 100) == tasinan);
    s.assign(s.c_str() + 150, 50);      // kendi içinden atama
    kaydet(s);
    std::string kisa = "kisa";
    std::string uzun(40, 'x');
    std::swap(kisa, uzun);
    ADIM(kisa.size() == 40 && uzun == "kisa");
    kaydet(kisa + "|" + uzun + '|' + "son");
    kaydet("on" + uzun);
    kaydet('c' + uzun);

    std::string t = "merhaba dunya merhaba";
    kaydet(std::to_string(t.find("merhaba")));
    kaydet(std::to_string(t.find("merhaba", 1)));
    kaydet(std::to_string(t.find("yok")));
    kaydet(std::to_string(t.rfind("merhaba")));
    kaydet(std::to_string(t.rfind("merhaba", 13)));
    kaydet(std::to_string(t.find('d')));
    kaydet(std::to_string(t.find_first_of("xyd")));
    kaydet(std::to_string(t.find_first_not_of("merhab")));
    kaydet(std::to_string(t.find_last_of("dm")));
    kaydet(std::to_string(t.find_last_not_of("abmer")));
    kaydet(t.substr(8, 5));
    kaydet(t.substr(14));
    std::string d = t;
    d.erase(7, 6);
    kaydet(d);
    d.insert(7, " buyuk");
    kaydet(d);
    d.replace(0, 7, "selam");
    kaydet(d);
    d.erase(d.begin());
    kaydet(d);
    d.resize(5);
    kaydet(d);
    d.resize(8, 'z');
    kaydet(d);
    d.pop_back();
    kaydet(d);
    d.clear();
    ADIM(d.empty() && d.c_str()[0] == 0);
    ADIM(t.compare("merhaba") > 0);
    ADIM(t.compare(0, 7, "merhaba") == 0);
    ADIM(std::string("a") < std::string("b"));
    ADIM(std::string("a") < std::string("aa"));
    ADIM(std::string("\xC3") > std::string("a"));   // işaretsiz karşılaştırma
    bool yakalandi = false;
    try {
        (void)t.substr(99);
    } catch (const std::out_of_range&) {
        yakalandi = true;
    }
    ADIM(yakalandi);
    yakalandi = false;
    try {
        (void)t.at(99);
    } catch (const std::out_of_range&) {
        yakalandi = true;
    }
    ADIM(yakalandi);

    std::string_view v = t;
    v.remove_prefix(8);
    kaydet(std::string(v.substr(0, 5)));
    ADIM(v.starts_with("dunya") && v.ends_with("merhaba"));
    static_assert(std::string_view("abc").size() == 3);
    static_assert(std::string_view("abc").find('c') == 2);
    static_assert(std::string_view("abcd").substr(1, 2) == std::string_view("bc"));

    std::string e;
    for (auto i = t.rbegin(); i != t.rend(); ++i) e += *i;
    kaydet(e);
    std::string aralik(t.begin() + 2, t.begin() + 6);
    kaydet(aralik);
    kaydet(std::string(std::string_view("gorunum")));
}

void vektorler()
{
    const long once = Sayac::kuruldu + Sayac::kopya + Sayac::tasima - Sayac::yikildi;
    {
        std::vector<Sayac> v;
        for (int i = 0; i < 100; i++) v.emplace_back(i);
        ADIM(v.size() == 100 && v[57].d == 57);
        // Büyürken kendi elemanı: yeni blok açılınca eskileri taşımadan önce kopyalanmalı.
        while (v.size() < v.capacity()) v.emplace_back(1);
        v.push_back(v[0]);
        ADIM(v.back().d == 0);
        v.resize(100);
        v.push_back(v[0]);
        ADIM(v.back().d == 0);
        v.erase(v.begin() + 10);
        ADIM(v[10].d == 11 && v.size() == 100);
        v.erase(v.begin() + 20, v.begin() + 30);
        ADIM(v[20].d == 31 && v.size() == 90);
        std::vector<Sayac> k = v;
        ADIM(k == v);
        std::vector<Sayac> t = std::move(k);
        ADIM(t == v);
        t.resize(10);
        ADIM(t.size() == 10);
        t.clear();
        ADIM(t.empty());
    }
    ADIM(Sayac::kuruldu + Sayac::kopya + Sayac::tasima - Sayac::yikildi == once);

    std::vector<int> a = {5, 3, 8, 1, 9, 2};
    std::vector<int> b(a.begin() + 1, a.end());
    a.insert(a.begin() + 2, 77);
    a.insert(a.begin() + 1, b.begin(), b.begin() + 2);
    std::string m;
    for (const int d : a) m += std::to_string(d) + ",";
    kaydet(m);
    std::vector<int> s(1000);
    for (auto& d : s) d = static_cast<int>(rastgele() % 500);
    std::sort(s.begin(), s.end());
    ADIM(std::is_sorted(s.begin(), s.end()));
    ADIM(std::binary_search(s.begin(), s.end(), s[321]));
    kaydet(std::to_string(std::upper_bound(s.begin(), s.end(), 250) - s.begin()));
    kaydet(std::to_string(std::lower_bound(s.begin(), s.end(), 250) - s.begin()));
    std::sort(s.begin(), s.end(), [](int x, int y) { return x > y; });
    ADIM(s[0] >= s[1] && s[998] >= s[999]);
    kaydet(std::to_string(std::count(s.begin(), s.end(), 7)));
    std::reverse(s.begin(), s.end());
    ADIM(s[0] <= s[1]);
    const auto son = std::remove(s.begin(), s.end(), s[0]);
    s.erase(son, s.end());
    kaydet(std::to_string(s.size()));
    kaydet(std::to_string(std::find(s.begin(), s.end(), s[17]) - s.begin()));
    kaydet(std::to_string(std::min(3, 4)) + std::to_string(std::max(3, 4)));
    std::array<int, 4> dizi = {4, 3, 2, 1};
    std::sort(dizi.begin(), dizi.end());
    ADIM(dizi[0] == 1 && dizi.size() == 4);
    bool yakalandi = false;
    try {
        (void)a.at(999);
    } catch (const std::out_of_range&) {
        yakalandi = true;
    }
    ADIM(yakalandi);
}

void tablolar()
{
    std::unordered_map<std::string, int> m;
    for (int i = 0; i < 5000; i++) m["anahtar" + std::to_string(i)] = i;
    ADIM(m.size() == 5000);
    int* dugum = &m["anahtar123"];
    for (int i = 5000; i < 20000; i++) m["anahtar" + std::to_string(i)] = i;
    ADIM(dugum == &m["anahtar123"]);    // yeniden karmada düğüm yerinde
    for (int i = 0; i < 20000; i += 2) ADIM(m.erase("anahtar" + std::to_string(i)) == 1);
    ADIM(m.erase("yok") == 0);
    ADIM(m.size() == 10000);
    ADIM(m.find("anahtar2") == m.end() && m.count("anahtar3") == 1);
    ADIM(m.at("anahtar3") == 3);
    long toplam = 0;
    size_t adet = 0;
    for (const auto& [a, d] : m) {
        (void)a;
        toplam += d;
        adet++;
    }
    ADIM(adet == m.size());
    kaydet(std::to_string(toplam));
    bool yakalandi = false;
    try {
        (void)m.at("yok");
    } catch (const std::out_of_range&) {
        yakalandi = true;
    }
    ADIM(yakalandi);
    auto k = m;
    ADIM(k.size() == m.size() && k.at("anahtar5") == 5);
    k.clear();
    ADIM(k.empty() && k.begin() == k.end() && m.size() == 10000);
    const auto [i, eklendi] = m.emplace("taze", 9);
    ADIM(eklendi && i->second == 9);
    const auto [i2, eklendi2] = m.emplace("taze", 10);
    ADIM(!eklendi2 && i2->second == 9);

    std::unordered_map<const int*, int> g;
    const int a = 1, b = 2;
    g[&a] = 1;
    g[&b] = 2;
    ADIM(g.at(&a) == 1 && g.at(&b) == 2);
    std::unordered_map<std::string, int> bos;
    ADIM(bos.find("x") == bos.end() && bos.erase("x") == 0 && bos.begin() == bos.end());
}

struct Taban {
    virtual ~Taban() = default;
    virtual int ne() const { return 1; }
};
struct Tureyen : Taban {
    int ne() const override { return 2; }
    int ek = 7;
};
struct Paylasilan : std::enable_shared_from_this<Paylasilan> {
    std::shared_ptr<Paylasilan> ben() { return shared_from_this(); }
};

void isaretciler()
{
    const long once = Sayac::kuruldu + Sayac::kopya + Sayac::tasima - Sayac::yikildi;
    {
        auto u = std::make_unique<Sayac>(5);
        ADIM(u->d == 5 && static_cast<bool>(u));
        auto u2 = std::move(u);
        ADIM(!u && u2->d == 5);
        u2.reset();
        ADIM(!u2);

        auto s = std::make_shared<Sayac>(6);
        ADIM(s.use_count() == 1);
        std::shared_ptr<Sayac> s2 = s;
        ADIM(s.use_count() == 2 && s2.get() == s.get());
        std::weak_ptr<Sayac> z = s;
        ADIM(!z.expired() && z.lock()->d == 6);
        s.reset();
        ADIM(s2.use_count() == 1);
        s2.reset();
        ADIM(z.expired() && !z.lock());
    }
    ADIM(Sayac::kuruldu + Sayac::kopya + Sayac::tasima - Sayac::yikildi == once);

    std::shared_ptr<Taban> t = std::make_shared<Tureyen>();
    ADIM(t->ne() == 2);
    auto d = std::dynamic_pointer_cast<Tureyen>(t);
    ADIM(d && d->ek == 7 && t.use_count() == 2);
    ADIM(!std::dynamic_pointer_cast<Paylasilan>(std::shared_ptr<Paylasilan>()));
    auto p = std::make_shared<Paylasilan>();
    ADIM(p->ben() == p);
    ADIM(p.use_count() == 1);
    std::shared_ptr<Taban> bos;
    ADIM(!bos && bos.use_count() == 0);
    bos = t;
    ADIM(bos == t && t.use_count() == 3);
}

// Değerin türlerini yorumlayıcıdaki gibi: bool/int64/double seçimi P0608'e uymalı.
using Deger = std::variant<std::monostate, bool, int64_t, double, std::shared_ptr<std::string>, std::string>;

int kac_kez = 0;
int say_ve_don(int x)
{
    kac_kez++;
    return x;
}

void degerler()
{
    Deger d;
    ADIM(d.index() == 0 && std::holds_alternative<std::monostate>(d));
    d = true;
    ADIM(d.index() == 1 && std::get<bool>(d));
    d = static_cast<int64_t>(5);
    ADIM(d.index() == 2 && std::get<int64_t>(d) == 5);
    d = 2.5;
    ADIM(d.index() == 3 && *std::get_if<double>(&d) == 2.5);
    ADIM(std::get_if<bool>(&d) == nullptr);
    d = std::make_shared<std::string>("paylasim");
    ADIM(d.index() == 4);
    const Deger k = d;
    ADIM(std::get<std::shared_ptr<std::string>>(k).use_count() == 2);
    d = std::string("metin");
    ADIM(std::get<std::shared_ptr<std::string>>(k).use_count() == 1);
    ADIM(std::get<std::string>(d) == "metin");
    Deger t = std::move(d);
    ADIM(std::get<std::string>(t) == "metin");
    bool yakalandi = false;
    try {
        (void)std::get<double>(t);
    } catch (const std::bad_variant_access&) {
        yakalandi = true;
    }
    ADIM(yakalandi);
    const auto ne = [](const Deger& v) {
        return std::visit([](const auto& x) -> std::string {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, bool>) return x ? "dogru" : "yanlis";
            else if constexpr (std::is_same_v<T, int64_t>) return "tam " + std::to_string(x);
            else if constexpr (std::is_same_v<T, double>) return "ondalik " + std::to_string(x);
            else if constexpr (std::is_same_v<T, std::string>) return "metin " + x;
            else if constexpr (std::is_same_v<T, std::monostate>) return "bos";
            else return "paylasim " + *x;
        }, v);
    };
    for (const Deger& v : {Deger(), Deger(true), Deger(static_cast<int64_t>(3)), Deger(1.5), Deger(std::string("s")), Deger(std::make_shared<std::string>("p"))}) kaydet(ne(v));

#ifndef YERLI_SINAMA
    // Atanan değer eskinin içinde yaşıyor: yıkıcı onu bozar, kopya önce alınmalı. Standart
    // bunu istemez (emplace önce yıkar, libstdc++ burada düşer); bu kütüphanenin sözü.
    struct Boz {
        std::string s;
        ~Boz() { s = "bozuldu"; }
    };
    std::variant<int, std::shared_ptr<Boz>, Boz> ic = std::make_shared<Boz>(Boz{"saglam"});
    ic = *std::get<std::shared_ptr<Boz>>(ic);
    ADIM(ic.index() == 2 && std::get<Boz>(ic).s == "saglam");
#endif

    // P0608: metin bool'a dönüşebilir ama seçilen string olmalı; int de bool'a daralmaz.
    std::variant<bool, std::string> secim = "metin";
    ADIM(secim.index() == 1);
    secim = true;
    ADIM(secim.index() == 0);
    std::variant<bool, int64_t, double> sayi = 5;
    ADIM(sayi.index() == 1);

    // Kendi içinden atama: içteki değer, dışını yıkmadan önce alınmalı.
    using Liste = std::vector<std::variant<int64_t, std::shared_ptr<int>>>;
    Liste l = {static_cast<int64_t>(1), std::make_shared<int>(2)};
    l[0] = l[1];
    ADIM(l[0].index() == 1 && *std::get<std::shared_ptr<int>>(l[0]) == 2);

    std::optional<int> o;
    ADIM(!o && !o.has_value());
    o = 4;
    ADIM(o && *o == 4 && o.value() == 4);
    o = std::nullopt;
    ADIM(!o);
    ADIM(o.value_or(9) == 9);
    std::optional<std::string> os = std::string("uzun bir metin uzun bir metin");
    auto os2 = os;
    ADIM(*os2 == *os && os2->size() == os->size());
    auto os3 = std::move(os);
    ADIM(*os3 == *os2);
    const auto bul = [](bool var) -> std::optional<std::string> {
        if (var) return "bulundu";
        return std::nullopt;
    };
    ADIM(bul(true).value() == "bulundu" && !bul(false));

    std::function<int(int)> f;
    ADIM(!f);
    f = [](int x) { return x + 1; };
    ADIM(f && f(1) == 2);
    int kat = 3;
    std::function<int(int)> g = [kat](int x) { return x * kat; };
    auto h = g;
    ADIM(h(2) == 6);
    f = std::move(g);
    ADIM(f(3) == 9);
    f = say_ve_don;
    ADIM(f(7) == 7 && kac_kez == 1);
    std::function<std::string(std::vector<std::string>&)> b = [p = std::make_shared<int>(1)](std::vector<std::string>& v) {
        v.push_back(std::to_string(*p));
        return v.back();
    };
    std::vector<std::string> arg;
    ADIM(b(arg) == "1" && arg.size() == 1);
    bool bos_yakalandi = false;
    try {
        std::function<void()> yok;
        yok();
    } catch (const std::bad_function_call&) {
        bos_yakalandi = true;
    }
    ADIM(bos_yakalandi);
    const auto [ilk, ikinci] = std::make_pair(1, std::string("iki"));
    ADIM(ilk == 1 && ikinci == "iki");
}

// Tablo: Python 3 math (x87'den bağımsız), %.17g. En çok 2 ULP.
#define F1(ad) static_cast<double (*)(double)>(std::ad)
struct Mat {
    double (*f)(double);
    double x, sonuc;
};
const Mat mat_tablo[] = {
    {F1(sin), 0.5, 0.47942553860420301},
    {F1(sin), 1, 0.8414709848078965},
    {F1(sin), 2, 0.90929742682568171},
    {F1(sin), 3, 0.14112000805986721},
    {F1(sin), 3.1415926535897931, 1.2246467991473532e-16},
    {F1(sin), 1.5707963267948966, 1},
    {F1(sin), 0.78539816339744828, 0.70710678118654757},
    {F1(sin), 4.7123889803846897, -1},
    {F1(sin), 100, -0.50636564110975879},
    {F1(sin), 1000, 0.82687954053200252},
    {F1(sin), 1000000, -0.34999350217129294},
    {F1(sin), 1000000000, 0.54584344944869956},
    {F1(sin), -0.10000000000000001, -0.099833416646828155},
    {F1(sin), -2.5, -0.59847214410395644},
    {F1(sin), 1e-10, 1e-10},
    {F1(sin), 22, -0.0088513092904038762},
    {F1(sin), 355, -3.0144353359488451e-05},
    {F1(cos), 0.5, 0.87758256189037276},
    {F1(cos), 1, 0.54030230586813977},
    {F1(cos), 2, -0.41614683654714241},
    {F1(cos), 3, -0.98999249660044542},
    {F1(cos), 3.1415926535897931, -1},
    {F1(cos), 1.5707963267948966, 6.123233995736766e-17},
    {F1(cos), 0.78539816339744828, 0.70710678118654757},
    {F1(cos), 4.7123889803846897, -1.8369701987210297e-16},
    {F1(cos), 100, 0.86231887228768389},
    {F1(cos), 1000, 0.56237907629070294},
    {F1(cos), 1000000, 0.93675212753314474},
    {F1(cos), 1000000000, 0.83788718136390239},
    {F1(cos), -0.10000000000000001, 0.99500416527802582},
    {F1(cos), -2.5, -0.8011436155469337},
    {F1(cos), 1e-10, 1},
    {F1(cos), 22, -0.99996082639463713},
    {F1(cos), 355, -0.99999999954565899},
    {F1(tan), 0.5, 0.54630248984379048},
    {F1(tan), 1, 1.5574077246549023},
    {F1(tan), 2, -2.1850398632615189},
    {F1(tan), 3, -0.1425465430742778},
    {F1(tan), 3.1415926535897931, -1.2246467991473532e-16},
    {F1(tan), 1.5707963267948966, 16331239353195370},
    {F1(tan), 0.78539816339744828, 0.99999999999999989},
    {F1(tan), 4.7123889803846897, 5443746451065123},
    {F1(tan), 100, -0.58721391515692911},
    {F1(tan), 1000, 1.4703241557027185},
    {F1(tan), 1000000, -0.37362445398759903},
    {F1(tan), 1000000000, 0.65145220214514132},
    {F1(tan), -0.10000000000000001, -0.10033467208545055},
    {F1(tan), -2.5, 0.7470222972386602},
    {F1(tan), 1e-10, 1e-10},
    {F1(tan), 22, 0.0088516560416844609},
    {F1(tan), 355, 3.0144353373184265e-05},
    {F1(exp), 1, 2.7182818284590451},
    {F1(exp), -1, 0.36787944117144233},
    {F1(exp), 0.5, 1.6487212707001282},
    {F1(exp), 10, 22026.465794806718},
    {F1(exp), 100, 2.6881171418161356e+43},
    {F1(exp), 700, 1.0142320547350045e+304},
    {F1(exp), -700, 9.8596765437597708e-305},
    {F1(exp), 709.70000000000005, 1.6549840276802644e+308},
    {F1(exp), 1e-10, 1.0000000001},
    {F1(exp), -745, 4.9406564584124654e-324},
    {F1(log), 2, 0.69314718055994529},
    {F1(log), 10, 2.3025850929940459},
    {F1(log), 0.5, -0.69314718055994529},
    {F1(log), 1e-300, -690.77552789821368},
    {F1(log), 1.0000000000000001e+300, 690.77552789821368},
    {F1(log), 1.0000001000000001, 9.9999995058387044e-08},
    {F1(log), 4.9406564584124654e-324, -744.44007192138122},
    {F1(log), 1.7976931348623157e+308, 709.78271289338397},
    {F1(atan), 0.5, 0.46364760900080609},
    {F1(atan), 1, 0.78539816339744828},
    {F1(atan), -1, -0.78539816339744828},
    {F1(atan), 10000000000, 1.5707963266948965},
    {F1(atan), 1e-10, 1e-10},
    {F1(atan), 3, 1.2490457723982544},
    {nullptr, 0, 0},
};

int64_t ulp_farki(double a, double b)
{
    const auto ia = static_cast<int64_t>(bite(a)), ib = static_cast<int64_t>(bite(b));
    if ((ia < 0) != (ib < 0)) return a == b ? 0 : 1000000;
    return ia > ib ? ia - ib : ib - ia;
}

void matematik()
{
    // Yerli derlemede atlanır: MinGW'nin libm'i fsin kullanır, sin(pi/2) tablodan sapar.
#ifndef YERLI_SINAMA
    for (const Mat* m = mat_tablo; m->f; m++) {
        const double r = m->f(m->x);
        if (ulp_farki(r, m->sonuc) > 2) {
            std::cout << "std_sinama: matematik " << g_bicim(m->x, 17) << " -> " << g_bicim(r, 17) << ", beklenen " << g_bicim(m->sonuc, 17) << '\n';
            kalan_hata++;
        }
    }
#endif
    // Özel değerler: standardın tanımı (C99 Ek F), ULP değil birebir.
    const double s = __builtin_inf(), n = __builtin_nan("");
    ADIM(std::pow(2.0, 10.0) == 1024.0);
    ADIM(std::pow(10.0, 15.0) == 1e15);
    ADIM(std::pow(10.0, -3.0) == 1e-3);
    ADIM(std::pow(0.0, 0.0) == 1.0);
    ADIM(std::pow(n, 0.0) == 1.0);
    ADIM(std::pow(1.0, n) == 1.0);
    ADIM(std::isnan(std::pow(-8.0, 1.0 / 3.0)));
    ADIM(std::pow(-2.0, 3.0) == -8.0);
    ADIM(std::pow(-2.0, 2.0) == 4.0);
    ADIM(std::pow(0.0, -1.0) == s);
    ADIM(std::pow(-0.0, -1.0) == -s);
    ADIM(std::pow(2.0, s) == s);
    ADIM(std::pow(0.5, s) == 0.0);
    ADIM(std::pow(-1.0, s) == 1.0);
    ADIM(std::pow(s, -1.0) == 0.0);
    ADIM(std::pow(-s, 3.0) == -s);
    ADIM(std::pow(2.0, 1024.0) == s);
    ADIM(std::pow(2.0, -1074.0) == 5e-324);
    ADIM(std::pow(2.0, -1080.0) == 0.0);
    ADIM(std::sqrt(4.0) == 2.0);
    ADIM(std::sqrt(2.0) == 1.4142135623730951);
    ADIM(std::isnan(std::sqrt(-1.0)));
    ADIM(std::sqrt(s) == s);
    ADIM(std::floor(2.5) == 2.0 && std::floor(-2.5) == -3.0 && std::floor(-0.0) == 0.0 && std::signbit(std::floor(-0.0)));
    ADIM(std::ceil(2.5) == 3.0 && std::ceil(-2.5) == -2.0 && std::signbit(std::ceil(-0.5)));
    ADIM(std::floor(1e300) == 1e300 && std::floor(s) == s && std::isnan(std::floor(n)));
    ADIM(std::floor(4503599627370497.0) == 4503599627370497.0);
    ADIM(std::fabs(-2.5) == 2.5 && !std::signbit(std::fabs(-0.0)));
    ADIM(std::fmod(7.5, 2.0) == 1.5 && std::fmod(-7.5, 2.0) == -1.5 && std::fmod(7.5, -2.0) == 1.5);
    ADIM(std::signbit(std::fmod(-6.0, 3.0)) && std::fmod(-6.0, 3.0) == 0.0);
    ADIM(std::isnan(std::fmod(1.0, 0.0)) && std::isnan(std::fmod(s, 1.0)) && std::fmod(1.0, s) == 1.0);
    ADIM(std::fmod(1e300, 7.0) == 3.0 || std::fmod(1e300, 7.0) < 7.0);
    ADIM(std::exp(0.0) == 1.0 && std::exp(1000.0) == s && std::exp(-1000.0) == 0.0 && std::exp(-s) == 0.0 && std::exp(s) == s);
    ADIM(std::log(1.0) == 0.0 && std::log(0.0) == -s && std::isnan(std::log(-1.0)) && std::log(s) == s);
    ADIM(std::sin(0.0) == 0.0 && std::signbit(std::sin(-0.0)) && std::isnan(std::sin(s)));
    ADIM(std::cos(0.0) == 1.0 && std::isnan(std::cos(s)));
    ADIM(std::tan(0.0) == 0.0 && std::isnan(std::tan(s)));
    ADIM(std::atan2(0.0, -1.0) == 3.141592653589793 && std::atan2(-0.0, -1.0) == -3.141592653589793);
    ADIM(std::atan2(1.0, 0.0) == 1.5707963267948966 && std::atan2(0.0, 1.0) == 0.0);
    ADIM(std::atan2(s, s) == 0.7853981633974483);
    ADIM(std::isnan(std::atan2(n, 1.0)));
    ADIM(std::isnan(n) && !std::isnan(s) && std::isinf(-s) && !std::isinf(1.0) && std::isfinite(1.0) && !std::isfinite(n));
}

void metin_akislari()
{
    std::ostringstream s;
    s << "a" << 1 << ' ' << -2L << ' ' << 3UL << ' ' << 2.5 << ' ' << std::string("metin") << ' ' << std::string_view("gorunum") << true;
    kaydet(s.str());
    s.str("");
    s << "yeni";
    kaydet(s.str());
    std::ostringstream u;
    u << std::string(5000, 'u');
    ADIM(u.str().size() == 5000);
    std::cout << "cikti" << ' ' << 12 << '\n';
    std::cout << std::string(3000, '-') << std::endl;
    std::cout << "Yıldırım\n" << std::flush;
#ifndef YERLI_SINAMA
    std::ifstream yok("olmayan.rai", std::ios::binary);
    ADIM(!yok);
#endif
}

void tuketim()
{
#ifndef YERLI_SINAMA
    // Her alt sınamadan sonra öbek düz: kütüphane sızdırmıyor.
    const uint64_t c = obek_canli();
    for (int i = 0; i < 50; i++) {
        std::string s(1000, 'a');
        std::vector<std::string> v(50, s);
        std::unordered_map<std::string, std::shared_ptr<std::string>> m;
        for (const auto& d : v) m[d + std::to_string(m.size())] = std::make_shared<std::string>(d);
        std::function<int()> f = [m] { return static_cast<int>(m.size()); };
        ADIM(f() == 2 || f() > 0);
    }
    ADIM(obek_canli() == c);
#endif
}

} // namespace

#ifdef YERLI_SINAMA
int main()
#else
extern "C" long ana(long, char**)
#endif
{
    sayi_bicimleri();
    metinden_sayi();
    dizeler();
    vektorler();
    tablolar();
    isaretciler();
    degerler();
    matematik();
    metin_akislari();
    tuketim();

    std::ostringstream o;
    o << ozet;
    std::cout << "std_sinama: ozet " << o.str() << '\n';
    if (ozet != BEKLENEN) {
        std::cout << "std_sinama: ozet beklenenden farkli\n";
        return 1;
    }
    if (kalan_hata) return 2;
    std::cout << "std_sinama: tamam";     // satır sonu yok: çıkışta boşaltılmalı
    return 0;
}
