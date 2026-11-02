#include "gosteri.hpp"
#include "../../boot/hane.h"
#include "../arch/x86_64/cpu.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

namespace gosteri {

namespace {

#include "karga.inc"
#include "yazi.inc"

// Düzen 1280x800 için çizildi. Başka bir çözünürlükte her ölçü olcek/256
// katına çekilir; iki eksenin küçüğü alınır ki kompozisyon bozulmasın (oranı
// farklı ekranda fazlalık yan ya da alt boşluğa gider). Hücre de ölçeklenir:
// hane bit eşlemi en yakın komşuyla örneklenir.
constexpr uint32_t TASARIM_G = 1280, TASARIM_Y = 800;
constexpr uint32_t HUCRE_AZAMI = 64;    // hücre kenarı (piksel); 4K'da bile yeter
constexpr uint32_t CUBUK_SATIR = 2;     // her çubuk iki hane satırı

uint32_t olcek = 256;
uint32_t hg = 8, hy = 12;               // hücre: tasarımda 6x10 hane + 1 piksel boşluk
uint32_t sol;                           // çubukların yan boşluğu
uint32_t cubuk_y[2];
uint32_t cubuk_x;                       // çubukların başı; solunda etiketler
uint32_t durum_y;                       // çubukların altındaki durum satırı
uint32_t ust_alan;                      // çubukların bittiği yer; altı karganın
// Hücrenin her piksel sütunu/satırı hane bit eşleminin hangi sütununa/satırına
// düşüyor; -1: hanenin çevresindeki boşluk. Yazı glifleri için de aynısı.
int8_t hane_sutunu[HUCRE_AZAMI], hane_satiri[HUCRE_AZAMI];
int8_t yazi_sutunu[HUCRE_AZAMI], yazi_satiri[HUCRE_AZAMI];
constexpr uint32_t ETIKET = 14;         // etiket sütunu (hücre)

uint32_t olcekli(uint32_t v) { return (v * olcek + 128) / 256; }   // tasarım pikseli → ekran

struct Rgb { uint8_t r, g, b; };

constexpr Rgb ZEMIN = {10, 10, 18};
constexpr Rgb GOZ = {255, 40, 30};
constexpr Rgb ETIKET_RENGI = {112, 112, 124};   // karganın ışık kenarı gibi gri
constexpr Rgb SAYI_RENGI = {255, 96, 80};

const BootFramebuffer* ekran;
volatile uint32_t* fb;
uint32_t karga_x, karga_y;              // karganın sol üst köşesi (piksel)

uint32_t piksel(Rgb c)
{
    if (ekran->bicim == PIKSEL_RGBX) return c.r | c.g << 8 | c.b << 16;
    return c.b | c.g << 8 | c.r << 16;
}

// (x, y) sol üst köşeli hücreye haneyi çizer; ekran dışına taşan hücre çizilmez.
void hucre(uint32_t x, uint32_t y, int h, Rgb on)
{
    if (x + hg > ekran->genislik || y + hy > ekran->yukseklik) return;
    const uint32_t o = piksel(on), z = piksel(ZEMIN);
    for (uint32_t gy = 0; gy < hy; gy++) {
        const uint8_t bitler = hane_satiri[gy] >= 0 ? HANE[h][hane_satiri[gy]] : 0;
        volatile uint32_t* p = fb + (y + gy) * ekran->satir_piksel + x;
        for (uint32_t gx = 0; gx < hg; gx++)
            p[gx] = hane_sutunu[gx] >= 0 && (bitler >> (5 - hane_sutunu[gx]) & 1) ? o : z;
    }
}

void bos_hucre(uint32_t x, uint32_t y)
{
    if (x + hg > ekran->genislik || y + hy > ekran->yukseklik) return;
    const uint32_t z = piksel(ZEMIN);
    for (uint32_t gy = 0; gy < hy; gy++)
        for (uint32_t gx = 0; gx < hg; gx++) fb[(y + gy) * ekran->satir_piksel + x + gx] = z;
}

// ---- Yazı -----------------------------------------------------------------

// Kod noktasının glifi (yazi.inc, tools/yazi-uret.py); bilinmeyen '?'.
const uint8_t* glif(uint32_t kod)
{
    if (kod >= YAZI_ASCII_ILK && kod <= YAZI_ASCII_SON) return YAZI_ASCII[kod - YAZI_ASCII_ILK];
    for (const auto& g : YAZI_EK)
        if (g.kod == kod) return g.satir;
    return YAZI_ASCII['?' - YAZI_ASCII_ILK];
}

// Bir harf, hanelerle aynı hücreye.
void harf(uint32_t x, uint32_t y, uint32_t kod, Rgb on)
{
    if (x + hg > ekran->genislik || y + hy > ekran->yukseklik) return;
    const uint8_t* g = glif(kod);
    const uint32_t o = piksel(on), z = piksel(ZEMIN);
    for (uint32_t gy = 0; gy < hy; gy++) {
        const uint8_t bitler = yazi_satiri[gy] >= 0 ? g[yazi_satiri[gy]] : 0;
        volatile uint32_t* p = fb + (y + gy) * ekran->satir_piksel + x;
        for (uint32_t gx = 0; gx < hg; gx++)
            p[gx] = yazi_sutunu[gx] >= 0 && (bitler >> (YAZI_G - 1 - yazi_sutunu[gx]) & 1) ? o : z;
    }
}

// UTF-8 metni (x, y)'den başlayarak yazar; sonraki hücrenin x'ini döner.
// sinir: bu x'i geçecek harfler yazılmaz (dar panelde kesmek için).
uint32_t yazi(uint32_t x, uint32_t y, const char* s, Rgb on, uint32_t sinir = 0xFFFFFFFF)
{
    auto b = [&s]() { return static_cast<uint8_t>(*s++); };
    while (*s && x + hg <= sinir) {
        uint32_t k = b();
        if (k >= 0xE0 && s[0] && s[1]) k = (k & 0x0F) << 12 | (b() & 0x3F) << 6 | (b() & 0x3F);
        else if (k >= 0xC0 && s[0]) k = (k & 0x1F) << 6 | (b() & 0x3F);
        harf(x, y, k, on);
        x += hg;
    }
    return x;
}

// v'yi genislik haneye sağa yaslı yazar (öncesi boşluk: eski sayı silinir).
uint32_t sayi(uint32_t x, uint32_t y, uint64_t v, uint32_t genislik, Rgb on)
{
    char t[21];
    int i = 20;
    t[i] = 0;
    do {
        t[--i] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v && i > 0);
    while (20 - i < static_cast<int>(genislik) && i > 0) t[--i] = ' ';
    return yazi(x, y, t + i, on);
}

// Ölçeği ve ondan türeyen bütün ölçüleri kurar.
void duzen_kur(const BootFramebuffer& e)
{
    const uint32_t og = e.genislik * 256 / TASARIM_G, oy = e.yukseklik * 256 / TASARIM_Y;
    olcek = og < oy ? og : oy;
    if (olcek < 128) olcek = 128;                       // 4x6'dan küçük hane okunmaz
    if (olcek > HUCRE_AZAMI * 256 / 12) olcek = HUCRE_AZAMI * 256 / 12;
    hg = olcekli(8);
    hy = olcekli(12);

    // Her ekran pikselinin merkezi tasarımdaki 8x12 hücrenin hangi pikseline
    // düşüyor: (2i+1)/2 * 8/hg. Tasarım ölçüsünde birebir; küçülürken bir
    // sütun atlanır ama çevre boşluğu korunur (komşu haneler yapışmaz).
    for (uint32_t i = 0; i < hg; i++) {
        const uint32_t u = (2 * i + 1) * 8 / (2 * hg);
        hane_sutunu[i] = static_cast<int8_t>(u >= 1 && u <= 6 ? u - 1 : -1);
    }
    for (uint32_t i = 0; i < hy; i++) {
        const uint32_t v = (2 * i + 1) * 12 / (2 * hy);
        hane_satiri[i] = static_cast<int8_t>(v >= 1 && v <= 10 ? v - 1 : -1);
    }
    // Glif 5x10: tasarım hücresinde 1..5. sütun, 1..10. satır.
    for (uint32_t i = 0; i < hg; i++) {
        const uint32_t u = (2 * i + 1) * 8 / (2 * hg);
        yazi_sutunu[i] = static_cast<int8_t>(u >= 1 && u <= YAZI_G ? u - 1 : -1);
    }
    for (uint32_t i = 0; i < hy; i++) {
        const uint32_t v = (2 * i + 1) * 12 / (2 * hy);
        yazi_satiri[i] = static_cast<int8_t>(v >= 1 && v <= YAZI_Y ? v - 1 : -1);
    }

    sol = olcekli(64);
    cubuk_x = sol + ETIKET * hg;
    cubuk_y[0] = olcekli(36);
    cubuk_y[1] = cubuk_y[0] + 3 * hy;                   // arada bir satır boşluk
    durum_y = cubuk_y[1] + CUBUK_SATIR * hy + olcekli(10);
    ust_alan = durum_y + hy + olcekli(8);
}

// Karga hücresinin hanesi: konuma bağlı ama şeritsiz (tools/karga-uret.py
// önizlemesiyle aynı karıştırma).
int hane(uint32_t c, uint32_t r)
{
    uint32_t h = c * 374761393u + r * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h >> 16 & 1;
}

Rgb olcekle(Rgb c, uint32_t k)          // k/256 kat
{
    auto o = [k](uint8_t v) { const uint32_t s = v * k / 256; return static_cast<uint8_t>(s > 255 ? 255 : s); };
    return {o(c.r), o(c.g), o(c.b)};
}

// ---- Karga ----------------------------------------------------------------

Rgb karga_rengi(char ch, uint32_t c)
{
    Rgb r;
    // Kömür karası; karga ancak ışığı yakalayan kenarlarından seçilir.
    switch (ch) {
    case '#': r = {26, 26, 29}; break;          // tüy
    case '%': r = {40, 40, 45}; break;          // tüy kenarı
    case '@': r = {84, 84, 92}; break;         // ışık kenarı
    case '*': r = {14, 14, 16}; break;          // gölge
    case 'B': r = {44, 44, 48}; break;          // gaga
    case '^': r = {110, 110, 118}; break;       // gaga sırtı
    case 'E': return GOZ;
    case '=': return {70, 38, 26};              // dal
    default:  return ZEMIN;
    }
    // Hacim: ışık soldan, sağa doğru koyulaşır (sağ kenar yine seçilsin: en az 0.74).
    const int32_t ton = 300 - (static_cast<int32_t>(c) - 19) * 4;
    return olcekle(r, static_cast<uint32_t>(ton < 190 ? 190 : ton > 300 ? 300 : ton));
}

const char* const* karga = KARGA;      // şu anki duruş: KARGA ya da KARGA_SAG
// Tüy kıpırtısı: 1 olan hücrenin hanesi ters çizilir (0 ↔ 1).
uint8_t ters[KARGA_SATIR][KARGA_SUTUN];

// Baş dönerken: sınır sütununun dönüş yönünde gerisi yeni duruş, önü eski.
const char* const* onceki = nullptr;   // dönmüyorsa nullptr
int32_t sinir = 0;
bool saga = false;

char maske(int32_t c, int32_t r)
{
    if (c < 0 || r < 0 || c >= KARGA_SUTUN || r >= KARGA_SATIR) return '.';
    if (onceki && (saga ? c >= sinir : c < sinir)) return onceki[r][c];
    return karga[r][c];
}

// Maske koordinatından ekrana; çubuk alanına ya da ekranın soluna taşıyorsa
// false. Alev ızgarası maskenin dışına (üstüne, sağına) çıkabilir: işaretli.
bool karga_konumu(int32_t c, int32_t r, uint32_t& x, uint32_t& y)
{
    const int64_t px = static_cast<int64_t>(karga_x) + c * static_cast<int64_t>(hg);
    const int64_t py = static_cast<int64_t>(karga_y) + r * static_cast<int64_t>(hy);
    if (px < 0 || py < ust_alan) return false;
    x = static_cast<uint32_t>(px);
    y = static_cast<uint32_t>(py);
    return true;
}

void karga_hucresi(int32_t c, int32_t r)
{
    uint32_t x, y;
    if (!karga_konumu(c, r, x, y)) return;
    const char ch = maske(c, r);
    if (ch == '.') {
        bos_hucre(x, y);
        return;
    }
    const int h = hane(static_cast<uint32_t>(c), static_cast<uint32_t>(r)) ^ ters[r][c];
    hucre(x, y, h, karga_rengi(ch, static_cast<uint32_t>(c)));
}

void karga_ciz()
{
    for (int32_t r = 0; r < KARGA_SATIR; r++)
        for (int32_t c = 0; c < KARGA_SUTUN; c++) karga_hucresi(c, r);
}

// ---- Alev -----------------------------------------------------------------

// Gözden dümdüz yukarı yükselen kırmızı alev; 0.75 saniyede bir yeni kare.
// Izgaranın en alt satırı gözün hemen üstü; altında, ızgaranın dışında gözün
// kendisi kaynaktır (orta sütun en sıcak, yanlar daha serin). Her hücre
// yalnızca tam altındakinden ısı çeker ve rastgele soğur: yana kayma yok,
// alev sütun sütun yükselir ve düzensiz bir tepeyle söner. DOOM ateşinin
// rüzgârsız hâli.
constexpr int32_t ALEV_SUTUN = 5, ALEV_SATIR = 11;   // göz ortadaki sütunun altında
constexpr uint8_t ISI_AZAMI = 36;       // DOOM ateşinin 37 renklik paleti gibi
constexpr uint8_t ISI_ESIK = 5;         // altı çizilmez (karga görünür)
constexpr uint64_t KARE_MS = 750;

uint8_t isi[ALEV_SATIR][ALEV_SUTUN];
bool cizildi[ALEV_SATIR][ALEV_SUTUN];   // false: hücrede karga var
int32_t goz_c = -1, goz_r = -1;

uint32_t tohum = 0x9E3779B9;
uint32_t rastgele()                     // xorshift32
{
    tohum ^= tohum << 13;
    tohum ^= tohum >> 17;
    tohum ^= tohum << 5;
    return tohum;
}

// Isı → renk: koyu kızıldan parlak kırmızıya (sarı/turuncu yok).
Rgb alev_rengi(uint8_t h)
{
    static constexpr Rgb D[] = {{70, 0, 0}, {140, 4, 4}, {200, 14, 10}, {245, 32, 24}, {255, 80, 64}};
    const uint32_t t = (h - ISI_ESIK) * 4 * 256 / (ISI_AZAMI - ISI_ESIK);  // 0..1024
    const uint32_t i = t >= 1024 ? 3 : t / 256, f = t >= 1024 ? 256 : t % 256;
    auto k = [f](uint8_t a, uint8_t b) { return static_cast<uint8_t>(a + (static_cast<int32_t>(b) - a) * static_cast<int32_t>(f) / 256); };
    return {k(D[i].r, D[i + 1].r), k(D[i].g, D[i + 1].g), k(D[i].b, D[i + 1].b)};
}

void alev_karesi()
{
    // Aşağıdan yukarı, yerinde: alev bir karede gözden tepeye yayılır.
    for (int32_t r = ALEV_SATIR - 1; r >= 0; r--)
        for (int32_t c = 0; c < ALEV_SUTUN; c++) {
            const uint32_t z = rastgele();
            uint8_t v;
            if (r == ALEV_SATIR - 1) {  // gözün kendisi: ortası en sıcak
                const int32_t uzak = c > ALEV_SUTUN / 2 ? c - ALEV_SUTUN / 2 : ALEV_SUTUN / 2 - c;
                v = static_cast<uint8_t>(ISI_AZAMI - uzak * 9 - (z >> 4 & 3));
            } else {
                v = isi[r + 1][c];
            }
            const uint8_t sogu = static_cast<uint8_t>(z % 6);   // 0..5, ortalama 2.5: ~11 satırda söner
            isi[r][c] = v > sogu ? v - sogu : 0;
        }

    for (int32_t r = 0; r < ALEV_SATIR; r++)
        for (int32_t c = 0; c < ALEV_SUTUN; c++) {
            const int32_t mc = goz_c - ALEV_SUTUN / 2 + c, mr = goz_r - ALEV_SATIR + r;
            uint32_t x, y;
            if (!karga_konumu(mc, mr, x, y) || y < ust_alan + hy) continue;  // çubuklara bir satır pay
            const uint8_t h = isi[r][c];
            if (h < ISI_ESIK) {
                if (cizildi[r][c]) karga_hucresi(mc, mr);  // alev çekildi: kargayı geri koy
                cizildi[r][c] = false;
                continue;
            }
            hucre(x, y, rastgele() & 1, alev_rengi(h));      // haneler her karede yeniden atılır
            cizildi[r][c] = true;
        }
}

// ---- Canlılık -------------------------------------------------------------

// Gözün yeri duruşa göre değişir: maskedeki ilk 'E'.
void goz_bul()
{
    for (int32_t r = 0; r < KARGA_SATIR; r++)
        for (int32_t c = 0; c < KARGA_SUTUN; c++)
            if (karga[r][c] == 'E') {
                goz_c = c;
                goz_r = r;
                return;
            }
    cokme::panik("gosteri: karga maskesinde goz (E) yok");
}

bool alevde(int32_t c, int32_t r)
{
    const int32_t ac = c - (goz_c - ALEV_SUTUN / 2), ar = r - (goz_r - ALEV_SATIR);
    return ac >= 0 && ac < ALEV_SUTUN && ar >= 0 && ar < ALEV_SATIR && cizildi[ar][ac];
}

bool farkli(int32_t c, int32_t r)
{
    return c >= 0 && c < KARGA_SUTUN && onceki[r][c] != karga[r][c];
}

// Başı öbür yana yavaşça çevirir: iki duruşun ayrıştığı sütunlar dönüş
// yönünde birer birer yeni duruşa geçer, geçmek üzere olan sütun kızıl
// parlar (açılış çubuğu gibi dolar). Başta ve sonda yavaş, ortada hızlı;
// toplam ~1.2 saniye. Bu arada göz bir an görünmez, alev söner; ısı ızgarası
// korunur, dönüş bitince yeni gözün üstünde yeniden tutuşur.
void bas_cevir(const char* const* durus)
{
    // Alev ızgarası maskenin üstüne taşar: oradaki hücreleri karga_ciz()
    // görmez, tek tek silinir (maske dışı '.': zemin).
    for (int32_t r = 0; r < ALEV_SATIR; r++)
        for (int32_t c = 0; c < ALEV_SUTUN; c++) {
            if (cizildi[r][c]) karga_hucresi(goz_c - ALEV_SUTUN / 2 + c, goz_r - ALEV_SATIR + r);
            cizildi[r][c] = false;
        }

    onceki = karga;
    karga = durus;
    saga = durus == KARGA_SAG;
    int32_t ilk = KARGA_SUTUN, son = -1;
    for (int32_t r = 0; r < KARGA_SATIR; r++)
        for (int32_t c = 0; c < KARGA_SUTUN; c++)
            if (farkli(c, r)) {
                if (c < ilk) ilk = c;
                if (c > son) son = c;
            }

    constexpr Rgb CEPHE = {110, 16, 20};
    const int32_t n = son - ilk + 1;
    for (int32_t i = 0; n > 0 && i <= n; i++) {
        sinir = saga ? ilk + i : son + 1 - i;
        const int32_t gecen = saga ? sinir - 1 : sinir;     // az önce parlayan
        const int32_t cephe = saga ? sinir : sinir - 1;     // şimdi parlayacak
        for (int32_t r = 0; r < KARGA_SATIR; r++) {
            if (farkli(gecen, r)) karga_hucresi(gecen, r);
            uint32_t x, y;
            if (i < n && farkli(cephe, r) && karga_konumu(cephe, r, x, y))
                hucre(x, y, hane(static_cast<uint32_t>(cephe), static_cast<uint32_t>(r)), CEPHE);
        }
        // Toplam süre sütun sayısından bağımsız: ~700 ms düz + ~500 ms
        // kenarlara yığılı (u² ortalaması n²/3).
        const int32_t u = 2 * i - n;                        // -n..n: kenarlarda yavaş
        zaman::bekle_ms(static_cast<uint64_t>((700 + 1500 * u * u / (n * n)) / n));
    }
    onceki = nullptr;
    goz_bul();
}

// Gözün bütün 'E' hücreleri; kapalıyken göz kapağı rengiyle.
void goz_kirp(bool kapali)
{
    for (int32_t r = goz_r - 2; r <= goz_r + 2; r++)
        for (int32_t c = goz_c - 2; c <= goz_c + 2; c++) {
            if (maske(c, r) != 'E') continue;
            uint32_t x, y;
            if (!kapali) karga_hucresi(c, r);
            else if (karga_konumu(c, r, x, y)) hucre(x, y, hane(static_cast<uint32_t>(c), static_cast<uint32_t>(r)), {34, 34, 38});
        }
}

// Rastgele birkaç tüy hücresinin hanesi döner: karga nefes alıyormuş gibi.
void kipirti()
{
    for (int i = 0; i < 6; i++) {
        const uint32_t z = rastgele();
        const int32_t c = static_cast<int32_t>(z % KARGA_SUTUN), r = static_cast<int32_t>((z >> 8) % KARGA_SATIR);
        const char ch = maske(c, r);
        if (ch == '.' || ch == 'E' || ch == '=' || alevde(c, r)) continue;
        ters[r][c] ^= 1;
        karga_hucresi(c, r);
    }
}

// ---- Glitch ---------------------------------------------------------------

// Bozuk sinyal: birkaç satır şeridi bir anlığına yana kayar, kimi şeritte
// kenarlar kızıl ve camgöbeği ayrışır, haneler karışır; sonra yerine döner.
// Terminalle arasındaki pay (40) en büyük kaymaya (4 hücre = 32) yeter. Alev
// hücrelerine dokunulmaz: alev sinyalin üstünde kalır.
constexpr int32_t KAYMA_AZAMI = 4;
constexpr Rgb AYRISMA_KIZIL = {225, 28, 40}, AYRISMA_CAM = {50, 215, 225};

// Sürüklenen kopya (d - s) ve ayrışıyorsa ters yöne kopya (d + s).
void serit_boz(int32_t r, int32_t s, bool ayris)
{
    for (int32_t d = -KAYMA_AZAMI; d < KARGA_SUTUN + KAYMA_AZAMI; d++) {
        uint32_t x, y;
        if (alevde(d, r) || !karga_konumu(d, r, x, y)) continue;
        const char a = maske(d - s, r), b = ayris ? maske(d + s, r) : '.';
        if (a == '.' && b == '.') {
            bos_hucre(x, y);
            continue;
        }
        const int h = rastgele() & 1;
        if (b == '.') hucre(x, y, h, ayris ? AYRISMA_KIZIL : karga_rengi(a, static_cast<uint32_t>(d - s)));
        else if (a == '.') hucre(x, y, h, AYRISMA_CAM);
        else hucre(x, y, h, karga_rengi(a, static_cast<uint32_t>(d - s)));
    }
}

void serit_yenile(int32_t r)
{
    for (int32_t d = -KAYMA_AZAMI; d < KARGA_SUTUN + KAYMA_AZAMI; d++)
        if (!alevde(d, r)) karga_hucresi(d, r);
}

// Bir patlama: 3-6 kare, kare başına 1-3 şerit. Harcanan süreyi (ms) döner.
uint64_t glitch()
{
    struct Serit { int32_t r, boy; };
    uint64_t sure = 0;
    const uint32_t kareler = 3 + rastgele() % 4;
    for (uint32_t kare = 0; kare < kareler; kare++) {
        Serit s[3];
        const uint32_t adet = 1 + rastgele() % 3;
        for (uint32_t i = 0; i < adet; i++) {
            s[i].r = static_cast<int32_t>(rastgele() % KARGA_SATIR);
            s[i].boy = static_cast<int32_t>(1 + rastgele() % 4);
            const int32_t kayma = static_cast<int32_t>(1 + rastgele() % KAYMA_AZAMI);
            const int32_t yonlu = rastgele() & 1 ? kayma : -kayma;
            const bool ayris = rastgele() & 1;
            for (int32_t r = s[i].r; r < s[i].r + s[i].boy && r < KARGA_SATIR; r++) serit_boz(r, yonlu, ayris);
        }
        const uint64_t ms = 30 + rastgele() % 40;
        zaman::bekle_ms(ms);
        sure += ms;
        for (uint32_t i = 0; i < adet; i++)
            for (int32_t r = s[i].r; r < s[i].r + s[i].boy && r < KARGA_SATIR; r++) serit_yenile(r);
    }
    return sure;
}

// Kargayı canlı tutan görev: alev, kıpırtı, göz kırpma, baş çevirme, glitch.
// Hepsi aynı görevde, böylece karganın hücrelerine tek bir yazar dokunur.
void karga_gorevi(void*)
{
    constexpr uint64_t KIRPMA_MS = 150;
    uint32_t glitche_kalan = 4;
    for (uint32_t kare = 0;; kare++) {
        const uint32_t evre = kare % 24;     // 18 saniyelik döngü
        if (evre == 14) bas_cevir(KARGA_SAG);
        else if (evre == 19) bas_cevir(KARGA);   // ~3.75 saniye sağa bakar
        kipirti();
        alev_karesi();
        uint64_t kalan = KARE_MS;
        if (kare % 9 == 4) {
            goz_kirp(true);
            zaman::bekle_ms(KIRPMA_MS);
            goz_kirp(false);
            kalan -= KIRPMA_MS;
        }
        if (--glitche_kalan == 0) {          // 3-9 saniyede bir
            kalan -= glitch();
            glitche_kalan = 4 + rastgele() % 9;
        }
        zaman::bekle_ms(kalan);              // uyurken işlemci çubuklarda
    }
}

// ---- Çubuklar -------------------------------------------------------------

struct Cubuk {
    uint32_t y;
    Rgb dolu;
    volatile uint64_t adim = 0;
    volatile uint64_t sonuc = 0;        // hesabın gözlenen çıktısı (aşağıya bkz.)
};

Cubuk cubuklar[2] = {{0, {230, 30, 42}}, {0, {200, 16, 28}}};

constexpr Rgb SONUK = {58, 10, 14};     // dolmamış haneler
constexpr Rgb AKKOR = {255, 190, 160};  // ilerleyen uç
constexpr uint32_t ADIM_HUCRE = 8;      // bir hücre ilerlemek için hesap() sayısı

// İşlemciyi meşgul eden hesap. Sonucu volatile bir alana yazılmazsa clang
// zincirin tamamını ölü kod sayıp siler (noinline bunu engellemez).
// Miktar gözle izlenebilsin diye: QEMU'da yarım işlemciyle ~300 adım/s,
// çubuk ~4 saniyede dolar.
[[gnu::noinline]] uint64_t hesap(uint64_t x)
{
    for (int i = 0; i < 1000000; i++) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
    }
    return x;
}

// Dama deseni: sağ komşu ve alt komşu her zaman öbür hane. Her turda faz
// döner, desen yerinde "akar".
void cubuk_sutunu(const Cubuk& p, uint32_t s, uint32_t tur, Rgb renk)
{
    for (uint32_t r = 0; r < CUBUK_SATIR; r++) hucre(cubuk_x + s * hg, p.y + r * hy, (s + r + tur) & 1, renk);
}

void cubuk_gorevi(void* arg)
{
    auto* p = static_cast<Cubuk*>(arg);
    const uint32_t n = (ekran->genislik - sol - cubuk_x) / hg;
    uint32_t tur = 0, onceki = ~0u;
    uint64_t x = p->y + 1;
    for (;;) {
        x = hesap(x);
        p->sonuc = x;
        p->adim = p->adim + 1;
        const uint32_t s = static_cast<uint32_t>(p->adim / ADIM_HUCRE % n);
        if (s == onceki) continue;
        if (s == 0) {                   // yeni tur: bütün çubuk söner, desen döner
            tur++;
            for (uint32_t i = 0; i < n; i++) cubuk_sutunu(*p, i, tur, SONUK);
        } else {
            cubuk_sutunu(*p, s - 1, tur, p->dolu);
        }
        cubuk_sutunu(*p, s, tur, AKKOR);
        onceki = s;
    }
}

// ---- Terminal ---------------------------------------------------------------

// Karganın sağındaki çerçeveli alan: seri çıktının aynası (seri::ayna_kur).
// Açılış günlüğü, satır görevinin istemi ve yankısı burada da akar; klavyeden
// yazılan da satır görevinden geçip buraya düşer. Hücreler bir tamponda
// tutulur: kaydırma framebuffer'dan okumaz, yalnızca değişen hücreyi çizer.
constexpr uint32_t KONSOL_AZAMI_SUTUN = 160, KONSOL_AZAMI_SATIR = 100;
constexpr Rgb KONSOL_YAZI = {196, 196, 206};
constexpr Rgb KONSOL_CERCEVE = {72, 14, 20};
constexpr Rgb IMLEC = {255, 60, 40};

struct Konsol {
    uint32_t x, y, sutun = 0, satir = 0;    // sutun 0: terminal yok (ekran dar)
    uint16_t tampon[KONSOL_AZAMI_SATIR][KONSOL_AZAMI_SUTUN];   // kod noktası (BMP)
    uint32_t c = 0, r = 0;                  // imleç
    bool imlec_yanik = false;
    bool ciz = true;                        // geçmiş oynatılırken kapalı
    // UTF-8 ve kaçış dizisi çözücüsü (seri alımdakiyle aynı kurallar).
    uint32_t kod = 0;
    int kalan = 0, kacis = 0;
};
Konsol k;

void konsol_hucresi(uint32_t c, uint32_t r)
{
    if (k.ciz) harf(k.x + c * hg, k.y + r * hy, k.tampon[r][c], KONSOL_YAZI);
}

void imleci_sondur()
{
    if (!k.imlec_yanik) return;
    k.imlec_yanik = false;
    if (k.c < k.sutun) konsol_hucresi(k.c, k.r);
}

void kaydir()
{
    for (uint32_t r = 0; r + 1 < k.satir; r++)
        for (uint32_t c = 0; c < k.sutun; c++) {
            if (k.tampon[r][c] == k.tampon[r + 1][c]) continue;
            k.tampon[r][c] = k.tampon[r + 1][c];
            konsol_hucresi(c, r);
        }
    for (uint32_t c = 0; c < k.sutun; c++) {
        if (k.tampon[k.satir - 1][c] == ' ') continue;
        k.tampon[k.satir - 1][c] = ' ';
        konsol_hucresi(c, k.satir - 1);
    }
}

void alt_satir()
{
    k.c = 0;
    if (++k.r == k.satir) {
        kaydir();
        k.r--;
    }
}

void konsol_karakter(uint32_t kod)
{
    imleci_sondur();
    switch (kod) {
    case '\n': alt_satir(); return;
    case '\r': k.c = 0; return;
    case '\b': if (k.c) k.c--; return;
    case '\t': do konsol_karakter(' '); while (k.c % 8); return;
    default: break;
    }
    if (kod < 0x20 || kod > 0xFFFF) return;
    if (k.c == k.sutun) alt_satir();    // satır taşarsa alta kayar
    k.tampon[k.r][k.c] = static_cast<uint16_t>(kod);
    konsol_hucresi(k.c, k.r);
    k.c++;
}

void konsol_bayt(uint8_t b)
{
    if (k.kalan) {
        if ((b & 0xC0) == 0x80) {
            k.kod = k.kod << 6 | (b & 0x3F);
            if (--k.kalan == 0) konsol_karakter(k.kod);
            return;
        }
        k.kalan = 0;
        konsol_karakter('?');
    }
    if (k.kacis == 1) { k.kacis = b == '[' ? 2 : 0; return; }
    if (k.kacis == 2) { if (b >= 0x40 && b <= 0x7E) k.kacis = 0; return; }
    if (b == 0x1B)               k.kacis = 1;
    else if (b < 0x80)           konsol_karakter(b);
    else if ((b & 0xE0) == 0xC0) { k.kod = b & 0x1F; k.kalan = 1; }
    else if ((b & 0xF0) == 0xE0) { k.kod = b & 0x0F; k.kalan = 2; }
    else if ((b & 0xF8) == 0xF0) { k.kod = b & 0x07; k.kalan = 3; }
    else                         konsol_karakter('?');
}

void dikdortgen_cerceve(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, Rgb renk)
{
    const uint32_t p = piksel(renk);
    for (uint32_t x = x0; x <= x1; x++) {
        fb[y0 * ekran->satir_piksel + x] = p;
        fb[y1 * ekran->satir_piksel + x] = p;
    }
    for (uint32_t y = y0; y <= y1; y++) {
        fb[y * ekran->satir_piksel + x0] = p;
        fb[y * ekran->satir_piksel + x1] = p;
    }
}

// Terminali (x, y)'den sağ alt köşeye kadar kurar, çerçevesini çizer ve
// seri aynasına bağlar: açılış günlüğü oynatılır, son satırları görünür.
bool konsol_kur(uint32_t x, uint32_t y, uint32_t alt)
{
    const uint32_t pay = olcekli(20);
    if (ekran->genislik < x + pay || alt < y) return false;
    k.sutun = (ekran->genislik - pay - x) / hg;
    k.satir = (alt - y) / hy;
    if (k.sutun > KONSOL_AZAMI_SUTUN) k.sutun = KONSOL_AZAMI_SUTUN;
    if (k.satir > KONSOL_AZAMI_SATIR) k.satir = KONSOL_AZAMI_SATIR;
    if (k.sutun < 24 || k.satir < 6) {  // sığmıyorsa hiç yok
        k.sutun = 0;
        return false;
    }
    k.x = x;
    k.y = y;
    for (uint32_t r = 0; r < k.satir; r++)
        for (uint32_t c = 0; c < k.sutun; c++) k.tampon[r][c] = ' ';

    const uint32_t ic = olcekli(6);
    dikdortgen_cerceve(x - ic, y - ic, x + k.sutun * hg + ic, y + k.satir * hy + ic, KONSOL_CERCEVE);
    yazi(x, y - ic - hy / 2, " terminal ", ETIKET_RENGI);

    k.ciz = false;                      // geçmişi sessizce oynat, sonra bir kez çiz
    seri::ayna_kur(konsol_bayt);
    cpu::KesmesizBolge bolge;
    k.ciz = true;
    for (uint32_t r = 0; r < k.satir; r++)
        for (uint32_t c = 0; c < k.sutun; c++)
            if (k.tampon[r][c] != ' ') konsol_hucresi(c, r);
    return true;
}

// ---- Paket paneli ---------------------------------------------------------

// Ağ yolu özetleri halkaya koyar, panel görevi saniyede on kez toplayıp çizer:
// paket seli kaç olursa olsun çizim payı sabit kalır, ağ yolu ekranı beklemez.
constexpr uint32_t PANEL_SATIR = 10;
constexpr Rgb GELEN_RENGI = {50, 215, 225};

struct PaketKaydi {
    uint64_t ms;
    bool giden;
    char ozet[64];
};

PaketKaydi paket_halkasi[32];
uint32_t halka_bas = 0, halka_son = 0;      // son - bas: bekleyen; taşan eskiler atlanır
uint64_t gelen_sayisi = 0, giden_sayisi = 0;

struct PaketPaneli {
    uint32_t x = 0, y = 0, sutun = 0;
    PaketKaydi satir[PANEL_SATIR];
    uint32_t adet = 0;
} panel;

void panel_satiri(uint32_t r)
{
    const uint32_t y = panel.y + r * hy, sinir = panel.x + panel.sutun * hg;
    uint32_t x = panel.x;
    if (r < panel.adet) {
        const PaketKaydi& p = panel.satir[r];
        const uint64_t s = p.ms / 1000;
        const char saat[] = {static_cast<char>('0' + s / 36000 % 10), static_cast<char>('0' + s / 3600 % 10), ':',
                             static_cast<char>('0' + s / 600 % 6), static_cast<char>('0' + s / 60 % 10), ':',
                             static_cast<char>('0' + s / 10 % 6), static_cast<char>('0' + s % 10), ' ', 0};
        x = yazi(x, y, saat, ETIKET_RENGI, sinir);
        x = yazi(x, y, p.giden ? "> " : "< ", p.giden ? SAYI_RENGI : GELEN_RENGI, sinir);
        x = yazi(x, y, p.ozet, KONSOL_YAZI, sinir);
    }
    for (; x + hg <= sinir; x += hg) harf(x, y, ' ', KONSOL_YAZI);
}

void panel_basligi()
{
    const uint32_t ic = olcekli(6), y = panel.y - ic - hy / 2;
    uint64_t gelen, giden;
    {
        cpu::KesmesizBolge bolge;
        gelen = gelen_sayisi;
        giden = giden_sayisi;
    }
    uint32_t x = panel.x + panel.sutun * hg - 27 * hg;
    x = yazi(x, y, " gelen ", ETIKET_RENGI);
    x = sayi(x, y, gelen, 6, GELEN_RENGI);
    x = yazi(x, y, " giden ", ETIKET_RENGI);
    x = sayi(x, y, giden, 6, SAYI_RENGI);
    yazi(x, y, " ", ETIKET_RENGI);
}

void panel_gorevi(void*)
{
    uint64_t son_gelen = ~0ull, son_giden = ~0ull;
    for (;;) {
        bool degisti = false;
        for (;;) {
            PaketKaydi p;
            {
                cpu::KesmesizBolge bolge;
                if (halka_bas == halka_son) break;
                p = paket_halkasi[halka_bas % 32];
                halka_bas++;
            }
            if (panel.adet == PANEL_SATIR) {
                for (uint32_t i = 1; i < PANEL_SATIR; i++) panel.satir[i - 1] = panel.satir[i];
                panel.adet--;
            }
            panel.satir[panel.adet++] = p;
            degisti = true;
        }
        if (degisti)
            for (uint32_t r = 0; r < panel.adet; r++) panel_satiri(r);
        if (gelen_sayisi != son_gelen || giden_sayisi != son_giden) {
            son_gelen = gelen_sayisi;
            son_giden = giden_sayisi;
            panel_basligi();
        }
        zaman::bekle_ms(100);
    }
}

void panel_kur(uint32_t x, uint32_t y, uint32_t sutun)
{
    panel.x = x;
    panel.y = y;
    panel.sutun = sutun;
    const uint32_t ic = olcekli(6);
    dikdortgen_cerceve(x - ic, y - ic, x + sutun * hg + ic, y + PANEL_SATIR * hy + ic, KONSOL_CERCEVE);
    yazi(x, y - ic - hy / 2, " paketler ", ETIKET_RENGI);
}

} // namespace

