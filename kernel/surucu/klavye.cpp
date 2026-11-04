#include "klavye.hpp"
#include "seri.hpp"
#include "../arch/x86_64/apic.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/io.hpp"
#include "../arch/x86_64/ioapic.hpp"
#include "../arch/x86_64/kesme.hpp"
#include "../cokme.hpp"
#include "../kripto/rastgele.hpp"
#include "../zaman.hpp"

namespace klavye {

namespace {

// 8042 portları ve durum bitleri (IBM PC/AT Teknik Başvuru, OSDev "8042").
constexpr uint16_t VERI  = 0x60;
constexpr uint16_t DURUM = 0x64;    // okuma: durum, yazma: komut
constexpr uint8_t CIKIS_DOLU = 1 << 0;  // OBF: 0x60'ta okunacak bayt var
constexpr uint8_t GIRIS_DOLU = 1 << 1;  // IBF: denetleyici önceki baytı henüz almadı
constexpr uint8_t IKINCI_PORT = 1 << 5; // bayt fareden (2. port) geldi

// Yapılandırma baytı.
constexpr uint8_t YAP_IRQ1   = 1 << 0;
constexpr uint8_t YAP_IRQ12  = 1 << 1;
constexpr uint8_t YAP_PORT1_KAPALI = 1 << 4;   // 0xAD koyar, 0xAE kaldırır
constexpr uint8_t YAP_CEVIRI = 1 << 6;  // set 2 → set 1 çevirisi

constexpr uint8_t IRQ = 1;
constexpr uint64_t ZAMAN_ASIMI_MS = 50;
constexpr uint64_t SIFIRLAMA_MS = 1000; // BAT gerçek klavyede yüzlerce ms sürebilir

bool yazilabilir()
{
    const uint64_t son = zaman::ms() + ZAMAN_ASIMI_MS;
    while (io::inb(DURUM) & GIRIS_DOLU)
        if (zaman::ms() > son) return false;
    return true;
}

bool komut(uint8_t k)
{
    if (!yazilabilir()) return false;
    io::outb(DURUM, k);
    return true;
}

bool veri_yaz(uint8_t b)
{
    if (!yazilabilir()) return false;
    io::outb(VERI, b);
    return true;
}

bool veri_oku(uint8_t& b, uint64_t sure_ms = ZAMAN_ASIMI_MS)
{
    const uint64_t son = zaman::ms() + sure_ms;
    while (!(io::inb(DURUM) & CIKIS_DOLU))
        if (zaman::ms() > son) return false;
    b = io::inb(VERI);
    return true;
}

bool yapilandirma_yaz(uint8_t y) { return komut(0x60) && veri_yaz(y); }

// ---- Türkçe Q düzeni -------------------------------------------------------

struct Harita { uint16_t normal, shift, altgr; };
constexpr int KOD_SAYISI = 0x59;    // 0x58 = F12
struct Tablo { Harita h[KOD_SAYISI]; };

// Sıralı dizi ya da belirleyici ([0x17] = ...) yerine: belirleyiciler C++'ta
// yok (clang -Wc99-designator, -Werror ile hata), sıralı 89 satır okunmaz.
constexpr Tablo TR_Q = [] {
    Tablo t{};
    auto k = [&t](uint8_t kod, uint16_t normal, uint16_t shift, uint16_t altgr = 0) { t.h[kod] = {normal, shift, altgr}; };
    k(0x01, 0x1B, 0x1B);
    k(0x02, '1', '!', '>');    k(0x03, '2', '\'', u'£'); k(0x04, '3', '^', '#');
    k(0x05, '4', '+', '$');    k(0x06, '5', '%', u'½');  k(0x07, '6', '&');
    k(0x08, '7', '/', '{');    k(0x09, '8', '(', '[');   k(0x0A, '9', ')', ']');
    k(0x0B, '0', '=', '}');    k(0x0C, '*', '?', '\\');  k(0x0D, '-', '_', '|');
    k(0x0E, '\b', '\b');       k(0x0F, '\t', '\t');
    k(0x10, 'q', 'Q', '@');    k(0x11, 'w', 'W');        k(0x12, 'e', 'E', u'€');
    k(0x13, 'r', 'R');         k(0x14, 't', 'T');        k(0x15, 'y', 'Y');
    k(0x16, 'u', 'U');         k(0x17, u'ı', 'I');       k(0x18, 'o', 'O');
    k(0x19, 'p', 'P');         k(0x1A, u'ğ', u'Ğ', u'¨'); k(0x1B, u'ü', u'Ü', '~');
    k(0x1C, '\n', '\n');
    k(0x1E, 'a', 'A', u'æ');   k(0x1F, 's', 'S', u'ß');  k(0x20, 'd', 'D');
    k(0x21, 'f', 'F');         k(0x22, 'g', 'G');        k(0x23, 'h', 'H');
    k(0x24, 'j', 'J');         k(0x25, 'k', 'K');        k(0x26, 'l', 'L');
    k(0x27, u'ş', u'Ş', u'´'); k(0x28, 'i', u'İ');       k(0x29, '"', u'é');
    k(0x2B, ',', ';', '`');
    k(0x2C, 'z', 'Z');         k(0x2D, 'x', 'X');        k(0x2E, 'c', 'C');
    k(0x2F, 'v', 'V');         k(0x30, 'b', 'B');        k(0x31, 'n', 'N');
    k(0x32, 'm', 'M');         k(0x33, u'ö', u'Ö');      k(0x34, u'ç', u'Ç');
    k(0x35, '.', ':');         k(0x39, ' ', ' ');        k(0x56, '<', '>', '|');
    // Sayısal tuş takımı: Num Lock açık varsayılır; Türkçede ondalık ','.
    k(0x37, '*', '*');
    k(0x47, '7', '7'); k(0x48, '8', '8'); k(0x49, '9', '9'); k(0x4A, '-', '-');
    k(0x4B, '4', '4'); k(0x4C, '5', '5'); k(0x4D, '6', '6'); k(0x4E, '+', '+');
    k(0x4F, '1', '1'); k(0x50, '2', '2'); k(0x51, '3', '3');
    k(0x52, '0', '0'); k(0x53, ',', ',');
    return t;
}();

// Caps Lock yalnızca harflere dokunur: Caps açıkken '1' yine '1'dir.
constexpr bool harf_mi(uint32_t c)
{
    return (c >= 'a' && c <= 'z') || c == u'ç' || c == u'ğ' || c == u'ı' || c == u'ö' || c == u'ş' || c == u'ü';
}

// ---- Çözücü ----------------------------------------------------------------

struct Durum {
    bool e0 = false;
    uint8_t e1_kalan = 0;   // Pause dizisinden yutulacak bayt
    bool sol_shift = false, sag_shift = false, sol_ctrl = false, sag_ctrl = false;
    bool alt = false, altgr = false, caps = false;

