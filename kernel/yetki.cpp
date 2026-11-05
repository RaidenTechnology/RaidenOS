#include "yetki.hpp"
#include "../user/rt/sha256_ham.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"

#include "root_parola.inc"

namespace yetki {

namespace {

constexpr uint32_t OZET = 32, BLOK = 64;
constexpr uint32_t CEZA_ILK_MS = 1000, CEZA_AZAMI_MS = 30000;

// Yalnızca kabuk görevi yazar ve okur; süreçler buna ulaşamaz.
bool root = false;
uint32_t yanlis = 0;

// RFC 8018, 32 baytlık çıktı: tek blok. HMAC'in iki pedi bir kez işlenir, yinelemede kopyalanır.
void pbkdf2(const void* parola, uint32_t boy, const uint8_t* tuz, uint32_t tuz_boy, uint32_t yineleme, uint8_t* cikti)
{
    uint8_t anahtar[BLOK] = {};
    if (boy > BLOK) {
        Sha256Ham h;
        h.ekle(parola, boy);
        h.bitir(anahtar);
    } else {
        const auto* p = static_cast<const uint8_t*>(parola);
        for (uint32_t i = 0; i < boy; i++) anahtar[i] = p[i];
    }
    uint8_t ped[BLOK];
    Sha256Ham ic, dis;
    for (uint32_t i = 0; i < BLOK; i++) ped[i] = anahtar[i] ^ 0x36;
    ic.ekle(ped, BLOK);
    for (uint32_t i = 0; i < BLOK; i++) ped[i] = anahtar[i] ^ 0x5C;
    dis.ekle(ped, BLOK);

    static constexpr uint8_t BLOK_NO[4] = {0, 0, 0, 1};
    uint8_t u[OZET];
    Sha256Ham a = ic;
    a.ekle(tuz, tuz_boy);
    a.ekle(BLOK_NO, sizeof BLOK_NO);
    a.bitir(u);
    Sha256Ham b = dis;
    b.ekle(u, OZET);
    b.bitir(u);
    for (uint32_t i = 0; i < OZET; i++) cikti[i] = u[i];
    for (uint32_t y = 1; y < yineleme; y++) {
        a = ic;
        a.ekle(u, OZET);
        a.bitir(u);
        b = dis;
        b.ekle(u, OZET);
        b.bitir(u);
        for (uint32_t i = 0; i < OZET; i++) cikti[i] ^= u[i];
    }
    sil(anahtar, sizeof anahtar);
    sil(ped, sizeof ped);
    sil(&ic, sizeof ic);
    sil(&dis, sizeof dis);
    sil(&a, sizeof a);
    sil(&b, sizeof b);
    sil(u, sizeof u);
}

// Süre, ilk tutmayan baytın yerini söylemesin.
bool ayni_mi(const uint8_t* x, const uint8_t* y, uint32_t boy)
{
    uint8_t fark = 0;
    for (uint32_t i = 0; i < boy; i++) fark |= x[i] ^ y[i];
    return !fark;
}

} // namespace

bool root_mu() { return root; }

bool parola_sina(const void* parola, uint32_t boy, bool gecerli)
{
    uint8_t ozet[OZET];
    pbkdf2(parola, boy, ROOT_TUZ, sizeof ROOT_TUZ, ROOT_YINELEME, ozet);
    const bool dogru = ayni_mi(ozet, ROOT_OZET, OZET) && gecerli;
    sil(ozet, sizeof ozet);
    if (dogru) {
        root = true;
        yanlis = 0;
    } else if (yanlis < 0xFFFF) {
        yanlis++;
    }
    return dogru;
}

void root_birak() { root = false; }

uint32_t ceza_ms()
{
    if (!yanlis) return 0;
    const uint32_t kat = yanlis > 6 ? 6 : yanlis - 1;
    const uint32_t ms = CEZA_ILK_MS << kat;
    return ms < CEZA_AZAMI_MS ? ms : CEZA_AZAMI_MS;
}

bool varsayilan_parola() { return ROOT_VARSAYILAN; }

void sil(void* hedef, uint32_t boy)
{
    auto* p = static_cast<volatile uint8_t*>(hedef);
    for (uint32_t i = 0; i < boy; i++) p[i] = 0;
}

void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    // Değerler Python hashlib ile üretildi; c=1 RFC 7914'teki vektör.
    static constexpr uint8_t ABC[OZET] = {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    static constexpr uint8_t C1[OZET] = {0x55, 0xac, 0x04, 0x6e, 0x56, 0xe3, 0x08, 0x9f, 0xec, 0x16, 0x91, 0xc2, 0x25, 0x44, 0xb6, 0x05, 0xf9, 0x41, 0x85, 0x21, 0x6d, 0xde, 0x04, 0x65, 0xe6, 0x8b, 0x9d, 0x57, 0xc2, 0x0d, 0xac, 0xbc};
    static constexpr uint8_t C3[OZET] = {0x92, 0xdf, 0x5c, 0x4c, 0xd7, 0xd9, 0x00, 0xab, 0x0b, 0x42, 0x33, 0x6e, 0xa6, 0x17, 0xca, 0xa1, 0xd3, 0x44, 0x0c, 0xb9, 0x3b, 0x8e, 0x8f, 0xb0, 0x3f, 0xe3, 0xb3, 0x17, 0x81, 0xc7, 0x23, 0xcc};
    static constexpr uint8_t UZUN[OZET] = {0xf5, 0x98, 0x27, 0x2d, 0x35, 0xe2, 0xca, 0x27, 0x6a, 0xc0, 0x76, 0x94, 0xcf, 0x01, 0x63, 0x6c, 0x4d, 0x64, 0x3a, 0xd3, 0x07, 0x59, 0x56, 0x47, 0x7c, 0xfd, 0xd8, 0x3e, 0xda, 0x46, 0xd9, 0xf6};
    static constexpr uint8_t TAM_BLOK[OZET] = {0xf4, 0x59, 0xa7, 0x95, 0x19, 0x1e, 0xa0, 0x1e, 0x1d, 0xb6, 0xd6, 0x6b, 0x76, 0xff, 0x06, 0x1e, 0x99, 0x1b, 0xa6, 0x5a, 0x80, 0xa1, 0x01, 0x14, 0x2e, 0xc0, 0x3c, 0x4d, 0x9e, 0x0c, 0xe0, 0xd2};
    static constexpr uint8_t TUZ[4] = {'s', 'a', 'l', 't'};
    uint8_t c[OZET];

    Sha256Ham h;
    h.ekle("abc", 3);
    h.bitir(c);
    sina(ayni_mi(c, ABC, OZET), "yetki: sha256 yanlis");

    pbkdf2("passwd", 6, TUZ, sizeof TUZ, 1, c);
    sina(ayni_mi(c, C1, OZET), "yetki: pbkdf2 tek yineleme yanlis");
    pbkdf2("passwd", 6, TUZ, sizeof TUZ, 3, c);
    sina(ayni_mi(c, C3, OZET), "yetki: pbkdf2 yineleme yanlis");

    // HMAC anahtarı bloktan uzunsa önce özetlenir, bloğa eşitse olduğu gibi kullanılır.
    static uint8_t uzun[100];
    for (auto& b : uzun) b = 'p';
    pbkdf2(uzun, sizeof uzun, TUZ, sizeof TUZ, 3, c);
    sina(ayni_mi(c, UZUN, OZET), "yetki: uzun parola yanlis");
    for (auto& b : uzun) b = 'q';
    pbkdf2(uzun, BLOK, TUZ, sizeof TUZ, 2, c);
    sina(ayni_mi(c, TAM_BLOK, OZET), "yetki: blok boyu parola yanlis");

    // Her bayt sayılır: yalnız sonu tutmayan da yanlıştır.
    uint8_t d[OZET];
    for (uint32_t i = 0; i < OZET; i++) d[i] = C1[i];
    sina(ayni_mi(d, C1, OZET), "yetki: esit ozet farkli sayildi");
    static constexpr uint32_t UCLAR[] = {0, OZET - 1};
    for (const uint32_t i : UCLAR) {
        d[i] ^= 0x80;
        sina(!ayni_mi(d, C1, OZET), "yetki: farkli ozet esit sayildi");
        d[i] ^= 0x80;
    }

    sil(d, sizeof d);
    bool hepsi_sifir = true;
    for (const uint8_t b : d) hepsi_sifir = hepsi_sifir && !b;
    sina(hepsi_sifir, "yetki: sil bellegi silmedi");

    // Ceza artar, tavanda kalır, doğru parola sıfırlar. Açılışta oturum kapalı olmalı.
    sina(!root && !ceza_ms(), "yetki: acilista oturum acik");
    yanlis = 1;
    sina(ceza_ms() == CEZA_ILK_MS, "yetki: ilk ceza yanlis");
    yanlis = 3;
    sina(ceza_ms() == CEZA_ILK_MS * 4, "yetki: ceza artmiyor");
    yanlis = 0xFFFF;
    sina(ceza_ms() == CEZA_AZAMI_MS, "yetki: ceza tavani yanlis");
    yanlis = 0;

    seri::yaz("yetki oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" durum dogru.\n");
}

} // namespace yetki
