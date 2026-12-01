#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr uint64_t CEKIRDEK = 0xFFFFFFFF80000000;
constexpr uint32_t G = 160, V = 100, BG = 40, BV = 20;
uint32_t resim[G * V];
uint32_t beyaz[BG * BV];
const char ad[] = "cizim";

long izinsiz()
{
    if (yetenekler() != 0) return 20;
    if (pencere_ac(ad, 5, G, V) != HATA_IZIN) return 21;
    if (pencere_ciz(1, 0, 0, 1, 1, resim) != HATA_IZIN) return 22;
    if (pencere_kapat(1) != HATA_IZIN) return 23;
    PencereOlayi o;
    if (pencere_olay(1, &o, 0) != HATA_IZIN) return 29;
    if (belge_ac("/a.rai", 6) != HATA_IZIN) return 38;
    if (calistir("/a.rai", 6) != HATA_IZIN || calistir_oku(1, resim, 4, nullptr) != HATA_IZIN || calistir_durdur(1) != HATA_IZIN || calistir_yaz(1, resim, 1) != HATA_IZIN) return 39;
    yaz("ekran_sinama: izin yok dogru\n");
    return 0;
}

long izinli(bool kal)
{
    if (yetenekler() != YET_EKRAN) return 2;
    if (pencere_ac(ad, 5, 0, V) != HATA_DEGER) return 3;
    if (pencere_ac(ad, 5, G, 0) != HATA_DEGER) return 4;
    if (pencere_ac(ad, 5, PENCERE_KENAR_AZAMI + 1, V) != HATA_DEGER) return 5;
    if (pencere_ac(ad, 0, G, V) != HATA_DEGER) return 6;
    if (pencere_ac(reinterpret_cast<const char*>(CEKIRDEK), 5, G, V) != HATA_ADRES) return 7;
    if (pencere_ac(ad, 5, PENCERE_KENAR_AZAMI, PENCERE_KENAR_AZAMI) != HATA_DEGER) return 8;
    if (pencere_ac(ad, 5, 8, V) != HATA_DEGER) return 9;
    if (pencere_ac(ad, 5, (1ul << 32) + G, V) != HATA_DEGER || pencere_ac(ad, 5, G, (1ul << 32) + V) != HATA_DEGER) return 26;
    if (belge_ac("/yok.rai", 8) != HATA_YOK || belge_ac("/", 1) != HATA_DIZIN || belge_ac("/prog/rs/", 9) != HATA_DEGER) return 40;
    if (belge_ac("/prog/rs\0.rai", 13) != HATA_DEGER || belge_ac(reinterpret_cast<const char*>(CEKIRDEK), 5) != HATA_ADRES || belge_ac(ad, 0) != HATA_DEGER) return 41;
    if (calistir("/yok.rai", 8) != HATA_YOK || calistir("/", 1) != HATA_DIZIN || calistir("/prog/rs", 8) != HATA_DEGER) return 42;
    if (calistir(reinterpret_cast<const char*>(CEKIRDEK), 5) != HATA_ADRES || calistir(ad, 0) != HATA_DEGER) return 42;
    CalismaSonucu c;
    if (calistir_oku(1, resim, 4, &c) != HATA_YOK || calistir_oku(1, resim, GIRIS_CIKIS_AZAMI + 1, &c) != HATA_DEGER) return 43;
    if (calistir_oku(1, reinterpret_cast<void*>(CEKIRDEK), 4, &c) != HATA_ADRES || calistir_oku(1, resim, 4, reinterpret_cast<CalismaSonucu*>(CEKIRDEK)) != HATA_ADRES)
        return 43;
    if (calistir_durdur(1) != HATA_YOK || calistir_durdur(0) != HATA_YOK) return 43;
    const long a = pencere_ac("ciz\x1b[31m", 8, G, V);
    if (a <= 0) return 10;
    const long b = pencere_ac(ad, 5, 64, 16);
    if (b <= 0 || b == a) return 11;
    if (pencere_ac(ad, 5, 64, 16) != HATA_DOLU) return 12;
    if (pencere_kapat(b) != 0 || pencere_kapat(b) != HATA_TANITICI) return 13;
    if (pencere_kapat(1) != HATA_TANITICI || pencere_kapat(-1) != HATA_TANITICI) return 14;
    if (pencere_ciz(1, 0, 0, 1, 1, resim) != HATA_TANITICI || pencere_ciz(b, 0, 0, 1, 1, resim) != HATA_TANITICI) return 15;
    if (pencere_ciz(a, 0, 0, 2, 2, reinterpret_cast<const uint32_t*>(CEKIRDEK)) != HATA_ADRES) return 16;
    if (pencere_ciz(a, 0, 0, PENCERE_KENAR_AZAMI, 64, resim + G * V - 1) != HATA_ADRES) return 28;
    if (pencere_ciz(a, PENCERE_KENAR_AZAMI, 0, 1, 1, resim) != HATA_DEGER || pencere_ciz(a, 0, PENCERE_KENAR_AZAMI, 1, 1, resim) != HATA_DEGER) return 17;
    if (pencere_ciz(a, 0, 0, PENCERE_KENAR_AZAMI + 1, 1, resim) != HATA_DEGER) return 18;
    if (pencere_ciz(a, 0, 0, 0, 5, resim) != 0) return 19;
    for (long t = 1; t <= 40; t++)
        if (t != a && (pencere_ciz(t, 0, 0, 0, 0, resim) != HATA_TANITICI || pencere_kapat(t) != HATA_TANITICI)) return 27;
    for (uint32_t y = 0; y < V; y++)
        for (uint32_t x = 0; x < G; x++) resim[y * G + x] = (x * 255 / (G - 1)) << 16 | (y * 255 / (V - 1)) << 8 | 0x40;
    for (uint32_t& p : beyaz) p = 0xFFFFFFFF;
    if (pencere_ciz(a, 0, 0, G, V, resim) != 0) return 24;
    uyu(100);
    if (pencere_ciz(a, G - 10, V - 10, BG, BV, beyaz) != 0) return 25;
    yaz("ekran_sinama: cizildi, pencere ");
    yaz_sayi(static_cast<uint64_t>(a));
    yaz("\n");
    while (kal) uyu(1000);
    return 0;
}

