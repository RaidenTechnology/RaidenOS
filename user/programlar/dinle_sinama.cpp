#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr uint64_t CEKIRDEK = 0xFFFFFFFF80000000;
constexpr uint64_t SATIR_AZAMI = 120;
char satir[SATIR_AZAMI + 1];
char cevap[SATIR_AZAMI + 32];

long satir_al(long t)
{
    uint64_t n = 0;
    const uint64_t bitis = saat_ms() + 10000;
    while (n < SATIR_AZAMI && saat_ms() < bitis) {
        char c;
        const long k = tcp_oku(t, &c, 1, 500);
        if (k == HATA_ZAMAN_ASIMI) continue;
        if (k <= 0) break;
        if (c == '\n') break;
        if (c == '\r') continue;
        satir[n++] = c >= 0x20 && c < 0x7F ? c : '?';
    }
    satir[n] = 0;
    return static_cast<long>(n);
}

void uc_yaz(uint64_t uc)
{
    const uint32_t ip = static_cast<uint32_t>(uc >> 16);
    for (int i = 3; i >= 0; i--) {
        yaz_sayi(ip >> (i * 8) & 0xFF);
        if (i) yaz(".");
    }
    yaz(":");
    yaz_sayi(uc & 0xFFFF);
}

long izinsiz()
{
    if (yetenekler() != 0) return 20;
    if (tcp_dinle(8080) != HATA_IZIN || tcp_kabul(0, 0) != HATA_IZIN || tcp_dinle_kapat(0) != HATA_IZIN || denetim_ekle("x", 1) != HATA_IZIN) return 21;
    yaz("dinle_sinama: izin yok dogru\n");
    return 0;
}

long sinirlar()
{
    if (yetenekler() != YET_DINLE) return 2;
    if (tcp_dinle(0) != HATA_DEGER || tcp_dinle(65536) != HATA_DEGER) return 3;
    const long n = tcp_dinle(8081);
    if (n < 0) return 4;
    if (tcp_dinle(8081) != HATA_MESGUL) return 5;
    if (tcp_kabul(n, 0) != HATA_ZAMAN_ASIMI) return 6;
    if (tcp_kabul(n, 0, reinterpret_cast<uint64_t*>(CEKIRDEK)) != HATA_ADRES) return 7;
    if (tcp_kabul(n, 3600001) != HATA_DEGER) return 8;
    for (long d = -1; d <= 4; d++)
        if (d != n && (tcp_kabul(d, 0) != HATA_TANITICI || tcp_dinle_kapat(d) != HATA_TANITICI)) return 9;
    if (tcp_bagla(0x0A000202, 8080) != HATA_IZIN) return 10;
    if (tcp_dinle_kapat(n) != 0 || tcp_dinle_kapat(n) != HATA_TANITICI) return 11;
    return 0;
}

long sun()
{
    const long r = sinirlar();
    if (r) return r;
    const long d = tcp_dinle(8080);
    if (d < 0) return 12;
    yaz("dinle_sinama: 8080 dinleniyor\n");
    for (int i = 0; i < 2; i++) {
        uint64_t uc = 0;
        const long t = tcp_kabul(d, 60000, &uc);
        if (t < 0) return 13;
        yaz("dinle_sinama: baglanti ");
        uc_yaz(uc);
        yaz("\n");
        if (!satir_al(t)) return 14;
        yaz("dinle_sinama: alindi ");
        yaz(satir);
        yaz("\n");
        const char on[] = "RAIDEN-SUNUCU:";
        uint64_t m = 0;
        for (const char* p = on; *p; p++) cevap[m++] = *p;
        for (const char* p = satir; *p; p++) cevap[m++] = *p;
        cevap[m++] = '\n';
        if (tcp_gonder(t, cevap, m) != static_cast<long>(m)) return 15;
        if (!satir_al(t)) return 16;
        yaz("dinle_sinama: ikinci ");
        yaz(satir);
        yaz("\n");
        if (tcp_kapat(t) != 0) return 17;
    }
    if (tcp_dinle_kapat(d) != 0) return 18;
    yaz("dinle_sinama: bitti\n");
    return 0;
}

long bekle()
{
    const long d = tcp_dinle(8080);
    if (d < 0) return 30;
    yaz("dinle_sinama: bekliyor\n");
    for (;;) {
        const long t = tcp_kabul(d, 10000);
        if (t >= 0) tcp_kapat(t);
        if (t == HATA_KESILDI) return 31;
    }
}

long ekle(const char* m) { return denetim_ekle(m, uzunluk(m)); }

long kayit()
{
    if (yetenekler() != YET_DINLE) return 40;
    char uzun[DENETIM_METIN_AZAMI + 1];
    for (char& c : uzun) c = 'u';
    if (denetim_ekle(uzun, 0) != HATA_DEGER || denetim_ekle(uzun, sizeof uzun) != HATA_DEGER) return 41;
    if (ekle("a\nb") != HATA_DEGER || ekle("a\x7F") != HATA_DEGER || ekle("\x1F") != HATA_DEGER) return 42;
    if (denetim_ekle(reinterpret_cast<const char*>(CEKIRDEK), 4) != HATA_ADRES) return 43;
    uyu(300);
    for (unsigned long i = 0; i < DENETIM_JETON_AZAMI; i++)
        if (ekle("patlama") != 0) return 44;
    if (ekle("patlama") != HATA_MESGUL || ekle("patlama") != HATA_MESGUL) return 45;
    uyu(DENETIM_JETON_MS + 120);
    if (ekle("dolum") != 0) return 46;
    if (ekle("dolum") != HATA_MESGUL) return 47;
    uyu(DENETIM_JETON_MS - 60);
    if (ekle("kesir") != 0) return 51;
    uyu(DENETIM_JETON_AZAMI * DENETIM_JETON_MS + 300);
    if (denetim_ekle(uzun, DENETIM_METIN_AZAMI) != 0) return 48;
    for (unsigned long i = 1; i < DENETIM_JETON_AZAMI; i++)
        if (ekle("turkce \xC4\x9F\xC3\xBC\xC5\x9F % |") != 0) return 49;
    if (ekle("son") != HATA_MESGUL) return 50;
    yaz("dinle_sinama: kayit dogru\n");
    return 0;
}

long tekrar()
{
    const long d = tcp_dinle(8080);
    if (d < 0) return 32;
    if (tcp_dinle_kapat(d) != 0) return 33;
    yaz("dinle_sinama: port yeniden acildi\n");
    return 0;
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc != 2) return 1;
    if (ayni(argv[1], "yok")) return izinsiz();
    if (ayni(argv[1], "sun")) return sun();
    if (ayni(argv[1], "bekle")) return bekle();
    if (ayni(argv[1], "tekrar")) return tekrar();
    if (ayni(argv[1], "kayit")) return kayit();
    return 1;
}
