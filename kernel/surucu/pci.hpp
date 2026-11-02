#pragma once

#include <stdint.h>

#include "../../boot/bootinfo.h"

// PCI: kartları ve yonga setindeki aygıtları bulur. Her aygıtın 256 baytlık
// yapılandırma alanı vardır; ona iki port üzerinden ulaşılır: 0xCF8'e adres,
// 0xCFC'den veri (mekanizma #1). PCIe'nin uzatılmış alanı (ECAM, MCFG) henüz
// kullanılmıyor; aygıt bulmaya ve BAR okumaya ilk 256 bayt yeter.
//
// BAR (taban adres yazmacı): aygıtın yazmaçlarının bellekte ya da G/Ç
// portlarında nerede olduğu. Sürücüler kartla buradan konuşur. Adresleri
// firmware atamıştır; çekirdek değiştirmez, yalnızca okur ve boyutunu ölçer.
namespace pci {

enum class BarTuru : uint8_t { Yok, GirisCikis, Bellek32, Bellek64 };

struct Bar {
    uint64_t taban;
    uint64_t boyut;
    BarTuru tur;
    bool onbellekli;        // prefetchable
};

struct Aygit {
    uint8_t veri_yolu, aygit, islev;
    uint16_t satici, kimlik;
    uint8_t sinif, alt_sinif, arayuz;
    uint16_t komut;         // açılıştaki komut yazmacı
    uint8_t bar_adet;       // başlık türüne göre: 6, 2 ya da 1
    Bar bar[6];             // 64 bitlik BAR'ın üst yuvası Yok kalır
};

// Bütün veri yollarını tarar, aygıt tablosunu doldurur, seriye listeler.
// Kesmeler açık ya da kapalı çağrılabilir; ekranı kullanan görevlerden önce
// (BAR ölçülürken aygıtın adres çözümü bir an kapanır, framebuffer dahil).
void kur();

// Tablo aygıtlardan yeniden okunur (ölçüm her şeyi geri koymuş olmalı) ve
// yükleyicinin verdiği framebuffer adresi bir ekran aygıtının BAR'ında aranır:
// taramadan bağımsız bir ölçüt. Tablo tutmazsa panik.
void oz_sinama(const BootFramebuffer& ekran);

uint32_t adet();
const Aygit& aygit(uint32_t i);

} // namespace pci
