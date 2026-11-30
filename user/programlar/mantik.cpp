#include "../rt/raiden.hpp"
#include "../rt/tuval_ham.hpp"

using namespace raiden;

namespace {

constexpr uint32_t G = 720, V = 440, K = 2, SY = (tuval::YAZI_Y + 2) * K;
constexpr uint32_t SOL = 84, UST = 36, CG = 600, CV = 340, DURUM_Y = UST + CV + 12, ON = 60;
constexpr uint32_t ZEMIN = 0x101018, ALAN = 0x181828, IZGARA = 0x30304A, YAZI = 0xE0E0E8, SONUK = 0x80808C, TETIK = 0xF04040;
constexpr uint32_t RENK[] = {0xF0C040, 0x40D0F0, 0xF060A0, 0x60E070};
constexpr uint64_t SATIR_AZAMI = 256, CIZIM_MS = 50, YAZ_MS = 1000;
constexpr uint32_t KANAL_AZAMI = 8;

uint32_t resim[G * V];
tuval::Tuval tv{resim, G, V, K};
uint8_t halka[CG];
uint8_t yeni[SATIR_AZAMI];
uint64_t ornek = 0, atlanan = 0, tasan_toplam = 0, kalan = ~0ull, tetik_ornek = 0;
uint32_t kanal = KANAL_AZAMI, hz = 0, tetik_kanal = 0;
bool tetik_var = false, tetik_yukselen = true, tetiklendi = false, tamam = false;
char gelen[2048];
char satir[SATIR_AZAMI + 1];
uint64_t satir_n = 0;
bool kesik = false;
char giden[SATIR_AZAMI + 2];

struct Olcum {
    uint64_t kenar, yuksek, yukselen, ilk, son;
};

void kullanim()
{
    yaz("kullanim: mantik [-n adet] [-k kanal] [-t <kanal>y|d] [-f hz] [karta komut...]\n");
}

bool ayirac(char c) { return c == ' ' || c == ',' || c == '\t' || c == ';'; }

int onaltilik(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool deger_oku(const char* s, uint64_t n, uint8_t& d)
{
    if (n > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        n -= 2;
    }
    if (!n || n > 2) return false;
    uint32_t v = 0;
    for (uint64_t i = 0; i < n; i++) {
        const int h = onaltilik(s[i]);
        if (h < 0) return false;
        v = v * 16 + static_cast<uint32_t>(h);
    }
    d = static_cast<uint8_t>(v);
    return true;
}

bool bit(uint64_t sira, uint32_t c) { return halka[sira % CG] >> c & 1; }

void ornek_ekle(uint8_t v)
{
    if (tamam || !kalan) return;
    if (tetik_var && !tetiklendi && ornek) {
        const bool once = bit(ornek - 1, tetik_kanal), simdi = v >> tetik_kanal & 1;
        if (once != simdi && simdi == tetik_yukselen) {
            tetiklendi = true;
            tetik_ornek = ornek;
        }
    }
    halka[ornek % CG] = v;
    ornek++;
    kalan--;
    if (tetiklendi && ornek - tetik_ornek == CG - ON) tamam = true;
}

void satir_isle(const char* s, uint64_t n, bool kes)
{
    if (!n) return;
    if (kes) {
        atlanan++;
        return;
    }
    uint64_t adet = 0;
    for (uint64_t i = 0; i < n;) {
        while (i < n && ayirac(s[i])) i++;
        if (i == n) break;
        const uint64_t bas = i;
        while (i < n && !ayirac(s[i])) i++;
        if (!deger_oku(s + bas, i - bas, yeni[adet])) {
            atlanan++;
            return;
        }
        adet++;
    }
    if (!adet) {
        atlanan++;
        return;
    }
    for (uint64_t j = 0; j < adet; j++) ornek_ekle(yeni[j]);
}

void satirla(const char* v, uint64_t n)
{
    for (uint64_t i = 0; i < n && kalan && !tamam; i++) {
        const char c = v[i];
        if (c == '\r') continue;
        if (c == '\n') {
            satir_isle(satir, satir_n, kesik);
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

uint64_t ondalik(uint64_t v, uint64_t bolen, char* b)
{
    char t[24];
    int m = 0;
    uint64_t tam = v / bolen, kes = v % bolen, n = 0;
    do {
        t[m++] = static_cast<char>('0' + tam % 10);
        tam /= 10;
    } while (tam);
    while (m) b[n++] = t[--m];
    if (kes) {
        b[n++] = '.';
        for (uint64_t c = bolen / 10; c && kes; c /= 10) {
            b[n++] = static_cast<char>('0' + kes / c);
            kes %= c;
        }
    }
    b[n] = 0;
    return n;
}

uint64_t gorunen() { return ornek < CG ? ornek : CG; }

Olcum olc(uint32_t c)
{
    Olcum o{};
    const uint64_t adet = gorunen(), bas = ornek - adet;
    for (uint64_t j = 0; j < adet; j++) {
        const bool b = bit(bas + j, c);
        if (b) o.yuksek++;
        if (j && b != bit(bas + j - 1, c)) {
            o.kenar++;
            if (b) {
                if (!o.yukselen) o.ilk = j;
                o.son = j;
                o.yukselen++;
            }
        }
    }
    return o;
}

char rapor[1024];
uint64_t rapor_n = 0;

void r_ekle(const char* s)
{
    while (*s && rapor_n + 1 < sizeof rapor) rapor[rapor_n++] = *s++;
}

void r_sayi(uint64_t v, uint64_t bolen = 1)
{
    char b[32];
    ondalik(v, bolen, b);
    r_ekle(b);
}

void frekans_ekle(uint64_t periyot10)
{
    const uint64_t mhz = static_cast<uint64_t>(hz) * 10000 / periyot10;
    const char* birim = " Hz";
    uint64_t bolen = 1;
    if (mhz >= 1000000000) {
        birim = " MHz";
        bolen = 1000000;
    } else if (mhz >= 1000000) {
        birim = " kHz";
        bolen = 1000;
    }
    r_sayi(mhz / bolen, 1000);
    r_ekle(birim);
}

void ozet()
{
    rapor_n = 0;
    r_ekle("mantik: ");
    r_sayi(ornek);
    r_ekle(" ornek, ");
    r_sayi(kanal);
    r_ekle(" kanal, atlanan ");
    r_sayi(atlanan);
    r_ekle(", tasan ");
    r_sayi(tasan_toplam);
    if (!tetik_var) {
        r_ekle(", tetik yok\n");
    } else {
        r_ekle(", tetik D");
        r_sayi(tetik_kanal);
        r_ekle(tetik_yukselen ? " yukselen" : " dusen");
        if (tetiklendi) {
            r_ekle(", ornek ");
            r_sayi(tetik_ornek);
            r_ekle("\n");
        } else {
            r_ekle(" gelmedi\n");
        }
    }
    const uint64_t adet = gorunen();
    for (uint32_t c = 0; adet && c < kanal; c++) {
        const Olcum o = olc(c);
        r_ekle("mantik: D");
        r_sayi(c);
        if (!o.kenar) {
            r_ekle(bit(ornek - 1, c) ? " sabit 1\n" : " sabit 0\n");
            continue;
        }
        r_ekle(" kenar ");
        r_sayi(o.kenar);
        r_ekle(", yuksek %");
        r_sayi(o.yuksek * 1000 / adet, 10);
        if (o.yukselen >= 2) {
            const uint64_t p10 = (o.son - o.ilk) * 10 / (o.yukselen - 1);
            r_ekle(", periyot ");
            r_sayi(p10, 10);
            r_ekle(" ornek");
            if (hz) {
                r_ekle(", ");
                frekans_ekle(p10);
            }
        }
        r_ekle("\n");
    }
    yaz(rapor, rapor_n);
}

void ciz(bool donuk)
{
    tuval::kutu(tv, 0, 0, G, V, ZEMIN);
    tuval::kutu(tv, SOL, UST, CG, CV, ALAN);
    for (uint32_t x = 0; x < CG; x += 100) tuval::kutu(tv, SOL + x, UST, 1, CV, IZGARA);
    const uint32_t L = CV / kanal;
    const uint64_t adet = gorunen(), bas = ornek - adet;
    if (tetiklendi && tetik_ornek >= bas) tuval::kutu(tv, SOL + static_cast<uint32_t>(tetik_ornek - bas), UST, 1, CV, TETIK);
    char b[48];
    for (uint32_t c = 0; c < kanal; c++) {
        const uint32_t ust = UST + c * L, yy = ust + 6, dy = ust + L - 8, renk = RENK[c % 4];
        if (c) tuval::kutu(tv, SOL, ust, CG, 1, IZGARA);
        b[0] = 'D';
        b[1] = static_cast<char>('0' + c);
        b[2] = 0;
        tuval::yazi(tv, 8, ust + (L - SY) / 2, b, YAZI, SOL - 4);
        for (uint64_t j = 0; j < adet; j++) {
            const bool v = bit(bas + j, c);
            const uint32_t x = SOL + static_cast<uint32_t>(j);
            tuval::kutu(tv, x, v ? yy : dy, 1, 2, renk);
            if (j && v != bit(bas + j - 1, c)) tuval::kutu(tv, x, yy, 1, dy - yy + 2, renk);
        }
    }
    char d[96];
    uint64_t n = 0;
    const auto ekle = [&](const char* s) {
        while (*s && n + 1 < sizeof d) d[n++] = *s++;
        d[n] = 0;
    };
    const auto ekle_sayi = [&](uint64_t v) {
        ondalik(v, 1, b);
        ekle(b);
    };
    if (tetik_var) {
        ekle("tetik D");
        ekle_sayi(tetik_kanal);
        ekle(tetik_yukselen ? " yukselen" : " dusen");
        if (tetiklendi) {
            ekle(", ornek ");
            ekle_sayi(tetik_ornek);
        } else {
            ekle(tamam || !kalan ? " gelmedi" : " bekleniyor");
        }
    } else {
        ekle("serbest");
    }
    tuval::yazi(tv, SOL, 4, d, YAZI, G);
    n = 0;
    d[0] = 0;
    ekle("ornek ");
    ekle_sayi(ornek);
    ekle("  atlanan ");
    ekle_sayi(atlanan);
    ekle("  tasan ");
    ekle_sayi(tasan_toplam);
    if (tamam || !kalan) ekle("  [tamam]");
    if (donuk) ekle("  [donuk]");
    tuval::yazi(tv, SOL, DURUM_Y, d, SONUK, G);
}

bool tetik_coz(const char* s)
{
    if (s[0] < '0' || s[0] > '7' || (s[1] != 'y' && s[1] != 'd') || s[2]) return false;
    tetik_kanal = static_cast<uint32_t>(s[0] - '0');
    tetik_yukselen = s[1] == 'y';
    tetik_var = true;
    return true;
}

}

extern "C" long ana(long argc, char** argv)
{
    uint32_t sinir = 0;
    long i = 1;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i += 2) {
        if (i + 1 >= argc) {
            kullanim();
            return 2;
        }
        if (ayni(argv[i], "-n") && sayi_coz(argv[i + 1], sinir) && sinir) continue;
        if (ayni(argv[i], "-k") && sayi_coz(argv[i + 1], kanal) && kanal && kanal <= KANAL_AZAMI) continue;
        if (ayni(argv[i], "-f") && sayi_coz(argv[i + 1], hz) && hz) continue;
        if (ayni(argv[i], "-t") && tetik_coz(argv[i + 1])) continue;
        kullanim();
        return 2;
    }
    if (tetik_var && tetik_kanal >= kanal) {
        kullanim();
        return 2;
    }
    if (sinir) kalan = sinir;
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
        yaz("mantik: kart izni yok; calistir +kart +ekran mantik ... ile baslatin\n");
        return 3;
    }
    if (a == HATA_AYGIT) {
        yaz("mantik: COM2 yok; QEMU'yu -serial COM3 (ya da run.ps1 -Kart COM3) ile baslatin\n");
        return 1;
    }
    if (a == HATA_MESGUL) {
        yaz("mantik: kart baska bir surecte\n");
        return 1;
    }
    if (a < 0) return 1;
    const long p = pencere_ac("mantik", 6, G, V);
    if (p < 0) {
        kart_kapat();
        yaz(p == HATA_IZIN ? "mantik: ekran izni yok; calistir +kart +ekran mantik ... ile baslatin\n" : "mantik: pencere acilamadi\n");
        return p == HATA_IZIN ? 3 : 1;
    }
    if (giden_n) {
        giden[giden_n++] = '\n';
        if (kart_yaz(giden, giden_n, YAZ_MS) != static_cast<long>(giden_n)) {
            kart_kapat();
            pencere_kapat(p);
            yaz("mantik: komut gonderilemedi\n");
            return 1;
        }
    }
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
                satirla(gelen, static_cast<uint64_t>(k));
                degisti = true;
            }
            if (okuyor && (!kalan || tamam)) {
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
