#include "elf.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"

namespace elf {

namespace {

constexpr uint64_t SAYFA = pmm::SAYFA;
constexpr uint64_t BASLIK = 64, PROGRAM_BASLIGI = 56;
constexpr uint32_t PT_YUKLE = 1, PT_DINAMIK = 2, PT_YORUMLAYICI = 3;
constexpr uint32_t PF_X = 1, PF_W = 2;
constexpr uint64_t EN_ALT = 0x10000;        // altı eşlenmez: null işaretçi hata versin
constexpr uint64_t AZAMI_SEGMENT = 64 * 1024 * 1024;
constexpr uint32_t AZAMI_PH = 16;

uint16_t al16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t al32(const uint8_t* p) { return al16(p) | static_cast<uint32_t>(al16(p + 2)) << 16; }
uint64_t al64(const uint8_t* p) { return al32(p) | static_cast<uint64_t>(al32(p + 4)) << 32; }

struct Segment {
    uint32_t tur, bayrak;
    uint64_t ofs, sanal, dosya_boy, bellek_boy;
};

Segment segment_oku(const uint8_t* ph)
{
    return {al32(ph), al32(ph + 4), al64(ph + 8), al64(ph + 16), al64(ph + 32), al64(ph + 40)};
}

// Dosya ve adres sınırları; taşmalar önce denetlenir, toplama sonra yapılır.
const char* segment_denetle(const Segment& s, uint64_t boy)
{
    if (s.dosya_boy > s.bellek_boy) return "dosya boyu bellek boyundan buyuk";
    if (s.bellek_boy > AZAMI_SEGMENT) return "segment cok buyuk";
    if (s.ofs > boy || s.dosya_boy > boy - s.ofs) return "segment dosyanin disinda";
    if (s.sanal < EN_ALT) return "segment null bolgesinde";
    if (s.sanal >= vmm::KULLANICI_UST || s.bellek_boy > vmm::KULLANICI_UST - s.sanal) return "segment kullanici alaninin disinda";
    if ((s.bayrak & PF_W) && (s.bayrak & PF_X)) return "segment hem yazilir hem calistirilir";
    return nullptr;
}

const char* segment_yukle(const Segment& s, const uint8_t* veri, uint64_t kok)
{
    uint64_t bayrak = 0;
    if (s.bayrak & PF_W) bayrak |= vmm::YAZILIR;
    if (!(s.bayrak & PF_X)) bayrak |= vmm::CALISTIRILAMAZ;

    const uint64_t bas = s.sanal & ~(SAYFA - 1);
    const uint64_t son = s.sanal + s.bellek_boy;    // segment_denetle: taşmaz
    for (uint64_t a = bas; a < son; a += SAYFA) {
        uint64_t f;
        if (!vmm::alan_sayfa_ekle(kok, a, bayrak, f)) return "segmentler ust uste ya da bellek yok";
        // Sayfa sıfır gelir; .bss ve büyük yığın için başka bir şey gerekmez.
        if (a >= s.sanal && a - s.sanal >= s.dosya_boy) continue;
        auto* h = vmm::fiz<uint8_t>(f);
        for (uint64_t i = 0; i < SAYFA; i++) {
            const uint64_t adr = a + i;
            if (adr >= s.sanal && adr - s.sanal < s.dosya_boy) h[i] = veri[s.ofs + (adr - s.sanal)];
        }
    }
    return nullptr;
}

} // namespace

bool yukle(const uint8_t* v, uint64_t boy, uint64_t kok, uint64_t& giris, const char*& neden)
{
    neden = nullptr;
    const auto ret = [&neden](const char* n) {
        neden = n;
        return false;
    };
    if (boy < BASLIK) return ret("dosya kisa");
    if (v[0] != 0x7F || v[1] != 'E' || v[2] != 'L' || v[3] != 'F') return ret("ELF imzasi yok");
    if (v[4] != 2 || v[5] != 1 || v[6] != 1) return ret("ELF64 little-endian degil");
    if (al16(v + 16) != 2) return ret("calistirilabilir degil (ET_EXEC)");
    if (al16(v + 18) != 0x3E) return ret("x86-64 degil");

    const uint64_t e_giris = al64(v + 24), ph_ofs = al64(v + 32);
    const uint32_t ph_boy = al16(v + 54), ph_adet = al16(v + 56);
    if (ph_boy != PROGRAM_BASLIGI) return ret("program basligi boyu yanlis");
    if (!ph_adet || ph_adet > AZAMI_PH) return ret("program basligi sayisi yanlis");
    if (ph_ofs > boy || ph_adet * PROGRAM_BASLIGI > boy - ph_ofs) return ret("program basliklari dosyanin disinda");

    // Önce hepsini denetle: bozuk dosyaya bellek harcanmasın.
    bool giris_iyi = false;
    uint32_t yuklenen = 0;
    for (uint32_t i = 0; i < ph_adet; i++) {
        const Segment s = segment_oku(v + ph_ofs + i * PROGRAM_BASLIGI);
        if (s.tur == PT_DINAMIK || s.tur == PT_YORUMLAYICI) return ret("dinamik baglama yok");
        if (s.tur != PT_YUKLE || !s.bellek_boy) continue;
        if (const char* n = segment_denetle(s, boy)) return ret(n);
        yuklenen++;
        if ((s.bayrak & PF_X) && e_giris >= s.sanal && e_giris - s.sanal < s.bellek_boy) giris_iyi = true;
    }
    if (!yuklenen) return ret("yuklenecek segment yok");
    if (!giris_iyi) return ret("giris noktasi calistirilabilir segmentte degil");

    for (uint32_t i = 0; i < ph_adet; i++) {
        const Segment s = segment_oku(v + ph_ofs + i * PROGRAM_BASLIGI);
        if (s.tur != PT_YUKLE || !s.bellek_boy) continue;
        if (const char* n = segment_yukle(s, v, kok)) return ret(n);
    }
    giris = e_giris;
    return true;
}

// ---- Öz sınama ------------------------------------------------------------

namespace {

constexpr uint64_t KOD_ADR = 0x400000, VERI_ADR = 0x401000;
constexpr uint64_t KOD_OFS = BASLIK + 2 * PROGRAM_BASLIGI;
constexpr uint64_t DOSYA_BOY = KOD_OFS + 16;

uint8_t dosya[DOSYA_BOY];

void koy16(uint64_t ofs, uint16_t d)
{
    dosya[ofs] = static_cast<uint8_t>(d);
    dosya[ofs + 1] = static_cast<uint8_t>(d >> 8);
}

void koy32(uint64_t ofs, uint32_t d)
{
    koy16(ofs, static_cast<uint16_t>(d));
    koy16(ofs + 2, static_cast<uint16_t>(d >> 16));
}

void koy64(uint64_t ofs, uint64_t d)
{
    koy32(ofs, static_cast<uint32_t>(d));
    koy32(ofs + 4, static_cast<uint32_t>(d >> 32));
}

void program_basligi(uint64_t ofs, uint32_t tur, uint32_t bayrak, uint64_t d_ofs, uint64_t sanal, uint64_t d_boy, uint64_t b_boy)
{
    koy32(ofs, tur);
    koy32(ofs + 4, bayrak);
    koy64(ofs + 8, d_ofs);
    koy64(ofs + 16, sanal);
    koy64(ofs + 32, d_boy);
    koy64(ofs + 40, b_boy);
}

// Geçerli dosya: kod 8 bayt (R-X), veri 8 bayt dosyadan + .bss'e taşan (RW-).
void gecerli_kur()
{
    for (auto& b : dosya) b = 0;
    dosya[0] = 0x7F;
    dosya[1] = 'E';
    dosya[2] = 'L';
    dosya[3] = 'F';
    dosya[4] = 2;
    dosya[5] = 1;
    dosya[6] = 1;
    koy16(16, 2);
    koy16(18, 0x3E);
    koy64(24, KOD_ADR);
    koy64(32, BASLIK);
    koy16(54, PROGRAM_BASLIGI);
    koy16(56, 2);
    program_basligi(BASLIK, PT_YUKLE, 5, KOD_OFS, KOD_ADR, 8, 8);
    program_basligi(BASLIK + PROGRAM_BASLIGI, PT_YUKLE, 6, KOD_OFS + 8, VERI_ADR, 8, 2 * SAYFA);
    for (uint64_t i = 0; i < 16; i++) dosya[KOD_OFS + i] = static_cast<uint8_t>(0xA0 + i);
}

void sina(bool kosul, const char* neden)
{
    if (!kosul) cokme::panik(neden);
}

bool ayni(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

// Dosya tam bu nedenle reddedilmeli: başka bir denetime takılıyorsa sınanmak
// istenen denetim hiç çalışmamış demektir. Alan her durumda yıkılabilmeli.
void reddet(uint64_t boy, const char* beklenen, uint32_t& adet)
{
    const uint64_t kok = vmm::alan_olustur();
    sina(kok, "elf sinama: bellek yok");
    uint64_t g = 0;
    const char* n = nullptr;
    const bool oldu = yukle(dosya, boy, kok, g, n);
    vmm::alan_yok_et(kok);
    if (oldu || !n || !ayni(n, beklenen)) {
        seri::yaz("elf oz sinama: beklenen '");
        seri::yaz(beklenen);
        seri::yaz("', gelen '");
        seri::yaz(oldu ? "kabul" : n ? n : "?");
        seri::yaz("'\n");
        cokme::panik("elf: bozuk dosya yanlis islendi");
    }
    adet++;
    gecerli_kur();
}

} // namespace

void oz_sinama()
{
    const uint64_t once = vmm::alan_sayfa_sayisi();
    uint32_t adet = 0;

    gecerli_kur();
    const uint64_t kok = vmm::alan_olustur();
    sina(kok, "elf sinama: bellek yok");
    uint64_t g = 0, f, b;
    const char* n = nullptr;
    sina(yukle(dosya, DOSYA_BOY, kok, g, n) && g == KOD_ADR, "elf: gecerli dosya reddedildi");

    sina(vmm::alan_cevir(kok, KOD_ADR, f, b), "elf: kod eslenmedi");
    sina((b & vmm::KULLANICI) && !(b & vmm::YAZILIR) && !(b & vmm::CALISTIRILAMAZ), "elf: kod izinleri yanlis");
    sina(*vmm::fiz<const uint8_t>(f) == 0xA0, "elf: kod icerigi yanlis");

    sina(vmm::alan_cevir(kok, VERI_ADR, f, b), "elf: veri eslenmedi");
    sina((b & vmm::KULLANICI) && (b & vmm::YAZILIR) && (b & vmm::CALISTIRILAMAZ), "elf: veri izinleri yanlis");
    const auto* veri = vmm::fiz<const uint8_t>(f);
    sina(veri[0] == 0xA8 && veri[7] == 0xAF && veri[8] == 0, "elf: veri icerigi yanlis");
    sina(vmm::alan_cevir(kok, VERI_ADR + SAYFA, f, b) && !*vmm::fiz<const uint8_t>(f), "elf: .bss sifir degil");
    sina(!vmm::alan_cevir(kok, VERI_ADR + 2 * SAYFA, f, b), "elf: fazladan sayfa eslendi");
    vmm::alan_yok_et(kok);
    adet++;

    const uint64_t ph2 = BASLIK + PROGRAM_BASLIGI;
    reddet(BASLIK - 1, "dosya kisa", adet);
    dosya[1] = 'X';
    reddet(DOSYA_BOY, "ELF imzasi yok", adet);
    dosya[4] = 1;
    reddet(DOSYA_BOY, "ELF64 little-endian degil", adet);
    koy16(16, 3);
    reddet(DOSYA_BOY, "calistirilabilir degil (ET_EXEC)", adet);
    koy16(18, 0x28);
    reddet(DOSYA_BOY, "x86-64 degil", adet);
    koy64(32, ~0ull - 8);
    reddet(DOSYA_BOY, "program basliklari dosyanin disinda", adet);
    koy16(56, 0xFFFF);
    reddet(DOSYA_BOY, "program basligi sayisi yanlis", adet);
    koy16(54, 32);
    reddet(DOSYA_BOY, "program basligi boyu yanlis", adet);
    koy64(BASLIK + 8, ~0ull - 4);
    reddet(DOSYA_BOY, "segment dosyanin disinda", adet);
    koy64(BASLIK + 32, DOSYA_BOY);
    koy64(BASLIK + 40, DOSYA_BOY);
    reddet(DOSYA_BOY, "segment dosyanin disinda", adet);
    koy64(BASLIK + 32, 16);
    reddet(DOSYA_BOY, "dosya boyu bellek boyundan buyuk", adet);
    koy32(BASLIK + 4, 7);
    reddet(DOSYA_BOY, "segment hem yazilir hem calistirilir", adet);
    koy64(BASLIK + 16, 0xFFFFFFFF80000000);
    koy64(24, 0xFFFFFFFF80000000);
    reddet(DOSYA_BOY, "segment kullanici alaninin disinda", adet);
    koy64(BASLIK + 16, vmm::KULLANICI_UST - 4);
    koy64(24, vmm::KULLANICI_UST - 4);
    reddet(DOSYA_BOY, "segment kullanici alaninin disinda", adet);
    koy64(BASLIK + 16, ~0ull - 3);
    koy64(24, ~0ull - 3);
    reddet(DOSYA_BOY, "segment kullanici alaninin disinda", adet);
    koy64(BASLIK + 16, 0);
    koy64(24, 0);
    reddet(DOSYA_BOY, "segment null bolgesinde", adet);
    koy64(BASLIK + 40, ~0ull);
    reddet(DOSYA_BOY, "segment cok buyuk", adet);
    koy64(24, VERI_ADR);
    reddet(DOSYA_BOY, "giris noktasi calistirilabilir segmentte degil", adet);
    koy64(24, KOD_ADR + 8);
    reddet(DOSYA_BOY, "giris noktasi calistirilabilir segmentte degil", adet);
    koy32(ph2, PT_YORUMLAYICI);
    reddet(DOSYA_BOY, "dinamik baglama yok", adet);
    koy32(ph2, PT_DINAMIK);
    reddet(DOSYA_BOY, "dinamik baglama yok", adet);
    koy64(ph2 + 16, KOD_ADR);
    reddet(DOSYA_BOY, "segmentler ust uste ya da bellek yok", adet);
    koy32(BASLIK, 0);
    koy32(ph2, 0);
    reddet(DOSYA_BOY, "yuklenecek segment yok", adet);

    sina(vmm::alan_sayfa_sayisi() == once, "elf: reddedilen dosyalarda sayfa kacti");

    seri::yaz("elf oz sinama: ");
    seri::yaz_sayi(adet);
    seri::yaz(" dosya dogru islendi (W+X, tasan adres, cekirdek adresi, dinamik baglama reddedildi).\n");
}

} // namespace elf
