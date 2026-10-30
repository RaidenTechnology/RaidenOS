#pragma once

#include <stdint.h>

#include "../../boot/bootinfo.h"

// Sanal bellek: çekirdeğin kendi sayfa tabloları.
//
// Yükleyicinin tabloları bir köprüydü: 0–4 GiB kimlik eşlemesi (sıfır adres
// dahil!) ve her yeri yazılabilir + çalıştırılabilir bir çekirdek. kur()
// bunların yerine şu düzeni kurar:
//
//   0x0000000000000000 …        eşlenmemiş: null işaretçi artık sayfa hatası
//   0xFFFF800000000000 + f      doğrudan eşleme (HHDM): fiziksel f adresindeki
//                               her RAM sayfası ve framebuffer, RW + NX
//   0xFFFFC00000000000 …        çekirdek öbeği (obek.hpp), istendikçe eşlenir
//   0xFFFFE00000000000 …        iş parçacığı yığınları (yigin.hpp), korumalı yuvalar
//   0xFFFFFFFF80000000 …        çekirdek imajı, bölüm bölüm W^X:
//                               .text R-X · .rodata R-- · .data/.bss RW-
//                               ve yığının altında eşlenmemiş bir koruma sayfası
namespace vmm {

constexpr uint64_t HHDM_TABAN = 0xFFFF800000000000;

// Fiziksel adrese çekirdekten ulaşmanın TEK yolu fiz(). kur()'dan önce kayma
// 0'dır (yükleyicinin kimlik eşlemesi), sonra HHDM_TABAN. Böylece aynı kod
// (pmm, çökme ekranı) sayfa tablosu değişiminin iki yanında da doğru çalışır.
inline uint64_t kayma = 0;

template <typename T>
T* fiz(uint64_t fiziksel) { return reinterpret_cast<T*>(fiziksel + kayma); }

// Sayfa tablosu girdisi bitleri (Intel SDM Cilt 3, 4.5).
enum : uint64_t {
    VAR            = 1ULL << 0,
    YAZILIR        = 1ULL << 1,
    KULLANICI      = 1ULL << 2,
    YAZ_BIRLESTIR  = 1ULL << 3,     // PWT; PAT1'i WC yaptığımız için write-combining
    ONBELLEKSIZ    = 3ULL << 3,     // PCD | PWT → PAT3 = UC: aygıt yazmaçları (MMIO)
    BUYUK          = 1ULL << 7,     // PD seviyesinde: 2 MiB sayfa
    CALISTIRILAMAZ = 1ULL << 63,
};

// Tabloları kurar, CR3'ü değiştirir ve kayma'yı HHDM'e çevirir. Sayfa
// tabloları pmm'den gelir: önce pmm::kur() çağrılmış olmalı.
void kur(const BootInfo& bi);

// Sanal adresi şu anki tablolarda çözer. Eşliyse fiziksel adresi ve yaprak
// girdinin bitlerini verir (2 MiB sayfada BUYUK de dahil).
bool cevir(uint64_t sanal, uint64_t& fiziksel, uint64_t& bayrak);

// Kurulu ağaçtaki tablo sayfası sayısı (pmm öz sınaması için).
uint64_t tablo_sayisi();

// kur()'dan sonra yeni eşleme: [sanal, sanal+boyut) → [fiziksel, …).
// Aynı adrese farklı bir fiziksel sayfa eşlemek paniktir.
void esle(uint64_t sanal, uint64_t fiziksel, uint64_t boyut, uint64_t bayrak);

// 4 KiB'lık bir eşlemeyi kaldırır ve TLB'den siler. Eşlediği fiziksel
// adresi döndürür (sayfayı pmm'e geri vermek çağıranın işi); eşli değilse 0.
// Boşalan ara tablolar şimdilik geri verilmez.
uint64_t kaldir(uint64_t sanal);

} // namespace vmm
