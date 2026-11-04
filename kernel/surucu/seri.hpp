#pragma once

#include <stdint.h>

// COM1 (16550 UART). Çekirdeğin ilk ve en güvenilir çıktı kanalı:
// ekran sürücüsü çökse bile buradan konuşabiliriz.
namespace seri {

void baslat();
// Bir yazım boyunca başka görevin çıktısı araya girmesin: süreç mesajı yankıyla bölünmez.
// Kesmeler açık kalır (4 KiB 115200 bps'te ~350 ms sürer), öteki görevler sırasını bekler.
// Kesmeler kapalıyken yazanlar beklemez: panik raporu kilide takılamaz.
class YazimKilidi {
public:
    YazimKilidi();
    ~YazimKilidi();
    YazimKilidi(const YazimKilidi&) = delete;
    YazimKilidi& operator=(const YazimKilidi&) = delete;
};

void yaz(char c);
void yaz(const char* s);
void yaz_sayi(uint64_t n);
void yaz_hex(uint64_t n);

// Unicode kod noktasını UTF-8 baytları olarak yazar (ğ → C4 9F).
void yaz_utf8(uint32_t kod_noktasi);

// Alım (ISA IRQ4 → vektör 0x44): gelen baytlar UTF-8 çözülüp 128'lik bir
// halkaya kod noktası olarak girer. Terminal kurallarına çevrilir: CR (ya da
// tek başına LF) → '\n', DEL/BS → '\b'. Kaçış dizileri (ok tuşları:
// ESC [ A) ve NUL yutulur; bozuk UTF-8 U+FFFD olur. ioapic::kur()'dan sonra.
void alim_ac();

// Bekleyen kod noktasını alır; yoksa hemen false.
bool oku(uint32_t& kod_noktasi);

// Ayna: giden her bayt (satır sonu '\n' olarak, '\r' eklenmeden) bu işleve
// de verilir; ekrandaki terminal böyle beslenir. Kurulurken son 8 KB'lık
// çıktı geçmişi baştan oynatılır (açılış günlüğü). nullptr aynayı kapatır
// (çökme ekranı kendi başına çizer). Ayna kesmesiz bölgede çağrılır.
using Ayna = void (*)(uint8_t bayt);
void ayna_kur(Ayna ayna);

} // namespace seri
