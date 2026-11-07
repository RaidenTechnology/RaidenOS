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

// Bu çekirdeğin GDT'sini ve TSS'ini (yerel::Veri içinde) kurup yükler. Her
// çekirdeğin kendi TSS'i var: ltr TSS'i meşgul işaretler, ikinci çekirdek
// aynısını yükleyemez; rsp0 ve çift hata yığını da çekirdeğe özgü.
// yerel::kur()'dan sonra, kesmeler kapalıyken.
void kur();

// Halka 3'ten çekirdeğe geçişte kullanılacak yığın (TSS.rsp0 ve syscall girişi).
// Görev değişiminde çağrılır: her sürecin kendi çekirdek yığını var.
void cekirdek_yigini_kur(uint64_t ust);

} // namespace gdt
