#include "seri.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../arch/x86_64/apic.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/io.hpp"
#include "../arch/x86_64/ioapic.hpp"
#include "../arch/x86_64/kesme.hpp"
#include "../gorev.hpp"
#include "../kripto/rastgele.hpp"

namespace seri {

namespace {

kilit::Kilit donanim_kilidi{"seri"};

constexpr uint16_t COM1 = 0x3F8;

// 16550 yazmaçları, COM1 tabanına göre.
constexpr uint16_t VERI        = COM1 + 0;  // DLAB=1 iken bölenin düşük baytı
constexpr uint16_t KESME       = COM1 + 1;  // DLAB=1 iken bölenin yüksek baytı
constexpr uint16_t FIFO        = COM1 + 2;
constexpr uint16_t HAT_DENETIM = COM1 + 3;
constexpr uint16_t MODEM       = COM1 + 4;
constexpr uint16_t HAT_DURUM   = COM1 + 5;

constexpr uint8_t VERICI_BOS = 0x20;
constexpr uint8_t VERI_HAZIR = 0x01;    // HAT_DURUM: alıcıda bayt var

constexpr uint8_t IRQ = 4;              // COM1

// ---- Alım ----------------------------------------------------------------

// Okuyucu 10 ms'de bir uyanır, 115200 baud'da bu ~115 bayt; satır görevi de
// açılıştan ~4 s sonra başlar. O ana kadar gelen ya da yapıştırılan satır burada bekler.
constexpr int HALKA = 1024;
uint32_t halka[HALKA];
volatile uint32_t bas = 0, son = 0;

void halkaya_koy(uint32_t k)
{
    const uint32_t s = son;
    if ((s + 1) % HALKA == bas) return;     // dolu: bayt düşer, akış denetimi yok
    halka[s] = k;
    son = (s + 1) % HALKA;
}

// Bayt bayt UTF-8 + terminal çözücüsü. Yalnızca kesme işleyicisinden.
struct Cozucu {
    uint32_t kod = 0;
    int kalan = 0;          // beklenen devam baytı
    int kacis = 0;          // 0 yok, 1 ESC görüldü, 2 ESC [ içinde
    bool cr_oldu = false;   // CR LF'nin LF'si ikinci bir Enter olmasın

    void bayt(uint8_t b)
    {
        if (kalan) {
            if ((b & 0xC0) == 0x80) {
                kod = kod << 6 | (b & 0x3F);
                if (--kalan == 0) karakter(kod);
                return;
            }
            kalan = 0;
            karakter(0xFFFD);   // dizi yarıda kesildi; bu bayt baştan değerlendirilir
        }
        if (b < 0x80)               karakter(b);
        else if ((b & 0xE0) == 0xC0) { kod = b & 0x1F; kalan = 1; }
        else if ((b & 0xF0) == 0xE0) { kod = b & 0x0F; kalan = 2; }
        else if ((b & 0xF8) == 0xF0) { kod = b & 0x07; kalan = 3; }
        else                         karakter(0xFFFD);
    }

