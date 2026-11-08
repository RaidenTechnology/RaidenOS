#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

int adim;
void gerekli(bool iyi)
{
    adim++;
    if (iyi) return;
    yaz("disk_sinama: adim ");
    yaz_sayi(static_cast<uint64_t>(adim));
    yaz(" yanlis\n");
    cikis(adim);
}
long ac(const char* y, uint64_t kip) { return dosya_ac(y, uzunluk(y), kip); }
long sil(const char* y) { return dosya_sil(y, uzunluk(y)); }
long dizin(const char* y) { return dizin_olustur(y, uzunluk(y)); }
bool bulundu(const char* dizin_yolu, const char* ad)
{
    DizinGirdisi g;
    for (uint64_t i = 0; dizin_oku(dizin_yolu, uzunluk(dizin_yolu), i, &g) == 1; i++)
        if (ayni(g.ad, ad)) return true;
    return false;
}
uint8_t desen(uint64_t i) { return static_cast<uint8_t>(i * 31 + (i >> 9) + 0x5A); }

constexpr uint64_t DOSYA_BOY = 100000;
const char* const TURKCE = "/disk/rapor/Türkçe Günlük Dosyası.txt";
uint8_t tampon[4096];
bool icerik_dogru(long t, uint64_t beklenen)
{
    uint64_t okunan = 0;
    for (;;) {
        const long n = dosya_oku(t, tampon, 777 + okunan % 3000);
        if (n < 0) return false;
        if (!n) break;
        for (long i = 0; i < n; i++)
            if (tampon[i] != desen(okunan + static_cast<uint64_t>(i))) return false;
        okunan += static_cast<uint64_t>(n);
    }
    return okunan == beklenen;
}
void ev_dosyasi()
{
    const long t = ac("/disk/Ev Sahibi Dosyası ğüş.txt", KIP_OKU);
    gerekli(t >= 0);
    uint8_t b[64];
    const char* const beklenen = "ev sahibi yazdi: RaidenOS okudu";
    const long n = dosya_oku(t, b, sizeof b);
    gerekli(n == static_cast<long>(uzunluk(beklenen)));
    for (long i = 0; i < n; i++) gerekli(b[i] == static_cast<uint8_t>(beklenen[i]));
    gerekli(dosya_kapat(t) == 0);
    gerekli(bulundu("/disk", "Ev Sahibi Dosyası ğüş.txt"));
}
void izinsiz()
{
    ev_dosyasi();
    gerekli(ac("/disk/izinsiz", KIP_YAZ) == HATA_IZIN);
    gerekli(ac("/disk/Ev Sahibi Dosyası ğüş.txt", KIP_EKLE) == HATA_IZIN);
    gerekli(sil("/disk/Ev Sahibi Dosyası ğüş.txt") == HATA_IZIN);
    gerekli(dizin("/disk/izinsiz") == HATA_IZIN);
    gerekli(bulundu("/", "disk"));
    yaz("disk_sinama: izinsiz tamam\n");
}
void yazma()
{
    long t_on;
    ev_dosyasi();
    gerekli(dizin("/disk/rapor") == 0);
    gerekli(dizin("/disk/rapor") == HATA_VAR);
    gerekli(ac("/disk", KIP_OKU) == HATA_DIZIN);
    gerekli(sil("/disk") == HATA_IZIN);
    gerekli(dizin("/disk") == HATA_VAR);
    gerekli(ac("/disk/../veri/x", KIP_YAZ) == HATA_DEGER && ac("/disk//a", KIP_YAZ) == HATA_DEGER);
    gerekli(ac("/disk/yok/a", KIP_YAZ) == HATA_YOK);
    gerekli(ac("/diskler", KIP_OKU) == HATA_YOK);
    t_on = ac("/diskler", KIP_YAZ);
    gerekli(t_on >= 0 && dosya_kapat(t_on) == 0);
    gerekli(bulundu("/", "diskler") && !bulundu("/disk", "ler") && sil("/diskler") == 0);
    long t = ac(TURKCE, KIP_YAZ);
    gerekli(t >= 0);
    gerekli(ac(TURKCE, KIP_OKU) == HATA_MESGUL);
    gerekli(ac(TURKCE, KIP_YAZ) == HATA_MESGUL);
    gerekli(sil(TURKCE) == HATA_MESGUL);
    for (uint64_t i = 0; i < sizeof tampon; i++) tampon[i] = desen(i);
    gerekli(dosya_yaz(t, tampon, sizeof tampon) == sizeof tampon);
    gerekli(dosya_kapat(t) == 0);
    t = ac(TURKCE, KIP_EKLE);
    gerekli(t >= 0);
    for (uint64_t k = sizeof tampon; k < DOSYA_BOY; k += sizeof tampon) {
        const uint64_t n = DOSYA_BOY - k < sizeof tampon ? DOSYA_BOY - k : sizeof tampon;
        for (uint64_t i = 0; i < n; i++) tampon[i] = desen(k + i);
        gerekli(dosya_yaz(t, tampon, n) == static_cast<long>(n));
    }
    gerekli(dosya_kapat(t) == 0);
    const long o1 = ac(TURKCE, KIP_OKU), o2 = ac(TURKCE, KIP_OKU);
    gerekli(o1 >= 0 && o2 >= 0);
    gerekli(ac(TURKCE, KIP_EKLE) == HATA_MESGUL);
    gerekli(icerik_dogru(o1, DOSYA_BOY));
    gerekli(dosya_kapat(o1) == 0 && dosya_kapat(o2) == 0);
    DizinGirdisi g;
    gerekli(dosya_bilgi(TURKCE, uzunluk(TURKCE), &g) == 0 && g.boy == DOSYA_BOY && !g.dizin);
    gerekli(bulundu("/disk/rapor", "Türkçe Günlük Dosyası.txt"));
    gerekli(sil("/disk/rapor") == HATA_DOLU);
    gerekli(dizin("/disk/gecici") == 0);
    t = ac("/disk/gecici/uzun bir dosya adi ile silinecek.bin", KIP_YAZ);
    gerekli(t >= 0 && dosya_yaz(t, tampon, sizeof tampon) == sizeof tampon && dosya_kapat(t) == 0);
    gerekli(sil("/disk/gecici/uzun bir dosya adi ile silinecek.bin") == 0);
    gerekli(sil("/disk/gecici") == 0);
    gerekli(!bulundu("/disk", "gecici"));
    t = ac("/disk/kirpilan", KIP_YAZ);
    gerekli(t >= 0 && dosya_yaz(t, tampon, sizeof tampon) == sizeof tampon && dosya_kapat(t) == 0);
    t = ac("/disk/kirpilan", KIP_YAZ);
    gerekli(t >= 0 && dosya_yaz(t, "kisa", 4) == 4 && dosya_kapat(t) == 0);
    yaz("disk_sinama: yazma tamam\n");
}
void okuma()
{
    ev_dosyasi();
    long t = ac(TURKCE, KIP_OKU);
    gerekli(t >= 0);
    gerekli(icerik_dogru(t, DOSYA_BOY));
    gerekli(dosya_kapat(t) == 0);
    t = ac("/disk/kirpilan", KIP_OKU);
    uint8_t b[8];
    gerekli(t >= 0 && dosya_oku(t, b, sizeof b) == 4 && b[0] == 'k' && b[3] == 'a' && dosya_kapat(t) == 0);
    gerekli(!bulundu("/disk", "gecici"));
    yaz("disk_sinama: okuma tamam\n");
}
void salt_okunur()
{
    ev_dosyasi();
    gerekli(ac("/disk/yeni", KIP_YAZ) == HATA_IZIN);
    gerekli(ac("/disk/Ev Sahibi Dosyası ğüş.txt", KIP_EKLE) == HATA_IZIN);
    gerekli(ac("/disk/Ev Sahibi Dosyası ğüş.txt", KIP_YAZ) == HATA_IZIN);
    gerekli(sil("/disk/Ev Sahibi Dosyası ğüş.txt") == HATA_IZIN);
    gerekli(dizin("/disk/d") == HATA_IZIN);
    DizinGirdisi g;
    const char* const y = "/disk/Ev Sahibi Dosyası ğüş.txt";
    gerekli(dosya_bilgi(y, uzunluk(y), &g) == 0 && g.salt_okunur);
    yaz("disk_sinama: salt okunur tamam\n");
}
void paralel(const char* harf)
{
    char yol[] = "/disk/par-x";
    yol[10] = harf[0];
    const uint8_t tohum = static_cast<uint8_t>(harf[0]);
    long t = ac(yol, KIP_YAZ);
    gerekli(t >= 0);
    for (uint64_t k = 0; k < 40; k++) {
        for (uint64_t i = 0; i < sizeof tampon; i++) tampon[i] = static_cast<uint8_t>(tohum + k + i);
        gerekli(dosya_yaz(t, tampon, sizeof tampon) == sizeof tampon);
    }
    gerekli(dosya_kapat(t) == 0);
    t = ac(yol, KIP_OKU);
    gerekli(t >= 0);
    for (uint64_t k = 0; k < 40; k++) {
        gerekli(dosya_oku(t, tampon, sizeof tampon) == sizeof tampon);
        for (uint64_t i = 0; i < sizeof tampon; i++) gerekli(tampon[i] == static_cast<uint8_t>(tohum + k + i));
    }
    gerekli(dosya_kapat(t) == 0);
    constexpr uint64_t YARIS = 30, YARIS_BOY = 600;
    char ad[] = "/disk/yarisma-x-00";
    ad[14] = harf[0];
    const auto numarala = [&](uint64_t n) {
        ad[16] = static_cast<char>('0' + n / 10);
        ad[17] = static_cast<char>('0' + n % 10);
    };
    for (uint64_t n = 0; n < YARIS; n++) {
        numarala(n);
        for (uint64_t i = 0; i < YARIS_BOY; i++) tampon[i] = static_cast<uint8_t>(tohum + n + i);
        t = ac(ad, KIP_YAZ);
        gerekli(t >= 0 && dosya_yaz(t, tampon, YARIS_BOY) == static_cast<long>(YARIS_BOY) && dosya_kapat(t) == 0);
    }
    for (uint64_t n = 0; n < YARIS; n++) {
        numarala(n);
        t = ac(ad, KIP_OKU);
        gerekli(t >= 0 && dosya_oku(t, tampon, sizeof tampon) == static_cast<long>(YARIS_BOY));
        for (uint64_t i = 0; i < YARIS_BOY; i++) gerekli(tampon[i] == static_cast<uint8_t>(tohum + n + i));
        gerekli(dosya_kapat(t) == 0 && sil(ad) == 0);
    }
    yaz("disk_sinama: paralel tamam ");
    yaz(harf);
    yaz("\n");
}
void denetim_korumasi()
{
    const char* const yollar[] = {"/disk/denetim.kayit", "/disk/DENETIM.KAYIT"};
    for (const char* y : yollar) {
        gerekli(ac(y, KIP_YAZ) == HATA_IZIN);
        gerekli(ac(y, KIP_EKLE) == HATA_IZIN);
        gerekli(ac(y, KIP_OKU) == HATA_IZIN);
        gerekli(sil(y) == HATA_IZIN);
    }
    yaz("disk_sinama: denetim korumasi tamam\n");
}
void sel()
{
    char y[] = "/disk/sel-000";
    for (uint64_t n = 0; n < 400; n++) {
        y[10] = static_cast<char>('0' + n / 100);
        y[11] = static_cast<char>('0' + n / 10 % 10);
        y[12] = static_cast<char>('0' + n % 10);
        gerekli(ac(y, KIP_YAZ) == HATA_IZIN);
    }
    yaz("disk_sinama: sel tamam\n");
}
void denetim_okuma()
{
    const char* const y = "/disk/denetim.kayit";
    const long t = ac(y, KIP_OKU);
    gerekli(t >= 0 && dosya_oku(t, tampon, 3) == 3);
    gerekli(tampon[0] == 'R' && tampon[1] == '1' && tampon[2] == '|');
    gerekli(dosya_kapat(t) == 0);
    gerekli(ac(y, KIP_EKLE) == HATA_IZIN && sil(y) == HATA_IZIN);
    yaz("disk_sinama: denetim okuma tamam\n");
}
void dolu()
{
    long t = ac("/disk/dolu.bin", KIP_YAZ);
    gerekli(t >= 0);
    for (uint64_t i = 0; i < sizeof tampon; i++) tampon[i] = desen(i);
    gerekli(dosya_yaz(t, tampon, 100) == 100);
    uint64_t toplam = 100;
    long r;
    while ((r = dosya_yaz(t, tampon, sizeof tampon)) == static_cast<long>(sizeof tampon)) toplam += sizeof tampon;
    gerekli(r > 0 && r < static_cast<long>(sizeof tampon));
    toplam += static_cast<uint64_t>(r);
    gerekli(toplam % 512 == 0);
    gerekli(dosya_yaz(t, tampon, 1) == HATA_YER);
    gerekli(dosya_kapat(t) == 0);
    t = ac("/disk/dolu.bin", KIP_OKU);
    gerekli(t >= 0);
    uint64_t okunan = 0;
    long n;
    while ((n = dosya_oku(t, tampon, sizeof tampon)) > 0) okunan += static_cast<uint64_t>(n);
    gerekli(n == 0 && okunan == toplam);
    gerekli(dosya_kapat(t) == 0 && sil("/disk/dolu.bin") == 0);
    t = ac("/disk/dolu2.bin", KIP_YAZ);
    gerekli(t >= 0 && dosya_yaz(t, tampon, 512) == 512 && dosya_kapat(t) == 0);
    yaz("disk_sinama: dolu tamam\n");
}
void bozuk()
{
    DizinGirdisi g;
    for (uint64_t i = 0; i < 64; i++) {
        if (dizin_oku("/disk", 5, i, &g) != 1) break;
        char yol[80] = "/disk/";
        uint64_t n = 6;
        for (uint64_t j = 0; g.ad[j] && n < sizeof yol - 1; j++) yol[n++] = g.ad[j];
        const long t = dosya_ac(yol, n, KIP_OKU);
        if (t >= 0) {
            while (dosya_oku(t, tampon, sizeof tampon) > 0) {}
            dosya_kapat(t);
        }
    }
    const long b = ac("/disk/Ev Sahibi.txt", KIP_OKU);
    gerekli(b >= 0);
    gerekli(dosya_oku(b, tampon, sizeof tampon) == 512);
    gerekli(dosya_oku(b, tampon, sizeof tampon) == HATA_GC);
    gerekli(dosya_kapat(b) == 0);
    const long t = ac("/disk/bozuk-diskte-yeni.txt", KIP_YAZ);
    if (t >= 0) {
        dosya_yaz(t, tampon, sizeof tampon);
        dosya_kapat(t);
    }
    dizin("/disk/bozuk-diskte-dizin");
    sil("/disk/bozuk-diskte-yeni.txt");
    yaz("disk_sinama: bozuk disk dondu\n");
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc == 1) {
        izinsiz();
    } else if (ayni(argv[1], "yaz")) {
        yazma();
    } else if (ayni(argv[1], "oku")) {
        okuma();
    } else if (ayni(argv[1], "paralel") && argc == 3) {
        paralel(argv[2]);
    } else if (ayni(argv[1], "dolu")) {
        dolu();
    } else if (ayni(argv[1], "sel")) {
        sel();
    } else if (ayni(argv[1], "denetim")) {
        denetim_korumasi();
    } else if (ayni(argv[1], "denetim_oku")) {
        denetim_okuma();
    } else if (ayni(argv[1], "ro")) {
        salt_okunur();
    } else if (ayni(argv[1], "bozuk")) {
        bozuk();
    } else if (ayni(argv[1], "tut")) {
        gerekli(ac("/disk/kilit", KIP_YAZ) >= 0);
        yaz("disk_sinama: kilit tutuluyor\n");
        for (;;) uyu(1000);
    } else {
        const long t = ac("/disk/kilit", KIP_YAZ);
        gerekli(t >= 0);
        gerekli(dosya_kapat(t) == 0 && sil("/disk/kilit") == 0);
        yaz("disk_sinama: kilit birakilmis\n");
    }
    return 0;
}
