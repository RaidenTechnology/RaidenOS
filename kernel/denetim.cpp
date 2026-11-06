#include "denetim.hpp"
#include "arch/x86_64/cpu.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

namespace denetim {

namespace {

constexpr uint32_t HALKA = 128;
constexpr uint32_t EK_AZAMI = 48;
constexpr uint32_t AD_AZAMI = 16;

struct Kayit {
    uint64_t sira;          // 1'den başlar, halka dönse de artar
    uint64_t ilk_ms, son_ms;
    uint64_t surec, deger, deger2;
    uint32_t tekrar;
    uint8_t ek_boy;
    bool kesik;             // ek EK_AZAMI'dan uzundu
    Olay olay;
    char ad[AD_AZAMI];
    char ek[EK_AZAMI];
};

struct Halka {
    Kayit k[HALKA];
    uint64_t toplam;        // giren satır; birleşen olay yeni satır açmaz
};

Halka ana;

bool ayni_bayt(const char* a, const char* b, uint32_t boy)
{
    for (uint32_t i = 0; i < boy; i++)
        if (a[i] != b[i]) return false;
    return true;
}

// Kesik ek birleşmez: aynı önekle başlayan farklı yollar tek olay sanılmasın.
void ekle(Halka& h, uint64_t simdi, Olay olay, uint64_t surec, const char* ad, uint64_t deger, uint64_t deger2, const char* ek, uint32_t ek_boy)
{
    if (!ek) ek_boy = 0;
    const bool kesik = ek_boy > EK_AZAMI;
    const uint32_t boy = kesik ? EK_AZAMI : ek_boy;
    if (h.toplam) {
        Kayit& s = h.k[(h.toplam - 1) % HALKA];
        if (s.olay == olay && s.surec == surec && s.deger == deger && s.deger2 == deger2 && !kesik && !s.kesik && s.ek_boy == boy && ayni_bayt(s.ek, ek, boy) && s.tekrar < 0xFFFFFFFFu) {
            s.tekrar++;
            s.son_ms = simdi;
            return;
        }
    }
    Kayit& y = h.k[h.toplam % HALKA];
    h.toplam++;
    y.sira = h.toplam;
    y.ilk_ms = y.son_ms = simdi;
    y.surec = surec;
    y.deger = deger;
    y.deger2 = deger2;
    y.tekrar = 1;
    y.ek_boy = static_cast<uint8_t>(boy);
    y.kesik = kesik;
    y.olay = olay;
    uint32_t i = 0;
    for (; ad && ad[i] && i + 1 < AD_AZAMI; i++) y.ad[i] = ad[i];
    y.ad[i] = 0;
    for (i = 0; i < boy; i++) y.ek[i] = ek[i];
}

// Terminale yalnız yazdırılabilir ASCII gider: yol düşmanca olabilir (kaçış, satır sonu, yön).
char temiz(char c)
{
    const auto b = static_cast<uint8_t>(c);
    return b >= 0x20 && b < 0x7F ? c : '?';
}

void temiz_yaz(const char* s, uint32_t boy)
{
    for (uint32_t i = 0; i < boy; i++) seri::yaz(temiz(s[i]));
}

void zaman_yaz(uint64_t ms)
{
    seri::yaz_sayi(ms / 1000);
    seri::yaz('.');
    seri::yaz(static_cast<char>('0' + ms % 1000 / 100));
    seri::yaz(static_cast<char>('0' + ms % 100 / 10));
    seri::yaz(static_cast<char>('0' + ms % 10));
    seri::yaz(" s");
}

const char* olay_adi(Olay o)
{
    switch (o) {
    case Olay::RootGiris: return "root-giris";
    case Olay::RootYanlis: return "root-yanlis";
    case Olay::RootCikis: return "root-cikis";
    case Olay::YetkiReddi: return "yetki-reddi";
    case Olay::CagriReddi: return "cagri-reddi";
    case Olay::DosyaReddi: return "dosya-reddi";
    case Olay::Cokme: return "cokme";
    case Olay::Sinama: return "sinama";
    }
    return "?";
}

void ek_yaz(const char* on, const Kayit& k)
{
    seri::yaz(on);
    temiz_yaz(k.ek, k.ek_boy);
    if (k.kesik) seri::yaz("...");
}

void satir_yaz(const Kayit& k)
{
    seri::yaz('#');
    seri::yaz_sayi(k.sira);
    seri::yaz(' ');
    zaman_yaz(k.ilk_ms);
    seri::yaz(' ');
    seri::yaz(olay_adi(k.olay));
    seri::yaz(" surec ");
    seri::yaz_sayi(k.surec);
    seri::yaz(" (");
    for (uint32_t i = 0; i < AD_AZAMI && k.ad[i]; i++) seri::yaz(temiz(k.ad[i]));
    seri::yaz(')');
    switch (k.olay) {
    case Olay::RootGiris: ek_yaz(" kaynak ", k); break;
    case Olay::RootYanlis:
        ek_yaz(" kaynak ", k);
        if (k.deger) seri::yaz(" satir siniri asildi");
        break;
    case Olay::RootCikis: break;
    case Olay::YetkiReddi: ek_yaz(" istenen ", k); break;
    case Olay::CagriReddi:
        seri::yaz(" cagri ");
        seri::yaz_sayi(k.deger);
        break;
    case Olay::DosyaReddi:
        seri::yaz(" cagri ");
        seri::yaz_sayi(k.deger);
        if (k.ek_boy) ek_yaz(" yol ", k);
        else seri::yaz(" yol okunamadi");
        break;
    case Olay::Cokme:
        seri::yaz(' ');
        seri::yaz(cokme::istisna_adi(k.deger));
        seri::yaz(" RIP ");
        seri::yaz_hex(k.deger2);
        break;
    case Olay::Sinama: ek_yaz(" yol ", k); break;
    }
    if (k.tekrar > 1) {
        seri::yaz(" x");
        seri::yaz_sayi(k.tekrar);
        seri::yaz(", son ");
        zaman_yaz(k.son_ms);
    }
    seri::yaz('\n');
}

} // namespace

void kaydet(Olay olay, uint64_t surec, const char* ad, uint64_t deger, uint64_t deger2, const char* ek, uint32_t ek_boy)
{
    cpu::KesmesizBolge bolge;
    ekle(ana, zaman::ms(), olay, surec, ad, deger, deger2, ek, ek_boy);
}

void listele()
{
    // Yazarken yeni olay gelirse karışmasın: anlık kopya üzerinden.
    static Halka kopya;
    {
        cpu::KesmesizBolge bolge;
        kopya = ana;
    }
    const uint64_t kayip = kopya.toplam > HALKA ? kopya.toplam - HALKA : 0;
    seri::yaz("denetim kaydi: ");
    seri::yaz_sayi(kopya.toplam);
    seri::yaz(" satir, ");
    seri::yaz_sayi(kayip);
    seri::yaz(" kayip (halka ");
    seri::yaz_sayi(HALKA);
    seri::yaz("); bellekte, yeniden acilista silinir\n");
    for (uint64_t s = kayip; s < kopya.toplam; s++) satir_yaz(kopya.k[s % HALKA]);
}

void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    static Halka h;
    h.toplam = 0;
    const auto son = [] (const Halka& x) -> const Kayit& { return x.k[(x.toplam - 1) % HALKA]; };

