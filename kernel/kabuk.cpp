#include "../user/rt/abi.hpp"
#include "kabuk.hpp"
#include "ag/ag.hpp"
#include "cokme.hpp"
#include "denetim.hpp"
#include "dosya/dosya.hpp"
#include "surec/surec.hpp"
#include "gosteri/pencere.hpp"
#include "surucu/fare.hpp"
#include "surucu/kart.hpp"
#include "surucu/klavye.hpp"
#include "surucu/rtc.hpp"
#include "surucu/seri.hpp"
#include "yetki.hpp"
#include "zaman.hpp"

namespace kabuk {

namespace {

constexpr int AZAMI_SOZCUK = 16;
bool parola_bekleniyor = false;
static_assert(SATIR_AZAMI * 4 < abi::GIRIS_CIKIS_AZAMI, "en uzun satir on plan girdisine sigmali");
bool ayni(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
struct Izin {
    const char* ad;
    uint32_t bit;
};
constexpr Izin IZINLER[] = {{"+ag", abi::YET_AG}, {"+tara", abi::YET_TARA}, {"+yaz", abi::YET_YAZ}, {"+yakala", abi::YET_YAKALA}, {"+sina", abi::YET_SINA}, {"+denetim", abi::YET_DENETIM}, {"+ekran", abi::YET_EKRAN}, {"+dinle", abi::YET_DINLE}, {"+kart", abi::YET_KART}};
bool yetenek_coz(const char* s, uint32_t& yetenek)
{
    for (const Izin& z : IZINLER)
        if (ayni(s, z.ad)) {
            yetenek |= z.bit;
            return true;
        }
    return false;
}
bool izin_verilebilir(uint32_t yetenek)
{
    if (!yetenek || yetki::root_mu()) return true;
    seri::yaz("izin vermek root ister: once root yazin\n");
    char ek[48];
    uint32_t b = 0;
    for (const Izin& z : IZINLER)
        if (yetenek & z.bit)
            for (const char* p = z.ad; *p && b < sizeof(ek); p++) ek[b++] = *p;
    denetim::kaydet(denetim::Olay::YetkiReddi, 0, "kabuk", yetenek, 0, ek, b);
    return false;
}
void root_reddi(const char* ne)
{
    seri::yaz(ne);
    seri::yaz(": root ister: once root yazin\n");
    uint32_t b = 0;
    while (ne[b]) b++;
    denetim::kaydet(denetim::Olay::YetkiReddi, 0, "kabuk", 0, 0, ne, b);
}
bool sayi_coz(const char* s, uint32_t& v)
{
    if (!*s) return false;
    uint64_t t = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9') return false;
        t = t * 10 + static_cast<uint32_t>(*s - '0');
        if (t > 0xFFFFFFFF) return false;
    }
    v = static_cast<uint32_t>(t);
    return true;
}
void sure_yaz(uint64_t us)
{
    seri::yaz_sayi(us / 1000);
    seri::yaz('.');
    const uint64_t k = us % 1000;
    seri::yaz(static_cast<char>('0' + k / 100));
    seri::yaz(static_cast<char>('0' + k / 10 % 10));
    seri::yaz(static_cast<char>('0' + k % 10));
    seri::yaz(" ms");
}
void saat_komutu()
{
    const uint64_t s = rtc::simdi();
    if (!s) {
        seri::yaz("saat: RTC okunamadi\n");
        return;
    }
    char b[24];
    rtc::metin(s, b, sizeof b);
    seri::yaz("saat: ");
    seri::yaz(b);
    seri::yaz("\n");
}
void yardim()
{
    seri::yaz("Komutlar:\n");
    seri::yaz("  yardim              bu liste\n");
    seri::yaz("  Tab                 komutu, izni ya da yolu tamamlar; yeniden basinca siradaki aday\n");
    seri::yaz("  ag                  adres, ARP tablosu, sayaclar\n");
    seri::yaz("  ping <ip> [adet]    yanki istegi (1-100, varsayilan 4)\n");
    seri::yaz("  programlar          gomulu kullanici programlari (once RaidenScript araclari)\n");
    seri::yaz("  diller              yazilim dilleri; RaidenScript varsayilan ve on kurulu\n");
    seri::yaz("  kart                COM2'deki kart (ESP32): alinan, gonderilen, tasan\n");
    seri::yaz("  calistir +kart kart sor <metin> | yaz <metin> | dinle [ms [metin]] | -o ... sohbet  karta satir yollar, cevabi okur\n");
    seri::yaz("  calistir +kart +ekran cizici [-n adet] [-y alt:ust] [komut]  karttan gelen ad:deger satirlarini cizer; bosluk dondurur, Esc kapatir\n");
    seri::yaz("  calistir +kart +ekran mantik [-n adet] [-k kanal] [-t <kanal>y|d] [-f hz] [komut]  mantik analizoru: onaltilik ornekleri kanal kanal cizer, kenar ve periyot olcer\n");
    seri::yaz("  calistir [-o] [+ag] [+tara] [+yaz] [+yakala] [+sina] [+denetim] [+ekran] [+dinle] <program> [arg]  halka 3'te surec; izinler + ile verilir, -o on planda\n");
    seri::yaz("  rs [+ag] [+tara] [+yaz] [+yakala] [+sina] [dosya.rai]  RaidenScript: dosya yoksa etkilesimli; terminal ona gecer\n");
    seri::yaz("  rs [+izin] -h [-k satir,satir] dosya.rai  hata ayiklayici: adim (a/u/c), devam (d), kesme noktasi (k/s/l), degiskenler (g)\n");
    seri::yaz("  ls cat hexdump mkdir rm yaz duzenle  /bin'deki RaidenScript araclari; yazan: +yaz rm /veri/a\n");
    seri::yaz("  sha256 strings entropi elf  dosya inceleme; programlar /prog altinda\n");
    seri::yaz("  devre ohm|bolucu|seri|paralel|rc|led|e12|e24 ...  devre hesaplari; 4k7, 100n, 20mA gibi degerler\n");
    seri::yaz("  scarletquartz [yol]         root: yolu okuyarak acik arar, yerini raporlar\n");
    seri::yaz("  airblade            root: AirBlade penceresi (telefonla eslesme, dosya aktarimi); aciksa one gelir\n");
    seri::yaz("  +denetim midas <yol>        root: kalici denetim kaydinda bu yolun izlerini raporlar\n");
    seri::yaz("  +sina scarletquartz --sina <yol> [deneme]  root: calistirilabilenleri ornek girdiyle sinar\n");
    seri::yaz("  +tara tara <ip> [bas-son]   yerel agda port tarar\n");
    seri::yaz("  +ag baglan <ip> <port> [metin]  TCP; +ag http <ip> <port> [yol]  GET\n");
    seri::yaz("  +ag dns <ad> [sunucu] [port]  A kaydini sorar\n");
    seri::yaz("  calistir +ag https [-p <iz>] [-a <ad>] <ip> <port> [yol]  TLS 1.3 GET; sunucu parmak iziyle dogrulanir\n");
    seri::yaz("  +yakala paket [adet] [x]    bu makinenin cercevelerini cozer\n");
    seri::yaz("  1 + 2, x = 5, print(x), include sys  RaidenScript satiri: dogrudan yazilir, .cik kabuga doner\n");
    seri::yaz("                      izin basa yazilir: +yaz include fs\n");
    seri::yaz("  bekle <ms> [ad]     betikte sira icin kabugu bekletir; ad verilirse en cok <ms> o surec bitene dek\n");
    seri::yaz("  ps                  surecler\n");
    seri::yaz("  fare                fare olaylarini ozetler\n");
    seri::yaz("  imlec               fare imlecinin ekran konumunu yazar\n");
    seri::yaz("  saat                RTC'den okunan tarih ve saat\n");
    seri::yaz("  klavye              kilit tuslari, LED onayi, bekleyen olu tus\n");
    seri::yaz("  pencere [ac | kapat <no> | tasi <no> <x> <y> | one <no> | kucult <no> | buyut <no>]  pencereleri listeler, acar, kapatir, tasir, gizler, buyutur\n");
    seri::yaz("                      fareyle: basliktan suruklenir, x kapatir, tiklanan one gelir\n");
    seri::yaz("  root                parola sorar; + izinlerini yalnizca root verebilir\n");
    seri::yaz("  cik                 root kabugundan cikar\n");
    seri::yaz("  denetim             root: giris denemeleri, reddedilen izinler, coken surecler\n");
    seri::yaz("  oldur <kimlik|ad>   sureci sonlandirir\n");
}
void ping(int n, const char* const* s)
{
    uint32_t hedef, adet = 4;
    if (n < 2 || n > 3 || !ag::ip_coz(s[1], hedef) || (n == 3 && (!sayi_coz(s[2], adet) || !adet || adet > 100))) {
        seri::yaz("kullanim: ping <ip> [adet: 1-100]\n");
        return;
    }
    if (!ag::hazir()) {
        seri::yaz("Ag karti yok.\n");
        return;
    }
    if (!ag::bizim_ip()) {
        seri::yaz("Adres yok: DHCP cevabi bekleniyor.\n");
        return;
    }
    uint32_t gelen = 0;
    uint64_t en_az = ~0ull, en_cok = 0, toplam = 0;
    seri::yaz("PING ");
    ag::ip_yaz(hedef);
    seri::yaz(": 56 bayt yuk\n");
    for (uint32_t i = 1; i <= adet; i++) {
        const ag::Ping p = ag::ping(hedef, static_cast<uint16_t>(i), 1000);
        seri::yaz("  sira=");
        seri::yaz_sayi(i);
        if (p.sonuc == ag::PingSonucu::Cevap) {
            gelen++;
            toplam += p.sure_us;
            if (p.sure_us < en_az) en_az = p.sure_us;
            if (p.sure_us > en_cok) en_cok = p.sure_us;
            seri::yaz(" ttl=");
            seri::yaz_sayi(p.ttl);
            seri::yaz(" sure=");
            sure_yaz(p.sure_us);
            seri::yaz('\n');
        } else if (p.sonuc == ag::PingSonucu::AdresYok) {
            seri::yaz(" adres cozulemedi (ARP cevabi yok)\n");
        } else {
            seri::yaz(" zaman asimi\n");
        }
        if (i < adet) zaman::bekle_ms(1000);
    }
    seri::yaz("--- ");
    seri::yaz_sayi(adet);
    seri::yaz(" gitti, ");
    seri::yaz_sayi(gelen);
    seri::yaz(" geldi, %");
    seri::yaz_sayi((adet - gelen) * 100 / adet);
    seri::yaz(" kayip");
    if (gelen) {
        seri::yaz("; en az ");
        sure_yaz(en_az);
        seri::yaz(", ort ");
        sure_yaz(toplam / gelen);
        seri::yaz(", en cok ");
        sure_yaz(en_cok);
    }
    seri::yaz('\n');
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
        seri::yaz("kullanim: calistir [-o] [+ag] [+tara] [+yaz] [+yakala] [+sina] [+denetim] [+ekran] [+dinle] <program> [argumanlar]; -o: on planda, terminal girdisi programa gider; liste icin: programlar\n");
        return;
    }
    if (!izin_verilebilir(yetenek)) return;
    if (on && surec::on_plan_kimlik()) {
        seri::yaz("calistir: on planda zaten bir surec var\n");
        return;
    }
    const uint64_t k = on ? surec::baslat_on_plan(s[i], yetenek, n - i - 1, s + i + 1) : surec::baslat(s[i], yetenek, n - i - 1, s + i + 1);
    if (!k) {
        seri::yaz("calistir: program yok ya da yer kalmadi\n");
        return;
    }
    seri::yaz("surec ");
    seri::yaz_sayi(k);
    seri::yaz(" basladi: ");
    seri::yaz(s[i]);
    seri::yaz('\n');
}
void airblade_komutu(int n)
{
    if (n != 1) {
        seri::yaz("kullanim: airblade (root; pencereyi acar, aciksa one getirir)\n");
        return;
    }
    if (!yetki::root_mu()) {
        root_reddi("airblade");
        return;
    }
    if (const uint64_t var = surec::ada_gore_bul("airblade")) {
        seri::yaz(pencere::sahibinkini_one_al(var) ? "airblade: pencere one alindi\n" : "airblade: zaten calisiyor, penceresi yok\n");
        return;
    }
    static const char* const arg[] = {"pencere"};
    const uint64_t k = surec::baslat("airblade", abi::YET_DINLE | abi::YET_EKRAN | abi::YET_YAZ, 1, arg);
    if (!k) {
        seri::yaz("airblade: baslatilamadi, yer kalmadi\n");
        return;
    }
    seri::yaz("airblade: surec ");
    seri::yaz_sayi(k);
    seri::yaz(" basladi: +dinle +ekran +yaz\n");
}
void rs_komutu(int n, char* const* s)
{
    int i = 1;
    uint32_t yetenek = 0;
    for (; i < n && s[i][0] == '+'; i++) {
        if (!yetenek_coz(s[i], yetenek)) {
            seri::yaz("kullanim: rs [+ag] [+tara] [+yaz] [+yakala] [+sina] [dosya.rai]\n");
            return;
        }
    }
    if (!izin_verilebilir(yetenek)) return;
    if (!surec::baslat_on_plan("rs", yetenek, n - i, s + i)) seri::yaz("rs: baslatilamadi, yer kalmadi\n");
}

constexpr const char* ROOT_ARACLARI[] = {"scarletquartz", "midas"};
bool arac_komutu(int n, char* const* s)
{
    int i = 0;
    uint32_t yetenek = 0;
    for (; i < n && s[i][0] == '+'; i++)
        if (!yetenek_coz(s[i], yetenek)) return false;
    if (i >= n) return false;
    static char yol[abi::YOL_AZAMI];
    constexpr char ON[] = "/bin/", SON[] = ".rai";
    uint64_t y = 0;
    for (const char* p = ON; *p; p++) yol[y++] = *p;
    for (const char* p = s[i]; *p; p++) {
        if (*p == '/' || y + sizeof SON >= sizeof yol) return false;
        yol[y++] = *p;
    }
    for (const char* p = SON; *p; p++) yol[y++] = *p;
    yol[y] = 0;
    abi::DizinGirdisi g;
    if (dosya::bilgi(yol, y, g) < 0 || g.dizin) return false;
    for (const char* a : ROOT_ARACLARI) {
        if (ayni(s[i], a) && !yetki::root_mu()) {
            root_reddi(a);
            return true;
        }
    }
    if (!izin_verilebilir(yetenek)) return true;
    const char* arg[AZAMI_SOZCUK + 1];
    arg[0] = yol;
    int adet = 1;
    for (int j = i + 1; j < n; j++) arg[adet++] = s[j];
    if (!surec::baslat_on_plan("rs", yetenek, adet, arg)) seri::yaz("rs: baslatilamadi, yer kalmadi\n");
    return true;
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
    static char metin[SATIR_AZAMI * 4 + 1];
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
    if (!izin_verilebilir(yetenek)) return true;
    const char* arg[] = {"--satir", p};
    if (!surec::baslat_on_plan("rs", yetenek, 2, arg)) seri::yaz("rs: baslatilamadi, yer kalmadi\n");
    return true;
}
void bekle_komutu(int n, char* const* s)
{
    uint32_t ms;
    if ((n != 2 && n != 3) || !sayi_coz(s[1], ms) || ms > 60000) {
        seri::yaz("kullanim: bekle <ms: en cok 60000> [ad]\n");
        return;
    }
    if (n == 2) {
        zaman::bekle_ms(ms);
        return;
    }
    const uint64_t son = zaman::ms() + ms;
    for (;;) {
        const uint64_t k = surec::ada_gore_bul(s[2]);
        const uint64_t simdi = zaman::ms();
        if (!k) return;
        if (simdi >= son || !surec::bitmesini_bekle(k, static_cast<uint32_t>(son - simdi))) break;
    }
    seri::yaz("bekle: surec henuz bitmedi\n");
}
bool tam_coz(const char* s, int32_t& v)
{
    const bool eksi = *s == '-';
    uint32_t u;
    if (!sayi_coz(s + eksi, u) || u > 100000) return false;
    v = eksi ? -static_cast<int32_t>(u) : static_cast<int32_t>(u);
    return true;
}
void tam_yaz(int32_t v)
{
    if (v < 0) seri::yaz("-");
    seri::yaz_sayi(static_cast<uint64_t>(v < 0 ? -static_cast<int64_t>(v) : v));
}
void pencere_satiri(const pencere::Bilgi& b)
{
    seri::yaz("pencere ");
    seri::yaz_sayi(b.no);
    seri::yaz(": ");
    seri::yaz(b.baslik);
    seri::yaz(" ");
    tam_yaz(b.x);
    seri::yaz(",");
    tam_yaz(b.y);
    seri::yaz(" ");
    seri::yaz_sayi(b.g);
    seri::yaz("x");
    seri::yaz_sayi(b.v);
    if (b.kalici) seri::yaz(" kalici");
    if (b.boyutlanir) seri::yaz(" boyutlanir");
    if (b.buyuk) seri::yaz(" buyuk");
    if (b.gizli) seri::yaz(" gizli");
    if (b.sahip) {
        seri::yaz(" surec ");
        seri::yaz_sayi(b.sahip);
    }
    seri::yaz(b.odakta ? " odak\n" : "\n");
}
void pencere_komutu(int n, char* const* s)
{
    if (!pencere::etkin()) {
        seri::yaz("pencere: birlestirici kapali\n");
        return;
    }
    uint32_t no = 0;
    int32_t x, y;
    bool var = true;
    if (n == 2 && ayni(s[1], "ac")) {
        no = pencere::sistem_ac();
        if (!no) {
            seri::yaz("pencere: acilamadi (en cok ");
            seri::yaz_sayi(pencere::AZAMI);
            seri::yaz(" pencere)\n");
            return;
        }
    } else if (n == 3 && ayni(s[1], "kapat") && sayi_coz(s[2], no)) {
        var = pencere::kapat(no);
        if (var) {
            seri::yaz("pencere ");
            seri::yaz_sayi(no);
            seri::yaz(" kapandi\n");
            return;
        }
    } else if (n == 5 && ayni(s[1], "tasi") && sayi_coz(s[2], no) && tam_coz(s[3], x) && tam_coz(s[4], y)) {
        var = pencere::tasi(no, x, y);
    } else if (n == 3 && ayni(s[1], "one") && sayi_coz(s[2], no)) {
        var = pencere::one_al(no);
    } else if (n == 3 && ayni(s[1], "kucult") && sayi_coz(s[2], no)) {
        var = pencere::kucult(no);
    } else if (n == 3 && ayni(s[1], "buyut") && sayi_coz(s[2], no)) {
        if (!pencere::buyut(no)) {
            seri::yaz("pencere: ");
            seri::yaz_sayi(no);
            seri::yaz(" yok ya da boyutlanamaz\n");
            return;
        }
    } else if (n != 1) {
        seri::yaz("kullanim: pencere [ac | kapat <no> | tasi <no> <x> <y> | one <no> | kucult <no> | buyut <no>]\n");
        return;
    }
    pencere::Bilgi liste[pencere::AZAMI];
    const uint32_t adet = pencere::listele(liste, pencere::AZAMI);
    if (!var) {
        bool kalici = false;
        for (uint32_t i = 0; i < adet; i++) kalici |= liste[i].no == no && liste[i].kalici;
        seri::yaz("pencere: ");
        seri::yaz_sayi(no);
        seri::yaz(kalici ? " kapatilamaz\n" : " yok\n");
        return;
    }
    if (n == 1 && !adet) seri::yaz("pencere: acik pencere yok\n");
    for (uint32_t i = 0; i < adet; i++)
        if (n == 1 || liste[i].no == no) pencere_satiri(liste[i]);
}
void root_komutu(int n)
{
    if (n != 1) {
        seri::yaz("kullanim: root\n");
        return;
    }
    if (yetki::root_mu()) {
        seri::yaz("root: oturum zaten acik\n");
        return;
    }
    seri::yaz("Parola: ");
    parola_bekleniyor = true;
}
void cik_komutu()
{
    if (!yetki::root_mu()) {
        seri::yaz("cik: root oturumu yok\n");
        return;
    }
    yetki::root_birak();
    seri::yaz("root oturumu kapandi\n");
    denetim::kaydet(denetim::Olay::RootCikis, 0, "kabuk");
}
void denetim_komutu(int n)
{
    if (n != 1) {
        seri::yaz("kullanim: denetim\n");
        return;
    }
    if (!yetki::root_mu()) {
        root_reddi("denetim");
        return;
    }
    denetim::listele();
}
void ps_komutu()
{
    const uint64_t k = surec::baslat_gecici("ps");
    if (!k) {
        seri::yaz("ps: baslatilamadi, yer kalmadi\n");
        return;
    }
    if (surec::bitmesini_bekle(k, 3000)) return;
    surec::oldur(k);
    surec::bitmesini_bekle(k, 1000);
    seri::yaz("ps: yanit vermedi, olduruldu\n");
}
void oldur_komutu(int n, char* const* s)
{
    uint32_t kimlik = 0;
    if (n != 2) {
        seri::yaz("kullanim: oldur <kimlik|ad>\n");
        return;
    }
    const uint64_t k = sayi_coz(s[1], kimlik) ? kimlik : surec::ada_gore_bul(s[1]);
    if (!k || !surec::oldur(k)) {
        seri::yaz("oldur: boyle calisan bir surec yok\n");
        return;
    }
    if (!surec::bitmesini_bekle(k, 1000)) seri::yaz("oldur: surec henuz bitmedi\n");
}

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

namespace {

constexpr const char* KOMUTLAR[] = {"ag", "airblade", "bekle", "calistir", "cik", "denetim", "diller", "fare", "imlec", "kart", "klavye", "oldur", "pencere", "ping", "programlar", "ps", "root", "rs", "saat", "yardim"};
constexpr uint32_t ADAY_AZAMI = 128, DIZIN_TARAMA_AZAMI = 1024;
struct Aday {
    char ad[abi::AD_AZAMI];
    bool dizin;
};
struct Tamamlayici {
    uint32_t son[SATIR_AZAMI];
    int son_n = -1, bas = 0;
    uint32_t adet = 0, sira = 0;
    char onek[abi::YOL_AZAMI];
    Aday aday[ADAY_AZAMI];
};
Tamamlayici tamamlayici;
char kucuk(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool baslar(const char* ad, const char* onek)
{
    for (; *onek; ad++, onek++)
        if (kucuk(*ad) != kucuk(*onek)) return false;
    return true;
}
int kiyasla(const char* a, const char* b)
{
    for (; *a && *a == *b; a++, b++) {}
    return static_cast<uint8_t>(*a) - static_cast<uint8_t>(*b);
}
uint32_t utf8_oku(const char*& p)
{
    const uint8_t a = static_cast<uint8_t>(*p++);
    int ek = a >= 0xF0 ? 3 : a >= 0xE0 ? 2 : a >= 0xC0 ? 1 : 0;
    uint32_t k = ek == 3 ? a & 0x07 : ek == 2 ? a & 0x0F : ek == 1 ? a & 0x1F : a;
    for (; ek && (static_cast<uint8_t>(*p) & 0xC0) == 0x80; ek--) k = k << 6 | (static_cast<uint8_t>(*p++) & 0x3F);
    return k;
}
void aday_ekle(Tamamlayici& t, const char* ad, bool dizin)
{
    uint32_t i = 0;
    while (i < t.adet && kiyasla(t.aday[i].ad, ad) < 0) i++;
    if (i == ADAY_AZAMI || (i < t.adet && !kiyasla(t.aday[i].ad, ad))) return;
    if (t.adet < ADAY_AZAMI) t.adet++;
    for (uint32_t j = t.adet - 1; j > i; j--) t.aday[j] = t.aday[j - 1];
    uint32_t b = 0;
    for (; ad[b] && b + 1 < sizeof t.aday[i].ad; b++) t.aday[i].ad[b] = ad[b];
    t.aday[i].ad[b] = 0;
    t.aday[i].dizin = dizin;
}
void dizinden_topla(Tamamlayici& t, const char* dizin, const char* on, const char* uzanti)
{
    uint64_t boy = 0, uzanti_boy = 0;
    while (dizin[boy]) boy++;
    while (uzanti && uzanti[uzanti_boy]) uzanti_boy++;
    abi::DizinGirdisi g;
    for (uint64_t sira = 0; sira < DIZIN_TARAMA_AZAMI && dosya::dizin_oku(dizin, boy, sira, g) == 1; sira++) {
        g.ad[sizeof g.ad - 1] = 0;
        if (uzanti) {
            uint64_t ad_boy = 0;
            while (g.ad[ad_boy]) ad_boy++;
            if (g.dizin || ad_boy <= uzanti_boy || kiyasla(g.ad + ad_boy - uzanti_boy, uzanti)) continue;
            g.ad[ad_boy - uzanti_boy] = 0;
        }
        if (baslar(g.ad, on)) aday_ekle(t, g.ad, g.dizin);
    }
}
bool sozcuk_esit(const uint32_t* s, int boy, const char* ad)
{
    for (int i = 0; i < boy; i++)
        if (!ad[i] || s[i] != static_cast<uint8_t>(ad[i])) return false;
    return !ad[boy];
}
void adaylari_topla(Tamamlayici& t, const uint32_t* satir, int n)
{
    t.adet = t.sira = 0;
    t.onek[0] = 0;
    t.bas = n;
    while (t.bas && satir[t.bas - 1] != ' ') t.bas--;
    char s[abi::YOL_AZAMI];
    uint32_t b = 0;
    for (int i = t.bas; i < n; i++) {
        if (satir[i] > 0x10FFFF || b + 6 >= sizeof s) return;
        b += utf8_yaz(satir[i], s + b);
    }
    s[b] = 0;
    int onceki = 0;
    bool calistir_mi = false;
    for (int i = 0; i < t.bas;) {
        while (i < t.bas && satir[i] == ' ') i++;
        if (i == t.bas) break;
        const int ilk = i;
        while (i < t.bas && satir[i] != ' ') i++;
        if (satir[ilk] == '+') continue;
        if (!onceki++) calistir_mi = sozcuk_esit(satir + ilk, i - ilk, "calistir");
    }
    int bolu = -1;
    for (uint32_t i = 0; i < b; i++)
        if (s[i] == '/') bolu = static_cast<int>(i);
    if (s[0] == '+') {
        for (const Izin& z : IZINLER)
            if (baslar(z.ad, s)) aday_ekle(t, z.ad, false);
        return;
    }
    if (bolu < 0 && !onceki) {
        for (const char* k : KOMUTLAR)
            if (baslar(k, s)) aday_ekle(t, k, false);
        dizinden_topla(t, "/bin", s, ".rai");
        return;
    }
    if (bolu < 0 && calistir_mi) {
        for (uint32_t i = 0; const char* ad = surec::program_adi(i); i++)
            if (baslar(ad, s)) aday_ekle(t, ad, false);
        return;
    }
    uint32_t o = 0;
    if (s[0] != '/') t.onek[o++] = '/';
    for (int i = 0; i <= bolu; i++) t.onek[o++] = s[i];
    t.onek[o] = 0;
    char dizin[abi::YOL_AZAMI];
    const uint32_t d = o > 1 ? o - 1 : 1;
    for (uint32_t i = 0; i < d; i++) dizin[i] = t.onek[i];
    dizin[d] = 0;
    dizinden_topla(t, dizin, s + bolu + 1, nullptr);
}
int aday_yaz(const Tamamlayici& t, uint32_t* satir, int n, int azami, const char* son_ek, int& sabit)
{
    uint32_t yeni[abi::YOL_AZAMI + abi::AD_AZAMI + 2];
    int m = 0;
    const char* const parca[] = {t.onek, t.aday[t.sira].ad, son_ek};
    for (const char* p : parca)
        while (*p) yeni[m++] = utf8_oku(p);
    if (t.bas + m > azami) return n;
    int ortak = 0;
    while (ortak < m && t.bas + ortak < n && satir[t.bas + ortak] == yeni[ortak]) ortak++;
    for (int i = ortak; i < m; i++) satir[t.bas + i] = yeni[i];
    sabit = t.bas + ortak;
    return t.bas + m;
}
int tamamla_ic(Tamamlayici& t, uint32_t* satir, int n, int azami, int& sabit)
{
    sabit = n;
    bool suren = t.adet > 1 && t.son_n == n;
    for (int i = 0; suren && i < n; i++) suren = t.son[i] == satir[i];
    int yeni;
    if (suren) {
        t.sira = (t.sira + 1) % t.adet;
        yeni = aday_yaz(t, satir, n, azami, "", sabit);
    } else {
        adaylari_topla(t, satir, n);
        t.son_n = -1;
        if (!t.adet) return n;
        if (t.adet == 1) return aday_yaz(t, satir, n, azami, t.aday[0].dizin ? "/" : " ", sabit);
        yeni = aday_yaz(t, satir, n, azami, "", sabit);
        if (yeni == n && sabit == n) {
            t.sira = 1;
            yeni = aday_yaz(t, satir, n, azami, "", sabit);
        }
    }
    t.son_n = yeni;
    for (int i = 0; i < yeni; i++) t.son[i] = satir[i];
    return yeni;
}
uint32_t sinanan = 0;
int sinama_satiri(uint32_t* satir, const char* metin)
{
    int n = 0;
    while (*metin) satir[n++] = utf8_oku(metin);
    return n;
}
int dene(const char* girdi, int tab, const char* beklenen, int azami = SATIR_AZAMI)
{
    static uint32_t satir[SATIR_AZAMI], hedef[SATIR_AZAMI];
    int n = sinama_satiri(satir, girdi), sabit = n;
    tamamlayici.son_n = -1;
    for (int i = 0; i < tab; i++) n = tamamla_ic(tamamlayici, satir, n, azami, sabit);
    const int m = sinama_satiri(hedef, beklenen);
    bool dogru = n == m;
    for (int i = 0; dogru && i < n; i++) dogru = satir[i] == hedef[i];
    if (!dogru) {
        seri::yaz("tamamlama oz sinama: '");
        seri::yaz(girdi);
        seri::yaz("' -> '");
        for (int i = 0; i < n; i++) seri::yaz_utf8(satir[i]);
        seri::yaz("', beklenen '");
        seri::yaz(beklenen);
        seri::yaz("'\n");
        cokme::panik("tamamlama oz sinama: satir yanlis tamamlandi");
    }
    sinanan++;
    return sabit;
}

}

int tamamla(uint32_t* satir, int n, int azami, int& sabit) { return tamamla_ic(tamamlayici, satir, n, azami, sabit); }
void tamamla_oz_sinama()
{
    if (dene("yar", 1, "yardim ") != 3) cokme::panik("tamamlama oz sinama: yazilan onek yeniden yazildi");
    dene("+de", 1, "+denetim ");
    dene("+", 1, "+ag");
    dene("+", 2, "+denetim");
    dene("+", 9, "+yaz");
    dene("+", 10, "+ag");
    dene("+k", 1, "+kart ");
    dene("+di", 1, "+dinle ");
    dene("+e", 1, "+ekran ");
    dene("sha", 1, "sha256 ");
    dene("+yaz sha", 1, "+yaz sha256 ");
    dene("/pro", 1, "/prog/");
    dene("prog/zayif_h", 1, "/prog/zayif_hedef ");
    if (dene("sha256 /prog/ZAYIF_H", 1, "sha256 /prog/zayif_hedef ") != 13) cokme::panik("tamamlama oz sinama: harf buyuklugu duzeltilmedi");
    dene("calistir zayif", 1, "calistir zayif_hedef ");
    dene("calistir +ag bagl", 1, "calistir +ag baglan ");
    dene("calistir merh", 1, "calistir merhaba ");
    dene("yok_boyle", 1, "yok_boyle");
    dene("cat /yok/x", 2, "cat /yok/x");
    dene("yar", 1, "yar", 6);
    dene("yar", 1, "yardim ", 7);
    static uint32_t satir[SATIR_AZAMI];
    int n = sinama_satiri(satir, "+"), sabit;
    tamamlayici.son_n = -1;
    n = tamamla_ic(tamamlayici, satir, n, SATIR_AZAMI, sabit);
    satir[1] = 'y';
    satir[2] = 'a';
    n = tamamla_ic(tamamlayici, satir, n, SATIR_AZAMI, sabit);
    if (n != 7 || satir[1] != 'y' || satir[3] != 'k') cokme::panik("tamamlama oz sinama: degisen satirda eski adaylar surdu");
    n = tamamla_ic(tamamlayici, satir, 2, SATIR_AZAMI, sabit);
    if (n != 7 || satir[3] != 'k') cokme::panik("tamamlama oz sinama: kisalan satirda eski adaylar surdu");
    tamamlayici.son_n = -1;
    static struct {
        Tamamlayici t;
        uint64_t nobet;
    } kap;
    constexpr uint64_t NOBET = 0x5A5A5A5A5A5A5A5A;
    kap.nobet = NOBET;
    char ad[] = "a000";
    for (uint32_t tur = 0; tur < 2; tur++) {
        kap.t.adet = 0;
        for (uint32_t i = 0; i < ADAY_AZAMI + 40; i++) {
            const uint32_t v = tur ? ADAY_AZAMI + 39 - i : i;
            ad[1] = static_cast<char>('0' + v / 100);
            ad[2] = static_cast<char>('0' + v / 10 % 10);
            ad[3] = static_cast<char>('0' + v % 10);
            aday_ekle(kap.t, ad, false);
        }
        if (kap.nobet != NOBET || kap.t.adet != ADAY_AZAMI || kiyasla(kap.t.aday[0].ad, "a000") || kiyasla(kap.t.aday[ADAY_AZAMI - 1].ad, "a127"))
            cokme::panik("tamamlama oz sinama: aday dizisi sinirini korumadi");
    }
    kap.t.adet = 0;
    aday_ekle(kap.t, "x", false);
    aday_ekle(kap.t, "x", false);
    if (kap.t.adet != 1) cokme::panik("tamamlama oz sinama: ayni aday iki kez eklendi");
    kap.t.adet = 0;
    dizinden_topla(kap.t, "/prog", "", ".rai");
    if (kap.t.adet) cokme::panik("tamamlama oz sinama: uzantisi tutmayan dosya arac sayildi");
    seri::yaz("tamamlama oz sinama: ");
    seri::yaz_sayi(sinanan + 6);
    seri::yaz(" durum dogru (komut, izin, yol, program, dongu, sinir).\n");
}

namespace {

bool komut_calistir(const uint32_t* satir, int uzunluk)
{
    static char tampon[SATIR_AZAMI * 4 + 7];
    char* sozcuk[AZAMI_SOZCUK];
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
    else if (ayni(sozcuk[0], "ag")) ag::durum_yaz();
    else if (ayni(sozcuk[0], "ping")) ping(n, sozcuk);
    else if (ayni(sozcuk[0], "programlar")) surec::programlari_yaz();
    else if (ayni(sozcuk[0], "diller") && n == 1) surec::dilleri_yaz();
    else if (ayni(sozcuk[0], "kart") && n == 1) kart::durum_yaz();
    else if (ayni(sozcuk[0], "kart")) seri::yaz("kart: karta erisim icin calistir +kart kart sor|yaz|dinle|sohbet ...\n");
    else if (ayni(sozcuk[0], "calistir")) calistir_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "rs")) rs_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "airblade")) airblade_komutu(n);
    else if (ayni(sozcuk[0], "ps")) ps_komutu();
    else if (ayni(sozcuk[0], "fare")) fare::durum_yaz();
    else if (ayni(sozcuk[0], "klavye")) klavye::durum_yaz();
    else if (ayni(sozcuk[0], "imlec")) pencere::imlec_yaz();
    else if (ayni(sozcuk[0], "saat")) saat_komutu();
    else if (ayni(sozcuk[0], "pencere")) pencere_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "oldur")) oldur_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "bekle")) bekle_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "root")) root_komutu(n);
    else if (ayni(sozcuk[0], "cik") && n == 1) cik_komutu();
    else if (ayni(sozcuk[0], "denetim")) denetim_komutu(n);
    else return arac_komutu(n, sozcuk);
    return true;
}

}

