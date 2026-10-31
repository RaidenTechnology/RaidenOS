#pragma once

#include <stdint.h>

// PS/2 klavye: 8042 denetleyicisinin 1. portu, ISA IRQ1.
//
// Denetleyici klavyenin set 2 tarama kodlarını set 1'e çevirir (yapılandırma
// baytı bit 6); çözücü set 1 bekler: basma = m, bırakma = m | 0x80, geniş
// tuşların önünde 0xE0. Düzen Türkçe Q (Windows KBDTUQ): ı/I U+0131/'I'
// tuşunda, i/İ ise US düzenindeki ' tuşunda (0x28).
//
// Kesme işleyicisi baytı çözer ve olayı 64'lük bir halkaya koyar; okuyan
// oku() ile alır. Halka dolarsa yeni olaylar düşer (kayip() sayar).
namespace klavye {

// Olay.degistirici bitleri.
enum : uint8_t {
    SHIFT = 1 << 0,
    CTRL  = 1 << 1,
    ALT   = 1 << 2,
    ALTGR = 1 << 3,
    CAPS  = 1 << 4,
};

// Geniş (0xE0 önekli) tuşlar: tus = 0x100 | kod.
enum : uint16_t {
    TUS_YUKARI = 0x148,
    TUS_SOL    = 0x14B,
    TUS_SAG    = 0x14D,
    TUS_ASAGI  = 0x150,
    TUS_SIL    = 0x153,     // Delete
};

struct Olay {
    uint32_t karakter;      // Unicode kod noktası; karşılığı yoksa ya da bırakmaysa 0
    uint16_t tus;           // set 1 kodu, geniş tuşlarda 0x100 | kod
    bool basildi;           // false = bırakıldı
    uint8_t degistirici;    // olay anındaki SHIFT/CTRL/... bitleri
};
// Enter '\n', geri silme '\b', Tab '\t', Esc 0x1B olarak gelir.

// ioapic::kur()'dan sonra, kesmeler açıkken. Denetleyiciyi sınar, klavyeyi
// sıfırlar, IRQ1'i açar. Denetleyici ya da klavye yoksa UYARI yazar, false.
bool kur();

// Bekleyen olayı alır; yoksa hemen false.
bool oku(Olay& o);

uint64_t kayip();

// Çözücüyü elle verilen tarama kodlarıyla sınar (donanım gerekmez):
// Shift, Caps XOR Shift'in i/İ ve ı/I'ya etkisi, AltGr, 0xE0 ve Pause dizisi.
void oz_sinama();

} // namespace klavye
