#include "klavye.hpp"
#include "i8042.hpp"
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

using namespace i8042;
constexpr uint8_t IRQ = 1;

struct Harita { uint16_t normal, shift, altgr, shift_altgr; };
constexpr int KOD_SAYISI = 0x59;
struct Tablo { Harita h[KOD_SAYISI]; };
constexpr Tablo TR_Q = [] {
    Tablo t{};
    auto k = [&t](uint8_t kod, uint16_t normal, uint16_t shift, uint16_t altgr = 0, uint16_t shift_altgr = 0) {
        t.h[kod] = {normal, shift, altgr, shift_altgr};
    };
    k(0x01, 0x1B, 0x1B);
    k(0x02, '1', '!', '>');    k(0x03, '2', '\'', u'£'); k(0x04, '3', '^', '#');
    k(0x05, '4', '+', '$');    k(0x06, '5', '%', u'½');  k(0x07, '6', '&');
    k(0x08, '7', '/', '{');    k(0x09, '8', '(', '[');   k(0x0A, '9', ')', ']');
    k(0x0B, '0', '=', '}');    k(0x0C, '*', '?', '\\');  k(0x0D, '-', '_', '|');
    k(0x0E, '\b', '\b');       k(0x0F, '\t', '\t');
    k(0x10, 'q', 'Q', '@');    k(0x11, 'w', 'W');        k(0x12, 'e', 'E', u'€');
    k(0x13, 'r', 'R');         k(0x14, 't', 'T', u'₺');        k(0x15, 'y', 'Y');
    k(0x16, 'u', 'U');         k(0x17, u'ı', 'I', 'i', u'İ'); k(0x18, 'o', 'O');
    k(0x19, 'p', 'P');         k(0x1A, u'ğ', u'Ğ', u'¨'); k(0x1B, u'ü', u'Ü', '~');
    k(0x1C, '\n', '\n');
    k(0x1E, 'a', 'A', u'æ', u'Æ'); k(0x1F, 's', 'S', u'ß');  k(0x20, 'd', 'D');
    k(0x21, 'f', 'F');         k(0x22, 'g', 'G');        k(0x23, 'h', 'H');
    k(0x24, 'j', 'J');         k(0x25, 'k', 'K');        k(0x26, 'l', 'L');
    k(0x27, u'ş', u'Ş', u'´'); k(0x28, 'i', u'İ');       k(0x29, '"', u'é', '<');
    k(0x2B, ',', ';', '`');
    k(0x2C, 'z', 'Z');         k(0x2D, 'x', 'X');        k(0x2E, 'c', 'C');
    k(0x2F, 'v', 'V');         k(0x30, 'b', 'B');        k(0x31, 'n', 'N');
    k(0x32, 'm', 'M');         k(0x33, u'ö', u'Ö');      k(0x34, u'ç', u'Ç');
    k(0x35, '.', ':');         k(0x39, ' ', ' ');        k(0x56, '<', '>', '|');
    k(0x37, '*', '*');
    k(0x47, '7', '7'); k(0x48, '8', '8'); k(0x49, '9', '9'); k(0x4A, '-', '-');
    k(0x4B, '4', '4'); k(0x4C, '5', '5'); k(0x4D, '6', '6'); k(0x4E, '+', '+');
    k(0x4F, '1', '1'); k(0x50, '2', '2'); k(0x51, '3', '3');
    k(0x52, '0', '0'); k(0x53, ',', ',');
    return t;
}();
constexpr bool harf_mi(uint32_t c)
{
    return (c >= 'a' && c <= 'z') || c == u'ç' || c == u'ğ' || c == u'ı' || c == u'ö' || c == u'ş' || c == u'ü';
}
struct Bilesim { char16_t olu; const char16_t* taban; const char16_t* sonuc; };
constexpr Bilesim BILESIMLER[] = {
    {u'¨', u"aeiıouyAEIİOUY", u"äëïïöüÿÄËÏÏÖÜŸ"},
    {u'´', u"aeiıouyAEIİOUY", u"áéííóúýÁÉÍÍÓÚÝ"},
    {u'`', u"aeiıouAEIİOU", u"àèììòùÀÈÌÌÒÙ"},
    {u'^', u"aeiıouAEIİOU", u"âêîîôûÂÊÎÎÔÛ"},
    {u'~', u"anoANO", u"ãñõÃÑÕ"},
};
bool olu_mu(uint32_t c)
{
    for (const Bilesim& b : BILESIMLER)
        if (b.olu == c) return true;
    return false;
}
uint32_t bilestir(uint32_t olu, uint32_t c)
{
    for (const Bilesim& b : BILESIMLER)
        if (b.olu == olu)
            for (int i = 0; b.taban[i]; i++)
                if (b.taban[i] == c) return b.sonuc[i];
    return 0;
}

