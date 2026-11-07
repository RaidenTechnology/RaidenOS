#include "../user/rt/abi.hpp"
#include "kabuk.hpp"
#include "ag/ag.hpp"
#include "denetim.hpp"
#include "dosya/dosya.hpp"
#include "surec/surec.hpp"
#include "surucu/seri.hpp"
#include "yetki.hpp"
#include "zaman.hpp"

namespace kabuk {

namespace {

constexpr int AZAMI_SOZCUK = 8;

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

bool yetenek_coz(const char* s, uint32_t& yetenek)
{
    if (ayni(s, "+ag")) yetenek |= abi::YET_AG;
    else if (ayni(s, "+tara")) yetenek |= abi::YET_TARA;
    else if (ayni(s, "+yaz")) yetenek |= abi::YET_YAZ;
    else if (ayni(s, "+yakala")) yetenek |= abi::YET_YAKALA;
    else if (ayni(s, "+sina")) yetenek |= abi::YET_SINA;
    else return false;
    return true;
}

// Süreçlere izni yalnızca root verir. Süreçler başka süreç başlatamaz: tek kapı burası.
bool izin_verilebilir(uint32_t yetenek)
{
    if (!yetenek || yetki::root_mu()) return true;
    seri::yaz("izin vermek root ister: once root yazin\n");
    char ek[32];
    uint32_t b = 0;
    const auto ekle = [&](uint32_t bit, const char* ad) {
        if (!(yetenek & bit)) return;
        for (const char* p = ad; *p; p++) ek[b++] = *p;
    };
    ekle(abi::YET_AG, "+ag");
    ekle(abi::YET_TARA, "+tara");
    ekle(abi::YET_YAZ, "+yaz");
    ekle(abi::YET_YAKALA, "+yakala");
    ekle(abi::YET_SINA, "+sina");
    denetim::kaydet(denetim::Olay::YetkiReddi, 0, "kabuk", yetenek, 0, ek, b);
    return false;
}

// Root olmayan kabukta root işi istendi: kullanım kuralı ama iz bırakır.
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

void yardim()
{
    seri::yaz("Komutlar:\n");
    seri::yaz("  yardim              bu liste\n");
    seri::yaz("  ag                  adres, ARP tablosu, sayaclar\n");
    seri::yaz("  ping <ip> [adet]    yanki istegi (1-100, varsayilan 4)\n");
    seri::yaz("  programlar          gomulu kullanici programlari\n");
    seri::yaz("  calistir [+ag] [+tara] [+yaz] [+yakala] [+sina] <program> [arg]  halka 3'te surec; izinler + ile verilir\n");
    seri::yaz("  rs [+ag] [+tara] [+yaz] [+yakala] [+sina] [dosya.rai]  RaidenScript: dosya yoksa etkilesimli; terminal ona gecer\n");
    seri::yaz("  ls cat hexdump mkdir rm yaz duzenle  /bin'deki RaidenScript araclari; yazan: +yaz rm /veri/a\n");
    seri::yaz("  sha256 strings entropi elf  dosya inceleme; programlar /prog altinda\n");
    seri::yaz("  scarletquartz [yol]         root: yolu okuyarak acik arar, yerini raporlar\n");
    seri::yaz("  +sina scarletquartz --sina <yol> [deneme]  root: calistirilabilenleri ornek girdiyle sinar\n");
    seri::yaz("  +tara tara <ip> [bas-son]   yerel agda port tarar\n");
    seri::yaz("  +ag baglan <ip> <port> [metin]  TCP; +ag http <ip> <port> [yol]  GET\n");
    seri::yaz("  +ag dns <ad> [sunucu] [port]  A kaydini sorar\n");
    seri::yaz("  +yakala paket [adet] [x]    bu makinenin cercevelerini cozer\n");
    seri::yaz("  1 + 2, x = 5, print(x), include sys  RaidenScript satiri: dogrudan yazilir, .cik kabuga doner\n");
    seri::yaz("                      izin basa yazilir: +yaz include fs\n");
    seri::yaz("  bekle <ms>          betikte sira icin kabugu bekletir\n");
    seri::yaz("  ps                  surecler\n");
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
    // Program adından önceki +izinler: yetkiyi burada kullanıcı verir.
    int i = 1;
    uint32_t yetenek = 0;
    bool iyi = true;
    for (; i < n && s[i][0] == '+'; i++) iyi = yetenek_coz(s[i], yetenek) && iyi;
    if (!iyi || i >= n) {
        seri::yaz("kullanim: calistir [+ag] [+tara] [+yaz] [+yakala] [+sina] <program> [argumanlar]; liste icin: programlar\n");
        return;
    }
    if (!izin_verilebilir(yetenek)) return;
    const uint64_t k = surec::baslat(s[i], yetenek, n - i - 1, s + i + 1);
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

// RaidenScript ön planda: terminal ona geçer, bitince kabuk döner. Ctrl+C keser.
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

// Yalnızca root kabuğunda açılır. Bu bir yetki sınırı değil, kullanım kuralıdır: okumak herkese
// açık, rs /bin/scarletquartz.rai aynı okumayı yapar.
constexpr const char* ROOT_ARACLARI[] = {"scarletquartz"};

// Yerleşik olmayan komut: /bin/<ad>.rai varsa RaidenScript ön planda çalıştırır.
// Başına izin yazılabilir: +yaz rm /veri/a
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

// Kabuk komutu olmayan satır dili andırıyorsa. Düz sözcük ("lss") betik sayılmaz: yazım
// yanlışı istemi değiştirmesin. Anahtar sözcükler yalnızca deyim başlatanlar.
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

// Satır olduğu gibi gider: sözcük sınırı komutlar içindir.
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
    if (n != 2 || !sayi_coz(s[1], ms) || ms > 60000) {
        seri::yaz("kullanim: bekle <ms: en cok 60000>\n");
        return;
    }
    zaman::bekle_ms(ms);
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

// Kayıt başkalarının denemelerini de gösterir: root ister.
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

} // namespace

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

// Boşluklardan bölünür; Türkçe harf argümanlarda geçerli.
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
    else if (ayni(sozcuk[0], "calistir")) calistir_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "rs")) rs_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "ps")) surec::listele();
    else if (ayni(sozcuk[0], "oldur")) oldur_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "bekle")) bekle_komutu(n, sozcuk);
    else if (ayni(sozcuk[0], "root")) root_komutu(n);
    else if (ayni(sozcuk[0], "cik") && n == 1) cik_komutu();
    else if (ayni(sozcuk[0], "denetim")) denetim_komutu(n);
    else return arac_komutu(n, sozcuk);
    return true;
}

} // namespace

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
    // Kayda parola girmez, yalnız denemenin nereden geldiği.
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

} // namespace kabuk
