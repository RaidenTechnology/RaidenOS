#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

int adim;
void gerekli(bool iyi)
{
    adim++;
    if (iyi) return;
    yaz("dosya_sinama: adim ");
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

const char sabit[8] = "salt";
uint8_t buyuk[4096 * 64];
uint8_t geri[4096];
void izinsiz()
{
    const long t = ac("/betik/sayilar.rai", KIP_OKU);
    gerekli(t >= 0);
    char ilk[2];
    gerekli(dosya_oku(t, ilk, 2) == 2 && ilk[0] == '#');
    gerekli(dosya_yaz(t, "x", 1) == HATA_IZIN);
    gerekli(dosya_kapat(t) == 0);
    gerekli(dosya_kapat(t) == HATA_TANITICI);
    gerekli(dosya_oku(t, ilk, 1) == HATA_TANITICI);
    gerekli(dosya_oku(99, ilk, 1) == HATA_TANITICI);
    gerekli(ac("/veri/izinsiz", KIP_YAZ) == HATA_IZIN);
    gerekli(ac("/veri/izinsiz", KIP_EKLE) == HATA_IZIN);
    gerekli(ac("bozuk", KIP_YAZ) == HATA_IZIN);
    gerekli(sil("/veri") == HATA_IZIN);
    gerekli(dizin("/veri/izinsiz") == HATA_IZIN);
    gerekli(dosya_adlandir("/veri/izinsiz", 13, "x", 1) == HATA_IZIN);
    gerekli(dosya_tasi("/veri/izinsiz", 13, "/veri/x", 7) == HATA_IZIN);
    gerekli(dosya_ac(reinterpret_cast<const char*>(0xFFFF800000000000), 6, KIP_YAZ) == HATA_IZIN);
    gerekli(dosya_sil("/veri", 100000) == HATA_IZIN);
    gerekli(ac("/yok", KIP_OKU) == HATA_YOK);
    gerekli(ac("/betik", KIP_OKU) == HATA_DIZIN);
    gerekli(ac("betik/sayilar.rai", KIP_OKU) == HATA_DEGER);
    gerekli(ac("/betik/../betik/sayilar.rai", KIP_OKU) == HATA_DEGER);
    gerekli(ac("/betik/sayilar.rai", 3) == HATA_IZIN);
    gerekli(dosya_ac("/betik/sayilar.rai\0x", 20, KIP_OKU) == HATA_DEGER);
    gerekli(dosya_ac("/betik", 0, KIP_OKU) == HATA_DEGER);
    gerekli(dosya_ac("/betik", 100000, KIP_OKU) == HATA_DEGER);
    constexpr uint64_t CEKIRDEK = 0xFFFF800000000000;
    gerekli(dosya_ac(reinterpret_cast<const char*>(CEKIRDEK), 6, KIP_OKU) == HATA_ADRES);
    gerekli(dosya_ac(reinterpret_cast<const char*>(16), 6, KIP_OKU) == HATA_ADRES);
    const long o = ac("/betik/sayilar.rai", KIP_OKU);
    gerekli(o >= 0);
    gerekli(dosya_oku(o, reinterpret_cast<void*>(CEKIRDEK), 16) == HATA_ADRES);
    gerekli(dosya_oku(o, const_cast<char*>(sabit), 1) == HATA_ADRES);
    gerekli(dosya_oku(o, geri, 4097) == HATA_DEGER);
    DizinGirdisi* const kotu = reinterpret_cast<DizinGirdisi*>(CEKIRDEK);
    gerekli(dosya_bilgi("/betik", 6, kotu) == HATA_ADRES);
    gerekli(dizin_oku("/betik", 6, 0, kotu) == HATA_ADRES);
    gerekli(dizin_oku("/betik", 6, 0, reinterpret_cast<DizinGirdisi*>(const_cast<char*>(sabit))) == HATA_ADRES);
    gerekli(bulundu("/", "betik") && bulundu("/", "veri") && bulundu("/betik", "sayilar.rai") && !bulundu("/betik", "yok"));
    DizinGirdisi g;
    gerekli(dosya_bilgi("/betik/sayilar.rai", 18, &g) == 0 && g.boy > 100 && !g.dizin && g.salt_okunur);
    gerekli(dosya_bilgi("/veri", 5, &g) == 0 && g.dizin && !g.salt_okunur);
    gerekli(dosya_bilgi("/yok", 4, &g) == HATA_YOK);
    gerekli(dizin_oku("/yok", 4, 0, &g) == HATA_YOK);
    long acik[DOSYA_TANITICI_AZAMI - 1];
    for (auto& a : acik) {
        a = ac("/betik/sayilar.rai", KIP_OKU);
        gerekli(a >= 0);
    }
    gerekli(ac("/betik/sayilar.rai", KIP_OKU) == HATA_MESGUL);
    for (auto a : acik) gerekli(dosya_kapat(a) == 0);
    gerekli(dosya_oku(o, ilk, 1) == 1);
    gerekli(dosya_kapat(o) == 0);
    yaz("dosya_sinama: izinsiz tamam\n");
}
void yazma()
{
    gerekli(ac("/betik/sayilar.rai", KIP_YAZ) == HATA_IZIN);
    gerekli(sil("/betik/sayilar.rai") == HATA_IZIN);
    gerekli(ac("/betik/yeni", KIP_YAZ) == HATA_IZIN);
    gerekli(dizin("/betik/yeni") == HATA_IZIN);
    gerekli(sil("/") == HATA_IZIN);
    gerekli(ac("/betik/sayilar.rai", 3) == HATA_DEGER);
    long t = ac("/veri/a", KIP_YAZ);
    gerekli(t >= 0);
    char kisa[16];
    gerekli(dosya_oku(t, kisa, 1) == HATA_IZIN);
    gerekli(ac("/veri/a", KIP_OKU) == HATA_MESGUL);
    gerekli(sil("/veri/a") == HATA_MESGUL);
    gerekli(dosya_yaz(t, "merhaba", 7) == 7);
    gerekli(dosya_yaz(reinterpret_cast<long>(t), reinterpret_cast<const void*>(0xFFFF800000000000), 4) == HATA_ADRES);
    gerekli(dosya_yaz(t, buyuk, 4097) == HATA_DEGER);
    gerekli(dosya_kapat(t) == 0);
    t = ac("/veri/a", KIP_EKLE);
    gerekli(dosya_yaz(t, " dunya", 6) == 6);
    gerekli(dosya_kapat(t) == 0);
    t = ac("/veri/a", KIP_OKU);
    const long ikinci = ac("/veri/a", KIP_OKU);
    gerekli(t >= 0 && ikinci >= 0 && t != ikinci);
    gerekli(ac("/veri/a", KIP_YAZ) == HATA_MESGUL);
    gerekli(dosya_oku(t, kisa, sizeof kisa) == 13 && kisa[0] == 'm' && kisa[7] == ' ' && kisa[12] == 'a');
    gerekli(dosya_oku(ikinci, kisa, 3) == 3 && kisa[0] == 'm');
    gerekli(dosya_oku(t, kisa, sizeof kisa) == 0);
    gerekli(dosya_konum(t, 8) == 0 && dosya_oku(t, kisa, 2) == 2 && kisa[0] == 'd' && kisa[1] == 'u');
    gerekli(dosya_konum(t, 0) == 0 && dosya_oku(t, kisa, 1) == 1 && kisa[0] == 'm');
    gerekli(dosya_konum(t, 13) == 0 && dosya_oku(t, kisa, 1) == 0);
    gerekli(dosya_konum(t, 0xFFFFFFFFFFFFFFFFull) == 0 && dosya_oku(t, kisa, 1) == 0);
    gerekli(dosya_oku(ikinci, kisa, 1) == 1 && kisa[0] == 'h');
    gerekli(dosya_konum(99, 0) == HATA_TANITICI);
    gerekli(dosya_kapat(t) == 0 && dosya_kapat(ikinci) == 0);
    gerekli(dosya_konum(t, 0) == HATA_TANITICI);
    t = ac("/veri/a", KIP_EKLE);
    gerekli(dosya_konum(t, 0) == HATA_IZIN);
    gerekli(dosya_kapat(t) == 0);
    t = ac("/veri/a", KIP_YAZ);
    gerekli(dosya_kapat(t) == 0);
    DizinGirdisi g;
    gerekli(dosya_bilgi("/veri/a", 7, &g) == 0 && g.boy == 0);
    constexpr uint64_t CEKIRDEK_ADRES = 0xFFFF800000000000;
    gerekli(dosya_adlandir("/veri/a", 7, "b", 0) == HATA_DEGER && dosya_adlandir("/veri/a", 7, reinterpret_cast<const char*>(buyuk), AD_AZAMI) == HATA_DEGER);
    gerekli(dosya_adlandir("/veri/a", 7, reinterpret_cast<const char*>(buyuk), 4096) == HATA_DEGER);
    gerekli(dosya_adlandir("/veri/a", 7, "a\0b", 3) == HATA_DEGER && dosya_adlandir("/veri/a", 7, "x/y", 3) == HATA_DEGER);
    gerekli(dosya_adlandir("/veri/a", 7, reinterpret_cast<const char*>(CEKIRDEK_ADRES), 1) == HATA_ADRES);
    gerekli(dosya_adlandir(reinterpret_cast<const char*>(CEKIRDEK_ADRES), 7, "b", 1) == HATA_ADRES);
    gerekli(dosya_adlandir("/veri/a", 7, "b", 1) == 0 && dosya_bilgi("/veri/b", 7, &g) == 0 && ac("/veri/a", KIP_OKU) == HATA_YOK);
    gerekli(dosya_adlandir("/veri/b", 7, "a", 1) == 0 && dosya_bilgi("/veri/a", 7, &g) == 0);
    gerekli(dosya_tasi("/veri/a", 7, reinterpret_cast<const char*>(CEKIRDEK_ADRES), 7) == HATA_ADRES && dosya_tasi(reinterpret_cast<const char*>(CEKIRDEK_ADRES), 7, "/veri/b", 7) == HATA_ADRES);
    gerekli(dosya_tasi("/veri/a", 7, "/veri/b", 0) == HATA_DEGER && dosya_tasi("/veri/a", 7, "veri/b", 6) == HATA_DEGER && dosya_tasi("/veri/a", 7, "/veri/b\0", 8) == HATA_DEGER);
    gerekli(dizin("/veri/t") == 0 && dosya_tasi("/veri/a", 7, "/veri/t/a", 9) == 0 && dosya_bilgi("/veri/t/a", 9, &g) == 0 && ac("/veri/a", KIP_OKU) == HATA_YOK);
    gerekli(dosya_tasi("/veri/t", 7, "/veri/t/a/x", 11) == HATA_DIZIN_DEGIL && dosya_tasi("/veri/t", 7, "/veri/t/u", 9) == HATA_DEGER && dosya_tasi("/veri/t", 7, "/betik/t", 8) == HATA_IZIN);
    gerekli(dosya_tasi("/veri/t", 7, "/veri/u", 7) == 0 && dosya_tasi("/veri/u/a", 9, "/veri/a", 7) == 0 && sil("/veri/u") == 0);
    gerekli(sil("/veri/a") == 0 && sil("/veri/a") == HATA_YOK);
    gerekli(dizin("/veri/d") == 0 && dizin("/veri/d") == HATA_VAR && dizin("/veri/y/z") == HATA_YOK);
    t = ac("/veri/d/\xC4\x9F.txt", KIP_YAZ);
    gerekli(t >= 0 && dosya_kapat(t) == 0 && bulundu("/veri/d", "\xC4\x9F.txt"));
    gerekli(sil("/veri/d") == HATA_DOLU);
    gerekli(sil("/veri/d/\xC4\x9F.txt") == 0 && sil("/veri/d") == 0);
    for (uint64_t i = 0; i < sizeof buyuk; i++) buyuk[i] = static_cast<uint8_t>(i * 31 + (i >> 9));
    t = ac("/veri/buyuk", KIP_YAZ);
    gerekli(t >= 0);
    for (uint64_t i = 0; i < sizeof buyuk; i += 4096) gerekli(dosya_yaz(t, buyuk + i, 4096) == 4096);
    gerekli(dosya_kapat(t) == 0);
    t = ac("/veri/buyuk", KIP_OKU);
    uint64_t okunan = 0;
    bool ayni_mi = true;
    for (;;) {
        const long n = dosya_oku(t, geri, 777 + okunan % 3000);
        if (n <= 0) break;
        for (long i = 0; i < n; i++) ayni_mi = ayni_mi && geri[i] == buyuk[okunan + static_cast<uint64_t>(i)];
        okunan += static_cast<uint64_t>(n);
    }
    gerekli(ayni_mi && okunan == sizeof buyuk);
    gerekli(dosya_kapat(t) == 0 && sil("/veri/buyuk") == 0);
    t = ac("/veri/sinir", KIP_YAZ);
    uint64_t toplam = 0;
    long r;
    while ((r = dosya_yaz(t, buyuk, 4096)) > 0) toplam += static_cast<uint64_t>(r);
    gerekli(r == HATA_YER && toplam == 16 * 1024 * 1024);
    gerekli(dosya_kapat(t) == 0 && sil("/veri/sinir") == 0);
    yaz("dosya_sinama: yazma tamam\n");
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc == 1) {
        izinsiz();
    } else if (ayni(argv[1], "yaz")) {
        yazma();
    } else if (ayni(argv[1], "tut")) {
        gerekli(ac(argc > 2 ? argv[2] : "/veri/kilit", KIP_YAZ) >= 0);
        yaz("dosya_sinama: kilit tutuluyor\n");
        for (;;) uyu(1000);
    } else {
        const long t = ac("/veri/kilit", KIP_YAZ);
        gerekli(t >= 0);
        gerekli(dosya_kapat(t) == 0 && sil("/veri/kilit") == 0);
        yaz("dosya_sinama: kilit birakilmis\n");
    }
    return 0;
}
