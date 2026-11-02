// RTTI: derleyicinin ürettiği tür tanımlarının sınıfları (Itanium C++ ABI 2.9.5) ve
// dynamic_cast. Yerleşim ABI'ye ait: derleyici bu nesneleri kendisi doldurur, biz
// yalnızca sanal tablolarını ve gezen kodu veririz.
#include <stddef.h>
#include <stdint.h>
#include <typeinfo>

#include "../rt/raiden.hpp"
#include "tur_ic.hpp"

namespace std {

type_info::~type_info() {}
bad_cast::~bad_cast() {}
const char* bad_cast::what() const noexcept { return "std::bad_cast"; }
bad_typeid::~bad_typeid() {}
const char* bad_typeid::what() const noexcept { return "std::bad_typeid"; }

} // namespace std

namespace __cxxabiv1 {

enum class Tur { Diger, Islev, Sinif, TekTaban, CokTaban, Isaretci };

class __shim_type_info : public std::type_info {
public:
    ~__shim_type_info() override;
    virtual Tur tur() const { return Tur::Diger; }
};
__shim_type_info::~__shim_type_info() {}

// Bu sınıfın anahtar işlevi derlenince clang temel türlerin (_ZTIi, _ZTIPKc...)
// tanımlarını da buraya üretir; başka türlü bu tanımları bağlayacak yer yok.
class __fundamental_type_info : public __shim_type_info {
public:
    ~__fundamental_type_info() override;
};
__fundamental_type_info::~__fundamental_type_info() {}

class __array_type_info : public __shim_type_info {
public:
    ~__array_type_info() override;
};
__array_type_info::~__array_type_info() {}

class __function_type_info : public __shim_type_info {
public:
    ~__function_type_info() override;
    Tur tur() const override { return Tur::Islev; }
};
__function_type_info::~__function_type_info() {}

class __enum_type_info : public __shim_type_info {
public:
    ~__enum_type_info() override;
};
__enum_type_info::~__enum_type_info() {}

class __class_type_info : public __shim_type_info {
public:
    ~__class_type_info() override;
    Tur tur() const override { return Tur::Sinif; }
};
__class_type_info::~__class_type_info() {}

class __si_class_type_info : public __class_type_info {
public:
    ~__si_class_type_info() override;
    Tur tur() const override { return Tur::TekTaban; }
    const __class_type_info* __base_type;
};
__si_class_type_info::~__si_class_type_info() {}

struct __base_class_type_info {
    const __class_type_info* __base_type;
    long __offset_flags;
    enum { SANAL = 1, ACIK = 2, OFS_KAYMA = 8 };
};

class __vmi_class_type_info : public __class_type_info {
public:
    ~__vmi_class_type_info() override;
    Tur tur() const override { return Tur::CokTaban; }
    unsigned __flags;
    unsigned __base_count;
    __base_class_type_info __base_info[1];
};
__vmi_class_type_info::~__vmi_class_type_info() {}

class __pbase_type_info : public __shim_type_info {
public:
    ~__pbase_type_info() override;
    unsigned __flags;
    const std::type_info* __pointee;
    enum { KONST = 1, UCUCU = 2, KISITLI = 4 };
};
__pbase_type_info::~__pbase_type_info() {}

class __pointer_type_info : public __pbase_type_info {
public:
    ~__pointer_type_info() override;
    Tur tur() const override { return Tur::Isaretci; }
};
__pointer_type_info::~__pointer_type_info() {}

class __pointer_to_member_type_info : public __pbase_type_info {
public:
    ~__pointer_to_member_type_info() override;
    const __class_type_info* __context;
};
__pointer_to_member_type_info::~__pointer_to_member_type_info() {}

namespace {

Tur tur_of(const std::type_info* t) { return static_cast<const __shim_type_info*>(t)->tur(); }

bool sinif_mi(const std::type_info* t)
{
    const Tur k = tur_of(t);
    return k == Tur::Sinif || k == Tur::TekTaban || k == Tur::CokTaban;
}

// Bütün alt nesneleri gezer: f(tür, adres, yol public mi). Sanal tabanın konumu
// nesnenin kendi sanal tablosundadır; aynı sanal taban birden çok kez gezilebilir,
// çağıranlar adresleri karşılaştırır.
template <typename F>
void gez(const __class_type_info* t, char* adres, bool acik, F& f)
{
    f(t, adres, acik);
    if (t->tur() == Tur::TekTaban) {
        gez(static_cast<const __si_class_type_info*>(t)->__base_type, adres, acik, f);
    } else if (t->tur() == Tur::CokTaban) {
        const auto* v = static_cast<const __vmi_class_type_info*>(t);
        for (unsigned i = 0; i < v->__base_count; i++) {
            const __base_class_type_info& b = v->__base_info[i];
            long ofs = b.__offset_flags >> __base_class_type_info::OFS_KAYMA;
            if (b.__offset_flags & __base_class_type_info::SANAL) {
                const char* tablo = *reinterpret_cast<const char* const*>(adres);
                ofs = *reinterpret_cast<const long*>(tablo + ofs);
            }
            gez(b.__base_type, adres + ofs, acik && (b.__offset_flags & __base_class_type_info::ACIK), f);
        }
    }
}

// t içinde, public yoldan, tek adreste duran hedef; yoksa ya da belirsizse null.
char* acik_taban(const __class_type_info* t, char* nesne, const __class_type_info* hedef)
{
    char* bulunan = nullptr;
    bool belirsiz = false;
    auto f = [&](const __class_type_info* k, char* a, bool acik) {
        if (k != hedef || !acik) return;
        if (bulunan && bulunan != a) belirsiz = true;
        bulunan = a;
    };
    gez(t, nesne, true, f);
    return belirsiz ? nullptr : bulunan;
}

} // namespace

extern "C" void* __dynamic_cast(const void* alt, const __class_type_info* kaynak, const __class_type_info* hedef, ptrdiff_t)
{
    // Sanal tablo: [-2] en türemiş nesneye uzaklık, [-1] onun türü.
    const auto* tablo = *static_cast<const long* const*>(alt);
    char* en_turemis = const_cast<char*>(static_cast<const char*>(alt)) + tablo[-2];
    const auto* tur = reinterpret_cast<const __class_type_info*>(tablo[-1]);
    char* const kaynak_adres = const_cast<char*>(static_cast<const char*>(alt));

    // Aşağı: kaynağı bu adreste public taban olarak içeren tek hedef alt nesne.
    char* bulunan = nullptr;
    bool belirsiz = false;
    auto hedefler = [&](const __class_type_info* k, char* a, bool) {
        if (k != hedef) return;
        bool iceriyor = false;
        auto ic = [&](const __class_type_info* k2, char* a2, bool acik) {
            if (k2 == kaynak && a2 == kaynak_adres && acik) iceriyor = true;
        };
        gez(k, a, true, ic);
        if (!iceriyor) return;
        if (bulunan && bulunan != a) belirsiz = true;
        bulunan = a;
    };
    gez(tur, en_turemis, true, hedefler);
    if (belirsiz) return nullptr;
    if (bulunan) return bulunan;

    // Çapraz: kaynak en türemişte public ise, tek public hedefe geçilir.
    bool kaynak_acik = false;
    auto kaynak_ara = [&](const __class_type_info* k, char* a, bool acik) {
        if (k == kaynak && a == kaynak_adres && acik) kaynak_acik = true;
    };
    gez(tur, en_turemis, true, kaynak_ara);
    return kaynak_acik ? acik_taban(tur, en_turemis, hedef) : nullptr;
}

extern "C" [[noreturn]] void __cxa_bad_cast() { throw std::bad_cast(); }
extern "C" [[noreturn]] void __cxa_bad_typeid() { throw std::bad_typeid(); }

} // namespace __cxxabiv1