void paket_ekle(bool giden, const char* ozet)
{
    cpu::KesmesizBolge bolge;
    (giden ? giden_sayisi : gelen_sayisi)++;
    PaketKaydi& p = paket_halkasi[halka_son % 32];
    p.ms = zaman::ms();
    p.giden = giden;
    uint32_t i = 0;
    for (; ozet[i] && i + 1 < sizeof p.ozet; i++) p.ozet[i] = ozet[i];
    p.ozet[i] = 0;
    halka_son++;
    if (halka_son - halka_bas > 32) halka_bas = halka_son - 32;
}

void ekrani_devral(const BootFramebuffer& e, bool paket_paneli)
{
    ekran = &e;
    fb = vmm::fiz<volatile uint32_t>(e.taban);
    duzen_kur(e);
    for (int i = 0; i < 2; i++) cubuklar[i].y = cubuk_y[i];
    const uint32_t z = piksel(ZEMIN);
    for (uint32_t y = 0; y < e.yukseklik; y++)
        for (uint32_t x = 0; x < e.genislik; x++) fb[y * e.satir_piksel + x] = z;

    // Üst şerit: koyu kızıldan alev turuncusuna.
    for (uint32_t y = 0; y < olcekli(6); y++)
        for (uint32_t x = 0; x < e.genislik; x++) {
            const uint32_t t = x * 255 / e.genislik;
            fb[y * e.satir_piksel + x] = piksel({static_cast<uint8_t>(90 + t * 165 / 255), static_cast<uint8_t>(t * 110 / 255), 8});
        }

    // Etiketler: çubukların solunda görev adı ve hızı, altında durum satırı.
    // Sayılar durum()'la saniyede bir yenilenir.
    for (int i = 0; i < 2; i++) {
        yazi(sol, cubuk_y[i], i == 0 ? "üst görev" : "alt görev", ETIKET_RENGI);
        yazi(sayi(sol, cubuk_y[i] + hy, 0, 4, SAYI_RENGI), cubuk_y[i] + hy, " adım/s", ETIKET_RENGI);
    }
    yazi(sol, durum_y, "geçiş/s", ETIKET_RENGI);
    sayi(sol + 8 * hg, durum_y, 0, 4, SAYI_RENGI);
    yazi(sol + 14 * hg, durum_y, "açık", ETIKET_RENGI);
    yazi(sol + 19 * hg, durum_y, "00:00:00", SAYI_RENGI);

    // Karga solda, çubuk etiketleriyle aynı hizada; sağında terminal, ağ kartı
    // varsa altında paket paneli. Ekran terminale yetmeyecek kadar darsa terminal
    // açılmaz, karga ortalanır (o da sığmazsa kenarlardan kırpılır).
    const uint32_t kg = KARGA_SUTUN * hg, ky = KARGA_SATIR * hy;
    const uint32_t kx = sol + kg + olcekli(40), ky_ust = ust_alan + olcekli(16);
    const uint32_t alt = e.yukseklik > olcekli(20) ? e.yukseklik - olcekli(20) : 0;
    const uint32_t panel_y = alt > PANEL_SATIR * hy ? alt - PANEL_SATIR * hy : 0;
    const uint32_t ara = olcekli(28);           // iki çerçeve ve panel başlığı
    // Panel terminali en az 6 satırın altına düşürmesin.
    const bool panel_sigar = paket_paneli && panel_y > ky_ust + ara + 6 * hy;
    if (konsol_kur(kx, ky_ust, panel_sigar ? panel_y - ara : alt)) {
        karga_x = sol;
        if (panel_sigar) panel_kur(kx, panel_y, k.sutun);
    } else {
        karga_x = e.genislik > kg ? (e.genislik - kg) / 2 : 0;
    }
    karga_y = ust_alan + (e.yukseklik > ust_alan + ky ? (e.yukseklik - ust_alan - ky) / 2 : 0);
    karga_ciz();
    goz_bul();
}

