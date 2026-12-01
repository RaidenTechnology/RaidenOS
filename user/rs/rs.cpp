#include <iostream>
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <memory>
#include <unordered_map>
#include <string>
#include <vector>
#include "src/diag.hpp"
#include "src/interp.hpp"
#include "src/lexer.hpp"
#include "src/parser.hpp"
#include "src/resolver.hpp"
#include "src/source.hpp"
#ifndef YERLI_SINAMA
#include "../rt/raiden.hpp"
#include "sha256.hpp"
#endif

namespace {

#ifndef YERLI_SINAMA
using Arg = rs::Interpreter::HostArg;
using Sonuc = rs::Interpreter::HostSonuc;
Sonuc sayi_sonuc(double d)
{
    Sonuc s;
    s.sayi = d;
    return s;
}
Sonuc dize_sonuc(std::string d)
{
    Sonuc s;
    s.dizeMi = true;
    s.dize = std::move(d);
    return s;
}
Sonuc hata_sonuc(const std::string& fn, const std::string& neden)
{
    Sonuc s;
    s.hataMi = true;
    s.hata = fn + ": " + neden;
    return s;
}
bool tam(const Arg& a, uint64_t azami, uint64_t& d)
{
    if (a.dize || !(a.sayi >= 0) || a.sayi > static_cast<double>(azami)) return false;
    d = static_cast<uint64_t>(a.sayi);
    return static_cast<double>(d) == a.sayi;
}
std::string onaltilik(uint64_t d)
{
    static const char R[] = "0123456789abcdef";
    char t[19] = "0x";
    int n = 0;
    for (uint64_t k = d; k; k >>= 4) n++;
    if (!n) n = 1;
    for (int i = n - 1; i >= 0; i--, d >>= 4) t[2 + i] = R[d & 15];
    t[2 + n] = 0;
    return t;
}
Sonuc sina_cagrisi(const std::vector<Arg>& a)
{
    uint64_t ms = 0;
    if (a.size() < 3 || a.size() > 4 || !a[0].dize || !a[1].dize || !tam(a[2], raiden::SINAMA_SURE_AZAMI, ms) || (a.size() == 4 && !a[3].dize)) {
        return hata_sonuc("sys.sina", "kullanim: sys.sina(yol, girdi, ms[, argumanlar])");
    }
    std::string arg;
    if (a.size() == 4 && !a[3].dize->empty()) {
        arg = *a[3].dize;
        for (char& c : arg)
            if (c == '\n') c = 0;
        arg += '\0';
    }
    const std::string& yol = *a[0].dize;
    const std::string& girdi = *a[1].dize;
    const raiden::SinamaIstegi istek{yol.data(), yol.size(), arg.data(), arg.size(), girdi.data(), girdi.size(), ms};
    static raiden::SinamaSonucu r;
    const long n = raiden::sina(&istek, &r);
    if (n < 0) return hata_sonuc("sys.sina", yol + ": " + raiden::hata_metni(n));
    static const char* const DURUM[] = {"bitti", "coktu", "zaman", "olduruldu"};
    std::string s = r.durum < 4 ? DURUM[r.durum] : "?";
    for (const std::string& p : {std::to_string(r.cikis_kodu), std::to_string(r.istisna), onaltilik(r.rip), onaltilik(r.adres), std::to_string(r.sure_ms), std::to_string(r.cikti_toplam)}) {
        s += ' ';
        s += p;
    }
    s += '\n';
    s.append(r.cikti, r.cikti_boy);
    return dize_sonuc(s);
}

long betik_argc;
char** betik_argv;
Sonuc sys_cagrisi(const std::string& fn, const std::vector<Arg>& a)
{
    const std::string ad = "sys." + fn;
    if (fn == "argc") return sayi_sonuc(static_cast<double>(betik_argc));
    if (fn == "arg") {
        uint64_t i = 0;
        if (a.size() != 1 || !tam(a[0], 1024, i) || i >= static_cast<uint64_t>(betik_argc)) return hata_sonuc(ad, "boyle arguman yok");
        return dize_sonuc(betik_argv[i]);
    }
    if (fn == "yaz") {
        if (a.size() != 1 || !a[0].dize) return hata_sonuc(ad, "kullanim: sys.yaz(metin)");
        std::cout << *a[0].dize << std::flush;
        return sayi_sonuc(0);
    }
    if (fn == "satir") {
        std::cout.flush();
        std::string s;
        if (!std::getline(std::cin, s)) return dize_sonuc("");
        return dize_sonuc(s + '\n');
    }
    if (fn == "cik") {
        uint64_t kod = 0;
        if (a.size() != 1 || !tam(a[0], 255, kod)) return hata_sonuc(ad, "kullanim: sys.cik(kod), 0-255");
        std::cout.flush();
        std::cerr.flush();
        raiden::cikis(static_cast<long>(kod));
    }
    if (fn == "saat") return sayi_sonuc(static_cast<double>(raiden::saat_ms()));
    if (fn == "kimlik") return sayi_sonuc(static_cast<double>(raiden::kimlik()));
    if (fn == "yetenek") {
        const long y = raiden::yetenekler();
        std::string s;
        if (y & raiden::YET_AG) s += "ag";
        if (y & raiden::YET_TARA) s += s.empty() ? "tara" : ",tara";
        if (y & raiden::YET_YAZ) s += s.empty() ? "yaz" : ",yaz";
        if (y & raiden::YET_YAKALA) s += s.empty() ? "yakala" : ",yakala";
        if (y & raiden::YET_SINA) s += s.empty() ? "sina" : ",sina";
        if (y & raiden::YET_DENETIM) s += s.empty() ? "denetim" : ",denetim";
        return dize_sonuc(s);
    }
    if (fn == "sina") return sina_cagrisi(a);
    uint64_t ms = 0;
    if (a.size() != 1 || !tam(a[0], 3600000, ms)) return hata_sonuc(ad, "kullanim: sys.uyu(ms), 0-3600000");
    raiden::uyu(ms);
    return sayi_sonuc(0);
}
bool ip_al(const Arg& a, uint32_t& ip)
{
    return a.dize && raiden::ip_coz(a.dize->c_str(), ip);
}
Sonuc tara_cagrisi(const std::vector<Arg>& a)
{
    constexpr uint64_t PARCA = 32;
    uint32_t ip = 0;
    uint64_t bas = 0, son = 0;
    if (a.size() != 3 || !ip_al(a[0], ip) || !tam(a[1], 65535, bas) || !tam(a[2], 65535, son) || !bas || bas > son) {
        return hata_sonuc("ag.tara", "kullanim: ag.tara(ip, bas, son)");
    }
    if (son - bas >= raiden::TARA_AZAMI_PORT) return hata_sonuc("ag.tara", "en cok 1024 port");
    std::string acik;
    for (uint64_t p = bas; p <= son;) {
        const uint64_t e = son - p < PARCA - 1 ? son : p + PARCA - 1;
        uint8_t durum[PARCA] = {};
        const long r = raiden::tara(ip, p, e, durum);
        if (r == raiden::HATA_IZIN) {
            const bool izinli = raiden::yetenekler() & raiden::YET_TARA;
            return hata_sonuc("ag.tara", izinli ? "yalnizca yerel ag taranir" : "izin yok; rs +tara ile baslatin");
        }
        if (r < 0) return hata_sonuc("ag.tara", raiden::hata_metni(r));
        for (uint64_t i = 0; i <= e - p; i++) {
            if (durum[i] != raiden::PORT_ACIK) continue;
            if (!acik.empty()) acik += ',';
            acik += std::to_string(p + i);
        }
        p = e + 1;
    }
    return dize_sonuc(acik);
}
int onaltilik_deger(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
Sonuc yakala_cagrisi(const std::string& fn, const std::vector<Arg>& a)
{
    const std::string ad = "ag." + fn;
    const auto ret = [&ad](long r) {
        return hata_sonuc(ad, r == raiden::HATA_IZIN ? std::string("izin yok; +yakala ile baslatin") : r == raiden::HATA_TANITICI ? std::string("once ag.yakala_ac") : std::string(raiden::hata_metni(r)));
    };
    if (fn == "yakala_ac" || fn == "yakala_kapat") {
        const long r = fn == "yakala_ac" ? raiden::yakala_ac() : raiden::yakala_kapat();
        return r < 0 ? ret(r) : sayi_sonuc(0);
    }
    uint64_t ms = 0;
    if (a.size() != 1 || !tam(a[0], 3600000, ms)) return hata_sonuc(ad, "kullanim: ag.yakala_oku(ms)");
    static unsigned char cerceve[2048];
    raiden::PaketBaslik b;
    const long n = raiden::yakala_oku(&b, cerceve, sizeof cerceve, ms);
    if (n < 0) return ret(n);
    if (!n && !b.kayip) return dize_sonuc("");
    std::string s = std::to_string(b.zaman_ms) + "," + std::to_string(b.giden) + "," + std::to_string(n) + "," + std::to_string(b.kayip) + ",";
    for (long i = 0; i < n; i++) {
        s += "0123456789abcdef"[cerceve[i] >> 4];
        s += "0123456789abcdef"[cerceve[i] & 15];
    }
    return dize_sonuc(std::move(s));
}
std::string onaltilik_metin(const unsigned char* veri, long n)
{
    std::string s;
    for (long i = 0; i < n; i++) {
        s += "0123456789abcdef"[veri[i] >> 4];
        s += "0123456789abcdef"[veri[i] & 15];
    }
    return s;
}
Sonuc udp_cagrisi(const std::string& fn, const std::vector<Arg>& a)
{
    const std::string ad = "ag." + fn;
    const auto ret = [&ad](long r) {
        return hata_sonuc(ad, r == raiden::HATA_IZIN ? std::string("izin yok; rs +ag ile baslatin") : std::string(raiden::hata_metni(r)));
    };
    if (fn == "udp_ac") {
        uint32_t ip = 0;
        uint64_t port = 0;
        if (a.size() != 2 || !ip_al(a[0], ip) || !tam(a[1], 65535, port) || !port) return hata_sonuc(ad, "kullanim: ag.udp_ac(ip, port)");
        const long t = raiden::udp_ac(ip, port);
        return t < 0 ? ret(t) : sayi_sonuc(static_cast<double>(t));
    }
    uint64_t t = 0;
    if (a.empty() || !tam(a[0], 31, t)) return hata_sonuc(ad, "ilk arguman tanitici olmali");
    if (fn == "udp_kapat") {
        const long r = raiden::udp_kapat(static_cast<long>(t));
        return r < 0 ? ret(r) : sayi_sonuc(0);
    }
    static unsigned char paket[1472];
    if (fn == "udp_gonder") {
        if (a.size() != 2 || !a[1].dize || a[1].dize->size() % 2 || a[1].dize->size() / 2 > sizeof paket) return hata_sonuc(ad, "kullanim: ag.udp_gonder(t, onaltilik)");
        const std::string& h = *a[1].dize;
        for (size_t i = 0; i < h.size(); i += 2) {
            const int y = onaltilik_deger(h[i]), d = onaltilik_deger(h[i + 1]);
            if (y < 0 || d < 0) return hata_sonuc(ad, "kullanim: ag.udp_gonder(t, onaltilik)");
            paket[i / 2] = static_cast<unsigned char>(y * 16 + d);
        }
        const long r = raiden::udp_gonder(static_cast<long>(t), paket, h.size() / 2);
        return r < 0 ? ret(r) : sayi_sonuc(static_cast<double>(r));
    }
    uint64_t ms = 1000;
    if (a.size() > 2 || (a.size() == 2 && !tam(a[1], 3600000, ms))) return hata_sonuc(ad, "kullanim: ag.udp_oku(t, ms)");
    const long n = raiden::udp_oku(static_cast<long>(t), paket, sizeof paket, ms);
    if (n < 0) return ret(n);
    return dize_sonuc(onaltilik_metin(paket, n));
}
Sonuc ag_cagrisi(const std::string& fn, const std::vector<Arg>& a)
{
    const std::string ad = "ag." + fn;
    const auto ret = [&ad](long r) {
        return hata_sonuc(ad, r == raiden::HATA_IZIN ? std::string("izin yok; rs +ag ile baslatin") : std::string(raiden::hata_metni(r)));
    };
    if (fn == "tara") return tara_cagrisi(a);
    if (fn == "bilgi") {
        if (!a.empty()) return hata_sonuc(ad, "kullanim: ag.bilgi()");
        raiden::AgBilgi b;
        const long r = raiden::ag_bilgi(&b);
        if (r < 0) return ret(r);
        const auto metin = [](unsigned ip) {
            return std::to_string(ip >> 24) + "." + std::to_string(ip >> 16 & 255) + "." + std::to_string(ip >> 8 & 255) + "." + std::to_string(ip & 255);
        };
        return dize_sonuc(metin(b.ip) + "," + metin(b.maske) + "," + metin(b.gecit) + "," + metin(b.dns));
    }
    if (fn.rfind("yakala_", 0) == 0) return yakala_cagrisi(fn, a);
    if (fn.rfind("udp_", 0) == 0) return udp_cagrisi(fn, a);
    if (fn == "bagla") {
        uint32_t ip = 0;
        uint64_t port = 0;
        if (a.size() != 2 || !ip_al(a[0], ip) || !tam(a[1], 65535, port) || !port) return hata_sonuc(ad, "kullanim: ag.bagla(ip, port)");
        const long t = raiden::tcp_bagla(ip, port);
        return t < 0 ? ret(t) : sayi_sonuc(static_cast<double>(t));
    }
    uint64_t t = 0;
    if (a.empty() || !tam(a[0], 0xFFFFFFFF, t)) return hata_sonuc(ad, "ilk arguman tanitici olmali");
    const long tutamak = static_cast<long>(t);
    if (fn == "kapat") {
        const long r = raiden::tcp_kapat(tutamak);
        return r < 0 ? ret(r) : sayi_sonuc(0);
    }
    if (fn == "gonder") {
        if (a.size() != 2 || !a[1].dize) return hata_sonuc(ad, "kullanim: ag.gonder(t, metin)");
        const std::string& veri = *a[1].dize;
        for (uint64_t i = 0; i < veri.size();) {
            const long g = raiden::tcp_gonder(tutamak, veri.data() + i, veri.size() - i < 1024 ? veri.size() - i : 1024);
            if (g < 0) return ret(g);
            i += static_cast<uint64_t>(g);
        }
        return sayi_sonuc(static_cast<double>(veri.size()));
    }
    uint64_t ms = 1000;
    if (a.size() > 2 || (a.size() == 2 && !tam(a[1], 3600000, ms))) return hata_sonuc(ad, "kullanim: ag.oku(t, ms)");
    static char tampon[1024];
    const long k = raiden::tcp_oku(tutamak, tampon, sizeof tampon, ms);
    if (k < 0) return ret(k);
    return dize_sonuc(std::string(tampon, static_cast<size_t>(k)));
}
long dosya_oku(const std::string& yol, std::string& cikti)
{
    const long t = raiden::dosya_ac(yol.data(), yol.size(), raiden::KIP_OKU);
    if (t < 0) return t;
    static char parca[4096];
    long n;
    while ((n = raiden::dosya_oku(t, parca, sizeof parca)) > 0) cikti.append(parca, static_cast<size_t>(n));
    raiden::dosya_kapat(t);
    return n;
}
std::string dizgeler(const std::string& v, uint64_t enaz)
{
    std::string sonuc, parca;
    uint64_t adet = 0;
    const auto bitir = [&] {
        if (adet >= enaz) {
            sonuc += parca;
            sonuc += '\n';
        }
        parca.clear();
        adet = 0;
    };
    for (uint64_t i = 0; i < v.size();) {
        const auto b = static_cast<unsigned char>(v[i]);
        uint64_t n = b == '\t' || (b >= 0x20 && b < 0x7F) ? 1 : b >= 0xC2 && b <= 0xDF ? 2 : b >= 0xE0 && b <= 0xEF ? 3 : b >= 0xF0 && b <= 0xF4 ? 4 : 0;
        for (uint64_t j = 1; j < n; j++) {
            if (i + j >= v.size() || (static_cast<unsigned char>(v[i + j]) & 0xC0) != 0x80) n = 0;
        }
        if (!n) {
            bitir();
            i++;
            continue;
        }
        parca.append(v.data() + i, n);
        adet++;
        i += n;
    }
    bitir();
    return sonuc;
}
bool onaltilik_coz(const std::string& metin, std::string& cikti)
{
    if (metin.size() % 2) return false;
    const auto hane = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (uint64_t i = 0; i + 1 < metin.size(); i += 2) {
        const int y = hane(metin[i]), d = hane(metin[i + 1]);
        if (y < 0 || d < 0) return false;
        cikti += static_cast<char>(y * 16 + d);
    }
    return true;
}
Sonuc fs_cagrisi(const std::string& fn, const std::vector<Arg>& a)
{
    constexpr uint64_t KONUM_AZAMI = 1ull << 40;
    const std::string ad = "fs." + fn;
    if (a.empty() || !a[0].dize) return hata_sonuc(ad, "ilk arguman yol olmali");
    const std::string& yol = *a[0].dize;
    const auto ret = [&ad, &yol](long r) {
        std::string neden = raiden::hata_metni(r);
        if (r == raiden::HATA_IZIN) neden = raiden::yetenekler() & raiden::YET_YAZ ? "salt okunur" : "izin yok; +yaz ile baslatin";
        return hata_sonuc(ad, yol + ": " + neden);
    };
    if (fn == "oku") {
        std::string s;
        const long r = dosya_oku(yol, s);
        return r < 0 ? ret(r) : dize_sonuc(std::move(s));
    }
    if (fn == "yaz" || fn == "ekle" || fn == "yaz_ikili") {
        if (a.size() != 2 || !a[1].dize) return hata_sonuc(ad, "kullanim: fs." + fn + "(yol, metin)");
        std::string ikili;
        if (fn == "yaz_ikili" && !onaltilik_coz(*a[1].dize, ikili)) return hata_sonuc(ad, "kullanim: fs.yaz_ikili(yol, cift haneli onaltilik)");
        const std::string& veri = fn == "yaz_ikili" ? ikili : *a[1].dize;
        const long t = raiden::dosya_ac(yol.data(), yol.size(), fn == "ekle" ? raiden::KIP_EKLE : raiden::KIP_YAZ);
        if (t < 0) return ret(t);
        long g = 0;
        for (uint64_t i = 0; i < veri.size() && g >= 0; i += static_cast<uint64_t>(g)) {
            g = raiden::dosya_yaz(t, veri.data() + i, veri.size() - i < 4096 ? veri.size() - i : 4096);
        }
        raiden::dosya_kapat(t);
        return g < 0 ? ret(g) : sayi_sonuc(static_cast<double>(veri.size()));
    }
    if (fn == "sil" || fn == "dizin") {
        const long r = fn == "sil" ? raiden::dosya_sil(yol.data(), yol.size()) : raiden::dizin_olustur(yol.data(), yol.size());
        return r < 0 ? ret(r) : sayi_sonuc(0);
    }
    if (fn == "listele") {
        std::string s;
        raiden::DizinGirdisi g;
        for (uint64_t i = 0;; i++) {
            const long r = raiden::dizin_oku(yol.data(), yol.size(), i, &g);
            if (r < 0) return ret(r);
            if (!r) return dize_sonuc(std::move(s));
            if (i) s += '\n';
            s += g.ad;
            if (g.dizin) s += '/';
        }
    }
    if (fn == "onaltilik") {
        uint64_t azami = 4096, konum = 0;
        if (a.size() > 3 || (a.size() >= 2 && !tam(a[1], 1024 * 1024, azami)) || (a.size() == 3 && !tam(a[2], KONUM_AZAMI, konum))) return hata_sonuc(ad, "kullanim: fs.onaltilik(yol, azami, konum)");
        const long t = raiden::dosya_ac(yol.data(), yol.size(), raiden::KIP_OKU);
        if (t < 0) return ret(t);
        raiden::dosya_konum(t, konum);
        static unsigned char parca[4096];
        std::string s;
        long n = 1;
        for (uint64_t kalan = azami; kalan && n > 0; kalan -= static_cast<uint64_t>(n)) {
            n = raiden::dosya_oku(t, parca, kalan < sizeof parca ? kalan : sizeof parca);
            for (long i = 0; i < n; i++) {
                s += "0123456789abcdef"[parca[i] >> 4];
                s += "0123456789abcdef"[parca[i] & 15];
            }
            if (n <= 0) break;
        }
        raiden::dosya_kapat(t);
        return n < 0 ? ret(n) : dize_sonuc(std::move(s));
    }
    if (fn == "cdizge") {
        uint64_t konum = 0;
        if (a.size() != 2 || !tam(a[1], KONUM_AZAMI, konum)) return hata_sonuc(ad, "kullanim: fs.cdizge(yol, konum)");
        const long t = raiden::dosya_ac(yol.data(), yol.size(), raiden::KIP_OKU);
        if (t < 0) return ret(t);
        raiden::dosya_konum(t, konum);
        static unsigned char parca[256];
        std::string s;
        long n = 1;
        bool bitti = false;
        while (!bitti && s.size() < 4096 && (n = raiden::dosya_oku(t, parca, sizeof parca)) > 0) {
            for (long i = 0; i < n && !bitti; i++) {
                if (!parca[i]) bitti = true;
                else s += parca[i] >= 0x20 && parca[i] < 0x7F ? static_cast<char>(parca[i]) : '.';
            }
        }
        raiden::dosya_kapat(t);
        return n < 0 ? ret(n) : dize_sonuc(std::move(s));
    }
    if (fn == "dizgeler") {
        uint64_t enaz = 0;
        if (a.size() != 2 || !tam(a[1], 1024, enaz) || !enaz) return hata_sonuc(ad, "kullanim: fs.dizgeler(yol, en az: 1-1024)");
        std::string s;
        const long r = dosya_oku(yol, s);
        return r < 0 ? ret(r) : dize_sonuc(dizgeler(s, enaz));
    }
    if (fn == "frekans") {
        const long t = raiden::dosya_ac(yol.data(), yol.size(), raiden::KIP_OKU);
        if (t < 0) return ret(t);
        static unsigned char parca[4096];
        uint64_t sayim[256] = {};
        long n;
        while ((n = raiden::dosya_oku(t, parca, sizeof parca)) > 0) {
            for (long i = 0; i < n; i++) sayim[parca[i]]++;
        }
        raiden::dosya_kapat(t);
        if (n < 0) return ret(n);
        std::string s;
        for (int i = 0; i < 256; i++) {
            if (i) s += ',';
            s += std::to_string(sayim[i]);
        }
        return dize_sonuc(std::move(s));
    }
    raiden::DizinGirdisi g;
    const long r = raiden::dosya_bilgi(yol.data(), yol.size(), &g);
    if (fn == "mevcut") return r == raiden::HATA_YOK ? sayi_sonuc(0) : r < 0 ? ret(r) : sayi_sonuc(1);
    if (r < 0) return ret(r);
    return sayi_sonuc(fn == "boy" ? static_cast<double>(g.boy) : g.dizin);
}
Sonuc kripto_cagrisi(const std::string& fn, const std::vector<Arg>& a)
{
    const std::string ad = "kripto." + fn;
    if (fn == "rastgele_kaynak") {
        if (!a.empty()) return hata_sonuc(ad, "kullanim: kripto.rastgele_kaynak()");
        const long k = raiden::rastgele_kaynak();
        return dize_sonuc(k == raiden::RASTGELE_RDSEED ? "rdseed" : k == raiden::RASTGELE_RDRAND ? "rdrand" : "zayif");
    }
    if (fn == "rastgele") {
        static unsigned char parca[raiden::GIRIS_CIKIS_AZAMI];
        uint64_t n = 0;
        if (a.size() != 1 || !tam(a[0], sizeof parca, n) || !n) return hata_sonuc(ad, "kullanim: kripto.rastgele(1-4096 bayt)");
        const long r = raiden::rastgele(parca, n);
        if (r < 0) return hata_sonuc(ad, raiden::hata_metni(r));
        return dize_sonuc(onaltilik_metin(parca, r));
    }
    if (a.size() != 1 || !a[0].dize) return hata_sonuc(ad, fn == "sha256" ? "kullanim: kripto.sha256(metin)" : "kullanim: kripto.sha256_dosya(yol)");
    Sha256 ozet;
    if (fn == "sha256") {
        ozet.ekle(a[0].dize->data(), a[0].dize->size());
        return dize_sonuc(ozet.onaltilik());
    }
    const std::string& yol = *a[0].dize;
    const long t = raiden::dosya_ac(yol.data(), yol.size(), raiden::KIP_OKU);
    if (t < 0) return hata_sonuc(ad, yol + ": " + raiden::hata_metni(t));
    static char parca[4096];
    long n;
    while ((n = raiden::dosya_oku(t, parca, sizeof parca)) > 0) ozet.ekle(parca, static_cast<uint64_t>(n));
    raiden::dosya_kapat(t);
    if (n < 0) return hata_sonuc(ad, yol + ": " + raiden::hata_metni(n));
    return dize_sonuc(ozet.onaltilik());
}
void kopru_kur(rs::Interpreter& y)
{
    std::vector<std::pair<std::string, std::string>> kayit;
    for (const char* f : {"saat", "uyu", "kimlik", "yetenek", "argc", "arg", "yaz", "satir", "cik", "sina"}) kayit.emplace_back("sys", f);
    for (const char* f : {"oku", "yaz", "yaz_ikili", "ekle", "sil", "dizin", "listele", "onaltilik", "cdizge", "dizgeler", "frekans", "boy", "mevcut", "dizin_mi"}) kayit.emplace_back("fs", f);
    for (const char* f : {"sha256", "sha256_dosya", "rastgele", "rastgele_kaynak"}) kayit.emplace_back("kripto", f);
    for (const char* f : {"bagla", "gonder", "oku", "kapat", "tara", "yakala_ac", "yakala_oku", "yakala_kapat", "udp_ac", "udp_gonder", "udp_oku", "udp_kapat", "bilgi"}) kayit.emplace_back("ag", f);
    y.setHostBridge(std::move(kayit), [&y](const std::string& modul, const std::string& fn, const std::vector<Arg>& a) {
        Sonuc s = modul == "sys" ? sys_cagrisi(fn, a) : modul == "fs" ? fs_cagrisi(fn, a) : modul == "kripto" ? kripto_cagrisi(fn, a) : ag_cagrisi(fn, a);
        if (s.hataMi) {
            std::vector<rs::Value> arg{rs::makeStr(s.hata)};
            rs::Value hata;
            if (y.callGlobal("Error", arg, hata)) throw rs::ScriptThrow{hata, rs::Span{0, 0}};
        }
        return s;
    });
}
#else
void kopru_kur(rs::Interpreter&) {}
#endif

[[noreturn]] void bitir(int kod)
{
    std::cout << std::flush;
#ifdef YERLI_SINAMA
    std::exit(kod);
#else
    raiden::cikis(kod);
#endif
}

class HataAyiklayici {
public:
    HataAyiklayici(std::vector<uint32_t> kesme, bool hemen) : kesme_(std::move(kesme)), kip_(hemen ? ADIM : DEVAM)
    {
        std::sort(kesme_.begin(), kesme_.end());
    }
    void hazirla(const rs::Source& k, const rs::Program& p, rs::Environment& g)
    {
        kaynak_ = &k;
        for (const auto& s : p.stmts) topla(s.get(), nullptr);
        for (const auto& [ad, d] : g.vars()) gizli_[ad] = true;
        for (auto i = kesme_.begin(); i != kesme_.end();) {
            if (satir_gecerli(*i)) {
                ++i;
                continue;
            }
            std::cout << "hd: " << *i << ". satir yok, kesme noktasi atlandi\n";
            i = kesme_.erase(i);
        }
    }
    bool satir_gecerli(uint32_t n) const { return n >= 1 && n <= kaynak_->lineCount(); }
    void operator()(const rs::Stmt& s, int d, rs::Environment& e)
    {
        if (kip_ == SERBEST || !ust_.count(&s)) return;
        const uint32_t satir = kaynak_->lineCol(s.span.offset).line;
        if (satir == son_satir_ && ata(son_, &s)) return;
        const bool dur = kip_ == ADIM || (kip_ == USTUNDEN && d <= hedef_) || (kip_ == CIK && d < hedef_) || kesmede(satir);
        if (!dur) return;
        son_ = &s;
        son_satir_ = satir;
        std::string m = "hd: satir " + std::to_string(satir) + " derinlik " + std::to_string(d) + ": " + kirp(std::string(kaynak_->lineText(satir))) + "\n";
        std::cout << m << std::flush;
        komutlar(d, e);
    }
private:
    enum Kip { ADIM, USTUNDEN, CIK, DEVAM, SERBEST };
    static std::string kirp(std::string t)
    {
        while (!t.empty() && (t.back() == '\r' || t.back() == ' ' || t.back() == '\t')) t.pop_back();
        size_t i = 0;
        while (i < t.size() && (t[i] == ' ' || t[i] == '\t')) i++;
        return t.substr(i);
    }
    static std::string kisalt(std::string t)
    {
        if (t.size() > 120) t = t.substr(0, 117) + "...";
        return t;
    }
    bool ata(const rs::Stmt* a, const rs::Stmt* s) const
    {
        if (!a) return false;
        for (auto i = ust_.find(s); i != ust_.end() && i->second; i = ust_.find(i->second))
            if (i->second == a) return true;
        return false;
    }
    void topla(const rs::Stmt* s, const rs::Stmt* u)
    {
        if (!s) return;
        const bool bildirim = dynamic_cast<const rs::FnDecl*>(s) || dynamic_cast<const rs::ClassDecl*>(s);
        if (!bildirim) ust_[s] = u;
        const rs::Stmt* c_ust = bildirim ? nullptr : s;
        if (auto* b = dynamic_cast<const rs::Block*>(s)) {
            for (const auto& c : b->stmts) topla(c.get(), c_ust);
        } else if (auto* i = dynamic_cast<const rs::IfStmt*>(s)) {
            topla(i->thenBranch.get(), c_ust);
            topla(i->elseBranch.get(), c_ust);
        } else if (auto* w = dynamic_cast<const rs::WhileStmt*>(s)) {
            topla(w->body.get(), c_ust);
        } else if (auto* f = dynamic_cast<const rs::ForStmt*>(s)) {
            topla(f->body.get(), c_ust);
        } else if (auto* t = dynamic_cast<const rs::TryStmt*>(s)) {
            topla(t->body.get(), c_ust);
            topla(t->catchBody.get(), c_ust);
            topla(t->finallyBody.get(), c_ust);
        } else if (auto* fn = dynamic_cast<const rs::FnDecl*>(s)) {
            topla(fn->body.get(), c_ust);
        } else if (auto* c = dynamic_cast<const rs::ClassDecl*>(s)) {
            for (const auto& m : c->methods) topla(m.get(), c_ust);
        }
    }
    std::string degiskenler(rs::Environment& e, const std::string& tek) const
    {
        std::unordered_map<std::string, bool> gorulen;
        std::string yerel, kuresel;
        for (rs::Environment* z = &e; z; z = z->parent().get()) {
            const bool kok = !z->parent();
            std::vector<std::string> adlar;
            for (const auto& [ad, d] : z->vars())
                if (!(kok && gizli_.count(ad)) && !gorulen.count(ad)) adlar.push_back(ad);
            std::sort(adlar.begin(), adlar.end());
            for (const auto& ad : adlar) {
                gorulen[ad] = true;
                const std::string g = ad + " = " + kisalt(rs::toRepr(z->vars().at(ad)));
                if (!tek.empty()) {
                    if (ad == tek) return "hd: " + g + "\n";
                    continue;
                }
                std::string& h = kok ? kuresel : yerel;
                h += (h.empty() ? "" : ", ") + g;
            }
        }
        if (!tek.empty()) return "hd: '" + tek + "' tanimli degil\n";
        if (yerel.empty() && kuresel.empty()) return "hd: degisken yok\n";
        std::string m;
        if (!yerel.empty()) m += "hd: yerel: " + yerel + "\n";
        if (!kuresel.empty()) m += "hd: kuresel: " + kuresel + "\n";
        return m;
    }
    static bool sayi_oku(const std::string& t, uint32_t& n)
    {
        if (t.empty() || t.size() > 6) return false;
        n = 0;
        for (char c : t) {
            if (c < '0' || c > '9') return false;
            n = n * 10 + static_cast<uint32_t>(c - '0');
        }
        return true;
    }
    void komutlar(int d, rs::Environment& e)
    {
        for (;;) {
            std::cout << "hd> " << std::flush;
            std::string satir;
            if (!std::getline(std::cin, satir)) {
                kip_ = SERBEST;
                std::cout << "\nhd: girdi bitti, program durmadan suruyor\n" << std::flush;
                return;
            }
            satir = kirp(satir);
            if (satir.empty()) satir = onceki_;
            onceki_ = satir;
            const size_t bosluk = satir.find(' ');
            const std::string k = satir.substr(0, bosluk);
            const std::string a = bosluk == std::string::npos ? "" : kirp(satir.substr(bosluk + 1));
            uint32_t n = 0;
            if (k == "d" && a.empty()) {
                kip_ = DEVAM;
                return;
            } else if (k == "a" && a.empty()) {
                kip_ = ADIM;
                return;
            } else if (k == "u" && a.empty()) {
                kip_ = USTUNDEN;
                hedef_ = d;
                return;
            } else if (k == "c" && a.empty()) {
                kip_ = CIK;
                hedef_ = d;
                return;
            } else if (k == "b" && a.empty()) {
                std::cout << "hd: program durduruldu\n";
                bitir(9);
            } else if ((k == "k" || k == "s") && sayi_oku(a, n) && satir_gecerli(n)) {
                if (k == "k") {
                    if (!kesmede(n)) {
                        kesme_.push_back(n);
                        std::sort(kesme_.begin(), kesme_.end());
                    }
                    std::cout << "hd: kesme noktasi " << n << '\n' << std::flush;
                } else if (kesmede(n)) {
                    kesme_.erase(std::find(kesme_.begin(), kesme_.end(), n));
                    std::cout << "hd: kesme noktasi " << n << " silindi\n" << std::flush;
                } else {
                    std::cout << "hd: " << n << ". satirda kesme noktasi yok\n" << std::flush;
                }
            } else if (k == "k" || k == "s") {
                std::cout << "hd: satir 1-" << kaynak_->lineCount() << " arasinda olmali\n" << std::flush;
            } else if (k == "l" && a.empty()) {
                std::string m = "hd: kesme noktalari:";
                for (uint32_t s : kesme_) m += " " + std::to_string(s);
                if (kesme_.empty()) m += " yok";
                std::cout << m << '\n' << std::flush;
            } else if (k == "g") {
                std::cout << degiskenler(e, a) << std::flush;
            } else {
                std::cout << "hd: komutlar: a adim, u ustunden, c cik, d devam, k N / s N kesme noktasi, l liste, g [ad] degiskenler, b bitir\n" << std::flush;
            }
        }
    }
    bool kesmede(uint32_t n) const { return std::find(kesme_.begin(), kesme_.end(), n) != kesme_.end(); }
    std::vector<uint32_t> kesme_;
    Kip kip_;
    int hedef_ = 0;
    const rs::Source* kaynak_ = nullptr;
    std::unordered_map<const rs::Stmt*, const rs::Stmt*> ust_;
    std::unordered_map<std::string, bool> gizli_;
    const rs::Stmt* son_ = nullptr;
    uint32_t son_satir_ = 0;
    std::string onceki_;
};

int calistir(const std::string& yol, HataAyiklayici* hd = nullptr)
{
    auto kaynak = rs::Source::fromFile(yol);
    if (!kaynak) {
        std::cerr << "hata: dosya okunamadı: " << yol << '\n';
        return 1;
    }
    rs::Diagnostics tani(*kaynak);
    rs::Lexer lexer(*kaynak, tani);
    rs::Parser parser(*kaynak, lexer.tokenize(), tani);
    const rs::Program prog = parser.parseProgram();
    if (tani.hasErrors()) {
        tani.print(std::cerr);
        tani.printSummary(std::cerr);
        return 1;
    }
    rs::Diagnostics cozTani(*kaynak);
    rs::Resolver resolver(*kaynak, cozTani);
    resolver.resolve(prog);
    if (cozTani.hasErrors()) {
        cozTani.print(std::cerr);
        cozTani.printSummary(std::cerr);
        return 1;
    }
    rs::Interpreter yorumlayici(*kaynak, tani);
    kopru_kur(yorumlayici);
    if (hd) {
        hd->hazirla(*kaynak, prog, yorumlayici.globals());
        yorumlayici.setAdim([hd](const rs::Stmt& s, int d, rs::Environment& e) { (*hd)(s, d, e); });
    }
    const bool tamam = yorumlayici.run(prog);
    if (hd) std::cout << (tamam ? "hd: program bitti\n" : "hd: program hatayla bitti\n") << std::flush;
    if (!tamam) {
        tani.print(std::cerr);
        tani.printSummary(std::cerr);
        return 1;
    }
    return 0;
}

class Etkilesim {
public:
    Etkilesim()
    {
        oturum_kaynak_ = std::make_unique<rs::Source>("<repl>", "");
        oturum_tani_ = std::make_unique<rs::Diagnostics>(*oturum_kaynak_);
        yorumlayici_ = std::make_unique<rs::Interpreter>(*oturum_kaynak_, *oturum_tani_);
        kopru_kur(*yorumlayici_);
    }
    int dongu(const char* ilk = nullptr)
    {
        std::cout << "RaidenScript 0.0.1-faz1\nCikis: .cik ya da Ctrl+D, kesmek: Ctrl+C\n\n";
        std::string tampon, satir;
        for (;;) {
            if (ilk) {
                satir = ilk;
                ilk = nullptr;
            } else {
                std::cout << (tampon.empty() ? ">>> " : "... ") << std::flush;
                if (!std::getline(std::cin, satir)) break;
            }
            if (tampon.empty()) {
                if (satir == ".cik" || satir == ".çık") break;
                if (satir.empty()) continue;
            }
            tampon += satir;
            tampon += '\n';
            const bool blokta = blok_aciyor(satir) || tampon.find('\n') != tampon.rfind('\n');
            if (blokta && !satir.empty()) continue;
            degerlendir(tampon);
            tampon.clear();
        }
        std::cout << "\ngorusuruz\n";
        return 0;
    }
private:
    static bool blok_aciyor(const std::string& satir)
    {
        for (auto i = satir.rbegin(); i != satir.rend(); ++i) {
            if (*i == ' ' || *i == '\t' || *i == '\r') continue;
            if (*i == '#') break;
            return *i == ':';
        }
        return false;
    }
    void degerlendir(const std::string& metin)
    {
        kaynaklar_.push_back(std::make_unique<rs::Source>("<repl>", metin));
        rs::Source& kaynak = *kaynaklar_.back();
        tanilar_.push_back(std::make_unique<rs::Diagnostics>(kaynak));
        rs::Diagnostics& tani = *tanilar_.back();
        rs::Lexer lexer(kaynak, tani);
        rs::Parser parser(kaynak, lexer.tokenize(), tani);
        programlar_.push_back(std::make_unique<rs::Program>(parser.parseProgram()));
        rs::Program& prog = *programlar_.back();
        if (tani.hasErrors()) {
            tani.print(std::cout);
            return;
        }
        rs::Diagnostics coz_tani(kaynak);
        rs::Resolver resolver(kaynak, coz_tani);
        resolver.resolve(prog);
        if (coz_tani.hasErrors()) {
            coz_tani.print(std::cout);
            return;
        }
        yorumlayici_->setDiagnostics(tani);
        if (!yorumlayici_->run(prog)) {
            tani.print(std::cout);
            return;
        }
        if (prog.stmts.size() == 1 && dynamic_cast<const rs::ExprStmt*>(prog.stmts[0].get())) {
            const rs::Value v = yorumlayici_->lastValue();
            if (!std::holds_alternative<rs::Nil>(v)) std::cout << rs::toRepr(v) << '\n';
        }
    }
    std::vector<std::unique_ptr<rs::Source>> kaynaklar_;
    std::vector<std::unique_ptr<rs::Diagnostics>> tanilar_;
    std::vector<std::unique_ptr<rs::Program>> programlar_;
    std::unique_ptr<rs::Source> oturum_kaynak_;
    std::unique_ptr<rs::Diagnostics> oturum_tani_;
    std::unique_ptr<rs::Interpreter> yorumlayici_;
};

}

#ifdef YERLI_SINAMA
int main(int argc, char** argv)
#else
extern "C" long ana(long argc, char** argv)
#endif
{
    if (argc < 2) return Etkilesim().dongu();
    const std::string ilk = argv[1];
    if (ilk == "--version" || ilk == "-v") {
        std::cout << "RaidenScript 0.0.1-faz1\n";
        return 0;
    }
    if (ilk == "--satir" && argc == 3) return Etkilesim().dongu(argv[2]);
    if (ilk == "-h") {
        std::vector<uint32_t> kesme;
        long i = 2;
        if (i + 1 < argc && std::string(argv[i]) == "-k") {
            std::string liste = argv[i + 1];
            size_t bas = 0;
            for (;;) {
                const size_t son = liste.find(',', bas);
                const std::string p = liste.substr(bas, son == std::string::npos ? std::string::npos : son - bas);
                uint32_t n = 0;
                bool iyi = !p.empty() && p.size() <= 6;
                for (char c : p) {
                    iyi = iyi && c >= '0' && c <= '9';
                    n = n * 10 + static_cast<uint32_t>(c - '0');
                }
                if (!iyi) {
                    std::cerr << "rs: -k satir listesi gecersiz: " << liste << '\n';
                    return 2;
                }
                if (std::find(kesme.begin(), kesme.end(), n) == kesme.end()) kesme.push_back(n);
                if (son == std::string::npos) break;
                bas = son + 1;
            }
            i += 2;
        }
        if (i >= argc) {
            std::cerr << "kullanim: rs -h [-k satir,satir...] dosya.rai [arg...]\n";
            return 2;
        }
        const bool hemen = kesme.empty();
        HataAyiklayici hd(std::move(kesme), hemen);
#ifndef YERLI_SINAMA
        betik_argc = argc - i - 1;
        betik_argv = argv + i + 1;
#endif
        return calistir(argv[i], &hd);
    }
    const long atla = ilk == "run" && argc >= 3 ? 3 : 2;
#ifndef YERLI_SINAMA
    betik_argc = argc - atla;
    betik_argv = argv + atla;
#endif
    return calistir(argv[atla - 1]);
}