bool sonu(const char* t, uint64_t boy, const char* son, uint64_t n)
{
    if (boy < n) return false;
    for (uint64_t i = 0; i < n; i++)
        if (t[boy - n + i] != son[i]) return false;
    return true;
}
long hata_ayiklanan()
{
    const long k = calistir("/disk/p.rai", 11, CALISTIR_HATA_AYIKLA);
    if (k <= 0) return 60;
    if (calistir_yaz(k, resim, GIRIS_CIKIS_AZAMI + 1) != HATA_DEGER || calistir_yaz(k, reinterpret_cast<const void*>(CEKIRDEK), 2) != HATA_ADRES) return 61;
    char cikti[256];
    uint64_t boy = 0;
    CalismaSonucu c{CALISMA_SURUYOR, 0};
    const auto oku = [&]() {
        const long n = calistir_oku(k, cikti + boy, sizeof cikti - boy, &c);
        if (n > 0) boy += static_cast<uint64_t>(n);
        return n >= 0;
    };
    for (int i = 0; i < 1000 && !sonu(cikti, boy, "hd> ", 4); i++) {
        if (!oku() || c.durum != CALISMA_SURUYOR) return 62;
        uyu(10);
    }
    const uint64_t durdugu = boy;
    for (int i = 0; i < 20; i++) {
        if (!oku() || c.durum != CALISMA_SURUYOR || boy != durdugu) return 63;
        uyu(10);
    }
    if (!sonu(cikti, boy, "hd> ", 4) || !sonu(cikti, 10, "hd: satir ", 10)) return 63;
    if (calistir_yaz(k, "a\n", 2) != 2 || calistir_yaz(k, "", 0) != 0 || calistir_yaz(k, "d\n", 2) != HATA_KAPALI) return 64;
    while (c.durum == CALISMA_SURUYOR) {
        if (!oku()) return 65;
        uyu(10);
    }
    constexpr char BITTI[] = "hd> \nhd: girdi bitti, program durmadan suruyor\n";
    bool bitti_var = false;
    for (uint64_t i = sizeof BITTI - 1; i <= boy && !bitti_var; i++) bitti_var = sonu(cikti, i, BITTI, sizeof BITTI - 1);
    if (c.durum != CALISMA_BITTI || c.cikis_kodu != 3 || !bitti_var || !sonu(cikti, boy, "0\n2\n4\n", 6)) return 65;
    if (calistir_yaz(k, "d\n", 2) != HATA_YOK) return 66;
    return 0;
}
long cocuk()
{
    if (yetenekler() != YET_EKRAN) return 50;
    CalismaSonucu c;
    for (long t = 1; t <= 2048; t++)
        if (calistir_oku(t, resim, 4, &c) != HATA_YOK || calistir_durdur(t) != HATA_YOK || calistir_yaz(t, "d\n", 2) != HATA_YOK) return 51;
    if (calistir("/disk/p.rai", 11, 2) != HATA_DEGER || calistir("/disk/p.rai", 11, CALISTIR_HATA_AYIKLA | 4) != HATA_DEGER) return 57;
    const long k = calistir("/disk/p.rai", 11);
    if (k <= 0) return 52;
    if (calistir("/disk/x.rai", 11) != HATA_MESGUL) return 53;
    if (calistir_yaz(k, "d\n", 2) != HATA_YOK) return 58;
    char cikti[64];
    uint64_t boy = 0;
    c.durum = CALISMA_SURUYOR;
    while (c.durum == CALISMA_SURUYOR) {
        const long n = calistir_oku(k, cikti + boy, sizeof cikti - boy, &c);
        if (n < 0) return 54;
        boy += static_cast<uint64_t>(n);
        if (!n) uyu(10);
    }
    constexpr char BEKLENEN[] = "mer\rhaba\n0\n2\n4\n";
    if (c.durum != CALISMA_BITTI || c.cikis_kodu != 3 || boy != sizeof BEKLENEN - 1) return 55;
    for (uint64_t i = 0; i < boy; i++)
        if (cikti[i] != BEKLENEN[i]) return 55;
    if (calistir_oku(k, cikti, 4, &c) != HATA_YOK || calistir_durdur(k) != HATA_YOK) return 56;
    if (const long r = hata_ayiklanan()) return r;
    yaz("ekran_sinama: cocuk dogru\n");
    return 0;
}

