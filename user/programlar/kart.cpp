#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr uint64_t SATIR_AZAMI = 256, YAZ_MS = 1000, SOR_MS = 2000, DINLE_MS = 5000, DINLE_AZAMI_MS = 600000;
char giden[SATIR_AZAMI + 2];
char gelen[512];
char satir[SATIR_AZAMI + 1];
uint64_t satir_n = 0, satir_adet = 0, toplam = 0, tasan_toplam = 0;
bool kesik = false;

void kullanim()
{
    yaz("kullanim: kart sor <metin> | yaz <metin> | dinle [ms [metin]] | sohbet\n");
}
long hata_yaz(const char* ne, long h)
{
    yaz("kart: ");
    yaz(ne);
    yaz(": ");
    yaz(hata_metni(h));
    yaz("\n");
    return 1;
}
bool birlestir(long argc, char** argv, long ilk, uint64_t& n)
{
    n = 0;
    for (long i = ilk; i < argc; i++) {
        for (const char* p = argv[i]; *p; p++) {
            if (n == SATIR_AZAMI || static_cast<uint8_t>(*p) < 0x20 || *p == 0x7F) return false;
            giden[n++] = *p;
        }
        if (i + 1 < argc) {
            if (n == SATIR_AZAMI) return false;
            giden[n++] = ' ';
        }
    }
    giden[n++] = '\n';
    return n > 1;
}
long gonder(uint64_t n)
{
    const long k = kart_yaz(giden, n, YAZ_MS);
    if (k < 0) return hata_yaz("gonderilemedi", k);
    if (static_cast<uint64_t>(k) != n) {
        yaz("kart: gonderim yarida kaldi\n");
        return 1;
    }
    return 0;
}
template <typename F>
void satirla(const char* v, uint64_t n, F islev)
{
    for (uint64_t i = 0; i < n; i++) {
        const char c = v[i];
        if (c == '\r') continue;
        if (c == '\n') {
            satir[satir_n] = 0;
            islev(satir, satir_n, kesik);
            satir_adet++;
            satir_n = 0;
            kesik = false;
            continue;
        }
        if (satir_n == SATIR_AZAMI) {
            kesik = true;
            continue;
        }
        satir[satir_n++] = c;
    }
}
long oku(uint64_t ms)
{
    uint64_t tasan = 0;
    const long k = kart_oku(gelen, sizeof gelen, ms, &tasan);
    tasan_toplam += tasan;
    if (k > 0) toplam += static_cast<uint64_t>(k);
    return k;
}
void satir_bas(const char* on, const char* s, uint64_t n, bool k)
{
    yaz(on);
    yaz(s, n);
    yaz(k ? " [kesik]\n" : "\n");
}
long sor(uint64_t n)
{
    if (const long r = gonder(n)) return r;
    const uint64_t bitis = saat_ms() + SOR_MS;
    bool bulundu = false;
    while (!bulundu) {
        const uint64_t simdi = saat_ms();
        if (simdi >= bitis) break;
        const long k = oku(bitis - simdi);
        if (k < 0) return hata_yaz("okunamadi", k);
        satirla(gelen, static_cast<uint64_t>(k), [&](const char* s, uint64_t m, bool kes) {
            if (bulundu) return;
            satir_bas("kart: ", s, m, kes);
            bulundu = true;
        });
    }
    if (!bulundu) {
        yaz("kart: cevap gelmedi\n");
        return 1;
    }
    return 0;
}
long dinle(uint64_t ms, uint64_t n)
{
    if (n)
        if (const long r = gonder(n)) return r;
    const uint64_t bitis = saat_ms() + ms;
    for (;;) {
        const uint64_t simdi = saat_ms();
        if (simdi >= bitis) break;
        const long k = oku(bitis - simdi);
        if (k < 0) return hata_yaz("okunamadi", k);
        satirla(gelen, static_cast<uint64_t>(k), [](const char* s, uint64_t m, bool kes) { satir_bas("< ", s, m, kes); });
    }
    if (satir_n) satir_bas("< ", satir, satir_n, kesik);
    yaz("kart: ");
    yaz_sayi(toplam);
    yaz(" bayt, ");
    yaz_sayi(satir_adet);
    yaz(" satir, tasan ");
    yaz_sayi(tasan_toplam);
    yaz("\n");
    return 0;
}
long sohbet()
{
    yaz("kart: sohbet; yazilan satir karta gider, .cik ile cikilir\n");
    char g[SATIR_AZAMI + 1];
    for (;;) {
        const long s = satir_oku(g, SATIR_AZAMI, 20);
        if (s > 0) {
            uint64_t n = static_cast<uint64_t>(s);
            while (n && (g[n - 1] == '\n' || g[n - 1] == '\r')) n--;
            if (n == 4 && g[0] == '.' && g[1] == 'c' && g[2] == 'i' && g[3] == 'k') break;
            for (uint64_t i = 0; i < n; i++) giden[i] = g[i];
            giden[n++] = '\n';
            if (const long r = gonder(n)) return r;
        } else if (s == 0) break;
        else if (s != HATA_ZAMAN_ASIMI) return hata_yaz("terminal", s);
        const long k = oku(20);
        if (k < 0) return hata_yaz("okunamadi", k);
        satirla(gelen, static_cast<uint64_t>(k), [](const char* t, uint64_t m, bool kes) { satir_bas("< ", t, m, kes); });
    }
    yaz("kart: sohbet bitti\n");
    return 0;
}

}