    uint8_t degistirici() const
    {
        return ((sol_shift || sag_shift) ? SHIFT : 0) | ((sol_ctrl || sag_ctrl) ? CTRL : 0) |
               (alt ? ALT : 0) | (altgr ? ALTGR : 0) | (caps ? CAPS : 0);
    }
};

Durum durum;

constexpr int HALKA = 64;
Olay halka[HALKA];
volatile uint32_t bas = 0, son = 0;     // bas: okunacak, son: yazılacak
volatile uint64_t kayip_sayisi = 0;

uint32_t karakter_coz(uint16_t tus, const Durum& d)
{
    if (tus == 0x11C) return '\n';      // tuş takımı Enter
    if (tus == 0x135) return '/';       // tuş takımı /
    if (tus >= KOD_SAYISI) return 0;    // diğer geniş tuşlar: ok, Home, Delete…
    const Harita& h = TR_Q.h[tus];
    if (d.altgr) return h.altgr;
    bool buyuk = d.sol_shift || d.sag_shift;
    if (harf_mi(h.normal)) buyuk ^= d.caps;
    return buyuk ? h.shift : h.normal;
}

// Bir set 1 baytını işler; tamamlanmış bir tuş olayı çıktıysa true.
bool bayt_isle(Durum& d, uint8_t b, Olay& o)
{
    if (d.e1_kalan) { d.e1_kalan--; return false; }
    if (b == 0xE1) { d.e1_kalan = 5; return false; }   // Pause: E1 1D 45 E1 9D C5
    if (b == 0xE0) { d.e0 = true; return false; }
    // ACK / yeniden gönder / taşma. 0xAA burada YOK: o sol Shift'in bırakması.
    if (b == 0xFA || b == 0xFE || b == 0x00 || b == 0xFF) return false;

    const bool basildi = !(b & 0x80);
    const uint8_t kod = b & 0x7F;
    const bool genis = d.e0;
    d.e0 = false;
    // Num Lock açıkken ok tuşları "sahte Shift" (E0 2A / E0 AA) ile sarılır.
    if (genis && (kod == 0x2A || kod == 0x36)) return false;

    const uint16_t tus = genis ? 0x100 | kod : kod;
    switch (tus) {
    case 0x2A:  d.sol_shift = basildi; break;
    case 0x36:  d.sag_shift = basildi; break;
    case 0x1D:  d.sol_ctrl = basildi; break;
    case 0x11D: d.sag_ctrl = basildi; break;
    case 0x38:  d.alt = basildi; break;
    case 0x138: d.altgr = basildi; break;
    case 0x3A:  if (basildi) d.caps = !d.caps; break;
    default: break;
    }
    o = {basildi ? karakter_coz(tus, d) : 0, tus, basildi, d.degistirici()};
    return true;
}

void halkaya_koy(const Olay& o)
{
    const uint32_t s = son;
    if ((s + 1) % HALKA == bas) { kayip_sayisi = kayip_sayisi + 1; return; }
    halka[s] = o;
    son = (s + 1) % HALKA;
}

void isleyici(kesme::Cerceve&)
{
    rastgele::olay(cpu::tsc());
    const uint8_t d = io::inb(DURUM);
    if (d & CIKIS_DOLU) {
        const uint8_t b = io::inb(VERI);
        Olay o;
        if (!(d & IKINCI_PORT) && bayt_isle(durum, b, o)) halkaya_koy(o);
    }
    apic::eoi();
}

bool uyar(const char* neden)
{
    seri::yaz("Klavye    : UYARI: ");
    seri::yaz(neden);
    seri::yaz("; klavye kapali\n");
    return false;
}

} // namespace

bool kur()
{
    // 1. İki portu da kapat, artık baytları boşalt: firmware'in bıraktıkları.
    if (!komut(0xAD) || !komut(0xA7)) return uyar("8042 komut almiyor");
    for (int i = 0; i < 16 && (io::inb(DURUM) & CIKIS_DOLU); i++) io::inb(VERI);

    // 2. Yapılandırma: kesmeler kapalı (cevapları yoklayarak okuyacağız),
    //    çeviri açık. IRQ1 en sonda açılır, yoksa ACK/BAT işleyiciye gider.
    uint8_t yap;
    if (!komut(0x20) || !veri_oku(yap)) return uyar("yapilandirma okunamadi");
    yap = static_cast<uint8_t>((yap & ~(YAP_IRQ1 | YAP_IRQ12)) | YAP_CEVIRI);
    if (!yapilandirma_yaz(yap)) return uyar("yapilandirma yazilamadi");

    // 3. Denetleyici öz sınaması. Bazı denetleyiciler bununla yapılandırmayı
    //    varsayılana döndürür: ardından yeniden yazılır.
    uint8_t b;
    if (!komut(0xAA) || !veri_oku(b) || b != 0x55) return uyar("8042 oz sinamasi 0x55 donmedi");
    if (!yapilandirma_yaz(yap)) return uyar("yapilandirma yazilamadi");
    if (!komut(0xAB) || !veri_oku(b) || b != 0x00) return uyar("1. port sinamasi gecmedi");
    if (!komut(0xAE)) return uyar("1. port acilamadi");

    // 4. Klavyeyi sıfırla: önce ACK (FA), sonra BAT başarılı (AA). Kimlik
    //    baytı gelmez; o 0xF2 ile istenir.
    if (!veri_yaz(0xFF)) return uyar("sifirlama gonderilemedi");
    uint8_t ack = 0, bat = 0;
    if (!veri_oku(ack, SIFIRLAMA_MS) || !veri_oku(bat, SIFIRLAMA_MS) || ack != 0xFA || bat != 0xAA)
        return uyar("klavye sifirlamaya FA AA ile cevap vermedi");

    // 5. Ancak şimdi kesme: önce işleyici, sonra I/O APIC girişi, en son 8042.
    //    yap, 0xAD'den sonra okundu ve "1. port kapalı" bitini taşıyor; olduğu
    //    gibi geri yazılırsa 0xAE'yi geri alır ve klavye sessizce susar.
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + IRQ, isleyici);
    ioapic::isa_ac(IRQ);
    if (!yapilandirma_yaz(static_cast<uint8_t>((yap | YAP_IRQ1) & ~YAP_PORT1_KAPALI))) return uyar("IRQ1 acilamadi");