namespace __raiden_tur {

using namespace __cxxabiv1;

bool isaretci_mi(const std::type_info* t) { return tur_of(t) == Tur::Isaretci; }

bool esle(const std::type_info* yakalayan, const std::type_info* atilan, void*& nesne)
{
    if (yakalayan == atilan) return true;

    if (sinif_mi(yakalayan) && sinif_mi(atilan)) {
        char* a = acik_taban(static_cast<const __class_type_info*>(atilan), static_cast<char*>(nesne), static_cast<const __class_type_info*>(yakalayan));
        if (!a) return false;
        nesne = a;
        return true;
    }

    if (tur_of(yakalayan) == Tur::Isaretci && tur_of(atilan) == Tur::Isaretci) {
        const auto* y = static_cast<const __pbase_type_info*>(yakalayan);
        const auto* a = static_cast<const __pbase_type_info*>(atilan);
        // Yalnızca nitelik eklenebilir: const T* T*'a yakalanmaz.
        constexpr unsigned NITELIK = __pbase_type_info::KONST | __pbase_type_info::UCUCU | __pbase_type_info::KISITLI;
        if (a->__flags & ~y->__flags & NITELIK) return false;
        if (y->__pointee == a->__pointee) return true;
        if (*y->__pointee == typeid(void)) return tur_of(a->__pointee) != Tur::Islev;
        // Null işaretçinin tabanı hesaplanamaz (sanal taban tablodan okunur): yakalanmaz.
        if (sinif_mi(y->__pointee) && sinif_mi(a->__pointee) && nesne) {
            char* t = acik_taban(static_cast<const __class_type_info*>(a->__pointee), static_cast<char*>(nesne), static_cast<const __class_type_info*>(y->__pointee));
            if (!t) return false;
            nesne = t;
            return true;
        }
    }
    return false;
}

void yakalanmadi(const std::type_info* t)
{
    raiden::yaz("yakalanmamis C++ istisnasi: ");
    raiden::yaz(t->name());
    raiden::yaz("\n");
    raiden::cikis(134);
}

} // namespace __raiden_tur
