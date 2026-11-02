// Yığın çözücü: .eh_frame'deki CFI programlarını yürütür, çerçeve çerçeve geri gider.
//
// Tablolar programın kendi salt okunur bölümünde; bağlayıcı ürettiği için güvenilir
// ama yine de bozuksa (yanlış sürüm, bilinmeyen kodlama) sessizce yanlış adrese
// atlamak yerine durulur: arama başarısız olur, __cxa_throw terminate çağırır.
#include "cozucu.hpp"

using namespace cozucu;

extern "C" const uint8_t __eh_frame_hdr_bas[];
extern "C" [[noreturn]] void cozucu_kur(const Baglam*);

namespace {

// DWARF işaretçi kodlaması (LSB Core, .eh_frame).
enum : uint8_t {
    PE_MUTLAK = 0x00, PE_ULEB = 0x01, PE_U2 = 0x02, PE_U4 = 0x03, PE_U8 = 0x04,
    PE_SLEB = 0x09, PE_S2 = 0x0A, PE_S4 = 0x0B, PE_S8 = 0x0C,
    PE_PC = 0x10, PE_VERI = 0x30, PE_DOLAYLI = 0x80, PE_YOK = 0xFF,
};

bool kodlu_oku(const uint8_t*& p, uint8_t kod, uint64_t& d, uint64_t veri_taban = 0)
{
    if (kod == PE_YOK) return false;
    const uint64_t konum = reinterpret_cast<uint64_t>(p);
    switch (kod & 0x0F) {
    case PE_MUTLAK:
    case PE_U8: d = ham_oku<uint64_t>(p); break;
    case PE_ULEB: d = uleb(p); break;
    case PE_U2: d = ham_oku<uint16_t>(p); break;
    case PE_U4: d = ham_oku<uint32_t>(p); break;
    case PE_SLEB: d = static_cast<uint64_t>(sleb(p)); break;
    case PE_S2: d = static_cast<uint64_t>(static_cast<int64_t>(ham_oku<int16_t>(p))); break;
    case PE_S4: d = static_cast<uint64_t>(static_cast<int64_t>(ham_oku<int32_t>(p))); break;
    case PE_S8: d = static_cast<uint64_t>(ham_oku<int64_t>(p)); break;
    default: return false;
    }
    switch (kod & 0x70) {
    case 0: break;
    case PE_PC: d += konum; break;
    case PE_VERI: d += veri_taban; break;
    default: return false;
    }
    if (kod & PE_DOLAYLI) d = *reinterpret_cast<const uint64_t*>(d);
    return true;
}

struct Cerceve {
    Kisilik kisilik;
    const uint8_t* lsda;
    uint64_t islev_bas, islev_son;
    const uint8_t* cie_prog, *cie_son, *fde_prog, *fde_son;
    uint64_t kod_hiza;
    int64_t veri_hiza;
    uint64_t donus_yazmaci;
};

bool cie_oku(const uint8_t* cie, Cerceve& c, uint8_t& fde_kod, bool& lsda_var, uint8_t& lsda_kod)
{
    const uint8_t* p = cie;
    const uint32_t boy = ham_oku<uint32_t>(p);
    if (!boy || boy == 0xFFFFFFFF) return false;
    c.cie_son = p + boy;
    if (ham_oku<uint32_t>(p)) return false;     // CIE kimliği sıfırdır
    const uint8_t surum = *p++;
    if (surum != 1 && surum != 3) return false;
    const char* art = reinterpret_cast<const char*>(p);
    while (*p) p++;
    p++;
    c.kod_hiza = uleb(p);
    c.veri_hiza = sleb(p);
    c.donus_yazmaci = surum == 1 ? *p++ : uleb(p);
    if (c.donus_yazmaci != RIP) return false;

    fde_kod = PE_MUTLAK;
    lsda_var = false;
    lsda_kod = PE_YOK;
    c.kisilik = nullptr;
    if (*art == 'z') {
        const uint64_t uzun = uleb(p);
        const uint8_t* veri_son = p + uzun;
        for (art++; *art; art++) {
            uint64_t d;
            switch (*art) {
            case 'R': fde_kod = *p++; break;
            case 'L':
                lsda_kod = *p++;
                lsda_var = true;
                break;
            case 'P': {
                const uint8_t kod = *p++;
                if (!kodlu_oku(p, kod, d)) return false;
                c.kisilik = reinterpret_cast<Kisilik>(d);
                break;
            }
            case 'S': return false;     // sinyal çerçevesi yok
            default: return false;
            }
        }
        p = veri_son;
    } else if (*art) {
        return false;
    }
    c.cie_prog = p;
    return true;
}

bool fde_oku(const uint8_t* fde, Cerceve& c)
{
    const uint8_t* p = fde;
    const uint32_t boy = ham_oku<uint32_t>(p);
    if (!boy || boy == 0xFFFFFFFF) return false;
    c.fde_son = p + boy;
    const uint8_t* id_yeri = p;
    const uint32_t cie_ofs = ham_oku<uint32_t>(p);
    if (!cie_ofs) return false;     // bu bir CIE

    uint8_t fde_kod, lsda_kod;
    bool lsda_var;
    if (!cie_oku(id_yeri - cie_ofs, c, fde_kod, lsda_var, lsda_kod)) return false;

    uint64_t boyut;
    if (!kodlu_oku(p, fde_kod, c.islev_bas) || !kodlu_oku(p, fde_kod & 0x0F, boyut)) return false;
    c.islev_son = c.islev_bas + boyut;

    c.lsda = nullptr;
    const uint64_t uzun = uleb(p);
    const uint8_t* veri_son = p + uzun;
    if (lsda_var) {
        // Ham değer sıfırsa bu işlevin tablosu yok; pc'ye göreli okunursa sıfır görünmez.
        const uint8_t* lp = p;
        uint64_t ham, d;
        if (kodlu_oku(lp, lsda_kod & 0x0F, ham) && ham) {
            lp = p;
            if (kodlu_oku(lp, lsda_kod, d)) c.lsda = reinterpret_cast<const uint8_t*>(d);
        }
    }
    c.fde_prog = veri_son;
    return true;
}

// .eh_frame_hdr: bağlayıcının sıraladığı {başlangıç, fde} ikilileri, ikili arama.
bool fde_bul(uint64_t pc, Cerceve& c)
{
    const uint8_t* h = __eh_frame_hdr_bas;
    const uint64_t taban = reinterpret_cast<uint64_t>(h);
    if (h[0] != 1 || h[2] != PE_U4 || h[3] != (PE_VERI | PE_S4)) return false;
    const uint8_t* p = h + 4;
    uint64_t eh, adet;
    if (!kodlu_oku(p, h[1], eh) || !kodlu_oku(p, h[2], adet, taban)) return false;

    struct Girdi {
        int32_t bas, fde;
    };
    const auto* t = reinterpret_cast<const Girdi*>(p);
    const int64_t hedef = static_cast<int64_t>(pc - taban);
    uint64_t alt = 0, ust = adet;
    while (alt < ust) {
        const uint64_t orta = alt + (ust - alt) / 2;
        if (t[orta].bas <= hedef) alt = orta + 1;
        else ust = orta;
    }
    if (!alt) return false;
    if (!fde_oku(reinterpret_cast<const uint8_t*>(taban + static_cast<uint64_t>(static_cast<int64_t>(t[alt - 1].fde))), c)) return false;
    return pc >= c.islev_bas && pc < c.islev_son;
}

enum class Kural : uint8_t { Ayni, Yok, Bellek, Deger, Yazmac };

struct Kurallar {
    uint64_t cfa_yazmac;
    int64_t cfa_ofs;
    Kural tur[YAZMAC_ADET];
    int64_t deger[YAZMAC_ADET];
};

constexpr int AZAMI_HATIRA = 8;

// Hedef pc'ye gelene dek CFI komutlarını yürütür. DW_CFA_*: DWARF 4, 6.4.2.
bool yurut(const Cerceve& c, const uint8_t* p, const uint8_t* son, uint64_t pc, uint64_t& konum, Kurallar& k, const Kurallar* ilk, Kurallar* hatira, int& hatira_n)
{
    const auto gecerli = [](uint64_t r) { return r < YAZMAC_ADET; };
    while (p < son && konum <= pc) {
        const uint8_t op = *p++;
        const uint8_t ust = op & 0xC0, alt = op & 0x3F;
        if (ust == 0x40) {
            konum += alt * c.kod_hiza;
            continue;
        }
        if (ust == 0x80) {
            if (!gecerli(alt)) return false;
            k.tur[alt] = Kural::Bellek;
            k.deger[alt] = static_cast<int64_t>(uleb(p)) * c.veri_hiza;
            continue;
        }
        if (ust == 0xC0) {
            if (!gecerli(alt) || !ilk) return false;
            k.tur[alt] = ilk->tur[alt];
            k.deger[alt] = ilk->deger[alt];
            continue;
        }
        uint64_t r;
        switch (op) {
        case 0x00: break;
        case 0x02: konum += ham_oku<uint8_t>(p) * c.kod_hiza; break;
        case 0x03: konum += ham_oku<uint16_t>(p) * c.kod_hiza; break;
        case 0x04: konum += ham_oku<uint32_t>(p) * c.kod_hiza; break;
        case 0x05:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Bellek;
            k.deger[r] = static_cast<int64_t>(uleb(p)) * c.veri_hiza;
            break;
        case 0x06:
            r = uleb(p);
            if (!gecerli(r) || !ilk) return false;
            k.tur[r] = ilk->tur[r];
            k.deger[r] = ilk->deger[r];
            break;
        case 0x07:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Yok;
            break;
        case 0x08:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Ayni;
            break;
        case 0x09:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Yazmac;
            k.deger[r] = static_cast<int64_t>(uleb(p));
            if (!gecerli(static_cast<uint64_t>(k.deger[r]))) return false;
            break;
        case 0x0A:
            if (hatira_n == AZAMI_HATIRA) return false;
            hatira[hatira_n++] = k;
            break;
        case 0x0B: {
            if (!hatira_n) return false;
            // CFA da geri gelir; DWARF böyle der, derleyiciler buna güvenir.
            k = hatira[--hatira_n];
            break;
        }
        case 0x0C:
            k.cfa_yazmac = uleb(p);
            k.cfa_ofs = static_cast<int64_t>(uleb(p));
            break;
        case 0x0D: k.cfa_yazmac = uleb(p); break;
        case 0x0E: k.cfa_ofs = static_cast<int64_t>(uleb(p)); break;
        case 0x11:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Bellek;
            k.deger[r] = sleb(p) * c.veri_hiza;
            break;
        case 0x12:
            k.cfa_yazmac = uleb(p);
            k.cfa_ofs = sleb(p) * c.veri_hiza;
            break;
        case 0x13: k.cfa_ofs = sleb(p) * c.veri_hiza; break;
        case 0x14:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Deger;
            k.deger[r] = static_cast<int64_t>(uleb(p)) * c.veri_hiza;
            break;
        case 0x15:
            r = uleb(p);
            if (!gecerli(r)) return false;
            k.tur[r] = Kural::Deger;
            k.deger[r] = sleb(p) * c.veri_hiza;
            break;
        case 0x2E: uleb(p); break;      // DW_CFA_GNU_args_size: rsp'yi landing pad düzeltir
        default: return false;          // ifadeler (0x0F, 0x10, 0x16): statik kodda üretilmiyor
        }
    }
    return true;
}

// Bir çerçeve geri: b, çağıranın durumuna döner. Dönüş adresi yoksa yığın bitti.
bool adim(Baglam& b, const Cerceve& c)
{
    Kurallar k{};
    k.cfa_yazmac = RSP;
    // Kural::Ayni sıfırdır; kod başındaki rip kuralını CIE yazar.
    Kurallar hatira[AZAMI_HATIRA];
    int hatira_n = 0;
    uint64_t konum = c.islev_bas;
    const uint64_t pc = b.y[RIP] - 1;

    const uint64_t yok = ~0ull;     // CIE'de konum ilerlemez, hepsi yürür
    if (!yurut(c, c.cie_prog, c.cie_son, yok, konum, k, nullptr, hatira, hatira_n)) return false;
    const Kurallar ilk = k;
    konum = c.islev_bas;
    if (!yurut(c, c.fde_prog, c.fde_son, pc, konum, k, &ilk, hatira, hatira_n)) return false;

    if (k.cfa_yazmac >= YAZMAC_ADET || k.tur[RIP] == Kural::Yok) return false;
    const uint64_t cfa = b.y[k.cfa_yazmac] + static_cast<uint64_t>(k.cfa_ofs);

    uint64_t yeni[YAZMAC_ADET];
    for (int r = 0; r < YAZMAC_ADET; r++) {
        switch (k.tur[r]) {
        case Kural::Ayni:
        case Kural::Yok: yeni[r] = b.y[r]; break;
        case Kural::Bellek: yeni[r] = *reinterpret_cast<const uint64_t*>(cfa + static_cast<uint64_t>(k.deger[r])); break;
        case Kural::Deger: yeni[r] = cfa + static_cast<uint64_t>(k.deger[r]); break;
        case Kural::Yazmac: yeni[r] = b.y[k.deger[r]]; break;
        }
    }
    yeni[RSP] = cfa;
    if (!yeni[RIP]) return false;
    for (int r = 0; r < YAZMAC_ADET; r++) b.y[r] = yeni[r];
    return true;
}

// pc, çağrının dönüş adresi: çağrının kendisi bir önceki komuttur; işlevin son
// komutu call ise dönüş adresi bir sonraki işleve düşer.
bool cerceve_al(Baglam& b, Cerceve& c)
{
    if (!fde_bul(b.y[RIP] - 1, c)) return false;
    b.islev_bas = c.islev_bas;
    b.lsda = c.lsda;
    return true;
}

Kod temizlik_asamasi(IstisnaBasligi* i, Baglam b)
{
    for (;;) {
        Cerceve c;
        if (!cerceve_al(b, c)) return KOD_YIGIN_BITTI;
        if (c.kisilik) {
            const int eylem = EYLEM_TEMIZLE | (b.y[RSP] == i->ozel2 ? EYLEM_YAKALAYICI_CERCEVESI : 0);
            const Kod r = c.kisilik(1, eylem, i->sinif, i, &b);
            if (r == KOD_KUR) cozucu_kur(&b);
            if (r != KOD_DEVAM) return KOD_HATA;
        }
        if (!adim(b, c)) return KOD_YIGIN_BITTI;
    }
}

} // namespace

extern "C" Kod cozucu_firlat(IstisnaBasligi* i, const Baglam* giris)
{
    // Arama: hiçbir şeyi değiştirmeden yürü; yakalayıcı yoksa yıkıcılar çalışmaz.
    Baglam b = *giris;
    for (;;) {
        Cerceve c;
        if (!cerceve_al(b, c)) return KOD_YIGIN_BITTI;
        if (c.kisilik) {
            const Kod r = c.kisilik(1, EYLEM_ARA, i->sinif, i, &b);
            if (r == KOD_YAKALAYICI_VAR) {
                i->ozel2 = b.y[RSP];
                break;
            }
            if (r != KOD_DEVAM) return KOD_HATA;
        }
        if (!adim(b, c)) return KOD_YIGIN_BITTI;
    }
    return temizlik_asamasi(i, *giris);
}

// Temizlik landing pad'i bitti: aynı çerçeveden yürümeye devam. Dönerse çözüm bozuldu.
extern "C" void cozucu_surdur(IstisnaBasligi* i, const Baglam* giris)
{
    temizlik_asamasi(i, *giris);
    __builtin_trap();
}
