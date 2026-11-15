#pragma once
#include <stdint.h>

namespace http {

constexpr uint32_t BASLIK_AZAMI = 4096;
constexpr uint32_t GOVDE_AZAMI = 1024;
constexpr uint32_t YOL_AZAMI = 192;
constexpr uint32_t ALAN_AZAMI = 32;
constexpr uint32_t DEGER_AZAMI = 96;
constexpr uint32_t CEREZ_AZAMI = 65;
constexpr char CEREZ_ADI[] = "__Host-ab";

enum Yontem : uint8_t { YONTEM_GET = 1, YONTEM_POST = 2 };

struct Istek {
    uint8_t yontem;
    bool surum10, koken_var;
    char yol[YOL_AZAMI];
    char makine[DEGER_AZAMI];
    char koken[DEGER_AZAMI];
    char cerez[CEREZ_AZAMI];
    uint32_t baslik_boy, govde_boy;
};

namespace http_ic {

inline bool simge(char c)
{
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    for (const char* p = "!#$%&'*+-.^_`|~"; *p; p++)
        if (*p == c) return true;
    return false;
}

inline char kucuk(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

inline bool ad_mi(const char* p, uint32_t n, const char* ad)
{
    uint32_t i = 0;
    for (; i < n && ad[i]; i++)
        if (kucuk(p[i]) != ad[i]) return false;
    return i == n && !ad[i];
}

inline bool ayni(const char* p, uint32_t n, const char* s)
{
    uint32_t i = 0;
    for (; i < n && s[i]; i++)
        if (p[i] != s[i]) return false;
    return i == n && !s[i];
}

inline bool kopyala(char* h, uint32_t azami, const char* p, uint32_t n)
{
    if (n >= azami) return false;
    for (uint32_t i = 0; i < n; i++) h[i] = p[i];
    h[n] = 0;
    return true;
}

inline void cerez_coz(Istek& r, const char* p, uint32_t n)
{
    uint32_t i = 0, adet = 0;
    while (i < n) {
        while (i < n && (p[i] == ' ' || p[i] == ';')) i++;
        const uint32_t b = i;
        while (i < n && p[i] != ';') i++;
        uint32_t k = 0;
        while (CEREZ_ADI[k] && b + k < i && p[b + k] == CEREZ_ADI[k]) k++;
        if (!CEREZ_ADI[k] && b + k < i && p[b + k] == '=') {
            adet++;
            if (!kopyala(r.cerez, CEREZ_AZAMI, p + b + k + 1, i - b - k - 1)) r.cerez[0] = 0;
        }
    }
    if (adet != 1) r.cerez[0] = 0;
}

inline bool rakam(char c) { return c >= '0' && c <= '9'; }

}

inline int32_t coz(const char* b, uint32_t n, Istek& r, uint32_t govde_azami = GOVDE_AZAMI)
{
    using namespace http_ic;
    const uint32_t ust = n < BASLIK_AZAMI ? n : BASLIK_AZAMI;
    uint32_t son = 0;
    for (uint32_t i = 0; i < ust && !son; i++) {
        if (b[i] == '\n' && (i == 0 || b[i - 1] != '\r')) return -400;
        if (b[i] == '\r' && i + 1 < ust && b[i + 1] != '\n') return -400;
        if (b[i] == '\n' && i >= 3 && b[i - 2] == '\n') son = i + 1;
    }
    if (!son) return n >= BASLIK_AZAMI ? -431 : 0;

    r = Istek{};
    uint32_t i = 0;
    while (b[i] != ' ') {
        if (!simge(b[i])) return -400;
        i++;
    }
    if (ayni(b, i, "GET")) r.yontem = YONTEM_GET;
    else if (ayni(b, i, "POST")) r.yontem = YONTEM_POST;
    else if (i) return -501;
    else return -400;
    const uint32_t yb = ++i;
    while (b[i] > ' ' && b[i] < 0x7F) i++;
    if (b[i] != ' ' || i == yb || b[yb] != '/') return -400;
    if (!kopyala(r.yol, YOL_AZAMI, b + yb, i - yb)) return -414;
    const uint32_t sb = ++i;
    while (b[i] != '\r') i++;
    const uint32_t sn = i - sb;
    if (ayni(b + sb, sn, "HTTP/1.1")) r.surum10 = false;
    else if (ayni(b + sb, sn, "HTTP/1.0")) r.surum10 = true;
    else if (sn == 8 && ayni(b + sb, 5, "HTTP/") && rakam(b[sb + 5]) && b[sb + 6] == '.' && rakam(b[sb + 7])) return -505;
    else return -400;
    i += 2;

    uint32_t alan = 0;
    bool uzunluk = false, makine = false, cerez = false;
    while (i < son - 2) {
        if (++alan > ALAN_AZAMI) return -431;
        const uint32_t ab = i;
        while (b[i] != ':' && b[i] != '\r') {
            if (!simge(b[i])) return -400;
            i++;
        }
        if (b[i] != ':' || i == ab) return -400;
        const uint32_t an = i - ab;
        i++;
        while (b[i] == ' ' || b[i] == '\t') i++;
        const uint32_t db = i;
        while (b[i] != '\r') {
            const unsigned char c = static_cast<unsigned char>(b[i]);
            if ((c < 0x20 && c != '\t') || c >= 0x7F) return -400;
            i++;
        }
        uint32_t de = i;
        while (de > db && (b[de - 1] == ' ' || b[de - 1] == '\t')) de--;
        i += 2;
        const char* d = b + db;
        const uint32_t dn = de - db;
        if (ad_mi(b + ab, an, "content-length")) {
            if (uzunluk || !dn) return -400;
            uzunluk = true;
            uint32_t v = 0;
            for (uint32_t k = 0; k < dn; k++) {
                if (!rakam(d[k])) return -400;
                if (v > govde_azami) return -413;
                v = v * 10 + static_cast<uint32_t>(d[k] - '0');
            }
            if (v > govde_azami) return -413;
            r.govde_boy = v;
        } else if (ad_mi(b + ab, an, "transfer-encoding")) {
            return -501;
        } else if (ad_mi(b + ab, an, "host")) {
            if (makine || !dn || !kopyala(r.makine, DEGER_AZAMI, d, dn)) return -400;
            makine = true;
        } else if (ad_mi(b + ab, an, "origin")) {
            if (r.koken_var) return -400;
            r.koken_var = true;
            if (!kopyala(r.koken, DEGER_AZAMI, d, dn)) r.koken[0] = 0;
        } else if (ad_mi(b + ab, an, "cookie")) {
            if (cerez) return -400;
            cerez = true;
            cerez_coz(r, d, dn);
        }
    }
    if (!makine && !r.surum10) return -400;
    if (r.yontem == YONTEM_POST && !uzunluk) return -411;
    if (r.yontem == YONTEM_GET && r.govde_boy) return -400;
    r.baslik_boy = son;
    return static_cast<int32_t>(son);
}

inline bool form_al(const char* g, uint32_t n, const char* ad, char* h, uint32_t azami)
{
    bool bulundu = false;
    for (uint32_t i = 0; i <= n; i++) {
        const uint32_t b = i;
        while (i < n && g[i] != '&') i++;
        uint32_t k = 0;
        while (ad[k] && b + k < i && g[b + k] == ad[k]) k++;
        if (ad[k] || b + k >= i || g[b + k] != '=') continue;
        if (bulundu || !http_ic::kopyala(h, azami, g + b + k + 1, i - b - k - 1)) return false;
        bulundu = true;
    }
    return bulundu;
}

inline const char* gerekce(uint16_t kod)
{
    switch (kod) {
    case 200: return "OK";
    case 201: return "Created";
    case 303: return "See Other";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 408: return "Request Timeout";
    case 409: return "Conflict";
    case 411: return "Length Required";
    case 413: return "Content Too Large";
    case 414: return "URI Too Long";
    case 423: return "Locked";
    case 431: return "Request Header Fields Too Large";
    case 501: return "Not Implemented";
    case 505: return "HTTP Version Not Supported";
    case 507: return "Insufficient Storage";
    default: return "Internal Server Error";
    }
}

constexpr char GUVENLIK[] =
    "Cache-Control: no-store\r\n"
    "Content-Security-Policy: default-src 'none'; img-src 'self'; style-src 'self'; script-src 'self'; connect-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'\r\n"
    "Cross-Origin-Opener-Policy: same-origin\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n"
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "X-Frame-Options: DENY\r\n";

struct Yazici {
    char* p;
    uint32_t n, azami;
    bool tasti;