    void karakter(uint32_t k)
    {
        if (kacis == 1) { kacis = k == '[' ? 2 : 0; return; }
        if (kacis == 2) { if (k >= 0x40 && k <= 0x7E) kacis = 0; return; }   // CSI son baytı
        const bool cr = cr_oldu;
        cr_oldu = k == '\r';
        if (k == 0x1B) { kacis = 1; return; }
        if (k == 0) return;
        if (k == '\n' && cr) return;
        if (k == '\r' || k == '\n') k = '\n';
        if (k == 0x7F || k == 0x08) k = '\b';
        halkaya_koy(k);
    }
};

Cozucu cozucu;

void isleyici(kesme::Cerceve&)
{
    rastgele::olay(cpu::tsc());
    // FIFO'da birden çok bayt olabilir: eşik (14) ya da zaman aşımı kesmesi.
    while (io::inb(HAT_DURUM) & VERI_HAZIR) cozucu.bayt(io::inb(VERI));
    apic::eoi();
}

// ---- Ayna -----------------------------------------------------------------

constexpr uint32_t GECMIS = 8192;
uint8_t gecmis[GECMIS];
uint64_t gecmis_yazilan = 0;            // toplam; halkadaki yer % GECMIS
Ayna ayna = nullptr;
bool aynada = false;                    // ayna kendi içinden yazarsa döngüye girmesin

void aynala(uint8_t b)
{
    gecmis[gecmis_yazilan++ % GECMIS] = b;
    if (!ayna || aynada) return;
    aynada = true;
    ayna(b);
    aynada = false;
}

} // namespace

void ayna_kur(Ayna a)
{
    cpu::KesmesizBolge bolge;
    ayna = a;
    if (!a) return;
    aynada = true;
    const uint64_t ilk = gecmis_yazilan > GECMIS ? gecmis_yazilan - GECMIS : 0;
    for (uint64_t i = ilk; i < gecmis_yazilan; i++) a(gecmis[i % GECMIS]);
    aynada = false;
}

void baslat()
{
    io::outb(KESME, 0x00);          // kesmeler kapalı; alım sonra alim_ac() ile açılır
    io::outb(HAT_DENETIM, 0x80);    // DLAB=1: bölen yazmaçlarına geç
    io::outb(VERI, 0x01);           // bölen 1 → 115200 baud
    io::outb(KESME, 0x00);
    io::outb(HAT_DENETIM, 0x03);    // DLAB=0, 8 bit, paritesiz, 1 stop
    io::outb(FIFO, 0xC7);           // FIFO açık, temizle, 14 baytlık eşik
    io::outb(MODEM, 0x03);          // DTR + RTS
}

namespace {

// Sahibin görev kimliği + 1; 0: boş.
volatile uint64_t yazim_sahibi = 0;
volatile uint32_t yazim_bekleyen = 0;

uint64_t ben() { return gorev::simdiki_kimlik() + 1; }

// Kesmesiz bölge içinden çağrılır: denetimle yazım arasında görev değişirse başkası kilidi
// alır ve bu bayt onun mesajının ortasına düşer. 'acikti' bölgeye girmeden önceki durum.
// Beklerken kesmeler açık: sahip uyuyorsa onu ancak saat kesmesi uyandırır.
void yazim_bekle(bool acikti)
{
    if (!acikti || !yazim_sahibi || yazim_sahibi == ben()) return;
    yazim_bekleyen = yazim_bekleyen + 1;
    while (yazim_sahibi && yazim_sahibi != ben()) {
        kesme::ac();
        gorev::vazgec();
        kesme::kapat();
    }
    yazim_bekleyen = yazim_bekleyen - 1;
}

} // namespace

YazimKilidi::YazimKilidi()
{
    bool kayitli = false;
    for (;;) {
        {
            cpu::KesmesizBolge bolge;
            if (!yazim_sahibi) {
                yazim_sahibi = ben();
                if (kayitli) yazim_bekleyen = yazim_bekleyen - 1;
                return;
            }
            if (!kayitli) {
                yazim_bekleyen = yazim_bekleyen + 1;
                kayitli = true;
            }
        }
        gorev::vazgec();
    }
}

YazimKilidi::~YazimKilidi()
{
    yazim_sahibi = 0;
    // Sıra bekleyene: yoksa sahibi bir sonraki mesajda kilidi hemen geri alır ve durmadan
    // yazan bir süreç varken kabuk ne yansıtabilir ne de Ctrl+C'yi işleyebilir.
    if (yazim_bekleyen) gorev::vazgec();
}

void yaz(char c)
{
    const bool acikti = cpu::kesmeler_acik();
    cpu::KesmesizBolge bolge;
    yazim_bekle(acikti);
    // Görev düzeyindeki yazım kilidi uyuyabilir, çekirdekler arası değil. UART
    // ve ayna yalnızca bu kısa bölümde, döndürmeli kilitle korunur: iki
    // çekirdeğin baytları karışabilir ama donanım ve ayna durumu bozulmaz.
    kilit::KilitliBolge donanim(donanim_kilidi);
    if (c == '\n') {
        // Terminaller satır başını ayrıca ister; aynaya yalnızca '\n' gider.
        while (!(io::inb(HAT_DURUM) & VERICI_BOS)) {}
        io::outb(VERI, '\r');
    }
    while (!(io::inb(HAT_DURUM) & VERICI_BOS)) {}
    io::outb(VERI, static_cast<uint8_t>(c));
    aynala(static_cast<uint8_t>(c));    // ayna ve geçmiş, görevler arasında paylaşılıyor
}

// Bir dizgi bütün olarak gider: iki görevin satırları harf harf karışmasın.
void yaz(const char* s)
{
    const bool acikti = cpu::kesmeler_acik();
    cpu::KesmesizBolge bolge;
    yazim_bekle(acikti);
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
    const bool acikti = cpu::kesmeler_acik();
    cpu::KesmesizBolge bolge;   // çok baytlı karakter başka bir satırla bölünmesin
    yazim_bekle(acikti);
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

void alim_ac()
{
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + IRQ, isleyici);
    ioapic::isa_ac(IRQ);
    // OUT2 (bit 3): PC'de UART'ın kesme hattı bu kapıdan geçer; kapalıyken
    // IRQ4 hiç yükselmez (QEMU bunu taklit etmese de gerçek kart eder).
    io::outb(MODEM, 0x0B);
    io::outb(KESME, 0x01);          // yalnızca "alınan veri hazır" kesmesi
    while (io::inb(HAT_DURUM) & VERI_HAZIR) io::inb(VERI);  // açılıştan kalanlar

    yaz("Seri alim : COM1 IRQ4 -> vektor ");
    yaz_hex(kesme::VEKTOR_ISA_TABANI + IRQ);
    yaz(", UTF-8; terminale yazilan satir gorevine gider\n");
}

bool oku(uint32_t& k)
{
    cpu::KesmesizBolge bolge;
    if (bas == son) return false;
    k = halka[bas];
    bas = (bas + 1) % HALKA;
    return true;
}

} // namespace seri