long olay_bekle()
{
    if (yetenekler() != YET_EKRAN) return 30;
    const long a = pencere_ac(ad, 5, G, V);
    if (a <= 0) return 31;
    PencereOlayi o;
    if (pencere_olay(a, &o, PENCERE_BEKLE_AZAMI_MS + 1) != HATA_DEGER) return 32;
    if (pencere_olay(a, reinterpret_cast<PencereOlayi*>(CEKIRDEK), 0) != HATA_ADRES) return 33;
    if (pencere_olay(1, &o, 0) != HATA_TANITICI || pencere_olay(-1, &o, 0) != HATA_TANITICI || pencere_olay(a + (1l << 32), &o, 0) != HATA_TANITICI) return 34;
    if (pencere_olay(1, &o, PENCERE_BEKLE_AZAMI_MS + 1) != HATA_TANITICI || pencere_olay(1, reinterpret_cast<PencereOlayi*>(CEKIRDEK), 0) != HATA_TANITICI) return 37;
    const uint64_t once = saat_ms();
    if (pencere_olay(a, &o, 0) != 0 || pencere_olay(a, &o, 200) != 0 || saat_ms() - once < 150) return 35;
    yaz("ekran_sinama: olay bekliyor, pencere ");
    yaz_sayi(static_cast<uint64_t>(a));
    yaz("\n");
    if (pencere_olay(a, &o, PENCERE_BEKLE_AZAMI_MS) != HATA_TANITICI) return 36;
    yaz("ekran_sinama: pencere kapaninca bekleme bitti\n");
    return 0;
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc != 2) return 1;
    if (ayni(argv[1], "yok")) return izinsiz();
    if (ayni(argv[1], "olay")) return olay_bekle();
    if (ayni(argv[1], "cocuk")) return cocuk();
    return izinli(ayni(argv[1], "kal"));
}