long durum_yaz()
{
    KartDurumu d;
    if (kart_durum(&d) < 0) {
        yaz("kart: okunamadi\n");
        return 1;
    }
    if (!d.var) {
        yaz("kart: COM2 yok\n");
        return 0;
    }
    Metin m;
    m.ek("kart: COM2 IRQ3, alinan ").sayi(d.alinan).ek(", gonderilen ").sayi(d.gonderilen).ek(", halkada ").sayi(d.halkada);
    m.ek(", tasan ").sayi(d.tasan).ek(", donanim tasmasi ").sayi(d.donanim).ek(d.acik ? ", acik\n" : ", bos\n").bas();
    return 0;
}

extern "C" long ana(long argc, char** argv)
{
    if (argc < 2) return durum_yaz();
    const bool sor_mu = ayni(argv[1], "sor"), yaz_mi = ayni(argv[1], "yaz"), dinle_mi = ayni(argv[1], "dinle"), sohbet_mi = ayni(argv[1], "sohbet");
    uint32_t ms = DINLE_MS;
    uint64_t n = 0;
    if ((sor_mu || yaz_mi) && !birlestir(argc, argv, 2, n)) {
        kullanim();
        return 2;
    }
    if (dinle_mi && argc > 3 && !birlestir(argc, argv, 3, n)) {
        kullanim();
        return 2;
    }
    if ((dinle_mi && argc >= 3 && (!sayi_coz(argv[2], ms) || !ms || ms > DINLE_AZAMI_MS)) || (sohbet_mi && argc != 2) || !(sor_mu || yaz_mi || dinle_mi || sohbet_mi)) {
        kullanim();
        return 2;
    }
    const long a = kart_ac();
    if (a == HATA_IZIN) {
        yaz("kart: izin yok; calistir +kart kart ... ile baslatin\n");
        return 3;
    }
    if (a == HATA_AYGIT) {
        yaz("kart: COM2 yok; QEMU'yu -serial COM3 (ya da run.ps1 -Kart COM3) ile baslatin\n");
        return 1;
    }
    if (a == HATA_MESGUL) {
        yaz("kart: baska bir surec kullaniyor\n");
        return 1;
    }
    if (a < 0) return hata_yaz("acilamadi", a);
    long r = 0;
    if (sor_mu) r = sor(n);
    else if (yaz_mi) {
        r = gonder(n);
        if (!r) {
            yaz("kart: ");
            yaz_sayi(n);
            yaz(" bayt gonderildi\n");
        }
    } else if (dinle_mi) r = dinle(ms, n);
    else r = sohbet();
    kart_kapat();
    return r;
}
