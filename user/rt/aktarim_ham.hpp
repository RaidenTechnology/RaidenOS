#pragma once
#include "http_ham.hpp"

namespace aktarim {

constexpr uint32_t AD_AZAMI = 53;

inline int onaltilik(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline int32_t yuzde_coz(const char* s, uint32_t n, char* h, uint32_t azami)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '%') {
            if (i + 2 >= n) return -1;
            const int a = onaltilik(s[i + 1]), b = onaltilik(s[i + 2]);
            if (a < 0 || b < 0) return -1;
            c = static_cast<char>(a << 4 | b);
            i += 2;
        }
        if (!c || k + 1 >= azami) return -1;
        h[k++] = c;
    }
    h[k] = 0;
    return static_cast<int32_t>(k);
}

inline bool ad_dogru(const char* a, uint32_t n)
{
    if (!n || n > AD_AZAMI) return false;
    if (a[0] == '.' || a[0] == ' ' || a[n - 1] == '.' || a[n - 1] == ' ') return false;
    uint32_t i = 0;
    while (i < n) {
        const uint8_t c = static_cast<uint8_t>(a[i]);
        if (c < 0x80) {
            if (c < 0x20 || c == 0x7F) return false;
            for (const char* y = "\"*/:<>?\\|"; *y; y++)
                if (c == static_cast<uint8_t>(*y)) return false;
            i++;
            continue;
        }
        uint32_t ek, kod;
        if (c >= 0xC2 && c <= 0xDF) {
            ek = 1;
            kod = c & 0x1F;
        } else if (c >= 0xE0 && c <= 0xEF) {
            ek = 2;
            kod = c & 0x0F;
        } else {
            return false;
        }
        if (i + ek >= n) return false;
        for (uint32_t j = 1; j <= ek; j++) {
            const uint8_t d = static_cast<uint8_t>(a[i + j]);
            if ((d & 0xC0) != 0x80) return false;
            kod = kod << 6 | (d & 0x3F);
        }
        if (ek == 2 && (kod < 0x800 || (kod >= 0xD800 && kod <= 0xDFFF))) return false;
        i += ek + 1;
    }
    return true;
}

inline void yuzde_yaz(http::Yazici& y, const char* s)
{
    static constexpr char H[] = "0123456789ABCDEF";
    for (; *s; s++) {
        const uint8_t c = static_cast<uint8_t>(*s);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~') {
            y.ekle(s, 1);
        } else {
            const char t[3] = {'%', H[c >> 4], H[c & 15]};
            y.ekle(t, 3);
        }
    }
}

inline void html_yaz(http::Yazici& y, const char* s)
{
    for (; *s; s++) {
        switch (*s) {
        case '&': y.ekle("&amp;"); break;
        case '<': y.ekle("&lt;"); break;
        case '>': y.ekle("&gt;"); break;
        case '"': y.ekle("&quot;"); break;
        case '\'': y.ekle("&#39;"); break;
        default: y.ekle(s, 1);
        }
    }
}

inline void json_yaz(http::Yazici& y, const char* s)
{
    static constexpr char H[] = "0123456789abcdef";
    for (; *s; s++) {
        const uint8_t c = static_cast<uint8_t>(*s);
        if (c == '"' || c == '\\') {
            const char t[2] = {'\\', static_cast<char>(c)};
            y.ekle(t, 2);
        } else if (c < 0x20) {
            const char t[6] = {'\\', 'u', '0', '0', H[c >> 4], H[c & 15]};
            y.ekle(t, 6);
        } else {
            y.ekle(s, 1);
        }
    }
}

inline void boy_yaz(http::Yazici& y, uint64_t b)
{
    if (b < 1024) {
        y.sayi(static_cast<uint32_t>(b));
        y.ekle(" B");
    } else if (b < 1024 * 1024) {
        y.sayi(static_cast<uint32_t>(b / 1024));
        y.ekle(" KB");
    } else {
        const uint64_t o = b * 10 / (1024 * 1024);
        y.sayi(static_cast<uint32_t>(o / 10));
        y.ekle(",");
        y.sayi(static_cast<uint32_t>(o % 10));
        y.ekle(" MB");
    }
}

}