    void ekle(const char* s, uint32_t k)
    {
        if (tasti || k > azami - n) {
            tasti = true;
            return;
        }
        for (uint32_t i = 0; i < k; i++) p[n + i] = s[i];
        n += k;
    }

    void ekle(const char* s)
    {
        uint32_t k = 0;
        while (s[k]) k++;
        ekle(s, k);
    }

    void sayi(uint32_t v)
    {
        char t[10];
        uint32_t k = 0;
        do {
            t[9 - k++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v);
        ekle(t + 10 - k, k);
    }
};

inline uint32_t cevap(char* c, uint32_t azami, uint16_t kod, const char* tur, const char* govde, uint32_t boy, const char* ek = nullptr)
{
    Yazici y{c, 0, azami, false};
    y.ekle("HTTP/1.1 ");
    y.sayi(kod);
    y.ekle(" ");
    y.ekle(gerekce(kod));
    y.ekle("\r\n");
    y.ekle(GUVENLIK);
    if (tur) {
        y.ekle("Content-Type: ");
        y.ekle(tur);
        y.ekle("\r\n");
    }
    y.ekle("Content-Length: ");
    y.sayi(boy);
    y.ekle("\r\nConnection: close\r\n");
    if (ek) y.ekle(ek);
    y.ekle("\r\n");
    if (govde) y.ekle(govde, boy);
    return y.tasti ? 0 : y.n;
}

}
