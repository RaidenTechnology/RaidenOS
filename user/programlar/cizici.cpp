#include "../rt/raiden.hpp"
#include "../rt/tuval_ham.hpp"

using namespace raiden;

namespace {

constexpr uint32_t G = 720, V = 440, K = 2, HG = (tuval::YAZI_G + 1) * K, SY = (tuval::YAZI_Y + 2) * K;
constexpr uint32_t SOL = 84, UST = 36, CG = 600, CV = 340, DURUM_Y = UST + CV + 12;
constexpr uint32_t ZEMIN = 0x101018, ALAN = 0x181828, IZGARA = 0x30304A, YAZI = 0xE0E0E8, SONUK = 0x80808C;
constexpr uint32_t RENK[] = {0xF0C040, 0x40D0F0, 0xF060A0, 0x60E070};
constexpr uint64_t KANAL = 4, AD_AZAMI = 11, SATIR_AZAMI = 256, CIZIM_MS = 50, YAZ_MS = 1000;
constexpr int64_t BIN = 1000, SINIR = 1000000000000;

uint32_t resim[G * V];
tuval::Tuval tv{resim, G, V, K};
char adlar[KANAL][AD_AZAMI + 1];
uint64_t kanal_adet = 0;
int64_t deger[KANAL][CG];
bool var[KANAL][CG];
uint64_t ornek = 0, atlanan = 0, fazla = 0, tasan_toplam = 0;
bool sabit = false;
int64_t sabit_alt = 0, sabit_ust = 0;
char gelen[2048];
char satir[SATIR_AZAMI + 1];
uint64_t satir_n = 0;
bool kesik = false;
char giden[SATIR_AZAMI + 2];

void kullanim()
{
    yaz("kullanim: cizici [-n adet] [-y alt:ust] [karta komut...]\n");
}

bool ayirac(char c) { return c == ' ' || c == ',' || c == '\t' || c == ';'; }

bool sayi_oku(const char* s, uint64_t n, int64_t& d)
{
    uint64_t i = 0;
    bool eksi = false;
    if (i < n && (s[i] == '-' || s[i] == '+')) eksi = s[i++] == '-';
    int64_t tam = 0, kesir = 0, carpan = 100;
    uint64_t hane = 0;
    for (; i < n && s[i] >= '0' && s[i] <= '9'; i++, hane++) {
        tam = tam * 10 + (s[i] - '0');
        if (tam > SINIR / BIN) return false;
    }
    if (i < n && s[i] == '.') {
        for (i++; i < n && s[i] >= '0' && s[i] <= '9'; i++, hane++) {
            kesir += (s[i] - '0') * carpan;
            carpan /= 10;
        }
    }
    if (!hane || i != n) return false;
    d = (tam * BIN + kesir) * (eksi ? -1 : 1);
    return true;
}

bool ad_esit(const char* a, const char* b, uint64_t n)
{
    for (uint64_t i = 0; i < n; i++)
        if (a[i] != b[i]) return false;
    return a[n] == 0;
}

long kanal_bul(const char* ad, uint64_t n)
{
    for (uint64_t k = 0; k < kanal_adet; k++)
        if (ad_esit(adlar[k], ad, n)) return static_cast<long>(k);
    if (kanal_adet == KANAL) return -1;
    for (uint64_t i = 0; i < n; i++) adlar[kanal_adet][i] = ad[i];
    adlar[kanal_adet][n] = 0;
    return static_cast<long>(kanal_adet++);
}

void satir_isle(const char* s, uint64_t n, bool kes)
{
    if (!n) return;
    if (kes) {
        atlanan++;
        return;
    }
    int64_t yeni[KANAL];
    bool dolu[KANAL] = {};
    uint64_t gecerli = 0, sira = 0;
    for (uint64_t i = 0; i < n;) {
        while (i < n && ayirac(s[i])) i++;
        if (i == n) break;
        const uint64_t bas = i;
        uint64_t ayir = n;
        while (i < n && !ayirac(s[i])) {
            if ((s[i] == ':' || s[i] == '=') && ayir == n) ayir = i;
            i++;
        }
        sira++;
        const char* ad = nullptr;
        uint64_t ad_n = 0;
        char kendi[4] = {'k', static_cast<char>('0' + (sira > 9 ? 9 : sira)), 0, 0};
        const char* sayi = s + bas;
        uint64_t sayi_n = i - bas;
        if (ayir != n && ayir < i) {
            ad = s + bas;
            ad_n = ayir - bas;
            sayi = s + ayir + 1;
            sayi_n = i - ayir - 1;
            if (!ad_n || ad_n > AD_AZAMI) continue;
            bool duz = true;
            for (uint64_t j = 0; j < ad_n; j++)
                if (static_cast<uint8_t>(ad[j]) < 0x21 || static_cast<uint8_t>(ad[j]) > 0x7E) duz = false;
            if (!duz) continue;
        } else {
            ad = kendi;
            ad_n = 2;
        }
        int64_t d;
        if (!sayi_oku(sayi, sayi_n, d)) continue;
        const long k = kanal_bul(ad, ad_n);
        if (k < 0) {
            fazla++;
            continue;
        }
        yeni[k] = d;
        dolu[k] = true;
        gecerli++;
    }
    if (!gecerli) {
        atlanan++;
        return;
    }
    const uint64_t yer = ornek % CG;
    for (uint64_t k = 0; k < KANAL; k++) {
        var[k][yer] = dolu[k];
        if (dolu[k]) deger[k][yer] = yeni[k];
    }
    ornek++;
}

void satirla(const char* v, uint64_t n, uint64_t& kalan)
{
    for (uint64_t i = 0; i < n && kalan; i++) {
        const char c = v[i];
        if (c == '\r') continue;
        if (c == '\n') {
            const uint64_t once = ornek;
            satir_isle(satir, satir_n, kesik);
            if (ornek != once) kalan--;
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

uint64_t sayi_metni(int64_t d, char* b)
{
    uint64_t n = 0;
    if (d < 0) {
        b[n++] = '-';
        d = -d;
    }
    char t[24];
    int m = 0;
    int64_t tam = d / BIN, kesir = d % BIN;
    do {
        t[m++] = static_cast<char>('0' + tam % 10);
        tam /= 10;
    } while (tam);
    while (m) b[n++] = t[--m];
    if (kesir) {
        b[n++] = '.';
        for (int64_t c = 100; c && kesir; c /= 10) {
            b[n++] = static_cast<char>('0' + kesir / c);
            kesir %= c;
        }
    }
    b[n] = 0;
    return n;
}

void aralik(int64_t& alt, int64_t& ust)
{
    if (sabit) {
        alt = sabit_alt;
        ust = sabit_ust;
        return;
    }
    const uint64_t adet = ornek < CG ? ornek : CG;
    bool ilk = true;
    for (uint64_t j = 0; j < adet; j++)
        for (uint64_t k = 0; k < kanal_adet; k++) {
            const uint64_t yer = (ornek - adet + j) % CG;
            if (!var[k][yer]) continue;
            const int64_t d = deger[k][yer];
            if (ilk || d < alt) alt = d;
            if (ilk || d > ust) ust = d;
            ilk = false;
        }
    if (ilk) {
        alt = -BIN;
        ust = BIN;
    } else if (alt == ust) {
        alt -= BIN;
        ust += BIN;
    }
}

uint32_t y_hesap(int64_t d, int64_t alt, int64_t ust)
{
    if (d <= alt) return UST + CV - 1;
    if (d >= ust) return UST;
    return UST + static_cast<uint32_t>((ust - d) * static_cast<int64_t>(CV - 1) / (ust - alt));
}

void ciz(bool donuk)
{
    tuval::kutu(tv, 0, 0, G, V, ZEMIN);
    tuval::kutu(tv, SOL, UST, CG, CV, ALAN);
    for (uint32_t i = 0; i <= 4; i++) tuval::kutu(tv, SOL, UST + i * (CV - 1) / 4, CG, 1, IZGARA);
    for (uint32_t x = 0; x < CG; x += 100) tuval::kutu(tv, SOL + x, UST, 1, CV, IZGARA);
    int64_t alt = 0, ust = 0;
    aralik(alt, ust);
    char b[32];
    sayi_metni(ust, b);
    tuval::yazi(tv, 4, UST, b, SONUK, SOL - 4);
    sayi_metni(alt, b);
    tuval::yazi(tv, 4, UST + CV - SY, b, SONUK, SOL - 4);
    const uint64_t adet = ornek < CG ? ornek : CG;
    uint32_t x = SOL;
    for (uint64_t k = 0; k < kanal_adet; k++) {
        bool once = false;
        uint32_t onceki = 0;
        for (uint64_t j = 0; j < adet; j++) {
            const uint64_t yer = (ornek - adet + j) % CG;
            if (!var[k][yer]) {
                once = false;
                continue;
            }
            const uint32_t y = y_hesap(deger[k][yer], alt, ust);
            const uint32_t a = once && onceki < y ? onceki : y, s = once && onceki > y ? onceki : y;
            tuval::kutu(tv, SOL + static_cast<uint32_t>(j), a, 1, s - a + 1, RENK[k]);
            once = true;
            onceki = y;
        }
        tuval::kutu(tv, x, 10, 10 * K / 2, 10 * K / 2, RENK[k]);
        x += 10 * K / 2 + 4;
        x = tuval::yazi(tv, x, 4, adlar[k], YAZI, G);
        if (adet) {
            const uint64_t son = (ornek - 1) % CG;
            if (var[k][son]) {
                b[0] = '=';
                sayi_metni(deger[k][son], b + 1);
                x = tuval::yazi(tv, x, 4, b, YAZI, G);
            }
        }
        x += HG * 2;
    }
    char d[96];
    uint64_t n = 0;
    const auto ekle = [&](const char* s) {
        while (*s && n + 1 < sizeof d) d[n++] = *s++;
        d[n] = 0;
    };
    const auto ekle_sayi = [&](uint64_t v) {
        sayi_metni(static_cast<int64_t>(v) * BIN, b);
        ekle(b);
    };
    ekle("ornek ");
    ekle_sayi(ornek);
    ekle("  atlanan ");
    ekle_sayi(atlanan);
    ekle("  tasan ");
    ekle_sayi(tasan_toplam);
    if (donuk) ekle("  [donuk]");
    tuval::yazi(tv, SOL, DURUM_Y, d, SONUK, G);
}

void ozet()
{
    yaz("cizici: ");
    yaz_sayi(ornek);
    yaz(" ornek, ");
    yaz_sayi(kanal_adet);
    yaz(" kanal (");
    for (uint64_t k = 0; k < kanal_adet; k++) {
        if (k) yaz(" ");
        yaz(adlar[k]);
    }
    yaz("), atlanan ");
    yaz_sayi(atlanan);
    yaz(", fazla ");
    yaz_sayi(fazla);
    yaz(", tasan ");
    yaz_sayi(tasan_toplam);
    int64_t alt = 0, ust = 0;
    aralik(alt, ust);
    char b[32];
    yaz(", y ");
    sayi_metni(alt, b);
    yaz(b);
    yaz("..");
    sayi_metni(ust, b);
    yaz(b);
    yaz("\n");
}

bool aralik_coz(const char* s, int64_t& alt, int64_t& ust)
{
    uint64_t n = 0, ayir = 0;
    while (s[n]) {
        if (s[n] == ':' && !ayir) ayir = n;
        n++;
    }
    return ayir && sayi_oku(s, ayir, alt) && sayi_oku(s + ayir + 1, n - ayir - 1, ust) && alt < ust;
}

}

extern "C" long ana(long argc, char** argv)
{
    uint32_t sinir = 0;
    long i = 1;
    for (; i < argc && argv[i][0] == '-' && argv[i][1] && !(argv[i][1] >= '0' && argv[i][1] <= '9'); i += 2) {
        if (i + 1 >= argc) {
            kullanim();
            return 2;
        }
        if (ayni(argv[i], "-n") && sayi_coz(argv[i + 1], sinir) && sinir) continue;
        if (ayni(argv[i], "-y") && aralik_coz(argv[i + 1], sabit_alt, sabit_ust)) {
            sabit = true;
            continue;
        }
        kullanim();
        return 2;
    }
    uint64_t giden_n = 0;
    for (long j = i; j < argc; j++) {
        for (const char* p = argv[j]; *p; p++) {
            if (giden_n == SATIR_AZAMI || static_cast<uint8_t>(*p) < 0x20 || *p == 0x7F) {
                kullanim();
                return 2;
            }
            giden[giden_n++] = *p;
        }
        if (j + 1 < argc) {
            if (giden_n == SATIR_AZAMI) {
                kullanim();
                return 2;
            }
            giden[giden_n++] = ' ';
        }
    }
    const long a = kart_ac();
    if (a == HATA_IZIN) {
        yaz("cizici: kart izni yok; calistir +kart +ekran cizici ... ile baslatin\n");
        return 3;
    }
    if (a == HATA_AYGIT) {
        yaz("cizici: COM2 yok; QEMU'yu -serial COM3 (ya da run.ps1 -Kart COM3) ile baslatin\n");
        return 1;
    }
    if (a == HATA_MESGUL) {
        yaz("cizici: kart baska bir surecte\n");
        return 1;
    }
    if (a < 0) return 1;
    const long p = pencere_ac("cizici", 6, G, V);
    if (p < 0) {
        kart_kapat();
        yaz(p == HATA_IZIN ? "cizici: ekran izni yok; calistir +kart +ekran cizici ... ile baslatin\n" : "cizici: pencere acilamadi\n");
        return p == HATA_IZIN ? 3 : 1;
    }
    if (giden_n) {
        giden[giden_n++] = '\n';
        if (kart_yaz(giden, giden_n, YAZ_MS) != static_cast<long>(giden_n)) {
            kart_kapat();
            pencere_kapat(p);
            yaz("cizici: komut gonderilemedi\n");
            return 1;
        }
    }
    uint64_t kalan = sinir ? sinir : ~0ull;
    bool okuyor = true, donuk = false, degisti = true, ozet_yazildi = false, zorla = true;
    uint64_t son_cizim = 0;
    for (;;) {
        PencereOlayi o;
        for (;;) {
            const long r = pencere_olay(p, &o, okuyor ? 0 : 1000);
            if (r == HATA_TANITICI) {
                if (okuyor) kart_kapat();
                if (!ozet_yazildi) ozet();
                return 0;
            }
            if (r <= 0) break;
            if (o.tur == OLAY_TUS && o.deger == 0x1B) {
                if (okuyor) kart_kapat();
                pencere_kapat(p);
                if (!ozet_yazildi) ozet();
                return 0;
            }
            if (o.tur == OLAY_TUS && o.deger == ' ') {
                donuk = !donuk;
                zorla = true;
            }
        }
        if (okuyor) {
            uint64_t tasan = 0;
            const long k = kart_oku(gelen, sizeof gelen, 20, &tasan);
            tasan_toplam += tasan;
            if (k < 0) {
                okuyor = false;
                kart_kapat();
            } else if (k > 0) {
                satirla(gelen, static_cast<uint64_t>(k), kalan);
                degisti = true;
            }
            if (!kalan) {
                okuyor = false;
                kart_kapat();
            }
            if (!okuyor) {
                ozet();
                ozet_yazildi = true;
                zorla = true;
            }
        }
        const uint64_t simdi = saat_ms();
        if (zorla || (degisti && !donuk && (!okuyor || simdi - son_cizim >= CIZIM_MS))) {
            ciz(donuk);
            pencere_ciz(p, 0, 0, G, V, resim);
            son_cizim = simdi;
            degisti = false;
            zorla = false;
        }
    }
}
