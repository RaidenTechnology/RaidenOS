#include "obek.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "fiziksel.hpp"
#include "sanal.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"

extern "C" void* memset(void*, int, size_t);

namespace obek {

namespace {

kilit::Kilit kilidi{"obek"};
constexpr uint64_t SAYFA      = pmm::SAYFA;
constexpr uint64_t DILIM      = 16 * 1024;
constexpr uint64_t BASLIK     = 256;
constexpr uint64_t BUYUK_ESIK = 2048;
constexpr int SINIF_SAYISI    = 8;
constexpr uint8_t ZEHIR       = 0xDF;
constexpr uint32_t IMZA_DILIM = 0x4D494C44;
constexpr uint32_t IMZA_BUYUK = 0x4B555942;
constexpr uint32_t IMZA_OLU   = 0;
struct Dilim {
    uint32_t imza;
    uint32_t sinif;
    uint32_t nesne_boyu;
    uint32_t kapasite;
    uint32_t kullanilan;
    uint32_t _bosluk;
    Dilim* onceki;
    Dilim* sonraki;
    void* bos_liste;
    uint64_t verildi[DILIM / 16 / 64];
};
static_assert(sizeof(Dilim) <= BASLIK);

struct Buyuk {
    uint32_t imza;
    uint32_t _bosluk;
    uint64_t sayfa;
};
static_assert(sizeof(Buyuk) <= BASLIK);

Dilim* siniflar[SINIF_SAYISI];
uint64_t sanal_ust = TABAN;
uint64_t sayfa_sayaci = 0;
constexpr int ARALIK_AZAMI = 512;
struct Aralik {
    uint64_t bas, boy;
};
Aralik bos_aralik[ARALIK_AZAMI];
int aralik_adet = 0;
uint64_t kayip_sanal = 0;
[[noreturn]] void bozuk(const void* p, const char* neden)
{
    seri::yaz("obek: ");
    seri::yaz_hex(reinterpret_cast<uint64_t>(p));
    seri::yaz(" -> ");
    seri::yaz(neden);
    seri::yaz("\n");
    cokme::panik("obek: bellek hatasi yakalandi");
}
uint64_t yuvarla(uint64_t boyut) { return (boyut + DILIM - 1) & ~(DILIM - 1); }
uint64_t sanal_ayir(uint64_t boyut)
{
    const uint64_t yuvarlak = yuvarla(boyut);
    for (int i = 0; i < aralik_adet; i++) {
        Aralik& r = bos_aralik[i];
        if (r.boy < yuvarlak) continue;
        const uint64_t a = r.bas;
        r.bas += yuvarlak;
        r.boy -= yuvarlak;
        if (!r.boy) {
            for (int j = i; j + 1 < aralik_adet; j++) bos_aralik[j] = bos_aralik[j + 1];
            aralik_adet--;
        }
        return a;
    }
    if (yuvarlak > SON - sanal_ust) return 0;
    const uint64_t a = sanal_ust;
    sanal_ust += yuvarlak;
    return a;
}
void sanal_birak(uint64_t a, uint64_t boyut)
{
    const uint64_t yuvarlak = yuvarla(boyut);
    if (a + yuvarlak == sanal_ust) {
        sanal_ust = a;
        if (aralik_adet && bos_aralik[aralik_adet - 1].bas + bos_aralik[aralik_adet - 1].boy == sanal_ust)
            sanal_ust = bos_aralik[--aralik_adet].bas;
        return;
    }
    int i = 0;
    while (i < aralik_adet && bos_aralik[i].bas < a) i++;
    const bool sol = i > 0 && bos_aralik[i - 1].bas + bos_aralik[i - 1].boy == a;
    const bool sag = i < aralik_adet && a + yuvarlak == bos_aralik[i].bas;
    if (sol && sag) {
        bos_aralik[i - 1].boy += yuvarlak + bos_aralik[i].boy;
        for (int j = i; j + 1 < aralik_adet; j++) bos_aralik[j] = bos_aralik[j + 1];
        aralik_adet--;
    } else if (sol) {
        bos_aralik[i - 1].boy += yuvarlak;
    } else if (sag) {
        bos_aralik[i].bas = a;
        bos_aralik[i].boy += yuvarlak;
    } else if (aralik_adet == ARALIK_AZAMI) {
        kayip_sanal += yuvarlak;
        return;
    } else {
        for (int j = aralik_adet; j > i; j--) bos_aralik[j] = bos_aralik[j - 1];
        bos_aralik[i] = {a, yuvarlak};
        aralik_adet++;
    }
}
void sayfalari_kaldir(uint64_t sanal, uint64_t sayfa)
{
    for (uint64_t i = 0; i < sayfa; i++) {
        const uint64_t f = vmm::kaldir(sanal + i * SAYFA);
        if (!f) cokme::panik("obek: eslenmemis sayfa kaldirilmak istendi");
        pmm::birak(f);
    }
}
bool sayfalari_esle(uint64_t sanal, uint64_t sayfa)
{
    for (uint64_t i = 0; i < sayfa; i++) {
        const uint64_t f = pmm::ayir();
        if (!f) {
            sayfalari_kaldir(sanal, i);
            return false;
        }
        vmm::esle(sanal + i * SAYFA, f, SAYFA, vmm::YAZILIR | vmm::CALISTIRILAMAZ);
    }
    sayfa_sayaci += sayfa;
    return true;
}
void listeye_ekle(Dilim* d)
{
    d->onceki = nullptr;
    d->sonraki = siniflar[d->sinif];
    if (d->sonraki) d->sonraki->onceki = d;
    siniflar[d->sinif] = d;
}
void listeden_cikar(Dilim* d)
{
    if (d->onceki) d->onceki->sonraki = d->sonraki;
    else siniflar[d->sinif] = d->sonraki;
    if (d->sonraki) d->sonraki->onceki = d->onceki;
    d->onceki = d->sonraki = nullptr;
}
uint8_t* ilk_nesne(Dilim* d) { return reinterpret_cast<uint8_t*>(d) + BASLIK; }
Dilim* dilim_olustur(int sinif)
{
    const uint64_t a = sanal_ayir(DILIM);
    if (!a) return nullptr;
    if (!sayfalari_esle(a, DILIM / SAYFA)) {
        sanal_birak(a, DILIM);
        return nullptr;
    }
    auto* d = reinterpret_cast<Dilim*>(a);
    memset(d, 0, BASLIK);
    d->imza = IMZA_DILIM;
    d->sinif = static_cast<uint32_t>(sinif);
    d->nesne_boyu = 16u << sinif;
    d->kapasite = static_cast<uint32_t>((DILIM - BASLIK) / d->nesne_boyu);
    memset(ilk_nesne(d), ZEHIR, d->kapasite * d->nesne_boyu);
    for (uint32_t i = d->kapasite; i-- > 0;) {
        void* n = ilk_nesne(d) + i * d->nesne_boyu;
        *static_cast<void**>(n) = d->bos_liste;
        d->bos_liste = n;
    }
    listeye_ekle(d);
    return d;
}
uint32_t nesne_indeksi(Dilim* d, const uint8_t* n)
{
    return static_cast<uint32_t>((n - ilk_nesne(d)) / d->nesne_boyu);
}
void* kucuk_ayir(int sinif)
{
    Dilim* d = siniflar[sinif];
    if (!d && !(d = dilim_olustur(sinif))) return nullptr;
    auto* n = static_cast<uint8_t*>(d->bos_liste);
    auto* sonraki = *reinterpret_cast<uint8_t**>(n);
    if (sonraki && (sonraki < ilk_nesne(d) || sonraki >= ilk_nesne(d) + d->kapasite * d->nesne_boyu ||
                    (sonraki - ilk_nesne(d)) % d->nesne_boyu))
        bozuk(n, "birakildiktan sonra yazilmis (use-after-free): bos liste bagi bozuk");
    for (uint32_t i = sizeof(void*); i < d->nesne_boyu; i++)
        if (n[i] != ZEHIR) bozuk(n, "birakildiktan sonra yazilmis (use-after-free)");
    d->bos_liste = sonraki;
    const uint32_t i = nesne_indeksi(d, n);
    d->verildi[i / 64] |= 1ULL << (i % 64);
    if (++d->kullanilan == d->kapasite) listeden_cikar(d);
    return n;
}
void* buyuk_ayir(size_t boyut)
{
    const uint64_t sayfa = (boyut + BASLIK + SAYFA - 1) / SAYFA;
    const uint64_t a = sanal_ayir(sayfa * SAYFA + DILIM);
    if (!a) return nullptr;
    if (!sayfalari_esle(a, sayfa)) {
        sanal_birak(a, sayfa * SAYFA + DILIM);
        return nullptr;
    }
    auto* b = reinterpret_cast<Buyuk*>(a);
    b->imza = IMZA_BUYUK;
    b->sayfa = sayfa;
    return reinterpret_cast<void*>(a + BASLIK);
}

}

void* ayir(size_t boyut)
{
    kilit::KilitliBolge bolge(kilidi);
    if (boyut == 0) boyut = 1;
    if (boyut > BUYUK_ESIK) return buyuk_ayir(boyut);
    int sinif = 0;
    while ((16ULL << sinif) < boyut) sinif++;
    return kucuk_ayir(sinif);
}
void birak(void* p)
{
    if (!p) return;
    kilit::KilitliBolge bolge(kilidi);
    const uint64_t a = reinterpret_cast<uint64_t>(p);
    if (a < TABAN || a >= sanal_ust) bozuk(p, "obekten gelmemis isaretci");
    const uint64_t taban = a & ~(DILIM - 1);
    uint64_t f, b;
    if (!vmm::cevir(taban, f, b)) bozuk(p, "cift birakma ya da gecersiz isaretci (blok eslenmemis)");
    if (reinterpret_cast<Buyuk*>(taban)->imza == IMZA_BUYUK) {
        auto* buyuk = reinterpret_cast<Buyuk*>(taban);
        if (a != taban + BASLIK) bozuk(p, "buyuk nesnenin basini gostermiyor");
        const uint64_t sayfa = buyuk->sayfa;
        buyuk->imza = IMZA_OLU;
        sayfalari_kaldir(taban, sayfa);
        sayfa_sayaci -= sayfa;
        sanal_birak(taban, sayfa * SAYFA + DILIM);
        return;
    }
    auto* d = reinterpret_cast<Dilim*>(taban);
    if (d->imza != IMZA_DILIM) bozuk(p, "baslik bozuk ya da bir nesnenin ortasi");
    auto* n = static_cast<uint8_t*>(p);
    if (n < ilk_nesne(d) || (n - ilk_nesne(d)) % d->nesne_boyu || nesne_indeksi(d, n) >= d->kapasite)
        bozuk(p, "nesnenin basini gostermiyor");
    const uint32_t i = nesne_indeksi(d, n);
    if (!(d->verildi[i / 64] & (1ULL << (i % 64)))) bozuk(p, "cift birakma");
    d->verildi[i / 64] &= ~(1ULL << (i % 64));
    memset(n, ZEHIR, d->nesne_boyu);
    *reinterpret_cast<void**>(n) = d->bos_liste;
    d->bos_liste = n;
    if (d->kullanilan-- == d->kapasite) listeye_ekle(d);
    if (d->kullanilan == 0) {
        listeden_cikar(d);
        d->imza = IMZA_OLU;
        sayfalari_kaldir(taban, DILIM / SAYFA);
        sayfa_sayaci -= DILIM / SAYFA;
        sanal_birak(taban, DILIM);
    }
}
uint64_t eslenen_sayfa() { return sayfa_sayaci; }
void oz_sinama()
{
    constexpr int ADET = 1500;
    static uint8_t* nesne[ADET];
    static uint32_t boy[ADET];
    const uint64_t bos_once = pmm::bos_sayfa();
    const uint64_t tablo_once = vmm::tablo_sayisi();
    const uint64_t sayfa_once = sayfa_sayaci;
    const uint64_t ust_once = sanal_ust, kayip_once = kayip_sanal;
    const int aralik_once = aralik_adet;
    uint64_t durum = 0x2545F4914F6CDD1D;
    auto rastgele = [&]() {
        durum ^= durum << 13;
        durum ^= durum >> 7;
        durum ^= durum << 17;
        return durum;
    };
    auto desen = [](int i, uint32_t j) { return static_cast<uint8_t>(i * 31 + j); };
    uint64_t toplam = 0, en_buyuk = 0;
    for (int i = 0; i < ADET; i++) {
        boy[i] = static_cast<uint32_t>(i % 50 == 49 ? 4096 + rastgele() % 60000 : 1 + rastgele() % BUYUK_ESIK);
        nesne[i] = static_cast<uint8_t*>(ayir(boy[i]));
        if (!nesne[i]) cokme::panik("obek oz sinama: bellek bitti");
        if (reinterpret_cast<uint64_t>(nesne[i]) % 16) cokme::panik("obek oz sinama: 16 bayt hizasiz");
        for (uint32_t j = 0; j < boy[i]; j++) nesne[i][j] = desen(i, j);
        toplam += boy[i];
        if (boy[i] > en_buyuk) en_buyuk = boy[i];
    }
    for (int i = 0; i < ADET; i++)
        for (uint32_t j = 0; j < boy[i]; j++)
            if (nesne[i][j] != desen(i, j)) bozuk(nesne[i] + j, "oz sinama: iki nesne ortusuyor");
    for (int i = 1; i < ADET; i += 2) birak(nesne[i]);
    for (int i = 0; i < ADET; i += 2) birak(nesne[i]);
    auto* dizi = new uint64_t[512];
    if (reinterpret_cast<uint64_t>(dizi) < TABAN) cokme::panik("obek oz sinama: new obekten gelmedi");
    for (int i = 0; i < 512; i++) dizi[i] = static_cast<uint64_t>(i);
    delete[] dizi;
    void* tut = ayir(64);
    void* ilk = ayir(100000);
    void* ara = ayir(20000);
    birak(ilk);
    void* ikinci = ayir(100000);
    if (ikinci != ilk) cokme::panik("obek oz sinama: birakilan sanal aralik yeniden kullanilmadi");
    birak(ikinci);
    void* ucuncu = ayir(90000);
    if (ucuncu != ilk) cokme::panik("obek oz sinama: birakilan sanal aralik yeniden kullanilmadi");
    birak(ucuncu);
    birak(ara);
    birak(tut);
    if (sanal_ust != ust_once || aralik_adet != aralik_once || kayip_sanal != kayip_once)
        cokme::panik("obek oz sinama: sanal adres alani geri donmedi");
    if (sayfa_sayaci != sayfa_once) cokme::panik("obek oz sinama: sayfa sizintisi");
    const uint64_t yeni_tablo = vmm::tablo_sayisi() - tablo_once;
    if (pmm::bos_sayfa() + yeni_tablo != bos_once) cokme::panik("obek oz sinama: pmm'e eksik sayfa dondu");
    seri::yaz("obek oz sinama: ");
    seri::yaz_sayi(ADET);
    seri::yaz(" nesne (");
    seri::yaz_sayi(toplam / 1024);
    seri::yaz(" KB, en buyugu ");
    seri::yaz_sayi(en_buyuk);
    seri::yaz(" bayt) ortusmeden ayrildi; hepsi geri dondu, ");
    seri::yaz_sayi(yeni_tablo);
    seri::yaz(" yeni sayfa tablosu; sanal adres alani yeniden kullanildi ve geri dondu.\n");
}

}