void baslat()
{
    if (!gorev::olustur("cubuk-ust", cubuk_gorevi, &cubuklar[0]) ||
        !gorev::olustur("cubuk-alt", cubuk_gorevi, &cubuklar[1]) ||
        !gorev::olustur("karga", karga_gorevi, nullptr) ||
        (panel.sutun && !gorev::olustur("panel", panel_gorevi, nullptr)))
        cokme::panik("gosteri gorevleri olusturulamadi");
}

void kalp_atisi(bool yanik)
{
    const uint32_t r = piksel(yanik ? Rgb{255, 60, 40} : ZEMIN);
    for (uint32_t y = olcekli(16); y < olcekli(32); y++)
        for (uint32_t x = ekran->genislik - olcekli(32); x < ekran->genislik - olcekli(16); x++)
            fb[y * ekran->satir_piksel + x] = r;

    // Terminalin imleci de aynı ritimle yanıp söner.
    if (!k.sutun) return;
    cpu::KesmesizBolge bolge;
    if (yanik && k.c < k.sutun) {
        harf(k.x + k.c * hg, k.y + k.r * hy, '_', IMLEC);
        k.imlec_yanik = true;
    } else {
        imleci_sondur();
    }
}

uint64_t adim(int i) { return cubuklar[i].adim; }

void durum(uint64_t gecis, uint64_t simdi_ms)
{
    static uint64_t once_ms = 0, once_gecis, once_adim[2];
    const uint64_t dt = simdi_ms - once_ms;
    if (once_ms && dt) {
        for (int i = 0; i < 2; i++)
            sayi(sol, cubuk_y[i] + hy, (cubuklar[i].adim - once_adim[i]) * 1000 / dt, 4, SAYI_RENGI);
        sayi(sol + 8 * hg, durum_y, (gecis - once_gecis) * 1000 / dt, 4, SAYI_RENGI);
        const uint64_t sn = simdi_ms / 1000;
        char t[] = "00:00:00";
        const uint64_t parca[3] = {sn / 3600 % 100, sn / 60 % 60, sn % 60};
        for (int i = 0; i < 3; i++) {
            t[i * 3] = static_cast<char>('0' + parca[i] / 10);
            t[i * 3 + 1] = static_cast<char>('0' + parca[i] % 10);
        }
        yazi(sol + 19 * hg, durum_y, t, SAYI_RENGI);
    }
    once_ms = simdi_ms;
    once_gecis = gecis;
    for (int i = 0; i < 2; i++) once_adim[i] = cubuklar[i].adim;
}

} // namespace gosteri
