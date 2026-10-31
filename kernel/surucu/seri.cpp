#include "seri.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/io.hpp"

namespace seri {

namespace {

constexpr uint16_t COM1 = 0x3F8;

// 16550 yazmaçları, COM1 tabanına göre.
constexpr uint16_t VERI        = COM1 + 0;  // DLAB=1 iken bölenin düşük baytı
constexpr uint16_t KESME       = COM1 + 1;  // DLAB=1 iken bölenin yüksek baytı
constexpr uint16_t FIFO        = COM1 + 2;
constexpr uint16_t HAT_DENETIM = COM1 + 3;
constexpr uint16_t MODEM       = COM1 + 4;
constexpr uint16_t HAT_DURUM   = COM1 + 5;

constexpr uint8_t VERICI_BOS = 0x20;

} // namespace

void baslat()
{
    io::outb(KESME, 0x00);          // UART kesmeleri kapalı; şimdilik yoklama (polling)
    io::outb(HAT_DENETIM, 0x80);    // DLAB=1: bölen yazmaçlarına geç
    io::outb(VERI, 0x01);           // bölen 1 → 115200 baud
    io::outb(KESME, 0x00);
    io::outb(HAT_DENETIM, 0x03);    // DLAB=0, 8 bit, paritesiz, 1 stop
    io::outb(FIFO, 0xC7);           // FIFO açık, temizle, 14 baytlık eşik
    io::outb(MODEM, 0x03);          // DTR + RTS
}

void yaz(char c)
{
    if (c == '\n') yaz('\r');       // terminaller satır başını ayrıca ister
    while (!(io::inb(HAT_DURUM) & VERICI_BOS)) {}
    io::outb(VERI, static_cast<uint8_t>(c));
}

// Bir dizgi bütün olarak gider: iki görevin satırları harf harf karışmasın.
void yaz(const char* s)
{
    cpu::KesmesizBolge bolge;
    while (*s) yaz(*s++);
}

void yaz_sayi(uint64_t n)
{
    char tampon[21];
    int i = 20;
    tampon[i] = 0;
    do {
        tampon[--i] = static_cast<char>('0' + n % 10);
        n /= 10;
    } while (n);
    yaz(&tampon[i]);
}

void yaz_hex(uint64_t n)
{
    static constexpr char hane[] = "0123456789ABCDEF";
    yaz("0x");
    for (int i = 60; i >= 0; i -= 4) yaz(hane[(n >> i) & 0xF]);
}

void yaz_utf8(uint32_t k)
{
    cpu::KesmesizBolge bolge;   // çok baytlı karakter başka bir satırla bölünmesin
    if (k < 0x80) {
        yaz(static_cast<char>(k));
    } else if (k < 0x800) {
        yaz(static_cast<char>(0xC0 | k >> 6));
        yaz(static_cast<char>(0x80 | (k & 0x3F)));
    } else if (k < 0x10000) {
        yaz(static_cast<char>(0xE0 | k >> 12));
        yaz(static_cast<char>(0x80 | (k >> 6 & 0x3F)));
        yaz(static_cast<char>(0x80 | (k & 0x3F)));
    } else {
        yaz(static_cast<char>(0xF0 | k >> 18));
        yaz(static_cast<char>(0x80 | (k >> 12 & 0x3F)));
        yaz(static_cast<char>(0x80 | (k >> 6 & 0x3F)));
        yaz(static_cast<char>(0x80 | (k & 0x3F)));
    }
}

} // namespace seri
