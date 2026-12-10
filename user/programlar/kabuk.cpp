#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr int AZAMI_SOZCUK = 16;
KabukSatiri girdi;
char tampon[KABUK_SATIR_AZAMI * 4 + 7];
char* sozcuk[AZAMI_SOZCUK];
bool yetenek_coz(const char* s, uint32_t& yetenek)
{
    for (const IzinAdi& z : IZIN_ADLARI)
        if (ayni(s, z.ad)) {
            yetenek |= z.bit;
            return true;
        }
    return false;
}
long baslat(const char* program, uint32_t yetenek, unsigned bayrak, int n, const char* const* arg, uint64_t sure_ms = 0)
{
    static char a[BASLAT_ARG_AZAMI];
    uint64_t b = 0;
    for (int i = 0; i < n; i++) {
        const uint64_t u = uzunluk(arg[i]);
        if (b + u + 1 > sizeof a) return HATA_DEGER;
        for (uint64_t j = 0; j <= u; j++) a[b++] = arg[i][j];
    }
    const BaslatIstegi istek{program, uzunluk(program), a, b, yetenek, bayrak, sure_ms};
    return raiden::baslat(&istek);
}
bool reddedildi(long r, const char* ad)
{
    if (r == HATA_REDDEDILDI) {
        yaz("izin vermek root ister: once root yazin\n");
        return true;
    }
    if (r == HATA_ROOT) {
        yaz(ad);
        yaz(": root ister: once root yazin\n");
        return true;
    }
    return false;
}
void yardim()
{
    yaz("Komutlar:\n");
    yaz("  yardim              bu liste\n");
    yaz("  Tab                 komutu, izni ya da yolu tamamlar; yeniden basinca siradaki aday\n");
    yaz("  ag                  adres, ARP tablosu, sayaclar\n");
    yaz("  ping <ip> [adet]    yanki istegi (1-100, varsayilan 4)\n");
    yaz("  programlar          gomulu kullanici programlari (once RaidenScript araclari)\n");
    yaz("  diller              yazilim dilleri; RaidenScript varsayilan ve on kurulu\n");
    yaz("  kart                COM2'deki kart (ESP32): alinan, gonderilen, tasan\n");
    yaz("  calistir +kart kart sor <metin> | yaz <metin> | dinle [ms [metin]] | -o ... sohbet  karta satir yollar, cevabi okur\n");
    yaz("  calistir +kart +ekran cizici [-n adet] [-y alt:ust] [komut]  karttan gelen ad:deger satirlarini cizer; bosluk dondurur, Esc kapatir\n");
    yaz("  calistir +kart +ekran mantik [-n adet] [-k kanal] [-t <kanal>y|d] [-f hz] [komut]  mantik analizoru: onaltilik ornekleri kanal kanal cizer, kenar ve periyot olcer\n");
    yaz("  calistir [-o] [+ag] [+tara] [+yaz] [+yakala] [+sina] [+denetim] [+ekran] [+dinle] <program> [arg]  halka 3'te surec; izinler + ile verilir, -o on planda\n");
    yaz("  rs [+ag] [+tara] [+yaz] [+yakala] [+sina] [dosya.rai]  RaidenScript: dosya yoksa etkilesimli; terminal ona gecer\n");
    yaz("  rs [+izin] -h [-k satir,satir] dosya.rai  hata ayiklayici: adim (a/u/c), devam (d), kesme noktasi (k/s/l), degiskenler (g)\n");
    yaz("  ls cat hexdump mkdir rm yaz duzenle  /bin'deki RaidenScript araclari; yazan: +yaz rm /veri/a\n");
    yaz("  sha256 strings entropi elf  dosya inceleme; programlar /prog altinda\n");
    yaz("  devre ohm|bolucu|seri|paralel|rc|led|e12|e24 ...  devre hesaplari; 4k7, 100n, 20mA gibi degerler\n");
    yaz("  scarletquartz [yol]         root: yolu okuyarak acik arar, yerini raporlar\n");
    yaz("  airblade            root: AirBlade penceresi (telefonla eslesme, dosya aktarimi); aciksa one gelir\n");
    yaz("  +denetim midas <yol>        root: kalici denetim kaydinda bu yolun izlerini raporlar\n");
    yaz("  +sina scarletquartz --sina <yol> [deneme]  root: calistirilabilenleri ornek girdiyle sinar\n");
    yaz("  +tara tara <ip> [bas-son]   yerel agda port tarar\n");
    yaz("  +ag baglan <ip> <port> [metin]  TCP; +ag http <ip> <port> [yol]  GET\n");
    yaz("  +ag dns <ad> [sunucu] [port]  A kaydini sorar\n");
    yaz("  calistir +ag https [-p <iz>] [-a <ad>] <ip> <port> [yol]  TLS 1.3 GET; sunucu parmak iziyle dogrulanir\n");
    yaz("  +yakala paket [adet] [x]    bu makinenin cercevelerini cozer\n");
    yaz("  1 + 2, x = 5, print(x), include sys  RaidenScript satiri: dogrudan yazilir, .cik kabuga doner\n");
    yaz("                      izin basa yazilir: +yaz include fs\n");
    yaz("  bekle <ms> [ad]     betikte sira icin kabugu bekletir; ad verilirse en cok <ms> o surec bitene dek\n");
    yaz("  ps                  surecler\n");
    yaz("  fare                fare olaylarini ozetler\n");
    yaz("  imlec               fare imlecinin ekran konumunu yazar\n");
    yaz("  saat                RTC'den okunan tarih ve saat\n");
    yaz("  klavye              kilit tuslari, LED onayi, bekleyen olu tus\n");
    yaz("  pencere [ac | kapat <no> | tasi <no> <x> <y> | one <no> | kucult <no> | buyut <no>]  pencereleri listeler, acar, kapatir, tasir, gizler, buyutur\n");
    yaz("                      fareyle: basliktan suruklenir, x kapatir, tiklanan one gelir\n");
    yaz("  root                parola sorar; + izinlerini yalnizca root verebilir\n");
    yaz("  cik                 root kabugundan cikar\n");
    yaz("  denetim             root: giris denemeleri, reddedilen izinler, coken surecler\n");
    yaz("  oldur <kimlik|ad>   sureci sonlandirir\n");
}
void calistir_komutu(int n, char* const* s)
{
    int i = 1;
    uint32_t yetenek = 0;
    bool iyi = true, on = false;
    for (; i < n && (s[i][0] == '+' || ayni(s[i], "-o")); i++) {
        if (s[i][0] == '+') {
            iyi = yetenek_coz(s[i], yetenek) && iyi;
        } else {
            iyi = iyi && !on;
            on = true;
        }
    }
    if (!iyi || i >= n) {
        yaz("kullanim: calistir [-o] [+ag] [+tara] [+yaz] [+yakala] [+sina] [+denetim] [+ekran] [+dinle] <program> [argumanlar]; -o: on planda, terminal girdisi programa gider; liste icin: programlar\n");
        return;
    }
    const long k = baslat(s[i], yetenek, on ? BASLAT_ON_PLAN : 0, n - i - 1, s + i + 1);
    if (reddedildi(k, s[i])) return;
    if (k == HATA_MESGUL) {
        yaz("calistir: on planda zaten bir surec var\n");
        return;
    }
    if (k <= 0) {
        yaz("calistir: program yok ya da yer kalmadi\n");
        return;
    }
    yaz("surec ");
    yaz_sayi(static_cast<uint64_t>(k));
    yaz(" basladi: ");
    yaz(s[i]);
    yaz("\n");
}
void airblade_komutu(int n)
{
    if (n != 1) {
        yaz("kullanim: airblade (root; pencereyi acar, aciksa one getirir)\n");
        return;
    }
    static const char* const arg[] = {"pencere"};
    const long k = baslat("airblade", YET_DINLE | YET_EKRAN | YET_YAZ, BASLAT_TEKIL | BASLAT_KOMUT, 1, arg);
    if (reddedildi(k, "airblade")) return;
    if (k == HATA_VAR || k == HATA_MESGUL) {
        yaz(k == HATA_VAR ? "airblade: pencere one alindi\n" : "airblade: zaten calisiyor, penceresi yok\n");
        return;
    }
    if (k <= 0) {
        yaz("airblade: baslatilamadi, yer kalmadi\n");
        return;
    }
    yaz("airblade: surec ");
    yaz_sayi(static_cast<uint64_t>(k));
    yaz(" basladi: +dinle +ekran +yaz\n");
}
void on_plan(const char* program, uint32_t yetenek, unsigned bayrak, int n, const char* const* arg, const char* ad)
{
    const long k = baslat(program, yetenek, BASLAT_ON_PLAN | bayrak, n, arg);
    if (reddedildi(k, ad)) return;
    if (k <= 0) {
        yaz(ad);
        yaz(": baslatilamadi, yer kalmadi\n");
    }
}
void rs_komutu(int n, char* const* s)
{
    int i = 1;
    uint32_t yetenek = 0;
    for (; i < n && s[i][0] == '+'; i++) {
        if (!yetenek_coz(s[i], yetenek)) {
            yaz("kullanim: rs [+ag] [+tara] [+yaz] [+yakala] [+sina] [dosya.rai]\n");
            return;
        }
    }
    on_plan("rs", yetenek, 0, n - i, s + i, "rs");
}
bool arac_komutu(int n, char* const* s)
{
    int i = 0;
    uint32_t yetenek = 0;
    for (; i < n && s[i][0] == '+'; i++)
        if (!yetenek_coz(s[i], yetenek)) return false;
    if (i >= n) return false;
    static char yol[YOL_AZAMI];
    constexpr char ON[] = "/bin/", SON[] = ".rai";
    uint64_t y = 0;
    for (const char* p = ON; *p; p++) yol[y++] = *p;
    for (const char* p = s[i]; *p; p++) {
        if (*p == '/' || y + sizeof SON >= sizeof yol) return false;
        yol[y++] = *p;
    }
    for (const char* p = SON; *p; p++) yol[y++] = *p;
    yol[y] = 0;
    DizinGirdisi g;
    if (dosya_bilgi(yol, y, &g) < 0 || g.dizin) return false;
    const char* arg[AZAMI_SOZCUK + 1];
    arg[0] = yol;
    int adet = 1;
    for (int j = i + 1; j < n; j++) arg[adet++] = s[j];
    const long k = baslat("rs", yetenek, BASLAT_ON_PLAN | BASLAT_KOMUT, adet, arg);
    if (reddedildi(k, s[i])) return true;
    if (k <= 0) yaz("rs: baslatilamadi, yer kalmadi\n");
    return true;
}
uint32_t utf8_yaz(uint32_t k, char* h)
{
    if (k < 0x80) {
        h[0] = static_cast<char>(k);
        return 1;
    }
    if (k < 0x800) {
        h[0] = static_cast<char>(0xC0 | k >> 6);
        h[1] = static_cast<char>(0x80 | (k & 0x3F));
        return 2;
    }
    if (k < 0x10000) {
        h[0] = static_cast<char>(0xE0 | k >> 12);
        h[1] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
        h[2] = static_cast<char>(0x80 | (k & 0x3F));
        return 3;
    }
    h[0] = static_cast<char>(0xF0 | k >> 18);
    h[1] = static_cast<char>(0x80 | (k >> 12 & 0x3F));
    h[2] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
    h[3] = static_cast<char>(0x80 | (k & 0x3F));
    return 4;
}
bool betige_benziyor(const char* s)
{
    if (*s >= '0' && *s <= '9') return true;
    for (const char* p = s; *p; p++)
        if (*p == '(' || *p == '=' || *p == '"' || *p == '[') return true;
    constexpr const char* ANAHTAR[] = {"class", "false", "fn", "for", "if", "import", "include", "nil", "not", "throw", "trait", "true", "try", "view", "while"};
    for (const char* a : ANAHTAR) {
        const char* p = s;
        while (*a && *a == *p) {
            a++;
            p++;
        }
        if (!*a && (!*p || *p == ' ')) return true;
    }
    return false;
}
bool betik_satiri(const uint32_t* satir, int uzunluk)
{
    static char metin[KABUK_SATIR_AZAMI * 4 + 1];
    uint32_t t = 0;
    for (int i = 0; i < uzunluk; i++) {
        if (satir[i] == 0x7F || satir[i] > 0x10FFFF || t + 4 >= sizeof metin) return false;
        t += utf8_yaz(satir[i], metin + t);
    }
    metin[t] = 0;
    char* p = metin;
    uint32_t yetenek = 0;
    for (;;) {
        while (*p == ' ') p++;
        if (*p != '+') break;
        char* son = p;
        while (*son && *son != ' ') son++;
        if (!*son) return false;
        *son = 0;
        if (!yetenek_coz(p, yetenek)) return false;
        p = son + 1;
    }
    if (!betige_benziyor(p)) return false;
    const char* arg[] = {"--satir", p};
    on_plan("rs", yetenek, 0, 2, arg, "rs");
    return true;
}
struct GeciciArac {
    const char* ad;
    uint32_t yetenek;
    uint32_t sure_ms = 3000;
};
constexpr GeciciArac GECICI_ARACLAR[] = {{"ag", YET_AG}, {"bekle", 0, 65000}, {"cik", YET_OTURUM}, {"denetim", YET_DENETIM}, {"diller", 0}, {"fare", YET_EKRAN}, {"imlec", YET_EKRAN}, {"kart", 0}, {"klavye", YET_EKRAN}, {"oldur", YET_OLDUR}, {"pencere", YET_EKRAN}, {"ping", YET_AG, 300000}, {"programlar", 0}, {"ps", 0}, {"saat", 0}};
bool gecici_arac(int n, char* const* s)
{
    for (const GeciciArac& a : GECICI_ARACLAR) {
        if (!ayni(s[0], a.ad)) continue;
        const long k = baslat(a.ad, a.yetenek, BASLAT_GECICI | BASLAT_KOMUT, n - 1, s + 1, a.sure_ms);
        if (reddedildi(k, a.ad)) return true;
        if (k == HATA_ZAMAN_ASIMI) {
            yaz(a.ad);
            yaz(": yanit vermedi, olduruldu\n");
        } else if (k <= 0) {
            yaz(a.ad);
            yaz(": baslatilamadi, yer kalmadi\n");
        }
        return true;
    }
    return false;
}
bool komut_calistir(const uint32_t* satir, int uzunluk)
{
    int n = 0, t = 0;
    bool icinde = false;
    for (int i = 0; i < uzunluk; i++) {
        const uint32_t k = satir[i];
        if (k == 0x7F || k > 0x10FFFF || t + 6 >= static_cast<int>(sizeof tampon)) return false;
        if (k == ' ') {
            if (icinde) tampon[t++] = 0;
            icinde = false;
            continue;
        }
        if (!icinde) {
            if (n == AZAMI_SOZCUK) return false;
            sozcuk[n++] = tampon + t;
            icinde = true;
        }
        t += static_cast<int>(utf8_yaz(k, tampon + t));
    }
    if (!n) return false;
    tampon[t] = 0;
    if (ayni(sozcuk[0], "yardim")) yardim();
    else if (ayni(sozcuk[0], "calistir")) calistir_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "rs")) rs_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "airblade")) airblade_komutu(n);
    else if (ayni(sozcuk[0], "root")) on_plan("root", YET_OTURUM, BASLAT_GIZLI | BASLAT_KOMUT, n - 1, sozcuk + 1, "root");
    else if (!gecici_arac(n, sozcuk)) return arac_komutu(n, sozcuk);
    return true;
}
char yanki[4096];
uint64_t yanki_boy;
void yanki_ekle(const char* p, uint64_t n)
{
    for (uint64_t i = 0; i < n; i++) {
        if (yanki_boy == sizeof yanki) {
            yaz(yanki, yanki_boy);
            yanki_boy = 0;
        }
        yanki[yanki_boy++] = p[i];
    }
}
void yanki_ekle(const char* p) { yanki_ekle(p, uzunluk(p)); }
void taninmadi(const KabukSatiri& g)
{
    static constexpr char hane[] = "0123456789ABCDEF";
    yanki_boy = 0;
    yanki_ekle(g.kaynak == KAYNAK_KLAVYE ? "klavye" : "seri");
    yanki_ekle(" satiri: ");
    char u[4];
    for (uint32_t i = 0; i < g.boy; i++) yanki_ekle(u, utf8_yaz(g.satir[i], u));
    yanki_ekle("  [");
    for (uint32_t i = 0; i < g.boy; i++) {
        if (i) yanki_ekle(" ");
        yanki_ekle("U+");
        const uint32_t k = g.satir[i];
        for (int b = k > 0xFFFF ? 20 : 12; b >= 0; b -= 4) yanki_ekle(&hane[k >> b & 0xF], 1);
    }
    yanki_ekle("]\n");
    yaz(yanki, yanki_boy);
}

}

extern "C" long ana(long, char**)
{
    for (;;) {
        if (kabuk_satir(&girdi) < 0) return 1;
        const int boy = girdi.boy <= KABUK_SATIR_AZAMI ? static_cast<int>(girdi.boy) : 0;
        if (!komut_calistir(girdi.satir, boy) && !betik_satiri(girdi.satir, boy)) taninmadi(girdi);
    }
}
