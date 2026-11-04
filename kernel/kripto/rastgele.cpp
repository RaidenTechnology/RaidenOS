#include "rastgele.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

namespace rastgele {

namespace {

constexpr uint32_t BLOK = 64, ANAHTAR_BOY = 32;

uint32_t anahtar[8];
uint64_t sayac;
uint64_t havuz[4];
uint32_t havuz_sira;
Kaynak etkin = Kaynak::Zayif;

constexpr uint32_t sol32(uint32_t x, int n) { return x << n | x >> (32 - n); }
constexpr uint64_t sol64(uint64_t x, int n) { return x << n | x >> (64 - n); }

void ceyrek(uint32_t* d, int a, int b, int c, int e)
{
    d[a] += d[b]; d[e] = sol32(d[e] ^ d[a], 16);
    d[c] += d[e]; d[b] = sol32(d[b] ^ d[c], 12);
    d[a] += d[b]; d[e] = sol32(d[e] ^ d[a], 8);
    d[c] += d[e]; d[b] = sol32(d[b] ^ d[c], 7);
}

// RFC 8439 2.3
void blok(const uint32_t* k, uint32_t ctr, const uint32_t* nonce, uint8_t* cikti)
{
    uint32_t ilk[16] = {0x61707865, 0x3320646E, 0x79622D32, 0x6B206574};
    for (int i = 0; i < 8; i++) ilk[4 + i] = k[i];
    ilk[12] = ctr;
    for (int i = 0; i < 3; i++) ilk[13 + i] = nonce[i];
    uint32_t d[16];
    for (int i = 0; i < 16; i++) d[i] = ilk[i];
    for (int tur = 0; tur < 10; tur++) {
        ceyrek(d, 0, 4, 8, 12);
        ceyrek(d, 1, 5, 9, 13);
        ceyrek(d, 2, 6, 10, 14);
        ceyrek(d, 3, 7, 11, 15);
        ceyrek(d, 0, 5, 10, 15);
        ceyrek(d, 1, 6, 11, 12);
        ceyrek(d, 2, 7, 8, 13);
        ceyrek(d, 3, 4, 9, 14);
    }
    for (int i = 0; i < 16; i++) {
        const uint32_t v = d[i] + ilk[i];
        for (int j = 0; j < 4; j++) cikti[i * 4 + j] = static_cast<uint8_t>(v >> (8 * j));
    }
}

void sil(void* p, uint64_t boy)
{
    volatile uint8_t* b = static_cast<volatile uint8_t*>(p);
    for (uint64_t i = 0; i < boy; i++) b[i] = 0;
}

// İlk bloğun ilk 32 baytı yeni anahtar, gerisi çıktı. Sayaç anahtarla birlikte ilerler ama
// tekrar etmemesi anahtarın değişmesinden de bağımsız olsun diye saklı.
void uret(uint32_t* k, uint64_t& ctr, uint8_t* hedef, uint64_t boy)
{
    uint8_t b[BLOK];
    uint32_t yeni[8];
    uint64_t yazilan = 0;
    bool ilk = true;
    while (ilk || yazilan < boy) {
        const uint32_t nonce[3] = {static_cast<uint32_t>(ctr >> 32), 0, 0};
        blok(k, static_cast<uint32_t>(ctr), nonce, b);
        ctr++;
        uint32_t i = 0;
        if (ilk) {
            for (int w = 0; w < 8; w++) yeni[w] = static_cast<uint32_t>(b[w * 4]) | static_cast<uint32_t>(b[w * 4 + 1]) << 8 | static_cast<uint32_t>(b[w * 4 + 2]) << 16 | static_cast<uint32_t>(b[w * 4 + 3]) << 24;
            i = ANAHTAR_BOY;
            ilk = false;
        }
        for (; i < BLOK && yazilan < boy; i++) hedef[yazilan++] = b[i];
    }
    for (int w = 0; w < 8; w++) k[w] = yeni[w];
    sil(b, sizeof b);
    sil(yeni, sizeof yeni);
}

// Havuzu anahtara katar. XOR: anahtar saldırganın bilmediği sürece bilinen havuz zarar vermez.
void karistir()
{
    for (int i = 0; i < 4; i++) {
        anahtar[i * 2] ^= static_cast<uint32_t>(havuz[i]);
        anahtar[i * 2 + 1] ^= static_cast<uint32_t>(havuz[i] >> 32);
        havuz[i] = 0;
    }
}

bool rdrand64(uint64_t& v)
{
    for (int i = 0; i < 10; i++) {
        uint8_t tamam;
        __asm__ volatile("rdrand %0; setc %1" : "=r"(v), "=qm"(tamam) : : "cc");
        if (tamam) return true;
    }
    return false;
}

// RDSEED boşalabilir; Intel beklemeyle yeniden denemeyi söylüyor.
bool rdseed64(uint64_t& v)
{
    for (int i = 0; i < 256; i++) {
        uint8_t tamam;
        __asm__ volatile("rdseed %0; setc %1" : "=r"(v), "=qm"(tamam) : : "cc");
        if (tamam) return true;
        __asm__ volatile("pause");
    }
    return false;
}

// Bazı işlemciler "başarılı" deyip hep aynı değeri döndürdü (0 ya da ~0).
bool donanim_gecerli(const uint64_t* w)
{
    for (int i = 0; i < 4; i++) {
        if (w[i] == 0 || w[i] == ~0ull) return false;
        for (int j = 0; j < i; j++) if (w[i] == w[j]) return false;
    }
    return true;
}

bool tohum_al(bool (*oku)(uint64_t&))
{
    uint64_t w[4];
    for (uint64_t& v : w) if (!oku(v)) return false;
    if (!donanim_gecerli(w)) return false;
    for (int i = 0; i < 4; i++) olay(w[i]);
    sil(w, sizeof w);
    return true;
}

} // namespace

void olay(uint64_t deger)
{
    uint64_t& h = havuz[havuz_sira++ & 3];
    h = (sol64(h, 23) ^ deger) * 0x9E3779B97F4A7C15ull;
}

void kur()
{
    const bool rdrand_var = cpu::cpuid(1).ecx & (1u << 30);
    const bool rdseed_var = cpu::cpuid(0).eax >= 7 && (cpu::cpuid(7).ebx & (1u << 18));
    if (rdseed_var && tohum_al(rdseed64)) etkin = Kaynak::Rdseed;
    else if (rdrand_var && tohum_al(rdrand64)) etkin = Kaynak::Rdrand;

    // Donanım olsa da katılır: tek kaynağa güvenilmesin. Yalnız kaldığında zayıf sayılır,
    // çünkü sanal makinede bu farklar öngörülebilir olabilir.
    for (uint32_t i = 0; i < 4096; i++) {
        const uint64_t bas = cpu::tsc();
        for (volatile uint32_t j = 0; j < (i & 15); j = j + 1) {}
        olay(cpu::tsc() - bas);
        olay(bas);
    }
    karistir();
    uint8_t cop[BLOK];
    uret(anahtar, sayac, cop, sizeof cop);
    sil(cop, sizeof cop);

    seri::yaz("Rastgele  : ChaCha20; kaynak ");
    seri::yaz(etkin == Kaynak::Rdseed ? "RDSEED\n" : etkin == Kaynak::Rdrand ? "RDRAND\n" : "zamanlama (zayif): gecerli donanim ureteci yok\n");
}

void doldur(void* hedef, uint64_t boy)
{
    cpu::KesmesizBolge bolge;
    uint64_t v;
    if (etkin != Kaynak::Zayif && rdrand64(v)) olay(v);
    karistir();
    uret(anahtar, sayac, static_cast<uint8_t*>(hedef), boy);
}

uint32_t u32()
{
    uint32_t v;
    doldur(&v, sizeof v);
    return v;
}

Kaynak kaynak() { return etkin; }

void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    const auto ayni = [](const uint8_t* a, const uint8_t* b, uint32_t n) {
        for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) return false;
        return true;
    };

    // RFC 8439 2.3.2
    static const uint8_t RFC[BLOK] = {
        0x10, 0xF1, 0xE7, 0xE4, 0xD1, 0x3B, 0x59, 0x15, 0x50, 0x0F, 0xDD, 0x1F, 0xA3, 0x20, 0x71, 0xC4,
        0xC7, 0xD1, 0xF4, 0xC7, 0x33, 0xC0, 0x68, 0x03, 0x04, 0x22, 0xAA, 0x9A, 0xC3, 0xD4, 0x6C, 0x4E,
        0xD2, 0x82, 0x64, 0x46, 0x07, 0x9F, 0xAA, 0x09, 0x14, 0xC2, 0xD7, 0x05, 0xD9, 0x8B, 0x02, 0xA2,
        0xB5, 0x12, 0x9C, 0xD1, 0xDE, 0x16, 0x4E, 0xB9, 0xCB, 0xD0, 0x83, 0xE8, 0xA2, 0x50, 0x3C, 0x4E};
    const uint32_t k_rfc[8] = {0x03020100, 0x07060504, 0x0B0A0908, 0x0F0E0D0C, 0x13121110, 0x17161514, 0x1B1A1918, 0x1F1E1D1C};
    const uint32_t n_rfc[3] = {0x09000000, 0x4A000000, 0};
    uint8_t b[BLOK], b2[BLOK];
    blok(k_rfc, 1, n_rfc, b);
    sina(ayni(b, RFC, BLOK), "rastgele: chacha20 RFC vektoru tutmadi");

    // uret: ilk bloğun 32 baytı yeni anahtar, çıktı boşluksuz sürer.
    {
        const uint32_t sifir[3] = {0, 0, 0};
        uint32_t k[8];
        for (int i = 0; i < 8; i++) k[i] = k_rfc[i];
        uint64_t c = 5;
        uint8_t cikti[40];
        for (uint8_t& v : cikti) v = 0xA5;
        uret(k, c, cikti, 33);
        blok(k_rfc, 5, sifir, b);
        blok(k_rfc, 6, sifir, b2);
        sina(ayni(cikti, b + ANAHTAR_BOY, ANAHTAR_BOY), "rastgele: cikti anahtarla ortusuyor");
        sina(cikti[32] == b2[0] && cikti[33] == 0xA5, "rastgele: blok siniri yanlis");
        sina(c == 7, "rastgele: sayac ilerlemedi");
        bool yenilendi = true;
        for (int w = 0; w < 8; w++) {
            const uint32_t v = static_cast<uint32_t>(b[w * 4]) | static_cast<uint32_t>(b[w * 4 + 1]) << 8 | static_cast<uint32_t>(b[w * 4 + 2]) << 16 | static_cast<uint32_t>(b[w * 4 + 3]) << 24;
            if (k[w] != v) yenilendi = false;
        }
        sina(yenilendi, "rastgele: anahtar yenilenmedi");
    }

    // Donanım çıktısının elenmesi.
    {
        const uint64_t iyi[4] = {1, 2, 3, 4}, sifirli[4] = {1, 2, 0, 4}, birli[4] = {~0ull, 2, 3, 4}, tekrar[4] = {7, 2, 3, 7};
        sina(donanim_gecerli(iyi), "rastgele: iyi tohum reddedildi");
        sina(!donanim_gecerli(sifirli), "rastgele: sifir tohum kabul edildi");
        sina(!donanim_gecerli(birli), "rastgele: birli tohum kabul edildi");
        sina(!donanim_gecerli(tekrar), "rastgele: tekrarli tohum kabul edildi");
    }

    // Havuz: olay iz bırakır, karıştırma anahtara taşır ve boşaltır.
    {
        cpu::KesmesizBolge bolge;
        karistir();
        uint32_t onceki[8];
        for (int i = 0; i < 8; i++) onceki[i] = anahtar[i];
        karistir();
        bool degismedi = true;
        for (int i = 0; i < 8; i++) if (anahtar[i] != onceki[i]) degismedi = false;
        sina(degismedi, "rastgele: bos havuz anahtari degistirdi");
        for (int i = 0; i < 4; i++) olay(0x1234);
        bool dolu = true;
        for (const uint64_t h : havuz) if (h == 0) dolu = false;
        sina(dolu, "rastgele: olay havuza gecmedi");
        uint64_t kopya[4];
        for (int i = 0; i < 4; i++) kopya[i] = havuz[i];
        karistir();
        for (int i = 0; i < 4; i++) {
            sina(anahtar[i * 2] == (onceki[i * 2] ^ static_cast<uint32_t>(kopya[i])), "rastgele: havuz anahtara gecmedi");
            sina(anahtar[i * 2 + 1] == (onceki[i * 2 + 1] ^ static_cast<uint32_t>(kopya[i] >> 32)), "rastgele: havuz anahtara gecmedi");
        }
        for (const uint64_t h : havuz) sina(h == 0, "rastgele: havuz bosalmadi");

        // doldur da katar: katmasaydı kesme olayları hiçbir çıktıya ulaşmazdı.
        for (int i = 0; i < 4; i++) olay(0x5678);
        uint8_t tek;
        doldur(&tek, 1);
        for (const uint64_t h : havuz) sina(h == 0, "rastgele: doldur havuzu katmadi");
    }

    // Zamanlayıcı kesmesi havuza iz bırakmalı: donanım yoksa elde kalan tek akış bu.
    zaman::bekle_ms(10);
    {
        cpu::KesmesizBolge bolge;
        bool iz = false;
        for (const uint64_t h : havuz) if (h != 0) iz = true;
        sina(iz, "rastgele: kesmeler havuza gecmiyor");
    }

    // doldur: çıktılar farklı, anahtar yenilenir, boy aşılmaz.
    {
        uint32_t onceki[8];
        for (int i = 0; i < 8; i++) onceki[i] = anahtar[i];
        uint8_t a[32], c[32];
        doldur(a, sizeof a);
        doldur(c, sizeof c);
        sina(!ayni(a, c, sizeof a), "rastgele: iki cikti ayni");
        bool ayni_anahtar = true;
        for (int i = 0; i < 8; i++) if (anahtar[i] != onceki[i]) ayni_anahtar = false;
        sina(!ayni_anahtar, "rastgele: doldur anahtari yenilemedi");
        sina(u32() != u32(), "rastgele: u32 tekrarladi");

        static uint8_t tampon[4096 + 16];
        static const uint32_t BOYLAR[] = {0, 1, 31, 32, 33, 63, 64, 65, 96, 97, 128, 4096};
        for (const uint32_t n : BOYLAR) {
            for (uint8_t& v : tampon) v = 0xA5;
            doldur(tampon, n);
            bool sinir = true;
            for (uint32_t i = n; i < sizeof tampon; i++) if (tampon[i] != 0xA5) sinir = false;
            sina(sinir, "rastgele: tampon asildi");
            // 16 bayt ve üstünde hepsinin 0xA5 kalması doldurulmadı demektir.
            bool yazildi = n < 16;
            for (uint32_t i = 0; i < n; i++) if (tampon[i] != 0xA5) yazildi = true;
            sina(yazildi, "rastgele: tampon doldurulmadi");
        }
    }

    // Dağılım: 64 KiB'de bit dengesi ve her bayt değeri. Kaba bir kapı, istatistik sınaması değil.
    {
        static uint8_t tampon[65536];
        doldur(tampon, sizeof tampon);
        uint64_t birler = 0;
        static bool goruldu[256];
        for (const uint8_t v : tampon) {
            goruldu[v] = true;
            for (int i = 0; i < 8; i++) birler += v >> i & 1;
        }
        const uint64_t toplam = sizeof tampon * 8;
        sina(birler > toplam * 49 / 100 && birler < toplam * 51 / 100, "rastgele: bit dengesi bozuk");
        bool hepsi = true;
        for (const bool g : goruldu) if (!g) hepsi = false;
        sina(hepsi, "rastgele: eksik bayt degeri");
    }

    seri::yaz("rastgele oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" durum dogru.\n");
}

} // namespace rastgele
