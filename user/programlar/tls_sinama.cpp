#include "../rt/raiden.hpp"
#include "../rt/tls_sunucu.hpp"

using namespace raiden;

namespace {

kripto::TlsSunucu sun;
uint8_t gizli[kripto::P256_GIZLI_BOY];
uint8_t sert[512];
uint32_t sert_boy;
char iz[65];
char satir[200];
char cevap[240];

bool anahtar_kur()
{
    uint8_t acik[kripto::P256_ACIK_BOY], seri[16];
    bool iyi = false;
    for (int i = 0; i < 8 && !iyi; i++) {
        if (rastgele(gizli, sizeof gizli) != sizeof gizli) return false;
        iyi = kripto::p256_acik(acik, gizli);
    }
    if (!iyi || rastgele(seri, sizeof seri) != sizeof seri) return false;
    sert_boy = kripto::tls_sertifika(sert, sizeof sert, gizli, seri, "airblade", "260101000000Z", "361231235959Z", nullptr);
    if (!sert_boy) return false;
    uint8_t oz[kripto::OZET_BOY];
    kripto::ozet(sert, sert_boy, oz);
    static constexpr char H[] = "0123456789abcdef";
    for (uint32_t i = 0; i < kripto::OZET_BOY; i++) {
        iz[2 * i] = H[oz[i] >> 4];
        iz[2 * i + 1] = H[oz[i] & 15];
    }
    iz[64] = 0;
    return true;
}

long satir_oku()
{
    uint32_t n = 0;
    for (;;) {
        char c;
        const long k = kripto::tls_oku(sun, &c, 1, 10000);
        if (k < 0) return -1;
        if (k == 0) return 0;
        if (c == '\n') break;
        if (n < sizeof satir - 1) satir[n++] = c >= 0x20 && c < 0x7F ? c : '?';
    }
    satir[n] = 0;
    return static_cast<long>(n) + 1;
}

void uyarilar()
{
    yaz(", gonderilen uyari ");
    yaz_sayi(sun.uyari);
    yaz(", gelen uyari ");
    yaz_sayi(sun.gelen);
    yaz("\n");
}

void hizmet(long no, long t)
{
    yaz("tls_sinama: baglanti ");
    yaz_sayi(static_cast<uint64_t>(no));
    const uint64_t bas = saat_ms();
    if (!kripto::tls_kabul(sun, t, gizli, sert, sert_boy, 10000)) {
        yaz(": el sikisma reddedildi");
        uyarilar();
        return;
    }
    yaz(": el sikisma tamam (");
    yaz_sayi(saat_ms() - bas);
    yaz(" ms)\n");
    for (;;) {
        const long r = satir_oku();
        if (r == 0) {
            yaz("tls_sinama: karsi taraf kapatti\n");
            return;
        }
        if (r < 0) {
            yaz("tls_sinama: okuma hatasi");
            uyarilar();
            return;
        }
        yaz("tls_sinama: satir ");
        yaz(satir);
        yaz("\n");
        const char* ek = satir;
        if (satir[0] == 'I' && satir[1] == 'Z' && satir[2] == ' ') {
            const bool es = ayni(satir + 3, iz);
            yaz(es ? "tls_sinama: parmak izi eslesti\n" : "tls_sinama: parmak izi farkli\n");
            ek = es ? "IZ ESLESTI" : "IZ FARKLI";
        }
        uint32_t m = 0;
        for (const char* p = "RAIDEN-TLS:"; *p; p++) cevap[m++] = *p;
        for (const char* p = ek; *p; p++) cevap[m++] = *p;
        cevap[m++] = '\n';
        if (!kripto::tls_yaz(sun, cevap, m)) {
            yaz("tls_sinama: yazma hatasi\n");
            return;
        }
    }
}

long sun_(long adet)
{
    const long d = tcp_dinle(8443);
    if (d == HATA_IZIN) {
        yaz("tls_sinama: izin yok dogru\n");
        return 0;
    }
    if (d < 0) return 3;
    if (!anahtar_kur()) return 2;
    yaz("tls_sinama: parmak izi ");
    yaz(iz);
    yaz("\ntls_sinama: 8443 dinleniyor\n");
    for (long i = 1; i <= adet; i++) {
        const long t = tcp_kabul(d, 60000);
        if (t < 0) return 4;
        hizmet(i, t);
        kripto::tls_bitir(sun);
        tcp_kapat(t);
    }
    tcp_dinle_kapat(d);
    yaz("tls_sinama: bitti\n");
    return 0;
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc != 3 || !ayni(argv[1], "sun")) return 1;
    long adet = 0;
    for (const char* p = argv[2]; *p; p++) {
        if (*p < '0' || *p > '9' || adet > 100) return 1;
        adet = adet * 10 + (*p - '0');
    }
    return adet ? sun_(adet) : 1;
}
