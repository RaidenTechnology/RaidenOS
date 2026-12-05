#include "denetim.hpp"
#include "arch/x86_64/cpu.hpp"
#include "cokme.hpp"
#include "dosya/dosya.hpp"
#include "gorev.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"
#include "../user/rt/sha256_ham.hpp"

namespace denetim {

namespace {

constexpr uint32_t HALKA = 128;
constexpr uint32_t EK_AZAMI = 48;
constexpr uint32_t AD_AZAMI = 16;
struct Kayit {
    uint64_t sira;
    uint64_t ilk_ms, son_ms;
    uint64_t surec, deger, deger2;
    uint32_t tekrar;
    uint8_t ek_boy;
    bool kesik, yazildi;
    Olay olay;
    char ad[AD_AZAMI];
    char ek[EK_AZAMI];
};
struct Halka {
    Kayit k[HALKA];
    uint64_t toplam;
};
Halka ana;
bool ayni_bayt(const char* a, const char* b, uint32_t boy)
{
    for (uint32_t i = 0; i < boy; i++)
        if (a[i] != b[i]) return false;
    return true;
}
void ekle(Halka& h, uint64_t simdi, Olay olay, uint64_t surec, const char* ad, uint64_t deger, uint64_t deger2, const char* ek, uint32_t ek_boy)
{
    if (!ek) ek_boy = 0;
    const bool kesik = ek_boy > EK_AZAMI;
    const uint32_t boy = kesik ? EK_AZAMI : ek_boy;
    if (h.toplam) {
        Kayit& s = h.k[(h.toplam - 1) % HALKA];
        if (s.olay == olay && s.surec == surec && s.deger == deger && s.deger2 == deger2 && !kesik && !s.kesik && !s.yazildi && s.ek_boy == boy && ayni_bayt(s.ek, ek, boy) && s.tekrar < 0xFFFFFFFFu) {
            s.tekrar++;
            s.son_ms = simdi;
            return;
        }
    }
    Kayit& y = h.k[h.toplam % HALKA];
    h.toplam++;
    y.sira = h.toplam;
    y.ilk_ms = y.son_ms = simdi;
    y.surec = surec;
    y.deger = deger;
    y.deger2 = deger2;
    y.tekrar = 1;
    y.ek_boy = static_cast<uint8_t>(boy);
    y.kesik = kesik;
    y.yazildi = false;
    y.olay = olay;
    uint32_t i = 0;
    for (; ad && ad[i] && i + 1 < AD_AZAMI; i++) y.ad[i] = ad[i];
    y.ad[i] = 0;
    for (i = 0; i < boy; i++) y.ek[i] = ek[i];
}
char temiz(char c)
{
    const auto b = static_cast<uint8_t>(c);
    return b >= 0x20 && b < 0x7F ? c : '?';
}
struct Dokum {
    char* b;
    uint64_t n, azami;
    void c(char k)
    {
        if (n < azami) b[n++] = k;
    }
    void m(const char* s)
    {
        while (*s) c(*s++);
    }
    void sayi(uint64_t v)
    {
        char t[20];
        int i = 0;
        do {
            t[i++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v);
        while (i) c(t[--i]);
    }
    void hex(uint64_t v)
    {
        constexpr char HANE[] = "0123456789ABCDEF";
        m("0x");
        for (int i = 60; i >= 0; i -= 4) c(HANE[v >> i & 0xF]);
    }
    void sure(uint64_t ms)
    {
        sayi(ms / 1000);
        c('.');
        c(static_cast<char>('0' + ms % 1000 / 100));
        c(static_cast<char>('0' + ms % 100 / 10));
        c(static_cast<char>('0' + ms % 10));
        m(" s");
    }
};
const char* olay_adi(Olay o)
{
    switch (o) {
    case Olay::RootGiris: return "root-giris";
    case Olay::RootYanlis: return "root-yanlis";
    case Olay::RootCikis: return "root-cikis";
    case Olay::YetkiReddi: return "yetki-reddi";
    case Olay::CagriReddi: return "cagri-reddi";
    case Olay::DosyaReddi: return "dosya-reddi";
    case Olay::Cokme: return "cokme";
    case Olay::Sinama: return "sinama";
    case Olay::Uygulama: return "uygulama";
    case Olay::UygulamaSiniri: return "uygulama-sinir";
    }
    return "?";
}
void ek_yaz(Dokum& d, const char* on, const Kayit& k)
{
    d.m(on);
    for (uint32_t i = 0; i < k.ek_boy; i++) d.c(temiz(k.ek[i]));
    if (k.kesik) d.m("...");
}
void satir_yaz(Dokum& d, const Kayit& k)
{
    d.c('#');
    d.sayi(k.sira);
    d.c(' ');
    d.sure(k.ilk_ms);
    d.c(' ');
    d.m(olay_adi(k.olay));
    d.m(" surec ");
    d.sayi(k.surec);
    d.m(" (");
    for (uint32_t i = 0; i < AD_AZAMI && k.ad[i]; i++) d.c(temiz(k.ad[i]));
    d.c(')');
    switch (k.olay) {
    case Olay::RootGiris: ek_yaz(d, " kaynak ", k); break;
    case Olay::RootYanlis:
        ek_yaz(d, " kaynak ", k);
        if (k.deger) d.m(" satir siniri asildi");
        break;
    case Olay::RootCikis: break;
    case Olay::YetkiReddi: ek_yaz(d, " istenen ", k); break;
    case Olay::CagriReddi:
        d.m(" cagri ");
        d.sayi(k.deger);
        break;
    case Olay::DosyaReddi:
        d.m(" cagri ");
        d.sayi(k.deger);
        if (k.ek_boy) ek_yaz(d, " yol ", k);
        else d.m(" yol okunamadi");
        break;
    case Olay::Cokme:
        d.c(' ');
        d.m(cokme::istisna_adi(k.deger));
        d.m(" RIP ");
        d.hex(k.deger2);
        break;
    case Olay::Sinama: ek_yaz(d, " yol ", k); break;
    case Olay::Uygulama: ek_yaz(d, " ", k); break;
    case Olay::UygulamaSiniri: d.m(" olay atlandi"); break;
    }
    if (k.tekrar > 1) {
        d.m(" x");
        d.sayi(k.tekrar);
        d.m(", son ");
        d.sure(k.son_ms);
    }
    d.c('\n');
}

constexpr uint32_t SATIR_AZAMI = 512, OZET_HEX = 64, ALAN_SAYISI = 14;
constexpr uint64_t KAYIT_AZAMI = 16ull * 1024 * 1024;
constexpr char YOL[] = "/disk/denetim.kayit";
constexpr uint64_t YOL_BOY = sizeof YOL - 1;
bool disk_etkin, yarim;
uint64_t disk_toplam, disk_sira, disk_acilis, disk_boy;
char zincir[OZET_HEX];
Halka disk_kopya;
char disk_tampon[HALKA * SATIR_AZAMI + 2 * SATIR_AZAMI];
uint32_t utf8_boy(const char* s, uint32_t kalan)
{
    const auto b = [s](uint32_t i) { return static_cast<uint8_t>(s[i]); };
    const uint8_t c = b(0);
    uint32_t n;
    if (c >= 0xC2 && c <= 0xDF) n = 2;
    else if (c >= 0xE0 && c <= 0xEF) n = 3;
    else if (c >= 0xF0 && c <= 0xF4) n = 4;
    else return 0;
    if (n > kalan) return 0;
    for (uint32_t i = 1; i < n; i++)
        if ((b(i) & 0xC0) != 0x80) return 0;
    if ((c == 0xE0 && b(1) < 0xA0) || (c == 0xED && b(1) > 0x9F) || (c == 0xF0 && b(1) < 0x90) || (c == 0xF4 && b(1) > 0x8F)) return 0;
    return n;
}
struct Yazici {
    char* b;
    uint32_t n;
    void c(char k) { b[n++] = k; }
    void m(const char* s)
    {
        while (*s) c(*s++);
    }
    void sayi(uint64_t v)
    {
        char t[20];
        int i = 0;
        do {
            t[i++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v);
        while (i) c(t[--i]);
    }
    void alan(const char* s, uint32_t boy)
    {
        constexpr char HEX[] = "0123456789ABCDEF";
        for (uint32_t i = 0; i < boy; i++) {
            const auto k = static_cast<uint8_t>(s[i]);
            if (k >= 0x20 && k < 0x7F && k != '|' && k != '%') {
                c(s[i]);
            } else if (const uint32_t u = k >= 0x80 ? utf8_boy(s + i, boy - i) : 0) {
                for (uint32_t j = 0; j < u; j++) c(s[i + j]);
                i += u - 1;
            } else {
                c('%');
                c(HEX[k >> 4]);
                c(HEX[k & 15]);
            }
        }
    }
};
uint32_t ad_boy(const char* ad)
{
    uint32_t n = 0;
    while (n < AD_AZAMI && ad[n]) n++;
    return n;
}
void disk_satir(Yazici& y, const char* olay, uint64_t ilk, uint64_t son, uint32_t tekrar, uint64_t surec, const char* ad, uint64_t deger, uint64_t deger2, bool kesik, const char* ek, uint32_t ek_boy)
{
    constexpr char HEX[] = "0123456789abcdef";
    const uint32_t bas = y.n;
    const auto say = [&y](uint64_t v) {
        y.sayi(v);
        y.c('|');
    };
    disk_sira++;
    y.m("R1|");
    say(disk_sira);
    say(disk_acilis);
    y.m(olay);
    y.c('|');
    say(ilk);
    say(son);
    say(tekrar);
    say(surec);
    y.alan(ad, ad_boy(ad));
    y.c('|');
    say(deger);
    say(deger2);
    y.c(kesik ? '1' : '0');
    y.c('|');
    y.alan(ek, ek_boy);
    Sha256Ham h;
    h.ekle(zincir, OZET_HEX);
    h.ekle("|", 1);
    h.ekle(y.b + bas, y.n - bas);
    unsigned char o[32];
    h.bitir(o);
    y.c('|');
    for (uint32_t i = 0; i < 32; i++) {
        zincir[2 * i] = HEX[o[i] >> 4];
        zincir[2 * i + 1] = HEX[o[i] & 15];
    }
    for (const char k : zincir) y.c(k);
    y.c('\n');
}
long dosyaya_yaz(const char* b, uint32_t n)
{
    const long d = dosya::ac(YOL, YOL_BOY, abi::KIP_EKLE);
    if (d < 0) return d;
    const long r = dosya::yaz(static_cast<int>(d), reinterpret_cast<const uint8_t*>(b), n);
    dosya::kapat(static_cast<int>(d), abi::KIP_EKLE);
    if (r > 0) {
        disk_boy += static_cast<uint64_t>(r);
        yarim = b[r - 1] != '\n';
    }
    return r;
}
void zincir_sifirla()
{
    for (char& k : zincir) k = '0';
}
void bosalt()
{
    uint64_t toplam, kayip = 0;
    {
        cpu::KesmesizBolge bolge;
        toplam = ana.toplam;
        if (toplam == disk_toplam) return;
        if (toplam - disk_toplam > HALKA) kayip = toplam - HALKA - disk_toplam;
        for (uint64_t s = disk_toplam + kayip; s < toplam; s++) ana.k[s % HALKA].yazildi = true;
        disk_kopya = ana;
    }
    const uint64_t eski_sira = disk_sira;
    char eski_zincir[OZET_HEX];
    for (uint32_t i = 0; i < OZET_HEX; i++) eski_zincir[i] = zincir[i];
    Yazici y{disk_tampon, 0};
    const uint64_t simdi = zaman::ms();
    const bool sinirda = disk_boy >= KAYIT_AZAMI;
    const uint32_t onek = yarim ? 1 : 0;
    if (yarim) y.c('\n');
    if (sinirda) {
        disk_satir(y, "sinir", simdi, simdi, 1, 0, "cekirdek", toplam - disk_toplam, 0, false, "", 0);
    } else {
        if (kayip) disk_satir(y, "kayip", simdi, simdi, 1, 0, "cekirdek", kayip, 0, false, "", 0);
        for (uint64_t s = disk_toplam + kayip; s < toplam; s++) {
            const Kayit& k = disk_kopya.k[s % HALKA];
            disk_satir(y, olay_adi(k.olay), k.ilk_ms, k.son_ms, k.tekrar, k.surec, k.ad, k.deger, k.deger2, k.kesik, k.ek, k.ek_boy);
        }
    }
    const long r = dosyaya_yaz(disk_tampon, y.n);
    if (r == static_cast<long>(y.n)) {
        disk_toplam = toplam;
        if (sinirda) disk_etkin = false;
        return;
    }
    uint32_t tam = 0, son = 0;
    for (uint32_t i = onek; r > 0 && i < static_cast<uint32_t>(r); i++) {
        if (disk_tampon[i] == '\n') {
            tam++;
            son = i;
        }
    }
    disk_sira = eski_sira + tam;
    for (uint32_t i = 0; i < OZET_HEX; i++) zincir[i] = tam ? disk_tampon[son - OZET_HEX + i] : eski_zincir[i];
    if (tam && kayip) {
        disk_toplam += kayip;
        tam--;
    }
    disk_toplam += tam;
}
bool son_satir_cozumle(const char* t, uint32_t n, bool bastan)
{
    if (!n || t[n - 1] != '\n') return false;
    uint32_t bas = n - 1;
    while (bas && t[bas - 1] != '\n') bas--;
    if (!bas && !bastan) return false;
    uint32_t alanlar[ALAN_SAYISI + 1], adet = 1;
    alanlar[0] = bas;
    for (uint32_t i = bas; i + 1 < n; i++) {
        if (t[i] != '|') continue;
        if (adet == ALAN_SAYISI) return false;
        alanlar[adet++] = i + 1;
    }
    if (adet != ALAN_SAYISI) return false;
    alanlar[ALAN_SAYISI] = n;
    if (alanlar[1] - alanlar[0] != 3 || t[bas] != 'R' || t[bas + 1] != '1') return false;
    const auto sayi = [&](uint32_t alan, uint64_t& v) {
        const uint32_t a = alanlar[alan], s = alanlar[alan + 1] - 1;
        if (a == s || s - a > 19) return false;
        v = 0;
        for (uint32_t i = a; i < s; i++) {
            if (t[i] < '0' || t[i] > '9') return false;
            v = v * 10 + static_cast<uint64_t>(t[i] - '0');
        }
        return true;
    };
    uint64_t sira, acilis;
    if (!sayi(1, sira) || !sayi(2, acilis)) return false;
    const uint32_t oa = alanlar[ALAN_SAYISI - 1];
    if (alanlar[ALAN_SAYISI] - 1 - oa != OZET_HEX) return false;
    for (uint32_t i = 0; i < OZET_HEX; i++) {
        const char k = t[oa + i];
        if (!((k >= '0' && k <= '9') || (k >= 'a' && k <= 'f'))) return false;
    }
    disk_sira = sira;
    disk_acilis = acilis;
    for (uint32_t i = 0; i < OZET_HEX; i++) zincir[i] = t[oa + i];
    return true;
}
void disk_gorevi(void*)
{
    for (;;) {
        gorev::uyu(cpu::tsc() + zaman::tsc_hz());
        if (disk_etkin) bosalt();
    }
}

}

void kaydet(Olay olay, uint64_t surec, const char* ad, uint64_t deger, uint64_t deger2, const char* ek, uint32_t ek_boy)
{
    cpu::KesmesizBolge bolge;
    ekle(ana, zaman::ms(), olay, surec, ad, deger, deger2, ek, ek_boy);
}
uint64_t liste(char* hedef, uint64_t azami)
{
    static Halka kopya;
    {
        cpu::KesmesizBolge bolge;
        kopya = ana;
    }
    Dokum d{hedef, 0, azami};
    const uint64_t kayip = kopya.toplam > HALKA ? kopya.toplam - HALKA : 0;
    d.m("denetim kaydi: ");
    d.sayi(kopya.toplam);
    d.m(" satir, ");
    d.sayi(kayip);
    d.m(" kayip (halka ");
    d.sayi(HALKA);
    d.m(disk_etkin ? "); kalici kopya /disk/denetim.kayit\n" : "); bellekte, yeniden acilista silinir\n");
    for (uint64_t s = kayip; s < kopya.toplam; s++) satir_yaz(d, kopya.k[s % HALKA]);
    return d.n;
}
void disk_baslat()
{
    static char son[1024];
    zincir_sifirla();
    disk_sira = disk_acilis = disk_boy = 0;
    const auto olmadi = [] { seri::yaz("Denetim   : kalici kayit yok, disk yazilamiyor\n"); };
    const long d = dosya::ac(YOL, YOL_BOY, abi::KIP_OKU);
    if (d < 0 && d != abi::HATA_YOK) return olmadi();
    bool kopuk = false;
    if (d >= 0) {
        const long boy = dosya::uzunluk(static_cast<int>(d));
        disk_boy = boy > 0 ? static_cast<uint64_t>(boy) : 0;
        if (boy > 0) {
            const uint64_t ofs = disk_boy > sizeof son ? disk_boy - sizeof son : 0;
            const uint64_t kac = disk_boy - ofs;
            const long r = dosya::oku(static_cast<int>(d), ofs, reinterpret_cast<uint8_t*>(son), kac);
            kopuk = r != static_cast<long>(kac) || !son_satir_cozumle(son, static_cast<uint32_t>(kac), ofs == 0);
            yarim = kopuk && (r <= 0 || son[r - 1] != '\n');
        }
        dosya::kapat(static_cast<int>(d), abi::KIP_OKU);
    }
    disk_acilis++;
    Yazici y{disk_tampon, 0};
    if (yarim) y.c('\n');
    yarim = false;
    if (kopuk) disk_satir(y, "zincir-kopuk", 0, 0, 1, 0, "cekirdek", 0, 0, false, "", 0);
    disk_satir(y, "acilis", 0, 0, 1, 0, "cekirdek", 0, 0, false, "", 0);
    if (dosyaya_yaz(disk_tampon, y.n) != static_cast<long>(y.n) || !dosya::denetim_koru(YOL, YOL_BOY)) return olmadi();
    disk_toplam = ana.toplam;
    disk_etkin = true;
    if (!gorev::olustur("denetim", disk_gorevi, nullptr)) cokme::panik("denetim gorevi olusturulamadi");
    seri::yaz("Denetim   : /disk/denetim.kayit, acilis ");
    seri::yaz_sayi(disk_acilis);
    seri::yaz(kopuk ? ", onceki zincir kopuk\n" : "\n");
}
void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    static Halka h;
    h.toplam = 0;
    const auto son = [] (const Halka& x) -> const Kayit& { return x.k[(x.toplam - 1) % HALKA]; };
    ekle(h, 10, Olay::RootYanlis, 0, "kabuk", 0, 0, "seri", 4);
    ekle(h, 20, Olay::RootYanlis, 0, "kabuk", 0, 0, "seri", 4);
    sina(h.toplam == 1 && son(h).tekrar == 2 && son(h).ilk_ms == 10 && son(h).son_ms == 20, "denetim: ayni olay birlesmedi");
    ekle(h, 30, Olay::RootYanlis, 0, "kabuk", 0, 0, "klavye", 6);
    sina(h.toplam == 2, "denetim: farkli ek birlesti");
    ekle(h, 30, Olay::RootYanlis, 0, "kabuk", 0, 0, "klav", 4);
    sina(h.toplam == 3, "denetim: onek ek birlesti");
    ekle(h, 30, Olay::RootYanlis, 0, "kabuk", 1, 0, "klavye", 6);
    sina(h.toplam == 4, "denetim: farkli deger birlesti");
    ekle(h, 30, Olay::Cokme, 5, "a", 14, 1, nullptr, 0);
    ekle(h, 30, Olay::Cokme, 5, "a", 14, 2, nullptr, 0);
    sina(h.toplam == 6, "denetim: farkli deger2 birlesti");
    ekle(h, 30, Olay::Cokme, 6, "a", 14, 2, nullptr, 0);
    sina(h.toplam == 7, "denetim: farkli surec birlesti");
    ekle(h, 30, Olay::CagriReddi, 6, "a", 14, 2, nullptr, 0);
    sina(h.toplam == 8, "denetim: farkli olay birlesti");
    ekle(h, 30, Olay::RootCikis, 0, "kabuk", 0, 0, nullptr, 9);
    sina(son(h).ek_boy == 0 && !son(h).kesik, "denetim: eksiz kayda boy yazildi");
    static char uzun[EK_AZAMI + 1];
    for (auto& c : uzun) c = 'y';
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI);
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI);
    sina(son(h).ek_boy == EK_AZAMI && !son(h).kesik && son(h).tekrar == 2, "denetim: sinirdaki ek yanlis");
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI + 1);
    const uint64_t once = h.toplam;
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI + 1);
    sina(son(h).kesik && son(h).ek_boy == EK_AZAMI && h.toplam == once + 1, "denetim: kesik ek birlesti");
    ekle(h, 50, Olay::Cokme, 8, "abcdefghijklmnopqrstu", 0, 0, nullptr, 0);
    sina(son(h).ad[AD_AZAMI - 1] == 0 && son(h).ad[AD_AZAMI - 2] == 'o', "denetim: ad sinirda kesilmedi");
    for (uint64_t i = 0; i < HALKA; i++) ekle(h, 60, Olay::CagriReddi, 9, "b", i, 0, nullptr, 0);
    sina(h.toplam > HALKA && son(h).sira == h.toplam && son(h).deger == HALKA - 1, "denetim: halka donmedi");
    sina(h.k[h.toplam % HALKA].sira == h.toplam - HALKA + 1, "denetim: en eski kayit yanlis");
    bool kisa = true;
    for (const Kayit& k : h.k) kisa = kisa && k.ad[0] == 'b' && k.ad[1] == 0;
    sina(kisa, "denetim: ad sonlanmadi");
    h.k[(h.toplam - 1) % HALKA].tekrar = 0xFFFFFFFFu;
    const uint64_t dolu = h.toplam;
    ekle(h, 70, Olay::CagriReddi, 9, "b", HALKA - 1, 0, nullptr, 0);
    sina(h.toplam == dolu + 1 && son(h).tekrar == 1, "denetim: tekrar sayaci tasti");
    h.toplam = 0;
    ekle(h, 80, Olay::RootYanlis, 0, "kabuk", 0, 0, "seri", 4);
    h.k[0].yazildi = true;
    ekle(h, 81, Olay::RootYanlis, 0, "kabuk", 0, 0, "seri", 4);
    sina(h.toplam == 2 && h.k[0].tekrar == 1 && h.k[1].tekrar == 1 && !h.k[1].yazildi, "denetim: yazilmis kayit birlesti");
    static char st[SATIR_AZAMI * 2];
    const auto ayni_m = [](const char* a, uint32_t n, const char* b) {
        uint32_t i = 0;
        for (; i < n && b[i]; i++)
            if (a[i] != b[i]) return false;
        return i == n && !b[i];
    };
    Yazici y{st, 0};
    y.alan("a|b%\n\xC4\x9F\xC4", 8);
    sina(ayni_m(st, y.n, "a%7Cb%25%0A\xC4\x9F%C4"), "denetim: alan kodlamasi yanlis");
    y.n = 0;
    y.alan("\xC0\x80\xED\xA0\x80\xF4\x90\x80\x80\xE0\x80\x80\xF0\x80\x80\x80\xFF", 17);
    bool ascii = y.n == 51;
    for (uint32_t i = 0; i < y.n; i++) ascii = ascii && static_cast<uint8_t>(st[i]) < 0x80;
    sina(ascii, "denetim: gecersiz utf-8 ham yazildi");
    zincir_sifirla();
    disk_sira = 41;
    disk_acilis = 7;
    y.n = 0;
    disk_satir(y, "cokme", 1, 2, 3, 4, "a|b", 5, 6, true, "yol", 3);
    constexpr char GOVDE[] = "R1|42|7|cokme|1|2|3|4|a%7Cb|5|6|1|yol|";
    constexpr uint32_t GB = sizeof GOVDE - 1;
    sina(y.n == GB + OZET_HEX + 1 && st[y.n - 1] == '\n' && ayni_m(st, GB, GOVDE), "denetim: satir bicimi yanlis");
    char z[OZET_HEX];
    for (uint32_t i = 0; i < OZET_HEX; i++) z[i] = zincir[i];
    const auto cozulmez = [&](const char* neden, uint32_t n, bool bastan) {
        const uint64_t a = disk_sira;
        disk_sira = 999;
        sina(!son_satir_cozumle(st, n, bastan) && disk_sira == 999, neden);
        disk_sira = a;
    };
    cozulmez("denetim: yeni satirsiz son kabul edildi", y.n - 1, true);
    cozulmez("denetim: basi kesik satir kabul edildi", y.n, false);
    zincir_sifirla();
    disk_sira = disk_acilis = 0;
    sina(son_satir_cozumle(st, y.n, true) && disk_sira == 42 && disk_acilis == 7, "denetim: son satir okunmadi");
    for (uint32_t i = 0; i < OZET_HEX; i++) sina(zincir[i] == z[i], "denetim: zincir geri gelmedi");
    const auto boz = [&](uint32_t i, char k, const char* neden) {
        const char e = st[i];
        st[i] = k;
        cozulmez(neden, y.n, true);
        st[i] = e;
    };
    boz(1, '2', "denetim: surum 2 kabul edildi");
    boz(3, 'x', "denetim: sayisiz sira kabul edildi");
    boz(GB, 'G', "denetim: onaltilik disi ozet kabul edildi");
    boz(GB - 1, 'x', "denetim: eksik alan kabul edildi");
    boz(4, '|', "denetim: fazla alan kabul edildi");
    zincir_sifirla();
    disk_sira = disk_acilis = 0;
    sina(temiz('\x1B') == '?' && temiz('\n') == '?' && temiz(static_cast<char>(0xE2)) == '?' && temiz('\x7F') == '?' && temiz(' ') == ' ' && temiz('~') == '~', "denetim: temizleme yanlis");
    seri::yaz("denetim oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" kontrol gecti\n");
}

}
