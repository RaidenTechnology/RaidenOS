#include "rtc.hpp"
#include "../arch/x86_64/io.hpp"
#include "../cokme.hpp"
#include "../zaman.hpp"
#include "seri.hpp"

namespace rtc {

namespace {

constexpr uint64_t GUN = 86400;
uint64_t acilis_sn, acilis_ms;

uint8_t oku(uint8_t r)
{
    io::outb(0x70, r);
    return io::inb(0x71);
}
bool guncelleniyor() { return oku(0x0A) & 0x80; }
void ham(uint8_t* h)
{
    constexpr uint8_t YAZMACLAR[] = {0x00, 0x02, 0x04, 0x07, 0x08, 0x09, 0x32};
    for (uint32_t i = 0; i < sizeof YAZMACLAR; i++) h[i] = oku(YAZMACLAR[i]);
}
uint32_t bcd(uint8_t v, bool ikili) { return ikili ? v : (v >> 4) * 10u + (v & 15u); }
bool cmos(Tarih& t)
{
    uint8_t a[7], b[7];
    for (uint32_t deneme = 0; deneme < 64; deneme++) {
        for (uint32_t s = 0; guncelleniyor() && s < 1000000; s++) {}
        ham(a);
        for (uint32_t s = 0; guncelleniyor() && s < 1000000; s++) {}
        ham(b);
        bool ayni = true;
        for (uint32_t i = 0; i < 7; i++) ayni = ayni && a[i] == b[i];
        if (!ayni) continue;
        const uint8_t kip = oku(0x0B);
        const bool ikili = kip & 4, pm = !(kip & 2) && (b[2] & 0x80);
        t.saniye = bcd(b[0], ikili);
        t.dakika = bcd(b[1], ikili);
        t.saat = bcd(static_cast<uint8_t>(b[2] & 0x7F), ikili);
        if (!(kip & 2)) t.saat = t.saat % 12 + (pm ? 12 : 0);
        t.gun = bcd(b[3], ikili);
        t.ay = bcd(b[4], ikili);
        const uint32_t yuzyil = bcd(b[6], ikili);
        t.yil = (yuzyil >= 19 && yuzyil <= 21 ? yuzyil * 100 : 2000) + bcd(b[5], ikili);
        return t.ay >= 1 && t.ay <= 12 && t.gun >= 1 && t.gun <= 31 && t.saat < 24 && t.dakika < 60 && t.saniye < 60;
    }
    return false;
}
uint64_t gunler(uint32_t y, uint32_t a, uint32_t g)
{
    const uint64_t yy = y - (a <= 2);
    const uint64_t donem = yy / 400, yd = yy - donem * 400;
    const uint64_t yg = (153 * (a > 2 ? a - 3 : a + 9) + 2) / 5 + g - 1;
    return donem * 146097 + yd * 365 + yd / 4 - yd / 100 + yg - 719468;
}
uint32_t iki(char* h, uint32_t n, uint32_t azami, uint32_t d)
{
    if (n + 2 < azami) {
        h[n++] = static_cast<char>('0' + d / 10 % 10);
        h[n++] = static_cast<char>('0' + d % 10);
    }
    return n;
}
uint32_t harf(char* h, uint32_t n, uint32_t azami, char c)
{
    if (n + 1 < azami) h[n++] = c;
    return n;
}

}

uint64_t birlestir(const Tarih& t) { return gunler(t.yil, t.ay, t.gun) * GUN + t.saat * 3600ull + t.dakika * 60ull + t.saniye; }
void coz(uint64_t sn, Tarih& t)
{
    const uint64_t z = sn / GUN + 719468, kalan = sn % GUN;
    const uint64_t donem = z / 146097, dg = z - donem * 146097;
    const uint64_t yd = (dg - dg / 1460 + dg / 36524 - dg / 146096) / 365;
    const uint64_t yg = dg - (365 * yd + yd / 4 - yd / 100), ap = (5 * yg + 2) / 153;
    t.gun = static_cast<uint32_t>(yg - (153 * ap + 2) / 5 + 1);
    t.ay = static_cast<uint32_t>(ap < 10 ? ap + 3 : ap - 9);
    t.yil = static_cast<uint32_t>(yd + donem * 400 + (t.ay <= 2));
    t.saat = static_cast<uint32_t>(kalan / 3600);
    t.dakika = static_cast<uint32_t>(kalan / 60 % 60);
    t.saniye = static_cast<uint32_t>(kalan % 60);
}
uint32_t fat(uint64_t sn)
{
    Tarih t;
    coz(sn, t);
    if (t.yil < 1980) return 1u << 21 | 1u << 16;
    if (t.yil > 2107) return 127u << 25 | 12u << 21 | 31u << 16 | 23u << 11 | 59u << 5 | 29u;
    return (t.yil - 1980) << 25 | t.ay << 21 | t.gun << 16 | t.saat << 11 | t.dakika << 5 | t.saniye / 2;
}
uint64_t fattan(uint32_t f)
{
    const Tarih t{1980 + (f >> 25), f >> 21 & 15, f >> 16 & 31, f >> 11 & 31, f >> 5 & 63, (f & 31) * 2};
    if (t.ay < 1 || t.ay > 12 || t.gun < 1 || t.saat > 23 || t.dakika > 59 || t.saniye > 59) return 0;
    return birlestir(t);
}
uint32_t metin(uint64_t sn, char* h, uint32_t azami)
{
    Tarih t;
    coz(sn, t);
    uint32_t n = iki(h, iki(h, 0, azami, t.yil / 100), azami, t.yil);
    n = iki(h, harf(h, n, azami, '-'), azami, t.ay);
    n = iki(h, harf(h, n, azami, '-'), azami, t.gun);
    n = iki(h, harf(h, n, azami, ' '), azami, t.saat);
    n = iki(h, harf(h, n, azami, ':'), azami, t.dakika);
    n = iki(h, harf(h, n, azami, ':'), azami, t.saniye);
    if (azami) h[n] = 0;
    return n;
}
void kur()
{
    Tarih t;
    acilis_ms = zaman::ms();
    seri::yaz("Saat      : ");
    if (!cmos(t)) {
        acilis_sn = 0;
        seri::yaz("RTC okunamadi\n");
        return;
    }
    acilis_sn = birlestir(t);
    char b[24];
    metin(acilis_sn, b, sizeof b);
    seri::yaz(b);
    seri::yaz(" (RTC)\n");
}
uint64_t simdi() { return acilis_sn ? acilis_sn + (zaman::ms() - acilis_ms) / 1000 : 0; }
void oz_sinama()
{
    uint32_t sinanan = 0;
    auto sina = [&](bool kosul, const char* neden) {
        if (!kosul) cokme::panik(neden);
        sinanan++;
    };
    sina(gunler(1970, 1, 1) == 0 && gunler(2000, 3, 1) == 11017 && gunler(2026, 11, 27) == 20784, "rtc: gun sayimi yanlis");
    const Tarih ornek[] = {{1970, 1, 1, 0, 0, 0}, {2000, 2, 29, 23, 59, 59}, {2026, 11, 27, 13, 45, 6}, {2100, 3, 1, 0, 0, 1}, {2024, 12, 31, 12, 0, 0}};
    for (const Tarih& o : ornek) {
        Tarih d;
        coz(birlestir(o), d);
        sina(d.yil == o.yil && d.ay == o.ay && d.gun == o.gun && d.saat == o.saat && d.dakika == o.dakika && d.saniye == o.saniye, "rtc: tarih gidip donmedi");
    }
    const uint64_t s = birlestir({2026, 11, 27, 13, 45, 7});
    sina(fat(s) == (46u << 25 | 11u << 21 | 27u << 16 | 13u << 11 | 45u << 5 | 3u), "rtc: FAT tarihi yanlis paketlendi");
    sina(fattan(fat(s)) == s - 1, "rtc: FAT tarihi geri cozulmedi");
    sina(fat(0) == (1u << 21 | 1u << 16) && fattan(0) == 0 && fattan(13u << 21 | 1u << 16) == 0, "rtc: FAT sinir degeri yanlis");
    char b[24];
    sina(metin(s, b, sizeof b) == 19 && b[4] == '-' && b[10] == ' ' && b[18] == '7' && !b[19], "rtc: metin bicimi yanlis");
    sina(metin(s, b, 8) == 7 && !b[7], "rtc: metin siniri asildi");
    seri::yaz("Saat sinamasi: ");
    seri::yaz_sayi(sinanan);
    seri::yaz(" durum dogru\n");
}

}