bool calistir(const uint32_t* satir, int uzunluk)
{
    return komut_calistir(satir, uzunluk) || betik_satiri(satir, uzunluk);
}
bool parola_kipinde() { return parola_bekleniyor; }
void parola_vazgec() { parola_bekleniyor = false; }
void parola_bitti(const uint32_t* satir, int uzunluk, bool asti, const char* kaynak)
{
    parola_bekleniyor = false;
    static char bayt[SATIR_AZAMI * 4];
    uint32_t b = 0;
    for (int i = 0; i < uzunluk; i++) b += utf8_yaz(satir[i], bayt + b);
    const bool dogru = yetki::parola_sina(bayt, b, !asti);
    yetki::sil(bayt, b);
    uint32_t kb = 0;
    while (kaynak[kb]) kb++;
    denetim::kaydet(dogru ? denetim::Olay::RootGiris : denetim::Olay::RootYanlis, 0, "kabuk", asti ? 1 : 0, 0, kaynak, kb);
    if (!dogru) {
        zaman::bekle_ms(yetki::ceza_ms());
        seri::yaz("root: parola yanlis\n");
        return;
    }
    seri::yaz("root oturumu acildi; izinler + ile verilir, cik ile donulur\n");
    if (yetki::varsayilan_parola()) seri::yaz("uyari: varsayilan parola kullaniliyor; RAIDEN_ROOT_PAROLA ile derleyip degistirin\n");
}
const char* istem() { return yetki::root_mu() ? "raiden# " : "raiden> "; }
void masaustunden_ac()
{
    if (const uint64_t var = surec::ada_gore_bul("gezgin")) {
        seri::yaz(pencere::sahibinkini_one_al(var) ? "masaustu: gezgin one alindi\n" : "masaustu: gezgin zaten aciliyor\n");
        return;
    }
    const bool root = yetki::root_mu();
    const uint64_t k = surec::baslat("gezgin", abi::YET_EKRAN | (root ? abi::YET_YAZ : 0));
    if (!k) {
        seri::yaz("masaustu: gezgin acilamadi\n");
        return;
    }
    seri::yaz("masaustu: surec ");
    seri::yaz_sayi(k);
    seri::yaz(root ? " basladi: gezgin +ekran +yaz\n" : " basladi: gezgin +ekran\n");
}

}
