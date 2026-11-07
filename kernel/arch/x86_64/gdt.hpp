#pragma once

#include <stdint.h>

// Global Descriptor Table ve Task State Segment.
//
// Sıra sabit: syscall/sysret kullanıcı segmentlerini STAR'dan +8 (veri) ve
// +16 (kod) diye hesaplar, bu yüzden kullanıcı verisi kullanıcı kodundan önce.
namespace gdt {

constexpr uint16_t CEKIRDEK_KOD   = 0x08;
constexpr uint16_t CEKIRDEK_VERI  = 0x10;
constexpr uint16_t KULLANICI_VERI = 0x18 | 3;   // RPL 3
constexpr uint16_t KULLANICI_KOD  = 0x20 | 3;
constexpr uint16_t TSS            = 0x28;       // 16 baytlık sistem tanımlayıcısı

// TSS'teki kesme yığını (IST) indeksleri. 0 "yığın değiştirme" demek.
constexpr uint8_t IST_CIFT_HATA = 1;

void kur();

// AP'de: aynı GDT'yi yükler, segmentleri yeniler. TSS yüklenmez: tek TSS'in
// meşgul biti ikinci ltr'de #GP verir; çekirdek başına TSS SMP adım 3'te.
void ap_yukle();

// Halka 3'ten çekirdeğe geçişte kullanılacak yığın (TSS.rsp0 ve syscall girişi).
// Görev değişiminde çağrılır: her sürecin kendi çekirdek yığını var.
void cekirdek_yigini_kur(uint64_t ust);

} // namespace gdt