    ekle(h, 10, Olay::RootYanlis, 0, "kabuk", 0, 0, "seri", 4);
    ekle(h, 20, Olay::RootYanlis, 0, "kabuk", 0, 0, "seri", 4);
    sina(h.toplam == 1 && son(h).tekrar == 2 && son(h).ilk_ms == 10 && son(h).son_ms == 20, "denetim: ayni olay birlesmedi");
    ekle(h, 30, Olay::RootYanlis, 0, "kabuk", 0, 0, "klavye", 6);
    sina(h.toplam == 2, "denetim: farkli ek birlesti");
    // Kısa ek uzununun öneki: baytlar tutsa da boy farkı ayrı olaydır.
    ekle(h, 30, Olay::RootYanlis, 0, "kabuk", 0, 0, "klav", 4);
    sina(h.toplam == 3, "denetim: onek ek birlesti");
    ekle(h, 30, Olay::RootYanlis, 0, "kabuk", 1, 0, "klavye", 6);
    sina(h.toplam == 4, "denetim: farkli deger birlesti");
    ekle(h, 30, Olay::Cokme, 5, "a", 14, 1, nullptr, 0);
    ekle(h, 30, Olay::Cokme, 5, "a", 14, 2, nullptr, 0);
    sina(h.toplam == 6, "denetim: farkli deger2 birlesti");
    ekle(h, 30, Olay::Cokme, 6, "a", 14, 2, nullptr, 0);
    sina(h.toplam == 7, "denetim: farkli surec birlesti");
    ekle(h, 30, Olay::CagriReddi, 6, "a", 14, 2, nullptr, 0);
    sina(h.toplam == 8, "denetim: farkli olay birlesti");
    // Ek yoksa boyu sayılmaz; sınırdaki ek kesik değildir, bir fazlası kesiktir ve birleşmez.
    ekle(h, 30, Olay::RootCikis, 0, "kabuk", 0, 0, nullptr, 9);
    sina(son(h).ek_boy == 0 && !son(h).kesik, "denetim: eksiz kayda boy yazildi");
    static char uzun[EK_AZAMI + 1];
    for (auto& c : uzun) c = 'y';
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI);
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI);
    sina(son(h).ek_boy == EK_AZAMI && !son(h).kesik && son(h).tekrar == 2, "denetim: sinirdaki ek yanlis");
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI + 1);
    const uint64_t once = h.toplam;
    ekle(h, 40, Olay::DosyaReddi, 7, "rs", 3, 0, uzun, EK_AZAMI + 1);
    sina(son(h).kesik && son(h).ek_boy == EK_AZAMI && h.toplam == once + 1, "denetim: kesik ek birlesti");
    // Ad sınırda kesilir ve sonlanır.
    ekle(h, 50, Olay::Cokme, 8, "abcdefghijklmnopqrstu", 0, 0, nullptr, 0);
    sina(son(h).ad[AD_AZAMI - 1] == 0 && son(h).ad[AD_AZAMI - 2] == 'o', "denetim: ad sinirda kesilmedi");
    // Halka döner: sıra artmaya devam eder, en eski yer yenisine kalır.
    for (uint64_t i = 0; i < HALKA; i++) ekle(h, 60, Olay::CagriReddi, 9, "b", i, 0, nullptr, 0);
    sina(h.toplam > HALKA && son(h).sira == h.toplam && son(h).deger == HALKA - 1, "denetim: halka donmedi");
    sina(h.k[h.toplam % HALKA].sira == h.toplam - HALKA + 1, "denetim: en eski kayit yanlis");
    // Yeni ad eskisinin üstüne yazılır: daha uzun eski adın kuyruğu kalmamalı.
    bool kisa = true;
    for (const Kayit& k : h.k) kisa = kisa && k.ad[0] == 'b' && k.ad[1] == 0;
    sina(kisa, "denetim: ad sonlanmadi");
    // Sayaç dolunca taşmaz, yeni satır açılır.
    h.k[(h.toplam - 1) % HALKA].tekrar = 0xFFFFFFFFu;
    const uint64_t dolu = h.toplam;
    ekle(h, 70, Olay::CagriReddi, 9, "b", HALKA - 1, 0, nullptr, 0);
    sina(h.toplam == dolu + 1 && son(h).tekrar == 1, "denetim: tekrar sayaci tasti");
    sina(temiz('\x1B') == '?' && temiz('\n') == '?' && temiz(static_cast<char>(0xE2)) == '?' && temiz('\x7F') == '?' && temiz(' ') == ' ' && temiz('~') == '~', "denetim: temizleme yanlis");
    seri::yaz("denetim oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" kontrol gecti\n");
}

} // namespace denetim
