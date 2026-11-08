#pragma once

#include <stdint.h>
#include "pci.hpp"

// virtio 1.0 (PCI): ağ kartı ve diskin ortak parçaları. Aygıtla paylaşılan kuyruk
// düzeni (tanım, avail, used) ve başlatma sırası bütün virtio aygıtlarında aynı.
namespace virtio {

constexpr uint16_t SATICI = 0x1AF4;

// Ortak yapılandırma yazmaçları (§4.1.4.3).
constexpr uint32_t OZELLIK_SEC = 0, OZELLIK = 4, SURUCU_SEC = 8, SURUCU = 12,
                   MSIX_AYAR = 16, DURUM = 20, KUYRUK_SEC = 22, KUYRUK_BOY = 24,
                   KUYRUK_MSIX = 26, KUYRUK_AC = 28, KUYRUK_BILDIRIM = 30,
                   KUYRUK_TANIM = 32, KUYRUK_SURUCU = 40, KUYRUK_AYGIT = 48;

// Durum bitleri.
constexpr uint8_t D_TANIDI = 1, D_SURUCU = 2, D_HAZIR = 4, D_OZELLIK_TAMAM = 8;

constexpr uint64_t F_SURUM_1 = 1ULL << 32;
constexpr uint16_t VEKTOR_YOK = 0xFFFF;

struct Tanim {
    uint64_t adres;
    uint32_t uzunluk;
    uint16_t bayrak;
    uint16_t sonraki;
};
constexpr uint16_t T_SONRAKI = 1, T_YAZILIR = 2;    // T_YAZILIR: aygıt yazar

struct Biten {
    uint32_t kimlik, uzunluk;
};

struct Yetenekler {
    volatile uint8_t* ortak = nullptr;
    volatile uint8_t* bildirim = nullptr;
    volatile uint8_t* aygit = nullptr;
    uint32_t carpan = 0;
};

template <typename T> T oku(volatile uint8_t* ortak, uint32_t ofs) { return *reinterpret_cast<volatile T*>(ortak + ofs); }
template <typename T> void yaz(volatile uint8_t* ortak, uint32_t ofs, T d) { *reinterpret_cast<volatile T*>(ortak + ofs) = d; }

inline void engel() { __asm__ volatile("" ::: "memory"); }   // x86: yazılar sıralı, derleyici de sıralasın

// Üç yapılandırma bölgesini BAR'lardan eşler; bulunamayanlar nullptr kalır.
Yetenekler yetenekleri_oku(const pci::Aygit& a);

// MSI-X girdi 0: bu çekirdeğin yerel APIC'ine vektor olarak gelir. Yoksa false.
bool msix_kur(const pci::Aygit& a, uint8_t vektor);

// Sıfırlar ve özellikleri anlaşır (§3.1.1), FEATURES_OK'e kadar. zorunlu'dan
// biri yoksa ya da aygıt kabul etmezse false. Kabul edilen özellikler kabul'de:
// zorunlu ve aygıtın sunduğu kadarıyla istege_bagli.
bool ozellik_anlas(volatile uint8_t* ortak, uint64_t zorunlu, uint64_t istege_bagli, uint64_t& kabul);

} // namespace virtio
