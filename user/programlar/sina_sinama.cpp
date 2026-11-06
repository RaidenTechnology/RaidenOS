// SYS_SINA'nın sınaması. Varsayılan kip `calistir +sina +yaz sina_sinama` ister; hedef
// /betik/sinahedef.rai'dir. "izinsiz" izin olmadan reddi, "ic" hedef olarak koşturulunca
// izinsizliğini ve girdisini, "bekle" öldürülen bekleyenin hedefini de götürdüğünü sınar.
// Çıkış kodu tutmayan adımın numarası.
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr char HEDEF[] = "/betik/sinahedef.rai";
constexpr uint64_t CEKIRDEK = 0xFFFF800000000000;

SinamaSonucu sonuc;

uint64_t uzunluk(const char* s)
{
    uint64_t n = 0;
    while (s[n]) n++;
    return n;
}

long sina_yol(const char* yol, uint64_t yol_boy, const char* girdi, uint64_t ms = 2000, const char* arg = nullptr, uint64_t arg_boy = 0)
{
    const SinamaIstegi i{yol, yol_boy, arg, arg_boy, girdi, uzunluk(girdi), ms};
    return sina(&i, &sonuc);
}

long hedef(const char* girdi, uint64_t ms = 2000, const char* arg = nullptr, uint64_t arg_boy = 0)
{
    return sina_yol(HEDEF, sizeof HEDEF - 1, girdi, ms, arg, arg_boy);
}

bool ayni_bayt(const char* a, const char* b, uint64_t n)
{
    for (uint64_t i = 0; i < n; i++)
        if (a[i] != b[i]) return false;
    return true;
}

bool cikti_bu(const char* beklenen)
{
    const uint64_t n = uzunluk(beklenen);
    if (sonuc.cikti_boy != n) return false;
    for (uint64_t i = 0; i < n; i++)
        if (sonuc.cikti[i] != beklenen[i]) return false;
    return true;
}

bool cikti_sonu(const char* son)
{
    const uint64_t n = uzunluk(son);
    if (sonuc.cikti_boy < n) return false;
    for (uint64_t i = 0; i < n; i++)
        if (sonuc.cikti[sonuc.cikti_boy - n + i] != son[i]) return false;
    return true;
}

long izinsiz()
{
    if (yetenekler() != 0) return 1;
    // İzin her şeyden önce: kötü işaretçi de aynı cevabı alır.
    if (sina(nullptr, nullptr) != HATA_IZIN) return 2;
    if (hedef("yaz\n") != HATA_IZIN) return 3;
    return 0;
}

// Hedef olarak: izni yok, terminali yok, girdisi verilen.
long ic()
{
    if (yetenekler() != 0) return 1;
    if (sina(nullptr, nullptr) != HATA_IZIN) return 2;
    char satir[64];
    // Tampon satırdan kısaysa satır bölünür, taşmaz.
    if (satir_oku(satir, 3) != 3 || !ayni_bayt(satir, "mer", 3)) return 3;
    if (satir_oku(satir, sizeof satir) != 5 || !ayni_bayt(satir, "haba\n", 5)) return 6;
    // Satır sonsuz son parça da gelir, sonra girdi biter.
    if (satir_oku(satir, sizeof satir) != 3 || !ayni_bayt(satir, "son", 3)) return 4;
    if (satir_oku(satir, sizeof satir) != 0) return 5;
    return 42;
}

// Kabuk hedefi öldürürse sonuç OLDURULDU; bekleyeni öldürürse hedef de ölür.
long bekle()
{
    if (hedef("dongu\n", SINAMA_SURE_AZAMI) == 0 && sonuc.durum == SINAMA_OLDURULDU) return 0;
    return 1;
}

} // namespace