enum : uint8_t { KILIT_CAPS = 1, KILIT_NUM = 2, KILIT_KAYDIRMA = 4 };
enum : uint8_t { LED_BOS, LED_ED_GITTI, LED_MASKE_GITTI };
constexpr uint64_t LED_ZAMAN_ASIMI_MS = 100;
constexpr uint8_t LED_TEKRAR_AZAMI = 3;
struct Durum {
    bool e0 = false;
    uint8_t e1_kalan = 0;
    bool sol_shift = false, sag_shift = false, sol_ctrl = false, sag_ctrl = false;
    bool alt = false, altgr = false, caps = false, num = true, kaydirma = false;
    uint8_t kilit_basili = 0;
    uint32_t olu = 0;
    uint8_t led_adim = LED_BOS, led_giden = 0, led_onay = 0xFF, led_tekrar = 0;
    uint64_t led_zaman = 0;
    int16_t gonder = -1;
    uint8_t degistirici() const
    {
        return ((sol_shift || sag_shift) ? SHIFT : 0) | ((sol_ctrl || sag_ctrl) ? CTRL : 0) |
               (alt ? ALT : 0) | (altgr ? ALTGR : 0) | (caps ? CAPS : 0);
    }
    uint8_t led_maskesi() const { return (kaydirma ? 1 : 0) | (num ? 2 : 0) | (caps ? 4 : 0); }
};
Durum durum;
bool kurulu = false;
constexpr int HALKA = 256;
Olay halka[HALKA];
volatile uint32_t bas = 0, son = 0;
volatile uint64_t kayip_sayisi = 0;
uint32_t altgr_coz(uint16_t tus, const Durum& d)
{
    if (tus >= KOD_SAYISI) return 0;
    const Harita& h = TR_Q.h[tus];
    bool buyuk = d.sol_shift || d.sag_shift;
    if (h.shift_altgr) buyuk ^= d.caps;
    return buyuk ? h.shift_altgr : h.altgr;
}
uint32_t karakter_coz(uint16_t tus, const Durum& d)
{
    if (d.altgr) return altgr_coz(tus, d);
    if (tus == 0x11C) return '\n';
    if (tus == 0x135) return '/';
    if (tus >= KOD_SAYISI) return 0;
    const Harita& h = TR_Q.h[tus];
    bool buyuk = d.sol_shift || d.sag_shift;
    if (harf_mi(h.normal)) buyuk ^= d.caps;
    return buyuk ? h.shift : h.normal;
}
void led_iste(Durum& d, uint64_t simdi)
{
    if (d.led_adim != LED_BOS ? simdi - d.led_zaman < LED_ZAMAN_ASIMI_MS : d.led_maskesi() == d.led_onay) return;
    d.led_adim = LED_ED_GITTI;
    d.led_tekrar = 0;
    d.led_zaman = simdi;
    d.gonder = 0xED;
}
void led_yaniti(Durum& d, uint8_t b, uint64_t simdi)
{
    if (d.led_adim == LED_BOS) return;
    if (b == 0xFE) {
        if (++d.led_tekrar > LED_TEKRAR_AZAMI) d.led_adim = LED_BOS;
        else d.gonder = d.led_adim == LED_ED_GITTI ? 0xED : d.led_giden;
        return;
    }
    d.led_tekrar = 0;
    if (d.led_adim == LED_ED_GITTI) {
        d.led_adim = LED_MASKE_GITTI;
        d.gonder = d.led_giden = d.led_maskesi();
        return;
    }
    d.led_onay = d.led_giden;
    d.led_adim = LED_BOS;
    led_iste(d, simdi);
}
void kilit(Durum& d, uint8_t bit, bool basildi, bool& deger, uint64_t simdi)
{
    const bool basiliydi = d.kilit_basili & bit;
    d.kilit_basili = static_cast<uint8_t>(basildi ? d.kilit_basili | bit : d.kilit_basili & ~bit);
    if (!basildi || basiliydi) return;
    deger = !deger;
    led_iste(d, simdi);
}
int olu_isle(Durum& d, Olay o[2])
{
    const uint32_t c = o[0].karakter;
    const uint32_t olu = d.olu;
    const bool ctrl = o[0].degistirici & CTRL;
    if (!olu) {
        if (olu_mu(c) && !ctrl) {
            d.olu = c;
            o[0].karakter = 0;
        }
        return 1;
    }
    d.olu = 0;
    if (ctrl) return 1;
    if (c == '\b' || c == 0x1B) {
        o[0].karakter = 0;
        return 1;
    }
    if (c == ' ' || c == olu) {
        o[0].karakter = olu;
        return 1;
    }
    if (const uint32_t b = bilestir(olu, c)) {
        o[0].karakter = b;
        return 1;
    }
    o[1] = o[0];
    o[0].karakter = olu;
    if (!olu_mu(c)) return 2;
    d.olu = c;
    return 1;
}
int bayt_isle(Durum& d, uint8_t b, Olay o[2], uint64_t simdi)
{
    if (d.e1_kalan) { d.e1_kalan--; return 0; }
    if (b == 0xE1) { d.e1_kalan = 5; return 0; }
    if (b == 0xE0) { d.e0 = true; return 0; }
    if (b == 0xFA || b == 0xFE) { led_yaniti(d, b, simdi); return 0; }
    if (b == 0x00 || b == 0xFF) return 0;
    const bool basildi = !(b & 0x80);
    const uint8_t kod = b & 0x7F;
    const bool genis = d.e0;
    d.e0 = false;
    if (genis && (kod == 0x2A || kod == 0x36)) return 0;
    uint16_t tus = genis ? 0x100 | kod : kod;
    if (!genis && !d.num && kod >= 0x47 && kod <= 0x53 && kod != 0x4A && kod != 0x4E) tus |= 0x100;
    switch (tus) {
    case 0x2A:  d.sol_shift = basildi; break;
    case 0x36:  d.sag_shift = basildi; break;
    case 0x1D:  d.sol_ctrl = basildi; break;
    case 0x11D: d.sag_ctrl = basildi; break;
    case 0x38:  d.alt = basildi; break;
    case 0x138: d.altgr = basildi; break;
    case 0x3A:  kilit(d, KILIT_CAPS, basildi, d.caps, simdi); break;
    case 0x45:  kilit(d, KILIT_NUM, basildi, d.num, simdi); break;
    case 0x46:  kilit(d, KILIT_KAYDIRMA, basildi, d.kaydirma, simdi); break;
    default: break;
    }
    uint8_t m = d.degistirici();
    uint32_t k = basildi ? karakter_coz(tus, d) : 0;
    if (basildi && !d.altgr && d.alt && (d.sol_ctrl || d.sag_ctrl))
        if (const uint32_t a = altgr_coz(tus, d)) {
            k = a;
            m = static_cast<uint8_t>((m & ~(CTRL | ALT)) | ALTGR);
        }
    o[0] = {k, tus, basildi, m};
    return o[0].karakter ? olu_isle(d, o) : 1;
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
    if ((d & CIKIS_DOLU) && !(d & IKINCI_PORT)) {
        const uint8_t b = io::inb(VERI);
        Olay o[2];
        const int n = bayt_isle(durum, b, o, zaman::ms());
        for (int i = 0; i < n; i++) halkaya_koy(o[i]);
        if (durum.gonder >= 0) veri_yaz(static_cast<uint8_t>(durum.gonder));
        durum.gonder = -1;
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
struct Besleme {
    uint32_t k[6];
    int kn;
    uint8_t g[6];
    int gn;
    uint16_t tus;
};
Besleme besle(Durum& d, const uint8_t* b, int n, uint64_t simdi)
{
    Besleme s{};
    for (int i = 0; i < n; i++) {
        Olay o[2];
        const int m = bayt_isle(d, b[i], o, simdi);
        for (int j = 0; j < m; j++) {
            if (o[j].basildi) s.tus = o[j].tus;
            if (o[j].karakter && s.kn < 6) s.k[s.kn++] = o[j].karakter;
        }
        if (d.gonder >= 0 && s.gn < 6) s.g[s.gn++] = static_cast<uint8_t>(d.gonder);
        d.gonder = -1;
    }
    return s;
}
bool ayni_mi(const Besleme& s, const char16_t* beklenen)
{
    int i = 0;
    for (; beklenen[i]; i++)
        if (i >= s.kn || s.k[i] != beklenen[i]) return false;
    return i == s.kn;
}
void sina(bool kosul, const char* ad)
{
    if (kosul) return;
    seri::yaz("klavye oz sinama: ");
    seri::yaz(ad);
    seri::yaz("\n");
    cokme::panik("klavye oz sinama: olu tus, AltGr ya da kilit tusu yanlis islendi");
}

}

bool kur()
{
    if (!komut(0xAD) || !komut(0xA7)) return uyar("8042 komut almiyor");
    for (int i = 0; i < 16 && (io::inb(DURUM) & CIKIS_DOLU); i++) io::inb(VERI);
    uint8_t yap;
    if (!komut(0x20) || !veri_oku(yap)) return uyar("yapilandirma okunamadi");
    yap = static_cast<uint8_t>((yap & ~(YAP_IRQ1 | YAP_IRQ12)) | YAP_CEVIRI);
    if (!yapilandirma_yaz(yap)) return uyar("yapilandirma yazilamadi");
    uint8_t b;
    if (!komut(0xAA) || !veri_oku(b) || b != 0x55) return uyar("8042 oz sinamasi 0x55 donmedi");
    if (!yapilandirma_yaz(yap)) return uyar("yapilandirma yazilamadi");
    if (!komut(0xAB) || !veri_oku(b) || b != 0x00) return uyar("1. port sinamasi gecmedi");
    if (!komut(0xAE)) return uyar("1. port acilamadi");
    if (!veri_yaz(0xFF)) return uyar("sifirlama gonderilemedi");
    uint8_t ack = 0, bat = 0;
    if (!veri_oku(ack, SIFIRLAMA_MS) || !veri_oku(bat, SIFIRLAMA_MS) || ack != 0xFA || bat != 0xAA)
        return uyar("klavye sifirlamaya FA AA ile cevap vermedi");
    const uint8_t maske = durum.led_maskesi();
    uint8_t a1 = 0, a2 = 0;
    if (veri_yaz(0xED) && veri_oku(a1) && a1 == 0xFA && veri_yaz(maske) && veri_oku(a2) && a2 == 0xFA) durum.led_onay = maske;
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + IRQ, isleyici);
    ioapic::isa_ac(IRQ);
    if (!yapilandirma_yaz(static_cast<uint8_t>((yap | YAP_IRQ1) & ~YAP_PORT1_KAPALI))) return uyar("IRQ1 acilamadi");
    kurulu = true;
    seri::yaz("Klavye    : PS/2 (8042), oz sinama 0x55, sifirlama FA AA; IRQ1 -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_ISA_TABANI + IRQ);
    seri::yaz(", set 1 (ceviri), Turkce Q; ");
    seri::yaz(durum.led_onay == maske ? "Num Lock acik (LED onaylandi)\n" : "LED komutu onaylanmadi\n");
    return true;
}
uint8_t anlik_degistirici() { return durum.degistirici(); }
bool oku(Olay& o)
{
    cpu::KesmesizBolge bolge;
    if (bas == son) return false;
    o = halka[bas];
    bas = (bas + 1) % HALKA;
    return true;
}
uint64_t kayip() { return kayip_sayisi; }
uint32_t yazilabilir(uint32_t i)
{
    for (const Harita& h : TR_Q.h) {
        const uint16_t sutun[] = {h.normal, h.shift, h.altgr, h.shift_altgr};
        for (const uint16_t c : sutun)
            if (c >= 0x20 && i-- == 0) return c;
    }
    for (const Bilesim& b : BILESIMLER)
        for (int j = 0; b.sonuc[j]; j++)
            if (i-- == 0) return b.sonuc[j];
    return 0;
}
void durum_yaz()
{
    if (!kurulu) {
        seri::yaz("klavye: yok\n");
        return;
    }
    Durum d;
    {
        cpu::KesmesizBolge bolge;
        d = durum;
    }
    const auto acik = [](bool v) { seri::yaz(v ? "acik" : "kapali"); };
    seri::yaz("klavye: Num Lock ");
    acik(d.num);
    seri::yaz(", Caps Lock ");
    acik(d.caps);
    seri::yaz(", Scroll Lock ");
    acik(d.kaydirma);
    seri::yaz("; LED ");
    if (d.led_onay == 0xFF) seri::yaz("onaylanmadi");
    else {
        const char* adlar[] = {"scroll", "num", "caps"};
        bool ilk = true;
        for (int i = 0; i < 3; i++)
            if (d.led_onay >> i & 1) {
                seri::yaz(ilk ? "" : "+");
                seri::yaz(adlar[i]);
                ilk = false;
            }
        seri::yaz(ilk ? "sonuk" : "");
        seri::yaz(d.led_onay == d.led_maskesi() ? " onayli" : " eski");
    }
    seri::yaz("; olu tus ");
    if (d.olu) seri::yaz_utf8(d.olu);
    else seri::yaz("yok");
    seri::yaz("; kayip ");
    seri::yaz_sayi(kayip_sayisi);
    seri::yaz("\n");
}
void oz_sinama()
{
    struct Ornek { const char* ad; uint8_t baytlar[8]; int adet; uint32_t beklenen; uint8_t degistirici; };
    const Ornek ornekler[] = {
        {"i tusu (0x17)",         {0x17},                         1, u'ı', 0},
        {"Shift + 0x17",          {0x2A, 0x17},                   2, 'I', SHIFT},
        {"' tusu (0x28)",         {0xAA, 0x28},                   2, 'i', 0},
        {"Shift + 0x28",          {0x2A, 0x28},                   2, u'İ', SHIFT},
        {"Caps + 0x28",           {0xAA, 0x3A, 0x28},             3, u'İ', CAPS},
        {"Caps + Shift + 0x17",   {0x2A, 0x17},                   2, u'ı', SHIFT | CAPS},
        {"Caps + Shift + 1",      {0x02},                         1, '!', SHIFT | CAPS},
        {"AltGr + q",             {0xAA, 0xBA, 0x3A, 0xBA, 0xE0, 0x38, 0x10}, 7, '@', ALTGR},
        {"AltGr + < (0x56)",      {0x56},                         1, '|', ALTGR},
        {"Pause dizisi yutulur",  {0xE0, 0xB8, 0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5}, 8, 0, 0xFF},
        {"sahte Shift + ok",      {0xE0, 0x2A, 0xE0, 0x48},       4, 0, 0},
        {"Enter",                 {0x1C},                         1, '\n', 0},
    };
    Durum d;
    for (const Ornek& o : ornekler) {
        Olay son_olay{};
        bool olay_var = false;
        for (int i = 0; i < o.adet; i++) {
            Olay c[2];
            const int m = bayt_isle(d, o.baytlar[i], c, 0);
            if (m) {
                olay_var = true;
                son_olay = c[m - 1];
            }
        }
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
    if (d.sol_shift || d.e0 || d.olu) cokme::panik("klavye oz sinama: cozucu durumu sizdi");

    struct OluOrnek { const char* ad; uint8_t baytlar[10]; int adet; char16_t beklenen[3]; };
    const OluOrnek olu_ornekler[] = {
        {"AltGr+g, e",             {0xE0, 0x38, 0x1A, 0xE0, 0xB8, 0x12},             6, u"ë"},
        {"AltGr+s, Shift+e",       {0xE0, 0x38, 0x27, 0xE0, 0xB8, 0x2A, 0x12, 0xAA}, 8, u"É"},
        {"AltGr+virgul, a",        {0xE0, 0x38, 0x2B, 0xE0, 0xB8, 0x1E},             6, u"à"},
        {"AltGr+u, n",             {0xE0, 0x38, 0x1B, 0xE0, 0xB8, 0x31},             6, u"ñ"},
        {"Shift+3, i",             {0x2A, 0x04, 0xAA, 0x28},                         4, u"î"},
        {"Shift+3, 0x17",          {0x2A, 0x04, 0xAA, 0x17},                         4, u"î"},
        {"Shift+3, Shift+i",       {0x2A, 0x04, 0x28, 0xAA},                         4, u"Î"},
        {"Caps, Shift+3, a",       {0x3A, 0xBA, 0x2A, 0x04, 0xAA, 0x1E, 0x3A, 0xBA}, 8, u"Â"},
        {"AltGr+s, bosluk",        {0xE0, 0x38, 0x27, 0xE0, 0xB8, 0x39},             6, u"´"},
        {"AltGr+u, x",             {0xE0, 0x38, 0x1B, 0xE0, 0xB8, 0x2D},             6, u"~x"},
        {"Shift+3 iki kez",        {0x2A, 0x04, 0x04, 0xAA},                         4, u"^"},
        {"AltGr+s, Shift+3, a",    {0xE0, 0x38, 0x27, 0xE0, 0xB8, 0x2A, 0x04, 0xAA, 0x1E}, 9, u"´â"},
        {"AltGr+s, geri, a",       {0xE0, 0x38, 0x27, 0xE0, 0xB8, 0x0E, 0x1E},       7, u"a"},
        {"AltGr+u, Ctrl+c",        {0xE0, 0x38, 0x1B, 0xE0, 0xB8, 0x1D, 0x2E, 0x9D}, 8, u"c"},
        {"Ctrl+Shift+3, a",        {0x1D, 0x2A, 0x04, 0xAA, 0x9D, 0x1E},             6, u"^a"},
    };
    for (const OluOrnek& o : olu_ornekler) {
        Durum t;
        const Besleme s = besle(t, o.baytlar, o.adet, 0);
        sina(ayni_mi(s, o.beklenen) && !t.olu && !t.altgr && !t.sol_shift, o.ad);
    }
    const OluOrnek altgr_ornekler[] = {
        {"AltGr+t",                {0xE0, 0x38, 0x14, 0xE0, 0xB8},                         5, u"₺"},
        {"AltGr+0x17",             {0xE0, 0x38, 0x17, 0xE0, 0xB8},                         5, u"i"},
        {"Shift+AltGr+0x17",       {0x2A, 0xE0, 0x38, 0x17, 0xE0, 0xB8, 0xAA},             7, u"İ"},
        {"AltGr+0x29",             {0xE0, 0x38, 0x29, 0xE0, 0xB8},                         5, u"<"},
        {"Caps, AltGr+a",          {0x3A, 0xBA, 0xE0, 0x38, 0x1E, 0xE0, 0xB8},             7, u"Æ"},
        {"Caps, Shift+AltGr+a",    {0x3A, 0xBA, 0x2A, 0xE0, 0x38, 0x1E, 0xE0, 0xB8, 0xAA}, 9, u"æ"},
        {"Caps, AltGr+t",          {0x3A, 0xBA, 0xE0, 0x38, 0x14, 0xE0, 0xB8},             7, u"₺"},
        {"Shift+AltGr+q",          {0x2A, 0xE0, 0x38, 0x10, 0xE0, 0xB8, 0xAA},             7, u""},
        {"Ctrl+Alt+q",             {0x1D, 0x38, 0x10, 0xB8, 0x9D},                         5, u"@"},
        {"Ctrl+Alt+g, e",          {0x1D, 0x38, 0x1A, 0xB8, 0x9D, 0x12},                   6, u"ë"},
        {"sag Ctrl+Alt+Shift+0x17", {0xE0, 0x1D, 0x38, 0x2A, 0x17, 0xAA, 0xB8, 0xE0, 0x9D}, 9, u"İ"},
        {"Ctrl+Alt+c",             {0x1D, 0x38, 0x2E, 0xB8, 0x9D},                         5, u"c"},
    };
    for (const OluOrnek& o : altgr_ornekler) {
        Durum t;
        const Besleme s = besle(t, o.baytlar, o.adet, 0);
        sina(ayni_mi(s, o.beklenen) && !t.olu && !t.altgr && !t.sol_shift, o.ad);
    }
    const uint8_t ctrl_alt_q[] = {0x1D, 0x38, 0x10}, ctrl_alt_c[] = {0x1D, 0x38, 0x2E};
    Durum ca;
    Olay co[2];
    int cn = 0;
    for (const uint8_t b : ctrl_alt_q) cn = bayt_isle(ca, b, co, 0);
    sina(cn == 1 && co[0].karakter == '@' && co[0].degistirici == ALTGR, "Ctrl+Alt+q AltGr olarak gider, Ctrl kisayolu sayilmaz");
    Durum cc;
    for (const uint8_t b : ctrl_alt_c) cn = bayt_isle(cc, b, co, 0);
    sina(cn == 1 && co[0].karakter == 'c' && co[0].degistirici == (CTRL | ALT), "AltGr karakteri olmayan Ctrl+Alt kisayol kalir");

    const uint8_t fa = 0xFA, fe[] = {0xFE, 0xFE, 0xFE, 0xFE};
    const uint8_t caps[] = {0x3A, 0xBA}, caps_tekrar[] = {0x3A, 0x3A, 0x3A, 0x3A, 0xBA}, kaydirma[] = {0x46, 0xC6}, num[] = {0x45, 0xC5};
    Durum l;
    l.led_onay = l.led_maskesi();
    Besleme s = besle(l, caps_tekrar, 5, 0);
    sina(l.caps && s.gn == 1 && s.g[0] == 0xED, "basili tutulan Caps bir kez doner, LED komutu gider");
    s = besle(l, &fa, 1, 1);
    sina(s.gn == 1 && s.g[0] == 0x06, "ED onayindan sonra Num + Caps maskesi gider");
    s = besle(l, caps, 2, 2);
    sina(s.gn == 0 && !l.caps, "maske onaylanmadan yeni komut gitmez");
    s = besle(l, &fa, 1, 3);
    sina(l.led_onay == 0x06 && s.gn == 1 && s.g[0] == 0xED, "onaylanan maske eskiyse komut yeniden baslar");
    s = besle(l, &fa, 1, 4);
    sina(s.gn == 1 && s.g[0] == 0x02, "yeniden gonderilen maske guncel durumdur");
    s = besle(l, &fa, 1, 5);
    sina(s.gn == 0 && l.led_onay == 0x02 && l.led_adim == LED_BOS, "son onayla LED durumu kapanir");
    s = besle(l, &fa, 1, 6);
    sina(s.gn == 0 && l.led_onay == 0x02, "beklenmeyen ACK yok sayilir");
    s = besle(l, kaydirma, 2, 10);
    s = besle(l, fe, 4, 11);
    sina(s.gn == 3 && s.g[0] == 0xED && s.g[2] == 0xED && l.led_adim == LED_BOS && l.led_onay == 0x02, "FE uc kez yeniden gonderir, sonra vazgecer");
    s = besle(l, caps, 2, 20);
    s = besle(l, kaydirma, 2, 20 + LED_ZAMAN_ASIMI_MS - 1);
    sina(s.gn == 0, "yanit beklenirken zaman asimi dolmadan komut gitmez");
    s = besle(l, kaydirma, 2, 20 + LED_ZAMAN_ASIMI_MS);
    sina(s.gn == 1 && s.g[0] == 0xED, "yanitsiz kalan LED komutu zaman asiminda yeniden baslar");

    Durum n;
    const uint8_t kp8 = 0x48, kp_nokta = 0x53, kp_eksi = 0x4A;
    s = besle(n, num, 2, 0);
    sina(!n.num && s.gn == 1 && s.g[0] == 0xED, "Num Lock kapanir, LED komutu gider");
    s = besle(n, &kp8, 1, 0);
    sina(s.kn == 0 && s.tus == TUS_YUKARI, "Num Lock kapaliyken tus takimi 8 yukari oktur");
    s = besle(n, &kp_nokta, 1, 0);
    sina(s.kn == 0 && s.tus == TUS_SIL, "Num Lock kapaliyken tus takimi noktasi Sil'dir");
    s = besle(n, &kp_eksi, 1, 0);
    sina(s.kn == 1 && s.k[0] == '-', "tus takimi eksisi Num Lock'tan etkilenmez");
    s = besle(n, num, 2, 0);
    s = besle(n, &kp8, 1, 0);
    sina(n.num && s.kn == 1 && s.k[0] == '8' && s.tus == 0x48, "Num Lock acikken tus takimi rakam yazar");

    seri::yaz("klavye oz sinama: ");
    seri::yaz_sayi(sizeof(ornekler) / sizeof(ornekler[0]));
    seri::yaz(" dizi dogru cozuldu (U+0131/I/i/U+0130, Caps XOR Shift, AltGr, E0, Pause); ");
    seri::yaz_sayi(sizeof(olu_ornekler) / sizeof(olu_ornekler[0]));
    seri::yaz(" olu tus dizisi, ");
    seri::yaz_sayi(sizeof(altgr_ornekler) / sizeof(altgr_ornekler[0]));
    seri::yaz(" AltGr dizisi, 15 kilit/LED durumu dogru.\n");
}

}
