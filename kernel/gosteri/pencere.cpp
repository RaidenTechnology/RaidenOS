#include "pencere.hpp"
#include "../../user/rt/abi.hpp"
#include "gosteri.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/obek.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../smp.hpp"
#include "../surucu/fare.hpp"
#include "../surucu/klavye.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

namespace pencere {

namespace {

#include "imlec.inc"

constexpr uint32_t KARO_US = 5, KARO = 1u << KARO_US;
constexpr uint32_t KARO_SUTUN_AZAMI = 256, KARO_SATIR_AZAMI = 160;
constexpr uint32_t ODAK = 0x961420, SONUK = 0x30161C, GOVDE_RENGI = 0x12121E, BASLIK_YAZISI = 0xF0E6E6;
constexpr uint32_t IMLEC_KENARI = 0xFFF0EB, IMLEC_ICI = 0xE61E2A, ETIKET_RENGI = 0x70707C, SAYI_RENGI = 0xFF6050;
constexpr uint32_t CUBUK_RENGI = 0x1A0E16, SIMGE_KENARI = 0xE61E2A, SIMGE_ICI = 0x5A1A20, SAYDAM = 0xFF000000u;
constexpr uint32_t SIMGE_G = 16, SIMGE_Y = 12, SIMGE_YAZI = 6;
constexpr const char* SIMGE_ADI = "Gezgin";
constexpr const char* SIMGE_SEKLI[SIMGE_Y] = {
    " ######         ",
    "#......#        ",
    "################",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "################",
};
constexpr uint64_t KARE_MS = 8;
enum Bolge : uint8_t { DISARI, GOVDE, BASLIK, KAPAT, KUCULT, BUYUT };
struct Pencere {
    uint32_t no = 0;
    int32_t x = 0, y = 0;
    uint32_t g = 0, v = 0;
    uint32_t* p = nullptr;
    uint32_t sutun = 0, satir = 0;
    uint8_t cerceve = 0;
    bool kalici = false, gizli = false, buyuk = false, boyutlanir = false;
    int32_t eski_x = 0, eski_y = 0;
    uint32_t eski_g = 0, eski_v = 0;
    uint64_t sahip = 0;
    char baslik[BASLIK_AZAMI] = {};
    abi::PencereOlayi olay[abi::PENCERE_OLAY_AZAMI] = {};
    uint32_t olay_bas = 0, olay_adet = 0;
};
struct Sahne {
    volatile uint32_t* hedef = nullptr;
    const uint32_t* masaustu = nullptr;
    uint32_t g = 0, v = 0, adim = 0;
    uint32_t hg = 8, hy = 12;
    uint32_t kat = 1, kenar = 2, ic = 4, baslik_y = 18;
    uint32_t odak_rengi = 0, sonuk_rengi = 0, govde_rengi = 0, baslik_yazisi = 0;
    uint32_t imlec_kenari = 0, imlec_ici = 0;
    bool rgbx = false, cerceveli = false, imlec_acik = false;
    int32_t ix = 0, iy = 0;
    uint32_t suruklenen = 0;
    int32_t tutma_x = 0, tutma_y = 0;
    uint32_t sonraki_no = 0, adet = 0;
    uint8_t sira[AZAMI] = {};
    Pencere pencereler[AZAMI];
    uint32_t* cubuk = nullptr;
    uint32_t cubuk_v = 0, cubuk_rengi = 0, sayi_rengi = 0;
    uint32_t dugme_sutun = 14, saat_sutun = 8;
    uint64_t saat_sn = ~0ull;
    char saat[9] = "00:00:00";
    uint32_t* simge = nullptr;
    int32_t sx = 0, sy = 0;
    uint32_t sg = 0, sv = 0, simge_kenari = 0, simge_ici = 0;
    bool simge_secili = false;
    uint32_t ac_istegi = 0, buyutulecek = 0, gizli_yazi = 0;
    uint64_t kirli[KARO_SATIR_AZAMI][KARO_SUTUN_AZAMI / 64] = {};
};
Sahne sahne;
uint32_t karo_tamponu[KARO * KARO];
volatile bool etkin_mi = false;
void (*volatile simge_acici)() = nullptr;
kilit::Kilit pencere_kilidi("pencere");
int32_t kucugu(int32_t a, int32_t b) { return a < b ? a : b; }
int32_t buyugu(int32_t a, int32_t b) { return a > b ? a : b; }
int32_t sinirla(int64_t v, int64_t alt, int64_t ust)
{
    return static_cast<int32_t>(v < alt ? alt : v > ust ? ust : v);
}
uint32_t renk(const Sahne& s, uint32_t rgb)
{
    const uint32_t r = rgb >> 16 & 0xFF, g = rgb >> 8 & 0xFF, b = rgb & 0xFF;
    return s.rgbx ? r | g << 8 | b << 16 : b | g << 8 | r << 16;
}
void olculeri_kur(Sahne& s, uint32_t hg, uint32_t hy, uint32_t kat, bool rgbx)
{
    s.hg = hg;
    s.hy = hy;
    s.kat = kat;
    s.kenar = 2 * kat;
    s.ic = 4 * kat;
    s.baslik_y = hy + 6 * kat;
    s.rgbx = rgbx;
    s.odak_rengi = renk(s, ODAK);
    s.sonuk_rengi = renk(s, SONUK);
    s.govde_rengi = renk(s, GOVDE_RENGI);
    s.baslik_yazisi = renk(s, BASLIK_YAZISI);
    s.gizli_yazi = renk(s, ETIKET_RENGI);
    s.imlec_kenari = renk(s, IMLEC_KENARI);
    s.imlec_ici = renk(s, IMLEC_ICI);
    s.cubuk_rengi = renk(s, CUBUK_RENGI);
    s.sayi_rengi = renk(s, SAYI_RENGI);
    s.simge_kenari = renk(s, SIMGE_KENARI);
    s.simge_ici = renk(s, SIMGE_ICI);
}
void kirlet_ic(Sahne& s, int64_t x, int64_t y, int64_t g, int64_t v)
{
    const int64_t x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    const int64_t x1 = x + g > s.g ? s.g : x + g, y1 = y + v > s.v ? s.v : y + v;
    if (x0 >= x1 || y0 >= y1) return;
    for (int64_t r = y0 >> KARO_US; r <= (y1 - 1) >> KARO_US; r++)
        for (int64_t k = x0 >> KARO_US; k <= (x1 - 1) >> KARO_US; k++)
            __atomic_fetch_or(&s.kirli[r][k / 64], 1ull << (k % 64), __ATOMIC_RELAXED);
}
void pencereyi_kirlet(Sahne& s, const Pencere& w) { kirlet_ic(s, w.x, w.y, w.g, w.v); }
void imleci_kirlet(Sahne& s)
{
    if (s.imlec_acik) kirlet_ic(s, s.ix, s.iy, FARE_G * static_cast<int64_t>(s.kat), FARE_Y * static_cast<int64_t>(s.kat));
}
void karo_birlestir(const Sahne& s, uint32_t kx, uint32_t ky, uint32_t* tampon)
{
    const int32_t x0 = static_cast<int32_t>(kx << KARO_US), y0 = static_cast<int32_t>(ky << KARO_US);
    const int32_t x1 = kucugu(x0 + static_cast<int32_t>(KARO), static_cast<int32_t>(s.g));
    const int32_t y1 = kucugu(y0 + static_cast<int32_t>(KARO), static_cast<int32_t>(s.v));
    const auto kare = [&](int32_t x, int32_t y) -> uint32_t& { return tampon[static_cast<uint32_t>(y - y0) * KARO + static_cast<uint32_t>(x - x0)]; };
    for (int32_t y = y0; y < y1; y++) {
        const uint32_t* k = s.masaustu + static_cast<uint64_t>(y) * s.adim;
        for (int32_t x = x0; x < x1; x++) kare(x, y) = k[x];
    }
    if (s.simge) {
        const int32_t a0 = buyugu(x0, s.sx), a1 = kucugu(x1, s.sx + static_cast<int32_t>(s.sg));
        const int32_t b0 = buyugu(y0, s.sy), b1 = kucugu(y1, s.sy + static_cast<int32_t>(s.sv));
        for (int32_t y = b0; y < b1; y++) {
            const uint32_t* k = s.simge + static_cast<uint64_t>(y - s.sy) * s.sg;
            for (int32_t x = a0; x < a1; x++)
                if (k[x - s.sx] != SAYDAM) kare(x, y) = k[x - s.sx];
        }
    }
    for (uint32_t i = 0; i < s.adet; i++) {
        const Pencere& w = s.pencereler[s.sira[i]];
        if (w.gizli) continue;
        const int32_t a0 = buyugu(x0, w.x), a1 = kucugu(x1, w.x + static_cast<int32_t>(w.g));
        const int32_t b0 = buyugu(y0, w.y), b1 = kucugu(y1, w.y + static_cast<int32_t>(w.v));
        for (int32_t y = b0; y < b1; y++) {
            const uint32_t* k = w.p + static_cast<uint64_t>(y - w.y) * w.g;
            for (int32_t x = a0; x < a1; x++) kare(x, y) = k[x - w.x];
        }
    }
    if (s.cubuk_v) {
        const int32_t c0 = static_cast<int32_t>(s.v - s.cubuk_v);
        for (int32_t y = buyugu(y0, c0); y < y1; y++) {
            const uint32_t* k = s.cubuk + static_cast<uint64_t>(y - c0) * s.g;
            for (int32_t x = x0; x < x1; x++) kare(x, y) = k[x];
        }
    }
    if (s.imlec_acik) {
        const int32_t kat = static_cast<int32_t>(s.kat);
        const int32_t a0 = buyugu(x0, s.ix), a1 = kucugu(x1, s.ix + FARE_G * kat);
        const int32_t b0 = buyugu(y0, s.iy), b1 = kucugu(y1, s.iy + FARE_Y * kat);
        for (int32_t y = b0; y < b1; y++) {
            const char* satir = FARE_SEKLI[(y - s.iy) / kat];
            for (int32_t x = a0; x < a1; x++) {
                const char ch = satir[(x - s.ix) / kat];
                if (ch != ' ') kare(x, y) = ch == 'X' ? s.imlec_kenari : s.imlec_ici;
            }
        }
    }
    for (int32_t y = y0; y < y1; y++) {
        volatile uint32_t* h = s.hedef + static_cast<uint64_t>(y) * s.adim;
        for (int32_t x = x0; x < x1; x++) h[x] = kare(x, y);
    }
}
uint32_t kirlileri_birlestir(Sahne& s, uint32_t* tampon)
{
    const uint32_t satir = (s.v + KARO - 1) >> KARO_US, sutun = (s.g + KARO - 1) >> KARO_US;
    uint32_t adet = 0;
    for (uint32_t r = 0; r < satir; r++)
        for (uint32_t w = 0; w * 64 < sutun; w++) {
            if (!__atomic_load_n(&s.kirli[r][w], __ATOMIC_RELAXED)) continue;
            kilit::KilitliBolge bolge(pencere_kilidi);
            for (uint64_t m = __atomic_exchange_n(&s.kirli[r][w], 0, __ATOMIC_RELAXED); m; m &= m - 1) {
                karo_birlestir(s, w * 64 + static_cast<uint32_t>(__builtin_ctzll(m)), r, tampon);
                adet++;
            }
        }
    return adet;
}
Pencere* bul(Sahne& s, uint32_t no)
{
    for (uint32_t i = 0; i < s.adet; i++)
        if (s.pencereler[s.sira[i]].no == no) return &s.pencereler[s.sira[i]];
    return nullptr;
}
uint32_t dugme_eni(const Sahne& s) { return s.hg + 2 * s.ic; }
uint32_t dugme_sayisi(const Pencere& w) { return 1u + !w.kalici + w.boyutlanir; }
Bolge dugme_turu(const Pencere& w, uint32_t k)
{
    if (!w.kalici && k-- == 0) return KAPAT;
    if (w.boyutlanir && k-- == 0) return BUYUT;
    return k == 0 ? KUCULT : BASLIK;
}
void kutu_cizgisi(const Sahne& s, Pencere& w, uint32_t x, uint32_t y, uint32_t g, uint32_t v)
{
    for (uint32_t i = 0; i < g; i++)
        for (uint32_t k = 0; k < s.kat; k++) {
            w.p[static_cast<uint64_t>(y + k) * w.g + x + i] = s.baslik_yazisi;
            w.p[static_cast<uint64_t>(y + s.kat + k) * w.g + x + i] = s.baslik_yazisi;
            w.p[static_cast<uint64_t>(y + v - 1 - k) * w.g + x + i] = s.baslik_yazisi;
        }
    for (uint32_t j = 0; j < v; j++)
        for (uint32_t k = 0; k < s.kat; k++) {
            w.p[static_cast<uint64_t>(y + j) * w.g + x + k] = s.baslik_yazisi;
            w.p[static_cast<uint64_t>(y + j) * w.g + x + g - 1 - k] = s.baslik_yazisi;
        }
}
void cerceve_ciz(Sahne& s, Pencere& w, bool odakta)
{
    const uint32_t boya = odakta ? s.odak_rengi : s.sonuk_rengi, ust = s.kenar + s.baslik_y;
    for (uint32_t y = 0; y < w.v; y++)
        for (uint32_t x = 0; x < w.g; x++)
            if (y < ust || y >= w.v - s.kenar || x < s.kenar || x >= w.g - s.kenar) w.p[static_cast<uint64_t>(y) * w.g + x] = boya;
    const uint32_t de = dugme_eni(s), n = dugme_sayisi(w), yazi_y = s.kenar + 3 * s.kat;
    const uint32_t sol = w.g > s.kenar + n * de ? w.g - s.kenar - n * de : 0;
    gosteri::yuzeye_yaz(w.p, w.g, s.kenar + s.ic, yazi_y, w.baslik, s.baslik_yazisi, boya, sol);
    for (uint32_t k = 0; k < n && w.g >= s.kenar + (k + 1) * de; k++) {
        const uint32_t x = w.g - s.kenar - (k + 1) * de + s.ic;
        const Bolge t = dugme_turu(w, k);
        if (t == KAPAT) {
            gosteri::yuzeye_yaz(w.p, w.g, x, yazi_y, "x", s.baslik_yazisi, boya, x + s.hg);
        } else if (t == KUCULT) {
            gosteri::yuzeye_yaz(w.p, w.g, x, yazi_y, "_", s.baslik_yazisi, boya, x + s.hg);
        } else if (w.buyuk) {
            const uint32_t b = s.hg - 2 * s.kat, on_y = yazi_y + 3 * s.kat;
            kutu_cizgisi(s, w, x + 2 * s.kat, yazi_y + s.kat, b, b);
            for (uint32_t j = 0; j < b; j++)
                for (uint32_t i = 0; i < b; i++) w.p[static_cast<uint64_t>(on_y + j) * w.g + x + i] = boya;
            kutu_cizgisi(s, w, x, on_y, b, b);
        } else {
            kutu_cizgisi(s, w, x, yazi_y + s.kat, s.hg - s.kat, s.hg - s.kat);
        }
    }
    kirlet_ic(s, w.x, w.y, w.g, ust);
    kirlet_ic(s, w.x, static_cast<int64_t>(w.y) + w.v - s.kenar, w.g, s.kenar);
    kirlet_ic(s, w.x, w.y, s.kenar, w.v);
    kirlet_ic(s, static_cast<int64_t>(w.x) + w.g - s.kenar, w.y, s.kenar, w.v);
}
uint32_t dugme_g(const Sahne& s) { return s.dugme_sutun * s.hg + 2 * s.ic; }
uint32_t saat_x(const Sahne& s) { return s.g - s.ic - s.saat_sutun * s.hg; }
uint32_t dugmeler(const Sahne& s, uint32_t* nolar)
{
    uint32_t n = 0;
    for (const Pencere& w : s.pencereler) {
        if (!w.no) continue;
        uint32_t i = n++;
        for (; i > 0 && nolar[i - 1] > w.no; i--) nolar[i] = nolar[i - 1];
        nolar[i] = w.no;
    }
    while (n && s.ic + n * (dugme_g(s) + s.ic) > saat_x(s)) n--;
    return n;
}
void saati_ciz(Sahne& s)
{
    const uint32_t x = saat_x(s);
    gosteri::yuzeye_yaz(s.cubuk, s.g, x, 2 * s.kat, s.saat, s.sayi_rengi, s.cubuk_rengi, x + s.saat_sutun * s.hg);
    kirlet_ic(s, x, static_cast<int64_t>(s.v) - s.cubuk_v, s.saat_sutun * s.hg, s.cubuk_v);
}
void saati_kur(Sahne& s, uint64_t sn)
{
    s.saat_sn = sn;
    const uint64_t parca[3] = {sn / 3600 % 100, sn / 60 % 60, sn % 60};
    for (uint32_t i = 0; i < 3; i++) {
        s.saat[i * 3] = static_cast<char>('0' + parca[i] / 10);
        s.saat[i * 3 + 1] = static_cast<char>('0' + parca[i] % 10);
    }
    if (s.cubuk_v) saati_ciz(s);
}
void cubugu_ciz(Sahne& s)
{
    if (!s.cubuk_v) return;
    for (uint64_t i = 0; i < static_cast<uint64_t>(s.g) * s.cubuk_v; i++) s.cubuk[i] = s.cubuk_rengi;
    uint32_t nolar[AZAMI];
    const uint32_t n = dugmeler(s, nolar), dg = dugme_g(s), ust = s.adet ? s.pencereler[s.sira[s.adet - 1]].no : 0;
    for (uint32_t i = 0; i < n; i++) {
        const Pencere& w = *bul(s, nolar[i]);
        const uint32_t x = s.ic + i * (dg + s.ic), boya = w.gizli ? s.cubuk_rengi : w.no == ust ? s.odak_rengi : s.sonuk_rengi;
        for (uint32_t y = s.kat; y < s.cubuk_v - s.kat; y++)
            for (uint32_t k = x; k < x + dg; k++) s.cubuk[static_cast<uint64_t>(y) * s.g + k] = w.gizli && y > s.kat && y + s.kat + 1 < s.cubuk_v && k > x && k + 1 < x + dg ? boya : w.gizli ? s.sonuk_rengi : boya;
        gosteri::yuzeye_yaz(s.cubuk, s.g, x + s.ic, 2 * s.kat, w.baslik, w.gizli ? s.gizli_yazi : s.baslik_yazisi, boya, x + dg - s.ic);
    }
    saati_ciz(s);
    kirlet_ic(s, 0, static_cast<int64_t>(s.v) - s.cubuk_v, s.g, s.cubuk_v);
}
bool cubukta(const Sahne& s, int32_t y) { return s.cubuk_v && y >= static_cast<int32_t>(s.v - s.cubuk_v); }
uint32_t cubuk_isabet(const Sahne& s, int32_t x)
{
    uint32_t nolar[AZAMI];
    const uint32_t n = dugmeler(s, nolar), adim = dugme_g(s) + s.ic;
    if (x < static_cast<int32_t>(s.ic)) return 0;
    const uint32_t u = static_cast<uint32_t>(x) - s.ic, i = u / adim;
    return i < n && u % adim < dugme_g(s) ? nolar[i] : 0;
}
void odagi_ciz(Sahne& s)
{
    if (s.cerceveli)
        for (uint32_t i = 0; i < s.adet; i++) {
            Pencere& w = s.pencereler[s.sira[i]];
            const uint8_t durum = i + 1 == s.adet ? 2 : 1;
            if (w.cerceve == durum) continue;
            w.cerceve = durum;
            cerceve_ciz(s, w, durum == 2);
        }
    cubugu_ciz(s);
}
void konumu_sinirla(const Sahne& s, const Pencere& w, int64_t& x, int64_t& y)
{
    x = sinirla(x, 2 * static_cast<int64_t>(s.hg) - w.g, static_cast<int64_t>(s.g) - 2 * static_cast<int64_t>(s.hg));
    y = sinirla(y, 0, static_cast<int64_t>(s.v) - s.cubuk_v - s.kenar - s.baslik_y);
}
uint32_t ekle(Sahne& s, const Pencere& taslak)
{
    if (s.adet == AZAMI) return 0;
    uint8_t yuva = 0;
    while (s.pencereler[yuva].no) yuva++;
    Pencere& w = s.pencereler[yuva];
    w = taslak;
    int64_t x = taslak.x, y = taslak.y;
    konumu_sinirla(s, w, x, y);
    w.x = static_cast<int32_t>(x);
    w.y = static_cast<int32_t>(y);
    w.no = ++s.sonraki_no;
    w.cerceve = 0;
    s.sira[s.adet++] = yuva;
    pencereyi_kirlet(s, w);
    odagi_ciz(s);
    return w.no;
}
uint32_t* cikar(Sahne& s, uint32_t no)
{
    for (uint32_t i = 0; i < s.adet; i++) {
        Pencere& w = s.pencereler[s.sira[i]];
        if (w.no != no) continue;
        uint32_t* p = w.p;
        pencereyi_kirlet(s, w);
        w = Pencere{};
        for (uint32_t j = i + 1; j < s.adet; j++) s.sira[j - 1] = s.sira[j];
        s.adet--;
        if (s.suruklenen == no) s.suruklenen = 0;
        odagi_ciz(s);
        return p;
    }
    return nullptr;
}
bool one_al_ic(Sahne& s, uint32_t no)
{
    for (uint32_t i = 0; i < s.adet; i++) {
        const uint8_t yuva = s.sira[i];
        Pencere& w = s.pencereler[yuva];
        if (w.no != no) continue;
        const bool gorunur = w.gizli;
        w.gizli = false;
        if (i + 1 == s.adet) {
            if (gorunur) {
                pencereyi_kirlet(s, w);
                odagi_ciz(s);
            }
            return true;
        }
        for (uint32_t j = i + 1; j < s.adet; j++) s.sira[j - 1] = s.sira[j];
        s.sira[s.adet - 1] = yuva;
        pencereyi_kirlet(s, s.pencereler[yuva]);
        odagi_ciz(s);
        return true;
    }
    return false;
}
bool kucult_ic(Sahne& s, uint32_t no)
{
    for (uint32_t i = 0; i < s.adet; i++) {
        const uint8_t yuva = s.sira[i];
        Pencere& w = s.pencereler[yuva];
        if (w.no != no) continue;
        if (w.gizli) return true;
        w.gizli = true;
        for (uint32_t j = i; j > 0; j--) s.sira[j] = s.sira[j - 1];
        s.sira[0] = yuva;
        if (s.suruklenen == no) s.suruklenen = 0;
        pencereyi_kirlet(s, w);
        odagi_ciz(s);
        return true;
    }
    return false;
}
void cubuk_tik(Sahne& s, uint32_t no)
{
    const Pencere* w = bul(s, no);
    if (w && !w->gizli && s.pencereler[s.sira[s.adet - 1]].no == no) kucult_ic(s, no);
    else one_al_ic(s, no);
}
bool tasi_ic(Sahne& s, uint32_t no, int64_t x, int64_t y)
{
    Pencere* w = bul(s, no);
    if (!w) return false;
    konumu_sinirla(s, *w, x, y);
    if (x == w->x && y == w->y) return true;
    pencereyi_kirlet(s, *w);
    w->x = static_cast<int32_t>(x);
    w->y = static_cast<int32_t>(y);
    pencereyi_kirlet(s, *w);
    return true;
}
Bolge isabet(const Sahne& s, const Pencere& w, int32_t x, int32_t y)
{
    if (x < w.x || y < w.y || x >= w.x + static_cast<int32_t>(w.g) || y >= w.y + static_cast<int32_t>(w.v)) return DISARI;
    if (y >= w.y + static_cast<int32_t>(s.kenar + s.baslik_y)) return GOVDE;
    const int32_t sag = w.x + static_cast<int32_t>(w.g) - static_cast<int32_t>(s.kenar);
    return dugme_turu(w, x >= sag ? 0 : static_cast<uint32_t>(sag - 1 - x) / dugme_eni(s));
}
uint32_t* kapat_ic(Sahne& s, uint32_t no)
{
    const Pencere* w = bul(s, no);
    return w && !w->kalici ? cikar(s, no) : nullptr;
}
void yerlestir(const Sahne& s, Pencere& t, uint32_t ozellik, int32_t ic_x, int32_t ic_y)
{
    t.kalici = ozellik & KALICI;
    if (ozellik & YERLI) {
        t.x = ic_x - static_cast<int32_t>(s.kenar + s.ic);
        t.y = ic_y - static_cast<int32_t>(s.kenar + s.baslik_y + s.ic);
        return;
    }
    const int32_t kayma = static_cast<int32_t>(s.sonraki_no % AZAMI * 2 * s.hy);
    t.x = static_cast<int32_t>((s.g - t.g) / 2) + kayma;
    t.y = static_cast<int32_t>((s.v - t.v) / 2) + kayma;
}
bool icerikte(const Sahne& s, const Pencere& w, int32_t x, int32_t y, int32_t& cx, int32_t& cy)
{
    const int32_t ox = static_cast<int32_t>(s.kenar + s.ic), oy = static_cast<int32_t>(s.kenar + s.baslik_y + s.ic);
    cx = x - w.x - ox;
    cy = y - w.y - oy;
    return cx >= 0 && cy >= 0 && cx < static_cast<int32_t>(w.g) - 2 * ox && cy < static_cast<int32_t>(w.v) - oy - ox;
}
bool olay_koy(Pencere& w, uint32_t tur, int32_t x, int32_t y, int32_t deger, uint32_t tus = 0, uint32_t degistirici = 0)
{
    if (!w.sahip || w.olay_adet == abi::PENCERE_OLAY_AZAMI) return false;
    w.olay[(w.olay_bas + w.olay_adet++) % abi::PENCERE_OLAY_AZAMI] = {tur, x, y, deger, tus, degistirici};
    return true;
}
Pencere* noktadaki(Sahne& s, int32_t x, int32_t y, Bolge& b)
{
    if (cubukta(s, y)) return nullptr;
    for (uint32_t i = s.adet; i-- > 0;) {
        Pencere& w = s.pencereler[s.sira[i]];
        if (w.gizli) continue;
        b = isabet(s, w, x, y);
        if (b != DISARI) return &w;
    }
    return nullptr;
}
void simge_olc(Sahne& s)
{
    const uint32_t u = 2 * s.kat;
    s.sg = static_cast<uint32_t>(buyugu(static_cast<int32_t>(SIMGE_G * u), static_cast<int32_t>(SIMGE_YAZI * s.hg))) + 2 * s.ic;
    s.sv = SIMGE_Y * u + s.hy + 3 * s.ic;
}
void simge_ciz(Sahne& s)
{
    const uint32_t u = 2 * s.kat, zemin = s.simge_secili ? s.sonuk_rengi : SAYDAM, x0 = (s.sg - SIMGE_G * u) / 2;
    for (uint64_t i = 0; i < static_cast<uint64_t>(s.sg) * s.sv; i++) s.simge[i] = zemin;
    for (uint32_t y = 0; y < SIMGE_Y * u; y++)
        for (uint32_t x = 0; x < SIMGE_G * u; x++) {
            const char ch = SIMGE_SEKLI[y / u][x / u];
            if (ch != ' ') s.simge[static_cast<uint64_t>(s.ic + y) * s.sg + x0 + x] = ch == '#' ? s.simge_kenari : s.simge_ici;
        }
    const uint32_t yx = (s.sg - SIMGE_YAZI * s.hg) / 2;
    gosteri::yuzeye_yaz(s.simge, s.sg, yx, 2 * s.ic + SIMGE_Y * u, SIMGE_ADI, s.baslik_yazisi, zemin, yx + SIMGE_YAZI * s.hg);
    kirlet_ic(s, s.sx, s.sy, s.sg, s.sv);
}
bool simgede(Sahne& s, int32_t x, int32_t y)
{
    Bolge b;
    return s.simge && x >= s.sx && y >= s.sy && x < s.sx + static_cast<int32_t>(s.sg) && y < s.sy + static_cast<int32_t>(s.sv) && !noktadaki(s, x, y, b);
}
uint32_t fare_isle(Sahne& s, int32_t dx, int32_t dy, bool basili, uint8_t basilan, int32_t tekerlek = 0, uint8_t degistirici = 0)
{
    const int32_t x = sinirla(static_cast<int64_t>(s.ix) + dx, 0, static_cast<int64_t>(s.g) - 1);
    const int32_t y = sinirla(static_cast<int64_t>(s.iy) + dy, 0, static_cast<int64_t>(s.v) - 1);
    if (x != s.ix || y != s.iy) {
        imleci_kirlet(s);
        s.ix = x;
        s.iy = y;
        imleci_kirlet(s);
    }
    uint32_t kapanacak = 0;
    Bolge b = DISARI;
    int32_t cx, cy;
    if (tekerlek)
        if (Pencere* w = noktadaki(s, s.ix, s.iy, b); w && icerikte(s, *w, s.ix, s.iy, cx, cy)) olay_koy(*w, abi::OLAY_TEKERLEK, cx, cy, tekerlek);
    if (basilan & fare::SOL) {
        s.suruklenen = 0;
        if (cubukta(s, s.iy)) {
            const uint32_t no = cubuk_isabet(s, s.ix);
            if (no) cubuk_tik(s, no);
        }
        const bool simgeye = simgede(s, s.ix, s.iy);
        if (simgeye && s.simge_secili) s.ac_istegi++;
        if (simgeye != s.simge_secili) {
            s.simge_secili = simgeye;
            simge_ciz(s);
        }
    }
    if (basilan) {
        if (Pencere* w = noktadaki(s, s.ix, s.iy, b)) {
            if (icerikte(s, *w, s.ix, s.iy, cx, cy)) olay_koy(*w, abi::OLAY_TIK, cx, cy, basilan, 0, degistirici);
            if (basilan & fare::SOL) {
                if (b == KUCULT) {
                    kucult_ic(s, w->no);
                } else {
                    one_al_ic(s, w->no);
                }
                if (b == KAPAT) {
                    kapanacak = w->no;
                } else if (b == BUYUT) {
                    s.buyutulecek = w->no;
                } else if (b == BASLIK && !w->buyuk) {
                    s.suruklenen = w->no;
                    s.tutma_x = s.ix - w->x;
                    s.tutma_y = s.iy - w->y;
                }
            }
        }
    }
    if (!basili) s.suruklenen = 0;
    else if (s.suruklenen) tasi_ic(s, s.suruklenen, static_cast<int64_t>(s.ix) - s.tutma_x, static_cast<int64_t>(s.iy) - s.tutma_y);
    return kapanacak;
}
bool yaz_ic(Sahne& s, uint32_t no, uint32_t sutun, uint32_t satir, const char* metin, uint32_t rgb)
{
    Pencere* w = bul(s, no);
    if (!w) return false;
    if (sutun >= w->sutun || satir >= w->satir) return true;
    const uint32_t ic_x = s.kenar + s.ic, x = ic_x + sutun * s.hg;
    const uint32_t y = s.kenar + s.baslik_y + s.ic + satir * s.hy;
    const uint32_t son = gosteri::yuzeye_yaz(w->p, w->g, x, y, metin, renk(s, rgb), s.govde_rengi, ic_x + w->sutun * s.hg);
    kirlet_ic(s, static_cast<int64_t>(w->x) + x, static_cast<int64_t>(w->y) + y, son - x, s.hy);
    return true;
}
bool harf_ic(Sahne& s, uint32_t no, uint32_t sutun, uint32_t satir, uint32_t kod, uint32_t rgb)
{
    Pencere* w = bul(s, no);
    if (!w) return false;
    if (sutun >= w->sutun || satir >= w->satir) return true;
    const uint32_t x = s.kenar + s.ic + sutun * s.hg, y = s.kenar + s.baslik_y + s.ic + satir * s.hy;
    gosteri::yuzeye_harf(w->p, w->g, x, y, kod, renk(s, rgb), s.govde_rengi);
    kirlet_ic(s, static_cast<int64_t>(w->x) + x, static_cast<int64_t>(w->y) + y, s.hg, s.hy);
    return true;
}
Pencere* sahibinki(Sahne& s, uint32_t no, uint64_t sahip)
{
    Pencere* w = bul(s, no);
    return w && sahip && w->sahip == sahip ? w : nullptr;
}
bool ciz_ic(Sahne& s, uint32_t no, uint64_t sahip, uint32_t x, uint32_t y, const uint32_t* rgb, uint32_t n)
{
    Pencere* w = sahibinki(s, no, sahip);
    if (!w) return false;
    const uint32_t ox = s.kenar + s.ic, oy = s.kenar + s.baslik_y + s.ic, gg = w->g - 2 * ox, gv = w->v - oy - ox;
    if (x >= gg || y >= gv || !n) return true;
    if (n > gg - x) n = gg - x;
    uint32_t* hedef = w->p + static_cast<uint64_t>(oy + y) * w->g + ox + x;
    for (uint32_t i = 0; i < n; i++) hedef[i] = renk(s, rgb[i]);
    return true;
}
bool tazele_ic(Sahne& s, uint32_t no, uint64_t sahip, uint32_t x, uint32_t y, uint32_t g, uint32_t v)
{
    Pencere* w = sahibinki(s, no, sahip);
    if (!w) return false;
    const uint32_t ox = s.kenar + s.ic, oy = s.kenar + s.baslik_y + s.ic, gg = w->g - 2 * ox, gv = w->v - oy - ox;
    if (x >= gg || y >= gv) return true;
    kirlet_ic(s, static_cast<int64_t>(w->x) + ox + x, static_cast<int64_t>(w->y) + oy + y, g < gg - x ? g : gg - x, v < gv - y ? v : gv - y);
    return true;
}
uint32_t* sahip_kapat_ic(Sahne& s, uint32_t no, uint64_t sahip) { return sahibinki(s, no, sahip) ? cikar(s, no) : nullptr; }
uint32_t sahibin_ilki(const Sahne& s, uint64_t sahip)
{
    for (uint32_t i = 0; sahip && i < s.adet; i++)
        if (s.pencereler[s.sira[i]].sahip == sahip) return s.pencereler[s.sira[i]].no;
    return 0;
}
bool tus_ilet_ic(Sahne& s, uint32_t karakter, uint32_t tus, uint32_t degistirici)
{
    if (!s.adet) return false;
    Pencere& w = s.pencereler[s.sira[s.adet - 1]];
    if (!w.sahip || w.gizli) return false;
    olay_koy(w, abi::OLAY_TUS, 0, 0, static_cast<int32_t>(karakter), tus, degistirici);
    return true;
}
int32_t olay_al_ic(Sahne& s, uint32_t no, uint64_t sahip, abi::PencereOlayi& o)
{
    Pencere* w = sahibinki(s, no, sahip);
    if (!w) return -1;
    if (!w->olay_adet) return 0;
    o = w->olay[w->olay_bas];
    w->olay_bas = (w->olay_bas + 1) % abi::PENCERE_OLAY_AZAMI;
    w->olay_adet--;
    return 1;
}
uint32_t sahip_sayisi_ic(const Sahne& s, uint64_t sahip)
{
    uint32_t n = 0;
    for (uint32_t i = 0; sahip && i < s.adet; i++) n += s.pencereler[s.sira[i]].sahip == sahip;
    return n;
}
void birlestirici_gorevi(void*)
{
    const bool fareli = fare::var();
    if (fareli) {
        kilit::KilitliBolge bolge(pencere_kilidi);
        sahne.ix = static_cast<int32_t>(sahne.g / 2);
        sahne.iy = static_cast<int32_t>(sahne.v / 2);
        sahne.imlec_acik = true;
        imleci_kirlet(sahne);
    }
    for (;;) {
        const uint64_t sn = zaman::ms() / 1000;
        if (sn != sahne.saat_sn) {
            kilit::KilitliBolge bolge(pencere_kilidi);
            saati_kur(sahne, sn);
        }
        if (fareli) {
            int32_t dx, dy;
            uint8_t basilan;
            fare::birikim(dx, dy);
            const int32_t dz = fare::tekerlek();
            const uint8_t dugme = fare::dugmeler(basilan);
            uint32_t kapanacak, acilacak, buyuyecek;
            {
                kilit::KilitliBolge bolge(pencere_kilidi);
                kapanacak = fare_isle(sahne, dx, dy, dugme & fare::SOL, basilan, dz, klavye::anlik_degistirici());
                acilacak = sahne.ac_istegi;
                buyuyecek = sahne.buyutulecek;
                sahne.ac_istegi = 0;
                sahne.buyutulecek = 0;
            }
            if (kapanacak) kapat(kapanacak);
            if (buyuyecek) buyut(buyuyecek);
            if (acilacak && simge_acici) simge_acici();
        }
        kirlileri_birlestir(sahne, karo_tamponu);
        zaman::bekle_ms(KARE_MS);
    }
}

constexpr uint32_t SISTEM_SUTUN = 26, SISTEM_SATIR = 5, DEGER_ENI = 12;
uint32_t sayi_ekle(char* h, uint32_t n, uint64_t v, uint32_t hane = 1)
{
    char t[20];
    uint32_t i = 0;
    do {
        t[i++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (i < sizeof t && (v || i < hane));
    while (i) h[n++] = t[--i];
    return n;
}
uint32_t metin_ekle(char* h, uint32_t n, const char* s)
{
    while (*s) h[n++] = *s++;
    return n;
}
bool sistem_satiri(uint32_t no, uint32_t r, const char* etiket, const char* deger, uint32_t n)
{
    char t[DEGER_ENI + 1];
    for (uint32_t i = 0; i < DEGER_ENI; i++) t[i] = i + n >= DEGER_ENI ? deger[i + n - DEGER_ENI] : ' ';
    t[DEGER_ENI] = 0;
    return yaz(no, 0, r, etiket, ETIKET_RENGI) && yaz(no, SISTEM_SUTUN - DEGER_ENI, r, t, SAYI_RENGI);
}
void sistem_gorevi(void* arg)
{
    const uint32_t no = static_cast<uint32_t>(reinterpret_cast<uint64_t>(arg));
    uint64_t once_ms = zaman::ms(), once_gecis = gorev::gecis_sayisi();
    for (;;) {
        const uint64_t ms = zaman::ms(), gecis = gorev::gecis_sayisi(), sn = ms / 1000;
        char acik[32], bellek[32], cekirdek[32], hiz[32], adet[32];
        uint32_t a = sayi_ekle(acik, 0, sn / 3600 % 100, 2);
        a = sayi_ekle(acik, metin_ekle(acik, a, ":"), sn / 60 % 60, 2);
        a = sayi_ekle(acik, metin_ekle(acik, a, ":"), sn % 60, 2);
        const uint32_t b = metin_ekle(bellek, sayi_ekle(bellek, 0, pmm::bos_sayfa() * pmm::SAYFA >> 20), " MB");
        const uint32_t c = sayi_ekle(cekirdek, 0, static_cast<uint64_t>(smp::ayakta()));
        const uint32_t h = sayi_ekle(hiz, 0, ms > once_ms ? (gecis - once_gecis) * 1000 / (ms - once_ms) : 0);
        Bilgi liste[AZAMI];
        const uint32_t p = sayi_ekle(adet, metin_ekle(adet, sayi_ekle(adet, 0, listele(liste, AZAMI)), "/"), AZAMI);
        if (!sistem_satiri(no, 0, "açık", acik, a) || !sistem_satiri(no, 1, "boş bellek", bellek, b) || !sistem_satiri(no, 2, "çekirdek", cekirdek, c) ||
            !sistem_satiri(no, 3, "geçiş/s", hiz, h) || !sistem_satiri(no, 4, "pencere", adet, p))
            return;
        once_ms = ms;
        once_gecis = gecis;
        zaman::bekle_ms(1000);
    }
}

constexpr uint32_t SINAMA_DOLGU = 0xDEADBEEF;
uint32_t sinanan = 0;
uint32_t beklenen(const Sahne& s, int32_t x, int32_t y)
{
    const int32_t kat = static_cast<int32_t>(s.kat), cx = x - s.ix, cy = y - s.iy;
    if (s.imlec_acik && cx >= 0 && cy >= 0 && cx < FARE_G * kat && cy < FARE_Y * kat) {
        const char ch = FARE_SEKLI[cy / kat][cx / kat];
        if (ch != ' ') return ch == 'X' ? s.imlec_kenari : s.imlec_ici;
    }
    if (s.cubuk_v && y >= static_cast<int32_t>(s.v - s.cubuk_v)) return s.cubuk[static_cast<uint32_t>(y - static_cast<int32_t>(s.v - s.cubuk_v)) * s.g + static_cast<uint32_t>(x)];
    for (uint32_t i = s.adet; i-- > 0;) {
        const Pencere& w = s.pencereler[s.sira[i]];
        if (w.gizli) continue;
        const int32_t px = x - w.x, py = y - w.y;
        if (px >= 0 && py >= 0 && px < static_cast<int32_t>(w.g) && py < static_cast<int32_t>(w.v)) return w.p[static_cast<uint32_t>(py) * w.g + static_cast<uint32_t>(px)];
    }
    const int32_t sx = x - s.sx, sy = y - s.sy;
    if (s.simge && sx >= 0 && sy >= 0 && sx < static_cast<int32_t>(s.sg) && sy < static_cast<int32_t>(s.sv)) {
        const uint32_t p = s.simge[static_cast<uint32_t>(sy) * s.sg + static_cast<uint32_t>(sx)];
        if (p != SAYDAM) return p;
    }
    return s.masaustu[static_cast<uint32_t>(y) * s.adim + static_cast<uint32_t>(x)];
}
void dogrula(Sahne& s, uint32_t* tampon, const char* ad)
{
    kirlileri_birlestir(s, tampon);
    bool iyi = true;
    for (uint32_t y = 0; y < s.v && iyi; y++)
        for (uint32_t x = 0; x < s.adim && iyi; x++)
            iyi = s.hedef[y * s.adim + x] == (x < s.g ? beklenen(s, static_cast<int32_t>(x), static_cast<int32_t>(y)) : SINAMA_DOLGU);
    for (const auto& satir : s.kirli)
        for (const uint64_t m : satir)
            if (m) iyi = false;
    if (!iyi) {
        seri::yaz("pencere oz sinama: ");
        seri::yaz(ad);
        seri::yaz("\n");
        cokme::panik("pencere oz sinama: ekran beklenenle ayni degil");
    }
    sinanan++;
}
void sina(bool kosul, const char* ad)
{
    if (!kosul) {
        seri::yaz("pencere oz sinama: ");
        seri::yaz(ad);
        seri::yaz("\n");
        cokme::panik("pencere oz sinama: beklenen durum olusmadi");
    }
    sinanan++;
}

}

bool kur(const Kurulum& k)
{
    if (etkin_mi || !k.ekran || !k.masaustu || !k.g || !k.v || !k.kat || k.adim < k.g || k.g > KARO_SUTUN_AZAMI * KARO || k.v > KARO_SATIR_AZAMI * KARO) return false;
    sahne.hedef = k.ekran;
    sahne.masaustu = k.masaustu;
    sahne.g = k.g;
    sahne.v = k.v;
    sahne.adim = k.adim;
    olculeri_kur(sahne, k.hg, k.hy, k.kat > static_cast<uint32_t>(FARE_KAT_AZAMI) ? static_cast<uint32_t>(FARE_KAT_AZAMI) : k.kat, k.rgbx);
    sahne.cerceveli = true;
    const uint32_t cv = k.hy + 4 * sahne.kat;
    sahne.cubuk = cv * 4 < k.v ? static_cast<uint32_t*>(obek::ayir(static_cast<uint64_t>(k.g) * cv * sizeof(uint32_t))) : nullptr;
    if (sahne.cubuk) {
        sahne.cubuk_v = cv;
        cubugu_ciz(sahne);
    }
    simge_olc(sahne);
    sahne.sx = static_cast<int32_t>(k.simge_x);
    sahne.sy = static_cast<int32_t>(k.simge_y);
    if (static_cast<uint64_t>(k.simge_x) + sahne.sg <= k.g && static_cast<uint64_t>(k.simge_y) + sahne.sv + sahne.cubuk_v <= k.v)
        sahne.simge = static_cast<uint32_t*>(obek::ayir(static_cast<uint64_t>(sahne.sg) * sahne.sv * sizeof(uint32_t)));
    if (sahne.simge) simge_ciz(sahne);
    kirlet_ic(sahne, 0, 0, k.g, k.v);
    if (!gorev::olustur("birlestirici", birlestirici_gorevi, nullptr)) {
        obek::birak(sahne.cubuk);
        obek::birak(sahne.simge);
        sahne.cubuk = sahne.simge = nullptr;
        sahne.cubuk_v = 0;
        return false;
    }
    etkin_mi = true;
    seri::yaz("Pencere   : birlestirici acik, ");
    seri::yaz_sayi((k.g + KARO - 1) >> KARO_US);
    seri::yaz("x");
    seri::yaz_sayi((k.v + KARO - 1) >> KARO_US);
    seri::yaz(sahne.cubuk_v ? " karo, gorev cubugu" : " karo");
    seri::yaz(sahne.simge ? ", gezgin simgesi\n" : "\n");
    return true;
}
bool etkin() { return etkin_mi; }
void kirlet(uint32_t x, uint32_t y, uint32_t g, uint32_t v) { kirlet_ic(sahne, x, y, g, v); }
int64_t sahneye_ac(Sahne& sh, Pencere& t, const char* baslik, uint32_t gg, uint32_t gv, uint32_t ozellik, int32_t ic_x, int32_t ic_y)
{
    t.g = gg + 2 * (sh.kenar + sh.ic);
    t.v = gv + sh.baslik_y + 2 * (sh.kenar + sh.ic);
    if (t.g > sh.g || t.v + sh.cubuk_v > sh.v) return abi::HATA_DEGER;
    for (uint32_t i = 0; baslik[i] && i + 1 < BASLIK_AZAMI; i++) t.baslik[i] = baslik[i];
    const uint64_t piksel = static_cast<uint64_t>(t.g) * t.v;
    t.p = static_cast<uint32_t*>(obek::ayir(piksel * sizeof(uint32_t)));
    if (!t.p) return abi::HATA_BELLEK;
    for (uint64_t i = 0; i < piksel; i++) t.p[i] = sh.govde_rengi;
    uint32_t no;
    {
        kilit::KilitliBolge bolge(pencere_kilidi);
        yerlestir(sh, t, ozellik, ic_x, ic_y);
        no = ekle(sh, t);
    }
    if (no) return no;
    obek::birak(t.p);
    return abi::HATA_DOLU;
}
int64_t ac_ortak(Pencere& t, const char* baslik, uint32_t gg, uint32_t gv, uint32_t ozellik, int32_t ic_x, int32_t ic_y)
{
    if (!etkin_mi) return abi::HATA_YOK;
    return sahneye_ac(sahne, t, baslik, gg, gv, ozellik, ic_x, ic_y);
}
bool birak_kapat(uint32_t* p)
{
    if (!p) return false;
    obek::birak(p);
    return true;
}
bool sahneden_kapat(Sahne& sh, uint32_t no)
{
    uint32_t* p;
    {
        kilit::KilitliBolge bolge(pencere_kilidi);
        p = kapat_ic(sh, no);
    }
    return birak_kapat(p);
}
bool sahneden_sahip_kapat(Sahne& sh, uint32_t no, uint64_t sahip)
{
    uint32_t* p;
    {
        kilit::KilitliBolge bolge(pencere_kilidi);
        p = sahip_kapat_ic(sh, no, sahip);
    }
    return birak_kapat(p);
}
void sahneden_sahibinkileri_kapat(Sahne& sh, uint64_t sahip)
{
    for (;;) {
        uint32_t* p;
        {
            kilit::KilitliBolge bolge(pencere_kilidi);
            const uint32_t no = sahibin_ilki(sh, sahip);
            p = no ? cikar(sh, no) : nullptr;
        }
        if (!birak_kapat(p)) return;
    }
}
uint32_t ac(const char* baslik, uint32_t sutun, uint32_t satir, uint32_t ozellik, int32_t ic_x, int32_t ic_y)
{
    if (sutun < 4 || !satir || sutun > 240 || satir > 120) return 0;
    Pencere t;
    t.sutun = sutun;
    t.satir = satir;
    const int64_t no = ac_ortak(t, baslik, sutun * sahne.hg, satir * sahne.hy, ozellik, ic_x, ic_y);
    return no > 0 ? static_cast<uint32_t>(no) : 0;
}
int64_t surec_ac(const char* baslik, uint32_t g, uint32_t v, uint64_t sahip, bool boyutlanir)
{
    if (!sahip || g < 4 * sahne.hg || !v || g > abi::PENCERE_KENAR_AZAMI || v > abi::PENCERE_KENAR_AZAMI) return abi::HATA_DEGER;
    Pencere t;
    t.sahip = sahip;
    t.boyutlanir = boyutlanir;
    return ac_ortak(t, baslik, g, v, 0, 0, 0);
}
bool sahibi_mi(uint32_t no, uint64_t sahip)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return sahibinki(sahne, no, sahip);
}
bool ciz(uint32_t no, uint64_t sahip, uint32_t x, uint32_t y, const uint32_t* rgb, uint32_t n)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return ciz_ic(sahne, no, sahip, x, y, rgb, n);
}
bool tazele(uint32_t no, uint64_t sahip, uint32_t x, uint32_t y, uint32_t g, uint32_t v)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return tazele_ic(sahne, no, sahip, x, y, g, v);
}
bool sahip_kapat(uint32_t no, uint64_t sahip) { return sahneden_sahip_kapat(sahne, no, sahip); }
void sahibinkileri_kapat(uint64_t sahip) { sahneden_sahibinkileri_kapat(sahne, sahip); }
bool tus_ilet(uint32_t karakter, uint32_t tus, uint32_t degistirici)
{
    if (!etkin_mi) return false;
    kilit::KilitliBolge bolge(pencere_kilidi);
    return tus_ilet_ic(sahne, karakter, tus, degistirici);
}
int32_t olay_al(uint32_t no, uint64_t sahip, abi::PencereOlayi& o)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return olay_al_ic(sahne, no, sahip, o);
}
uint32_t sahip_sayisi(uint64_t sahip)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return sahip_sayisi_ic(sahne, sahip);
}
void simge_islevi(void (*islev)()) { simge_acici = islev; }
bool sahibinkini_one_al(uint64_t sahip)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    const uint32_t no = sahibin_ilki(sahne, sahip);
    return no && one_al_ic(sahne, no);
}
uint32_t sistem_ac()
{
    const uint32_t no = ac("sistem", SISTEM_SUTUN, SISTEM_SATIR);
    if (no && !gorev::olustur("sistem", sistem_gorevi, reinterpret_cast<void*>(static_cast<uint64_t>(no)))) {
        kapat(no);
        return 0;
    }
    return no;
}
bool kapat(uint32_t no) { return sahneden_kapat(sahne, no); }
bool tasi(uint32_t no, int32_t x, int32_t y)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return tasi_ic(sahne, no, x, y);
}
bool one_al(uint32_t no)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return one_al_ic(sahne, no);
}
bool kucult(uint32_t no)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return kucult_ic(sahne, no);
}
bool buyut(uint32_t no)
{
    const uint32_t ox = sahne.kenar + sahne.ic, oy = sahne.baslik_y + 2 * (sahne.kenar + sahne.ic);
    uint32_t g, v;
    bool buyuk;
    {
        kilit::KilitliBolge bolge(pencere_kilidi);
        const Pencere* w = bul(sahne, no);
        if (!w || !w->boyutlanir) return false;
        buyuk = w->buyuk;
        g = buyuk ? w->eski_g : static_cast<uint32_t>(kucugu(static_cast<int32_t>(sahne.g), static_cast<int32_t>(abi::PENCERE_KENAR_AZAMI + 2 * ox)));
        v = buyuk ? w->eski_v : static_cast<uint32_t>(kucugu(static_cast<int32_t>(sahne.v - sahne.cubuk_v), static_cast<int32_t>(abi::PENCERE_KENAR_AZAMI + oy)));
    }
    const uint64_t piksel = static_cast<uint64_t>(g) * v;
    auto* p = static_cast<uint32_t*>(obek::ayir(piksel * sizeof(uint32_t)));
    if (!p) return false;
    for (uint64_t i = 0; i < piksel; i++) p[i] = sahne.govde_rengi;
    uint32_t* eski = p;
    {
        kilit::KilitliBolge bolge(pencere_kilidi);
        Pencere* w = bul(sahne, no);
        if (w && w->buyuk == buyuk) {
            pencereyi_kirlet(sahne, *w);
            int64_t x = buyuk ? w->eski_x : 0, y = buyuk ? w->eski_y : 0;
            if (!buyuk) {
                w->eski_x = w->x;
                w->eski_y = w->y;
                w->eski_g = w->g;
                w->eski_v = w->v;
            }
            eski = w->p;
            w->p = p;
            w->g = g;
            w->v = v;
            w->buyuk = !buyuk;
            w->cerceve = 0;
            konumu_sinirla(sahne, *w, x, y);
            w->x = static_cast<int32_t>(x);
            w->y = static_cast<int32_t>(y);
            if (sahne.suruklenen == no) sahne.suruklenen = 0;
            pencereyi_kirlet(sahne, *w);
            one_al_ic(sahne, no);
            if (!w->cerceve) odagi_ciz(sahne);
            if (w->olay_adet == abi::PENCERE_OLAY_AZAMI) {
                w->olay_bas = (w->olay_bas + 1) % abi::PENCERE_OLAY_AZAMI;
                w->olay_adet--;
            }
            olay_koy(*w, abi::OLAY_BOYUT, static_cast<int32_t>(g - 2 * ox), static_cast<int32_t>(v - oy), w->buyuk);
        }
    }
    obek::birak(eski);
    return eski != p;
}
bool yaz(uint32_t no, uint32_t sutun, uint32_t satir, const char* metin, uint32_t rgb)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return yaz_ic(sahne, no, sutun, satir, metin, rgb);
}
bool harf(uint32_t no, uint32_t sutun, uint32_t satir, uint32_t kod, uint32_t rgb)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    return harf_ic(sahne, no, sutun, satir, kod, rgb);
}
uint32_t listele(Bilgi* b, uint32_t azami)
{
    kilit::KilitliBolge bolge(pencere_kilidi);
    uint32_t n = 0;
    for (; n < sahne.adet && n < azami; n++) {
        const Pencere& w = sahne.pencereler[sahne.sira[n]];
        b[n].no = w.no;
        b[n].x = w.x;
        b[n].y = w.y;
        b[n].g = w.g;
        b[n].v = w.v;
        b[n].odakta = n + 1 == sahne.adet && !w.gizli;
        b[n].kalici = w.kalici;
        b[n].gizli = w.gizli;
        b[n].buyuk = w.buyuk;
        b[n].boyutlanir = w.boyutlanir;
        b[n].sahip = w.sahip;
        for (uint32_t i = 0; i < BASLIK_AZAMI; i++) b[n].baslik[i] = w.baslik[i];
    }
    return n;
}
void imlec_yaz()
{
    int32_t x, y;
    bool acik;
    {
        kilit::KilitliBolge bolge(pencere_kilidi);
        x = sahne.ix;
        y = sahne.iy;
        acik = sahne.imlec_acik;
    }
    if (!acik) {
        seri::yaz("imlec: kapali\n");
        return;
    }
    seri::yaz("imlec: ");
    seri::yaz_sayi(static_cast<uint64_t>(x));
    seri::yaz(" ");
    seri::yaz_sayi(static_cast<uint64_t>(y));
    seri::yaz("\n");
}
void oz_sinama()
{
    constexpr uint32_t G = 100, V = 70, ADIM = 104, PG = 60, PV = 40, CV = 16;
    static Sahne s;
    static uint32_t tampon[KARO * KARO];
    const uint32_t ekran_boyu = ADIM * V, govde_boyu = PG * PV;
    auto* bellek = static_cast<uint32_t*>(obek::ayir((2 * ekran_boyu + (AZAMI + 1) * govde_boyu + G * CV) * sizeof(uint32_t)));
    if (!bellek) cokme::panik("pencere oz sinama: bellek ayrilamadi");
    uint32_t* hedef = bellek;
    uint32_t* masaustu = bellek + ekran_boyu;
    uint32_t* govde = masaustu + ekran_boyu;
    for (uint32_t i = 0; i < ekran_boyu; i++) {
        hedef[i] = SINAMA_DOLGU;
        masaustu[i] = 0x00F00000 + i;
    }
    for (uint32_t i = 0; i < (AZAMI + 1) * govde_boyu; i++) govde[i] = 0x01000000 * (i / govde_boyu + 1) + i % govde_boyu;
    olculeri_kur(s, 8, 12, 1, true);
    sina(s.odak_rengi == 0x201496 && renk(s, 0x112233) == 0x332211, "rgbx renk sirasi");
    olculeri_kur(s, 8, 12, 1, false);
    sina(s.odak_rengi == ODAK && renk(s, 0x112233) == 0x112233, "bgrx renk sirasi");
    s.imlec_kenari = 0xEE000001;
    s.imlec_ici = 0xEE000002;
    s.hedef = hedef;
    s.masaustu = masaustu;
    s.g = G;
    s.v = V;
    s.adim = ADIM;
    const auto say = [&](int64_t x, int64_t y, int64_t g, int64_t v) {
        kirlet_ic(s, x, y, g, v);
        return kirlileri_birlestir(s, tampon);
    };
    const auto pencere_koy = [&](uint32_t i, int32_t x, int32_t y, uint32_t g, uint32_t v) {
        Pencere t;
        t.x = x;
        t.y = y;
        t.g = g;
        t.v = v;
        t.p = govde + i * govde_boyu;
        return ekle(s, t);
    };
    const auto ust = [&]() { return s.adet ? s.pencereler[s.sira[s.adet - 1]].no : 0; };
    const auto yeri = [&](uint32_t no, int32_t x, int32_t y) {
        const Pencere* w = bul(s, no);
        return w && w->x == x && w->y == y;
    };
    const auto imleci_gotur = [&](int32_t x, int32_t y) { return fare_isle(s, x - s.ix, y - s.iy, false, false); };
    sina(say(0, 0, G, V) == 12, "tum ekran 12 karo");
    dogrula(s, tampon, "bos masaustu");
    sina(say(0, 0, 0, 0) == 0 && say(40, 40, 0, 5) == 0 && say(40, 40, 5, 0) == 0, "bos dikdortgen");
    sina(say(33, 40, 1, 1) == 1 && say(0, 0, 32, 32) == 1 && say(31, 31, 2, 2) == 4, "karo siniri");
    sina(say(200, 10, 5, 5) == 0 && say(10, 70, 5, 5) == 0 && say(100, 0, 5, 5) == 0 && say(-10, -10, 10, 10) == 0, "ekran disi");
    sina(say(-10, -10, 15, 15) == 1 && say(-5, -5, 1000, 1000) == 12 && say(96, 64, 50, 50) == 1 && say(99, 69, 1, 1) == 1, "ekrana kirpma");
    const uint32_t a = pencere_koy(0, 10, 10, 40, 30), b = pencere_koy(1, 30, 20, 70, 30);
    sina(a == 1 && b == 2 && ust() == b, "pencere numaralari");
    dogrula(s, tampon, "ust uste iki pencere");
    const Pencere& pa = *bul(s, a);
    sina(isabet(s, pa, 9, 10) == DISARI && isabet(s, pa, 10, 9) == DISARI && isabet(s, pa, 50, 10) == DISARI && isabet(s, pa, 10, 40) == DISARI, "pencere disi");
    sina(isabet(s, pa, 10, 10) == BASLIK && isabet(s, pa, 15, 29) == BASLIK && isabet(s, pa, 16, 29) == KUCULT && isabet(s, pa, 31, 29) == KUCULT && isabet(s, pa, 32, 29) == KAPAT && isabet(s, pa, 49, 10) == KAPAT,
         "baslik, kucult ve kapat kutusu");
    sina(isabet(s, pa, 10, 30) == GOVDE && isabet(s, pa, 49, 39) == GOVDE, "govde");
    sina(one_al_ic(s, a) && ust() == a && s.sira[0] != s.sira[1] && !one_al_ic(s, 77), "one alma");
    dogrula(s, tampon, "one alinan pencere");
    sina(one_al_ic(s, a) && say(0, 0, 0, 0) == 0, "ustteki yeniden one alinmaz");
    sina(tasi_ic(s, a, -20, 50) && yeri(a, -20, 50), "kenara tasima");
    dogrula(s, tampon, "kenardan tasan pencere");
    sina(tasi_ic(s, a, 500, -40) && yeri(a, 84, 0), "sag ust sinir");
    dogrula(s, tampon, "sag uste dayanan pencere");
    sina(tasi_ic(s, a, -500, 500) && yeri(a, -24, 50) && !tasi_ic(s, 77, 0, 0), "sol alt sinir");
    dogrula(s, tampon, "sol alta dayanan pencere");
    sina(tasi_ic(s, a, 10, 10) && say(0, 0, 0, 0) == 5, "tasima eski ve yeni yeri kirletir");
    dogrula(s, tampon, "geri tasinan pencere");
    sina(tasi_ic(s, a, 10, 10) && say(0, 0, 0, 0) == 0, "ayni yere tasima kirletmez");
    s.imlec_acik = true;
    s.ix = 95;
    s.iy = 60;
    imleci_kirlet(s);
    dogrula(s, tampon, "kosede kirpilan imlec");
    sina(fare_isle(s, -50, -30, false, false) == 0 && s.ix == 45 && s.iy == 30, "imlec konumu");
    dogrula(s, tampon, "tasinan imlec");
    fare_isle(s, -100000, -100000, false, false);
    sina(s.ix == 0 && s.iy == 0, "imlec sol ust kose");
    dogrula(s, tampon, "sol ust kosedeki imlec");
    fare_isle(s, 100000, 100000, false, false);
    sina(s.ix == static_cast<int32_t>(G) - 1 && s.iy == static_cast<int32_t>(V) - 1, "imlec sag alt kose");
    dogrula(s, tampon, "sag alt kosedeki imlec");
    s.kat = 2;
    imleci_gotur(40, 20);
    dogrula(s, tampon, "iki kat buyuk imlec");
    imleci_gotur(90, 50);
    dogrula(s, tampon, "kenarda kirpilan buyuk imlec");
    imleci_kirlet(s);
    s.kat = 1;
    dogrula(s, tampon, "kuculen imlec");
    imleci_gotur(55, 25);
    sina(fare_isle(s, 0, 0, true, true) == 0 && ust() == b && s.suruklenen == b, "basliga basinca one gelir");
    dogrula(s, tampon, "tiklanan pencere");
    sina(fare_isle(s, 10, 12, true, false) == 0 && yeri(b, 40, 32) && yeri(a, 10, 10), "surukleme");
    dogrula(s, tampon, "suruklenen pencere");
    sina(fare_isle(s, 3, 0, false, false) == 0 && yeri(b, 40, 32) && !s.suruklenen, "birakinca durur");
    sina(fare_isle(s, 5, 5, true, false) == 0 && yeri(b, 40, 32), "basma kenari olmadan suruklenmez");
    dogrula(s, tampon, "birakilan pencere");
    fare_isle(s, 0, 0, false, false);
    imleci_gotur(60, 40);
    sina(fare_isle(s, 0, 0, true, true) == 0 && s.suruklenen == b, "yeniden tutma");
    sina(fare_isle(s, 5 - s.ix, 65 - s.iy, true, true) == 0 && !s.suruklenen && yeri(b, 40, 32), "yeni basma eski suruklemeyi keser");
    fare_isle(s, 0, 0, false, false);
    one_al_ic(s, a);
    imleci_gotur(45, 35);
    sina(fare_isle(s, 0, 0, true, true) == 0 && ust() == a && !s.suruklenen, "ust uste gelen yerde ustteki secilir");
    sina(fare_isle(s, 7, 0, true, false) == 0 && yeri(a, 10, 10) && yeri(b, 40, 32), "govdeden suruklenmez");
    fare_isle(s, 0, 0, false, false);
    imleci_gotur(80, 60);
    sina(fare_isle(s, 0, 0, false, true) == 0 && ust() == b && !s.suruklenen, "govdeye tiklayinca one gelir");
    dogrula(s, tampon, "govdesinden one alinan pencere");
    imleci_gotur(5, 65);
    sina(fare_isle(s, 0, 0, true, true) == 0 && ust() == b && !s.suruklenen, "masaustune tiklama");
    fare_isle(s, 0, 0, false, false);
    imleci_gotur(75, 40);
    sina(fare_isle(s, 0, 0, true, true) == 0 && s.suruklenen == b, "kucult kutusunun solu basliktir");
    fare_isle(s, 0, 0, false, false);
    imleci_gotur(76, 51);
    sina(fare_isle(s, 0, 0, false, true) == 0 && bul(s, b)->gizli && one_al_ic(s, b) && !bul(s, b)->gizli, "kucult kutusu");
    imleci_gotur(92, 51);
    sina(fare_isle(s, 0, 0, false, true) == b && s.adet == 2, "kapat kutusu");
    imleci_gotur(92, 52);
    sina(fare_isle(s, 0, 0, false, true) == 0, "kapat kutusunun alti govdedir");
    imleci_gotur(60, 40);
    fare_isle(s, 0, 0, true, true);
    sina(s.suruklenen == b && cikar(s, b) == govde + govde_boyu && !s.suruklenen && s.adet == 1 && ust() == a && !cikar(s, b) && !cikar(s, 0), "pencere cikarma");
    fare_isle(s, 0, 0, false, false);
    dogrula(s, tampon, "kapanan pencere");
    for (uint32_t i = 2; i <= AZAMI; i++) sina(pencere_koy(i, static_cast<int32_t>(i) * 9, static_cast<int32_t>(i) * 5, 30, 24) == i + 1, "pencere ekleme");
    sina(s.adet == AZAMI && pencere_koy(AZAMI, 0, 0, 30, 24) == 0 && s.adet == AZAMI, "sekizden fazla pencere acilmaz");
    dogrula(s, tampon, "sekiz pencere");
    sina(cikar(s, 4) == govde + 3 * govde_boyu && ust() == AZAMI + 1 && s.pencereler[s.sira[2]].no == 5 && s.pencereler[s.sira[s.adet - 2]].no == AZAMI, "aradan cikan pencere sirayi bozmaz");
    sina(pencere_koy(3, 50, 40, 30, 24) == AZAMI + 2 && ust() == AZAMI + 2, "bosalan yuva yeniden kullanilir");
    dogrula(s, tampon, "yeniden dolan yuva");
    while (s.adet) cikar(s, ust());
    dogrula(s, tampon, "bosalan ekran");
    const uint32_t e = pencere_koy(2, 500, 500, 30, 24);
    sina(yeri(e, 84, 50) && cikar(s, e), "acilan pencere ekrana sinirlanir");
    dogrula(s, tampon, "sinirlanip kapanan pencere");
    s.cerceveli = true;
    const uint32_t c = pencere_koy(0, 0, 0, PG, PV), d = pencere_koy(1, 30, 20, PG, PV);
    const auto kose = [&](uint32_t no) { return bul(s, no)->p[0]; };
    sina(kose(c) == s.sonuk_rengi && kose(d) == s.odak_rengi, "odak cercevesi");
    sina(bul(s, d)->p[(s.kenar + s.baslik_y) * PG + s.kenar] == 0x02000000 + (s.kenar + s.baslik_y) * PG + s.kenar, "cerceve govdeye tasmaz");
    dogrula(s, tampon, "cerceveli pencereler");
    Pencere* pd = bul(s, d);
    pd->sutun = 5;
    pd->satir = 1;
    sina(yaz_ic(s, d, 0, 0, "abcdefgh", 0xFFFFFF) && pd->p[24 * PG + 6] != 0x02000000 + 24 * PG + 6 && pd->p[24 * PG + 46] == 0x02000000 + 24 * PG + 46, "pencereye yazi sutun sinirinda kesilir");
    dogrula(s, tampon, "pencereye yazilan yazi");
    sina(yaz_ic(s, d, 0, 1, "x", 0xFFFFFF) && yaz_ic(s, d, 5, 0, "x", 0xFFFFFF) && pd->p[36 * PG + 6] == 0x02000000 + 36 * PG + 6 && !yaz_ic(s, 77, 0, 0, "x", 0xFFFFFF) && say(0, 0, 0, 0) == 0,
         "pencere disina yazilmaz");
    pd->sutun = 6;
    sina(harf_ic(s, d, 5, 0, 'a', 0xFFFFFF) && pd->p[24 * PG + 46] != 0x02000000 + 24 * PG + 46 && pd->p[24 * PG + 54] == 0x02000000 + 24 * PG + 54, "pencereye tek harf");
    dogrula(s, tampon, "tek harf yazilan pencere");
    sina(harf_ic(s, d, 6, 0, 'a', 0xFFFFFF) && harf_ic(s, d, 0, 1, 'a', 0xFFFFFF) && pd->p[24 * PG + 54] == 0x02000000 + 24 * PG + 54 && pd->p[36 * PG + 6] == 0x02000000 + 36 * PG + 6 && !harf_ic(s, 77, 0, 0, 'a', 0xFFFFFF) && say(0, 0, 0, 0) == 0,
         "tek harf pencere disina yazilmaz");
    one_al_ic(s, c);
    sina(kose(c) == s.odak_rengi && kose(d) == s.sonuk_rengi, "odak degisince cerceve");
    dogrula(s, tampon, "odagi degisen pencereler");
    cikar(s, c);
    sina(kose(d) == s.odak_rengi, "kapaninca odak alttakine gecer");
    dogrula(s, tampon, "odagi devralan pencere");
    Pencere taslak;
    taslak.g = 40;
    taslak.v = 30;
    yerlestir(s, taslak, YERLI, 50, 60);
    sina(taslak.x == 44 && taslak.y == 36 && !taslak.kalici, "yerli pencerenin icerigi istenen yere gelir");
    yerlestir(s, taslak, KALICI, 50, 60);
    sina(taslak.x == 30 + static_cast<int32_t>(s.sonraki_no % AZAMI) * 24 && taslak.y == 20 + static_cast<int32_t>(s.sonraki_no % AZAMI) * 24 && taslak.kalici, "yersiz pencere ortadan kayarak acilir");
    pd->kalici = true;
    pd->cerceve = 0;
    odagi_ciz(s);
    sina(isabet(s, *pd, pd->x + static_cast<int32_t>(PG) - 1, pd->y) == KUCULT && isabet(s, *pd, pd->x + static_cast<int32_t>(PG) - 18, pd->y + 19) == KUCULT &&
             isabet(s, *pd, pd->x + static_cast<int32_t>(PG) - 19, pd->y + 19) == BASLIK, "kalici pencerede kapat yok, kucult en sagdadir");
    imleci_gotur(pd->x + static_cast<int32_t>(PG) - 19, pd->y + 5);
    sina(fare_isle(s, 0, 0, true, true) == 0 && s.suruklenen == d, "kalici pencere basliktan suruklenir");
    fare_isle(s, 0, 0, false, false);
    sina(!kapat_ic(s, d) && s.adet == 1 && !kapat_ic(s, 77), "kalici pencere kapanmaz");
    pd->kalici = false;
    sina(kapat_ic(s, d) == govde + govde_boyu && s.adet == 0, "kalici olmayan kapanir");
    dogrula(s, tampon, "kapanan son pencere");
    uint32_t* cubuk = govde + (AZAMI + 1) * govde_boyu;
    const auto cp = [&](uint32_t x, uint32_t y) { return cubuk[y * G + x]; };
    const auto tikla = [&](int32_t x, int32_t y) {
        imleci_gotur(x, y);
        const uint32_t k = fare_isle(s, 0, 0, true, true);
        fare_isle(s, 0, 0, false, false);
        return k == 0 && !s.suruklenen;
    };
    s.dugme_sutun = 1;
    s.saat_sutun = 2;
    s.cubuk = cubuk;
    s.cubuk_v = CV;
    cubugu_ciz(s);
    sina(cp(0, 0) == s.cubuk_rengi && cp(5, 1) == s.cubuk_rengi && cp(G - 1, CV - 1) == s.cubuk_rengi, "bos gorev cubugu");
    dogrula(s, tampon, "gorev cubugu katmani");
    const uint32_t f = pencere_koy(2, 10, 500, 30, 24), g2 = pencere_koy(3, 50, 10, 30, 24), h = pencere_koy(4, 0, 0, 30, 24);
    sina(yeri(f, 10, 34) && tasi_ic(s, g2, 50, 40) && yeri(g2, 50, 34) && ust() == h, "pencere basligi cubugun altina girmez");
    sina(cp(5, 1) == s.sonuk_rengi && cp(19, 1) == s.sonuk_rengi && cp(20, 1) == s.cubuk_rengi && cp(25, 1) == s.sonuk_rengi && cp(45, 1) == s.odak_rengi && cp(2, 1) == s.cubuk_rengi &&
             cp(5, 0) == s.cubuk_rengi && cp(5, CV - 1) == s.cubuk_rengi,
         "dugmeler numara sirasiyla dizilir, odak vurgulanir");
    dogrula(s, tampon, "dugmeli gorev cubugu");
    const uint32_t m = pencere_koy(5, 20, 20, 30, 24);
    sina(cp(65, 1) == s.cubuk_rengi && cp(45, 1) == s.sonuk_rengi && ust() == m, "sigmayan dugme cizilmez");
    dogrula(s, tampon, "sigmayan dugme");
    sina(tikla(25, 60) && ust() == g2 && cp(25, 1) == s.odak_rengi && cp(45, 1) == s.sonuk_rengi, "dugmeye tiklayinca pencere one gelir");
    dogrula(s, tampon, "dugmeyle one gelen pencere");
    one_al_ic(s, m);
    sina(tikla(21, 56) && ust() == m, "dugme araligi bostur, alttaki pencereye gecmez");
    sina(tikla(21, 54) && ust() == m && tikla(21, 53) && bul(s, f)->gizli && one_al_ic(s, f) && ust() == f, "cubugun ilk satiri cubuktur, ustu pencerenin kucult kutusu");
    sina(tikla(2, 60) && ust() == f && tikla(70, 60) && ust() == f, "kenar ve sigmayan dugme bostur");
    imleci_gotur(90, 60);
    dogrula(s, tampon, "cubuk ustundeki imlec");
    s.saat_sutun = 5;
    saati_kur(s, 3725);
    sina(s.saat[0] == '0' && s.saat[1] == '1' && s.saat[2] == ':' && s.saat[3] == '0' && s.saat[4] == '2' && s.saat[5] == ':' && s.saat[6] == '0' && s.saat[7] == '5' && s.saat_sn == 3725 && say(0, 0, 0, 0) == 4,
         "saat yalniz kendi yerini kirletir");
    saati_kur(s, 360059);
    sina(s.saat[0] == '0' && s.saat[1] == '0' && s.saat[3] == '0' && s.saat[4] == '0' && s.saat[6] == '5' && s.saat[7] == '9', "saat yuz saatte doner");
    dogrula(s, tampon, "saatli cubuk");
    s.saat_sutun = 2;
    cikar(s, f);
    sina(cp(5, 1) == s.sonuk_rengi && cp(45, 1) == s.odak_rengi && cp(65, 1) == s.cubuk_rengi && ust() == m, "kapanan pencerenin dugmesi kalkar");
    dogrula(s, tampon, "dugmesi kalkan cubuk");
    while (s.adet) cikar(s, ust());
    sina(cp(5, 1) == s.cubuk_rengi && cp(45, 1) == s.cubuk_rengi, "dugmesiz cubuk");
    dogrula(s, tampon, "bosalan cubuk");
    const uint32_t ka = pencere_koy(0, 4, 2, 30, 24), kb = pencere_koy(1, 40, 6, 30, 24);
    bul(s, kb)->sahip = 3;
    sina(isabet(s, *bul(s, kb), 40, 6) == KUCULT && isabet(s, *bul(s, kb), 52, 6) == KAPAT && tikla(45, 8) && bul(s, kb)->gizli && ust() == ka && s.pencereler[s.sira[0]].no == kb,
         "kucult kutusu pencereyi gizler, sirada alta indirir");
    sina(cp(25, 1) == s.sonuk_rengi && cp(26, 2) == s.cubuk_rengi && cp(5, 1) == s.odak_rengi, "gizli pencerenin dugmesi icten bos");
    dogrula(s, tampon, "gizlenen pencere");
    sina(tikla(50, 27) && ust() == ka && bul(s, kb)->gizli && bul(s, kb)->olay_adet == 0, "gizli pencereye tiklanmaz, olay gitmez");
    sina(tikla(5, 60) && bul(s, ka)->gizli && bul(s, kb)->gizli, "ondeki pencerenin dugmesi onu gizler");
    sina(!tus_ilet_ic(s, 'a', 0x1E, 0) && bul(s, kb)->olay_adet == 0, "hepsi gizliyken tus kabuga kalir");
    dogrula(s, tampon, "hepsi gizli");
    sina(tikla(25, 60) && !bul(s, kb)->gizli && ust() == kb && bul(s, ka)->gizli && cp(26, 2) == s.odak_rengi, "gizli dugmeye tik pencereyi geri getirir");
    dogrula(s, tampon, "geri gelen pencere");
    sina(one_al_ic(s, ka) && !bul(s, ka)->gizli && ust() == ka && kucult_ic(s, kb) && kucult_ic(s, kb) && !kucult_ic(s, 77) && ust() == ka, "one alma gizliyi gosterir, kucultme tekrarlanabilir");
    dogrula(s, tampon, "elle gizlenip gosterilen");
    bul(s, ka)->boyutlanir = true;
    bul(s, ka)->cerceve = 0;
    odagi_ciz(s);
    const Pencere& pk = *bul(s, ka);
    sina(isabet(s, pk, 31, 2) == KAPAT && isabet(s, pk, 16, 2) == KAPAT && isabet(s, pk, 15, 2) == BUYUT && isabet(s, pk, 4, 2) == BUYUT && !s.buyutulecek, "boyutlanirda buyut kapatin solunda, sigmayan kucult cizilmez");
    sina(tikla(10, 5) && s.buyutulecek == ka && !pk.gizli && !s.suruklenen, "buyut kutusu buyutme ister, suruklemez");
    s.buyutulecek = 0;
    dogrula(s, tampon, "buyut kutulu pencere");
    while (s.adet) cikar(s, ust());
    const uint32_t sa = pencere_koy(0, 4, 2, PG, PV), sb = pencere_koy(1, 36, 6, PG, PV), sc = pencere_koy(2, 20, 10, 30, 24);
    bul(s, sa)->sahip = 7;
    bul(s, sb)->sahip = 9;
    const uint32_t ox = s.kenar + s.ic, oy = s.kenar + s.baslik_y + s.ic, gg = PG - 2 * ox, gv = PV - oy - ox;
    const uint32_t boya[3] = {0x102030, 0x405060, 0xFF708090};
    const auto gp = [&](uint32_t no, uint32_t x, uint32_t y) { return bul(s, no)->p[(oy + y) * PG + ox + x]; };
    const uint32_t ilk = gp(sa, 0, 0), ikinci = gp(sa, 1, 0);
    kirlileri_birlestir(s, tampon);
    sina(!ciz_ic(s, sa, 9, 0, 0, boya, 1) && !ciz_ic(s, sa, 0, 0, 0, boya, 1) && !ciz_ic(s, sc, 0, 0, 0, boya, 1) && !ciz_ic(s, 99, 7, 0, 0, boya, 1) && gp(sa, 0, 0) == ilk,
         "baskasinin penceresine cizilmez");
    const uint32_t sag = gp(sa, gg, 1), alt = gp(sa, 0, gv);
    sina(ciz_ic(s, sa, 7, gg - 2, 1, boya, 3) && gp(sa, gg - 2, 1) == renk(s, 0x102030) && gp(sa, gg - 1, 1) == renk(s, 0x405060) && gp(sa, gg, 1) == sag, "cizim govdenin sagina tasmaz");
    sina(ciz_ic(s, sa, 7, 0, gv, boya, 1) && gp(sa, 0, gv) == alt && ciz_ic(s, sa, 7, gg, 0, boya, 1) && ciz_ic(s, sa, 7, 1, 0, boya, 0) && gp(sa, 1, 0) == ikinci,
         "govde disi ve bos cizim");
    sina(ciz_ic(s, sa, 7, 0, gv - 1, boya + 2, 1) && gp(sa, 0, gv - 1) == renk(s, 0x708090), "ust bayt yok sayilir");
    const auto temiz = [&] {
        for (const auto& satir : s.kirli)
            for (const uint64_t m : satir)
                if (m) return false;
        return true;
    };
    const auto kirli_mi = [&](int32_t x, int32_t y) { return (s.kirli[y >> KARO_US][(x >> KARO_US) / 64] >> ((x >> KARO_US) % 64)) & 1; };
    const int32_t px = bul(s, sa)->x + static_cast<int32_t>(ox), py = bul(s, sa)->y + static_cast<int32_t>(oy);
    sina(temiz(), "cizim tazelenene dek ekrana sizmaz");
    sina(!tazele_ic(s, sa, 9, 0, 0, gg, gv) && !tazele_ic(s, 99, 7, 0, 0, gg, gv) && tazele_ic(s, sa, 7, gg, 0, 5, 5) && tazele_ic(s, sa, 7, 0, gv, 5, 5) &&
             tazele_ic(s, sa, 7, gg + 3, 0, 5, 5) && tazele_ic(s, sa, 7, 0, gv + 3, 5, 5) && temiz(),
         "baskasinin ya da govde disi tazeleme kirletmez");
    sina(tazele_ic(s, sa, 7, gg - 2, gv - 1, 99, 99) && kirli_mi(px + static_cast<int32_t>(gg) - 1, py + static_cast<int32_t>(gv) - 1) &&
             !kirli_mi(px + static_cast<int32_t>(gg) - 1 + static_cast<int32_t>(KARO), py + static_cast<int32_t>(gv) - 1) &&
             !kirli_mi(px + static_cast<int32_t>(gg) - 1, py + static_cast<int32_t>(gv) - 1 + static_cast<int32_t>(KARO)),
         "tazeleme govdeye kirpilir");
    sina(tazele_ic(s, sa, 7, 0, 0, gg, gv) && kirli_mi(px, py), "tazeleme govdeyi kirletir");
    dogrula(s, tampon, "surec cizimi");
    sina(sahip_sayisi_ic(s, 7) == 1 && sahip_sayisi_ic(s, 0) == 0 && sahibin_ilki(s, 0) == 0 && sahibin_ilki(s, 9) == sb, "sahip sayimi");
    sina(!sahip_kapat_ic(s, sa, 9) && !sahip_kapat_ic(s, sc, 0) && bul(s, sa) && bul(s, sc), "baskasinin penceresi kapatilmaz");
    sina(sahip_kapat_ic(s, sb, 9) && !bul(s, sb) && !sahibin_ilki(s, 9) && bul(s, sa), "sahibi penceresini kapatir");
    dogrula(s, tampon, "sahibince kapanan pencere");
    abi::PencereOlayi o{};
    const auto olay = [&](uint32_t no, uint32_t tur, int32_t x, int32_t y, int32_t deger) {
        return olay_al_ic(s, no, 7, o) == 1 && o.tur == tur && o.x == x && o.y == y && o.deger == deger;
    };
    const auto bos = [&](uint32_t no) { return olay_al_ic(s, no, 7, o) == 0; };
    sina(tasi_ic(s, sc, 66, 10) && yeri(sc, 66, 10) && bos(sa), "olaysiz pencere");
    imleci_gotur(12, 28);
    sina(fare_isle(s, 0, 0, true, fare::SOL) == 0 && ust() == sa && olay(sa, abi::OLAY_TIK, 2, 2, fare::SOL) && o.degistirici == 0 && bos(sa), "govde tiklamasi surece olay olur");
    sina(fare_isle(s, 0, 0, true, fare::SOL, 0, klavye::CTRL | klavye::SHIFT) == 0 && olay(sa, abi::OLAY_TIK, 2, 2, fare::SOL) && o.degistirici == (klavye::CTRL | klavye::SHIFT) && bos(sa), "tiklama basili degistiricileri tasir");
    fare_isle(s, 0, 0, false, false);
    imleci_gotur(12, 5);
    fare_isle(s, 0, 0, true, fare::SOL);
    fare_isle(s, 0, 0, false, false);
    constexpr int32_t kenarlar[3][2] = {{6, 28}, {58, 35}, {57, 36}};
    for (const auto& n : kenarlar) {
        imleci_gotur(n[0], n[1]);
        fare_isle(s, 0, 0, true, fare::SOL);
        fare_isle(s, 0, 0, false, false);
    }
    imleci_gotur(57, 35);
    fare_isle(s, 0, 0, true, fare::SOL);
    fare_isle(s, 0, 0, false, false);
    sina(olay(sa, abi::OLAY_TIK, 47, 9, fare::SOL) && bos(sa), "baslik ve ic bosluk olay degildir, icerik kosesi olaydir");
    one_al_ic(s, sc);
    imleci_gotur(12, 28);
    sina(fare_isle(s, 0, 0, false, fare::SAG) == 0 && ust() == sc && olay(sa, abi::OLAY_TIK, 2, 2, fare::SAG), "sag tik one almaz, olay olur");
    bul(s, sa)->sahip = 0;
    imleci_gotur(12, 28);
    fare_isle(s, 0, 0, false, fare::SAG);
    imleci_gotur(14, 30);
    fare_isle(s, 0, 0, false, 0, 1);
    const bool sahipsiz_bos = bul(s, sa)->olay_adet == 0;
    bul(s, sa)->sahip = 7;
    sina(sahipsiz_bos && ust() == sc && bos(sa), "sahipsiz pencereye olay yazilmaz");
    imleci_gotur(14, 30);
    fare_isle(s, 0, 0, false, 0, -2);
    imleci_gotur(14, 5);
    fare_isle(s, 0, 0, false, 0, 3);
    imleci_gotur(14, 60);
    fare_isle(s, 0, 0, false, 0, 3);
    imleci_gotur(14, 31);
    sina(fare_isle(s, 0, 0, false, 0, 1) == 0 && ust() == sc && olay(sa, abi::OLAY_TEKERLEK, 4, 4, -2) && olay(sa, abi::OLAY_TEKERLEK, 4, 5, 1) && bos(sa), "tekerlek yalniz icerikte olay olur");
    sina(!tus_ilet_ic(s, 'a', 0x1E, 0) && bul(s, sc)->olay_adet == 0 && bos(sa), "tus sahipsiz ondeki pencereye gitmez");
    one_al_ic(s, sa);
    sina(tus_ilet_ic(s, 'a', 0x1E, 1) && olay_al_ic(s, sa, 7, o) == 1 && o.tur == abi::OLAY_TUS && o.deger == 'a' && o.tus == 0x1E && o.degistirici == 1 && bos(sa), "tus ondeki surece gider");
    for (uint32_t i = 0; i <= abi::PENCERE_OLAY_AZAMI; i++) tus_ilet_ic(s, i, 0, 0);
    bool sirali = bul(s, sa)->olay_adet == abi::PENCERE_OLAY_AZAMI;
    for (uint32_t i = 0; i < 3; i++) sirali = sirali && olay(sa, abi::OLAY_TUS, 0, 0, static_cast<int32_t>(i));
    for (uint32_t i = 0; i < 4; i++) tus_ilet_ic(s, 100 + i, 0, 0);
    for (uint32_t i = 3; i < abi::PENCERE_OLAY_AZAMI; i++) sirali = sirali && olay(sa, abi::OLAY_TUS, 0, 0, static_cast<int32_t>(i));
    for (uint32_t i = 0; i < 3; i++) sirali = sirali && olay(sa, abi::OLAY_TUS, 0, 0, static_cast<int32_t>(100 + i));
    sina(sirali && bos(sa), "dolu kuyruk yeniyi atar, sira halkada korunur");
    sina(olay_al_ic(s, sa, 9, o) == -1 && olay_al_ic(s, 99, 7, o) == -1 && olay_al_ic(s, sc, 0, o) == -1, "baskasinin olayi okunmaz");
    tus_ilet_ic(s, 'z', 0, 0);
    cikar(s, sa);
    const uint32_t sd = pencere_koy(0, 4, 2, PG, PV);
    bul(s, sd)->sahip = 7;
    sina(bos(sd), "kapanan pencerenin olaylari yeni pencereye kalmaz");
    while (s.adet) cikar(s, ust());
    sina(!tus_ilet_ic(s, 'a', 0x1E, 0), "pencere yokken tus kabuga kalir");
    simge_olc(s);
    sina(s.sg == 56 && s.sv == 48, "simge olculeri");
    auto* simge = static_cast<uint32_t*>(obek::ayir(static_cast<uint64_t>(s.sg) * s.sv * sizeof(uint32_t)));
    if (!simge) cokme::panik("pencere oz sinama: simge ayrilamadi");
    s.simge = simge;
    s.sx = 2;
    s.sy = 4;
    simge_ciz(s);
    const auto sp = [&](uint32_t x, uint32_t y) { return simge[y * s.sg + x]; };
    sina(sp(0, 0) == SAYDAM && sp(12, 4) == SAYDAM && sp(14, 4) == s.simge_kenari && sp(25, 4) == s.simge_kenari && sp(26, 4) == SAYDAM && sp(12, 8) == s.simge_kenari && sp(14, 10) == s.simge_ici &&
             sp(43, 27) == s.simge_kenari && sp(44, 8) == SAYDAM && sp(12, 28) == SAYDAM && sp(55, 47) == SAYDAM,
         "simge sekli");
    dogrula(s, tampon, "saydam simge");
    sina(tikla(30, 20) && s.simge_secili && !s.ac_istegi && sp(0, 0) == s.sonuk_rengi && sp(55, 47) == s.sonuk_rengi && sp(14, 10) == s.simge_ici, "ilk tik simgeyi secer");
    dogrula(s, tampon, "secili simge");
    sina(tikla(57, 51) && s.simge_secili && s.ac_istegi == 1 && tikla(2, 4) && s.ac_istegi == 2, "secili simgeye tik acar");
    sina(tikla(58, 20) && !s.simge_secili && s.ac_istegi == 2 && sp(0, 0) == SAYDAM, "bos masaustu secimi kaldirir");
    dogrula(s, tampon, "secimi kalkan simge");
    sina(tikla(1, 20) && tikla(30, 3) && tikla(30, 52) && !s.simge_secili && s.ac_istegi == 2, "simge sinirlari");
    imleci_gotur(2, 4);
    kirlileri_birlestir(s, tampon);
    sina(fare_isle(s, 0, 0, true, fare::SOL) == 0 && s.simge_secili && fare_isle(s, 0, 0, false, false) == 0, "kosedeki tik secer");
    dogrula(s, tampon, "secimle yeniden cizilen simge");
    sina(tikla(58, 20) && !s.simge_secili, "secim yeniden kalkar");
    imleci_gotur(30, 20);
    sina(fare_isle(s, 0, 0, false, fare::SAG) == 0 && !s.simge_secili && fare_isle(s, 0, 0, false, fare::ORTA) == 0 && !s.simge_secili, "sag ve orta tik secmez");
    s.ac_istegi = 0;
    const uint32_t sw = pencere_koy(0, 20, 10, 30, 24);
    dogrula(s, tampon, "simgenin ustundeki pencere");
    sina(tikla(30, 31) && !s.simge_secili && ust() == sw && tikla(10, 20) && s.simge_secili && tikla(30, 31) && !s.simge_secili && !s.ac_istegi, "pencerenin altindaki simgeye tiklanmaz");
    sina(tikla(10, 20) && tikla(10, 20) && s.ac_istegi == 1 && s.simge_secili, "pencerenin yanindan acilir");
    one_al_ic(s, sw);
    sina(tikla(25, 60) && !s.simge_secili && s.ac_istegi == 1, "gorev cubugu secimi kaldirir");
    cikar(s, sw);
    dogrula(s, tampon, "penceresi kapanan simge");
    bul(s, pencere_koy(1, 60, 30, 30, 24))->sahip = 5;
    const uint32_t sz = pencere_koy(2, 60, 30, 30, 24);
    sina(ust() == sz && sahibin_ilki(s, 5) != sz && one_al_ic(s, sahibin_ilki(s, 5)) && ust() != sz, "sahibinin penceresi one gelir");
    while (s.adet) cikar(s, ust());
    s.cubuk_v = 0;
    kirlet_ic(s, 0, 0, G, V);
    const uint32_t oa = pencere_koy(0, 0, 0, 96, 70), ob = pencere_koy(3, 34, 34, 28, 28);
    dogrula(s, tampon, "ayri iki pencere");
    sina(yeri(oa, 0, 0) && yeri(ob, 34, 34) && cikar(s, ob) && ust() == oa && bul(s, oa)->cerceve == 2, "ustteki kapaninca odak alttakine gecer");
    dogrula(s, tampon, "odak cerceveyi tazeler");
    cikar(s, oa);
    const uint64_t sayfa_bas = obek::eslenen_sayfa();
    Pencere ta, tb, tc, td, te;
    tb.sahip = tc.sahip = te.sahip = 7;
    const int64_t na = sahneye_ac(s, ta, "a", 40, 16, 0, 0, 0), nb = sahneye_ac(s, tb, "b", 40, 16, 0, 0, 0);
    const int64_t nc = sahneye_ac(s, tc, "c", 40, 16, 0, 0, 0), nd = sahneye_ac(s, td, "d", 40, 16, KALICI, 0, 0);
    const int64_t ne = sahneye_ac(s, te, "e", 40, 16, 0, 0, 0);
    sina(na > 0 && nb > 0 && nc > 0 && nd > 0 && ne > 0 && s.adet == 5 && obek::eslenen_sayfa() > sayfa_bas, "gercek acilis tamponu obekten alir");
    const auto no_ = [](int64_t n) { return static_cast<uint32_t>(n); };
    int64_t dolgu[AZAMI - 5];
    for (int64_t& d : dolgu) {
        Pencere t;
        d = sahneye_ac(s, t, "f", 40, 16, 0, 0, 0);
    }
    Pencere tz;
    sina(dolgu[AZAMI - 6] > 0 && s.adet == AZAMI && sahneye_ac(s, tz, "z", 40, 16, 0, 0, 0) == abi::HATA_DOLU, "dolu sahneye pencere acilmaz");
    for (const int64_t d : dolgu) obek::birak(cikar(s, no_(d)));
    sina(!sahneden_kapat(s, no_(nd)) && sahneden_kapat(s, no_(na)) && !sahneden_kapat(s, no_(na)) && s.adet == 4, "kapat: kalici kalir, kapanan bir daha kapanmaz");
    sina(!sahneden_sahip_kapat(s, no_(nb), 8) && sahneden_sahip_kapat(s, no_(nb), 7) && s.adet == 3, "baskasinin penceresi kapatilamaz");
    sahneden_sahibinkileri_kapat(s, 7);
    sina(s.adet == 1 && !bul(s, no_(nc)) && !bul(s, no_(ne)) && bul(s, no_(nd)), "sahibinin kalan pencereleri kapanir");
    obek::birak(cikar(s, no_(nd)));
    sina(obek::eslenen_sayfa() == sayfa_bas, "kapanan pencerelerin tamponu obege doner");
    obek::birak(simge);
    s.simge = nullptr;
    obek::birak(bellek);
    seri::yaz("pencere oz sinama: ");
    seri::yaz_sayi(sinanan);
    seri::yaz(" durum dogru (karo, katman, kirpma, imlec, surukleme, kapatma, cerceve, gorev cubugu, simge).\n");
}

}
