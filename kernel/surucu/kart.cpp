#include "kart.hpp"
#include "seri.hpp"
#include "../arch/x86_64/apic.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/io.hpp"
#include "../arch/x86_64/ioapic.hpp"
#include "../arch/x86_64/kesme.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../kripto/rastgele.hpp"
#include "../cokme.hpp"

namespace kart {

namespace {

constexpr uint16_t COM2 = 0x2F8;
constexpr uint16_t VERI = COM2 + 0, KESME = COM2 + 1, FIFO = COM2 + 2, HAT_DENETIM = COM2 + 3, MODEM = COM2 + 4, HAT_DURUM = COM2 + 5, KARALAMA = COM2 + 7;
constexpr uint8_t VERICI_BOS = 0x20, VERI_HAZIR = 0x01, TASMA = 0x02;
constexpr uint8_t IRQ = 3;
constexpr uint32_t HALKA = 4096;
uint8_t halka[HALKA];
volatile uint32_t bas = 0, son = 0;
volatile uint64_t tasan = 0, alinan = 0, gonderilen = 0, donanim_tasan = 0, tasan_toplam = 0;
volatile uint64_t sahip = 0;
bool bulundu = false;
kilit::Kilit kilidi{"kart"};

void koy(uint8_t b)
{
    const uint32_t s = son;
    if ((s + 1) % HALKA == bas) {
        tasan = tasan + 1;
        tasan_toplam = tasan_toplam + 1;
        return;
    }
    halka[s] = b;
    son = (s + 1) % HALKA;
    alinan = alinan + 1;
}
void bosalt()
{
    for (uint32_t i = 0; i < 64; i++) {
        const uint8_t d = io::inb(HAT_DURUM);
        if (d & TASMA) donanim_tasan = donanim_tasan + 1;
        if (!(d & VERI_HAZIR)) return;
        koy(io::inb(VERI));
    }
}
void isleyici(kesme::Cerceve&)
{
    rastgele::olay(cpu::tsc());
    {
        kilit::KilitliBolge k(kilidi);
        bosalt();
    }
    apic::eoi();
}
bool yokla()
{
    io::outb(KARALAMA, 0x5A);
    if (io::inb(KARALAMA) != 0x5A) return false;
    io::outb(KARALAMA, 0xA5);
    if (io::inb(KARALAMA) != 0xA5) return false;
    return io::inb(HAT_DURUM) != 0xFF;
}

}

void kur()
{
    bulundu = yokla();
    if (!bulundu) {
        seri::yaz("Kart      : COM2 yok\n");
        return;
    }
    io::outb(KESME, 0x00);
    io::outb(HAT_DENETIM, 0x80);
    io::outb(VERI, 0x01);
    io::outb(KESME, 0x00);
    io::outb(HAT_DENETIM, 0x03);
    io::outb(FIFO, 0xC7);
    io::outb(MODEM, 0x0B);
    while (io::inb(HAT_DURUM) & VERI_HAZIR) io::inb(VERI);
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + IRQ, isleyici);
    ioapic::isa_ac(IRQ);
    io::outb(KESME, 0x01);
    seri::yaz("Kart      : COM2 115200 8N1, IRQ3 -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_ISA_TABANI + IRQ);
    seri::yaz(", alim halkasi ");
    seri::yaz_sayi(HALKA);
    seri::yaz(" bayt; erisim calistir +kart\n");
}
bool var() { return bulundu; }
bool ac(uint64_t s)
{
    cpu::KesmesizBolge bolge;
    kilit::KilitliBolge k(kilidi);
    if (!bulundu || sahip) return false;
    sahip = s;
    bas = son;
    tasan = 0;
    return true;
}
void kapat(uint64_t s)
{
    cpu::KesmesizBolge bolge;
    kilit::KilitliBolge k(kilidi);
    if (sahip == s) sahip = 0;
}
bool sahip_mi(uint64_t s) { return s && sahip == s; }
uint32_t al(uint8_t* hedef, uint32_t azami, uint64_t& t)
{
    cpu::KesmesizBolge bolge;
    kilit::KilitliBolge k(kilidi);
    bosalt();
    uint32_t n = 0;
    while (n < azami && bas != son) {
        hedef[n++] = halka[bas];
        bas = (bas + 1) % HALKA;
    }
    t = tasan;
    tasan = 0;
    return n;
}
uint32_t gonder(const uint8_t* veri, uint32_t boy, uint64_t bitis)
{
    uint32_t n = 0;
    while (n < boy) {
        {
            cpu::KesmesizBolge bolge;
            kilit::KilitliBolge k(kilidi);
            for (uint32_t i = 0; i < 16 && n < boy && (io::inb(HAT_DURUM) & VERICI_BOS); i++) {
                io::outb(VERI, veri[n++]);
                gonderilen = gonderilen + 1;
            }
        }
        if (n < boy) {
            if (cpu::tsc() >= bitis) break;
            __builtin_ia32_pause();
        }
    }
    return n;
}
void durum_yaz()
{
    if (!bulundu) {
        seri::yaz("kart: COM2 yok\n");
        return;
    }
    seri::yaz("kart: COM2 IRQ3, alinan ");
    seri::yaz_sayi(alinan);
    seri::yaz(", gonderilen ");
    seri::yaz_sayi(gonderilen);
    seri::yaz(", halkada ");
    seri::yaz_sayi((son + HALKA - bas) % HALKA);
    seri::yaz(", tasan ");
    seri::yaz_sayi(tasan_toplam);
    seri::yaz(", donanim tasmasi ");
    seri::yaz_sayi(donanim_tasan);
    seri::yaz(sahip ? ", acik\n" : ", bos\n");
}
void oz_sinama()
{
    {
        cpu::KesmesizBolge bolge;
        kilit::KilitliBolge k(kilidi);
        bas = 0;
        son = 0;
        for (uint32_t i = 0; i < HALKA + 10; i++) koy(static_cast<uint8_t>(i * 7));
        if (tasan != 11 || (son + HALKA - bas) % HALKA != HALKA - 1) cokme::panik("kart oz sinama: halka siniri yanlis");
        uint32_t i = 0;
        for (; bas != son; i++) {
            if (halka[bas] != static_cast<uint8_t>(i * 7)) cokme::panik("kart oz sinama: halka sirasi bozuk");
            bas = (bas + 1) % HALKA;
        }
        if (i != HALKA - 1) cokme::panik("kart oz sinama: halka eksik");
        bas = 0;
        son = 0;
        tasan = 0;
        tasan_toplam = 0;
        alinan = 0;
    }
    seri::yaz("kart oz sinama: halka ");
    seri::yaz_sayi(HALKA - 1);
    seri::yaz(" bayt tutar, fazlasi tasan sayilir, sira korunur\n");
}

}
