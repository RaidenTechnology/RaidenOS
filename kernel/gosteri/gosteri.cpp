#include "gosteri.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../zaman.hpp"

namespace gosteri {

namespace {

#include "karga.inc"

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
uint32_t ust_alan;                      // çubukların bittiği yer; altı karganın
// Hücrenin her piksel sütunu/satırı hane bit eşleminin hangi sütununa/satırına
// düşüyor; -1: hanenin çevresindeki boşluk.
int8_t hane_sutunu[HUCRE_AZAMI], hane_satiri[HUCRE_AZAMI];

uint32_t olcekli(uint32_t v) { return (v * olcek + 128) / 256; }   // tasarım pikseli → ekran

constexpr uint8_t HANE[2][10] = {
    {0b011110, 0b110011, 0b110011, 0b110111, 0b111011,
     0b110011, 0b110011, 0b110011, 0b110011, 0b011110},
    {0b001100, 0b011100, 0b111100, 0b001100, 0b001100,
     0b001100, 0b001100, 0b001100, 0b001100, 0b111111},
};

struct Rgb { uint8_t r, g, b; };

constexpr Rgb ZEMIN = {10, 10, 18};
constexpr Rgb GOZ = {255, 40, 30};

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

    sol = olcekli(64);
    cubuk_y[0] = olcekli(36);
    cubuk_y[1] = cubuk_y[0] + 3 * hy;                   // arada bir satır boşluk
    ust_alan = cubuk_y[1] + CUBUK_SATIR * hy + olcekli(8);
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

char maske(int32_t c, int32_t r)
{
    if (c < 0 || r < 0 || c >= KARGA_SUTUN || r >= KARGA_SATIR) return '.';
    return KARGA[r][c];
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
    if (ch == '.') bos_hucre(x, y);
    else hucre(x, y, hane(static_cast<uint32_t>(c), static_cast<uint32_t>(r)), karga_rengi(ch, static_cast<uint32_t>(c)));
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

void alev_gorevi(void*)
{
    for (;;) {
        alev_karesi();
        zaman::bekle_ms(KARE_MS);       // uyurken işlemci çubuklarda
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
    for (uint32_t r = 0; r < CUBUK_SATIR; r++) hucre(sol + s * hg, p.y + r * hy, (s + r + tur) & 1, renk);
}

void cubuk_gorevi(void* arg)
{
    auto* p = static_cast<Cubuk*>(arg);
    const uint32_t n = (ekran->genislik - 2 * sol) / hg;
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

} // namespace

void ekrani_devral(const BootFramebuffer& e)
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

    // Karga çubukların altında ortalanır; ekran küçükse kenarlardan kırpılır.
    const uint32_t kg = KARGA_SUTUN * hg, ky = KARGA_SATIR * hy;
    karga_x = e.genislik > kg ? (e.genislik - kg) / 2 : 0;
    karga_y = ust_alan + (e.yukseklik > ust_alan + ky ? (e.yukseklik - ust_alan - ky) / 2 : 0);
    for (int32_t r = 0; r < KARGA_SATIR; r++)
        for (int32_t c = 0; c < KARGA_SUTUN; c++) {
            karga_hucresi(c, r);
            if (KARGA[r][c] == 'E' && goz_c < 0) {
                goz_c = c;
                goz_r = r;
            }
        }
    if (goz_c < 0) cokme::panik("gosteri: karga maskesinde goz (E) yok");
}

void baslat()
{
    if (!gorev::olustur("cubuk-ust", cubuk_gorevi, &cubuklar[0]) ||
        !gorev::olustur("cubuk-alt", cubuk_gorevi, &cubuklar[1]) ||
        !gorev::olustur("alev", alev_gorevi, nullptr))
        cokme::panik("gosteri gorevleri olusturulamadi");
}

void kalp_atisi(bool yanik)
{
    const uint32_t r = piksel(yanik ? Rgb{255, 60, 40} : ZEMIN);
    for (uint32_t y = olcekli(16); y < olcekli(32); y++)
        for (uint32_t x = ekran->genislik - olcekli(32); x < ekran->genislik - olcekli(16); x++)
            fb[y * ekran->satir_piksel + x] = r;
}

uint64_t adim(int i) { return cubuklar[i].adim; }

} // namespace gosteri