    seri::yaz("Klavye    : PS/2 (8042), oz sinama 0x55, sifirlama FA AA; IRQ1 -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_ISA_TABANI + IRQ);
    seri::yaz(", set 1 (ceviri), Turkce Q\n");
    return true;
}

bool oku(Olay& o)
{
    cpu::KesmesizBolge bolge;
    if (bas == son) return false;
    o = halka[bas];
    bas = (bas + 1) % HALKA;
    return true;
}

uint64_t kayip() { return kayip_sayisi; }

void oz_sinama()
{
    // Gerçek bir tuş çözücünün durumunu bozmasın: ayrı bir Durum'la çalışır.
    struct Ornek { const char* ad; uint8_t baytlar[8]; int adet; uint32_t beklenen; uint8_t degistirici; };
    const Ornek ornekler[] = {
        {"i tusu (0x17)",         {0x17},                         1, u'ı', 0},
        {"Shift + 0x17",          {0x2A, 0x17},                   2, 'I', SHIFT},
        {"' tusu (0x28)",         {0xAA, 0x28},                   2, 'i', 0},       // AA: Shift bırakıldı
        {"Shift + 0x28",          {0x2A, 0x28},                   2, u'İ', SHIFT},
        {"Caps + 0x28",           {0xAA, 0x3A, 0x28},             3, u'İ', CAPS},
        {"Caps + Shift + 0x17",   {0x2A, 0x17},                   2, u'ı', SHIFT | CAPS},
        {"Caps + Shift + 1",      {0x02},                         1, '!', SHIFT | CAPS}, // rakama Caps dokunmaz
        {"AltGr + q",             {0xAA, 0xBA, 0x3A, 0xBA, 0xE0, 0x38, 0x10}, 7, '@', ALTGR}, // Caps kapat
        {"AltGr + u (0x1B)",      {0x1B},                         1, '~', ALTGR},
        {"Pause dizisi yutulur",  {0xE0, 0xB8, 0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5}, 8, 0, 0xFF},
        {"sahte Shift + ok",      {0xE0, 0x2A, 0xE0, 0x48},       4, 0, 0},
        {"Enter",                 {0x1C},                         1, '\n', 0},
    };

    Durum d;
    for (const Ornek& o : ornekler) {
        Olay son_olay{};
        bool olay_var = false;
        for (int i = 0; i < o.adet; i++)
            if (bayt_isle(d, o.baytlar[i], son_olay)) olay_var = true;
        // Pause: hiçbir olay çıkmamalı (öncesindeki AltGr bırakması hariç).
        const bool dogru = o.degistirici == 0xFF
            ? d.e1_kalan == 0 && !d.altgr && son_olay.tus == 0x138 && !son_olay.basildi
            : olay_var && son_olay.basildi && son_olay.karakter == o.beklenen && son_olay.degistirici == o.degistirici;
        if (!dogru) {
            seri::yaz("klavye oz sinama: ");
            seri::yaz(o.ad);
            seri::yaz(" -> ");
            seri::yaz_hex(son_olay.karakter);
            seri::yaz("\n");
            cokme::panik("klavye oz sinama: tarama kodu yanlis cozuldu");
        }
    }
    if (d.sol_shift || d.e0) cokme::panik("klavye oz sinama: cozucu durumu sizdi");

    seri::yaz("klavye oz sinama: ");
    seri::yaz_sayi(sizeof(ornekler) / sizeof(ornekler[0]));
    seri::yaz(" dizi dogru cozuldu (U+0131/I/i/U+0130, Caps XOR Shift, AltGr, E0, Pause).\n");
}

} // namespace klavye
