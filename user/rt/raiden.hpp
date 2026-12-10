#pragma once
#include <stdint.h>
#include "abi.hpp"

namespace raiden {

using namespace abi;
inline long cagri(long no, uint64_t a = 0, uint64_t b = 0, uint64_t c = 0, uint64_t d = 0)
{
    long sonuc = no;
    register uint64_t r10 __asm__("r10") = d;
    __asm__ volatile("syscall" : "+a"(sonuc), "+D"(a), "+S"(b), "+d"(c), "+r"(r10) : : "rcx", "r11", "r8", "r9", "memory");
    return sonuc;
}
[[noreturn]] inline void cikis(long kod)
{
    cagri(SYS_CIKIS, static_cast<uint64_t>(kod));
    __builtin_unreachable();
}
inline long yaz(const void* veri, uint64_t boy) { return cagri(SYS_YAZ, reinterpret_cast<uint64_t>(veri), boy); }
inline long satir_oku(void* tampon, uint64_t boy, uint64_t ms = 0) { return cagri(SYS_SATIR_OKU, reinterpret_cast<uint64_t>(tampon), boy, ms); }
inline long uyu(uint64_t ms) { return cagri(SYS_UYU, ms); }
inline uint64_t saat_ms() { return static_cast<uint64_t>(cagri(SYS_SAAT)); }
inline uint64_t tarih() { return static_cast<uint64_t>(cagri(SYS_TARIH)); }
inline uint64_t kimlik() { return static_cast<uint64_t>(cagri(SYS_KIMLIK)); }
inline long yetenekler() { return cagri(SYS_YETENEK); }
inline long tcp_bagla(uint64_t ip, uint64_t port) { return cagri(SYS_TCP_BAGLA, ip, port); }
inline long tcp_gonder(long t, const void* veri, uint64_t boy) { return cagri(SYS_TCP_GONDER, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(veri), boy); }
inline long tcp_oku(long t, void* hedef, uint64_t boy, uint64_t ms) { return cagri(SYS_TCP_OKU, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(hedef), boy, ms); }
inline long tcp_kapat(long t) { return cagri(SYS_TCP_KAPAT, static_cast<uint64_t>(t)); }
inline long tcp_dinle(uint64_t port) { return cagri(SYS_TCP_DINLE, port); }
inline long tcp_kabul(long d, uint64_t ms, uint64_t* uc = nullptr) { return cagri(SYS_TCP_KABUL, static_cast<uint64_t>(d), ms, reinterpret_cast<uint64_t>(uc)); }
inline long tcp_dinle_kapat(long d) { return cagri(SYS_TCP_DINLE_KAPAT, static_cast<uint64_t>(d)); }
inline long denetim_ekle(const char* m, uint64_t boy) { return cagri(SYS_DENETIM_EKLE, reinterpret_cast<uint64_t>(m), boy); }
inline long tara(uint64_t ip, uint64_t bas, uint64_t son, void* durum) { return cagri(SYS_TARA, ip, bas, son, reinterpret_cast<uint64_t>(durum)); }
inline long obek_buyut(uint64_t bayt) { return cagri(SYS_OBEK_BUYUT, bayt); }
inline long dosya_ac(const char* yol, uint64_t boy, uint64_t kip) { return cagri(SYS_DOSYA_AC, reinterpret_cast<uint64_t>(yol), boy, kip); }
inline long dosya_oku(long t, void* hedef, uint64_t boy) { return cagri(SYS_DOSYA_OKU, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(hedef), boy); }
inline long dosya_yaz(long t, const void* veri, uint64_t boy) { return cagri(SYS_DOSYA_YAZ, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(veri), boy); }
inline long dosya_kapat(long t) { return cagri(SYS_DOSYA_KAPAT, static_cast<uint64_t>(t)); }
inline long dosya_konum(long t, uint64_t konum) { return cagri(SYS_DOSYA_KONUM, static_cast<uint64_t>(t), konum); }
inline long dosya_sil(const char* yol, uint64_t boy) { return cagri(SYS_DOSYA_SIL, reinterpret_cast<uint64_t>(yol), boy); }
inline long dosya_adlandir(const char* yol, uint64_t boy, const char* ad, uint64_t ad_boy) { return cagri(SYS_DOSYA_ADLANDIR, reinterpret_cast<uint64_t>(yol), boy, reinterpret_cast<uint64_t>(ad), ad_boy); }
inline long dosya_tasi(const char* yol, uint64_t boy, const char* hedef, uint64_t hedef_boy) { return cagri(SYS_DOSYA_TASI, reinterpret_cast<uint64_t>(yol), boy, reinterpret_cast<uint64_t>(hedef), hedef_boy); }
inline long dizin_olustur(const char* yol, uint64_t boy) { return cagri(SYS_DIZIN_OLUSTUR, reinterpret_cast<uint64_t>(yol), boy); }
inline long dizin_oku(const char* yol, uint64_t boy, uint64_t sira, DizinGirdisi* g) { return cagri(SYS_DIZIN_OKU, reinterpret_cast<uint64_t>(yol), boy, sira, reinterpret_cast<uint64_t>(g)); }
inline long dosya_bilgi(const char* yol, uint64_t boy, DizinGirdisi* g) { return cagri(SYS_DOSYA_BILGI, reinterpret_cast<uint64_t>(yol), boy, reinterpret_cast<uint64_t>(g)); }
inline long yakala_ac() { return cagri(SYS_YAKALA_AC); }
inline long yakala_oku(PaketBaslik* b, void* hedef, uint64_t boy, uint64_t ms) { return cagri(SYS_YAKALA_OKU, reinterpret_cast<uint64_t>(b), reinterpret_cast<uint64_t>(hedef), boy, ms); }
inline long yakala_kapat() { return cagri(SYS_YAKALA_KAPAT); }
inline long kart_ac() { return cagri(SYS_KART_AC); }
inline long kart_yaz(const void* veri, uint64_t boy, uint64_t ms) { return cagri(SYS_KART_YAZ, reinterpret_cast<uint64_t>(veri), boy, ms); }
inline long kart_oku(void* hedef, uint64_t boy, uint64_t ms, uint64_t* tasan) { return cagri(SYS_KART_OKU, reinterpret_cast<uint64_t>(hedef), boy, ms, reinterpret_cast<uint64_t>(tasan)); }
inline long kart_kapat() { return cagri(SYS_KART_KAPAT); }
inline long udp_ac(uint64_t ip, uint64_t port) { return cagri(SYS_UDP_AC, ip, port); }
inline long udp_gonder(long t, const void* veri, uint64_t boy) { return cagri(SYS_UDP_GONDER, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(veri), boy); }
inline long udp_oku(long t, void* hedef, uint64_t boy, uint64_t ms) { return cagri(SYS_UDP_OKU, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(hedef), boy, ms); }
inline long udp_kapat(long t) { return cagri(SYS_UDP_KAPAT, static_cast<uint64_t>(t)); }
inline long rastgele(void* hedef, uint64_t boy) { return cagri(SYS_RASTGELE, reinterpret_cast<uint64_t>(hedef), boy); }
inline long rastgele_kaynak() { return cagri(SYS_RASTGELE_KAYNAK); }
inline long ag_bilgi(AgBilgi* b) { return cagri(SYS_AG_BILGI, reinterpret_cast<uint64_t>(b)); }
inline long sina(const SinamaIstegi* i, SinamaSonucu* s) { return cagri(SYS_SINA, reinterpret_cast<uint64_t>(i), reinterpret_cast<uint64_t>(s)); }
inline long pencere_ac(const char* baslik, uint64_t boy, uint64_t g, uint64_t v) { return cagri(SYS_PENCERE_AC, reinterpret_cast<uint64_t>(baslik), boy, g, v); }
inline long pencere_ciz(long t, uint32_t x, uint32_t y, uint32_t g, uint32_t v, const uint32_t* piksel)
{
    return cagri(SYS_PENCERE_CIZ, static_cast<uint64_t>(t), x | static_cast<uint64_t>(y) << 32, g | static_cast<uint64_t>(v) << 32, reinterpret_cast<uint64_t>(piksel));
}
inline long pencere_kapat(long t) { return cagri(SYS_PENCERE_KAPAT, static_cast<uint64_t>(t)); }
inline long pencere_olay(long t, PencereOlayi* o, uint64_t ms) { return cagri(SYS_PENCERE_OLAY, static_cast<uint64_t>(t), reinterpret_cast<uint64_t>(o), ms); }
inline long belge_ac(const char* yol, uint64_t boy) { return cagri(SYS_BELGE_AC, reinterpret_cast<uint64_t>(yol), boy); }
inline long calistir(const char* yol, uint64_t boy, uint64_t bayrak = 0) { return cagri(SYS_CALISTIR, reinterpret_cast<uint64_t>(yol), boy, bayrak); }
inline long calistir_yaz(long k, const void* veri, uint64_t boy) { return cagri(SYS_CALISTIR_YAZ, static_cast<uint64_t>(k), reinterpret_cast<uint64_t>(veri), boy); }
inline long surec_oku(uint64_t sira, SurecBilgisi* b) { return cagri(SYS_SUREC_OKU, sira, reinterpret_cast<uint64_t>(b)); }
inline long surec_oldur(uint64_t kimlik) { return cagri(SYS_OLDUR, kimlik); }
inline long katalog_oku(uint64_t tur, uint64_t sira, KatalogGirdisi* g) { return cagri(SYS_KATALOG_OKU, tur, sira, reinterpret_cast<uint64_t>(g)); }
inline long denetim_oku(char* hedef, uint64_t boy) { return cagri(SYS_DENETIM_OKU, reinterpret_cast<uint64_t>(hedef), boy); }
inline long ag_durum(AgDurumu* d) { return cagri(SYS_AG_DURUM, reinterpret_cast<uint64_t>(d)); }
inline long ping(uint64_t hedef, uint64_t sira, uint64_t ms, PingCevabi* c) { return cagri(SYS_PING, hedef, sira, ms, reinterpret_cast<uint64_t>(c)); }
inline long pencere_liste(PencereBilgisi* b, uint64_t azami) { return cagri(SYS_PENCERE_LISTE, reinterpret_cast<uint64_t>(b), azami); }
inline long root_birak() { return cagri(SYS_ROOT_BIRAK); }
inline long root_gir(const void* parola, uint64_t boy) { return cagri(SYS_ROOT_GIR, reinterpret_cast<uint64_t>(parola), boy); }
inline long root_durum() { return cagri(SYS_ROOT_DURUM); }
inline long kabuk_satir(KabukSatiri* s) { return cagri(SYS_KABUK_SATIR, reinterpret_cast<uint64_t>(s)); }
inline long baslat(const BaslatIstegi* i) { return cagri(SYS_BASLAT, reinterpret_cast<uint64_t>(i)); }
inline long pencere_yonet(uint64_t islem, uint64_t no, int64_t x = 0, int64_t y = 0) { return cagri(SYS_PENCERE_YONET, islem, no, static_cast<uint64_t>(x), static_cast<uint64_t>(y)); }
inline long kart_durum(KartDurumu* d) { return cagri(SYS_KART_DURUM, reinterpret_cast<uint64_t>(d)); }
inline long aygit_oku(uint64_t tur, AygitDurumu* d) { return cagri(SYS_AYGIT_OKU, tur, reinterpret_cast<uint64_t>(d)); }
inline long calistir_oku(long k, void* tampon, uint64_t boy, CalismaSonucu* s)
{
    return cagri(SYS_CALISTIR_OKU, static_cast<uint64_t>(k), reinterpret_cast<uint64_t>(tampon), boy, reinterpret_cast<uint64_t>(s));
}
inline long calistir_durdur(long k) { return cagri(SYS_CALISTIR_DURDUR, static_cast<uint64_t>(k)); }
inline uint64_t uzunluk(const char* s)
{
    uint64_t n = 0;
    while (s[n]) n++;
    return n;
}
inline bool ayni(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
inline void yaz(const char* s) { yaz(s, uzunluk(s)); }
inline void yaz_sayi(uint64_t d)
{
    char b[20];
    int n = 0;
    do {
        b[n++] = static_cast<char>('0' + d % 10);
        d /= 10;
    } while (d);
    char t[20];
    for (int i = 0; i < n; i++) t[i] = b[n - 1 - i];
    yaz(t, static_cast<uint64_t>(n));
}
struct Metin {
    char b[256];
    uint64_t n = 0;
    Metin& ek(const char* s)
    {
        while (*s && n < sizeof b) b[n++] = *s++;
        return *this;
    }
    Metin& sayi(uint64_t d)
    {
        char t[20];
        int k = 0;
        do {
            t[k++] = static_cast<char>('0' + d % 10);
            d /= 10;
        } while (d);
        while (k && n < sizeof b) b[n++] = t[--k];
        return *this;
    }
    Metin& isaretli(int64_t v)
    {
        if (v < 0) ek("-");
        return sayi(v < 0 ? 0 - static_cast<uint64_t>(v) : static_cast<uint64_t>(v));
    }
    Metin& utf8(uint32_t c)
    {
        char t[4];
        int k;
        if (c < 0x80) t[0] = static_cast<char>(c), k = 1;
        else if (c < 0x800) t[0] = static_cast<char>(0xC0 | c >> 6), k = 2;
        else if (c < 0x10000) t[0] = static_cast<char>(0xE0 | c >> 12), k = 3;
        else t[0] = static_cast<char>(0xF0 | (c >> 18 & 7)), k = 4;
        for (int i = 1; i < k; i++) t[i] = static_cast<char>(0x80 | (c >> (6 * (k - 1 - i)) & 0x3F));
        for (int i = 0; i < k && n < sizeof b; i++) b[n++] = t[i];
        return *this;
    }
    void bas() const { yaz(b, n); }
};
inline bool sayi_coz(const char* s, uint32_t& d)
{
    if (!*s) return false;
    uint64_t v = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9') return false;
        v = v * 10 + static_cast<uint64_t>(*s - '0');
        if (v > 0xFFFFFFFF) return false;
    }
    d = static_cast<uint32_t>(v);
    return true;
}
inline bool ip_coz(const char* s, uint32_t& ip)
{
    uint32_t sonuc = 0;
    for (int i = 0; i < 4; i++) {
        uint32_t oktet = 0;
        int hane = 0;
        for (; *s >= '0' && *s <= '9'; s++, hane++) oktet = oktet * 10 + static_cast<uint32_t>(*s - '0');
        if (!hane || hane > 3 || oktet > 255) return false;
        sonuc = sonuc << 8 | oktet;
        if (i < 3 && *s++ != '.') return false;
    }
    ip = sonuc;
    return !*s;
}
struct Takvim {
    uint32_t yil, ay, gun, saat, dakika, saniye;
};
inline Takvim takvim_coz(uint64_t sn)
{
    const uint64_t z = sn / 86400 + 719468, kalan = sn % 86400;
    const uint64_t donem = z / 146097, dg = z - donem * 146097;
    const uint64_t yd = (dg - dg / 1460 + dg / 36524 - dg / 146096) / 365;
    const uint64_t yg = dg - (365 * yd + yd / 4 - yd / 100), ap = (5 * yg + 2) / 153;
    Takvim t;
    t.gun = static_cast<uint32_t>(yg - (153 * ap + 2) / 5 + 1);
    t.ay = static_cast<uint32_t>(ap < 10 ? ap + 3 : ap - 9);
    t.yil = static_cast<uint32_t>(yd + donem * 400 + (t.ay <= 2));
    t.saat = static_cast<uint32_t>(kalan / 3600);
    t.dakika = static_cast<uint32_t>(kalan / 60 % 60);
    t.saniye = static_cast<uint32_t>(kalan % 60);
    return t;
}
inline const char* hata_metni(long h)
{
    switch (h) {
    case HATA_IZIN: return "izin yok";
    case HATA_YOK: return "dosya yok";
    case HATA_GC: return "disk hatasi";
    case HATA_VAR: return "zaten var";
    case HATA_AYGIT: return "baska aygit";
    case HATA_DIZIN: return "bu bir dizin";
    case HATA_DIZIN_DEGIL: return "dizin degil";
    case HATA_YER: return "yer kalmadi";
    case HATA_DOLU: return "dizin bos degil";
    case HATA_KESILDI: return "kesildi";
    case HATA_TANITICI: return "gecersiz tanitici";
    case HATA_ADRES: return "gecersiz adres";
    case HATA_BELLEK: return "bellek yok";
    case HATA_MESGUL: return "mesgul";
    case HATA_DEGER: return "gecersiz deger";
    case HATA_CAGRI: return "bilinmeyen cagri";
    case HATA_AG_YOK: return "ag karti yok";
    case HATA_KOPTU: return "baglanti koptu";
    case HATA_KAPALI: return "baglanti kapali";
    case HATA_ZAMAN_ASIMI: return "zaman asimi";
    case HATA_REDDEDILDI: return "reddedildi (RST)";
    case HATA_ADRES_YOK: return "adres cozulemedi (ARP cevabi yok)";
    default: return "bilinmeyen hata";
    }
}

}