extern "C" long ana(long argc, char** argv)
{
    if (argc == 2 && ayni(argv[1], "izinsiz")) return izinsiz();
    if (argc == 2 && ayni(argv[1], "ic")) return ic();
    if (argc == 2 && ayni(argv[1], "bekle")) return bekle();
    if (argc != 1) return 99;
    if (yetenekler() != (YET_SINA | YET_YAZ)) return 1;

    // Kötü işaretçi ve sınır dışı değerler hedef başlamadan reddedilir.
    const SinamaIstegi iyi{HEDEF, sizeof HEDEF - 1, nullptr, 0, "", 0, 100};
    if (sina(nullptr, &sonuc) != HATA_ADRES) return 2;
    if (sina(reinterpret_cast<const SinamaIstegi*>(CEKIRDEK), &sonuc) != HATA_ADRES) return 3;
    if (sina(&iyi, nullptr) != HATA_ADRES) return 4;
    if (sina(&iyi, reinterpret_cast<SinamaSonucu*>(CEKIRDEK)) != HATA_ADRES) return 5;
    if (hedef("", 0) != HATA_DEGER) return 6;
    if (hedef("", SINAMA_SURE_AZAMI + 1) != HATA_DEGER) return 7;
    {
        SinamaIstegi i = iyi;
        i.girdi_boy = GIRIS_CIKIS_AZAMI + 1;
        if (sina(&i, &sonuc) != HATA_DEGER) return 8;
        i = iyi;
        i.arg_boy = SINAMA_ARG_AZAMI + 1;
        if (sina(&i, &sonuc) != HATA_DEGER) return 9;
        i = iyi;
        i.girdi = reinterpret_cast<const char*>(CEKIRDEK);
        i.girdi_boy = 1;
        if (sina(&i, &sonuc) != HATA_ADRES) return 10;
        i = iyi;
        i.arg = reinterpret_cast<const char*>(CEKIRDEK);
        i.arg_boy = 1;
        if (sina(&i, &sonuc) != HATA_ADRES) return 11;
    }

    // Hedef: yalnız var olan .rai ya da /prog'daki gömülü program.
    if (sina_yol("/yok/x.rai", 10, "") != HATA_YOK) return 12;
    if (sina_yol("/prog/yok", 9, "") != HATA_YOK) return 13;
    if (sina_yol("/prog", 5, "") != HATA_DIZIN) return 14;
    // Yolda sıfır bayt: dosya katmanı sıfırda durur, yol başka bir hedefe kısalmasın.
    if (sina_yol("/betik/sinahedef.rai\0x", 22, "") != HATA_DEGER) return 15;
    if (sina_yol("/betik/sinahedef.rai\0.rai", 25, "") != HATA_DEGER) return 15;
    if (sina_yol("/prog/merhaba\0x", 15, "") != HATA_DEGER) return 15;
    if (sina_yol("", 0, "") != HATA_DEGER) return 16;
    const long t = dosya_ac("/veri/sina.txt", 14, KIP_YAZ);
    if (t < 0 || dosya_yaz(t, "print(1)\n", 9) != 9 || dosya_kapat(t) != 0) return 17;
    if (sina_yol("/veri/sina.txt", 14, "") != HATA_DEGER) return 18;

    // Argümanlar sıfırla biter; en çok SINAMA_ARG_ADET.
    if (hedef("yaz\n", 2000, "a", 1) != HATA_DEGER) return 19;
    if (hedef("yaz\n", 2000, "1\0" "2\0" "3\0" "4\0" "5\0" "6\0" "7\0" "8\0", 16) != HATA_DEGER) return 20;
    if (hedef("cik\n0\n", 2000, "1\0" "2\0" "3\0" "4\0" "5\0" "6\0" "7\0", 14) != 0 || sonuc.durum != SINAMA_BITTI) return 21;

    // Hedef girdiyi, argümanları görür; +sina ve +yaz geçmez.
    if (hedef("yaz\nbir\niki", 2000, "a\0b c\0", 6) != 0) return 22;
    if (sonuc.durum != SINAMA_BITTI || sonuc.cikis_kodu != 0) return 23;
    if (!cikti_bu("girdi: bir\ngirdi: iki\narg: [a]\narg: [b c]\nyetenek: []\n")) return 24;
    if (sonuc.cikti_toplam != sonuc.cikti_boy) return 25;

    if (hedef("cik\n7\n") != 0 || sonuc.durum != SINAMA_BITTI || sonuc.cikis_kodu != 7) return 26;

    if (hedef("dongu\n", 300) != 0 || sonuc.durum != SINAMA_ZAMAN_ASIMI) return 27;
    if (sonuc.sure_ms < 300 || sonuc.sure_ms > 2000) return 28;

    // Yakalanmamış hata: rs 1 ile çıkar, tanı çıktının sonundadır.
    if (hedef("hata\n") != 0 || sonuc.durum != SINAMA_BITTI || sonuc.cikis_kodu != 1) return 29;
    if (!cikti_sonu("1 hata\n")) return 30;

    if (hedef("sina\n") != 0 || !cikti_bu("sina: sys.sina: /betik/sinahedef.rai: izin yok\n")) return 31;

    // Uzun çıktının yalnız sonu döner.
    if (hedef("uzun\n") != 0 || sonuc.cikti_toplam <= SINAMA_CIKTI || sonuc.cikti_boy != SINAMA_CIKTI) return 32;
    if (!cikti_sonu("satir 98\nsatir 99\n")) return 33;

    // Gömülü program: çöker, istisna ve RIP döner; sistem ayakta.
    // Salt okunur sayfaya kullanıcı yazması: hata kodu var + yazma + kullanıcı.
    if (sina_yol("/prog/rodata_yaz", 16, "") != 0 || sonuc.durum != SINAMA_COKTU || sonuc.istisna != 14 || !sonuc.rip) return 34;
    if (sonuc.hata_kodu != 7 || !sonuc.adres) return 38;
    if (sina_yol("/prog/sina_sinama", 17, "merhaba\nson", 2000, "ic\0", 3) != 0) return 35;
    if (sonuc.durum != SINAMA_BITTI || sonuc.cikis_kodu != 42) return 36;

    // Süreç tablosundan çok sınama: yuvalar geri döner.
    for (int i = 0; i < 40; i++)
        if (hedef("cik\n3\n") != 0 || sonuc.cikis_kodu != 3) return 37;

    yaz("sina_sinama: tamam\n", 19);
    return 0;
}
